#include <unistd.h>
#include "functions.h"
#include "DatabaseManager.h"
#include "StrategyManager.h"
#include "InstrumentManager.h"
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

using namespace std;
using namespace SQLite;

DatabaseManager::DatabaseManager()
{
	_isReady = false;
	_logger = log4cplus::Logger::getInstance(stringToTString("DatabaseManager"));
}

DatabaseManager::~DatabaseManager()
{
	if(!_isStopOnUnexpectedExit)
	{
		cleanup();
	}
}

bool DatabaseManager::stopOnUnexpectedExit()
{
	cleanup();
	_isStopOnUnexpectedExit = true;
	return true;
}

bool DatabaseManager::initialize()
{
	try
	{
		_isReady = true;
		_mainThread = std::thread(&DatabaseManager::run, this);

		_messageProcessingThread = std::thread(&DatabaseManager::doMessage, this);
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "数据库初始化失败，原因：" << ex.what());
		_isReady = false;
		return false;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "数据库初始化失败！");
		_isReady = false;
		return false;
	}

	return true;
}

void DatabaseManager::doMessage()
{
    while(isReady())
    {
        try
        {
            Message message;
            if (_messageQueue.try_dequeue(message))
            {
                visit([this](auto&& arg){processMessage(arg);}, message);
            }
        }
        catch(exception const& e)
        {
            LOG4CPLUS_ERROR(_logger, "Error processing message:" << e.what());
        }
    }
}

void DatabaseManager::processMessage(DatabaseInstrument const& message_)
{
    syncUpdateInstrument(message_);
}

void DatabaseManager::processMessage(Trade const& message_)
{
    syncInsertTrade(message_);
}

void DatabaseManager::processMessage(Risk const& message_)
{
    syncUpsertRisk(message_);
}

void DatabaseManager::processMessage(UpsertExpiryRequest const& message_)
{
    syncUpsertExpiry(message_.pExpiry);
}

void DatabaseManager::processMessage(DeleteExpiryRequest const& message_)
{
    syncDeleteExpiry(message_.pExpiry);
}

void DatabaseManager::processMessage(UpsertBaseInfoRequest const& message_)
{
    syncUpsertBaseInfo(message_.pBaseInfo);
}

void DatabaseManager::processMessage(DeleteBaseInfoRequest const& message_)
{
    syncDeleteBaseInfo(message_.pBaseInfo);
}

void DatabaseManager::run()
{
	while (isReady())
	{
		try
		{
			Trade trade;
			while (_tradesInsertQueue.try_dequeue(trade))
			{
				syncInsertTrade(trade);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "插入成交表失败，原因：" << ex.what());
		}

		try
		{
			Trade trade;
			while (_tradesUpdateQueue.try_dequeue(trade))
			{
				syncUpdateTrade(trade);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "更新成交表失败，原因：" << ex.what());
		}

		try
		{
			Risk risk;
			while (_risksUpsertQueue.try_dequeue(risk))
			{
				syncUpsertRisk(risk);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "Upsert Risk Failed:" << ex.what());
		}

		try
		{
			PositionRecord positionRecord;
			while (_positionsProResetUpsertQueue.try_dequeue(positionRecord))
			{
				syncUpsertPositionProReset(positionRecord);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "Upsert Position After Reset Failed:" << ex.what());
		}

		try
		{
			DatabaseInstrument ins;
			while (_instrumentsUpdateQueue.try_dequeue(ins))
			{
				syncUpdateInstrument(ins);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "更新合约表失败，原因：" << ex.what());
		}

		try
		{
			QuoteRequest quoteRequest;
			while (_quoteRequestsUpsertQueue.try_dequeue(quoteRequest))
			{
				syncUpsertQuoteRequest(quoteRequest);
			}
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "更新询价表失败，原因：" << ex.what());
		}
        std::this_thread::sleep_for(std::chrono::microseconds(1));
	}
}

void DatabaseManager::cleanup()
{
	try
	{
		_isReady = false;

		if (_mainThread.joinable()) {
			_mainThread.join();
		}

		if (_messageProcessingThread.joinable())
        {
            _messageProcessingThread.join();
        }
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "数据库断开失败，原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "数据库断开失败！");
	}
}

bool DatabaseManager::isReady() const
{
	return _isReady;
}

// Portfolio

#define PORTFOLIO_QUERY_SQL     "SELECT rowid,portfolioname from PORTFOLIO"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询组合表失败，原因：" << ex.what());
	}
	return ret;
}

#define PORTFOLIO_INSERT_SQL    "INSERT INTO portfolio (portfolioname) VALUES (:portfolioname)"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入投资组合表[" << toString(portfolio_) << "]失败，原因：" << ex.what());
		return false;
	}
}

#define PORTFOLIO_UPDATE_SQL    "UPDATE portfolio SET PORTFOLIONAME = :1  WHERE ROWID = :2"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新投资组合表[" << toString(portfolio_) << "]失败，原因：" << ex.what());
		return false;
	}
}

// Portfolio end

// Trade

bool DatabaseManager::insertTrade(Trade const& trade_)
{
	return _tradesInsertQueue.enqueue(trade_);
}

bool DatabaseManager::updateTrade(Trade const& trade_)
{
	if (_tradesUpdateQueue.try_enqueue(trade_))
	{
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "Trade enqueue failed:" << toString(trade_));
		return false;
	}
}

#define TRADES_INSERT_SQL "INSERT INTO trades (tradeid, instrumentid, bsflag, volume, price, base_price_trade, tradedtime, trade_day, createdtime, changedtime,comments,portfolioid,orderidref,isdeleted,status,strategyid,ocflag,base_price_quote, volatility_quote, delta, vega, volatility_trade, theoretical_price_quote, theoretical_price_trade,basisquote, basistrade, penalty_trade)VALUES (:1, :2, :3, :4, :5, :6, :7, date('now'), strftime('%Y-%m-%d %H:%M:%f','now','localtime'), strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :8, :9, :10, :11, :12, :13, :14, :15, :16, :17, :18, :19, :20, :21, :22, :23, :24)"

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
		// tradedPrice为NAN的情况 应该提前拦截
		query.bind(index++, isnan(trade_.tradedPrice) ? 0 : trade_.tradedPrice); // 不可以为NULL 并且没有默认值
		query.bind(index++, trade_.basePriceTrade);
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
		query.bind(index++, trade_.internalId); // 使用空字符串进行位置占位

		query.bind(index++, trade_.isDeleted);
		query.bind(index++, "todo");
		query.bind(index++, trade_.strategyId);
		query.bind(index++, trade_.openClose);
		query.bind(index++, trade_.basePriceQuote);
		query.bind(index++, trade_.volatilityQuote);
		query.bind(index++, trade_.delta);
		query.bind(index++, trade_.vega);
		query.bind(index++, trade_.volatilityTrade);
		query.bind(index++, trade_.theoreticalPriceQuote);
		query.bind(index++, trade_.theoreticalPriceTrade);
		query.bind(index++, trade_.basisQuote);
		query.bind(index++, trade_.basisTrade);
		query.bind(index++, trade_.penaltyTrade);
		query.exec();
		LOG4CPLUS_INFO(_logger, "插入成交[" << toString(trade_) << "]");
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入成交[" << toString(trade_) << "]失败，原因：" << ex.what());
		return false;
	}
}

#define TRADES_UPDATE_SQL       "UPDATE trades SET volume = :1, price = :2, changedtime = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), comments = :3, portfolioid = :4, orderidref = :5, isdeleted = :6, status = :7  WHERE tradeid = :8 "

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
		query.bind(index++, isnan(trade_.tradedPrice) ? 0 : trade_.tradedPrice);
		query.bind(index++, trade_.comments);
		query.bind(index++, trade_.portfolioId);
		query.bind(index++, trade_.internalId);
		query.bind(index++, trade_.isDeleted);
		query.bind(index++, "todo");
		query.bind(index++, static_cast<long>(trade_.tradeId));
		query.exec();
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新成交[" << toString(trade_) << "]失败，原因：" << ex.what());
		return false;
	}
}

#define TRADES_QUERY_SQL        "SELECT tradeid,instrumentid,bsflag,volume,price,base_price_trade,tradedtime,createdtime,changedtime,comments,portfolioid,orderidref,isdeleted,strategyid,ocflag,base_price_quote,volatility_quote,delta,vega,volatility_trade,theoretical_price_quote,theoretical_price_trade,basisquote,basistrade, penalty_trade FROM trades "

std::vector<Trade> DatabaseManager::queryAllTrades()
{
	LOG4CPLUS_INFO(_logger, "开始查询所有成交！");
	Statement query(_db, TRADES_QUERY_SQL);
	return internalTradeQuery(query);
}

std::vector<Trade> DatabaseManager::internalTradeQuery(Statement& query_) const
{
	vector<Trade> ret;
	try
	{
		while (query_.executeStep())
		{
			int columnIndex = 0;
			Trade trade;
			trade.tradeId = query_.getColumn(columnIndex++).getInt64();
			STRCPY(trade.instrumentId, query_.getColumn(columnIndex++).getString().c_str());
			trade.longShort = query_.getColumn(columnIndex++).getString() == "L" ? LONG_ : SHORT_;
			trade.volumeTraded = query_.getColumn(columnIndex++);
			trade.tradedPrice = query_.getColumn(columnIndex++);
			trade.basePriceTrade = query_.getColumn(columnIndex++);
			trade.tradeTime = stoi(query_.getColumn(columnIndex).getString().substr(0, 4)) * 10000000000
				+ stoi(query_.getColumn(columnIndex).getString().substr(5, 2)) * 100000000
				+ stoi(query_.getColumn(columnIndex).getString().substr(8, 2)) * 1000000
				+ stoi(query_.getColumn(columnIndex).getString().substr(11, 2)) * 10000
				+ stoi(query_.getColumn(columnIndex).getString().substr(14, 2)) * 100
				+ stoi(query_.getColumn(columnIndex).getString().substr(17, 2));
			columnIndex += 3;
			strcpy(trade.comments, query_.getColumn(columnIndex++).getText());
			trade.portfolioId = query_.getColumn(columnIndex++);
			trade.internalId = query_.getColumn(columnIndex++).getInt();
			trade.isDeleted = query_.getColumn(columnIndex++).getInt();
			trade.strategyId = query_.getColumn(columnIndex++);
			trade.openClose = static_cast<OpenClose>(query_.getColumn(columnIndex++).getInt());
			trade.basePriceQuote = query_.getColumn(columnIndex++);
			trade.volatilityQuote = query_.getColumn(columnIndex++);
			trade.delta = query_.getColumn(columnIndex++);
			trade.vega = query_.getColumn(columnIndex++);
			trade.volatilityTrade = query_.getColumn(columnIndex++);
			trade.theoreticalPriceQuote = query_.getColumn(columnIndex++);
			trade.theoreticalPriceTrade = query_.getColumn(columnIndex++);
			trade.basisQuote = query_.getColumn(columnIndex++);
			trade.basisTrade = query_.getColumn(columnIndex++);
			trade.penaltyTrade = query_.getColumn(columnIndex++);
			ret.push_back(trade);
		}
	}
	catch (exception& ex)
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询成交表失败，原因：" << ex.what());
	}
	return vector<Trade>();
}

