/*************************************************************************
    > File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/DatabaseManager.h
    > Author: Zhu Liang
    > Mail: zhuliang@csc.com.cn 
    > Created Time: 2017年09月 8日 16:22:25
 ************************************************************************/
#pragma once

#include <iostream>
#include <vector>
#include <queue>
#include <iterator>
#include <condition_variable>
#include <SQLiteCpp/SQLiteCpp.h>
#include "ommglobals.h"
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include "IInstrumentConsolidator.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

// 常量
#define SQL_DML_MAX_ITERATIONS        500
#define SQL_MAX_PARAMSIZE_VARCHAR2    32
#define SQL_MAX_PARAMSIZE_LONG_CHAR   1024
#define SQL_MAX_PARAMSIZE_BIG_CHAR    2048

struct RiskControllerParameters;
struct NotificationData;

struct DatabaseInstrument
{
    std::string  instrumentId;
    std::string  instrumentname;
    std::string  exchangeId;
    int64_t  expiryDate;
    std::string  kind;
    int     strike = 0;
    int     multiplier = 0;
    std::string  underlyingid;
    std::string  updatetime;
    int     longposition = 0;
    int     shortposition = 0;
    std::string  precloseprice;
    std::string  presettleprice;
    double minTick;
    std::string    strategyId = "";
    std::string    portfolioId = "";
    std::string    pricesuggestor = "";
    std::string    bidsidetradesallowed = "";
    std::string    asksidetradesallowed = "";
    std::string    bidsidetradesautoclearallowed = "";
    std::string    asksidetradesautoclearallowed = "";
    std::string    sensitivity = "";
    std::string    lots = "";
    std::string    volatilitybidspread = "";
    std::string    volatilityaskspread = "";
    std::string    basebidspread = "";
    std::string    baseaskspread = "";
    //int        baseoffset = 0;
    unsigned int theoreticalvolatility = 0;
    int        offsetadjustment = 0;
    int64_t    volatilityadjustment = 0;
    int        bidoffset = 0;
    int        askoffset = 0;
    std::string    baseinstrumentid;
    int       upperLimit = 0;
    int       lowerLimit = 0;
    int       todayLongPosition = 0;
    int       todayShortPosition = 0;
    std::string       maxRetries;
    std::string       bidSideTradingFlag;
    std::string       askSideTradingFlag;
    OptionPricingModel optionPricingModel;
	int		  yieldcurveId = -1;
    int baseInstrumentMultiplier = 1;
    InstrumentType instrumentType;
    ConsolidatorType consolidatorType;
    std::string childInstruments;
    PlatformId platformId;
    int minVolume = 0;
    bool isResponding = false;
    int64_t obligatedResponseSec = 20;
    int64_t maxResponseDelaySec = 0;

	int statisticTradingDay = 0;
	int obligationFullfilCount = 0;
	int obligationCheckCount = 0;
	int totalCancelCount = 0;
	int maxTotalCancelCount = 1000000000;
	int totalSendCount = 0;
	int selfOrderSentVolume = 0;
    int targetPosition = 0;
};

struct DatabaseStrategy
{
    int strategyId;
    StrategyTypeId strategyTypeId;
    int portfolioId;
    int level;
    PriceSuggestor priceSuggestor;
    bool isAlive;
    std::string comments;
    std::string parameters;
    bool isQuoting;
    bool useQuote;
    bool isQuoteDeleteRequired;

    std::string toString() const
    {
        std::stringstream ss;
        ss << "strategyId" << LEVEL_3_DELIMINATOR << strategyId << LEVEL_1_DELIMINATOR
            << "strategyTypeId" << LEVEL_3_DELIMINATOR << strategyTypeId << LEVEL_1_DELIMINATOR
            << "portfolioId" << LEVEL_3_DELIMINATOR << portfolioId << LEVEL_1_DELIMINATOR
            << "level" << LEVEL_3_DELIMINATOR << level << LEVEL_1_DELIMINATOR
            << "priceSuggestor" << LEVEL_3_DELIMINATOR << priceSuggestor << LEVEL_1_DELIMINATOR
            << "isAlive" << LEVEL_3_DELIMINATOR << isAlive << LEVEL_1_DELIMINATOR
            << "comments" << LEVEL_3_DELIMINATOR << comments << LEVEL_1_DELIMINATOR
            << "parameters" << LEVEL_3_DELIMINATOR << parameters << LEVEL_1_DELIMINATOR
            << "isQuoting" << LEVEL_3_DELIMINATOR << isQuoting << LEVEL_1_DELIMINATOR
            << "useQuote" << LEVEL_3_DELIMINATOR << useQuote << LEVEL_1_DELIMINATOR
            << "isQuoteDeleteRequired" << LEVEL_3_DELIMINATOR << isQuoteDeleteRequired;
        return ss.str();
    }
};

