#include <unistd.h>
#include "functions.h"
#include "DatabaseManager.h"
#include "StrategyManager.h"
#include "InstrumentManager.h"
#include "YieldCurveManager.h"
#include "OptionSyntheticConsolidator.h"
#include "RiskControllerManager.h"
#include <SQLiteCpp/VariadicBind.h>
#include <cstring>
#include <ctime>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <locale>
#include <chrono>
#include <thread>
#include <iomanip>

// SQL常量
#define TRADES_QUERY_SQL        "SELECT tradeid,instrumentid,bsflag,volume,price,base_price,tradedtime,createdtime,changedtime,comments,portfolioid,orderidref,isdeleted,strategyid,ocflag FROM trades "
#define TRADES_INSERT_SQL       "INSERT INTO trades (tradeid, instrumentid, bsflag, volume, price, base_price, tradedtime, createdtime, changedtime,comments,portfolioid,orderidref,isdeleted,status,strategyid,ocflag)VALUES (:1, :2, :3, :4, :5, :6, :7, strftime('%Y-%m-%d %H:%M:%f','now','localtime'), strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :8, :9, :10, :11, :12, :13, :14)"
#define TRADES_DELETE_SQL       "DELETE FROM trades "
#define TRADES_UPDATE_SQL       "UPDATE trades SET volume = :1, price = :2, changedtime = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), comments = :3, portfolioid = :4, orderidref = :5, isdeleted = :6, status = :7  WHERE instrumentid = :8 "

#define QUOTE_REQUEST_QUERY_SQL "SELECT instrumentid,quoterequestid,exchangetime,responsedflag,internalquoterequestid FROM QUOTEREQUESTS WHERE exchangetime >= :1 and exchangetime <= :2"
#define QUOTE_REQUEST_INSERT_SQL "INSERT INTO QUOTEREQUESTS (instrumentid,quoterequestid,exchangetime,responsedflag,internalquoterequestid) VALUES (:instrumentid,:quoterequestid,:exchangetime,:responsedflag,:internalquoterequestid)"
#define QUOTE_REQUEST_UPDATE_SQL "UPDATE QUOTEREQUESTS SET responsedflag = :1 WHERE internalquoterequestid = :2"

#define PORTFOLIO_QUERY_SQL     "SELECT rowid,portfolioname from PORTFOLIO"
#define PORTFOLIO_INSERT_SQL    "INSERT INTO portfolio (portfolioname) VALUES (:portfolioname)"
#define PORTFOLIO_UPDATE_SQL    "UPDATE portfolio SET PORTFOLIONAME = :1  WHERE PORTFOLIOID = :2"

#define EXPIRIES_QUERY_SQL    "SELECT exchangeid,underlyingid,expirydate,mintick,baseoffset,voloffset,panicmodemultiplier,spreadmanualmultiplier FROM EXPIRIES"
#define EXPIRIES_UPSERT_SQL "INSERT INTO EXPIRIES (exchangeid, underlyingid, expirydate, isdeleted, mintick, baseoffset, voloffset, panicmodemultiplier, spreadmanualmultiplier) VALUES (:exchangeid,:underlyingid,:expirydate,:isdeleted,:mintick,:baseoffset,:voloffset,:panicmodemultiplier,:spreadmanualmultiplier) ON CONFLICT(exchangeid,underlyingid,expirydate) DO UPDATE SET isdeleted=excluded.isdeleted, mintick=excluded.mintick"
#define EXPIRIES_UPDATE_SQL "UPDATE EXPIRIES SET isdeleted = :1, mintick = :2, baseoffset = :3, voloffset = :4, panicmodemultiplier = :5, spreadmanualmultiplier = :6 WHERE exchangeid = :7 and underlyingid = :8 and expirydate = :9"

#define INSTRUMENT_QUERY_SQL    "SELECT instrumentid,instrumentname,expirydate,kind,strike,multiplier,underlyingid,updatetime,longposition,precloseprice,mintick,exchangeid,shortposition,presettleprice,bidsidetradesallowed,asksidetradesallowed,sensitivity,lots,volatilitybidspread,volatilityaskspread,basebidspread,baseaskspread,theoreticalvolatility,offsetadjustment,volatilityadjustment,bidoffset,askoffset,baseinstrumentid,upperlimit,lowerlimit,todaylongnetopen,todayshortnetopen,maxretries,btflag,atflag,pricingmodel,yieldcurveid, baseinstrumentmultiplier,instrumenttype,consolidator,childinstruments,platformid,minvolume,isresponding,obligatedresponsesec,maxresponsedelaysec,totalcancelcount,maxtotalcancelcount,bidsidetradesautoclearallowed,asksidetradesautoclearallowed,totalsendcancelcount,selfordersentvolumetoday,statistictradingday,obligationfullfilcount,obligationcheckcount,target_position FROM instrument WHERE isdeleted='N'"
#define INSTRUMENT_INSERT_SQL   "INSERT INTO instrument (instrumentId, instrumentname, expirydate, kind, strike, multiplier, underlyingid, updatetime, longposition, precloseprice, minTick, strategyId, exchangeId, shortposition, presettleprice, bidsidetradesallowed, asksidetradesallowed, sensitivity, lots, pricesuggestor, volatilitybidspread, volatilityaskspread, basebidspread, baseaskspread, theoreticalvolatility, offsetadjustment, volatilityadjustment, bidoffset, askoffset, baseinstrumentid, instrumenttype, consolidator, childinstruments, isdeleted, platformid,minvolume, isresponding, obligatedresponsesec, maxresponsedelaysec, totalcancelcount, maxtotalcancelcount, bidsidetradesautoclearallowed, asksidetradesautoclearallowed, totalsendcancelcount, selfordersentvolumetoday, statistictradingday, obligationfullfilcount, obligationcheckcount,target_position) VALUES (:instrumentId, :instrumentname, :expirydate, :kind, :strike, :multiplier, :underlyingid, strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :longposition, :precloseprice, :minTick, :strategyId, :exchangeId, :shortposition, :presettleprice, :bidsidetradesallowed, :asksidetradesallowed, :sensitivity, :lots, :pricesuggestor, :volatilitybidspread, :volatilityaskspread, :basebidspread, :baseaskspread, :theoreticalvolatility, :offsetadjustment, :volatilityadjustment, :bidoffset, :askoffset, :baseinstrumentid, :instrumenttype, :consolidatortype, :childinstruments, :isdeleted, :platformid, :minvolume, :isresponding, :obligatedresponsesec, :maxresponsedelaysec, :totalcancelcount, :maxtotalcancelcount, :bidsidetradesautoclearallowed, :asksidetradesautoclearallowed, :totalsendcancelcount, :selfordersentvolumetoday, :statistictradingday, :obligationfullfilcount, :obligationcheckcount,:target_position)"
#define INSTRUMENT_UPDATE_SQL   "UPDATE instrument set instrumentname = :0, expirydate = :1, kind = :2, strike = :3, multiplier = :4, underlyingid = :5, updatetime = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), longposition = :6, precloseprice = :7, mintick = :8, shortposition = :9, presettleprice = :10, bidsidetradesallowed = :11, asksidetradesallowed = :12, sensitivity = :13, lots = :14, volatilitybidspread = :15,  volatilityaskspread = :16, basebidspread = :17, baseaskspread = :18, theoreticalvolatility = :19, offsetadjustment = :20, volatilityadjustment = :21, bidoffset = :22, askoffset = :23, baseinstrumentid = :24, maxretries = :25, btflag = :26, atflag = :27, pricingmodel=:28, yieldcurveid=:29, baseinstrumentmultiplier=:30, instrumenttype=:31, consolidator=:32, childinstruments=:33, minvolume=:34, isresponding=:35, obligatedresponsesec=:36, maxresponsedelaysec=:37, totalcancelcount=:38, maxtotalcancelcount=:39, bidsidetradesautoclearallowed=:40, asksidetradesautoclearallowed=:41, totalsendcancelcount=:42, selfordersentvolumetoday=:43, statistictradingday=:44, obligationfullfilcount=:45, obligationcheckcount=:46 ,target_position=:47 where instrumentid = :48 and exchangeid = :49 and platformid=:50"
#define INSTRUMENT_BASEINFO_INSERT_OR_UPDATE_SQL "INSERT INTO instrument (instrumentname, expirydate, kind, strike, multiplier, underlyingid, updatetime, longposition, precloseprice, mintick, shortposition, presettleprice, instrumentid, exchangeid, upperlimit, lowerlimit, todaylongnetopen, todayshortnetopen, instrumenttype, platformid) VALUES (:0,:1,:2,:3,:4,:5,strftime('%Y-%m-%d %H:%M:%f','now','localtime'),:6,:7,:8,:9,:10,:11,:12,:13,:14,:15,:16,:17,:18) ON CONFLICT(instrumentid,exchangeid,platformid) DO UPDATE SET instrumentname=excluded.instrumentname, expirydate=excluded.expirydate, kind=excluded.kind, strike = excluded.strike, multiplier=excluded.multiplier, updatetime=excluded.updatetime, longposition=excluded.longposition, precloseprice=excluded.precloseprice, mintick=excluded.mintick, shortposition=excluded.shortposition, presettleprice=excluded.presettleprice, upperlimit=excluded.upperlimit, lowerlimit=excluded.lowerlimit, todaylongnetopen=excluded.todaylongnetopen, todayshortnetopen=excluded.todayshortnetopen, instrumenttype=excluded.instrumenttype"
#define INSTRUMENT_DELETE_SQL   "DELETE FROM instrument WHERE exchangeid=:exchangeid AND platformid=:platformid AND instrumentid=:instrumentid"
#define INSTRUMENT_EXIST_SQL    "SELECT 1 FROM instrument WHERE INSTRUMENTID = :0"

#define SPREADS_INSERT_SQL      "INSERT INTO spreads VALUES (:0, strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :1, :2, :3, :4, :5, :6,  :7, :8, :9, :10)"
#define SPREADS_UPDATE_SQL      "UPDATE spreads SET UPDATETIME = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), QUOTELEVEL = :0, VOLATILITYBIDSPREAD =:1, BASEPRICEBIDSPREAD = :2, STRATEGYID = :3, VOLATILITYASKSPREAD = :4, BASEPRICEASKSPREAD = :5, BASEOFFSET = :6, CURRENTVOLATILITY = :7, BIDOFFSET = :8, ASKOFFSET = :9 WHERE INSTRUMENTID = :10"

#define STRATEGY_QUERY_SQL      "SELECT STRATEGYID,PRICINGSUGGESTIONID,PORTFOLIOID,STRATEGYTYPEID,ISALIVE,COMMENTS,PARAMETERS,LEVEL_,ISQUOTING,USEQUOTE,ISQUOTEDELETEREQUIRED from strategy"
#define STRATEGY_INSERT_SQL     "INSERT INTO strategy VALUES (:0, :1, :2, :3, :4, :5, :6, :7, :8, :9, :10) "
#define STRATEGY_UPDATE_SQL     "UPDATE strategy SET PRICINGSUGGESTIONID = :0, PORTFOLIOID = :1, STRATEGYTYPEID = :2, ISALIVE = :3, PARAMETERS = :4, COMMENTS= :5, LEVEL_=:6, ISQUOTING=:7, USEQUOTE=:8, ISQUOTEDELETEREQUIRED=:9 WHERE STRATEGYID = :10"