// Trade end

// QuoteRequest

#define QUOTE_REQUEST_UPSERT_SQL "INSERT INTO QUOTEREQUESTS (instrumentid,quoterequestid,exchangetime,responsedflag,internalquoterequestid) VALUES (:instrumentid,:quoterequestid,:exchangetime,:responsedflag,:internalquoterequestid) ON CONFLICT (internalquoterequestid) DO UPDATE SET responsedflag=excluded.responsedflag"

bool DatabaseManager::syncUpsertQuoteRequest(QuoteRequest const& quoteRequest_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入询价请求，QuoteRequest=[" << toString(quoteRequest_) << "]，因为数据库未就绪！");
		return false;
	}
	try
	{
		Statement query(_db, QUOTE_REQUEST_UPSERT_SQL);
		query.bind(":instrumentid", quoteRequest_.instrumentId);
		query.bind(":quoterequestid", quoteRequest_.quoteRequestId);
		query.bind(":exchangetime", quoteRequest_.exchangeTime);
		query.bind(":responsedflag", quoteRequest_.responsedFlag ? "Y" : "N");
		query.bind(":internalquoterequestid", quoteRequest_.internalQuoteRequestId);
		query.exec();
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入询价请求[" << toString(quoteRequest_) << "]失败，原因：" << ex.what());
		return false;
	}
}

#define QUOTE_REQUEST_QUERY_SQL "SELECT instrumentid,quoterequestid,exchangetime,responsedflag,internalquoterequestid FROM QUOTEREQUESTS WHERE exchangetime >= :1 and exchangetime <= :2"

std::vector<QuoteRequest> DatabaseManager::queryQuoteRequestsByTime(std::string const& startDay_, std::string const& endDay_)
{
	try
	{
		LOG4CPLUS_INFO(_logger, "开始根据日期范围[" << startDay_ << "," << endDay_ << "]查询所有询价请求！");
		string sql = QUOTE_REQUEST_QUERY_SQL;
		Statement query(_db, sql);
		query.bind(1, startDay_);
		query.bind(2, endDay_);

		std::vector<QuoteRequest> result;
		while (query.executeStep())
		{
			int columnIndex = 0;
			QuoteRequest quoteRequest;
			strcpy(quoteRequest.instrumentId, query.getColumn(columnIndex++).getText());
			strcpy(quoteRequest.quoteRequestId, query.getColumn(columnIndex++).getText());
			strcpy(quoteRequest.exchangeTime, query.getColumn(columnIndex++).getText());
			quoteRequest.responsedFlag = query.getColumn(columnIndex++).getString() == "Y" ? true : false;
			strcpy(quoteRequest.internalQuoteRequestId, query.getColumn(columnIndex++).getText());
			result.push_back(quoteRequest);
		}
		return result;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询询价请求表失败，原因：" << ex.what());
	}
	return vector<QuoteRequest>();
}


bool DatabaseManager::upsertQuoteRequest(QuoteRequest const& quoteRequest_)
{
	if (_quoteRequestsUpsertQueue.try_enqueue(quoteRequest_))
	{
		//LOG4CPLUS_DEBUG(_logger, "QuoteRequest enqueue succeeded:" << toString(quoteRequest_));
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "QuoteRequest enqueue failed:" << toString(quoteRequest_));
		return false;
	}
}

// QuoteRequest end

// VolatilityCurve

#define VOLATILITYCURVE_QUERY_SQL	"SELECT curvename,curvetypeid,parameters,exchangeid,underlyingid,expdate,futurereferenceprice,minsigma,maxsigma,minspot,maxspot,isfuturereferencepricefixed,shouldautofitcurve,isapplied,shouldautofitoffset from VOLATILITYCURVE"

std::vector<DatabaseVolatilityCurve> DatabaseManager::queryAllVolatilityCurves()
{
	std::vector<DatabaseVolatilityCurve> ret;
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法查询波动率曲线表，因为数据库未就绪！");
		return ret;
	}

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
			// 商品特有
			curve.exchangeId = static_cast<ExchangeId>(query.getColumn(index++).getInt());
			// 商品特有end
			curve.productId = query.getColumn(index++).getString();//dev改名 数据库中的字段没有改 复用的underlyingid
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询波动率曲线表失败，原因：" << ex.what());
	}
	return ret;
}

#define VOLATILITYCURVE_INSERT_SQL	"INSERT INTO VOLATILITYCURVE (curvename,curvetypeid, parameters, exchangeid, underlyingid, expdate,futurereferenceprice,minsigma,maxsigma,minspot,maxspot,isfuturereferencepricefixed,shouldautofitcurve,isapplied,shouldautofitoffset) VALUES (:0,:1,:2,:3,:4,:5,:6,:7,:8,:9,:10,:11,:12,:13,:14)"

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
		query.bind(index++, volatilityCurve_.productId);//dev改名 数据库中的字段没有改 复用的underlyingid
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入波动曲线表[" << volatilityCurve_.toString() << "]失败，原因：" << ex.what());
		return false;
	}
}

#define VOLATILITYCURVE_DELETE_SQL "DELETE FROM VOLATILITYCURVE WHERE curvename=:0"
bool DatabaseManager::syncDeleteVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法删除波动率曲线，volatilitycurve=[" << volatilityCurve_.toString() << "]，因为数据库未就绪！");
		return false;
	}
    try
	{
		Statement query(_db, VOLATILITYCURVE_DELETE_SQL);
		int index = 1;
		query.bind(index++, volatilityCurve_.name);
		query.exec();
		LOG4CPLUS_INFO(_logger, "删除波动曲线表[" << volatilityCurve_.toString() << "]成功！");
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "删除波动曲线表[" << volatilityCurve_.toString() << "]失败，原因：" << ex.what());
		return false;
	}
}

#define VOLATILITYCURVE_UPDATE_SQL	"UPDATE VOLATILITYCURVE SET curvetypeid = :0, futurereferenceprice=:1, minsigma=:2,maxsigma=:3,minspot=:4,maxspot=:5,isfuturereferencepricefixed=:6,parameters = :7, exchangeid = :8, underlyingid =:9,expdate=:10,shouldautofitcurve=:11,isapplied=:12,shouldautofitoffset=:13 WHERE curvename=:14"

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
		query.bind(index++, volatilityCurve_.productId);//dev改名 数据库中的字段没有改 复用的underlyingid
		query.bind(index++, volatilityCurve_.expDate);
		query.bind(index++, volatilityCurve_.shouldAutoFitCurve ? "Y" : "N");
		query.bind(index++, volatilityCurve_.isApplied ? "Y" : "N");
		query.bind(index++, volatilityCurve_.shouldAutoFitOffset ? "Y" : "N");
		query.bind(index++, volatilityCurve_.name);
		query.exec();
		//LOG4CPLUS_INFO(_logger, "更新波动曲线表[" << volatilityCurve_.toString() << "]成功！");
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新波动曲线表[" << volatilityCurve_.toString() << "]失败，原因：" << ex.what());
		return false;
	}
}

// VolatilityCurve end

// Risk

bool DatabaseManager::upsertRisk(Risk const& risk_)
{
	if (_risksUpsertQueue.try_enqueue(risk_))
	{
		//LOG4CPLUS_DEBUG(_logger, "Risk enqueue succeeded:" << toString(risk_));
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "Risk enqueue failed:" << toString(risk_));
		return false;
	}
}


#define RISKUPSERTSTATEMENT  "INSERT INTO RISK (instrumentid, portfolioid, exchangeid, longposition, skewcashdelta, skewcashgamma, vega, theta, slope, updatetime, shortposition, marketpositionpnl, markettradingpnl, theoreticalpositionpnl, theoreticaltradingpnl,theoreticalvolatility, theoreticalprice, theoreticalbaseprice, averagebuyprice, averagesellprice, long_position_changed, short_position_changed, resettime, marketprice, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl, vanna, vomma, charm, veta, rho, color, delta_position_changed, delta_invested_changed, basis_position_changed, basis_invested_changed, vega_position_changed, vega_invested_changed, day_spread_result, day_penalty_result, delta_at_reset, basis_delta_at_reset, gamma_at_reset, theta_at_reset, vega_at_reset, base_price_at_reset, basis_at_reset, time_to_expiry_at_reset, volatility_at_reset) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :skewcashdelta, :skewcashgamma, :vega, :theta, :slope, strftime('%Y-%m-%d %H:%M:%f','now','localtime'), :shortposition, :marketpositionpnl, :markettradingpnl, :theoreticalpositionpnl, :theoreticaltradingpnl, :theoreticalvolatility, :theoreticalprice, :theoreticalbaseprice, :averagebuyprice, :averagesellprice, :long_position_changed, :short_position_changed, :resettime, :marketprice, :theoreticalbeforeresetpositionpnl, :theoreticalafterresettradingpnl, :vanna, :vomma, :charm, :veta, :rho, :color, :delta_position_changed, :delta_invested_changed, :basis_position_changed, :basis_invested_changed, :vega_position_changed, :vega_invested_changed, :day_spread_result, :day_penalty_result, :delta_at_reset, :basis_delta_at_reset, :gamma_at_reset, :theta_at_reset, :vega_at_reset, :base_price_at_reset, :basis_at_reset, :time_to_expiry_at_reset, :volatility_at_reset) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, skewcashdelta=excluded.skewcashdelta, skewcashgamma=excluded.skewcashgamma, vega=excluded.vega, theta=excluded.theta, slope=excluded.slope, updatetime=excluded.updatetime, shortposition=excluded.shortposition, marketpositionpnl=excluded.marketpositionpnl, markettradingpnl=excluded.markettradingpnl, theoreticalpositionpnl=excluded.theoreticalpositionpnl, theoreticaltradingpnl=excluded.theoreticaltradingpnl, theoreticalvolatility=excluded.theoreticalvolatility, theoreticalprice=excluded.theoreticalprice, theoreticalbaseprice=excluded.theoreticalbaseprice, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, long_position_changed=excluded.long_position_changed, short_position_changed=excluded.short_position_changed, resettime=excluded.resettime, marketprice=excluded.marketprice, theoreticalbeforeresetpositionpnl=excluded.theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl=excluded.theoreticalafterresettradingpnl, vanna=excluded.vanna, vomma=excluded.vomma, charm=excluded.charm, veta=excluded.veta, rho=excluded.rho, color=excluded.color, delta_position_changed=excluded.delta_position_changed, delta_invested_changed=excluded.delta_invested_changed, basis_position_changed=excluded.basis_position_changed, basis_invested_changed=excluded.basis_invested_changed, vega_position_changed=excluded.vega_position_changed, vega_invested_changed=excluded.vega_invested_changed, day_spread_result=excluded.day_spread_result, day_penalty_result=excluded.day_penalty_result,delta_at_reset=excluded.delta_at_reset, basis_delta_at_reset=excluded.basis_delta_at_reset, gamma_at_reset=excluded.gamma_at_reset, theta_at_reset=excluded.theta_at_reset, vega_at_reset=excluded.vega_at_reset, base_price_at_reset=excluded.base_price_at_reset, basis_at_reset=excluded.basis_at_reset, time_to_expiry_at_reset=excluded.time_to_expiry_at_reset, volatility_at_reset=excluded.volatility_at_reset"