struct DatabaseYieldCurve
{
	int yieldCurveId;
	int yieldCurvePointsNum;
	bool isAvailable;
	std::string yieldCurveName;
	std::string parameters;//收益率点

	std::string toString() const
	{
		std::stringstream ss;
		ss << "yieldCurveId" << LEVEL_3_DELIMINATOR << yieldCurveId << LEVEL_1_DELIMINATOR
			<< "yieldCurvePointsNum" << LEVEL_3_DELIMINATOR << yieldCurvePointsNum << LEVEL_1_DELIMINATOR
			<< "isAvailable" << LEVEL_3_DELIMINATOR << isAvailable << LEVEL_1_DELIMINATOR
			<< "yieldCurveName" << LEVEL_3_DELIMINATOR << yieldCurveName << LEVEL_1_DELIMINATOR
			<< "parameters" << LEVEL_3_DELIMINATOR << parameters;
		return ss.str();
	}
};

struct DatabaseVolatilityCurve
{
    std::string name;
    CurveTypeId curveTypeId = CURVE_TYPE_UNINITIALIZED;
    ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    std::string underlyingId;
    int64_t expDate = 0;
    double futureReferencePrice = 0;
    double minSigma = 0;
    double maxSigma = 0;
    double minSpot = 0;
    double maxSpot = 0;
    bool shouldAutoFitCurve = false;
    bool shouldAutoFitOffset = false;
    bool isFutureReferencePriceFixed = false;
    bool isApplied = false;
    std::string parameters;

	std::string toString() const
	{
		std::stringstream ss;
		ss << "name" << LEVEL_3_DELIMINATOR << name << LEVEL_1_DELIMINATOR
			<< "curveTypeId" << LEVEL_3_DELIMINATOR << curveTypeId << LEVEL_1_DELIMINATOR
			<< "exchangeId" << LEVEL_3_DELIMINATOR << exchangeId << LEVEL_1_DELIMINATOR
			<< "underlyingId" << LEVEL_3_DELIMINATOR << underlyingId << LEVEL_1_DELIMINATOR
			<< "expDate" << LEVEL_3_DELIMINATOR << expDate << LEVEL_1_DELIMINATOR
			<< "futureReferencePrice" << LEVEL_3_DELIMINATOR << futureReferencePrice << LEVEL_1_DELIMINATOR
			<< "minSigma" << LEVEL_3_DELIMINATOR << minSigma << LEVEL_1_DELIMINATOR
			<< "maxSigma" << LEVEL_3_DELIMINATOR << maxSigma << LEVEL_1_DELIMINATOR
			<< "minSpot" << LEVEL_3_DELIMINATOR << minSpot << LEVEL_1_DELIMINATOR
			<< "maxSpot" << LEVEL_3_DELIMINATOR << maxSpot << LEVEL_1_DELIMINATOR
			<< "shouldAutoFitCurve" << LEVEL_3_DELIMINATOR << shouldAutoFitCurve << LEVEL_1_DELIMINATOR
			<< "shouldAutoFitOffset" << LEVEL_3_DELIMINATOR << shouldAutoFitOffset << LEVEL_1_DELIMINATOR
			<< "isFutureReferencePriceFixed" << LEVEL_3_DELIMINATOR << isFutureReferencePriceFixed << LEVEL_1_DELIMINATOR
			<< "isApplied" << LEVEL_3_DELIMINATOR << isApplied << LEVEL_1_DELIMINATOR
			<< "parameters" << LEVEL_3_DELIMINATOR << parameters;
		return ss.str();
	}
};

class DatabaseManager
{
public:
    static DatabaseManager& getInstance()
    {
        static DatabaseManager instance;
        return instance;
    }
    // 完成相关成员变量初始化操作，同时建立与数据库的长连接，供读写操作使用
    // 若无法完成连接，则_isReady标志位须置为false
    // 该函数应可被重复调用
    bool initialize();
    // 释放资源，以备析构或者再次initialize调用
    void cleanup();
    // 用以判断DatabaseManager是否处于可工作装态
    // 该函数须判断数据库连接是否正常
    bool isReady() const; 

    // 异步插入成交，应先判断状态标志，若插入失败，则应放入_errorTrades同时记日志
    bool insertTrade(Trade const& trade_);
    // 异步更新成交，应先判断状态标志，若更新失败，则应放入_errorTrades同时记日志
    bool updateTrade(Trade const& trade_);
    // 同步插入成交，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertTrade(Trade const& trade_);
    // 同步更新成交，应先判断状态标志，若更新失败，则记日志，反回false
    bool syncUpdateTrade(Trade const& trade_);
    // 同步查询全部成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<Trade>queryAllTrades();
    // 根据成交时间和时间范围[startDay_, endDay]同步查询成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    // 日期格式yyyy-MM-dd
    std::vector<Trade> queryTradesByTime(std::string const& startDate, std::string const& endDay_);
    // 同步查询插入或更新未成功的成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<Trade> const& getAllErrorTrades() const;
    std::vector<Trade> internalTradeQuery(SQLite::Statement &query_) const;