#define RISK_QUERY_SQL				"SELECT instrumentid,portfolioid,exchangeid,longposition,shortposition,skewcashdelta,skewcashgamma,vega,theta,slope,updatetime,marketpositionpnl,markettradingpnl,theoreticalpositionpnl,theoreticaltradingpnl,theoreticalvolatility,marketprice,theoreticalprice,theoreticalbaseprice, averagebuyprice, averagesellprice, intradaylongposition, intradayshortposition, resettime, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl from RISK"

#define POSITIONPRERESET_QUERY_SQL				"SELECT instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice from POSITIONPRERESET"
#define POSITIONPRORESET_QUERY_SQL				"SELECT instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice from POSITIONPRORESET"

#define RISK_INSERT_SQL				"INSERT INTO RISK VALUES (:0,:1,:2,:3,:4,:5,:6,:7,:8,strftime('%Y-%m-%d %H:%M:%f','now','localtime'),:9,:10,:11,:12,:13,:14,:15,:16,:17,:18,:19,:20,:21, :22)"
#define RISK_UPDATE_SQL				"UPDATE RISK SET longposition = :0, shortposition = :1, skewcashdelta = :2, skewcashgamma = :3, vega = :4, theta = :5, slope = :6, marketpositionpnl = :7, markettradingpnl = :8, theoreticalpositionpnl = :9, theoreticaltradingpnl = :10, theoreticalvolatility = :11, theoreticalprice = :12, theoreticalbaseprice = :13, updatetime = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), averagebuyprice = :14, averagesellprice = :15, intradaylongposition = :16, intradayshortposition = :17, resettime = :18, marketprice = :19  WHERE instrumentid = :20 AND portfolioid = :21 AND exchangeid = :22"

#define OLD_RISK_QUERY_SQL				"SELECT instrumentid,portfolioid,exchangeid,longposition,shortposition,skewcashdelta,skewcashgamma,vega,theta,slope,updatetime,marketpositionpnl,markettradingpnl,theoreticalpositionpnl,theoreticaltradingpnl,theoreticalvolatility,marketprice,theoreticalprice,theoreticalbaseprice, averagebuyprice, averagesellprice, intradaylongposition, intradayshortposition, resettime from OLDRISK WHERE resettime=:0"
#define OLD_RISK_INSERT_SQL				"INSERT INTO OLDRISK VALUES (:0,:1,:2,:3,:4,:5,:6,:7,:8,strftime('%Y-%m-%d %H:%M:%f','now','localtime'),:9,:10,:11,:12,:13,:14,:15,:16,:17,:18,:19,:20,:21, :22)"

#define VOLATILITYCURVE_QUERY_SQL	"SELECT curvename,curvetypeid,parameters,exchangeid,underlyingid,expdate,futurereferenceprice,minsigma,maxsigma,minspot,maxspot,isfuturereferencepricefixed,shouldautofitcurve,isapplied,shouldautofitoffset from VOLATILITYCURVE"
#define VOLATILITYCURVE_INSERT_SQL	"INSERT INTO VOLATILITYCURVE (curvename,curvetypeid, parameters, exchangeid, underlyingid, expdate,futurereferenceprice,minsigma,maxsigma,minspot,maxspot,isfuturereferencepricefixed,shouldautofitcurve,isapplied,shouldautofitoffset) VALUES (:0,:1,:2,:3,:4,:5,:6,:7,:8,:9,:10,:11,:12,:13,:14)"
#define VOLATILITYCURVE_UPDATE_SQL	"UPDATE VOLATILITYCURVE SET curvetypeid = :0, futurereferenceprice=:1, minsigma=:2,maxsigma=:3,minspot=:4,maxspot=:5,isfuturereferencepricefixed=:6,parameters = :7, exchangeid = :8, underlyingid =:9,expdate=:10,shouldautofitcurve=:11,isapplied=:12,shouldautofitoffset=:13 WHERE curvename=:14"

#define YIELDCURVE_UPDATE_SQL	"UPDATE yieldcurve SET pointnumber=:0, isavailable=:1, yieldcurve=:2, name=:3 WHERE id=:4"
#define YIELDCURVE_INSERT_SQL	"INSERT INTO yieldcurve (id, pointnumber, isavailable, name, yieldcurve) VALUES (:0, :1, :2, :3, :4)"
#define YIELDCURVE_QUERY_SQL	"SELECT id,pointnumber,isavailable,yieldcurve,name FROM yieldcurve"
#define YIELDCURVE_DELETE_ALL_SQL	"TRUNCATE TABLE yieldcurve"

#define NOTIFICATION_INSERT_SQL	"INSERT INTO notifications (id, server, type, message, timestp) VALUES (:0, :1, :2, :3, :4)"
#define	NOTIFICATION_QUERY_SQL	"SELECT id,server,type,message,timestp FROM notifications"

#define RISKCONTROLLERPARAMETERS_INSERT_OR_UPDATE_SQL	"INSERT INTO riskcontrollerparameters(relativepricelimit,absolutepricelimit,positionlimit,volumelimit,scope) VALUES(:1, :2, :3, :4, :5) ON CONFLICT(scope) DO UPDATE SET relativepricelimit=excluded.relativepricelimit,absolutepricelimit=excluded.absolutepricelimit,positionlimit=excluded.positionlimit, volumelimit=excluded.volumelimit"
#define RISKCONTROLLERPARAMETERS_QUERY_SQL	"SELECT relativepricelimit,absolutepricelimit,positionlimit,volumelimit,scope FROM riskcontrollerparameters"

using namespace std;
using namespace SQLite;

DatabaseManager::DatabaseManager()
{
    _isReady = false;
    _logger = log4cplus::Logger::getInstance(stringToTString("DatabaseManager"));
}

DatabaseManager::~DatabaseManager()
{
    cleanup();
}

bool DatabaseManager::initialize()
{
    try
    {
        _isReady = true;
        _mainThread = std::thread(&DatabaseManager::run, this);
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "数据库初始化失败，原因：" << ex.what());
        _isReady = false;
        return false;
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "数据库初始化失败！");
        _isReady = false;
        return false;
    }

    return true;
}

void DatabaseManager::run()
{

    while (isReady())
    {
        try
        {
            Trade trade;
            if (_tradesInsertQueue.try_dequeue(trade))
            {
                syncInsertTrade(trade);
            }
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "插入成交表失败，原因：" << ex.what());
        }
        try
        {
            Trade trade;
            if (_tradesUpdateQueue.try_dequeue(trade))
            {
                syncUpdateTrade(trade);
            }
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "更新成交表失败，原因：" << ex.what());
        }
        try
        {
            Risk risk;
            if (_risksUpsertQueue.try_dequeue(risk))
            {
                syncUpsertRisk(risk);
            }
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "Upsert Risk Failed:" << ex.what());
        }
		try
		{
			PositionRecord positionRecord;
			if (_positionsProResetUpsertQueue.try_dequeue(positionRecord))
			{
				syncUpsertPositionProReset(positionRecord);
			}
		}
		catch (exception &ex)
		{
			LOG4CPLUS_ERROR(_logger, "Upsert Position After Reset Failed:" << ex.what());
		}
        try
        {
            DatabaseInstrument ins;
            if (_instrumentsInsertQueue.try_dequeue(ins))
            {
                syncInsertInstrument(ins);
            }
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "插入合约表失败，原因：" << ex.what());
        }
        try
        {
            DatabaseInstrument ins;
            if (_instrumentsUpdateQueue.try_dequeue(ins))
            {
                syncUpdateInstrument(ins);
            }
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "更新合约表失败，原因：" << ex.what());
        }
    }
}

void DatabaseManager::cleanup()
{
    try
    {
        _isReady = false;

        if(_mainThread.joinable()){
            _mainThread.join();
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "数据库断开失败，原因：" << ex.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "数据库断开失败！");
    }

}

bool DatabaseManager::isReady() const
{
    return _isReady;
}

std::vector<Portfolio> DatabaseManager::queryAllPortfolios()
{
    std::vector<Portfolio> ret;
    try
    {
        Statement query(_db, PORTFOLIO_QUERY_SQL);
        while (query.executeStep())
        {
            Portfolio pf;
            pf.portfolioId = query.getColumn(0);
            pf.portfolioName = query.getColumn(1).getString();
            ret.push_back(pf);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询组合表失败，原因：" << ex.what());
    }
    return ret;
}

bool DatabaseManager::syncInsertPortfolio(Portfolio const& portfolio_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法插入投资组合，portfolio=[" << toString(portfolio_) << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        Statement query(_db, PORTFOLIO_INSERT_SQL);
        query.bind(":portfolioname", portfolio_.portfolioName);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入投资组合表[" << toString(portfolio_) << "]失败，原因：" << ex.what());
        return false;
    }
}

bool DatabaseManager::syncUpdatePortfolio(Portfolio const& portfolio_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法更新投资组合，portfolio=[" << toString(portfolio_) << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        Statement query(_db, PORTFOLIO_UPDATE_SQL);
        bind(query, portfolio_.portfolioName, portfolio_.portfolioId);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "更新投资组合表[" << toString(portfolio_) << "]失败，原因：" << ex.what());
        return false;
    }
}

bool DatabaseManager::insertTrade(Trade const& trade_)
{
    return _tradesInsertQueue.enqueue(trade_);
}

bool DatabaseManager::updateTrade(Trade const& trade_)
{
    return _tradesUpdateQueue.try_enqueue(trade_);
}

bool DatabaseManager::syncInsertTrade(Trade const& trade_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法插入成交，trade=[" << toString(trade_) << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        int index = 1;
        Statement query(_db, TRADES_INSERT_SQL);
        query.bind(index++, static_cast<long>(trade_.tradeId));
        query.bind(index++, trade_.instrumentId);
        query.bind(index++, trade_.longShort == LONG_ ? "L" : "S");
        query.bind(index++, trade_.volumeTraded);
        query.bind(index++, trade_.tradedPrice);
        query.bind(index++, trade_.tradedBasePrice);
        stringstream ss;
        ss << trade_.tradeTime / 10000000000 
            << '-' << setfill('0') << setw(2) << trade_.tradeTime % 10000000000 / 100000000  
            << '-' << setfill('0') << setw(2) << trade_.tradeTime % 100000000 / 1000000
            << ' ' << setfill('0') << setw(2) << trade_.tradeTime % 1000000 / 10000 
            << ':' << setfill('0') << setw(2) << trade_.tradeTime % 10000 / 100  \
            << ':' << setfill('0') << setw(2) << trade_.tradeTime % 100;
        query.bind(index++, ss.str());
        query.bind(index++, trade_.comments);
        query.bind(index++, trade_.portfolioId);
        query.bind(index++, trade_.orderId);
        query.bind(index++, trade_.isDeleted);
        query.bind(index++, "todo");
        query.bind(index++, trade_.strategyId);
        query.bind(index++, trade_.openClose);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入成交[" << toString(trade_) << "]失败，原因：" << ex.what());
        return false;
    }
}