bool DatabaseManager::syncUpsertRisk(Risk const& risk_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入风险表，risk=[" << toString(risk_) << "]，因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, RISKUPSERTSTATEMENT);
		query.bind(":instrumentid", risk_.instrumentId);
		query.bind(":portfolioid", risk_.portfolioId);
		query.bind(":exchangeid", to_string(risk_.exchangeId));
		query.bind(":longposition", risk_.longPosition); // 不可以为NULL，并且没有默认值
		query.bind(":skewcashdelta", risk_.cashDelta); // 不可以为NULL，并且没有默认值
		query.bind(":skewcashgamma", risk_.skewCashGamma); // 不可以为NULL，并且没有默认值
		query.bind(":vega", risk_.vega); // 不可以为NULL，并且没有默认值
		query.bind(":theta", risk_.theta); // 不可以为NULL，并且没有默认值
		query.bind(":slope", risk_.slopeRisk); // 不可以为NULL，并且没有默认值
		query.bind(":shortposition", risk_.shortPosition); // 不可以为NULL，并且没有默认值

		// 临时保留
		query.bind(":marketpositionpnl", risk_.marketPositionPnL); // 不可以为NULL，并且没有默认值
		query.bind(":markettradingpnl", risk_.marketTradingPnL); // 不可以为NULL，并且没有默认值
		query.bind(":theoreticalpositionpnl", risk_.theoreticalPositionPnL); // 不可以为NULL，并且没有默认值
		// 临时保留 end

		query.bind(":theoreticaltradingpnl", risk_.theoreticalTradingPnL); // 不可以为NULL，并且没有默认值

		query.bind(":theoreticalvolatility", risk_.theoreticalVolatility); // 不可以为NULL，并且没有默认值
		query.bind(":theoreticalprice", risk_.theoreticalPrice); // 不可以为NULL，并且没有默认值
		query.bind(":theoreticalbaseprice", risk_.theoreticalBasePrice); // 不可以为NULL，并且没有默认值
		query.bind(":averagebuyprice", risk_.averageBuyPrice);
		query.bind(":averagesellprice", risk_.averageSellPrice);
		// 临时保留
		query.bind(":long_position_changed", risk_.longPosition); // 不可以为NULL，并且没有默认值
		query.bind(":short_position_changed", risk_.shortPosition); // 不可以为NULL，并且没有默认值
		// 临时保留 end
		query.bind(":resettime", risk_.resetTime);
		query.bind(":marketprice", risk_.marketPrice);
		query.bind(":theoreticalbeforeresetpositionpnl", risk_.dayPositionResultTheoretical);
		query.bind(":theoreticalafterresettradingpnl", risk_.dayTradeResultTheoretical);

		query.bind(":vanna", risk_.cashVanna);
		query.bind(":vomma", risk_.vomma);
		query.bind(":charm", risk_.cashCharm);
		query.bind(":veta", risk_.veta);
		query.bind(":rho", risk_.rho);
		query.bind(":color", risk_.cashColor);

		query.bind(":delta_position_changed", risk_.deltaPositionChanged);
		query.bind(":delta_invested_changed", risk_.deltaInvestedChanged);
		query.bind(":basis_position_changed", risk_.basisPositionChanged);
		query.bind(":basis_invested_changed", risk_.basisInvestedChanged);
		query.bind(":vega_position_changed", risk_.vegaPositionChanged);
		query.bind(":vega_invested_changed", risk_.vegaInvestedChanged);

		query.bind(":day_spread_result", risk_.daySpreadResult);
		query.bind(":day_penalty_result", risk_.dayPenaltyResult);

		query.bind(":delta_at_reset", risk_.deltaAtReset);
		query.bind(":basis_delta_at_reset", risk_.basisDeltaAtReset);
		query.bind(":gamma_at_reset", risk_.gammaAtReset);
		query.bind(":theta_at_reset", risk_.thetaAtReset);

		query.bind(":vega_at_reset", risk_.vegaAtReset);
		query.bind(":base_price_at_reset", risk_.basePriceAtReset);
		query.bind(":basis_at_reset", risk_.basisAtReset);
		query.bind(":time_to_expiry_at_reset", risk_.timeToExpiryAtReset);
		query.bind(":volatility_at_reset", risk_.volatilityAtReset);
		query.exec();
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert risk[" << toString(risk_) << "] failed，reason：" << ex.what());
	}
	return ret;
}

#define RISK_QUERY_SQL "SELECT instrumentid,portfolioid,exchangeid,longposition,shortposition,skewcashdelta,skewcashgamma,vega,theta,slope,updatetime,theoreticaltradingpnl,theoreticalvolatility,marketprice,theoreticalprice,theoreticalbaseprice, averagebuyprice, averagesellprice, resettime, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl, vanna, vomma, charm, veta, rho, color, delta_position_changed, delta_invested_changed, basis_position_changed, basis_invested_changed, vega_position_changed, vega_invested_changed, day_spread_result, day_penalty_result, delta_at_reset, basis_delta_at_reset, gamma_at_reset, theta_at_reset, vega_at_reset, base_price_at_reset, basis_at_reset, time_to_expiry_at_reset, volatility_at_reset from RISK"

std::vector<Risk> DatabaseManager::queryAllRisks()
{
	std::vector<Risk> ret;
	try
	{
		Statement query(_db, RISK_QUERY_SQL);
		while (query.executeStep())
		{
			Risk risk;
			int index = 0;
			STRCPY(risk.instrumentId, query.getColumn(index++).getText());
			risk.portfolioId = query.getColumn(index++).getInt();
			risk.exchangeId = static_cast<ExchangeId>(query.getColumn(index++).getInt());
			risk.longPosition = query.getColumn(index++).getInt();
			risk.shortPosition = query.getColumn(index++).getInt();

			// 可以删除
			risk.cashDelta = query.getColumn(index++).getDouble();
			risk.skewCashGamma = query.getColumn(index++).getDouble();
			risk.vega = query.getColumn(index++).getDouble();
			risk.theta = query.getColumn(index++).getDouble();
			risk.slopeRisk = query.getColumn(index++).getDouble();
			// 可以删除 end
			
			istringstream ss(query.getColumn(index++).getString());
			std::tm tm = {};
			ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
			risk.updateTime = (uint64_t)mktime(&tm);

			risk.theoreticalTradingPnL = query.getColumn(index++).getDouble();

			risk.theoreticalVolatility = query.getColumn(index++).getDouble();

			risk.marketPrice = query.getColumn(index++).getDouble();
			risk.theoreticalPrice = query.getColumn(index++).getDouble();
			risk.theoreticalBasePrice = query.getColumn(index++).getDouble();
			risk.averageBuyPrice = query.getColumn(index++).getDouble();
			risk.averageSellPrice = query.getColumn(index++).getDouble();

			STRCPY(risk.resetTime, query.getColumn(index++).getText());

			risk.dayPositionResultTheoretical = query.getColumn(index++).getDouble();
			risk.dayTradeResultTheoretical = query.getColumn(index++).getDouble();

			risk.cashVanna = query.getColumn(index++).getDouble();
			risk.vomma = query.getColumn(index++).getDouble();
			risk.cashCharm = query.getColumn(index++).getDouble();
			risk.veta = query.getColumn(index++).getDouble();
			risk.rho = query.getColumn(index++).getDouble();
			risk.cashColor = query.getColumn(index++).getDouble();

			risk.deltaPositionChanged = query.getColumn(index++).getDouble();
			risk.deltaInvestedChanged = query.getColumn(index++).getDouble();
			risk.basisPositionChanged = query.getColumn(index++).getDouble();
			risk.basisInvestedChanged = query.getColumn(index++).getDouble();
			risk.vegaPositionChanged = query.getColumn(index++).getDouble();
			risk.vegaInvestedChanged = query.getColumn(index++).getDouble();

			risk.daySpreadResult = query.getColumn(index++).getDouble();
			risk.dayPenaltyResult = query.getColumn(index++).getDouble();

			risk.deltaAtReset = query.getColumn(index++).getDouble();
			risk.basisDeltaAtReset = query.getColumn(index++).getDouble();
			risk.gammaAtReset = query.getColumn(index++).getDouble();

			risk.thetaAtReset = query.getColumn(index++).getDouble();
			risk.vegaAtReset = query.getColumn(index++).getDouble();
			risk.basePriceAtReset = query.getColumn(index++).getDouble();

			risk.basisAtReset = query.getColumn(index++).getDouble();
			risk.timeToExpiryAtReset = query.getColumn(index++).getDouble();
			risk.volatilityAtReset = query.getColumn(index++).getDouble();

			ret.push_back(risk);
		}
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询风险表失败，原因：" << ex.what());
	}
	return ret;
}

// Risk end

// Pro

bool DatabaseManager::upsertPositionProReset(PositionRecord const& positionRecord_)
{
	if (_positionsProResetUpsertQueue.try_enqueue(positionRecord_))
	{
		//LOG4CPLUS_DEBUG(_logger, "Position after reset enqueue succeeded:" << toString(positionRecord_));
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "Position after reset enqueue failed:" << toString(positionRecord_));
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "无法清空重置后持仓表, reason：" << ex.what());
	}
	return ret;
}


#define POSITIONPRORESETUPSERTSTATEMENT  "INSERT INTO POSITIONPRORESET (instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :shortposition, :averagebuyprice, :averagesellprice, :updatetime, :theoreticalprice) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, shortposition=excluded.shortposition, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, updatetime=excluded.updatetime, theoreticalprice=excluded.theoreticalprice"

bool DatabaseManager::syncUpsertPositionProReset(PositionRecord const& positionRecord_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入重置后持仓表，position=[" << toString(positionRecord_) << "]，因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, POSITIONPRORESETUPSERTSTATEMENT);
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert position after reset[" << toString(positionRecord_) << "] failed, reason：" << ex.what());
	}
	return ret;
}


#define POSITIONPRORESET_QUERY_SQL				"SELECT instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice from POSITIONPRORESET"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询重置后持仓表失败，原因：" << ex.what());
	}
	return ret;
}

// Pro end

// Pre

#define POSITIONPRERESETUPSERTSTATEMENT  "INSERT INTO POSITIONPRERESET (instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice) VALUES (:instrumentid, :portfolioid, :exchangeid, :longposition, :shortposition, :averagebuyprice, :averagesellprice, :updatetime, :theoreticalprice) ON CONFLICT(instrumentid, portfolioid, exchangeid) DO UPDATE SET longposition=excluded.longposition, shortposition=excluded.shortposition, averagebuyprice=excluded.averagebuyprice, averagesellprice=excluded.averagesellprice, updatetime=excluded.updatetime, theoreticalprice=excluded.theoreticalprice"

bool DatabaseManager::syncUpsertPositionPreReset(PositionRecord const& positionRecord_)
{
	if (!isReady())
	{
		LOG4CPLUS_ERROR(_logger, "无法插入重置前持仓表，position=[" << toString(positionRecord_) << "]，因为数据库未就绪！");
		return false;
	}
	bool ret = false;
	try
	{
		Statement query(_db, POSITIONPRERESETUPSERTSTATEMENT);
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "Upsert position before reset[" << toString(positionRecord_) << "] failed, reason：" << ex.what());
	}
	return ret;
}