	bool syncInsertQuoteRequest(QuoteRequest const& quoteRequest_);
	bool syncUpdateQuoteRequest(QuoteRequest const& quoteRequest_);
	std::vector<QuoteRequest> queryQuoteRequestsByTime(std::string const& startDay_, std::string const& endDay_);
	std::vector<QuoteRequest> internalQuoteRequestQuery(SQLite::Statement &query_) const;

	// 同步查询全部期限，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<ExpirySetting> queryAllExpiries();
	// 同步插入更新期限表，应先判断状态标志，若插入失败，则记日志，返回false,若已有条目则更新expirySetting_
	bool syncUpsertExpiry(ExpirySetting& expirySetting_);
	bool syncUpdateExpiry(ExpirySetting& expirySetting_);
	// 根据主键查询期限，用于初始化时
	ExpirySetting queryExpiryByPrimaryKey(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_);

    // 同步查询所有已有合约的交易所和underlying
    std::map<PlatformId, std::map<ExchangeId, std::vector<std::string>>> queryAllPlatformExchangeAndUnderlyings();
    // 激活合约
    bool activateInstruments(InstrumentFilteringCondition condition_);
    // 反激活合约
    bool deactivateInstruments(std::vector<std::string> const& instrumentIds_);
    // 同步查询全部，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<DatabaseInstrument> queryAllInstruments();
    // 异步更新合约，应先判断状态标志，若更新失败，则应放入_errorinstruments同时记日志
    bool updateInstrument(Instrument const& instrument_);
    // 异步添加合约，应先判断状态标志，若更新失败，则应放入_errorinstruments同时记日志
    bool insertInstrument(Instrument const& instrument_);
    // 同步插入或更新合约表，应先判断状态标志，若插入失败，则记日志，返回false
    bool insertOrUpdateInstruments(std::vector<Instrument> const& instruments_);
    // 同步插入合约表，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertInstrument(Instrument const& instrument_);
    bool syncInsertInstrument(DatabaseInstrument const& instrument_);
    // 同步删除合约，目前仅限于删除自主添加的合成合约
    bool syncDeleteInstrument(Instrument const& instrument_);
    // 同步更新合约表，应先判断状态标志，若更新失败，则记日志，返回false
    bool syncUpdateInstrument(Instrument const& instrument_);
    bool syncUpdateInstrument(DatabaseInstrument const& instrument_);
    // 同步插入合约表，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertOrUpdateInstrumentBaseInfo(std::vector<Instrument> const& instruments_);
    // 根据InstrumentId同步删除合约表，应先判断状态标志，若删除失败，则记日志，通知客户端
    void syncDeleteInstrumentById(std::string instrumetid);
    // 根据期限同步删除合约表，应先判断状态标志，若删除失败，则记日志，通知客户端
    void syncDeleteInstrumentByExpiryDate(std::string underlyingid, std::string expirydate);
    // 根据UnderlyingId同步删除合约表，应先判断状态标志，若删除失败，则记日志，通知客户端
    void syncDeleteInstrumentByUnderlyingId(std::string underlyingid);
    // 同步删除所有合约，应先判断状态标志，若删除失败，则记日志，通知客户端
    void syncDeleteAllInstruments();
    // 同步判断合约是否存在，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    bool checkInstrumentExistById(std::string instrumentid_);
    // 同步清理过期合约
    bool syncCleanupExpiredInstruments(ExpiryDateType currentDate_);

    // 异步插入风险，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
    bool upsertRisk(Risk const& risk_);
	// 异步插入重置后风险，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
	bool upsertPositionProReset(PositionRecord const& positionRecord_);
	// 清空重置后风险
	bool deletePositionProReset();

    // 同步插入风险，应先判断状态标志，若插入失败，则时记日志，返回false
    bool syncUpsertRisk(Risk const& risk_);
	// 同步插入重置前持仓，应先判断状态标志，若插入失败，则时记日志，返回false
	bool syncUpsertPositionPreReset(PositionRecord const& positionRecord_);
	// 同步插入重置后持仓，应先判断状态标志，若插入失败，则时记日志，返回false
	bool syncUpsertPositionProReset(PositionRecord const& positionRecord_);
    // 同步查询全部风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<Risk> queryAllRisks();
	// 同步查询全部重置前风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<PositionRecord> queryAllPositionsPreReset();
	// 同步查询全部重置后风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<PositionRecord> queryAllPositionsProReset();

