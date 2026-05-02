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
#include <unordered_set>
#include <variant>

#include <SQLiteCpp/SQLiteCpp.h>
#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

 // 常量
#define SQL_DML_MAX_ITERATIONS        500
#define SQL_MAX_PARAMSIZE_VARCHAR2    32
#define SQL_MAX_PARAMSIZE_LONG_CHAR   1024
#define SQL_MAX_PARAMSIZE_BIG_CHAR    2048

struct RiskControllerParameters;
struct NotificationData;

struct DatabaseExpiry
{
    int exchangeId = 0;
    std::string underlyingId;
    std::string productId;
    std::string baseInstrumentId;
	//适配dev新增 该期限原始默认的期货合约
	std::string originBaseFutureInstrumentId{""};
	//适配dev新增
    int baseInstrumentMultiplier = 1;
    int64_t expDate = -1;
    PriceType theoreticalPrice = NAN;
    double interestRate = 0.03;
    bool quoteFlag = false;
    bool respondFlag = false;
    bool hitFlag = false;
    int optionPricingModel = 0;
    int obligatedResponseSec{20};
    int maxResponseDelaySec{0};
    PriceType baseOffset = 0;
    PriceType underlyingOffset = 0;
    PriceType baseAdjustment = 0;

    double futureHedgeIntercept = 0.08;
    double futureHedgeSlope = 0.06;
    double futureHedgeMargin = 300000;
    int futureHedgeMaxPosition = 0;
    double futureHedgeMinIntercept = 0;

    PriceType baseSpread = 0;
    PriceType maxBasePenalty = 0;
    double maxBasePenaltyRisk = 0;
    double atmSpread = 0;
    double maxAtmPenalty = 0;
    double maxAtmPenaltyRisk = 0;
    double skewSpread = 0;
    double maxSkewPenalty = 0;
    double maxSkewPenaltyRisk = 0;
    double convexSpread = 0;
    double maxConvexPenalty = 0;
    double maxConvexPenaltyRisk = 0;
    double slopeSpread = 0;
    double maxSlopePenalty = 0;
    double maxSlopePenaltyRisk = 0;
    PriceType spread = 0;
    int baseOffsetCycle = 20;
    double targetDelta = 0;
    double targetAtmSensi = 0;
    double targetSkewSensi = 0;
    double targetConvexSensi = 0;
    double targetPslopeSensi = 0;
    double targetCslopeSensi = 0;
    double quoteMultiplier = 2;
    double hitMultiplier = 2;

    int dynamicBaseRefWindow = 2;
    int dynamicBaseMinVolume = 2;
    double dynamicBaseAlpha = 1;
    double dynamicBaseBeta = 1;
    double dynamicBaseWeight = 1.5;

	double validBaseSpreadRatio = 0.003;
    VolumeType forwardVolumeThreshold = 1200;

	// 迁移旧期限
	int minTickMultiplier = UNINITIALIZED_INT;
	// 迁移旧期限end

	// 迁移贝叶斯策略字段
	int obligationLots{1}; // 义务张数
	int responseDelaySec{7}; // 回应等待时间
	double maxSpreadAlpha{1.0}; // 回应询价·最大价差比例
	// 迁移贝叶斯策略字段end

	bool futureHedgeFlag{false};
	bool isMainExpiry{false};
	// 回应询价新增
	bool quoteAllowExcMaxFlag{false};
	bool quoteAloneFlag{false};

	VolumeType impliedVolVolumeThreshold = 6;
	bool dimingFlag{false};
	double dimingMultiplier{1.0};
	double volPanicMultiplier{1.0};
};

struct DatabaseInsBaseInfo
{
	std::string instrumentid;
	int64_t  expiryDate;
	std::string  kind;
	std::string  underlyingid;
};

struct DatabaseBaseInfo
{
    std::string instrumentId;

    int dynamicBaseRefWindow = 2;
    int dynamicBaseMinVolume = 2;
    double dynamicBaseAlpha = 1;
    double dynamicBaseBeta = 1;
    double dynamicBaseWeight = 1.5;
    double spreadAdjust = 3;
    double priceReturnStd = 0.001;
	double maxBasePenalty = 0;
    double maxBasePenaltyRisk = 5000000;
};
struct DatabaseInstrument
{
	std::string  instrumentId;
	std::string  instrumentname;
	std::string  exchangeId;
	int64_t  expiryDate;
	std::string  kind;
	PriceType     strike = NAN;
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
	int            insPricesuggestor = 0;
	std::string    bidsidetradesallowed = "";
	std::string    asksidetradesallowed = "";
	std::string    bidsidetradesautoclearallowed = "";
	std::string    asksidetradesautoclearallowed = "";
	std::string    lots = "";
	std::string    volatilitybidspread = "";
	std::string    volatilityaskspread = "";
	std::string    basebidspread = "";
	std::string    baseaskspread = "";