#define POSITIONPRERESET_QUERY_SQL				"SELECT instrumentid, portfolioid, exchangeid, longposition, shortposition, averagebuyprice, averagesellprice, updatetime, theoreticalprice from POSITIONPRERESET"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询重置前持仓表失败，原因：" << ex.what());
	}
	return ret;
}

// Pre end

// BaseInfo

bool DatabaseManager::upsertBaseInfo(BaseInfo* pBaseInfo_)
{
    UpsertBaseInfoRequest request;
    request.pBaseInfo = pBaseInfo_;
    return _messageQueue.try_enqueue(request);
}

// 目前没有使用
bool DatabaseManager::deleteBaseInfo(BaseInfo* pBaseInfo_)
{
    DeleteBaseInfoRequest request;
    request.pBaseInfo = pBaseInfo_;
    return _messageQueue.try_enqueue(request);
}

// BaseInfo end

// Instrument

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
	dbins_.precloseprice = isnan(instrument_.preclosePrice) ? to_string(-1) : to_string(instrument_.preclosePrice);
	dbins_.presettleprice = isnan(instrument_.presettlePrice) ? to_string(-1) : to_string(instrument_.presettlePrice);
	dbins_.minTick = instrument_.minimumTick;
	// 合约的理论波动率入库 无意义
	dbins_.theoreticalvolatility = instrument_.theoreticalVolatility;
	// 合约的理论波动率入库 无意义 end 待删除

	// 合约的理论价入库
	dbins_.theoreticalprice = instrument_.theoreticalPrice;
	// 合约的理论价入库 end
	dbins_.bidoffset = instrument_.bidOffset;
	dbins_.askoffset = instrument_.askOffset;
	dbins_.maxRetries = toString(instrument_.maxRetries);

	dbins_.bidsidetradesallowed = toString(instrument_.bidSideTradesAllowed);
	dbins_.asksidetradesallowed = toString(instrument_.askSideTradesAllowed);
	dbins_.bidsidetradesautoclearallowed = toString(instrument_.bidSideTradesAutoClearAllowed);
	dbins_.asksidetradesautoclearallowed = toString(instrument_.askSideTradesAutoClearAllowed);
	dbins_.lots = toString(instrument_.lots);
	dbins_.volatilitybidspread = toString(instrument_.volatilityBidSpread);
	dbins_.volatilityaskspread = toString(instrument_.volatilityAskSpread);
	dbins_.basebidspread = toString(instrument_.baseBidSpread);
	dbins_.baseaskspread = toString(instrument_.baseAskSpread);
	dbins_.bidSideTradingFlag = toString(instrument_.bidSideTradingFlag);
	dbins_.askSideTradingFlag = toString(instrument_.askSideTradingFlag);
	dbins_.platformId = instrument_.platformId;
	dbins_.instrumentType = instrument_.instrumentType;
	dbins_.minVolume = instrument_.minVolume;
	dbins_.isOnlyResponding = instrument_.isOnlyResponding;
	dbins_.totalCancelCount = instrument_.totalCancelCount;
	dbins_.maxTotalCancelCount = instrument_.maxTotalCancelCount;
	dbins_.totalSendCount = instrument_.totalSendCount;
	dbins_.selfOrderSentVolume = instrument_.selfOrderSentVolume;
	dbins_.statisticTradingDay = instrument_.statisticTradingDay;
	dbins_.obligationFullfilCount = instrument_.obligationFullfilCount;
	dbins_.obligationCheckCount = instrument_.obligationCheckCount;
	dbins_.hedgevolatility = instrument_.hedgeVolatility;
	dbins_.netVolumeTraded = instrument_.netVolumeTraded;
	dbins_.hitFlag = instrument_.hitFlag;
	dbins_.hitLots = instrument_.hitLots;
    dbins_.isMM = instrument_.isMM;
    dbins_.hold = instrument_.hold;

    dbins_.faderBaseVolume = instrument_.faderBaseVolume;
    dbins_.spreadCoeff = instrument_.spreadCoeff;

	dbins_.refinstrumentid = instrument_.refInstrumentId;
	dbins_.insPricesuggestor = static_cast<unsigned char>(instrument_._insPriceSuggestor);

    dbins_.excludedFromForwardCalc = instrument_.excludedFromForwardCalc;
    dbins_.excludedFromVolatilityFit = instrument_.excludedFromVolatilityFit;

    dbins_.orderSpreadRatio = instrument_.orderSpreadRatio;
    dbins_.farThresh = instrument_.farThresh;
    dbins_.nearThresh = instrument_.nearThresh;
    dbins_.orderMinLots = instrument_.orderMinLots;
    dbins_.orderLots = instrument_.orderLots;
    dbins_.makeVolumeTotalVolume = instrument_.makeVolumeTotalVolume;
    dbins_.makeVolumeLongPosition = instrument_.makeVolumeLongPosition;
    dbins_.makeVolumeShortPosition = instrument_.makeVolumeShortPosition;
    dbins_.makeVolumeTradePercent = instrument_.makeVolumeTradePercent;
    dbins_.makeVolumeSpreadPnl = instrument_.makeVolumeSpreadPnl;
    dbins_.makeVolumePenaltyPnl = instrument_.makeVolumePenaltyPnl;
    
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
		LOG4CPLUS_ERROR(_logger, "更新合约时数据库合约enqueue失败, queue size=" << _instrumentsUpdateQueue.size_approx() << ", data size=" << sizeof(dbInstrument));
		return false;
	}
	return true;
}

#define INSTRUMENT_DELETE_SQL   "DELETE FROM instrument WHERE exchangeid=:exchangeid AND platformid=:platformid AND instrumentid=:instrumentid"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "同步删除合约失败，原因：" << ex.what());
	}
	return false;
}

// 这个接口目前没有调用 都是异步写入
bool DatabaseManager::syncUpdateInstrument(Instrument const& instrument_)
{
	DatabaseInstrument dbInstrument;
	if (!translateInstrument(instrument_, dbInstrument)) return false;
	return syncUpdateInstrument(dbInstrument);
}

#define INSTRUMENT_UPDATE_SQL   "UPDATE instrument set instrumentname = :0, expirydate = :1, kind = :2, strike = :3, multiplier = :4, underlyingid = :5, updatetime = strftime('%Y-%m-%d %H:%M:%f','now','localtime'), longposition = :6, precloseprice = :7, mintick = :8, shortposition = :9, presettleprice = :10, bidsidetradesallowed = :11, asksidetradesallowed = :12, lots = :13, volatilitybidspread = :14,  volatilityaskspread = :15, basebidspread = :16, baseaskspread = :17, theoreticalprice = :18, bidoffset = :19, askoffset = :20, maxretries = :21, btflag = :22, atflag = :23, instrumenttype=:24, minvolume=:25, isresponding=:26, obligatedresponsesec=:27, maxresponsedelaysec=:28, totalcancelcount=:29, maxtotalcancelcount=:30, bidsidetradesautoclearallowed=:31, asksidetradesautoclearallowed=:32, totalsendcancelcount=:33, selfordersentvolumetoday=:34, statistictradingday=:35, obligationfullfilcount=:36, obligationcheckcount=:37, hedgevolatility=:38, net_volume_traded=:39, refinstrumentid=:40 ,hit_flag=:41, hit_lots=:42, is_mm=:43, hold=:44, pricesuggestor=:45, fader_base_volume=:46, spread_coeff=:47, excluded_from_forward_calc=:48, excluded_from_volatility_fit=:49, order_spread_ratio=:50, far_thresh=:51, near_thresh=:52, order_min_lots=:53, order_lots=:54, make_volume_total_volume=:55, make_volume_long_position=:56, make_volume_short_position=:57, make_volume_trade_percent=:58, make_volume_spread_pnl=:59, make_volume_penalty_pnl=:60 where instrumentid = :61 and exchangeid = :62 and platformid=:63"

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
		query.bind(index++, dbInstrument_.lots);
		query.bind(index++, dbInstrument_.volatilitybidspread);
		query.bind(index++, dbInstrument_.volatilityaskspread);

		query.bind(index++, dbInstrument_.basebidspread);
		query.bind(index++, dbInstrument_.baseaskspread);
		if (isnan(dbInstrument_.theoreticalprice))
		{
			query.bind(index++, -1);// theoreticalprice代替theoreticalvolatility的位置
		}
		else
		{
			query.bind(index++, dbInstrument_.theoreticalprice);// theoreticalprice代替theoreticalvolatility的位置
		}
		query.bind(index++, dbInstrument_.bidoffset);
		query.bind(index++, dbInstrument_.askoffset);

		query.bind(index++, dbInstrument_.maxRetries);
		query.bind(index++, dbInstrument_.bidSideTradingFlag);
		query.bind(index++, dbInstrument_.askSideTradingFlag);
		query.bind(index++, static_cast<int>(dbInstrument_.instrumentType));
		query.bind(index++, dbInstrument_.minVolume);

		query.bind(index++, dbInstrument_.isOnlyResponding);

		query.bind(index++, dbInstrument_.obligatedResponseSec); // 废弃字段
		query.bind(index++, dbInstrument_.maxResponseDelaySec); // 废弃字段

		query.bind(index++, dbInstrument_.totalCancelCount);
		query.bind(index++, dbInstrument_.maxTotalCancelCount);

		query.bind(index++, dbInstrument_.bidsidetradesautoclearallowed);
		query.bind(index++, dbInstrument_.asksidetradesautoclearallowed);
		query.bind(index++, dbInstrument_.totalSendCount);
		query.bind(index++, dbInstrument_.selfOrderSentVolume);
		query.bind(index++, dbInstrument_.statisticTradingDay);

		query.bind(index++, dbInstrument_.obligationFullfilCount);
		query.bind(index++, dbInstrument_.obligationCheckCount);
		query.bind(index++, dbInstrument_.hedgevolatility);
		query.bind(index++, dbInstrument_.netVolumeTraded);
		query.bind(index++, dbInstrument_.refinstrumentid);

		query.bind(index++, dbInstrument_.hitFlag);
		query.bind(index++, dbInstrument_.hitLots);
        query.bind(index++, dbInstrument_.isMM);
        query.bind(index++, dbInstrument_.hold);
		query.bind(index++, dbInstrument_.insPricesuggestor);

		query.bind(index++, dbInstrument_.faderBaseVolume);
		query.bind(index++, dbInstrument_.spreadCoeff);

        query.bind(index++, dbInstrument_.excludedFromForwardCalc);
        query.bind(index++, dbInstrument_.excludedFromVolatilityFit);

		query.bind(index++, dbInstrument_.orderSpreadRatio);
		query.bind(index++, dbInstrument_.farThresh);
		query.bind(index++, dbInstrument_.nearThresh);
		query.bind(index++, dbInstrument_.orderMinLots);
		query.bind(index++, dbInstrument_.orderLots);
		query.bind(index++, dbInstrument_.makeVolumeTotalVolume);
		query.bind(index++, dbInstrument_.makeVolumeLongPosition);
		query.bind(index++, dbInstrument_.makeVolumeShortPosition);
		query.bind(index++, dbInstrument_.makeVolumeTradePercent);
		query.bind(index++, dbInstrument_.makeVolumeSpreadPnl);
		query.bind(index++, dbInstrument_.makeVolumePenaltyPnl);

		query.bind(index++, dbInstrument_.instrumentId);
		query.bind(index++, dbInstrument_.exchangeId);
		query.bind(index++, static_cast<int>(dbInstrument_.platformId));

		query.exec();

		ret = true;
	}
	catch (exception& ex)
	{
		ret = false;
		LOG4CPLUS_ERROR(_logger, "更新合约失败，原因：" << ex.what());
	}

	return ret;
}