    // 同步插入历史风险，应先判断状态标志，若插入失败，则时记日志，返回false
    bool syncInsertOldRisk(Risk const& risk_);
    // 同步查询历史风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<Risk> queryOldRisks(std::string time_);

    // 同步查询所有持仓组合，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<Portfolio> queryAllPortfolios();
    // 同步插入投资组合，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertPortfolio(Portfolio const& portfolio_);
    // 同步更新投资组合，应先判断状态标志，若更新失败，则记日志，返回false
    bool syncUpdatePortfolio(Portfolio const& portfolio_);

    // 同步插入波动曲线表，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_);
    // 同步更新波动曲线表，应先判断状态标志，若更新失败，则记日志，返回false
    bool syncUpdateVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_);
    // 同步查询所有波动曲线表，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<DatabaseVolatilityCurve> queryAllVolatilityCurves();

    // 同步更新策略，应先判断状态标志，若更新失败，则记日志，返回false
    bool syncUpdateStrategy(DatabaseStrategy const& strategy_);
    // 同步插入策略，应先判断状态标志，若插入失败，则记日志，返回false
    bool syncInsertStrategy(DatabaseStrategy const& strategy_);
    // 同步查询所有策略，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
    std::vector<DatabaseStrategy> queryAllStrategies();

	// 同步更新收益率曲线，应先判断状态标志，若更新失败，则记日志，返回false
	bool syncUpdateYieldCurve(DatabaseYieldCurve const& yieldcurve_);
	// 同步插入收益率曲线，应先判断状态标志，若插入失败，则记日志，返回false
	bool syncInsertYieldCurve(DatabaseYieldCurve const& yieldcurve_);
	// 同步查询所有收益率曲线，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<DatabaseYieldCurve> queryAllYieldCurves();
	// 清空收益率曲线表，测试用，一般情况不使用这种极端手段
	void clearAllYieldCurves();

	// 同步插入风险提示信息，应先判断状态标志，若插入失败，则记日志，返回false
	bool syncInsertNotification(NotificationData const& notification_);
	// 同步查询所有风险提示信息，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<NotificationData> queryAllNotifications();

	// 同步更新风控因子，应先判断状态标志，若更新失败，则记日志，返回false
	bool syncInsertOrUpdateRiskControllerParameters(RiskControllerParameters const& riskcontrollerparameters_);
	// 同步查询所有风控因子，应先判断状态标志
    std::vector<RiskControllerParameters> queryAllRiskControllerParameters();

    // 单例实现规范
    void operator=(DatabaseManager const& ) = delete;
    DatabaseManager(DatabaseManager const& ) = delete;

private:
    DatabaseManager();
    virtual ~DatabaseManager();

    // Instrument与内部结构的互相转换帮助函数
    bool translateInstrument(Instrument const& instrument_, DatabaseInstrument& dbins_);

    // 子线程，完成批量插入成交表，应先判断状态标志，若插入失败，则应放入_errorTrades同时记日志
    // 批量更新成交表，应先判断状态标志，若插入失败，则应放入_errorTrades同时记日志
    // 批量插入合约，应先判断状态标志，若插入失败，则应放入_errorinstruments同时记日志
    // 批量更新合约，应先判断状态标志，若插入失败，则应放入_errorinstruments同时记日志
    // 批量插入或更新风险表，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
	// 批量插入或更新重置后风险表，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
    void run();

    // 测试用例
    void test_threadBatchInsertTrade();
    void test_threadBatchInsertInstrument();
    void test_insertTradeThd1();
    void test_updateTradeThd2();
    void test_updateInstrumentThd2();
    void test_start();

    std::thread _mainThread;
    
    // 成交队列
    LockFreeMPMCQueue<Trade>   _tradesInsertQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Trade>   _tradesUpdateQueue{MAX_QUEUE_LENGTH};

    // 风险队列
    LockFreeMPMCQueue<Risk>   _risksUpsertQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<PositionRecord>   _positionsProResetUpsertQueue{MAX_QUEUE_LENGTH};

    // 合约队列
    LockFreeMPMCQueue<DatabaseInstrument>   _instrumentsInsertQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<DatabaseInstrument>   _instrumentsUpdateQueue{MAX_QUEUE_LENGTH};


    // 当前处理列表
    std::vector<Trade>           _TradeInsertCur;
    std::vector<DatabaseInstrument>      _InstrumentInsertCur;



    // 失败列表
    std::vector<Trade>           _errorTrades;
    std::vector<Risk>           _errorRisks;
    std::vector<DatabaseInstrument>      _errorInstruments;


    // SQL长连接
    SQLite::Database _db{DATABASE_FILE_NAME, SQLite::OPEN_READWRITE};

    // 状态标志
    bool _isReady;

    log4cplus::Logger _logger;
};