bool DatabaseManager::syncUpdateTrade(Trade const& trade_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法更新成交，trade=[" << toString(trade_) << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        int index = 1;
        Statement query(_db, TRADES_UPDATE_SQL);
        query.bind(index++, trade_.volumeTraded);
        query.bind(index++, trade_.tradedPrice);
        query.bind(index++, trade_.comments);
        query.bind(index++, trade_.portfolioId);
        query.bind(index++, trade_.orderId);
        query.bind(index++, trade_.isDeleted);
        query.bind(index++, "todo");
        query.bind(index++, trade_.instrumentId);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "更新成交[" << toString(trade_) << "]失败，原因：" << ex.what());
        return false;
    }
}

std::vector<Trade> DatabaseManager::queryAllTrades()
{
    LOG4CPLUS_INFO(_logger, "开始查询所有成交！");
    Statement query(_db, TRADES_QUERY_SQL);
    return internalTradeQuery(query);
}

std::vector<Trade> DatabaseManager::internalTradeQuery(Statement &query_) const
{
    vector<Trade> ret;
    try
    {
        while (query_.executeStep())
        {
            int columnIndex = 0;
            Trade trade;
            trade.tradeId = query_.getColumn(columnIndex++).getInt64();
            trade.instrumentId = query_.getColumn(columnIndex++).getString();
            trade.longShort = query_.getColumn(columnIndex++).getString() == "L" ? LONG_ : SHORT_;
            trade.volumeTraded = query_.getColumn(columnIndex++);
            trade.tradedPrice = query_.getColumn(columnIndex++);
            trade.tradedBasePrice = query_.getColumn(columnIndex++);
            trade.tradeTime = stoi(query_.getColumn(columnIndex).getString().substr(0, 4)) * 10000000000
                + stoi(query_.getColumn(columnIndex).getString().substr(5, 2)) * 100000000
                + stoi(query_.getColumn(columnIndex).getString().substr(8, 2)) * 1000000
                + stoi(query_.getColumn(columnIndex).getString().substr(11, 2)) * 10000
                + stoi(query_.getColumn(columnIndex).getString().substr(14, 2)) * 100
                + stoi(query_.getColumn(columnIndex).getString().substr(17, 2));
			columnIndex += 3;
			strcpy(trade.comments, query_.getColumn(columnIndex++).getText());
            trade.portfolioId = query_.getColumn(columnIndex++);
            strcpy(trade.orderId, query_.getColumn(columnIndex++).getText());
            trade.isDeleted = query_.getColumn(columnIndex++).getInt();
            trade.strategyId = query_.getColumn(columnIndex++);
            trade.openClose = static_cast<OpenClose>(query_.getColumn(columnIndex++).getInt());
            ret.push_back(trade);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询成交表失败，原因：" << ex.what());
    }

    return ret;
}

std::vector<Trade> DatabaseManager::queryTradesByTime(string const& startDay_, string const& endDay_)
{
    try
    {
        LOG4CPLUS_INFO(_logger, "开始根据日期范围[" << startDay_ << "," << endDay_ << "]查询所有成交！");
        std::vector<Trade> result;
        string sql = TRADES_QUERY_SQL;
        sql += " WHERE createdtime >= :1 and createdtime <= :2";
        Statement query(_db, sql);
        query.bind(1, startDay_);
        query.bind(2, endDay_);
        return internalTradeQuery(query);
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询成交表失败，原因：" << ex.what());
    }
    return vector<Trade>();
}

bool DatabaseManager::syncInsertQuoteRequest(QuoteRequest const& quoteRequest_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入询价请求，QuoteRequest=[" << toString(quoteRequest_) << "]，因为数据库未就绪！");
		return false;
	}
	try
	{
		Statement query(_db, QUOTE_REQUEST_INSERT_SQL);
		query.bind(":instrumentid", quoteRequest_.instrumentId);
		query.bind(":quoterequestid", quoteRequest_.quoteRequestId);
		query.bind(":exchangetime", quoteRequest_.exchangeTime);
		query.bind(":responsedflag", quoteRequest_.responsedFlag ? "Y" : "N");
		query.bind(":internalquoterequestid", quoteRequest_.internalQuoteRequestId);
		query.exec();
		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入询价请求[" << toString(quoteRequest_) << "]失败，原因：" << ex.what());
		return false;
	}
}

bool DatabaseManager::syncUpdateQuoteRequest(QuoteRequest const& quoteRequest_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法更新询价请求，QuoteRequest=[" << toString(quoteRequest_) << "]，因为数据库未就绪！");
		return false;
	}
	try
	{
		int index = 1;
		Statement query(_db, QUOTE_REQUEST_UPDATE_SQL);
		query.bind(index++, quoteRequest_.responsedFlag ? "Y" : "N");
		query.bind(index++, quoteRequest_.internalQuoteRequestId);
		query.exec();
		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新询价请求[" << toString(quoteRequest_) << "]失败，原因：" << ex.what());
		return false;
	}
}

std::vector<QuoteRequest> DatabaseManager::queryQuoteRequestsByTime(std::string const& startDay_, std::string const& endDay_)
{
	try
	{
		LOG4CPLUS_INFO(_logger, "开始根据日期范围[" << startDay_ << "," << endDay_ << "]查询所有询价请求！");
		std::vector<QuoteRequest> result;
		string sql = QUOTE_REQUEST_QUERY_SQL;
		Statement query(_db, sql);
		query.bind(1, startDay_);
		query.bind(2, endDay_);
		return internalQuoteRequestQuery(query);
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询询价请求表失败，原因：" << ex.what());
	}
	return vector<QuoteRequest>();
}

std::vector<QuoteRequest> DatabaseManager::internalQuoteRequestQuery(SQLite::Statement &query_) const
{
	vector<QuoteRequest> ret;
	try
	{
		while (query_.executeStep())
		{
			int columnIndex = 0;
			QuoteRequest quoteRequest;
			strcpy(quoteRequest.instrumentId, query_.getColumn(columnIndex++).getText());
			strcpy(quoteRequest.quoteRequestId, query_.getColumn(columnIndex++).getText());
			strcpy(quoteRequest.exchangeTime, query_.getColumn(columnIndex++).getText());
			quoteRequest.responsedFlag = query_.getColumn(columnIndex++).getString() == "Y" ? true : false;
			strcpy(quoteRequest.internalQuoteRequestId, query_.getColumn(columnIndex++).getText());
			ret.push_back(quoteRequest);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询询价请求表失败，原因：" << ex.what());
	}

	return ret;
}

std::vector<DatabaseVolatilityCurve> DatabaseManager::queryAllVolatilityCurves()
{
    std::vector<DatabaseVolatilityCurve> ret;
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法查询波动率曲线表，因为数据库未就绪！");
        return ret;
    }
    string sql = VOLATILITYCURVE_QUERY_SQL;

    try
    {
        Statement query(_db, VOLATILITYCURVE_QUERY_SQL);
        while (query.executeStep())
        {
            int index = 0;
            DatabaseVolatilityCurve curve;
            curve.name = query.getColumn(index++).getString();
            curve.curveTypeId = static_cast<CurveTypeId>(query.getColumn(index++).getInt());
            curve.parameters = query.getColumn(index++).getString();
            curve.exchangeId = static_cast<ExchangeId>(query.getColumn(index++).getInt());
            curve.underlyingId = query.getColumn(index++).getString();
            curve.expDate = query.getColumn(index++).getInt64();
            curve.futureReferencePrice = query.getColumn(index++).getDouble();
            curve.minSigma = query.getColumn(index++).getDouble();
            curve.maxSigma = query.getColumn(index++).getDouble();
            curve.minSpot = query.getColumn(index++).getDouble();
            curve.maxSpot = query.getColumn(index++).getDouble();
            curve.isFutureReferencePriceFixed = query.getColumn(index++).getString() == "Y";
            curve.shouldAutoFitCurve = query.getColumn(index++).getString() == "Y";
            curve.isApplied = query.getColumn(index++).getString() == "Y";
            curve.shouldAutoFitOffset = query.getColumn(index++).getString() == "Y";
            ret.push_back(curve);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询波动率曲线表失败，原因：" << ex.what());
    }
    return ret;
}

bool DatabaseManager::syncInsertVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法插入波动率曲线，volatilitycurve=[" << volatilityCurve_.toString() << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        Statement query(_db, VOLATILITYCURVE_INSERT_SQL);
        int index = 1;
        query.bind(index++, volatilityCurve_.name);
        query.bind(index++, volatilityCurve_.curveTypeId);
        query.bind(index++, volatilityCurve_.parameters);
        query.bind(index++, volatilityCurve_.exchangeId);
        query.bind(index++, volatilityCurve_.underlyingId);
        query.bind(index++, volatilityCurve_.expDate);
        query.bind(index++, volatilityCurve_.futureReferencePrice);
        query.bind(index++, volatilityCurve_.minSigma);
        query.bind(index++, volatilityCurve_.maxSigma);
        query.bind(index++, volatilityCurve_.minSpot);
        query.bind(index++, volatilityCurve_.maxSpot);
        query.bind(index++, volatilityCurve_.isFutureReferencePriceFixed ? "Y" : "N");
        query.bind(index++, volatilityCurve_.shouldAutoFitCurve ? "Y" : "N");
        query.bind(index++, volatilityCurve_.isApplied ? "Y" : "N");
        query.bind(index++, volatilityCurve_.shouldAutoFitOffset ? "Y" : "N");
        query.exec();
        LOG4CPLUS_INFO(_logger, "插入波动曲线表[" << volatilityCurve_.toString() << "]成功！");
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入波动曲线表[" << volatilityCurve_.toString() << "]失败，原因：" << ex.what());
        return false;
    }
}

bool DatabaseManager::syncUpdateVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法更新波动率曲线，volatilitycurve=[" << volatilityCurve_.toString() << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        Statement query(_db, VOLATILITYCURVE_UPDATE_SQL);
        int index = 1;
        query.bind(index++, volatilityCurve_.curveTypeId);
        query.bind(index++, volatilityCurve_.futureReferencePrice);
        query.bind(index++, volatilityCurve_.minSigma);
        query.bind(index++, volatilityCurve_.maxSigma);
        query.bind(index++, volatilityCurve_.minSpot);
        query.bind(index++, volatilityCurve_.maxSpot);
        query.bind(index++, volatilityCurve_.isFutureReferencePriceFixed ? "Y" : "N");
        query.bind(index++, volatilityCurve_.parameters);
        query.bind(index++, volatilityCurve_.exchangeId);
        query.bind(index++, volatilityCurve_.underlyingId);
        query.bind(index++, volatilityCurve_.expDate);
        query.bind(index++, volatilityCurve_.shouldAutoFitCurve ? "Y" : "N");
        query.bind(index++, volatilityCurve_.isApplied ? "Y" : "N");
        query.bind(index++, volatilityCurve_.shouldAutoFitOffset ? "Y" : "N");
        query.bind(index++, volatilityCurve_.name);
        query.exec();
        LOG4CPLUS_INFO(_logger, "更新波动曲线表[" << volatilityCurve_.toString() << "]成功！");
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "更新波动曲线表[" << volatilityCurve_.toString() << "]失败，原因：" << ex.what());
        return false;
    }
}