	VolatilityType theoreticalvolatility = NAN;// 废弃字段
	VolatilityType theoreticalprice = NAN;
	
	VolatilityType hedgevolatility = NAN;
	PriceType        bidoffset = 0;
	PriceType        askoffset = 0;
	std::string    refinstrumentid;
	PriceType       upperLimit = NAN;
	PriceType       lowerLimit = NAN;
	int       todayLongPosition = 0;
	int       todayShortPosition = 0;
	std::string       maxRetries;
	std::string       bidSideTradingFlag;
	std::string       askSideTradingFlag;
	// OptionPricingModel optionPricingModel;
	InstrumentType instrumentType;
	PlatformId platformId;
	int minVolume = 0;
	bool isOnlyResponding = false;
	int64_t obligatedResponseSec = 20;
	int64_t maxResponseDelaySec = 0;

	int statisticTradingDay = 0;
	int obligationFullfilCount = 0;
	int obligationCheckCount = 0;
	int totalCancelCount = 0;
	int maxTotalCancelCount = 1000000000;
	int totalSendCount = 0;
	int selfOrderSentVolume = 0;
	// int targetPosition = 0;
    int netVolumeTraded = 0;

    bool hitFlag = false;
    int hitLots = 0;
    bool isMM = false;
    int hold = 0;

	// 新增字段
	int faderBaseVolume = 1;
	double spreadCoeff = 1.0;
	// 新增字段end
	//dev新增
	
    bool excludedFromForwardCalc = false;
    bool excludedFromVolatilityFit = false;
	int cancelCount = 0;
	//dev新增end

    double orderSpreadRatio = 1;   // 铺单order spread系数
    double farThresh = 0;  // 铺单order重新计算order price的价差阈值
    double nearThresh = 0; // 铺单order重新计算order price的价差阈值
    int orderMinLots = 0; // 铺单order volume撤单阈值
    int orderLots = 0; //铺单量
    int makeVolumeTotalVolume = 0;
    int makeVolumeLongPosition = 0;
    int makeVolumeShortPosition = 0;
    double makeVolumeTradePercent = 0;
    double makeVolumeSpreadPnl = 0;
    double makeVolumePenaltyPnl = 0;

    //double makeVolumeBidOrderPrice = 0;
    //int makeVolumeBidOrderVolume = 0;
    //double makeVolumeAskOrderPrice = 0;
    //int makeVolumeAskOrderVolume = 0;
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
	bool beGrouped;
	int groupId;
    bool isAffinity;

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
			<< "isQuoteDeleteRequired" << LEVEL_3_DELIMINATOR << isQuoteDeleteRequired << LEVEL_1_DELIMINATOR
			<< "beGrouped" << LEVEL_3_DELIMINATOR << beGrouped << LEVEL_1_DELIMINATOR
			<< "isAffinity" << LEVEL_3_DELIMINATOR << isAffinity << LEVEL_1_DELIMINATOR
			<< "groupId" << LEVEL_3_DELIMINATOR << groupId;
		return ss.str();
	}
};

struct DatabaseVolatilityCurve
{
	std::string name;
	CurveTypeId curveTypeId = CURVE_TYPE_UNINITIALIZED;
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	//dev改名
	// std::string underlyingId;
	std::string productId;
	//dev改名 end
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
    std::string parametersOld;
	//dev新增
    std::unordered_set<double> excludedStrikes;
    Expiry* pExpiry = nullptr;
	//dev新增end

	std::string toString() const
	{
		std::stringstream ss;
		ss << "name" << LEVEL_3_DELIMINATOR << name << LEVEL_1_DELIMINATOR
			<< "curveTypeId" << LEVEL_3_DELIMINATOR << curveTypeId << LEVEL_1_DELIMINATOR
			<< "exchangeId" << LEVEL_3_DELIMINATOR << exchangeId << LEVEL_1_DELIMINATOR
			<< "productId" << LEVEL_3_DELIMINATOR << productId << LEVEL_1_DELIMINATOR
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
			<< "parameters" << LEVEL_3_DELIMINATOR << parameters << LEVEL_1_DELIMINATOR
			<< "parametersOld" << LEVEL_3_DELIMINATOR << parametersOld;
		return ss.str();
	}
};