#define INSTRUMENT_BASEINFO_INSERT_OR_UPDATE_SQL "INSERT INTO instrument (instrumentname, expirydate, kind, strike, multiplier, underlyingid, updatetime, longposition, precloseprice, mintick, shortposition, presettleprice, instrumentid, exchangeid, upperlimit, lowerlimit, todaylongnetopen, todayshortnetopen, instrumenttype, platformid) VALUES (:0,:1,:2,:3,:4,:5,strftime('%Y-%m-%d %H:%M:%f','now','localtime'),:6,:7,:8,:9,:10,:11,:12,:13,:14,:15,:16,:17,:18) ON CONFLICT(instrumentid,exchangeid,platformid) DO UPDATE SET instrumentname=excluded.instrumentname, expirydate=excluded.expirydate, kind=excluded.kind, strike = excluded.strike, multiplier=excluded.multiplier, updatetime=excluded.updatetime, longposition=excluded.longposition, precloseprice=excluded.precloseprice, mintick=excluded.mintick, shortposition=excluded.shortposition, presettleprice=excluded.presettleprice, upperlimit=excluded.upperlimit, lowerlimit=excluded.lowerlimit, todaylongnetopen=excluded.todaylongnetopen, todayshortnetopen=excluded.todayshortnetopen, instrumenttype=excluded.instrumenttype"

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
			query.bind(index++, isnan(instrument.preclosePrice) ? -1 : instrument.preclosePrice); // 废弃字段 无意义 柜台查询不到这个信息
			query.bind(index++, instrument.minimumTick);
			query.bind(index++, instrument.totalShortPosition);

			query.bind(index++, isnan(instrument.presettlePrice) ? -1 : instrument.presettlePrice); // 废弃字段 无意义 柜台查询不到这个信息
			query.bind(index++, instrument.instrumentId);
			query.bind(index++, to_string(instrument.exchangeId));
			query.bind(index++, instrument.upperLimit); // 废弃字段 无意义 柜台查询不到这个信息
			query.bind(index++, instrument.lowerLimit); // 废弃字段 无意义 柜台查询不到这个信息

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
	catch (exception& ex)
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
	catch (exception& ex)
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
		ss << "'" << instrumentId << "' ";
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

#define EXPIRY_EXPDATE_UPDATE_SQL    "UPDATE expiry SET expiry_date = :1  WHERE underlying_id = :2 and expiry_date = :3"

void DatabaseManager::updateExpiryExpdateInfo(std::unordered_map<ExpDateChangeInfo, int64_t, ExpDateChangeInfoHasher> &infos)
{
	for (auto &i : infos)
	{
		auto id = i.first.underlyingId;
		auto oldexp = i.first.oldExp;
		auto newexp = i.second;

		try
		{
			Statement query(_db, EXPIRY_EXPDATE_UPDATE_SQL);
			int index = 1;
			query.bind(index++, newexp);
			query.bind(index++, id);
			query.bind(index++, oldexp);
			query.exec();
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "更新期限到期日[" << id << "]失败，原因：" << ex.what());
			continue;
		}
	}
}

#define CURVE_EXPDATE_UPDATE_SQL    "UPDATE VOLATILITYCURVE SET expdate = :1  WHERE underlyingid = :2 and expdate = :3"

void DatabaseManager::updateCurveExpdateInfo(std::unordered_map<ExpDateChangeInfo, int64_t, ExpDateChangeInfoHasher> &infos)
{
	for (auto &i : infos)
	{
		auto id = i.first.underlyingId;
		auto oldexp = i.first.oldExp;
		auto newexp = i.second;

		try
		{
			Statement query(_db, CURVE_EXPDATE_UPDATE_SQL);
			int index = 1;
			query.bind(index++, newexp);
			query.bind(index++, id);
			query.bind(index++, oldexp);
			query.exec();
		}
		catch (exception& ex)
		{
			LOG4CPLUS_ERROR(_logger, "更新曲线到期日[" << id << "]失败，原因：" << ex.what());
			continue;
		}
	}
}

// 查询未删除合约
#define INSTRUMENT_BASEINFO_QUERY_SQL    "SELECT instrumentid, expirydate, kind, underlyingid FROM instrument WHERE isdeleted='N' and instrumenttype!=7"

// 查询所有合约
// #define INSTRUMENT_BASEINFO_QUERY_SQL    "SELECT instrumentid, expirydate, kind, underlyingid FROM instrument WHERE instrumenttype!=7"

std::vector<DatabaseInsBaseInfo> DatabaseManager::queryAllInstrumentsBaseinfo()
{
	vector<DatabaseInsBaseInfo> rtn;
	string sql = INSTRUMENT_BASEINFO_QUERY_SQL;
	try
	{
		Statement query(_db, sql);
		while (query.executeStep())
		{
			int index = 0;
			DatabaseInsBaseInfo insbase;
			insbase.instrumentid = query.getColumn(index++).getString();
			insbase.expiryDate = query.getColumn(index++).getInt64();
			insbase.kind = query.getColumn(index++).getString();
			insbase.underlyingid = query.getColumn(index++).getString();

			rtn.push_back(insbase);
		}
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询合约基础信息失败，原因：" << ex.what());
        return {};
	}
	return rtn;
}


// 合约数据表 instrument
#define INSTRUMENT_QUERY_SQL    "SELECT instrumentid,instrumentname,expirydate,kind,strike,multiplier,underlyingid,updatetime,longposition,precloseprice,mintick,exchangeid,shortposition,presettleprice,bidsidetradesallowed,asksidetradesallowed,lots,volatilitybidspread,volatilityaskspread,basebidspread,baseaskspread,theoreticalprice,bidoffset,askoffset,upperlimit,lowerlimit,todaylongnetopen,todayshortnetopen,maxretries,btflag,atflag,instrumenttype,platformid,minvolume,isresponding,obligatedresponsesec,maxresponsedelaysec,totalcancelcount,maxtotalcancelcount,bidsidetradesautoclearallowed,asksidetradesautoclearallowed,totalsendcancelcount,selfordersentvolumetoday,statistictradingday,obligationfullfilcount,obligationcheckcount,hedgevolatility,net_volume_traded,refinstrumentid,hit_flag, hit_lots, is_mm, hold, pricesuggestor, fader_base_volume, spread_coeff, excluded_from_forward_calc, excluded_from_volatility_fit, order_spread_ratio, far_thresh, near_thresh, order_min_lots, order_lots, make_volume_total_volume, make_volume_long_position, make_volume_short_position, make_volume_trade_percent, make_volume_spread_pnl, make_volume_penalty_pnl  FROM instrument WHERE isdeleted='N' and instrumenttype!=7"

// 增加过滤consoladator合约 instrumenttype!=7

bool DatabaseManager::queryAllInstruments(std::vector<DatabaseInstrument>& dbInstruments)
{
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
			ins.strike = query.getColumn(index++).getDouble();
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

			ins.lots = query.getColumn(index++).getString();
			ins.volatilitybidspread = query.getColumn(index++).getString();
			ins.volatilityaskspread = query.getColumn(index++).getString();
			ins.basebidspread = query.getColumn(index++).getString();
			ins.baseaskspread = query.getColumn(index++).getString();

			ins.theoreticalprice = query.getColumn(index++).getDouble();
			ins.bidoffset = query.getColumn(index++).getDouble();
			ins.askoffset = query.getColumn(index++).getDouble();
			ins.upperLimit = query.getColumn(index++).getDouble();
			ins.lowerLimit = query.getColumn(index++).getDouble();

			ins.todayLongPosition = query.getColumn(index++).getInt();
			ins.todayShortPosition = query.getColumn(index++).getInt();
			ins.maxRetries = query.getColumn(index++).getString();
			ins.bidSideTradingFlag = query.getColumn(index++).getString();
			ins.askSideTradingFlag = query.getColumn(index++).getString();

			ins.instrumentType = static_cast<InstrumentType>(query.getColumn(index++).getInt());
			ins.platformId = static_cast<PlatformId>(query.getColumn(index++).getInt());
			ins.minVolume = query.getColumn(index++).getInt();
			ins.isOnlyResponding = query.getColumn(index++).getInt();

			ins.obligatedResponseSec = query.getColumn(index++).getInt(); //废弃字段
			ins.maxResponseDelaySec = query.getColumn(index++).getInt(); //废弃字段

			ins.totalCancelCount = query.getColumn(index++).getInt();
			ins.maxTotalCancelCount = query.getColumn(index++).getInt();

			ins.bidsidetradesautoclearallowed = query.getColumn(index++).getString();
			ins.asksidetradesautoclearallowed = query.getColumn(index++).getString();
			ins.totalSendCount = query.getColumn(index++).getInt();
			ins.selfOrderSentVolume = query.getColumn(index++).getInt();
			ins.statisticTradingDay = query.getColumn(index++).getInt();

			ins.obligationFullfilCount = query.getColumn(index++).getInt();
			ins.obligationCheckCount = query.getColumn(index++).getInt();
			ins.hedgevolatility = query.getColumn(index++).getDouble();

			ins.netVolumeTraded = query.getColumn(index++).getInt();
			ins.refinstrumentid = query.getColumn(index++).getString();
			ins.hitFlag = query.getColumn(index++).getInt();
			ins.hitLots = query.getColumn(index++).getInt();

			ins.isMM = query.getColumn(index++).getInt();
			ins.hold = query.getColumn(index++).getInt();
			ins.insPricesuggestor = query.getColumn(index++).getInt();
			ins.faderBaseVolume = query.getColumn(index++).getInt();
			ins.spreadCoeff = query.getColumn(index++).getDouble();
			// 新增字段end
			ins.excludedFromForwardCalc = query.getColumn(index++).getInt();// dev新增
			ins.excludedFromVolatilityFit = query.getColumn(index++).getInt();// dev新增

            ins.orderSpreadRatio = query.getColumn(index++).getDouble();
            ins.farThresh = query.getColumn(index++).getDouble();
            ins.nearThresh = query.getColumn(index++).getDouble();
            ins.orderMinLots = query.getColumn(index++).getInt();
            ins.orderLots = query.getColumn(index++).getInt();
            ins.makeVolumeTotalVolume = query.getColumn(index++).getInt();
            ins.makeVolumeLongPosition = query.getColumn(index++).getInt();
            ins.makeVolumeShortPosition = query.getColumn(index++).getInt();
            ins.makeVolumeTradePercent = query.getColumn(index++).getDouble();
            ins.makeVolumeSpreadPnl = query.getColumn(index++).getDouble();
            ins.makeVolumePenaltyPnl = query.getColumn(index++).getDouble();

			dbInstruments.push_back(ins);
		}
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询合约表失败，原因：" << ex.what());
        return false;
	}
	return true;
}