bool DatabaseManager::upsertRisk(Risk const& risk_)
{
    if(_risksUpsertQueue.try_enqueue(risk_))
    {
        //LOG4CPLUS_DEBUG(_logger, "Risk enqueue succeeded:" << toString(risk_));
        return true;
    }
    else
    {
        LOG4CPLUS_DEBUG(_logger, "Risk enqueue failed:" << toString(risk_));
        return false;
    }
}

bool DatabaseManager::upsertPositionProReset(PositionRecord const& positionRecord_)
{
	if (_positionsProResetUpsertQueue.try_enqueue(positionRecord_))
	{
		//LOG4CPLUS_DEBUG(_logger, "Position after reset enqueue succeeded:" << toString(positionRecord_));
		return true;
	}
	else
	{
		LOG4CPLUS_DEBUG(_logger, "Position after reset enqueue failed:" << toString(positionRecord_));
		return false;
	}
}

bool DatabaseManager::deletePositionProReset()
{
	static const string deletePositionProResetStatement = "DELETE FROM POSITIONPRORESET";
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法清空重置后持仓表, 因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, deletePositionProResetStatement);
		query.exec();
		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "无法清空重置后持仓表, reason：" << ex.what());
	}
	return ret;
}

bool DatabaseManager::syncUpsertRisk(Risk const& risk_)
{
    static const string riskUpsertStatement = "INSERT INTO RISK (instrumentid, portfolioid, exchangeid, longposition, skewcashdelta, skewcashgamma, vega, theta, slope, updatetime, shortposition, marketpositionpnl, markettradingpnl, theoreticalpositionpnl, theoreticaltradingpnl,theoreticalvolatility, theoreticalprice, theoreticalbaseprice, averagebuyprice, averagesellprice, intradaylongposition, intradayshortposition, resettime, marketprice, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :skewcashdelta, :skewcashgamma, :vega, :theta, :slope, strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :shortposition, :marketpositionpnl, :markettradingpnl, :theoreticalpositionpnl, :theoreticaltradingpnl, :theoreticalvolatility, :theoreticalprice, :theoreticalbaseprice, :averagebuyprice, :averagesellprice, :intradaylongposition, :intradayshortposition, :resettime, :marketprice, :theoreticalbeforeresetpositionpnl, :theoreticalafterresettradingpnl) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, skewcashdelta=excluded.skewcashdelta, skewcashgamma=excluded.skewcashgamma, vega=excluded.vega, theta=excluded.theta, slope=excluded.slope, updatetime=excluded.updatetime, shortposition=excluded.shortposition, marketpositionpnl=excluded.marketpositionpnl, markettradingpnl=excluded.markettradingpnl, theoreticalpositionpnl=excluded.theoreticalpositionpnl, theoreticalvolatility=excluded.theoreticalvolatility, theoreticalprice=excluded.theoreticalprice, theoreticalbaseprice=excluded.theoreticalbaseprice, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, intradaylongposition=excluded.intradaylongposition, intradayshortposition=excluded.intradayshortposition, resettime=excluded.resettime, marketprice=excluded.marketprice, theoreticalbeforeresetpositionpnl=excluded.theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl=excluded.theoreticalafterresettradingpnl";
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法插入风险表，risk=[" << toString(risk_) << "]，因为数据库未就绪！");
        return false;
    }
    bool ret = false;
    try
    {
        Statement query(_db, riskUpsertStatement);
        query.bind(":instrumentid", risk_.instrumentId);
        query.bind(":portfolioid", risk_.portfolioId);
        query.bind(":exchangeid", to_string(risk_.exchangeId));
        query.bind(":longposition", risk_.longPosition);
        query.bind(":skewcashdelta", risk_.skewCashDelta);
        query.bind(":skewcashgamma", risk_.skewCashGamma);
        query.bind(":vega", risk_.vega);
        query.bind(":theta", risk_.theta);
        query.bind(":slope", risk_.slope);
        query.bind(":shortposition", risk_.shortPosition);
        query.bind(":marketpositionpnl", risk_.marketPositionPnL);
        query.bind(":markettradingpnl", risk_.marketTradingPnL);
        query.bind(":theoreticalpositionpnl", risk_.theoreticalPositionPnL);
        query.bind(":theoreticaltradingpnl", risk_.theoreticalTradingPnL);
        query.bind(":theoreticalvolatility", risk_.theoreticalVolatility);
        query.bind(":theoreticalprice", risk_.theoreticalPrice);
        query.bind(":theoreticalbaseprice", risk_.theoreticalBasePrice);
        query.bind(":averagebuyprice", risk_.averageBuyPrice);
        query.bind(":averagesellprice", risk_.averageSellPrice);
        query.bind(":intradaylongposition", risk_.intradayLongPosition);
        query.bind(":intradayshortposition", risk_.intradayShortPosition);
        query.bind(":resettime", risk_.resetTime);
        query.bind(":marketprice", risk_.marketPrice);
        query.bind(":theoreticalbeforeresetpositionpnl", risk_.theoreticalBeforeResetPositionPnL);
        query.bind(":theoreticalafterresettradingpnl", risk_.theoreticalAfterResetTradingPnL);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Upsert risk[" << toString(risk_) << "] failed，reason：" << ex.what());
    }
    return ret;
}

bool DatabaseManager::syncUpsertPositionPreReset(PositionRecord const& positionRecord_)
{
	static const string positionPreResetUpsertStatement = "INSERT INTO POSITIONPRERESET (instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :shortposition, :averagebuyprice, :averagesellprice, :updatetime, :theoreticalprice) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, shortposition=excluded.shortposition, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, updatetime=excluded.updatetime, theoreticalprice=excluded.theoreticalprice";
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入重置前持仓表，position=[" << toString(positionRecord_) << "]，因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, positionPreResetUpsertStatement);
		query.bind(":instrumentid", positionRecord_.instrumentId);
		query.bind(":portfolioid", positionRecord_.portfolioId);
		query.bind(":exchangeid", to_string(positionRecord_.exchangeId));
		query.bind(":longposition", positionRecord_.longPosition);
		query.bind(":shortposition", positionRecord_.shortPosition);
		query.bind(":averagebuyprice", positionRecord_.averageBuyPrice);
		query.bind(":averagesellprice", positionRecord_.averageSellPrice);
		query.bind(":updatetime", positionRecord_.updateTime);
		query.bind(":theoreticalprice", positionRecord_.theoreticalPrice);
		query.exec();
		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert position before reset[" << toString(positionRecord_) << "] failed, reason：" << ex.what());
	}
	return ret;
}

bool DatabaseManager::syncUpsertPositionProReset(PositionRecord const& positionRecord_)
{
	static const string positionProResetUpsertStatement = "INSERT INTO POSITIONPRORESET (instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :shortposition, :averagebuyprice, :averagesellprice, :updatetime, :theoreticalprice) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, shortposition=excluded.shortposition, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, updatetime=excluded.updatetime, theoreticalprice=excluded.theoreticalprice";
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入重置后持仓表，position=[" << toString(positionRecord_) << "]，因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, positionProResetUpsertStatement);
		query.bind(":instrumentid", positionRecord_.instrumentId);
		query.bind(":portfolioid", positionRecord_.portfolioId);
		query.bind(":exchangeid", to_string(positionRecord_.exchangeId));
		query.bind(":longposition", positionRecord_.longPosition);
		query.bind(":shortposition", positionRecord_.shortPosition);
		query.bind(":averagebuyprice", positionRecord_.averageBuyPrice);
		query.bind(":averagesellprice", positionRecord_.averageSellPrice);
		query.bind(":updatetime", positionRecord_.updateTime);
		query.bind(":theoreticalprice", positionRecord_.theoreticalPrice);
		query.exec();
		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert position after reset[" << toString(positionRecord_) << "] failed, reason：" << ex.what());
	}
	return ret;
}

std::vector<Risk> DatabaseManager::queryAllRisks()
{
    std::vector<Risk> ret;
    try
    {
        Statement query(_db, RISK_QUERY_SQL);
        while (query.executeStep())
        {
            Risk risk;
            STRCPY(risk.instrumentId, query.getColumn(0).getText());
            risk.portfolioId = query.getColumn(1).getInt();
            risk.exchangeId = static_cast<ExchangeId>(query.getColumn(2).getInt());
            risk.longPosition = query.getColumn(3).getInt();
            risk.shortPosition = query.getColumn(4).getInt();
            risk.skewCashDelta = query.getColumn(5).getDouble();
            risk.skewCashGamma = query.getColumn(6).getDouble();
            risk.vega = query.getColumn(7).getDouble();
            risk.theta = query.getColumn(8).getDouble();
            risk.slope = query.getColumn(9).getDouble();
            istringstream ss(query.getColumn(10).getString());
            std::tm tm = {};
            ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
            risk.updateTime = (uint64_t)mktime(&tm);
            risk.marketPositionPnL = query.getColumn(11).getDouble();
            risk.marketTradingPnL = query.getColumn(12).getDouble();
            risk.theoreticalPositionPnL = query.getColumn(13).getDouble();
            risk.theoreticalTradingPnL = query.getColumn(14).getDouble();
            risk.theoreticalVolatility = query.getColumn(15).getDouble();
            risk.marketPrice = query.getColumn(16).getDouble();
            risk.theoreticalPrice = query.getColumn(17).getDouble();
            risk.theoreticalBasePrice = query.getColumn(18).getDouble();
            risk.averageBuyPrice = query.getColumn(19).getDouble();
            risk.averageSellPrice = query.getColumn(20).getDouble();
            risk.intradayLongPosition = query.getColumn(21).getDouble();
            risk.intradayShortPosition = query.getColumn(22).getDouble();
            STRCPY(risk.resetTime, query.getColumn(23).getText());
			risk.theoreticalBeforeResetPositionPnL = query.getColumn(24).getDouble();
			risk.theoreticalAfterResetTradingPnL = query.getColumn(25).getDouble();
            ret.push_back(risk);
        }

    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询风险表失败，原因：" << ex.what());
    }
    return ret;
}