class DatabaseManager
{
public:
	struct UpsertExpiryRequest
    {
        Expiry* pExpiry = nullptr;
    };
    struct DeleteExpiryRequest
    {
        Expiry* pExpiry = nullptr;
    };
    struct UpsertBaseInfoRequest
    {
        BaseInfo* pBaseInfo = nullptr;
    };
    struct DeleteBaseInfoRequest
    {
        BaseInfo* pBaseInfo = nullptr;
    };
	using Message = std::variant<DatabaseInstrument,
          Trade,
          Risk,
          UpsertExpiryRequest,
          DeleteExpiryRequest,
          UpsertBaseInfoRequest,
          DeleteBaseInfoRequest
              >;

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
	// 同步插入成交，应先判断状态标志，若插入失败，则记日志，返回false
	bool syncInsertTrade(Trade const& trade_);
	// 同步更新成交，应先判断状态标志，若更新失败，则记日志，反回false
	bool syncUpdateTrade(Trade const& trade_);
	// 根据成交时间和时间范围[startDay_, endDay]同步查询成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	// 日期格式yyyy-MM-dd
	std::vector<Trade> queryTradesByTime(std::string const& startDate, std::string const& endDay_);

	// 查询当天的下一个交易id
	int queryNextTradeIdToday();

	// 同步查询所有已有合约的交易所和underlying
	std::map<PlatformId, std::map<ExchangeId, std::vector<std::string>>> queryAllPlatformExchangeAndUnderlyings();
	// 激活合约
	bool activateInstruments(InstrumentFilteringCondition condition_);
	// 反激活合约
	bool deactivateInstruments(std::vector<std::string> const& instrumentIds_);

    std::vector<DatabaseExpiry> queryAllExpiriesDev();
    std::vector<DatabaseBaseInfo> queryAllBaseInfo();

	// 同步查询全部，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	bool queryAllInstruments(std::vector<DatabaseInstrument>& resVec);

	std::vector<DatabaseInsBaseInfo> queryAllInstrumentsBaseinfo();

	void updateExpiryExpdateInfo(std::unordered_map<ExpDateChangeInfo, int64_t, ExpDateChangeInfoHasher> &infos);
	void updateCurveExpdateInfo(std::unordered_map<ExpDateChangeInfo, int64_t, ExpDateChangeInfoHasher> &infos);

	// dev新增 
    bool upsertExpiry(Expiry* pExpiry);
    bool deleteExpiry(Expiry* pExpiry);

    bool upsertBaseInfo(BaseInfo* pBaseInfo);
	// 目前没有使用
    bool deleteBaseInfo(BaseInfo* pBaseInfo);
	// dev新增 end

	// 异步更新合约，应先判断状态标志，若更新失败，则应放入_errorinstruments同时记日志
	bool updateInstrument(Instrument const& instrument_);
	// 同步插入或更新合约表，应先判断状态标志，若插入失败，则记日志，返回false
	bool insertOrUpdateInstruments(std::vector<Instrument> const& instruments_);
	// 同步删除合约，目前仅限于删除自主添加的合成合约
	bool syncDeleteInstrument(Instrument const& instrument_);
	// 同步更新合约表，应先判断状态标志，若更新失败，则记日志，返回false
	// 目前这个接口没有调用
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

	// 同步插入风险，应先判断状态标志，若插入失败，则时记日志，返回false
	bool syncUpsertRisk(Risk const& risk_);
	// 同步查询全部风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<Risk> queryAllRisks();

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
    bool syncDeleteVolatilityCurve(DatabaseVolatilityCurve const& volatilityCurve_);

	// 异步更新策略，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
	// bool updateStrategy(DatabaseStrategy const& strategy_);
	// 同步更新策略，应先判断状态标志，若更新失败，则记日志，返回false
	bool syncUpdateStrategy(DatabaseStrategy const& strategy_);
	// 同步插入策略，应先判断状态标志，若插入失败，则记日志，返回false
	bool syncInsertStrategy(DatabaseStrategy const& strategy_);
	// 同步查询所有策略，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<DatabaseStrategy> queryAllStrategies();

	// 同步插入风险提示信息，应先判断状态标志，若插入失败，则记日志，返回false
	bool syncInsertNotification(NotificationData const& notification_);
	// 同步查询所有风险提示信息，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<NotificationData> queryAllNotifications();

	// 同步更新风控因子，应先判断状态标志，若更新失败，则记日志，返回false
	bool syncInsertOrUpdateRiskControllerParameters(RiskControllerParameters const& riskcontrollerparameters_);
	// 同步查询所有风控因子，应先判断状态标志
	std::vector<RiskControllerParameters> queryAllRiskControllerParameters();