// Instrument end

// Strategy

#define STRATEGY_INSERT_SQL     "INSERT INTO strategy VALUES (:0, :1, :2, :3, :4, :5, :6, :7, :8, :9, :10, :11, :12, :13) "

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
		query.bind(index++, strategy_.isAlive ? "Y" : "N");
		query.bind(index++, strategy_.comments);
		query.bind(index++, strategy_.parameters);
		query.bind(index++, to_string(strategy_.level));
		query.bind(index++, strategy_.isQuoting ? "Y" : "N");
		query.bind(index++, strategy_.useQuote ? "Y" : "N");
		query.bind(index++, strategy_.isQuoteDeleteRequired ? "Y" : "N");
		query.bind(index++, strategy_.beGrouped ? "Y" : "N");
		query.bind(index++, to_string(strategy_.groupId));
		query.bind(index++, strategy_.isAffinity? "Y" : "N");
		query.exec();
		ret = true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入策略表失败，原因：" << ex.what());
		ret = false;
	}
	return ret;
}

#define STRATEGY_UPDATE_SQL     "UPDATE strategy SET PRICINGSUGGESTIONID = :0, PORTFOLIOID = :1, STRATEGYTYPEID = :2, ISALIVE = :3, PARAMETERS = :4, COMMENTS= :5, LEVEL_=:6, ISQUOTING=:7, USEQUOTE=:8, ISQUOTEDELETEREQUIRED=:9, begrouped=:10, groupid=:11, isaffinity=:12 WHERE STRATEGYID = :13"

bool DatabaseManager::syncUpdateStrategy(DatabaseStrategy const& strategy_)
{
	if (!isReady()) return false;
	bool ret = false;
	try
	{
		Statement query(_db, STRATEGY_UPDATE_SQL);
		int index = 1;
		query.bind(index++, to_string(strategy_.priceSuggestor));
		query.bind(index++, to_string(strategy_.portfolioId));
		query.bind(index++, to_string(strategy_.strategyTypeId));
		query.bind(index++, strategy_.isAlive ? "Y" : "N");
		query.bind(index++, strategy_.parameters);
		query.bind(index++, strategy_.comments);
		query.bind(index++, to_string(strategy_.level));
		query.bind(index++, strategy_.isQuoting ? "Y" : "N");
		query.bind(index++, strategy_.useQuote ? "Y" : "N");
		query.bind(index++, strategy_.isQuoteDeleteRequired ? "Y" : "N");
		query.bind(index++, strategy_.beGrouped ? "Y" : "N");
		query.bind(index++, to_string(strategy_.groupId));
		query.bind(index++, strategy_.isAffinity? "Y" : "N");
		query.bind(index++, strategy_.strategyId);
		query.exec();

		ret = true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新策略表失败，原因：" << ex.what());
	}
	return ret;
}

#define STRATEGY_QUERY_SQL      "SELECT STRATEGYID,PRICINGSUGGESTIONID,PORTFOLIOID,STRATEGYTYPEID,ISALIVE,COMMENTS,PARAMETERS,LEVEL_,ISQUOTING,USEQUOTE,ISQUOTEDELETEREQUIRED,begrouped,groupid,isaffinity from strategy"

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
			strategy.beGrouped = query.getColumn(index++).getString() == "Y";
			strategy.groupId = query.getColumn(index++).getInt();
			strategy.isAffinity = query.getColumn(index++).getString() == "Y";
			ret.push_back(strategy);
		}
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询策略表失败，原因：" << ex.what());
	}

	return ret;
}

// Strategy end

// 通知表NOTIFICATION
#define NOTIFICATION_INSERT_SQL	"INSERT INTO notifications (id, server, type, message, timestp) VALUES (:0, :1, :2, :3, :4)"

bool DatabaseManager::syncInsertNotification(NotificationData const& notification_)
{
	LOG4CPLUS_DEBUG(_logger, "插入风险提示信息...");
	if (!isReady()) return false;
	bool ret = false;
	try
	{
		// string sql = NOTIFICATION_INSERT_SQL;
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "插入风险提示信息失败，原因：" << ex.what());
	}

	return ret;
}

#define	NOTIFICATION_QUERY_SQL	"SELECT id,server,type,message,timestp FROM notifications"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询风险提示信息失败，原因：" << ex.what());
	}

	LOG4CPLUS_DEBUG(_logger, "接收到风险提示信息，个数：" << to_string(ret.size()));
	return ret;
}

#define RISKCONTROLLERPARAMETERS_INSERT_OR_UPDATE_SQL	"INSERT INTO riskcontrollerparameters(relativepricelimit,absolutepricelimit,positionlimit,volumelimit,scope) VALUES(:1, :2, :3, :4, :5) ON CONFLICT(scope) DO UPDATE SET relativepricelimit=excluded.relativepricelimit,absolutepricelimit=excluded.absolutepricelimit,positionlimit=excluded.positionlimit, volumelimit=excluded.volumelimit"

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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "更新风控因子失败，原因：" << ex.what());
	}
	return ret;
}

#define RISKCONTROLLERPARAMETERS_QUERY_SQL	"SELECT relativepricelimit,absolutepricelimit,positionlimit,volumelimit,scope FROM riskcontrollerparameters"

std::vector<RiskControllerParameters> DatabaseManager::queryAllRiskControllerParameters()
{
	LOG4CPLUS_DEBUG(_logger, "接收所有风控因子...");
	std::vector<RiskControllerParameters> ret;
	try
	{
		string sql = RISKCONTROLLERPARAMETERS_QUERY_SQL;
		Statement query(_db, sql);

		while (query.executeStep())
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
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "查询风控因子失败，原因：" << ex.what());
	}

	LOG4CPLUS_DEBUG(_logger, "接收到风控因子");
	return ret;
}

int DatabaseManager::queryNextTradeIdToday()
{
    using namespace std::chrono;
    using namespace date;
    system_clock::time_point startTimeOfDay = floor<days>(system_clock::now()) - 8h;
    system_clock::time_point endTimeOfDay = startTimeOfDay + 24h;
    Statement qry(_db, "SELECT max(cast(tradeid as int)) FROM trades WHERE tradedtime > :start_time AND tradedtime < :end_time");
    qry.bind(":start_time", duration_cast<milliseconds>(startTimeOfDay.time_since_epoch()).count());
    qry.bind(":end_time", duration_cast<milliseconds>(endTimeOfDay.time_since_epoch()).count());
    int maxTradeId = 0;
    if (qry.executeStep())
    {
        maxTradeId = qry.getColumn(0).getInt() + 1;
    }
    LOG4CPLUS_INFO(_logger, "MaxTradeId=" << maxTradeId);
    return maxTradeId;
}


// Expiry

bool DatabaseManager::upsertExpiry(Expiry* pExpiry_)
{
    UpsertExpiryRequest request;
    request.pExpiry = pExpiry_;
    return _messageQueue.try_enqueue(request);
}

bool DatabaseManager::deleteExpiry(Expiry* pExpiry_)
{
    DeleteExpiryRequest request;
    request.pExpiry = pExpiry_;
    return _messageQueue.try_enqueue(request);
}

// Expiry end