std::vector<PositionRecord> DatabaseManager::queryAllPositionsPreReset()
{
	std::vector<PositionRecord> ret;
	try
	{
		Statement query(_db, POSITIONPRERESET_QUERY_SQL);
		while (query.executeStep())
		{
			PositionRecord positionRecord;
			STRCPY(positionRecord.instrumentId, query.getColumn(0).getText());
			positionRecord.portfolioId = query.getColumn(1).getInt();
			positionRecord.exchangeId = static_cast<ExchangeId>(query.getColumn(2).getInt());
			positionRecord.longPosition = query.getColumn(3).getInt();
			positionRecord.shortPosition = query.getColumn(4).getInt();
			positionRecord.averageBuyPrice = query.getColumn(5).getDouble();
			positionRecord.averageSellPrice = query.getColumn(6).getDouble();
			STRCPY(positionRecord.updateTime, query.getColumn(7).getText());
			positionRecord.theoreticalPrice = query.getColumn(8).getDouble();
			ret.push_back(positionRecord);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询重置前持仓表失败，原因：" << ex.what());
	}
	return ret;
}

std::vector<PositionRecord> DatabaseManager::queryAllPositionsProReset()
{
	std::vector<PositionRecord> ret;
	try
	{
		Statement query(_db, POSITIONPRORESET_QUERY_SQL);
		while (query.executeStep())
		{
			PositionRecord positionRecord;
			STRCPY(positionRecord.instrumentId, query.getColumn(0).getText());
			positionRecord.portfolioId = query.getColumn(1).getInt();
			positionRecord.exchangeId = static_cast<ExchangeId>(query.getColumn(2).getInt());
			positionRecord.longPosition = query.getColumn(3).getInt();
			positionRecord.shortPosition = query.getColumn(4).getInt();
			positionRecord.averageBuyPrice = query.getColumn(5).getDouble();
			positionRecord.averageSellPrice = query.getColumn(6).getDouble();
			STRCPY(positionRecord.updateTime, query.getColumn(7).getText());
			positionRecord.theoreticalPrice = query.getColumn(8).getDouble();
			ret.push_back(positionRecord);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询重置后持仓表失败，原因：" << ex.what());
	}
	return ret;
}

bool DatabaseManager::syncInsertOldRisk(Risk const& risk_)
{
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "无法插入历史风险表，risk=[" << toString(risk_) << "]，因为数据库未就绪！");
        return false;
    }
    try
    {
        Statement query(_db, VOLATILITYCURVE_UPDATE_SQL);
        int index = 1;
        query.bind(index++, risk_.instrumentId);
        query.bind(index++, risk_.portfolioId);
        query.bind(index++, to_string(risk_.exchangeId));
        query.bind(index++, risk_.longPosition);
        query.bind(index++, risk_.skewCashDelta);
        query.bind(index++, risk_.skewCashGamma);
        query.bind(index++, risk_.vega);
        query.bind(index++, risk_.theta);
        query.bind(index++, risk_.slope);
        query.bind(index++, risk_.shortPosition);
        query.bind(index++, risk_.marketPositionPnL);
        query.bind(index++, risk_.marketTradingPnL);
        query.bind(index++, risk_.theoreticalPositionPnL);
        query.bind(index++, risk_.theoreticalTradingPnL);
        query.bind(index++, risk_.theoreticalVolatility);
        query.bind(index++, risk_.marketPrice);
        query.bind(index++, risk_.theoreticalPrice);
        query.bind(index++, risk_.theoreticalBasePrice);
        query.bind(index++, risk_.averageBuyPrice);
        query.bind(index++, risk_.averageSellPrice);
        query.bind(index++, risk_.intradayLongPosition);
        query.bind(index++, risk_.intradayShortPosition);
        query.bind(index++, risk_.resetTime);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入历史风险表[" << toString(risk_) << "]失败，原因：" << ex.what());
        return false;
    }
}

std::vector<Risk> DatabaseManager::queryOldRisks(std::string time_)
{
    std::vector<Risk> ret;
    string sql = OLD_RISK_QUERY_SQL;
    try
    {
        Statement query(_db, OLD_RISK_QUERY_SQL);
        while (query.executeStep())
        {
            Risk risk;
            STRCPY(risk.instrumentId, query.getColumn(1).getText());
            risk.portfolioId = query.getColumn(2).getInt();
            risk.exchangeId = (ExchangeId)stoi(query.getColumn(3).getString());
            risk.longPosition = query.getColumn(4).getInt();
            risk.shortPosition = query.getColumn(5).getInt();
            risk.skewCashDelta = query.getColumn(6).getDouble();
            risk.skewCashGamma = query.getColumn(7).getDouble();
            risk.vega = query.getColumn(8).getDouble();
            risk.theta = query.getColumn(9).getDouble();
            risk.slope = query.getColumn(10).getDouble();
            istringstream ss(query.getColumn(11).getString());
            std::tm tm = {};
            ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
            risk.updateTime = (uint64_t)mktime(&tm);
            risk.marketPositionPnL = query.getColumn(12).getDouble();
            risk.marketTradingPnL = query.getColumn(13).getDouble();
            risk.theoreticalPositionPnL = query.getColumn(14).getDouble();
            risk.theoreticalTradingPnL = query.getColumn(15).getDouble();
            risk.theoreticalVolatility = query.getColumn(16).getDouble();
            risk.marketPrice = query.getColumn(17).getDouble();
            risk.theoreticalPrice = query.getColumn(18).getDouble();
            risk.theoreticalBasePrice = query.getColumn(19).getDouble();
            risk.averageBuyPrice = query.getColumn(20).getDouble();
            risk.averageSellPrice = query.getColumn(21).getDouble();
            risk.intradayLongPosition = query.getColumn(22).getDouble();
            risk.intradayShortPosition = query.getColumn(23).getDouble();
            STRCPY(risk.resetTime, query.getColumn(24).getText());
            ret.push_back(risk);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询历史风险表失败，原因：" << ex.what());
    }

    return ret;
}

bool DatabaseManager::translateInstrument(Instrument const& instrument_, DatabaseInstrument& dbins_)
{
    dbins_.instrumentId = instrument_.instrumentId;
    dbins_.instrumentname = instrument_.instrumentName;
    dbins_.exchangeId = to_string(instrument_.exchangeId);
    dbins_.expiryDate = expiryDateToLong(instrument_.expDate);
    switch (instrument_.isCall)
    {
        case CALL:
            dbins_.kind = "Call";
            break;
        case PUT:
            dbins_.kind = "Put";
            break;
        case NOT_APPLICABLE:
            dbins_.kind = "NA";
            break;
        default:
            break;
    }
    dbins_.multiplier = instrument_.instrumentMultiplier;
    dbins_.strike = instrument_.strike;
    dbins_.underlyingid = instrument_.underlyingId;
    dbins_.longposition = instrument_.totalLongPosition;
    dbins_.shortposition = instrument_.totalShortPosition;
    dbins_.precloseprice = to_string(instrument_.preclosePrice);
    dbins_.presettleprice = to_string(instrument_.presettlePrice);
    dbins_.minTick = instrument_.minimumTick;
    dbins_.baseinstrumentid = instrument_.baseInstrumentId;
    //dbins_.baseoffset = instrument_.baseOffset;
    dbins_.theoreticalvolatility = instrument_.theoreticalVolatility;
    dbins_.offsetadjustment = instrument_.offsetAdjustment;
    dbins_.volatilityadjustment = instrument_.volatilityAdjustment;
    dbins_.bidoffset = instrument_.bidOffset;
    dbins_.askoffset = instrument_.askOffset;
    dbins_.maxRetries = toString(instrument_.maxRetries);

    dbins_.bidsidetradesallowed = toString(instrument_.bidSideTradesAllowed);
    dbins_.asksidetradesallowed = toString(instrument_.askSideTradesAllowed);
	dbins_.bidsidetradesautoclearallowed = toString(instrument_.bidSideTradesAutoClearAllowed);
	dbins_.asksidetradesautoclearallowed = toString(instrument_.askSideTradesAutoClearAllowed);
    dbins_.sensitivity = toString(instrument_.sensitivity);
    dbins_.lots = toString(instrument_.lots);
    dbins_.volatilitybidspread = toString(instrument_.volatilityBidSpread);
    dbins_.volatilityaskspread = toString(instrument_.volatilityAskSpread);
    dbins_.basebidspread = toString(instrument_.baseBidSpread);
    dbins_.baseaskspread = toString(instrument_.baseAskSpread);
    dbins_.bidSideTradingFlag = toString(instrument_.bidSideTradingFlag);
    dbins_.askSideTradingFlag = toString(instrument_.askSideTradingFlag);
    dbins_.todayShortPosition = instrument_.todayShortPosition;
    dbins_.optionPricingModel = instrument_.optionPricingModel;
	if (instrument_.pYieldCurveClass != nullptr)
	{
		dbins_.yieldcurveId = instrument_.pYieldCurveClass->yieldCurveId;
	}
	else
	{
		dbins_.yieldcurveId = -1;
	}
    dbins_.baseInstrumentMultiplier = instrument_.baseInstrumentMultiplier;
    dbins_.platformId = instrument_.platformId;
    dbins_.instrumentType = instrument_.instrumentType;
    dbins_.consolidatorType = instrument_.pInstrumentConsolidator ? instrument_.pInstrumentConsolidator->getType() : ConsolidatorType::NoConsolidator;
    dbins_.childInstruments = instrument_.pInstrumentConsolidator ? toString(instrument_.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) : "";
    dbins_.minVolume = instrument_.minVolume;
    dbins_.isResponding = instrument_.isResponding;
    dbins_.obligatedResponseSec = instrument_.obligatedResponseSec.count();
	dbins_.maxResponseDelaySec = instrument_.maxResponseDelaySec.count();
	dbins_.totalCancelCount = instrument_.totalCancelCount;
	dbins_.maxTotalCancelCount = instrument_.maxTotalCancelCount;
	dbins_.totalSendCount = instrument_.totalSendCount;
	dbins_.selfOrderSentVolume = instrument_.selfOrderSentVolume;
	dbins_.statisticTradingDay = instrument_.statisticTradingDay;
	dbins_.obligationFullfilCount = instrument_.obligationFullfilCount;
	dbins_.obligationCheckCount = instrument_.obligationCheckCount;
    dbins_.targetPosition = instrument_.targetPosition;

    return true;
}

bool DatabaseManager::updateInstrument(Instrument const& instrument_)
{
    DatabaseInstrument dbInstrument;
    if (!translateInstrument(instrument_, dbInstrument)) 
    {
        LOG4CPLUS_ERROR(_logger, "更新合约时将合约转化为数据库合约类失败...");
        return false;
    }
    if (!_instrumentsUpdateQueue.try_enqueue(dbInstrument))
    {
        LOG4CPLUS_ERROR(_logger, "更新合约时数据库合约enqueue失败, queue size=" << _instrumentsUpdateQueue.size_approx());
        return false;
    }
    return true;

}

bool DatabaseManager::insertInstrument(Instrument const& instrument_)
{
    DatabaseInstrument dbInstrument;
    if (!translateInstrument(instrument_, dbInstrument)) 
    {
        LOG4CPLUS_ERROR(_logger, "更新合约时将合约转化为数据库合约类失败...");
        return false;
    }
    if (!_instrumentsInsertQueue.enqueue(dbInstrument))
    {
        LOG4CPLUS_ERROR(_logger, "Failed Allocating Memory...");
        return false;
    }
    return true;
}


bool DatabaseManager::syncInsertInstrument(Instrument const& instrument_)
{
    DatabaseInstrument dbInstrument;
    if (!translateInstrument(instrument_, dbInstrument)) return false;
    return syncInsertInstrument(dbInstrument);
}
bool DatabaseManager::syncInsertInstrument(DatabaseInstrument const& dbInstrument_)
{
    try
    {
        Statement query(_db, INSTRUMENT_INSERT_SQL);
        query.bind(":instrumentId", dbInstrument_.instrumentId);
        query.bind(":instrumentname", dbInstrument_.instrumentname);
        query.bind(":expirydate", dbInstrument_.expiryDate);
        query.bind(":kind", dbInstrument_.kind);
        query.bind(":strike", dbInstrument_.strike);
        query.bind(":multiplier", dbInstrument_.multiplier);
        query.bind(":underlyingid", dbInstrument_.underlyingid);
        query.bind(":longposition", dbInstrument_.longposition);
        query.bind(":precloseprice", dbInstrument_.precloseprice);
        query.bind(":minTick", dbInstrument_.minTick);
        query.bind(":strategyId", dbInstrument_.strategyId);
        query.bind(":exchangeId", dbInstrument_.exchangeId);
        query.bind(":shortposition", dbInstrument_.shortposition);
        query.bind(":presettleprice", dbInstrument_.presettleprice);
        query.bind(":bidsidetradesallowed", dbInstrument_.bidsidetradesallowed);
        query.bind(":asksidetradesallowed", dbInstrument_.asksidetradesallowed);
        query.bind(":sensitivity", dbInstrument_.sensitivity);
        query.bind(":lots", dbInstrument_.lots);
        query.bind(":pricesuggestor", dbInstrument_.pricesuggestor);
        query.bind(":volatilitybidspread", dbInstrument_.volatilitybidspread);
        query.bind(":volatilityaskspread", dbInstrument_.volatilityaskspread);
        query.bind(":basebidspread", dbInstrument_.basebidspread);
        query.bind(":baseaskspread", dbInstrument_.baseaskspread);
        //query.bind(":baseoffset", dbInstrument_.baseoffset);
        query.bind(":theoreticalvolatility", dbInstrument_.theoreticalvolatility);
        query.bind(":offsetadjustment", dbInstrument_.offsetadjustment);
        query.bind(":volatilityadjustment", dbInstrument_.volatilityadjustment);
        query.bind(":bidoffset", dbInstrument_.bidoffset);
        query.bind(":askoffset", dbInstrument_.askoffset);
        query.bind(":baseinstrumentid", dbInstrument_.baseinstrumentid);
        query.bind(":instrumenttype", static_cast<int>(dbInstrument_.instrumentType));
        query.bind(":consolidatortype", static_cast<int>(dbInstrument_.consolidatorType));
        query.bind(":childinstruments", dbInstrument_.childInstruments);
        query.bind(":isdeleted", "N");
        query.bind(":platformid", dbInstrument_.platformId);
        query.bind(":minvolume", dbInstrument_.minVolume);
        query.bind(":isresponding", dbInstrument_.isResponding);
        query.bind(":obligatedresponsesec", dbInstrument_.obligatedResponseSec);
		query.bind(":maxresponsedelaysec", dbInstrument_.maxResponseDelaySec);
		query.bind(":totalcancelcount", dbInstrument_.totalCancelCount);
		query.bind(":maxtotalcancelcount", dbInstrument_.maxTotalCancelCount);
		query.bind(":bidsidetradesautoclearallowed", dbInstrument_.bidsidetradesautoclearallowed);
		query.bind(":asksidetradesautoclearallowed", dbInstrument_.asksidetradesautoclearallowed);
		query.bind(":totalsendcancelcount", dbInstrument_.totalSendCount);
		query.bind(":selfordersentvolumetoday", dbInstrument_.selfOrderSentVolume);
		query.bind(":statistictradingday", dbInstrument_.statisticTradingDay);
		query.bind(":obligationfullfilcount", dbInstrument_.obligationFullfilCount);
		query.bind(":obligationcheckcount", dbInstrument_.obligationCheckCount);
        query.bind(":target_position", dbInstrument_.targetPosition);
        query.exec();
        
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入合约失败，原因：" << ex.what());
    }
    return false;

}
bool DatabaseManager::syncDeleteInstrument(Instrument const& instrument_)
{
    try
    {
        Statement query(_db, INSTRUMENT_DELETE_SQL);
        query.bind(":instrumentid", instrument_.instrumentId);
        query.bind(":exchangeid", static_cast<int>(instrument_.exchangeId));
        query.bind(":platformid", static_cast<int>(instrument_.platformId));
        query.exec();
        
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "同步删除合约失败，原因：" << ex.what());
    }
    return false;

}
bool DatabaseManager::syncUpdateInstrument(Instrument const& instrument_)
{
    DatabaseInstrument dbInstrument;
    if (!translateInstrument(instrument_, dbInstrument)) return false;
    return syncUpdateInstrument(dbInstrument);    
}
bool DatabaseManager::syncUpdateInstrument(DatabaseInstrument const& dbInstrument_)
{
    bool ret = false;
    try
    {
        Statement query(_db, INSTRUMENT_UPDATE_SQL);
        int index = 1;
        query.bind(index++, dbInstrument_.instrumentname);
        query.bind(index++, dbInstrument_.expiryDate);
        query.bind(index++, dbInstrument_.kind);
        query.bind(index++, dbInstrument_.strike);
        query.bind(index++, dbInstrument_.multiplier);
        query.bind(index++, dbInstrument_.underlyingid);
        query.bind(index++, dbInstrument_.longposition);
        query.bind(index++, dbInstrument_.precloseprice);
        query.bind(index++, dbInstrument_.minTick);
        query.bind(index++, dbInstrument_.shortposition);
        query.bind(index++, dbInstrument_.presettleprice);
        query.bind(index++, dbInstrument_.bidsidetradesallowed);
        query.bind(index++, dbInstrument_.asksidetradesallowed);
        query.bind(index++, dbInstrument_.sensitivity);
        query.bind(index++, dbInstrument_.lots);
        query.bind(index++, dbInstrument_.volatilitybidspread);
        query.bind(index++, dbInstrument_.volatilityaskspread);
        query.bind(index++, dbInstrument_.basebidspread);
        query.bind(index++, dbInstrument_.baseaskspread);
        //query.bind(index++, dbInstrument_.baseoffset);
        query.bind(index++, dbInstrument_.theoreticalvolatility);
        query.bind(index++, dbInstrument_.offsetadjustment);
        query.bind(index++, dbInstrument_.volatilityadjustment);
        query.bind(index++, dbInstrument_.bidoffset);
        query.bind(index++, dbInstrument_.askoffset);
        query.bind(index++, dbInstrument_.baseinstrumentid);
        query.bind(index++, dbInstrument_.maxRetries);
        query.bind(index++, dbInstrument_.bidSideTradingFlag);
        query.bind(index++, dbInstrument_.askSideTradingFlag);
        query.bind(index++, static_cast<int>(dbInstrument_.optionPricingModel));
        query.bind(index++, dbInstrument_.yieldcurveId);
        query.bind(index++, dbInstrument_.baseInstrumentMultiplier);
        query.bind(index++, static_cast<int>(dbInstrument_.instrumentType));
        query.bind(index++, static_cast<int>(dbInstrument_.consolidatorType));
        query.bind(index++, dbInstrument_.childInstruments);
        query.bind(index++, dbInstrument_.minVolume);
        query.bind(index++, dbInstrument_.isResponding);
        query.bind(index++, dbInstrument_.obligatedResponseSec);
        query.bind(index++, dbInstrument_.maxResponseDelaySec);
        query.bind(index++, dbInstrument_.totalCancelCount);
        query.bind(index++, dbInstrument_.maxTotalCancelCount);
        query.bind(index++, dbInstrument_.bidsidetradesautoclearallowed);
        query.bind(index++, dbInstrument_.asksidetradesautoclearallowed);
        query.bind(index++, dbInstrument_.totalSendCount);
        query.bind(index++, dbInstrument_.selfOrderSentVolume);
        query.bind(index++, dbInstrument_.statisticTradingDay);
        query.bind(index++, dbInstrument_.obligationFullfilCount);
        query.bind(index++, dbInstrument_.obligationCheckCount);
        query.bind(index++, dbInstrument_.targetPosition);

        query.bind(index++, dbInstrument_.instrumentId);
        query.bind(index++, dbInstrument_.exchangeId);
        query.bind(index++, static_cast<int>(dbInstrument_.platformId));

        query.exec();
        
        ret = true;
    }
    catch (exception &ex)
    {
        ret = false;
        LOG4CPLUS_ERROR(_logger, "更新合约失败，原因：" << ex.what());
    }

    return ret;
}