	//dev新增
    bool syncUpsertExpiry(Expiry* pExpiry_);
    bool syncDeleteExpiry(Expiry* pExpiry_);

    bool syncUpsertBaseInfo(BaseInfo* pBaseInfo_);
    bool syncDeleteBaseInfo(BaseInfo* pBaseInfo_);
	//dev新增end

	// 单例实现规范
	void operator=(DatabaseManager const&) = delete;
	DatabaseManager(DatabaseManager const&) = delete;
	// 异步插入询价表
	bool upsertQuoteRequest(QuoteRequest const& quoteRequest_);
	bool syncUpsertQuoteRequest(QuoteRequest const& quoteRequest_);
	//bool syncUpdateQuoteRequest(QuoteRequest const& quoteRequest_);
	std::vector<QuoteRequest> queryQuoteRequestsByTime(std::string const& startDay_, std::string const& endDay_);
	// 异步更新成交，应先判断状态标志，若更新失败，则应放入_errorTrades同时记日志
	bool updateTrade(Trade const& trade_);
	// 同步查询全部成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<Trade>queryAllTrades();
	// 同步查询插入或更新未成功的成交，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<Trade> const& getAllErrorTrades() const;
	std::vector<Trade> internalTradeQuery(SQLite::Statement& query_) const;
	// 异步插入重置后风险，应先判断状态标志，若插入失败，则应放入_errorrisks同时记日志
	bool upsertPositionProReset(PositionRecord const& positionRecord_);
	// 清空重置后风险
	bool deletePositionProReset();
	// 同步插入重置前持仓，应先判断状态标志，若插入失败，则时记日志，返回false
	bool syncUpsertPositionPreReset(PositionRecord const& positionRecord_);
	// 同步插入重置后持仓，应先判断状态标志，若插入失败，则时记日志，返回false
	bool syncUpsertPositionProReset(PositionRecord const& positionRecord_);
	// 同步查询全部重置前风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<PositionRecord> queryAllPositionsPreReset();
	// 同步查询全部重置后风险，应先判断状态标志，该函数不应被要求高效处理的函数调用，因为他耗时
	std::vector<PositionRecord> queryAllPositionsProReset();

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	DatabaseManager();
	virtual ~DatabaseManager();

	// Instrument与内部结构的互相转换帮助函数
	bool translateInstrument(Instrument const& instrument_, DatabaseInstrument& dbins_);

	//dev新增
	void doMessage();
    void processMessage(DatabaseInstrument const& message_);
    void processMessage(Trade const& message_);
    void processMessage(Risk const& message_);
    void processMessage(UpsertExpiryRequest const& message_);
    void processMessage(DeleteExpiryRequest const& message_);
    void processMessage(UpsertBaseInfoRequest const& message_);
    void processMessage(DeleteBaseInfoRequest const& message_);

	// SQL长连接
	SQLite::Database _db{ DATABASE_FILE_NAME, SQLite::OPEN_READWRITE };

	// 状态标志
	bool _isReady;

	log4cplus::Logger _logger;
	void run();

	std::thread _mainThread;
	std::thread _messageProcessingThread; //dev新增
	LockFreeMPMCQueue<Message>  _messageQueue{MAX_QUEUE_LENGTH}; //dev新增

	// 成交队列
	LockFreeMPMCQueue<Trade>   _tradesInsertQueue{ MAX_QUEUE_LENGTH };
	LockFreeMPMCQueue<Trade>   _tradesUpdateQueue{ MAX_QUEUE_LENGTH };

	// 风险队列
	LockFreeMPMCQueue<Risk>   _risksUpsertQueue{ 1 << 22 };
	LockFreeMPMCQueue<PositionRecord>   _positionsProResetUpsertQueue{ MAX_QUEUE_LENGTH };

	// 询价队列
	LockFreeMPMCQueue<QuoteRequest>   _quoteRequestsUpsertQueue{ MAX_QUEUE_LENGTH };

	struct DatabaseInstrumentTraits : moodycamel::ConcurrentQueueDefaultTraits
	{
		static const size_t BLOCK_SIZE = 1024;
		static const size_t IMPLICIT_INITIAL_INDEX_SIZE = 1024 * 8;
	};
	moodycamel::ConcurrentQueue<DatabaseInstrument, DatabaseInstrumentTraits> _instrumentsUpdateQueue{ 1024 * 1024 * 8 };
	// 测试用例
	void test_threadBatchInsertTrade();
	void test_threadBatchInsertInstrument();
	void test_insertTradeThd1();
	void test_updateTradeThd2();
	void test_updateInstrumentThd2();
	void test_start();

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