std::vector<DatabaseExpiry> DatabaseManager::queryAllExpiriesDev()
{
    vector<DatabaseExpiry> rtn;
    static string sql = "SELECT "\
		"exchange_id,"\
		"expiry_date,"\
		"base_instrument_id,"\
		"base_instrument_multiplier,"\
		"underlying_id,"\
		"product_id,"\
		"interest_rate,"\
		"quote_flag,"\
		"respond_flag,"\
		"hit_flag,"\
		"option_pricing_model,"\
		"obligated_response_sec,"\
		"max_response_delay_sec,"\
		"base_offset,"\
		"underlying_offset,"\
		"base_adjustment,"\
		"theoretical_price,"\
		"future_hedge_intercept,"\
		"future_hedge_slope,"\
		"future_hedge_margin,"\
		"future_hedge_max_position,"\
		"future_hedge_min_intercept,"\
		"base_spread,"\
		"max_base_penalty,"\
		"max_base_penalty_risk,"\
		"atm_spread,"\
		"max_atm_penalty,"\
		"max_atm_penalty_risk,"\
		"skew_spread,"\
		"max_skew_penalty,"\
		"max_skew_penalty_risk,"\
		"convex_spread,"\
		"max_convex_penalty,"\
		"max_convex_penalty_risk,"\
		"slope_spread,"\
		"max_slope_penalty,"\
		"max_slope_penalty_risk,"\
		"spread,"\
		"fader_volume_base,"\
		"base_offset_cycle,"\
		"target_delta,"\
		"target_atm_sensi,"\
		"target_skew_sensi,"\
		"target_convex_sensi,"\
		"target_pslope_sensi,"\
		"target_cslope_sensi,"\
		"quote_multiplier,"\
		"hit_multiplier,"\
		"valid_base_spread_ratio,"\
		"forward_volume_threshold,"\
		"mintick,"\
		"origin_base_future_instrumentid,"\
		"obligation_lots,"\
		"response_delay_sec,"\
		"max_spread_alpha,"\
		"future_hedge_flag,"\
		"is_main_expiry,"\
		"quote_allow_excmax_flag,"\
		"quote_alone_flag,"\
		"implied_vol_volume_threshold,"\
		"diming_flag,"\
		"diming_multiplier,"\
		"vol_panic_multiplier "\
		"FROM expiry WHERE deleted=0";
    try
    {
        Statement query(_db, sql);
        while (query.executeStep())
        {
            int index = 0;
            DatabaseExpiry expiry;
            expiry.exchangeId = query.getColumn(index++).getInt();
            expiry.expDate = query.getColumn(index++).getInt64();
            expiry.baseInstrumentId = query.getColumn(index++).getString();
            expiry.baseInstrumentMultiplier = query.getColumn(index++).getInt();

            expiry.underlyingId = query.getColumn(index++).getString();
            expiry.productId = query.getColumn(index++).getString();
            expiry.interestRate = query.getColumn(index++).getDouble();
            expiry.quoteFlag = query.getColumn(index++).getInt();
            expiry.respondFlag = query.getColumn(index++).getInt();
            expiry.hitFlag = query.getColumn(index++).getInt();

            expiry.optionPricingModel = query.getColumn(index++).getInt();
            expiry.obligatedResponseSec = query.getColumn(index++).getInt();
            expiry.maxResponseDelaySec = query.getColumn(index++).getInt();

            expiry.baseOffset = query.getColumn(index++).getDouble();
            expiry.underlyingOffset = query.getColumn(index++).getDouble();
            expiry.baseAdjustment = query.getColumn(index++).getDouble();
            expiry.theoreticalPrice = query.getColumn(index++).getDouble();

            expiry.futureHedgeIntercept = query.getColumn(index++).getDouble();
            expiry.futureHedgeSlope = query.getColumn(index++).getDouble();
            expiry.futureHedgeMargin = query.getColumn(index++).getDouble();
            expiry.futureHedgeMaxPosition = query.getColumn(index++).getInt();
            expiry.futureHedgeMinIntercept = query.getColumn(index++).getDouble();

            expiry.baseSpread = query.getColumn(index++).getDouble();
            expiry.maxBasePenalty = query.getColumn(index++).getDouble();
            expiry.maxBasePenaltyRisk = query.getColumn(index++).getDouble();
            
			expiry.atmSpread = query.getColumn(index++).getDouble();
            expiry.maxAtmPenalty = query.getColumn(index++).getDouble();
            expiry.maxAtmPenaltyRisk = query.getColumn(index++).getDouble();
            
			expiry.skewSpread = query.getColumn(index++).getDouble();
            expiry.maxSkewPenalty = query.getColumn(index++).getDouble();
            expiry.maxSkewPenaltyRisk = query.getColumn(index++).getDouble();
            
			expiry.convexSpread = query.getColumn(index++).getDouble();
            expiry.maxConvexPenalty = query.getColumn(index++).getDouble();
            expiry.maxConvexPenaltyRisk = query.getColumn(index++).getDouble();
            
			expiry.slopeSpread = query.getColumn(index++).getDouble();
            expiry.maxSlopePenalty = query.getColumn(index++).getDouble();
            expiry.maxSlopePenaltyRisk = query.getColumn(index++).getDouble();

            expiry.spread = query.getColumn(index++).getDouble();
			query.getColumn(index++).getInt();
            expiry.baseOffsetCycle = query.getColumn(index++).getInt();

            expiry.targetDelta = query.getColumn(index++).getDouble();
            expiry.targetAtmSensi = query.getColumn(index++).getDouble();
            expiry.targetSkewSensi = query.getColumn(index++).getDouble();
            expiry.targetConvexSensi = query.getColumn(index++).getDouble();
            expiry.targetPslopeSensi = query.getColumn(index++).getDouble();
            expiry.targetCslopeSensi = query.getColumn(index++).getDouble();

            expiry.quoteMultiplier = query.getColumn(index++).getDouble();
            expiry.hitMultiplier = query.getColumn(index++).getDouble();
            expiry.validBaseSpreadRatio = query.getColumn(index++).getDouble();
            expiry.forwardVolumeThreshold = query.getColumn(index++).getInt();

			expiry.minTickMultiplier = query.getColumn(index++).getInt();
			expiry.originBaseFutureInstrumentId = query.getColumn(index++).getString();

			// 贝叶斯迁移字段
			expiry.obligationLots = query.getColumn(index++).getInt();
			expiry.responseDelaySec = query.getColumn(index++).getInt();
			expiry.maxSpreadAlpha = query.getColumn(index++).getDouble();
			// 贝叶斯迁移字段end
			expiry.futureHedgeFlag = query.getColumn(index++).getInt();
			expiry.isMainExpiry = query.getColumn(index++).getInt();
			// 回应询价迭代
			expiry.quoteAllowExcMaxFlag = query.getColumn(index++).getInt();
			expiry.quoteAloneFlag = query.getColumn(index++).getInt();
			// 回应询价迭代 end
			expiry.impliedVolVolumeThreshold = query.getColumn(index++).getInt();
			expiry.dimingFlag = query.getColumn(index++).getInt();
            expiry.dimingMultiplier = query.getColumn(index++).getDouble();
            expiry.volPanicMultiplier = query.getColumn(index++).getDouble();
            rtn.push_back(expiry);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Qry all expiries failed: " << ex.what());
    }
    return rtn;
}

bool DatabaseManager::syncUpsertExpiry(Expiry* pExpiry_)
{
    static const string sql = "INSERT INTO expiry ("
        "exchange_id,"
        "expiry_date,"
        "base_instrument_id,"
        "base_instrument_multiplier,"
        "underlying_id,"
        "product_id,"
        "interest_rate,"
        "quote_flag,"
        "respond_flag,"
        "hit_flag,"
        "option_pricing_model,"
        "obligated_response_sec,"
        "max_response_delay_sec,"
        "base_offset,"
        "underlying_offset,"
        "base_adjustment,"
        "theoretical_price,"
        "future_hedge_intercept,"
        "future_hedge_slope,"
        "future_hedge_margin,"
        "future_hedge_max_position,"
        "future_hedge_min_intercept,"
        "base_spread,"
        "max_base_penalty,"
        "max_base_penalty_risk,"
        "atm_spread,"
        "max_atm_penalty,"
        "max_atm_penalty_risk,"
        "skew_spread,"
        "max_skew_penalty,"
        "max_skew_penalty_risk,"
        "convex_spread,"
        "max_convex_penalty,"
        "max_convex_penalty_risk,"
        "slope_spread,"
        "max_slope_penalty,"
        "max_slope_penalty_risk,"
        "spread,"
        "fader_volume_base,"
        "base_offset_cycle,"
        "target_delta,"
        "target_atm_sensi,"
        "target_skew_sensi,"
        "target_convex_sensi,"
        "target_pslope_sensi,"
        "target_cslope_sensi,"
        "quote_multiplier,"
        "hit_multiplier,"
        "deleted,"
        "mintick,"
        "origin_base_future_instrumentid,"
        "valid_base_spread_ratio,"
        "forward_volume_threshold,"
        "obligation_lots,"
        "response_delay_sec,"
        "max_spread_alpha,"
        "future_hedge_flag,"
        "is_main_expiry,"
        "quote_allow_excmax_flag,"
        "quote_alone_flag,"
        "implied_vol_volume_threshold,"
        "diming_flag,"
        "diming_multiplier,"
        "vol_panic_multiplier"
        ") VALUES ("
        ":exchange_id,"
        ":expiry_date,"
        ":base_instrument_id,"
        ":base_instrument_multiplier,"
        ":underlying_id,"
        ":product_id,"
        ":interest_rate,"
        ":quote_flag,"
        ":respond_flag,"
        ":hit_flag,"
        ":option_pricing_model,"
        ":obligated_response_sec,"
        ":max_response_delay_sec,"
        ":base_offset,"
        ":underlying_offset,"
        ":base_adjustment,"
        ":theoretical_price,"
        ":future_hedge_intercept,"
        ":future_hedge_slope,"
        ":future_hedge_margin,"
        ":future_hedge_max_position,"
        ":future_hedge_min_intercept,"
        ":base_spread,"
        ":max_base_penalty,"
        ":max_base_penalty_risk,"
        ":atm_spread,"
        ":max_atm_penalty,"
        ":max_atm_penalty_risk,"
        ":skew_spread,"
        ":max_skew_penalty,"
        ":max_skew_penalty_risk,"
        ":convex_spread,"
        ":max_convex_penalty,"
        ":max_convex_penalty_risk,"
        ":slope_spread,"
        ":max_slope_penalty,"
        ":max_slope_penalty_risk,"
        ":spread,"
        ":fader_volume_base,"
        ":base_offset_cycle,"
        ":target_delta,"
        ":target_atm_sensi,"
        ":target_skew_sensi,"
        ":target_convex_sensi,"
        ":target_pslope_sensi,"
        ":target_cslope_sensi,"
        ":quote_multiplier,"
        ":hit_multiplier,"
        ":deleted,"
        ":mintick,"
        ":origin_base_future_instrumentid,"
        ":valid_base_spread_ratio,"
        ":forward_volume_threshold,"
        ":obligation_lots,"
        ":response_delay_sec,"
        ":max_spread_alpha,"
        ":future_hedge_flag,"
        ":is_main_expiry,"
        ":quote_allow_excmax_flag,"
        ":quote_alone_flag,"
        ":implied_vol_volume_threshold,"
        ":diming_flag,"
        ":diming_multiplier,"
        ":vol_panic_multiplier"
        ") ON CONFLICT(product_id, expiry_date)"
        " DO UPDATE SET "
        "exchange_id=:exchange_id,"
        "expiry_date=:expiry_date,"
        "base_instrument_id=:base_instrument_id,"
        "base_instrument_multiplier=:base_instrument_multiplier,"
        "underlying_id=:underlying_id,"
        "product_id=:product_id,"
        "interest_rate=:interest_rate,"
        "quote_flag=:quote_flag,"
        "respond_flag=:respond_flag,"
        "hit_flag=:hit_flag,"
        "option_pricing_model=:option_pricing_model,"
        "obligated_response_sec=:obligated_response_sec,"
        "max_response_delay_sec=:max_response_delay_sec,"
        "base_offset=:base_offset,"
        "underlying_offset=:underlying_offset,"
        "base_adjustment=:base_adjustment,"
        "theoretical_price=:theoretical_price,"
        "theoretical_price=:theoretical_price,"
        "future_hedge_intercept=:future_hedge_intercept,"
        "future_hedge_slope=:future_hedge_slope,"
        "future_hedge_margin=:future_hedge_margin,"
        "future_hedge_max_position=:future_hedge_max_position,"
        "future_hedge_min_intercept=:future_hedge_min_intercept,"
        "base_spread=:base_spread,"
        "max_base_penalty=:max_base_penalty,"
        "max_base_penalty_risk=:max_base_penalty_risk,"
        "atm_spread=:atm_spread,"
        "max_atm_penalty=:max_atm_penalty,"
        "max_atm_penalty_risk=:max_atm_penalty_risk,"
        "skew_spread=:skew_spread,"
        "max_skew_penalty=:max_skew_penalty,"
        "max_skew_penalty_risk=:max_skew_penalty_risk,"
        "convex_spread=:convex_spread,"
        "max_convex_penalty=:max_convex_penalty,"
        "max_convex_penalty_risk=:max_convex_penalty_risk,"
        "slope_spread=:slope_spread,"
        "max_slope_penalty=:max_slope_penalty,"
        "max_slope_penalty_risk=:max_slope_penalty_risk,"
        "spread=:spread,"
        "fader_volume_base=:fader_volume_base,"
        "base_offset_cycle=:base_offset_cycle,"
        "target_delta=:target_delta,"
        "target_atm_sensi=:target_atm_sensi,"
        "target_skew_sensi=:target_skew_sensi,"
        "target_convex_sensi=:target_convex_sensi,"
        "target_pslope_sensi=:target_pslope_sensi,"
        "target_cslope_sensi=:target_cslope_sensi,"
        "quote_multiplier=:quote_multiplier,"
        "hit_multiplier=:hit_multiplier,"
        "deleted=:deleted,"
		"mintick=:mintick,"
		"origin_base_future_instrumentid=:origin_base_future_instrumentid,"
		"valid_base_spread_ratio=:valid_base_spread_ratio,"
		"forward_volume_threshold=:forward_volume_threshold,"
		"obligation_lots=:obligation_lots,"
		"response_delay_sec=:response_delay_sec,"
		"max_spread_alpha=:max_spread_alpha,"
		"future_hedge_flag=:future_hedge_flag,"
		"is_main_expiry=:is_main_expiry,"
		"quote_allow_excmax_flag=:quote_allow_excmax_flag,"
		"quote_alone_flag=:quote_alone_flag,"
		"implied_vol_volume_threshold=:implied_vol_volume_threshold,"
		"diming_flag=:diming_flag,"
		"diming_multiplier=:diming_multiplier,"
		"vol_panic_multiplier=:vol_panic_multiplier"
		;
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "Insert expiry failed. Database not ready.");
        return false;
    }
    bool ret = false;
    try
    {
        Statement query(_db, sql);
        query.bind(":exchange_id", static_cast<int>(pExpiry_->exchangeId));
        query.bind(":expiry_date", pExpiry_->expDate.time_since_epoch().count());
        query.bind(":base_instrument_id", pExpiry_->baseInstrumentId);
        query.bind(":base_instrument_multiplier", pExpiry_->baseInstrumentMultiplier);
        query.bind(":underlying_id", pExpiry_->underlyingId);
        query.bind(":product_id", pExpiry_->productId);
        query.bind(":interest_rate", pExpiry_->interestRate);
        query.bind(":quote_flag", pExpiry_->quoteFlag);
        query.bind(":respond_flag", pExpiry_->respondFlag);
        query.bind(":hit_flag", pExpiry_->hitFlag);
        query.bind(":option_pricing_model", static_cast<int>(pExpiry_->optionPricingModel));
        query.bind(":obligated_response_sec", pExpiry_->obligatedResponseSec.count());
        query.bind(":max_response_delay_sec", pExpiry_->maxResponseDelaySec.count());
        query.bind(":base_offset", pExpiry_->baseOffset);
        query.bind(":underlying_offset", 0);
        query.bind(":base_adjustment", pExpiry_->baseAdjustment);
        query.bind(":theoretical_price", pExpiry_->theoreticalPrice);
        query.bind(":future_hedge_intercept", pExpiry_->futureHedgeIntercept);
        query.bind(":future_hedge_slope", pExpiry_->futureHedgeSlope);
        query.bind(":future_hedge_margin", pExpiry_->futureHedgeMargin);
        query.bind(":future_hedge_max_position", pExpiry_->futureHedgeMaxPosition);
        query.bind(":future_hedge_min_intercept", pExpiry_->futureHedgeMinIntercept);
        query.bind(":base_spread", pExpiry_->baseSpread);
        query.bind(":max_base_penalty", pExpiry_->maxBasePenalty);
        query.bind(":max_base_penalty_risk", pExpiry_->maxBasePenaltyRisk);
        query.bind(":atm_spread", pExpiry_->atmSpread);
        query.bind(":max_atm_penalty", pExpiry_->maxAtmPenalty);
        query.bind(":max_atm_penalty_risk", pExpiry_->maxAtmPenaltyRisk);
        query.bind(":skew_spread", pExpiry_->skewSpread);
        query.bind(":max_skew_penalty", pExpiry_->maxSkewPenalty);
        query.bind(":max_skew_penalty_risk", pExpiry_->maxSkewPenaltyRisk);
        query.bind(":convex_spread", pExpiry_->convexSpread);
        query.bind(":max_convex_penalty", pExpiry_->maxConvexPenalty);
        query.bind(":max_convex_penalty_risk", pExpiry_->maxConvexPenaltyRisk);
        query.bind(":slope_spread", pExpiry_->slopeSpread);
        query.bind(":max_slope_penalty", pExpiry_->maxSlopePenalty);
        query.bind(":max_slope_penalty_risk", pExpiry_->maxSlopePenaltyRisk);
        query.bind(":spread", pExpiry_->spread);
		// 待删除
        query.bind(":fader_volume_base", 20);
		// 待删除 end
        query.bind(":base_offset_cycle", pExpiry_->baseOffsetCycle);
        query.bind(":target_delta", pExpiry_->targetDelta);
        query.bind(":target_atm_sensi", pExpiry_->targetAtmSensi);
        query.bind(":target_skew_sensi", pExpiry_->targetSkewSensi);
        query.bind(":target_convex_sensi", pExpiry_->targetConvexSensi);
        query.bind(":target_pslope_sensi", pExpiry_->targetPslopeSensi);
        query.bind(":target_cslope_sensi", pExpiry_->targetCslopeSensi);
        query.bind(":quote_multiplier", pExpiry_->quoteMultiplier);
        query.bind(":hit_multiplier", pExpiry_->hitMultiplier);
        query.bind(":deleted", pExpiry_->deleted);
		// 旧期限迁移
        query.bind(":mintick", pExpiry_->minTickMultiplier);
        // 旧期限迁移end
		// 适配dev新增
		query.bind(":origin_base_future_instrumentid", pExpiry_->originBaseFutureInstrumentId);
		// 适配dev新增end

		// dev分支新增
		query.bind(":valid_base_spread_ratio", pExpiry_->validBaseSpreadRatio);
		query.bind(":forward_volume_threshold", pExpiry_->forwardVolumeThreshold);

		// dev分支新增end

		// 贝叶斯策略迁移
		query.bind(":obligation_lots", pExpiry_->obligationLots);
		query.bind(":response_delay_sec", pExpiry_->responseDelaySec);
		query.bind(":max_spread_alpha", pExpiry_->maxSpreadAlpha);
		// 贝叶斯策略迁移end
		query.bind(":future_hedge_flag", pExpiry_->futureHedgeFlag);

		query.bind(":is_main_expiry", pExpiry_->isMainExpiry);
		// 回应询价迭代
		query.bind(":quote_allow_excmax_flag", pExpiry_->quoteAllowExcMaxFlag);
		query.bind(":quote_alone_flag", pExpiry_->quoteAloneFlag);
		// 回应询价迭代 end
		query.bind(":implied_vol_volume_threshold", pExpiry_->impliedVolVolumeThreshold);
		query.bind(":diming_flag", pExpiry_->dimingFlag);
        query.bind(":diming_multiplier", pExpiry_->dimingMultiplier);
        query.bind(":vol_panic_multiplier", pExpiry_->volPanicMultiplier);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Upsert expiry failed，reason：" << ex.what());
    }
    return ret;
}
bool DatabaseManager::syncDeleteExpiry(Expiry* pExpiry_)
{
    string sql = "DELETE FROM expiry WHERE product_id=:product_id AND expiry_date=:expiry_date";
    try
    {
        Statement query(_db, sql);
        query.bind(":product_id", pExpiry_->productId);
        query.bind(":expiry_date", pExpiry_->expDate.time_since_epoch().count());
        query.exec();
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Delete expiry failed, reason:" << ex.what());
        return false;
    }
    return true;
}
std::vector<DatabaseBaseInfo> DatabaseManager::queryAllBaseInfo()
{
    vector<DatabaseBaseInfo> rtn;
    static string sql = "SELECT "
        "instrument_id,"
        "dynamic_base_ref_window,"
        "dynamic_base_alpha,"
        "dynamic_base_beta,"
        "dynamic_base_weight,"
        "dynamic_base_min_volume,"
        "spread_adjust,"
        "price_return_std,"
        "max_base_penalty,"
        "max_base_penalty_risk "
        "FROM base_info";
    try
    {
        Statement query(_db, sql);
        while (query.executeStep())
        {
            int index = 0;
            DatabaseBaseInfo baseInfo;
            baseInfo.instrumentId = query.getColumn(index++).getString();
            baseInfo.dynamicBaseRefWindow = query.getColumn(index++).getInt();
            baseInfo.dynamicBaseAlpha = query.getColumn(index++).getDouble();
            baseInfo.dynamicBaseBeta = query.getColumn(index++).getDouble();
            baseInfo.dynamicBaseWeight = query.getColumn(index++).getDouble();
            baseInfo.dynamicBaseMinVolume = query.getColumn(index++).getInt();
            baseInfo.spreadAdjust = query.getColumn(index++).getInt();
            baseInfo.priceReturnStd = query.getColumn(index++).getDouble();
            baseInfo.maxBasePenalty = query.getColumn(index++).getDouble();
            baseInfo.maxBasePenaltyRisk = query.getColumn(index++).getDouble();
            rtn.push_back(baseInfo);
        }
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Qry all base info failed: " << ex.what());
    }
    return rtn;
}
bool DatabaseManager::syncUpsertBaseInfo(BaseInfo* pBaseInfo_)
{
    static const string sql = "INSERT INTO base_info ("
        "instrument_id,"
        "dynamic_base_ref_window,"
        "dynamic_base_alpha,"
        "dynamic_base_beta,"
        "dynamic_base_weight,"
        "dynamic_base_min_volume,"
        "spread_adjust,"
		"price_return_std,"
        "max_base_penalty,"
        "max_base_penalty_risk "
        ") VALUES ("
        ":instrument_id,"
        ":dynamic_base_ref_window,"
        ":dynamic_base_alpha,"
        ":dynamic_base_beta,"
        ":dynamic_base_weight,"
        ":dynamic_base_min_volume,"
        ":spread_adjust,"
		":price_return_std,"
        ":max_base_penalty,"
        ":max_base_penalty_risk"
        ") ON CONFLICT(instrument_id)"
        " DO UPDATE SET "
        "dynamic_base_ref_window=:dynamic_base_ref_window,"
        "dynamic_base_alpha=:dynamic_base_alpha,"
        "dynamic_base_beta=:dynamic_base_beta,"
        "dynamic_base_weight=:dynamic_base_weight,"
        "dynamic_base_min_volume=:dynamic_base_min_volume,"
        "spread_adjust=:spread_adjust,"
		"price_return_std=:price_return_std,"
        "max_base_penalty=:max_base_penalty,"
        "max_base_penalty_risk=:max_base_penalty_risk";
		;
    if (!isReady())
    {
        LOG4CPLUS_ERROR(_logger, "Insert baseInfo failed. Database not ready.");
        return false;
    }
    bool ret = false;
    try
    {
        Statement query(_db, sql);
        query.bind(":instrument_id", pBaseInfo_->pInstrument->instrumentId);
        query.bind(":dynamic_base_ref_window", pBaseInfo_->dynamicBaseRefWindow);
        query.bind(":dynamic_base_alpha", pBaseInfo_->dynamicBaseAlpha);
        query.bind(":dynamic_base_beta", pBaseInfo_->dynamicBaseBeta);
        query.bind(":dynamic_base_weight", pBaseInfo_->dynamicBaseWeight);
        query.bind(":dynamic_base_min_volume", pBaseInfo_->dynamicBaseMinVolume);
        query.bind(":spread_adjust", pBaseInfo_->spreadAdjust);
        query.bind(":price_return_std", pBaseInfo_->priceReturnStd);
		query.bind(":max_base_penalty", pBaseInfo_->maxBasePenalty);
        query.bind(":max_base_penalty_risk", pBaseInfo_->maxBasePenaltyRisk);
        query.exec();
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Upsert baseInfo failed，reason：" << ex.what());
    }
    return ret;
}
bool DatabaseManager::syncDeleteBaseInfo(BaseInfo* pBaseInfo_)
{
    string sql = "DELETE FROM base_info WHERE instrument_id=:instrument_id";
    try
    {
        Statement query(_db, sql);
        query.bind(":instrument_id", pBaseInfo_->pInstrument->instrumentId);
        query.exec();
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "Delete baseInfo failed, reason:" << ex.what());
        return false;
    }
    return true;
}
//dev新增end


void DatabaseManager::test_threadBatchInsertTrade()
{
	std::thread test_insertThread(&DatabaseManager::test_insertTradeThd1, this);
	test_insertThread.detach();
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
	STRNCPY(trade.comments, "insert", sizeof(trade.comments));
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
	STRNCPY(trade.comments, "update", sizeof(trade.comments));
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