bool DatabaseManager::syncInsertOrUpdateInstrumentBaseInfo(std::vector<Instrument> const& instruments_)
{
    if (!isReady()) return false;
    bool ret = false;
    try
    {
        Statement query(_db, INSTRUMENT_BASEINFO_INSERT_OR_UPDATE_SQL);
        Transaction transaction(_db);

        for (auto const& instrument : instruments_)
        {
            int index = 1;
            if (strcmp(instrument.instrumentId, "") == 0 || instrument.exchangeId == UNKNOWN_EXCHANGE)
                continue;
            query.bind(index++, instrument.instrumentName);
            query.bind(index++, expiryDateToLong(instrument.expDate));
            query.bind(index++, instrument.isCall == CALL ? "Call" : (instrument.isCall == PUT ? "Put" : "NA"));
            query.bind(index++, instrument.strike);
            query.bind(index++, instrument.instrumentMultiplier);
            query.bind(index++, instrument.underlyingId);
            query.bind(index++, instrument.totalLongPosition);
            query.bind(index++, instrument.preclosePrice);
            query.bind(index++, instrument.minimumTick);
            query.bind(index++, instrument.totalShortPosition);
            query.bind(index++, instrument.presettlePrice);
            query.bind(index++, instrument.instrumentId);
            query.bind(index++, to_string(instrument.exchangeId));
            query.bind(index++, instrument.upperLimit);
            query.bind(index++, instrument.lowerLimit);
            query.bind(index++, instrument.todayLongPosition);
            query.bind(index++, instrument.todayShortPosition);
            query.bind(index++, static_cast<int>(instrument.instrumentType));
            query.bind(index++, static_cast<int>(instrument.platformId));
            query.exec();
            query.reset();
        }
        transaction.commit();
        return true;
    }
    catch (exception &ex)
    {
        ret = false;
        LOG4CPLUS_ERROR(_logger, "下载新合约信息更新至数据库时出错, 原因：" << ex.what());
    }

    return ret;

}

bool DatabaseManager::syncCleanupExpiredInstruments(ExpiryDateType currentDate_)
{
    bool result = false;
    try
    {
        Statement query(_db, "DELETE FROM instrument WHERE expirydate <> 0 AND expirydate < :1");
        query.bind(1, expiryDateToLong(currentDate_));
        query.exec();
        result = true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "清空过期合约失败，原因：" << ex.what());
        result = false;
    }
    return result;
}

std::map<PlatformId, std::map<ExchangeId, std::vector<std::string>>> DatabaseManager::queryAllPlatformExchangeAndUnderlyings()
{
    map<PlatformId, map<ExchangeId, vector<string>>> returnValue;
    try
    {
        Statement query(_db, "SELECT DISTINCT platformid, exchangeid, underlyingid FROM instrument");
        while (query.executeStep())
        {
            returnValue[static_cast<PlatformId>(query.getColumn(0).getInt())][static_cast<ExchangeId>(query.getColumn(1).getInt())].push_back(query.getColumn(2).getString());
        }
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "获取交易所及标的信息时出错，错误原因: " << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "获取交易所及标的信息时出错，错误原因: 无.");
    }
    return returnValue;
}

bool DatabaseManager::activateInstruments(InstrumentFilteringCondition condition_)
{
    try
    {
        string sqlString = "UPDATE instrument SET isdeleted = 'N' WHERE platformid = :0 AND exchangeid = :1 AND underlyingid=:2";
        Statement query(_db, sqlString);
        int index = 1;
        query.bind(index++, to_string((int)condition_.platformId));
        query.bind(index++, to_string((int)condition_.exchangeId));
        query.bind(index++, condition_.underlyingId);
        query.exec();
        return true;
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "激活合约时出错，错误原因: " << e.what() << ", Condition=" << toString(condition_));
        return false;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "激活合约时出错，错误原因: 无." << "Condition=" << toString(condition_));
        return false;
    }
}

bool DatabaseManager::deactivateInstruments(vector<string> const& instrumentIds_)
{
    stringstream ss;
    ss << "UPDATE instrument SET isdeleted = 'Y' WHERE instrumentid IN (";
    int count = 0;
    for (auto const& instrumentId : instrumentIds_)
    {
        if (count++ > 0)
            ss << ",";
        ss << "'"<< instrumentId << "' ";
    }
    ss << ")";
    try
    {
        Statement query(_db, ss.str());
        query.exec();
        return true;
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "反激活合约时出错，错误原因: " << e.what() << ", SQL语句为:" << ss.str());
        return false;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "反激活合约时出错，错误原因: 无" << ", SQL语句为:" << ss.str());
        return false;
    }
    return false;
}

ExpirySetting DatabaseManager::queryExpiryByPrimaryKey(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_)
{
	try
	{
		ExpirySetting result;
		string sql = EXPIRIES_QUERY_SQL;
		sql += " WHERE exchangeid = :1 and underlyingid = :2 and expirydate = :3";
		Statement query(_db, sql);
		query.bind(1, exchangeId_);
		query.bind(2, underlyingId_);
		query.bind(3, expiryDateToLong(expDate_));
		
		query.executeStep();
		int index = 0;
		result.exchangeId = static_cast<ExchangeId>(query.getColumn(index++).getInt());
		strcpy(result.underlyingId, query.getColumn(index++).getString().c_str());
		result.expDate = longToExpiryDate(query.getColumn(index++).getInt64());
		result.minTickMultiplier = query.getColumn(index++).getInt();
		result.baseOffset = query.getColumn(index++).getInt();
		result.volOffset = query.getColumn(index++).getInt();
		result.panicModeMultiplier = query.getColumn(index++).getInt();
		result.spreadManualMultiplier = query.getColumn(index++).getInt();
		return result;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询期限表失败，原因：" << ex.what());
	}
	return ExpirySetting();
}

std::vector<ExpirySetting> DatabaseManager::queryAllExpiries()
{
	vector<ExpirySetting> expiries;
	string sql = EXPIRIES_QUERY_SQL;
	sql += " WHERE isdeleted='N'";
	try
	{
		Statement query(_db, sql);
		while (query.executeStep())
		{
			int index = 0;
			ExpirySetting expirySetting;
			expirySetting.exchangeId = static_cast<ExchangeId>(query.getColumn(index++).getInt());
			strcpy(expirySetting.underlyingId, query.getColumn(index++).getString().c_str());
			expirySetting.expDate = longToExpiryDate(query.getColumn(index++).getInt64());
			expirySetting.minTickMultiplier = query.getColumn(index++).getInt();
			expirySetting.baseOffset = query.getColumn(index++).getInt();
			expirySetting.volOffset = query.getColumn(index++).getInt();
			expirySetting.panicModeMultiplier = query.getColumn(index++).getInt();
			expirySetting.spreadManualMultiplier = query.getColumn(index++).getInt();

			expiries.push_back(expirySetting);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询期限表失败，原因：" << ex.what());
	}
	return expiries;
}

bool DatabaseManager::syncUpdateExpiry(ExpirySetting& expirySetting_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法更新期限表，ExpirySetting=[" << toString(expirySetting_) << "]，因为数据库未就绪！");
		return false;
	}
	static const string expiryUpdateStatement = EXPIRIES_UPDATE_SQL;
	try
	{
		Statement query(_db, expiryUpdateStatement);
		int index = 1;
		query.bind(index++, expirySetting_.isDeleted ? "Y" : "N");
		query.bind(index++, expirySetting_.minTickMultiplier);
		query.bind(index++, expirySetting_.baseOffset);
		query.bind(index++, expirySetting_.volOffset);
		query.bind(index++, expirySetting_.panicModeMultiplier);
		query.bind(index++, expirySetting_.spreadManualMultiplier);
		query.bind(index++, expirySetting_.exchangeId);
		query.bind(index++, expirySetting_.underlyingId);
		query.bind(index++, expiryDateToLong(expirySetting_.expDate));
		query.exec();

		return true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "Update ExpirySetting[" << toString(expirySetting_) << "] failed, reason：" << ex.what());
	}
	return false;
}

bool DatabaseManager::syncUpsertExpiry(ExpirySetting& expirySetting_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入期限表，ExpirySetting=[" << toString(expirySetting_) << "]，因为数据库未就绪！");
		return false;
	}
	static const string expiryUpsertStatement = EXPIRIES_UPSERT_SQL;
	try
	{
		Statement query(_db, expiryUpsertStatement);
		query.bind(":exchangeid", expirySetting_.exchangeId);
		query.bind(":underlyingid", expirySetting_.underlyingId);
		query.bind(":expirydate", expiryDateToLong(expirySetting_.expDate));
		query.bind(":isdeleted", expirySetting_.isDeleted ? "Y" : "N");
		query.bind(":mintick", expirySetting_.minTickMultiplier);
		query.bind(":baseoffset", expirySetting_.baseOffset);
		query.bind(":voloffset", expirySetting_.volOffset);
		query.bind(":panicmodemultiplier", expirySetting_.panicModeMultiplier);
		query.bind(":spreadmanualmultiplier", expirySetting_.spreadManualMultiplier);
		query.exec();

		auto ret = queryExpiryByPrimaryKey(expirySetting_.exchangeId, expirySetting_.underlyingId, expirySetting_.expDate);
		if (ret == ExpirySetting())
		{
			return false;
		}
		else
		{
			expirySetting_ = ret;
			return true;
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert ExpirySetting[" << toString(expirySetting_) << "] failed, reason：" << ex.what());
	}
	return false;
}

std::vector<DatabaseInstrument> DatabaseManager::queryAllInstruments()
{
    vector<DatabaseInstrument> dbInstruments;
    string sql = INSTRUMENT_QUERY_SQL;
    try
    {
        Statement query(_db, sql);
        while (query.executeStep())
        {
            int index = 0;
            DatabaseInstrument ins;
            ins.instrumentId = query.getColumn(index++).getString();
            ins.instrumentname = query.getColumn(index++).getString();
            ins.expiryDate = query.getColumn(index++).getInt64();
            ins.kind = query.getColumn(index++).getString();
            ins.strike = query.getColumn(index++).getInt();
            ins.multiplier = query.getColumn(index++).getInt();
            ins.underlyingid = query.getColumn(index++).getString();
            ins.updatetime = query.getColumn(index++).getString();
            ins.longposition = query.getColumn(index++).getInt();
            ins.precloseprice = query.getColumn(index++).getString();
            ins.minTick = query.getColumn(index++).getDouble();
            ins.exchangeId = query.getColumn(index++).getString();
            ins.shortposition = query.getColumn(index++).getInt();
            ins.presettleprice = query.getColumn(index++).getString();
            ins.bidsidetradesallowed = query.getColumn(index++).getString();
            ins.asksidetradesallowed = query.getColumn(index++).getString();
            ins.sensitivity = query.getColumn(index++).getString();
            ins.lots = query.getColumn(index++).getString();
            ins.volatilitybidspread = query.getColumn(index++).getString();
            ins.volatilityaskspread = query.getColumn(index++).getString();
            ins.basebidspread = query.getColumn(index++).getString();
            ins.baseaskspread = query.getColumn(index++).getString();
            //ins.baseoffset = query.getColumn(index++).getInt();
            ins.theoreticalvolatility = query.getColumn(index++).getUInt();
            ins.offsetadjustment = query.getColumn(index++).getInt();
            ins.volatilityadjustment = query.getColumn(index++).getInt();
            ins.bidoffset = query.getColumn(index++).getInt();
            ins.askoffset = query.getColumn(index++).getInt();
            ins.baseinstrumentid = query.getColumn(index++).getString();
            ins.upperLimit = query.getColumn(index++).getInt();
            ins.lowerLimit = query.getColumn(index++).getInt();
            ins.todayLongPosition = query.getColumn(index++).getInt();
            ins.todayShortPosition = query.getColumn(index++).getInt();
            ins.maxRetries = query.getColumn(index++).getString();
            ins.bidSideTradingFlag = query.getColumn(index++).getString();
            ins.askSideTradingFlag = query.getColumn(index++).getString();
            ins.optionPricingModel = static_cast<OptionPricingModel>(query.getColumn(index++).getInt());
			ins.yieldcurveId = query.getColumn(index++).getInt();
			ins.baseInstrumentMultiplier = query.getColumn(index++).getInt();
			ins.instrumentType = static_cast<InstrumentType>(query.getColumn(index++).getInt());
			ins.consolidatorType = static_cast<ConsolidatorType>(query.getColumn(index++).getInt());
			ins.childInstruments = query.getColumn(index++).getString();
			ins.platformId = static_cast<PlatformId>(query.getColumn(index++).getInt());
            ins.minVolume = query.getColumn(index++).getInt();
            ins.isResponding = query.getColumn(index++).getInt();
            ins.obligatedResponseSec = query.getColumn(index++).getInt();
			ins.maxResponseDelaySec = query.getColumn(index++).getInt();
			ins.totalCancelCount = query.getColumn(index++).getInt();
			ins.maxTotalCancelCount = query.getColumn(index++).getInt();
			ins.bidsidetradesautoclearallowed = query.getColumn(index++).getString();
			ins.asksidetradesautoclearallowed = query.getColumn(index++).getString();
			ins.totalSendCount = query.getColumn(index++).getInt();
			ins.selfOrderSentVolume = query.getColumn(index++).getInt();
			ins.statisticTradingDay = query.getColumn(index++).getInt();
			ins.obligationFullfilCount = query.getColumn(index++).getInt();
			ins.obligationCheckCount = query.getColumn(index++).getInt();
            ins.targetPosition = query.getColumn(index++).getInt();
            dbInstruments.push_back(ins);
        }

    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询合约表失败，原因：" << ex.what());
    }
    return dbInstruments;
}
bool DatabaseManager::syncInsertStrategy(DatabaseStrategy const& strategy_)
{
    if (!isReady()) return false;
    bool ret = false;
    try
    {
        Statement query(_db, STRATEGY_INSERT_SQL);
        int index = 1;
        query.bind(index++, to_string(strategy_.strategyId));
        query.bind(index++, to_string(strategy_.priceSuggestor));
        query.bind(index++, to_string(strategy_.portfolioId));
        query.bind(index++, to_string(strategy_.strategyTypeId));
        query.bind(index++, strategy_.isAlive? "Y" : "N");
        query.bind(index++, strategy_.comments);
        query.bind(index++, strategy_.parameters);
        query.bind(index++, to_string(strategy_.level));
        query.bind(index++, strategy_.isQuoting ? "Y" : "N");
        query.bind(index++, strategy_.useQuote ? "Y" : "N");
        query.bind(index++, strategy_.isQuoteDeleteRequired ? "Y" : "N");
        query.exec();
        ret = true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "插入策略表失败，原因：" << ex.what());
        ret = false;
    }
    return ret;
}

bool DatabaseManager::syncUpdateStrategy(DatabaseStrategy const& strategy_)
{
    if (!isReady()) return false;
    bool ret = false;
    try
    {
        string sql = STRATEGY_UPDATE_SQL;
        Statement query(_db, STRATEGY_UPDATE_SQL);
        int index = 1;
        query.bind(index++, to_string(strategy_.priceSuggestor));
        query.bind(index++, to_string(strategy_.portfolioId));
        query.bind(index++, to_string(strategy_.strategyTypeId));
        query.bind(index++, strategy_.isAlive? "Y":"N");
        query.bind(index++, strategy_.parameters);
        query.bind(index++, strategy_.comments);
        query.bind(index++, to_string(strategy_.level));
        query.bind(index++, strategy_.isQuoting ? "Y":"N");
        query.bind(index++, strategy_.useQuote ? "Y":"N");
        query.bind(index++, strategy_.isQuoteDeleteRequired ? "Y":"N");
        query.bind(index++, strategy_.strategyId);
        query.exec();
        
        ret = true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "更新策略表失败，原因：" << ex.what());
    }
    return ret;
}

std::vector<DatabaseStrategy> DatabaseManager::queryAllStrategies()
{
    std::vector<DatabaseStrategy> ret;
    try
    {
        Statement query(_db, STRATEGY_QUERY_SQL);

        while (query.executeStep())
        {
            int index = 0;
            DatabaseStrategy strategy;
            strategy.strategyId = query.getColumn(index++).getInt();
            strategy.priceSuggestor = (PriceSuggestor)query.getColumn(index++).getInt();
            strategy.portfolioId = query.getColumn(index++).getInt();
            strategy.strategyTypeId = (StrategyTypeId)query.getColumn(index++).getInt();
            strategy.isAlive = query.getColumn(index++).getString() == "Y";
            strategy.comments = query.getColumn(index++).getString();
            strategy.parameters = query.getColumn(index++).getString();
            strategy.level = query.getColumn(index++).getInt();
            strategy.isQuoting = query.getColumn(index++).getString() == "Y";
            strategy.useQuote = query.getColumn(index++).getString() == "Y";
            strategy.isQuoteDeleteRequired = query.getColumn(index++).getString() == "Y";
            ret.push_back(strategy);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "查询策略表失败，原因：" << ex.what());
    }

    return ret;
}

bool DatabaseManager::syncUpdateYieldCurve(DatabaseYieldCurve const& yieldcurve_)
{
	LOG4CPLUS_DEBUG(_logger, "更新收益率曲线...");
	if (!isReady()) return false;
	bool ret = false;
	try
	{
        Statement query(_db, YIELDCURVE_UPDATE_SQL);
        int index = 1;
		query.bind(index++, yieldcurve_.yieldCurvePointsNum);
		query.bind(index++, yieldcurve_.isAvailable ? "Y" : "N");
		query.bind(index++, yieldcurve_.parameters);
		query.bind(index++, string(yieldcurve_.yieldCurveName));
		query.bind(index++, yieldcurve_.yieldCurveId);
		
		query.exec();

		ret = true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新收益率曲线失败，原因：" << ex.what());
	}
	return ret;
}

bool DatabaseManager::syncInsertYieldCurve(DatabaseYieldCurve const& yieldcurve_)
{
	LOG4CPLUS_DEBUG(_logger, "插入收益率曲线...");
	if (!isReady()) return false;
	bool ret = false;
	try
	{
		string sql = YIELDCURVE_INSERT_SQL;
        Statement query(_db, YIELDCURVE_INSERT_SQL);
        int index = 1;
		query.bind(index++, yieldcurve_.yieldCurveId);
		query.bind(index++, yieldcurve_.yieldCurvePointsNum);
		query.bind(index++, yieldcurve_.isAvailable ? "Y" : "N");
		query.bind(index++, string(yieldcurve_.yieldCurveName));
		query.bind(index++, yieldcurve_.parameters);
		query.exec();
		ret = true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入收益率曲线失败，原因：" << ex.what());
	}

	return ret;
}

std::vector<DatabaseYieldCurve> DatabaseManager::queryAllYieldCurves()
{
	LOG4CPLUS_DEBUG(_logger, "接收所有收益率曲线...");
	std::vector<DatabaseYieldCurve> ret;
	try
	{
		string sql = YIELDCURVE_QUERY_SQL;
        Statement query(_db, sql);

		while (query.executeStep())
		{
            int index = 0;
			DatabaseYieldCurve yieldcurve;
			yieldcurve.yieldCurveId = query.getColumn(index++).getInt();
			yieldcurve.yieldCurvePointsNum = query.getColumn(index++).getInt();
			yieldcurve.isAvailable = query.getColumn(index++).getString() == "Y";
			yieldcurve.parameters = query.getColumn(index++).getString();
			yieldcurve.yieldCurveName = query.getColumn(index++).getString();
			ret.push_back(yieldcurve);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询收益率曲线失败，原因：" << ex.what());
	}

	LOG4CPLUS_DEBUG(_logger, "接收到收益率曲线，个数：" << to_string(ret.size()));
	return ret;
}

void DatabaseManager::clearAllYieldCurves()
{
	try
	{
        Statement query(_db, YIELDCURVE_DELETE_ALL_SQL);
        query.exec();
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "清空收益率曲线失败，原因：" << ex.what());
	}
	return;
}

bool DatabaseManager::syncInsertNotification(NotificationData const& notification_)
{
	LOG4CPLUS_DEBUG(_logger, "插入风险提示信息...");
	if (!isReady()) return false;
	bool ret = false;
	try
	{
		string sql = NOTIFICATION_INSERT_SQL;
		Statement query(_db, NOTIFICATION_INSERT_SQL);
		int index = 1;
		query.bind(index++, notification_.id);
		query.bind(index++, notification_.server);
		query.bind(index++, notification_.type);
		query.bind(index++, notification_.message);
		query.bind(index++, notification_.timestamp);
		query.exec();
		ret = true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入风险提示信息失败，原因：" << ex.what());
	}

	return ret;
}

std::vector<NotificationData> DatabaseManager::queryAllNotifications()
{
	LOG4CPLUS_DEBUG(_logger, "接收所有风险提示信息...");
	std::vector<NotificationData> ret;
	try
	{
		string sql = NOTIFICATION_QUERY_SQL;
		Statement query(_db, sql);

		while (query.executeStep())
		{
			int index = 0;
			NotificationData notification;
			notification.id = query.getColumn(index++).getInt();
			notification.server = query.getColumn(index++).getString();
			notification.type = query.getColumn(index++).getString();
			notification.message = query.getColumn(index++).getString();
			notification.timestamp = query.getColumn(index++).getString();
			ret.push_back(notification);
		}
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询风险提示信息失败，原因：" << ex.what());
	}

	LOG4CPLUS_DEBUG(_logger, "接收到风险提示信息，个数：" << to_string(ret.size()));
	return ret;
}

bool DatabaseManager::syncInsertOrUpdateRiskControllerParameters(RiskControllerParameters const& riskControllerParameters_)
{
	LOG4CPLUS_DEBUG(_logger, "更新风控因子...");
	if (!isReady()) return false;
	bool ret = false;
	try
	{
		Statement query(_db, RISKCONTROLLERPARAMETERS_INSERT_OR_UPDATE_SQL);
		int index = 1;
		query.bind(index++, riskControllerParameters_.relativePriceLimit);
		query.bind(index++, riskControllerParameters_.absolutePriceLimit);
		query.bind(index++, riskControllerParameters_.positionLimit);
		query.bind(index++, riskControllerParameters_.volumeLimit);
		query.bind(index++, riskControllerParameters_.scope);

		query.exec();

		ret = true;
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新风控因子失败，原因：" << ex.what());
	}
	return ret;
}

std::vector<RiskControllerParameters> DatabaseManager::queryAllRiskControllerParameters()
{
	LOG4CPLUS_DEBUG(_logger, "接收所有风控因子...");
    std::vector<RiskControllerParameters> ret;
	try
	{
		string sql = RISKCONTROLLERPARAMETERS_QUERY_SQL;
		Statement query(_db, sql);

		while(query.executeStep())
        {
            int index = 0;
            RiskControllerParameters riskParam;
            riskParam.relativePriceLimit = query.getColumn(index++).getDouble();
            riskParam.absolutePriceLimit = query.getColumn(index++).getInt();
            riskParam.positionLimit = query.getColumn(index++).getInt();
            riskParam.volumeLimit = query.getColumn(index++).getInt();
            riskParam.scope = query.getColumn(index++).getString();
            ret.push_back(riskParam);
        }
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询风控因子失败，原因：" << ex.what());
	}

	LOG4CPLUS_DEBUG(_logger, "接收到风控因子");
	return ret;
}

void DatabaseManager::test_threadBatchInsertTrade()
{
    std::thread test_insertThread(&DatabaseManager::test_insertTradeThd1, this);
    test_insertThread.detach();
    //std::thread test_updateThread(&DatabaseManager::test_updateTradeThd2, this);
    //test_updateThread.detach();
}

void DatabaseManager::test_threadBatchInsertInstrument()
{
    std::thread test_updateThread(&DatabaseManager::test_updateInstrumentThd2, this);
    test_updateThread.detach();
}

void DatabaseManager::test_insertTradeThd1()
{
    clock_t start, ends;
    start = clock();
    int i = 0;
    Trade trade;
    trade.longShort = LongShort::LONG_;
    trade.volumeTraded = 1;
    trade.tradedPrice = 1;
    trade.isDeleted = 1;
    trade.portfolioId = 1;
    trade.strategyId = 1;
    STRNCPY(trade.comments, "insert", 1024);
    while (i++ < 12)
    {
        insertTrade(trade);
    }
    ends = clock();
    cout << "Insert push: " << ends - start << "ms" << endl;
}

void DatabaseManager::test_updateTradeThd2()
{
    clock_t start, ends;
    start = clock();
    int i = 0;
    Trade trade;
    trade.longShort = LongShort::LONG_;
    trade.volumeTraded = 2;
    trade.tradedPrice = 2;
    trade.isDeleted = 2;
    trade.portfolioId = 2;
    trade.strategyId = 2;
    STRNCPY(trade.comments, "update", 1024);
    while (i++ < 10000)
    {
        updateTrade(trade);
    }
    ends = clock();
    cout << "update push: " << ends - start << "ms" << endl;
}

void DatabaseManager::test_updateInstrumentThd2()
{
}


// 压力测试
void DatabaseManager::test_start()
{
    // 批量插入、更新交易表
    //test_threadBatchInsertTrade();

    // 批量插入、更新合约表
    //test_threadBatchInsertInstrument();

    // 批量插入、更新价差表
    //test_threadBatchInsertSpread();
}
