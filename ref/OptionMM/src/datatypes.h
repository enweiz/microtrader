#pragma once
#include <stdint.h>
#include <string>
#include <iostream>
#include <atomic>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <set>
#include <cstdint>
#include <array>
#include <limits>
#include <chrono>
#include <optional>
#include <variant>
#include "date.h"
#include <string.h>
#include <cmath>
#include <variant>
#include "error.h"
#include "log4cplus/logger.h"

#define LEVEL_SIZE MAX_LEVEL * sizeof(int)
// 以下SIZE保证整除16
#define CHAR_SMALL_SIZE 32
#define CHAR_MEDIAN_SIZE 128
#define CHAR_LARGE_SIZE 1024

#define SPRINTF(x, args...) snprintf(x, sizeof(x), ##args)
#define SNPRINTF snprintf

#define STRCPY(x, y) STRNCPY((x), (y), sizeof(x))
#define STRNCPY(x, y, z) do {\
    strncpy((x), (y), (z)-1);\
    x[(z)-1] = '\0';\
    } while(0)

// 下单层数，最大9
#define MAX_LEVEL 3
#define MAX_ORDER_COUNT_LEVEL 5
#define STRPLUS(s, ...) s ## __VA_ARGS__
#define REPEAT_1(s) s
#define REPEAT_2(s) s, REPEAT_1(s)
#define REPEAT_3(s) s, REPEAT_2(s)
#define REPEAT_4(s) s, REPEAT_3(s)
#define REPEAT_5(s) s, REPEAT_4(s)
#define REPEAT_6(s) s, REPEAT_5(s)
#define REPEAT_7(s) s, REPEAT_6(s)
#define REPEAT_8(s) s, REPEAT_7(s)
#define REPEAT_9(s) s, REPEAT_8(s)
#define REPEAT(n, s) STRPLUS(REPEAT_, n)(s)

#define OMM_ALL_LOG_LEVEL -1
#define OMM_INFO_LOG_LEVEL 0
#define OMM_WARN_LOG_LEVEL 1
#define OMM_ERROR_LOG_LEVEL 2
#define OMM_FATAL_LOG_LEVEL 3

#define STOP_IF_POSITION_MISMATCH false
static const int MAX_EXPIRY_NUM = 1 << 10;                   // 1024个期限应该足够
static const int MAX_INSTRUMENT_NUM = 1 << 14;                   // 16384个合约应该足够
static const int MAX_BASEINFO_NUM = 1 << 8;
static const int MAX_MESSAGE_LISTENER_NUM = 1 << 8;              // 消息订阅者数量
static const int MAXIMUM_PORTFOLIO_NUM = 1 << 10;                 // 64个持仓组合应该足够
static const int MAX_STRATEGY_NUM = 1 << 10;                      // 1024个策略
static const int MAX_QUEUE_LENGTH = 1 << 17;                     // 生产者消费者模型的队列默认长度128KB
const int MAX_SENDORDER_THREAD_FOR_ROOTNET = 20;
const int MAX_SENDORDER_THREAD_FOR_FTDC = 1;
const int MAX_SENDORDER_THREAD_FOR_ESUNNY = 20;
const int MAX_SENDORDER_THREAD_FOR_HUNDSUN_O32 = 20;
static const int MAX_QUEUE_MASK = MAX_QUEUE_LENGTH - 1;          // 生产者消费者模型的队列取余
static const int BASE_ID = 10000100;                             // TODO：更好的hash/Dehash模式
static const int MAX_LOGGING_RETRIES = 10;                       // FTDC各Service登录最大尝试次数
static const int MAX_QRY_ROW_NUM = 500;                          // 根网查询一次返回最大条数
static const int MAX_INSTRUMENT_HASH_NUM = 1 << 27;              // 合约HASH数组的最大长度
static const int MAX_INSTRUMENT_UPDATE_DELAY = 0;                // Instrument更新频率
static const int MAX_MESSAGE_ERROR_REDO_DELAY = 1 << 2;          // 错误委托回报重新处理时间（秒）
static const int MAX_HEDGE_NUM = 1 << 10;
static const int MAX_PUSHORDERTRADE_TRIALS = 100;
static const int MAX_MESSAGE_BATCH_SIZE = 1 << 10;
static const int MAX_ENQUEUE_RETRIES = 1 << 10;
static const int MAX_QUERY_RETRIES = 5;
static const int MAX_SEND_RETRIES = 1 << 3;
static const int MAX_SLEEP_IN_MICROSECONDS = 1 << 6;
static const int MAX_NO_QUOTE_DURATION_ALLOWED_IN_SECONDS = 1 << 5;
static const int MAX_INT_MAP_SIZE = 1 << 20;
static const int MAX_VOLATILITY_CURVES_NUM = 1 << 11;
static const int MAX_CLIENT_NUM = 10;
static const unsigned int INT_FALSE = 0;
static const unsigned int INT_TRUE = 1;
static const unsigned int TIMER_INTERVAL = 1000; // 毫秒
static const unsigned int SECONDS_PER_DAY = 24 * 3600;
static const unsigned int SSE_SECONDS_PER_TRADE_DAY = 5 * 3600 + 1800;
static const unsigned int FIT_IMPLIED_SPOT_MAX_ITERATION = 500;
static const unsigned int UNINITIALIZED_UINT = std::numeric_limits<unsigned int>::max();
static const uint64_t UNINITIALIZED_UINT64T = std::numeric_limits<uint64_t>::max();
static const int UNINITIALIZED_INT = std::numeric_limits<int>::min();
static const double LN_ATM_UP_RANGE = 0.048790164; // ln(1+5%)
static const double LN_ATM_DN_RANGE = -0.051293294; // ln(1-5%)
static const double TIMEOUT_THRESHOLD = 5000.0; // 毫秒
static const double UNINITIALIZED_DOUBLE = std::numeric_limits<float>::lowest();
static const double EPSILON_FOR_ITERATION_CONVERGENCE = 1.0e-5;
static const double EPSILON_FOR_COMPUTATION_ACCURACY = 1.0e-8;
static const double EPSILON_FOR_EQUALITY_COMPARISON = 1.0e-6;
static const double EPSILON_FOR_SQUARE_EQUALITY_COMPARISON = EPSILON_FOR_EQUALITY_COMPARISON * EPSILON_FOR_EQUALITY_COMPARISON;
static const int TESTING_SNAPSHOT_CYCLE = 50;
static const double DEFAULT_RATE = 0.03;						//默认无风险收益率3%
static const int RISK_MATRIX_S_SIZE = 11;							//风险矩阵21x11维
static const int RISK_MATRIX_VOL_SIZE = 21;							//风险矩阵21x11维

static const auto ZEROTIME = std::chrono::time_point<std::chrono::system_clock, std::chrono::nanoseconds>(std::chrono::nanoseconds(0));

static const int SPECIAL_ORDER_ID_FOR_STATUS_AFTER_PENDING_ADD = -1;
static const int SPECIAL_ORDER_ID_FOR_STATUS_AFTER_INSERT_FAILED = -2;

static const uint64_t SECOND_TO_NANOSECOND = 1000000000;

typedef void const* vcp;
typedef void* vp;
typedef const char* const ccharpc;
typedef char* const charpc;
typedef char InstrumentNameType[CHAR_SMALL_SIZE];
typedef char ParameterCString[CHAR_SMALL_SIZE];
using InstrumentIdType = char[CHAR_SMALL_SIZE];
using PriceType = double;
using VolumeType = int;
using CashType = double;
using InternalIdType = int;
using OrderIdType = char[32];
using QuoteIdType = OrderIdType;
using ExecIdType = OrderIdType;
using ExpiryDateType = date::sys_days;
using VolatilityType = double;
using PriceTable = std::map<PriceType, std::unordered_set<int>>; //map<价格, unordered_set<internalId>>
using InternalOrderIdType = int;

struct Instrument;
struct Risk;
struct Portfolio;
class IPlatformService;
class VolatilityCurveBase;
class OrderService;
struct Order;
struct Trade;

inline log4cplus::Logger logger, optionPricingLogger;

// Strategy函数原型
typedef void(*RunStrategy)(std::vector<Instrument*> const& instruments_, int strategyId_, int portfolioId_, const log4cplus::tstring& loggerName_,
	std::atomic<uint64_t>& orderIdGenerator_, std::unordered_map<int, Risk>& riskMap_,
	std::map<int, Order>& orderFeeds_, std::map<int, std::vector<Trade>>& newTrades_,
	OrderService& orderService_, std::map<std::string, int> const& parameters_);
enum class OptionPricingModel : unsigned char
{
	BLACK_SCHOLES,
	BLACKS76,
};

static ccharpc INSTRUMENT_FILTERING_CONDITION_TYPE_NAMES[] = { "INSTRUMENT_FILTERING_NONE", "INSTRUMENT_FILTERING_INSTRUMENT_ID",
	"INSTRUMENT_FILTERING_EXP_DATE", "INSTRUMENT_FILTERING_UNDERLYING_ID" };
enum InstrumentFilteringConditionType : unsigned char
{
	INSTRUMENT_FILTERING_NONE,
	INSTRUMENT_FILTERING_INSTRUMENT_ID,
	INSTRUMENT_FILTERING_EXP_DATE,
	INSTRUMENT_FILTERING_UNDERLYING_ID,
};

static ccharpc CURVE_TYPE_IDS[] = { "CURVE_TYPE_UNINITIALIZED", "CURVE_TYPE_UNKNOWN", "CURVE_TYPE_WING_CURVE", "CURVE_TYPE_CUBIC_SPLINE", "CURVE_TYPE_LOCAL_LINEAR", "CURVE_TYPE_COMBINE_MA", "MARKET_IMPLIED", "WEIGHTED_AVERAGE", "VC_FITTED_WING", "ENHANCED_WING_CURVE_VC", "ENHANCED_WING_CURVE_VCSC", "RestrainedMarketImplied" };
enum CurveTypeId : unsigned char
{
	CURVE_TYPE_UNINITIALIZED,
	CURVE_TYPE_UNKNOWN,
	CURVE_TYPE_WING_CURVE,
	CURVE_TYPE_CUBIC_SPLINE,
	CURVE_TYPE_LOCAL_LINEAR,
	CURVE_TYPE_COMBINE_MA,
	CURVE_TYPE_MARKET_IMPLIED,
	CURVE_TYPE_WEIGHTED_AVERAGE,
	CURVE_TYPE_VC_FITTED_WING,
	CURVE_TYPE_ENHANCED_WING_CURVE_VC,
	CURVE_TYPE_ENHANCED_WING_CURVE_VCSC,
	CURVE_TYPE_RESTRAINED_MARKET_IMPLIED,
	CURVE_TYPE_SVI,
};

struct ExpDateChangeInfo
{
	int64_t oldExp;
	std::string underlyingId;

	bool operator==(const ExpDateChangeInfo& other) const
	{
		return (oldExp == other.oldExp
			&& underlyingId == other.underlyingId);
	}
};
struct ExpDateChangeInfoHasher
{
	std::size_t operator()(const ExpDateChangeInfo& k) const
	{
		return ((std::hash<int64_t>()(k.oldExp)) >> 1)
			^ (std::hash<std::string>()(k.underlyingId) << 1);
	}
};

static ccharpc SOURCE_IDS[] = { "SOURCE_UNINITIALIZED", "SOURCE_UNKNOWN", "SOURCE_MMSYSTEM", "SOURCE_MANUAL" };
enum SourceId : unsigned char
{
	SOURCE_UNINITIALIZED,
	SOURCE_UNKNOWN,
	SOURCE_MMSYSTEM,
	SOURCE_MANUAL,
	SOURCE_AUTO_TRADING,
};

static ccharpc SERVICE_IDS[] = { "INSTRUMENT_MANAGER", "ORDER_SERVICE" };
enum ServiceId : unsigned char
{
	INSTRUMENT_MANAGER,
	ORDER_SERVICE
};

static ccharpc INSTRUMENT_TRADING_STATUS[] = { "PreStart", "Auction", "OpenAuction","Trading", "MidBreak", "CloseAuction", "Close",
	"SupervisedStop", "Halt", "Unknown" };
enum class InstrumentTradingStatus : unsigned char
{
	PreStart = 0,
	Auction = 1,
	OpenAuction = 2,
	Trading = 3,
	MidBreak = 4,
	CloseAuction = 5,
	Close = 6,
	SupervisedStop = 7,
	Halt = 8,
	Unknown = 9,
};
static ccharpc QUEUE_IDS[] =
{
	"UNKNOWN_QUEUE", "TRADES_INSERT_QUEUE", "TRADES_UPDATE_QUEUE", "INSTRUMENTS_INSERT_QUEUE", "INSTRUMENTS_UPDATE_QUEUE",
	"SPREADS_INSERT_QUEUE", "SPREADS_UPDATE_QUEUE", "PORTFOLIOS_INSERT_QUEUE", "PORTFOLIOS_UPDATE_QUEUE",
	"STRATEGY_INSERT_QUEUE", "STRATEGY_UPDATE_QUEUE", "ORDER_REQUEST_QUEUE", "ORDER_RESPONSE_QUEUE", "TRADE_QUEUE",
	"MESSAGES_TO_DISPATCH_QUEUE", "MESSAGES_TO_PUBLISH_QUEUE", "ERROR_ORDER_RESPONSE_QUEUE", "ERROR_TRADE_QUEUE",
	"RISKS_INSERT_QUEUE", "RISKS_UPDATE_QUEUE"
};

static ccharpc S[] = { "PRICE_OUT_OF_RANGE", "RISK_NOT_AVAILABLE", "TRADE_WITH_SELF", "VOLATILE_PRICE", "UNINITIALIZED",
	"NO_STRATEGY", "NO_PORTFOLIO", "NO_PRICE_SUGGESTOR","PLATFORM_NOT_AVAILABLE", "NO_ERROR", "QUOTE_CALL_AUTCION", "QUOTE_NOT_AVAILABLE", "CURVE_NOT_FITTED", "QUOTE_ERROR", "ORDER_FEED_SANITY_CHECK_FAILED", "INTERNAL_ORDER_ID_MISMATCH", "ORDER_NOT_IN_ORDER_MAP", "ORDER_MAP_INCONSISTENT_WITH_INSTRUMENT", "NO_BASE_INSTRUMENT", "MARKET_CLOSED", "INVALID_PRICE" };

enum ErrorId : unsigned char
{
	ERROR_ID_PRICE_OUT_OF_RANGE,
	ERROR_ID_RISK_NOT_AVAILABLE,
	ERROR_ID_TRADE_WITH_SELF,
	ERROR_ID_VOLATILE_PRICE,
	ERROR_ID_UNINITIALIZED,
	ERROR_ID_NO_STRATEGY,
	ERROR_ID_NO_PORTFOLIO,
	ERROR_ID_NO_PRICESUGGESTOR,
	ERROR_ID_PLATFORM_NOT_AVAILABLE,
	ERROR_ID_NO_ERROR,
	ERROR_ID_QUOTE_CALL_AUTCION,
	ERROR_ID_QUOTE_NOT_AVAILABLE,
	ERROR_ID_CURVE_NOT_FITTED,
	ERROR_ID_QUOTE_ERROR,
	ERROR_ID_ORDER_FEED_SANITY_CHECK_FAILED,
	ERROR_ID_INTERNAL_ORDER_ID_MISMATCH,
	ERROR_ID_ORDER_NOT_IN_ORDER_MAP,
	ERROR_ID_ORDER_MAP_INCONSISTENT_WITH_INSTRUMENT,
	ERROR_ID_NO_BASE_INSTRUMENT,
	ERROR_ID_MARKET_CLOSED,
	ERROR_ID_INVALID_PRICE,
	ERROR_ID_SUSPEND_MM, // 有异常情况出现，需要暂停做市
	ERROR_ID_CONTROLLED,
	ERROR_ID_SPEED_LIMIT,
	ERROR_ID_INVALID_QUOTE,
	ERROR_ID_INVALID_QUOTE_STATUS,
	ERROR_ID_SEND_QUOTE_ERROR,
	ERROR_ID_OBLIGATION_NOT_FULFILL,
	ERROR_ID_HITTERDIMER_SEND_ORDER_LIMIT,
	ERROR_ID_TOTAL_CANCEL_LIMIT,
	ERROR_ID_CANNOT_CLOSE_POSITION,
};

// 此类型值会作为数组（非PLATFORM_IDS）下标使用
static ccharpc PLATFORM_IDS[] = { "PLATFORM_UNINITIALIZED", "UNKNOWN_GATEWAY", "ROOTNET", "FTDC", "HUNDSUN", "ESUNNY", "HUNDSUN_O32", "YD" };
enum PlatformId : unsigned char
{
	PLATFORM_UNINITIALIZED = 0,
	UNKNOWN_PLATFORM = 1,
	ROOTNET = 2,
	FTDC = 3,
	HUNDSUN = 4,
	ESUNNY = 5,
    HUNDSUN_O32 = 6,
    YD = 7,
	MAX_PLATFORM_NUM,
};

// 未区分同交易所下期权与期货/现货
// 此类型值会作为数组（非EXCHANGE_IDS）下标使用
static ccharpc EXCHANGE_IDS[] = { "EXCHANGE_UNINITIALIZED", "UNKNOWN", "SSE", "SZSE", "CFFEX", "SHFE", "DCE", "CZCE", "INE","GFEX" };
enum ExchangeId : unsigned char
{
	EXCHANGE_UNINITIALIZED,
	UNKNOWN_EXCHANGE,
	SSE,
	SZSE,
	CFFEX,
	SHFE,
	DCE,
	CZCE,
	INE,
    GFEX,
	MAX_EXCHANGE_NUM
};

static ccharpc MARKET_STATUS[] = { "NOT_AVAILABLE", "MARKET_CLOSE", "QUOTE_ERROR", "QUOTE_OK", "QUOTE_CALL_AUTCION" };
enum MarketStatus : unsigned char
{
	NOT_AVAILABLE,
	MARKET_CLOSE,
	QUOTE_ERROR,
	QUOTE_OK,
	QUOTE_CALL_AUTCION,
	MARKET_STATUS_QUOTE_SUPERVISED_STOP,
};

static ccharpc STRATEGY_TYPE_IDS[] = { "UNINITIALZIED", "DUMMY_STRATEGY", "AUTO_TRADING_WITH_STOP_LOSS", "PAIR_STRATEGY", "BUTTERFLY_STRATEGY", "BOX_STRATEGY", "QUOTE_RESPONSE_STRATEGY" };
enum StrategyTypeId : unsigned char
{
	STRATEGYTYPEID_UNINITIALIZED,
	DUMMY_STRATEGY,
	AUTO_TRADING_WITH_STOPLOSS,
	PAIR_STRATEGY,
	BUTTERFLY_STRATEGY,
	BOX_STRATEGY,
	QUOTE_RESPONSE_STRATEGY,
	AVERAGE_PRICE_STRATEGY,
	SCREENED_AVERAGE_PRICE_STRATEGY,
	DELTA_ADJUSTED_AVERAGE_PRICE_STRATEGY,
	DELTA_HEDGED_QUOTING_STRATEGY,
	POSITION_BUILD_STRATEGY,
	GET_TREND_ANALYSIS,
	REBALANCE_STRATEGY,
	QUOTING_SPREAD_ADJUST_STRATEGY,
	QUOTING_ADJUST_STRATEGY,
	FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY,
	SPIKE_DETECTION_STRATEGY,
	LIMIT_FISHING_STRATEGY,
	AUTO_CLOSE_QUOTING_ADJUST_STRATEGY,
	FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY,
	ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY,
	FUTURE_MARKETMAKING_STRATEGY,
	FUTURE_MARKETMAKING_QUOTE_STRATEGY,
	ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY,
	ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY,
	FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY,
	FUTURE_MM_STRATEGY,
	FAST_FUTURE_POSITION_BUILD_STRATEGY,
	FUTURE_LIQUIDITY_STRATEGY,
	POSITION_CLOSE_STRATEGY,
    BAYESIAN_MM_STRATEGY,
	DOMINANT_HEDGE_STRATEGY,
	DOMINANT_DETECTOR_STRATEGY,
    FUTURE_TAKER_STRATEGY,
};

enum CheckPriceResult : unsigned char
{
	NON_POSITIVE_PRICE,
	NO_MARKET_QUOTES,
	PRICE_GREATER_THAN_UP_LIMIT,
	PRICE_SMALLER_THAN_LOW_LIMIT,
	TRADE_WITH_SELF,
	OK,
	VOLATILE_PRICE,
	OTHER_ERROR,
	INVALID_PRICE,
};

enum MessageGroup : unsigned char
{
	PORTFOLIO_MESSAGE = 0,
	INSTRUMENT_MESSAGE = 1,
	VOLATILITY_CURVE_MESSAGE = 2,
	STRATEGY_MESSAGE = 3,
	SETTING_MESSAGE = 4,
	ORDER_MESSAGE = 5,
	CLIENT_MESSAGE = 6,
	RISK_MESSAGE = 7,
	TRADE_MESSAGE = 8,
	RISK_CONTROL_SETTING = 9,
	TRADING_TIME = 10,
	QUOTE_MESSAGE = 11,

	UNKNOWN_MESSAGE_GROUP = 100,
};

enum class InstrumentType : unsigned char
{
	Futures,
	Options,
	Combinations,
	Stock,
	EFP,
	ETF,
	Index,
	Consolidate,

	Unknown,
};

enum MessageType : unsigned char
{
	OPTION_EXERCISE = 0,                         // 0
	PNL_RESET = 1,                               // 1
	RUN_SCENARIO = 2,                            // 2
	QUERY_ORDERS = 3,                        // 3
	MANUAL_DELETE_ORDER = 4,                     // 4
	ADD_STRATEGY = 5,                            // 5
	UPDATE_STRATEGY = 6,                         // 6
	DELETE_STRATEGY = 7,                         // 7
	QUERY_ALL_STRATEGIES = 8,                    // 8
	APPLY_STRATEGY = 9,                          // 9
	LOAD_STRATEGY = 10,                           // 10
	UNLOAD_STRATEGY = 11,                         // 11
	START_STRATEGY = 12,                          // 12
	STOP_STRATEGY = 13,                           // 13
	QUERY_TRADES = 14,                            // 14
	MANUAL_INSERT_TRADES = 15,                    // 15
	MANUAL_UPDATE_TRADES = 16,                    // 16
	QUIT = 17,                                    // 17
	PUBLISH_TRADE = 18,                           // 18
	PUBLISH_ORDER = 19,                           // 19
	PUBLISH_INSTRUMENT = 20,                      // 20
	PUBLISH_CURVE = 21,                           // 21
	PUBLISH_RISK = 22,                            // 22
	PUBLISH_STRATEGY = 23,                        // 23
	QUERY_ALL_INSTRUMENTS = 24,                   // 24
	DOWNLOAD_INSTRUMENT_BY_CONDITION = 25,        // 25
	DOWNLOAD_ALL_INSTRUMENTS = 26,                // 26
	ASYNC_UPDATE_INSTRUMENT = 27,                 // 27
	SYNC_UPDATE_INSTRUMENT = 28,                  // 28
	DELETE_INSTRUMENT_BY_CONDITION = 29,          // 29
	DELETE_ALL_INSTRUMENTS = 30,                  // 30
	CLEANUP_EXPIRED_INSTRUMENTS = 31,             // 31
	QUERY_ALL_PORTFOLIOS = 32,                    // 32
	UPDATE_PORTFOLIO = 33,                        // 33
	ADD_PORTFOLIO = 34,                           // 34
	QUERY_ALL_RISKS = 35,                         // 35
	UPDATE_RISK = 36,                             // 36
	ADD_VOLATILITY_CURVE = 37,                    // 37
	QUERY_ALL_VOLATILITY_CURVES = 38,             // 38
	UPDATE_VOLATILITY_CURVE = 39,                 // 39
	APPLY_VOLATILITY_CURVE = 40,                  // 40
	CLIENT_LOGIN = 41,                            // 41
	QUERY_ALL_EXCHANGE_AND_UNDERLYINGS = 42,      // 42
	PUBLISH_PORTFOLIO = 43,                       // 43
	PUBLISH_NEW_INSTRUMENT = 44,                  // 44
	PUBLISH_DELETE_INSTRUMENT = 45,               // 45
	MANUAL_SEND_ORDER = 46,                       // 46
	PUBLISH_YIELD_CURVE = 47,					 // 47
	QUERY_ALL_YIELDCURVES = 48,					 // 48
	ADD_YIELDCURVE = 49,							 // 49
	UPDATE_YIELDCURVE = 50,						 // 50
	CHANGE_NAME_YIELDCURVE = 51,					 // 51
	CLIENT_HEARTBEAT = 52,                        // 52
	SERVER_HEARTBEAT = 53,                        // 53
	CLIENT_LOGOUT = 54,                           // 54
	EMERGENCY_STOP = 55,
	QUERY_RISK_CONTROL_PARAMETERS = 56,
	UPDATE_RISK_CONTROL_PARAMETERS = 57,
	PUBLISH_RISK_CONTROL_PARAMETERS = 58,
	PUBLISH_NOTIFICATION_MESSAGE = 59,
	QUERY_ALL_NOTIFICATION_MESSAGE = 60,
	ADD_INSTRUMENT = 61,
	UNAPPLY_STRATEGY = 62,
	PUBLISH_DELETE_COUNT = 63,
	QUERY_ALL_DELETE_COUNTS = 64,
	QUERY_ALL_EXCHANGE_TIMES = 65,
	QUERY_ALL_QUOTE_REQUESTS = 66,
	PUBLISH_QUOTE_REQUEST = 67,


	SERVER_LOGOUT_NOTICE = 68,

	UPDATE_POSITION = 69,
	RESET_PNL = 70,

	PUBLISH_NEW_EXPIRY = 71,
	PUBLISH_EXPIRY = 72,
	ASYNC_UPDATE_EXPIRY = 73,

	QUERY_ALL_EXECS = 74,
	MANUAL_SEND_EXEC = 75,
	MANUAL_DELETE_EXEC = 76,
	PUBLISH_EXEC = 77,

	QUERY_RISK_MATRIX = 78,
	PUBLISH_RISK_MATRIX = 79,
	QUERY_RISK_MATRIX_DETAIL = 80,
	PUBLISH_RISK_MATRIX_DETAIL = 81,

	ADJUST_PORTFOLIO = 82,
	MANUAL_SEND_QUOTE = 83,
	MANUAL_DELETE_QUOTE = 84,
	QUERY_ALL_MANUAL_QUOTES = 85,
	PUBLISH_MANUAL_QUOTE = 86,
	QUERY_AUTO_FIT_SWITCH = 87,
	SET_AUTO_FIT_SWITCH = 88,

	QUERY_OUT_OF_CONTROL_ORDER_NUM = 89,
	REFRESH_OUT_OF_CONTROL_ORDER_NUM = 90,
	PUBLISH_OUT_OF_CONTROL_ORDER_NUM = 91,
	DELETE_OUT_OF_CONTROL_ORDERS = 92,

	QUERY_HOLIDAYS = 93,
	SET_HOLIDAYS = 94,
    PUBLISH_ACCOUNT_FIELD = 95,
	BACKUP_VOLATILITY_CURVE_PARAMETERS = 96,
	RESET_PORTFOLIO = 97,
	RESYNC_PORTFOLIO_POSITION = 98,
    PUBLISH_ABNORMAL_MESSAGE = 99,
    QUERY_ABNORMAL_MESSAGE = 100,
	// dev分支新增 这块实际是客户端协议的变化
	QUERY_ALL_EXPIRIES = 101,
	PUBLISH_EXPIRY_DEV = 102, // PUBLISH_EXPIRY
	UPDATE_EXPIRY = 103, // ASYNC_UPDATE_EXPIRY
	PUBLISH_NEW_EXPIRY_DEV = 104, //PUBLISH_NEW_EXPIRY
	DELETE_EXPIRY = 105,

	QUERY_ALL_BASEINFO = 106,
	PUBLISH_BASEINFO = 107,
	UPDATE_BASEINFO = 108,
	PUBLISH_NEW_BASEINFO = 109,
	DELETE_BASEINFO = 110,

	PUBLISH_INSTRUMENT_PACK = 111,
	PUBLISH_EXPIRY_PACK = 112,
	// dev分支新增 end
    DELETE_VOLATILITY_CURVE = 113,
};

enum InternalErrorCode
{
	UNKNOWN_ERROR = 0x7ffff,
	JVM_INITIALIZATION_FAILURE = 0x8000,
	JAVA_CALLBACK_REGISTRATION_FAILURE = 0x8001,
	JAVA_GENERAL_ERROR = 0x8002,
	ROOTNET_LOGIN_FAILURE = 0x8003,
	ROOTNET_CPACKAGEOBJ_INITIALIZATION_FAILURE = 0x8004,
	ROOTNET_CPACKAGEOBJ_DESTROY_FAILURE = 0x8005,
	ROOTNET_SENDORDER_FAILURE = 0x8006,
	ROOTNET_EXCHANGE_MESSAGE_FAILURE = 0x8007,
	ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE = 0x8008,
	PORTFOLIO_MISSING = 0x8009,
	FTDC_SENDORDER_FAILURE = 0x800A,
	FTDC_NOT_LOGIN = 0x800C,
	FTDC_BAD_QUERY = 0x800D,
	FTDC_QUERY_TIMEOUT = 0x800E,
	FTDC_QUERY_ERROR = 0x800F,
	INSTRUMENT_FILTERING_INSERT_DB_FAILURE = 0x8010,
	INSTRUMENT_FILTERING_ERROR = 0x8011,
	INSTRUMENT_UPDATE_FAILURE = 0x8012,
	INSTRUMENT_DELETE_FAILURE = 0x8013,
	INSTRUMENT_REFRESH_ERROR = 0x8014,
	INSTRUMENT_INITIALIZATION_ERROR = 0x8015,
	MQ_INITIALIZATION_FAILURE = 0x8016,
	MQ_INITIALIZATION_ERROR = 0x8017,
	WING_MODEL_FITTING_ERROR = 0x8018,
	OPTION_PRICING_FIND_BASE_FAILURE = 0x8019,
	VOLATILITY_CURVE_NOT_SUPPORTED_TYPE = 0x801A,
	RISK_NOT_SUPPORTED_TYPE = 0x9000,
	RISK_GENERAL_ERROR = 0x9001,
	ORDER_ID_HASH_KEY_OUT_OF_RANGE = 0x9010,
    DSTAR_INIT_FAILURE = 0x9020,
    DSTAR_SENDORDER_FAILURE = 0x9021,
    YD_INIT_FAILURE  = 0x9022,
	// 各模块初始化过程异常
    MESSAGE_INIT_FAILURE  = 0x9023,
    MARKET_DATA_INIT_FAILURE  = 0x9024,
    RISK_INIT_FAILURE  = 0x9025,
    CLIENT_INIT_ERROR  = 0x9026,
    STRATEGY_INIT_ERROR  = 0x9027,
    ORDER_INIT_ERROR  = 0x9028,
    TIME_INIT_FAILURE  = 0x9029,
    FTDC_INIT_FAILURE  = 0x9030,
    STRATEGY_LOG_INIT_ERROR  = 0x9031,
	// 各模块初始化过程异常 end
};

enum RespondResult : unsigned char
{
	RESPONSE_SUCCESS,
	RESPONSE_FAILURE,
	RESPONSE_ERROR,
};

enum PriceSuggestor : unsigned char
{
	SUGGESTOR_UNINITIALIZED,
	UNKNOWN_SUGGESTOR,
	NO_SUGGESTOR,
	EXACT_PRICE,
	FOLLOW_THE_MARKET,
	BLACK_SCHOLES,
	THEORETICAL_PRICE_WITH_JOIN,
	THEORETICAL_PRICE_WITH_DIMING,
	THEORETICAL_PRICE_NO_CROSS,
	MAX_RESPONSIBILITY_SPREAD,
	FLEXIBLE_RESPONSE,
    DEPTH_FIVE_DIMMING_JOIN,
    DEPTH_FIVE_DIMMING_NO_CROSS,
    MAKE_VOLUME,
    BS_JOIN,
};

enum class PriceSuggestorSimple : unsigned char
{
	INS_SUGGESTOR_UNINITIALIZED = 0,
	INS_THEORETICAL_PRICE_WITH_JOIN = 1,
	INS_THEORETICAL_PRICE_WITH_DIMING = 2,
	INS_THEORETICAL_PRICE_FOLLOW_MARKET = 3,
	INS_THEORETICAL_PRICE_MAKE_VOLUME = 4,
    INS_BS_JOIN = 5,
};

static ccharpc CALL_PUT_TYPE_NAMES[] = { "C", "P", "NOT_APPLICABLE", "CALL_PUT_UNINITIALIZED" };
enum CallPutType : unsigned char
{
	CALL,
	PUT,
	NOT_APPLICABLE,
	CALL_PUT_UNINITIALIZED,
};

static ccharpc OPEN_CLOSE_NAMES[] = { "OPEN", "CLOSE", "CLOSETODAY", "FORCECLOSE", "CLOSE_SELF", "OPEN_CLOSE_UNINITIALIZED" };
enum OpenClose : unsigned char
{
	OPEN,
	CLOSE,
	CLOSE_TODAY,
	FORCE_CLOSE,
	AUTO_OPEN_CLOSE, // 有CLOSE_SELF改变而来 // CLOSE_SELF, //只平自身持仓,用于豆粕
	OPEN_CLOSE_UNINITIALIZED,
};

//行权或弃权
static ccharpc EXEC_ACTION_NAMES[] = { "EXEC", "ABANDON", "EXEC_ACTION_UNINITIALIZED" };
enum ExecAction : unsigned char
{
	EXEC,
	ABANDON,
	EXEC_ACTION_UNINITIALIZED,
};

static ccharpc ORDER_TYPE_NAMES[] = { "LIMIT", "ANY", "ORDER_TYPE_UNINITIALIZED" };
enum OrderType : unsigned char
{
	LIMIT,
	ANY,
	ORDER_TYPE_UNINITIALIZED,
};

static ccharpc MATCH_CONDITION_NAMES[] = { "GFD", "FOK", "IOC", "MATCH_CONDITION_UNINITIALIZED" };
enum MatchCondition : unsigned char
{
	GFD,
	FOK,
	FAK,
	MATCH_CONDITION_UNINITIALIZED,
};

static ccharpc  BID_ASK_NAMES[] = { "BID", "ASK", "MID", "BID_ASK_UNINITIALIZED" };
enum BidAsk : unsigned char
{
	BID_,
	ASK_,
	MID_,
	BID_ASK_UNINITIALIZED,
};

static ccharpc LONG_SHORT_NAMES[] = { "B", "S", "BS_UNINITIALIZED" };
enum LongShort : unsigned char
{
	LONG_,
	SHORT_,
	LONG_SHORT_UNINITIALIZED,
};

enum ReturnType : unsigned char
{
	Success,
	ExchangeMessageFailure,
	SendingOrderFailure,
	DeletingOrderFailure,
	OperationFailure,
	TooManyRecords,
	NoCPackageObj,
	RootnetLoginFailure,
	DownloadInstrumentsFailure,
	DefaultFailure,
};

enum class OrderActionStatus : unsigned char
{
	READY,
	PENDING_ADD,
	ADDED,
	PENDING_DELETE,
};

enum OrderMotive : unsigned char
{
    MarketMaking,
    Hedge,
    Manual,
    Hit,
	Dime,
    MakeVolume,
};

// 最终状态的值应该大于中间状态的值
static ccharpc ORDER_STATUS[] = { "PENDING_ADD", "PENDING_DELETE", "EXCHANGE_ORDER", "PARTIAL_FILLED", "FILLED", "DELETED", "PARTIAL_DELETED",
	"READY", "INSERT_FAILED", "DELETE_FAILED", "ERROR", "ORDER_STATUS_UNINITIALIZED" };
enum OrderStatus : unsigned char
{
	PENDING_ADD,               // 0
	PENDING_DELETE,            // 1

	EXCHANGE_ORDER,            // 2

	PARTIAL_FILLED,            // 3
	FILLED,                    // 4
	DELETED,                   // 5
	PARTIAL_DELETED,           // 6

	READY,                     // 7

	INSERT_FAILED,             // 8
	DELETE_FAILED,             // 9
    ERROR_STATUS,              // 11
	STATUS_UNINITIALIZED,      // 12
};

typedef OrderStatus QuoteStatus;
typedef OrderStatus ExecStatus;

static ccharpc EXEC_RESULT[] = { "NO_EXEC", "EXEC_CANCELED", "EXEC_OK", "EXEC_ERROR", "EXEC_UNKNOWN" };
enum ExecResult : unsigned char
{
	NO_EXEC,
	EXEC_CANCELED,
	EXEC_OK,
	EXEC_ERROR,
	EXEC_UNKNOWN,
};

enum class QuoteResponseStatus
{
	WaitingForRequest,
	RequestGet,
	StrategicWaitForMarketPrice,
	ResponseOn,
	ResponseSent,
	ResponseOnMarket,
	ResponseFilled,
	TimeExpired,
};

enum StrategyStatus : unsigned char
{
	STRATEGY_STATUS_UNINITIALIZED,
	STRATEGY_STATUS_RUNNING_ERROR,
	STRATEGY_STATUS_DISABLED,
	STRATEGY_STATUS_STOPPED,
	STRATEGY_STATUS_STARTED,
	STRATEGY_STATUS_STOP_ERROR,
	STRATEGY_STATUS_START_ERROR,
};

struct Portfolio
{
	std::string portfolioName = "";
	int portfolioId = UNINITIALIZED_INT;
};

template<class T>
class CopyableAtomic : public std::atomic<T>
{
public:
    CopyableAtomic() = default;

    constexpr CopyableAtomic(T desired) :
        std::atomic<T>(desired)
    {}

    T operator=(T desired) noexcept
    {
        this->store(desired, std::memory_order_release);
        return desired;
    }

    T operator=(T desired) volatile noexcept
    {
        this->store(desired, std::memory_order_release);
        return desired;
    }
    operator T() const noexcept
    {
        return this->load(std::memory_order_acquire);
    }

    operator T() const volatile noexcept
    {
        return this->load(std::memory_order_acquire);
    }

    constexpr CopyableAtomic(const CopyableAtomic<T>& other) :
        CopyableAtomic(other.load(std::memory_order_acquire))
    {}

    CopyableAtomic& operator=(const CopyableAtomic<T>& other) {
        this->store(other.load(std::memory_order_acquire), std::memory_order_release);
        return *this;
    }
};

struct PortfolioAdjust
{
	int originPortfolioId = UNINITIALIZED_INT;
	int targetPortfolioId = UNINITIALIZED_INT;
	std::string instrumentId = "";
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	int newTargetLongPosition = 0;
	int newTargetShortPosition = 0;
};

struct Risk
{
	int                    portfolioId = UNINITIALIZED_INT;
	char                   instrumentId[CHAR_SMALL_SIZE] = { 0 };
	ExchangeId             exchangeId = EXCHANGE_UNINITIALIZED;

	CopyableAtomic<double>        cashDelta = 0; // todo 修改为delta
	CopyableAtomic<double>        skewCashGamma = 0;
	CopyableAtomic<double>        vega = 0;
	CopyableAtomic<double>        theta = 0;
	CopyableAtomic<double>        cashVanna = 0;
	CopyableAtomic<double>        vomma = 0;
	CopyableAtomic<double>        cashCharm = 0;
	CopyableAtomic<double>        veta = 0;
	CopyableAtomic<double>        rho = 0;
	CopyableAtomic<double>        cashColor = 0;
	CopyableAtomic<double>        speed = 0;
	CopyableAtomic<double>        shadowCashDelta = 0;

	CopyableAtomic<double>        cashDelta_hedgeVol = 0;
	CopyableAtomic<double>        skewCashGamma_hedgeVol = 0;
	CopyableAtomic<double>        vega_hedgeVol = 0;
	CopyableAtomic<double>        theta_hedgeVol = 0;
	CopyableAtomic<double>        cashVanna_hedgeVol = 0;
	CopyableAtomic<double>        vomma_hedgeVol = 0;
	CopyableAtomic<double>        cashCharm_hedgeVol = 0;
	CopyableAtomic<double>        veta_hedgeVol = 0;
	CopyableAtomic<double>        rho_hedgeVol = 0;
	CopyableAtomic<double>        cashColor_hedgeVol = 0;
	
	CopyableAtomic<int64_t>       updateTime = 0;
	CopyableAtomic<int>			  longPosition = 0;
	CopyableAtomic<int>			  shortPosition = 0;
	CopyableAtomic<double>        marketPositionPnL = 0; //废弃字段
	CopyableAtomic<double>        marketTradingPnL = 0; //废弃字段
	CopyableAtomic<double>        theoreticalPositionPnL = 0; //废弃字段
	CopyableAtomic<double>        theoreticalTradingPnL = 0;

	CopyableAtomic<double>        averageBuyPrice = 0;
	CopyableAtomic<double>        averageSellPrice = 0;

	CopyableAtomic<double>        marketPrice = 0;
	CopyableAtomic<double>        theoreticalPrice = 0;
	CopyableAtomic<double>        theoreticalBasePrice = 0;
	CopyableAtomic<double>        theoreticalVolatility = 0;
	CopyableAtomic<double>        prevBasis = 0;
	CopyableAtomic<double>        prevT = 0;

	char                          resetTime[CHAR_SMALL_SIZE] = { 0 };

	// reset前持仓动态值
	CopyableAtomic<double>        deltaAfterReset = 0;
	CopyableAtomic<double>        vegaAfterReset = 0;
	
	// reset前静态值
	CopyableAtomic<double>        deltaAtReset = 0;
	CopyableAtomic<double>        basisDeltaAtReset = 0;
	CopyableAtomic<double>        gammaAtReset = 0;
	CopyableAtomic<double>        thetaAtReset = 0;
	CopyableAtomic<double>        vegaAtReset = 0;

	CopyableAtomic<double>        basisAtReset = 0;
	CopyableAtomic<double>        volatilityAtReset = 0;

	// reset后持仓成交时静态值, position为敞口, invested为成本
	CopyableAtomic<double>        deltaPositionChanged = 0;
	CopyableAtomic<double>        deltaInvestedChanged = 0;
	CopyableAtomic<double>        basisPositionChanged = 0;
	CopyableAtomic<double>        basisInvestedChanged = 0;
	CopyableAtomic<double>        vegaPositionChanged = 0;
	CopyableAtomic<double>        vegaInvestedChanged = 0;


	CopyableAtomic<double>        slopeAfterReset = 0;
	CopyableAtomic<double>        cashGammaAfterReset = 0;
	CopyableAtomic<double>        speedAfterReset = 0;

    double shadowdeltaAtReset = 0;
    double rhoAtReset = 0;
    double basePriceAtReset = 0;
    double timeToExpiryAtReset = 0;
    double slopeRisk = 0;

    double dayTradeResultTheoretical = 0;
    double dayDeltaTradeResult = 0;
    double dayVegaTradeResult = 0;
    double daySpreadResult = 0;
	double dayPenaltyResult = 0;
    double dayBasisTradeResult = 0;
    double dayResidualTradeResult = 0;

    double dayPositionResultTheoretical = 0;

    double dayDeltaPositionResult = 0;
    double dayGammaPositionResult = 0;
    double dayThetaPositionResult = 0;
    double dayVegaPositionResult = 0;
    double dayBasisPositionResult = 0;
    double dayResidualPositionResult = 0;

    // 敏感度
    double atmVolSensi = 0;
    double skewSensi = 0;
    double convexSensi = 0;
    double pslopeSensi = 0;
    double cslopeSensi = 0;

};

struct OrderBase
{
    PriceType price = NAN;
    int internalId = UNINITIALIZED_INT;
    VolumeType volumeOriginalTotal = 0;
    VolumeType volumeTraded = 0;
    VolumeType volumeTotal = 0;
    OrderStatus orderStatus = READY;
    CopyableAtomic<bool> updated{false};
	CopyableAtomic<bool> pendingDelete = false;
};

struct CallPutPair
{
    Instrument* pCall = nullptr;
    Instrument* pPut = nullptr;
};

struct PositionRecord
{
	int							portfolioId = UNINITIALIZED_INT;
	char						instrumentId[CHAR_SMALL_SIZE] = { 0 };
	ExchangeId					exchangeId = EXCHANGE_UNINITIALIZED;

	CopyableAtomic<int>			longPosition = 0;
	CopyableAtomic<int>			shortPosition = 0;
	CopyableAtomic<double>		averageBuyPrice = 0;
	CopyableAtomic<double>		averageSellPrice = 0;
	CopyableAtomic<double>		theoreticalPrice = 0;
	char						updateTime[CHAR_SMALL_SIZE] = { 0 };

	CopyableAtomic<double> deltaPositionChanged = 0;
	CopyableAtomic<double> deltaInvestedChanged = 0;
	CopyableAtomic<double> basisPositionChanged = 0;
	CopyableAtomic<double> basisInvestedChanged = 0;
	CopyableAtomic<double> vegaPositionChanged = 0;
	CopyableAtomic<double> vegaInvestedChanged = 0;

	void addRisk(const Risk& risk_)
	{
		if (risk_.longPosition > 0)
		{
			averageBuyPrice = (risk_.averageBuyPrice * risk_.longPosition + averageBuyPrice * longPosition) / (risk_.longPosition + longPosition);
		}
		if (risk_.shortPosition > 0)
		{
			averageSellPrice = (risk_.averageSellPrice * risk_.shortPosition + averageSellPrice * shortPosition) / (risk_.shortPosition + shortPosition);
		}
		longPosition += risk_.longPosition;
		shortPosition += risk_.shortPosition;
		deltaPositionChanged = deltaPositionChanged + risk_.deltaPositionChanged;
		deltaInvestedChanged = deltaInvestedChanged + risk_.deltaInvestedChanged;
		vegaPositionChanged = vegaPositionChanged + risk_.vegaPositionChanged;
		vegaInvestedChanged = vegaInvestedChanged + risk_.vegaInvestedChanged;
		basisPositionChanged = basisPositionChanged + risk_.basisPositionChanged;
		basisInvestedChanged = basisInvestedChanged + risk_.basisInvestedChanged;
	}
};

struct TradingInformation
{
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTraded{ {REPEAT(MAX_LEVEL, 0)} };// 当前连续买成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTraded{ {REPEAT(MAX_LEVEL, 0)} };// 当前连续卖成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradesAllowed{ {REPEAT(MAX_LEVEL, 0)} };// 当前连续买成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradesAllowed{ {REPEAT(MAX_LEVEL, 0)} };// 当前连续卖成交量

	// 临时保留
	std::array<std::optional<CopyableAtomic<PriceType>>, MAX_LEVEL> suggestedBidPrice{ REPEAT(MAX_LEVEL, NAN) };
	std::array<std::optional<CopyableAtomic<PriceType>>, MAX_LEVEL> suggestedAskPrice{ REPEAT(MAX_LEVEL, NAN) };
	// 临时保留end

	std::array<CopyableAtomic<PriceType>, MAX_LEVEL> bidOrderPrice{ REPEAT(MAX_LEVEL, NAN) };// 报单自买价
	std::array<CopyableAtomic<PriceType>, MAX_LEVEL> askOrderPrice{ REPEAT(MAX_LEVEL, NAN) };// 报单自卖价
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidVolume{ REPEAT(MAX_LEVEL, 0) };// 当前报单剩余未成交自买量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askVolume{ REPEAT(MAX_LEVEL, 0) };// 当前报单剩余未成交自卖量
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidQuantity{ REPEAT(MAX_LEVEL, 0) };// 报单原始自买量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askQuantity{ REPEAT(MAX_LEVEL, 0) };// 报单原始自卖量
	std::array<CopyableAtomic<int>, MAX_LEVEL> internalId{ REPEAT(MAX_LEVEL, -1) };// 当前买报单号
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidInternalId{ REPEAT(MAX_LEVEL, -1) };// 当前内部买报单号
	std::array<CopyableAtomic<int>, MAX_LEVEL> askInternalId{ REPEAT(MAX_LEVEL, -1) };// 当前内部卖报单号

	std::array<CopyableAtomic<OrderStatus>, MAX_LEVEL> bidSideStatus{ {REPEAT(MAX_LEVEL, READY)} };// 当前买报单状态
	std::array<CopyableAtomic<OrderStatus>, MAX_LEVEL> askSideStatus{ {REPEAT(MAX_LEVEL, READY)} };// 当前卖报单状态
	std::array<CopyableAtomic<QuoteStatus>, MAX_LEVEL> quoteStatus{ {REPEAT(MAX_LEVEL, READY)} };// 当前Quote状态
	
	// 小堵需要保留
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradedToClear{ {REPEAT(MAX_LEVEL, 0)} };// 可自动清成交当前连续买成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradedToClear{ {REPEAT(MAX_LEVEL, 0)} };// 可自动清成交当前连续卖成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradesAutoClearAllowed{ {REPEAT(MAX_LEVEL, 1000000000)} };// 可自动清成交连续买成交量阈值
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradesAutoClearAllowed{ {REPEAT(MAX_LEVEL, 1000000000)} };// 可自动清成交连续卖成交量阈值
};

class Strategy;

constexpr int MaxMarketDataLevel = 5;
struct PriceVolume
{
	PriceType price = 0;
	VolumeType volume = 0;
};

struct MarketData
{
    // sp合约推导量
	int lastupdateTime = 0;
	VolumeType tradedVolume = 0;
    int totalPosition = 0;
	std::array<std::optional<int>, MaxMarketDataLevel> bidImplyCount{ REPEAT(MAX_ORDER_COUNT_LEVEL, 0) };
	std::array<std::optional<int>, MaxMarketDataLevel> askImplyCount{ REPEAT(MAX_ORDER_COUNT_LEVEL, 0) };
	std::array<std::optional<PriceVolume>, MaxMarketDataLevel> bids{};
	std::array<std::optional<PriceVolume>, MaxMarketDataLevel> asks{};
	PriceType lastPrice = NAN;
	CashType turnover = NAN;
	CashType upperLimitPrice = NAN;
    CashType lowerLimitPrice = NAN;
    CashType preclosePrice = NAN;
    CashType presettlePrice = NAN;
	uint64_t recvTime;
	uint64_t timeStamp;
	Instrument* pInstrument = nullptr;
	char instrumentId[32]={};
};


template<typename T, int Size>
class RingBuffer
{
public:
    RingBuffer()
    {
        for (auto& v : _buffer)
        {
            v = T();
        }
    }
    void push(T const& t)
    {
        ++_tail;
        _tail = positive_modulo(_tail, Size);
        _buffer[_tail] = t;
    }
    T& get(int lag)
    {
        lag = positive_modulo(_tail - lag, Size);
        return _buffer[lag];
    }
private:
    int positive_modulo(int i, int n)
    {
        return (n + (i % n)) %n;
    }

    std::array<T, Size> _buffer;
    int _tail = 0;
};

struct BaseInfo
{
    static constexpr int DynamicBaseMaxRefWindowSize = 8;
    Instrument* pInstrument = nullptr;
    int dynamicBaseRefWindow = 2;
    int dynamicBaseMinVolume = 2;
    double dynamicBaseAlpha = 1;
    double dynamicBaseBeta = 1;
    double dynamicBaseWeight = 1.5;
    double dynamicBasePrice = NAN;
    double prevDynamicBasePrice = NAN;
    double dynamicBaseBidSpread = NAN;
    double dynamicBaseAskSpread = NAN;
    int spreadAdjust = 3;
	double priceReturnStd = 0.001;
	PriceType maxBasePenalty = 0;
    double maxBasePenaltyRisk = 5000000;
    double cashDelta = 0;
	std::chrono::steady_clock::time_point _lastUpdateTime = std::chrono::steady_clock::time_point();
    RingBuffer<const MarketData*, DynamicBaseMaxRefWindowSize> dynamicBaseMdBuffer;
};

struct Expiry
{
    ExpiryDateType expDate;
	// 期货到期日
	ExpiryDateType expDateFuture;// 合约到期日
	// 期货到期日end

	// 描述的是期权合约距离到期日的天数
    int64_t daysToExpiry = 0;
	// 描述的是期权合约距离到期时间的精准时间
    double timeToExpiry = NAN;

    int baseInstrumentMultiplier = 1;
    char baseInstrumentId[CHAR_SMALL_SIZE]{0};
	//dev适配新增
	// 作用 可以通过该字段将期货合约添加到对应的期限中
    char originBaseFutureInstrumentId[CHAR_SMALL_SIZE]{0};
	//dev适配新增end
    char underlyingId[CHAR_SMALL_SIZE]{0};
    char productId[8]{};
    Instrument* pBaseInstrument = nullptr;
    Instrument* pFutureInstrument = nullptr;
    std::shared_ptr<VolatilityCurveBase> pCurve;

    double interestRate = 0.03;
    InstrumentTradingStatus tradingStatus{InstrumentTradingStatus::Unknown};

    int baseOffsetCycle = 20;
    PriceType baseOffset = NAN;
    PriceType baseAdjustment = 0;

    PriceType theoreticalPrice = NAN;
    PriceType suggestedMidPrice = NAN;
	PriceType optionForward = NAN;
    
    OptionPricingModel optionPricingModel{OptionPricingModel::BLACKS76};
    ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;

    double futureHedgeIntercept = 0.08;
    double futureHedgeSlope = 0.06;
    double futureHedgeMargin = 300000;
    int futureHedgeMaxPosition = 0;
    double futureHedgeMinIntercept = 0;

    bool quoteFlag = false;
    bool respondFlag = false;
    bool hitFlag = false;

	// 设置初始值
    PriceType baseSpread = 5.0;
    PriceType maxBasePenalty = 0;
    double maxBasePenaltyRisk = 1000000;

    VolatilityType atmSpread = 0.001;
    VolatilityType maxAtmPenalty = 0.0002;
    double maxAtmPenaltyRisk = 2000;
	// 设置初始值 end
    
    double skewSpread = NAN;
    double maxSkewPenalty = NAN;
    double maxSkewPenaltyRisk = NAN;
    
    double convexSpread = NAN;
    double maxConvexPenalty = NAN;
    double maxConvexPenaltyRisk = NAN;
    
    double slopeSpread = NAN;
    double maxSlopePenalty = NAN;
    double maxSlopePenaltyRisk = NAN;
    
    PriceType spread = NAN;
	
    double targetDelta = 0;

    double targetAtmSensi = 0;
    double targetSkewSensi = 0;
    double targetConvexSensi = 0;
    double targetPslopeSensi = 0;
    double targetCslopeSensi = 0;
    
    double quoteMultiplier = 1;
    double hitMultiplier = 2;
    std::chrono::seconds obligatedResponseSec{12};
	// maxResponseDelaySec 目前默认20
    std::chrono::seconds maxResponseDelaySec{0};

    double cashDelta = 0;
    double atmSensi = 0;
    double skewSensi = 0;
    double convexSensi = 0;
    double pslopeSensi = 0;
    double cslopeSensi = 0;

	double validBaseSpreadRatio = 0.002;
    VolumeType forwardVolumeThreshold = 0;

    std::vector<Instrument*> optionsInstruments;
    std::map<PriceType, CallPutPair> instrumentPairByStrike;
    bool deleted = false;
    bool updated = false;

	//商品老期限结构中多出的字段
	int minTickMultiplier = UNINITIALIZED_INT;
	// 大商所专属字段 先不动
	CopyableAtomic<bool> isMainExpiry{ false };
	// 商品老期限结构中多出的字段end

	// 义务相关的参数新增
	std::atomic<int> obligationLots{1}; // 义务张数
	std::atomic<int> responseDelaySec{7}; // 回应等待时间
	std::atomic<double> maxSpreadAlpha{1.0}; // 回应询价·最大价差比例
	// 义务相关的参数新增end

	bool futureHedgeFlag{false}; // 期货对冲开关

	// delta惩罚项
	double basePenalty{NAN};

	// 回应询价新增
	bool quoteAllowExcMaxFlag{false};
	bool quoteAloneFlag{false};

	double baseSpreadBid = 0;
    double baseSpreadAsk = 0;
    double atmVolSpreadBid = 0;
    double atmVolSpreadAsk = 0;

	VolumeType impliedVolVolumeThreshold = 6;

	bool dimingFlag{false};
	double dimingMultiplier{1.0};
	double volPanicMultiplier{1.0};
	bool volPanicFlag{false};
};

struct Pricing
{
	char makerInstrumentId[CHAR_SMALL_SIZE] = { 0 };// 合约标识符
	char referInstrumentId[CHAR_SMALL_SIZE] = { 0 };// 合约标识符

	double makerTheo;
	double referTheo;
	double makerMid;
	double offset;
	int    offsetCycle;
	int64_t pricingTime;
	int64_t referTime;
};

struct Instrument : public TradingInformation
{
	// dev新增
	Expiry* pExpiry = nullptr;
    BaseInfo* pBaseInfo = nullptr;
	MarketData* pMarketDataNoSelfOrder = nullptr;
	// dev新增end

	int instrumentIndex{ -1 };// 合约序号
	PlatformId platformId{ PLATFORM_UNINITIALIZED };
	char instrumentId[CHAR_SMALL_SIZE] = { 0 };// 合约标识符
	CallPutType isCall{ CALL_PUT_UNINITIALIZED };// 认购或认沽

	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradingFlag{ REPEAT(MAX_LEVEL, 0) };// 是否自动报买单，0为否，1为是
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradingFlag{ REPEAT(MAX_LEVEL, 0) };// 是否自动报卖单，0为否，1为是

	//临时保留
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideHitterFlag{ REPEAT(MAX_LEVEL, 0) };    // 是否报hit买单，0为否，1为是
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideHitterFlag{ REPEAT(MAX_LEVEL, 0) };    // 是否报hit卖单，0为否，1为是
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideDimerFlag{ REPEAT(MAX_LEVEL, 0) };    // 是否报dime买单，0为否，1为是
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideDimerFlag{ REPEAT(MAX_LEVEL, 0) };    // 是否报dime卖单，0为否，1为是
	std::array<CopyableAtomic<int>, MAX_LEVEL> sensitivity{ REPEAT(MAX_LEVEL, 0) };    // 撤单重报的价格条件阈值，单位千分之一
	std::array<std::shared_ptr<Strategy>, MAX_LEVEL> pStrategy;    // 合约当前指定的策略编号
	//临时保留end

	std::array<CopyableAtomic<int>, MAX_LEVEL> retries{ REPEAT(MAX_LEVEL, 0) };// 当前出错次数
	std::array<CopyableAtomic<int>, MAX_LEVEL> maxRetries{ REPEAT(MAX_LEVEL, 0) };// 最大出错次数，超过此数，主循环对此合约不再处理

	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;// 交易所
	IPlatformService* platformService = nullptr;// 柜台服务

    CopyableAtomic<InstrumentTradingStatus> tradingStatus{InstrumentTradingStatus::Unknown};
    MarketData const* pMarketData = nullptr;

	std::array<CopyableAtomic<int>, MAX_LEVEL> lots{ REPEAT(MAX_LEVEL, 0) };// 每次下单手数
	CopyableAtomic<int> minVolume{ 0 };

	CopyableAtomic<int> targetPosition{ 0 };// 目标持仓
	CopyableAtomic<int> totalLongPosition{ 0 };// 同帐号总多头头寸用于开平仓，绝对数概念，值>=0
	CopyableAtomic<int> totalShortPosition{ 0 };// 同帐号总可平空头头寸，绝对数概念，值>=0
	CopyableAtomic<int> totalClosableLongPosition{ 0 };// 同帐号总可平多头头寸，绝对数概念，值>=0
	CopyableAtomic<int> totalClosableShortPosition{ 0 };// 同帐号总空头头寸用于开平仓，绝对数概念，值>=0

	CopyableAtomic<int> todayLongPosition{ 0 };// 同帐号总今开多头，绝对数概念，值>=0
	CopyableAtomic<int> todayShortPosition{ 0 };// 同帐号总今开空头，绝对数概念，值>=0
	CopyableAtomic<int> todayClosableLongPosition{ 0 };// 同帐号总可平今多头头寸，绝对数概念，值>=0
	CopyableAtomic<int> todayClosableShortPosition{ 0 };// 同帐号总可平今空头头寸，绝对数概念，值>=0

	//适配dev新增
	char originBaseInstrumentId[CHAR_SMALL_SIZE] = { 0 };// 期权合约原始的base合约信息
	//适配dev新增end

	std::array<CopyableAtomic<VolatilityType>, MAX_LEVEL> volatilityBidSpread{ REPEAT(MAX_LEVEL, 0) };// 波动率买价差
	std::array<CopyableAtomic<VolatilityType>, MAX_LEVEL> volatilityAskSpread{ REPEAT(MAX_LEVEL, 0) };// 波动率卖价差

	std::array<CopyableAtomic<PriceType>, MAX_LEVEL> baseBidSpread{ REPEAT(MAX_LEVEL, 0) };// 标的买价差
	std::array<CopyableAtomic<PriceType>, MAX_LEVEL> baseAskSpread{ REPEAT(MAX_LEVEL, 0) };// 标的卖价差

	CopyableAtomic<VolatilityType> quoteVolatility{NAN}; // 报价波动率
    CopyableAtomic<VolatilityType> theoreticalVolatility{NAN};// 理论拟合波动率
    CopyableAtomic<VolatilityType> theoreticalVolatilitySlope{0};// 理论拟合波动率斜率

	CopyableAtomic<VolatilityType> riskCurveSlopeDeriv{ 0 };// 理论拟合波动率斜率导数
	PriceType theoreticalPrice{ NAN };// 理论价格

	CopyableAtomic<PriceType> bidOffset{ 0 };
	CopyableAtomic<PriceType> askOffset{ 0 };
	CopyableAtomic<PriceType> bidFader{ 0 };
	CopyableAtomic<PriceType> askFader{ 0 };

	CopyableAtomic<int> netVolumeTraded{ 0 };
	CopyableAtomic<double> delta{ 0 };

	CopyableAtomic<double> gamma{ 0 };

	CopyableAtomic<double> skewCashGamma{ 0 };
	CopyableAtomic<double> vega{ 0 };
	CopyableAtomic<double> theta{ 0 };
	CopyableAtomic<double> shadowDelta{ 0 };

	int callPutMapIndex = UNINITIALIZED_INT;// 对应的call或put的InstrumentIndex
	Instrument* pPairInstrument = nullptr;

	PriceType preclosePrice = NAN;// 前收盘价
	PriceType presettlePrice = NAN;// 前结算价
	int marketTotalPos = 0;

	char underlyingId[CHAR_SMALL_SIZE] = { 0 };// 合约标的
	char instrumentName[CHAR_SMALL_SIZE] = { 0 };// 合约名称

	PriceType strike = 0;// 期权执行价

	ExpiryDateType expDate;// 合约到期日

	// 合约的这个字段 目前也已经得不到计算了
	int64_t daysToExpiry = 0;

    std::array<CopyableAtomic<ErrorId>, MAX_LEVEL> errorId{ REPEAT(MAX_LEVEL, ERROR_ID_UNINITIALIZED) };// 错误代码

	int instrumentMultiplier = UNINITIALIZED_INT;// 合约乘数，50ETF期权，一张一般对应10000股现货
	double minimumTick = UNINITIALIZED_DOUBLE;// 合约报价单位

	CopyableAtomic<bool> isDeleted{ false };
	InstrumentType instrumentType = InstrumentType::Unknown;

	// 新增 权益dev分支
	char productId[8]{};
	PriceType minBidSpread = NAN;
	PriceType minAskSpread = NAN;

	// 没有使用
    int cancelCount = 0;
    int exchangeOrderCount = 0;

	CopyableAtomic<bool> requoteAllowed{true};
	// 没有使用 end
	CopyableAtomic<bool> excludedFromForwardCalc{true};
	CopyableAtomic<bool> excludedFromVolatilityFit{true};
	std::array<int, MAXIMUM_PORTFOLIO_NUM> portfolioPosition{};

	double atmVolSensi{NAN};
    double skewVolSensi{NAN};
    double convexVolSensi{NAN};
    double pslopeVolSensi{NAN};
    double cslopeVolSensi{NAN};
	// 新增 权益dev分支 end

	CopyableAtomic<bool> isOnlyResponding{ false };

    PriceTable bidPriceTable;
    PriceTable askPriceTable;
    PriceTable bidQuotePriceTable;
    PriceTable askQuotePriceTable;
	//dev分支修改
    PriceType suggestedMidPrice{NAN};
	//dev分支修改end

    bool hitFlag = true;
    VolumeType hitLots = 1;

    CopyableAtomic<PriceType> upperLimit{0};// 涨停价
    CopyableAtomic<PriceType> lowerLimit{0};// 跌停价

	char refInstrumentId[CHAR_SMALL_SIZE] = { 0 };  // 期货risk分解参考（主力）合约
	Instrument* pRefInstrument = nullptr;

	CopyableAtomic<double> vanna{ 0 };
	CopyableAtomic<double> vomma{ 0 };
	CopyableAtomic<double> charm{ 0 };
	CopyableAtomic<double> veta{ 0 };
	CopyableAtomic<double> rho{ 0 };
	CopyableAtomic<double> color{ 0 };
	CopyableAtomic<double>  speed{ 0 };

	CopyableAtomic<double> bidImpliedVolatility{ NAN };
	CopyableAtomic<double> askImpliedVolatility{ NAN };
	CopyableAtomic<VolatilityType> hedgeVolatility{NAN};// 对冲波动率
    CopyableAtomic<bool> hedgeVolFlag{ true };//hedgeVol是否手动设置标识符

	CopyableAtomic<double> theoreticalPricePosAdjust{ 0.0 };// 理论价格持仓调整

	int statisticTradingDay = 0;//YYYYMMDD
	CopyableAtomic<int> obligationFullfilCount = 0;//本交易日满足义务连续报价取样数//满足义务时间ms
	CopyableAtomic<int> obligationCheckCount = 0;//本交易日连续报价总取样数
	CopyableAtomic<int> totalCancelCount{ 0 }; //本交易日撤单计数
	CopyableAtomic<int> maxTotalCancelCount{ 1000000000 }; //设定本交易日最大撤单计数
	CopyableAtomic<int> totalSendCount{ 0 }; //本交易日报单计数
	CopyableAtomic<int> selfOrderSentVolume{ 0 }; //本交易日委托手数

	CopyableAtomic<int32_t> marketTime{ 0 };
	CopyableAtomic<int64_t> marketDataRecvOriginTime{ 0 };

    bool isMM = false; // 标记是否做市合约
    std::unordered_set<InternalOrderIdType> aliveOrderSet;

    // esunny v10
    int exchangeInstrumentIndex = 0; // esunny instrument index
    int exchangeSeatIndex = 0;  // 指定席位索引，0表示轮询
	// esunny v10 end

    int preLongPosition = 0;    // reset pnl 前long持仓
    int preShortPosition = 0;   // reset pnl 前short持仓

    int hold = 0; // 目标持仓
	//新增字段
	PriceSuggestorSimple _insPriceSuggestor{PriceSuggestorSimple::INS_SUGGESTOR_UNINITIALIZED};
	//新增字段end

	// 新增字段
	int faderBaseVolume = 20;
	double spreadCoeff = 1.0;
	// 新增字段end
	// 市场机会显示
	int volumeIncrement = 0;
	double creditMultiple = NAN;
	double pl = NAN;
	MarketData const* pLastMarketData = nullptr;

	double minSpread = NAN;
	double minCreditMultiple = NAN;
	double minPl = NAN;
	// 市场机会显示 end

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

    double makeVolumeBidOrderPrice = 0;
    int makeVolumeBidOrderVolume = 0;
    double makeVolumeAskOrderPrice = 0;
    int makeVolumeAskOrderVolume = 0;
};

static ccharpc TriggerEventName[] = { "None", "BaseMarketData", "MarketData", "RePricing", "OrderFeed", "Rfq", "TradeFeed", "Message", "Time", "CleanUp", "Manual", "MM", "RefHdg", "predict", "fairTradedMM", "DelFailHdg", "QtFailHdg", "QueueHdg", "RefDec", "secondConfirmationReverse", "secondConfirmation", "Reverse", "AskReverse", "BidReverse", "Hedge", "DeleteAll", "AggHdg", "ModHdg" };
enum class TriggerEvent
{
    None = 0,
    BaseMarketData = 1,
    MarketData = 2,
    RePricing = 3,
    OrderFeed = 4,
    Rfq = 5,
    TradeFeed = 6,
    Message = 7, // 因为配置修改导致的触发事件
    Time = 8, // 因为定时操作导致的触发事件
    CleanUp = 9, // 因为停策略、撤全部单导致的触发事件
    Manual = 10, // 手动单
    MM = 11, // 期货策略默认做市触发
    RefHdg = 12, // 期货策略主力对冲
    predict = 13, // 期货策略预测单
    fairTradedMM = 14, // 期货策略主力trade触发
    DelFailHdg = 15, // 期货策略撤单失败触发
    QtFailHdg = 16,
    QueueHdg = 17,
    RefDec = 18, // 主力探测
    secondConfirmationReverse = 19, // 主力探测二次确认（反向）
    secondConfirmation = 20, // 主力探测二次确认
    Reverse = 21, // 反手单
    AskReverse = 22,
    BidReverse = 23,
    Hedge = 24, // 
    DeleteAll = 25, // 撤所有单
    AggHdg = 26, // DominantHedgerStrategy aggressive mode
    ModHdg = 27, // DominantHedgerStrategy Moderate mode
    
    MaxTriggerEventNum,
};

struct IOrderListener;
struct Order : public OrderBase
{
    Order()
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        timeInit = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
    }
public:
    InstrumentIdType instrumentId{};
    Instrument* pInstrument = nullptr;
	LongShort longShort = LONG_SHORT_UNINITIALIZED;
	OpenClose openClose = OPEN_CLOSE_UNINITIALIZED;
	OrderType orderType = ORDER_TYPE_UNINITIALIZED;

	MatchCondition matchCondition = MATCH_CONDITION_UNINITIALIZED;
	int level = UNINITIALIZED_INT;
	int strategyId = UNINITIALIZED_INT;
    int strategyLocalId = -1;
	
	int portfolioId = UNINITIALIZED_INT;
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    IPlatformService* pPlatformService = nullptr;

	// 待删除
	PriceType basePrice = NAN;
	double volatility = NAN;
	PriceType orderTheoreticalPrice = NAN;
	double basis = NAN;
	// 待删除end
    
    // 表示两个order回报间的成交量
    VolumeType newVolumeTraded = 0;

    OrderMotive orderMotive = OrderMotive::Manual;
    std::optional<std::chrono::steady_clock::time_point> timeNew;
    IOrderListener* sender = nullptr;

	char errorMessage[CHAR_MEDIAN_SIZE] = { 0 };
    uint64_t userFieldInt = -1;
	char comments[CHAR_SMALL_SIZE] = { 0 };
    TradingError errId = TradingError::NONE;

    uint64_t    timeOfMarketDataAtSend = 0; // 报单依据的行情时间
    uint64_t    timeOfMarketDataAtDelete = 0; // 撤单依据的行情时间
    uint64_t    timeInit = 0;   // 报单创建时间
    uint64_t    timeDelInit = 0; // 撤单创建时间
    uint64_t    timeSendCall = 0;   // 调用发单时间
    uint64_t    timeSend = 0;   // 发单时间
    uint64_t    timeFeed = 0;   // 发单后收到的第一次回报时间
    uint64_t    timeDeleteCall = 0; // 第一次调用撤单时间
    uint64_t    timeDelete = 0; // 第一次撤单时间

    bool terminated() const
    {
        switch(orderStatus)
        {
            case INSERT_FAILED:
            case FILLED:
            case DELETED:
            case READY:
                return true;
            default:
                break;
        }
        return false;
    }

    uint64_t createCounterResponseTime = 0;
    uint64_t cancelCounterResponseTime = 0;
	PlatformId platformId = PLATFORM_UNINITIALIZED;

    uint64_t createTriggerTime = 0; // 触发时间, ns
    TriggerEvent createTriggerEvent = TriggerEvent::None;
    uint64_t cancelTriggerTime = 0; // 触发时间, ns
    TriggerEvent cancelTriggerEvent = TriggerEvent::None;

    uint64_t    ommBaseInstrumentMdTime = 0; // omm收到base合约行情的时间
    uint64_t    gatewayBaseInstrumentMdTime = 0; // 行情网关收到base合约行情的时间

	PriceType minBidSpread = NAN;
	PriceType minAskSpread = NAN;

    PriceType suggestedMidPrice = NAN;
};

enum class RejectReason
{
    GatewaySuccess,
    CounterSuccess,
    ExchangeSuccess,
    Error,
    BidError,
    AskError,
    TransientError,
};

struct CreateOrderRequest
{
    Order order;
};

struct CancelOrderRequest
{
    CancelOrderRequest()
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
    }
    CancelOrderRequest(Order const& order_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;

        internalId = order_.internalId;
        if (NULL != order_.pInstrument)
        {
            timeOfMarketDataAtDelete = order_.pInstrument->marketDataRecvOriginTime;
        }
        triggerTime = order_.cancelTriggerTime;
        triggerEvent = order_.cancelTriggerEvent;
    }
    CancelOrderRequest(const InternalOrderIdType& internalId_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
        internalId = internalId_; 
    }
    CancelOrderRequest(const InternalOrderIdType& internalId_, const uint64_t& triggerTime_, const TriggerEvent& triggerEvent_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
        internalId = internalId_; 
        triggerTime = triggerTime_;
        triggerEvent = triggerEvent_;
    }
    
    InternalOrderIdType internalId = UNINITIALIZED_INT;

    uint64_t    timeOfMarketDataAtDelete = 0;

    uint64_t triggerTime = 0; // 触发时间, ns
    TriggerEvent triggerEvent = TriggerEvent::None;
    uint64_t cancelTime = 0; // 撤单时间
    uint64_t ommBaseInstrumentMdTime = 0;
    uint64_t gatewayBaseInstrumentMdTime = 0;
};

enum class QuoteSideType
{
    Both,
    Bid,
    Ask,
};

struct QuoteSide : public OrderBase
{
    PriceType basePrice = NAN;
    OpenClose openClose;

    bool terminated() const
    {
        switch(orderStatus)
        {
            case INSERT_FAILED:
            case FILLED:
            case DELETED:
            case READY:
                return true;
            default:
                break;
        }
        return false;
    }
    bool onMarket() const
    {
        switch(orderStatus)
        {
            case EXCHANGE_ORDER:
                return true;
            default:
                break;
        }
        return false;
    }
    template<typename OStream>
    friend OStream &operator<<(OStream &os, const QuoteSide &quoteSide)
    {
        os << "["
            << "InternalId" << "=" << quoteSide.internalId << "|"
            << "openClose" << "=" << quoteSide.openClose << "|"
            << "volumeOriginalTotal" <<  "=" << quoteSide.volumeOriginalTotal << "|"
            << "volumeTraded" << "=" << quoteSide.volumeTraded << "|"
            << "volumeTotal" << "=" << quoteSide.volumeTotal << "|"
            << "price" << "=" << quoteSide.price << "|"
            << "orderStatus" <<  "=" << quoteSide.orderStatus
            << "]";
        return os;
    }
};

class IQuoteListener;
struct Quote
{
    enum class RejectReason
    {
        Success,
        Error,
        BidSideError,
        AskSideError,
        TransientError,
    };
public:
    Quote()
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        timeInit = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
    }
	InternalOrderIdType internalId = UNINITIALIZED_INT;

	char instrumentId[CHAR_SMALL_SIZE] = { 0 };
    Instrument* pInstrument = nullptr; // 指向合约信息的指针

    QuoteSide   bidSide;
    QuoteSide   askSide;
	char quoteRequestId[CHAR_SMALL_SIZE] = { -1 };

	int level = UNINITIALIZED_INT;
	int strategyId = UNINITIALIZED_INT;
    int strategyLocalId = -1;
	int portfolioId = UNINITIALIZED_INT;

	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    IPlatformService* pPlatformService = nullptr;

	// 待删除
	//double quoteTheoreticalPrice = NAN;
	//double volatility = NAN;
	//double basis = NAN;
	// 待删除 end

    IQuoteListener* sender = nullptr;
    //std::chrono::steady_clock::time_point createTriggerTime;
    std::chrono::steady_clock::time_point createSendTime;
    
    //std::chrono::steady_clock::time_point cancelTriggerTime;
    std::chrono::steady_clock::time_point cancelSendTime;
	char errorMessage[CHAR_MEDIAN_SIZE] = { 0 };

    uint64_t userFieldInt = -1;
    template<typename OStream>
    friend OStream &operator<<(OStream &os, const Quote &quoteFeed)
    {
        os << "Quote={"
            << "instrumentId" << "=" << quoteFeed.instrumentId << "|"
            << "bidSide" << "=" << quoteFeed.bidSide << "|"
            << "askSide" << "=" << quoteFeed.askSide << "|"
            << "InternalId" << "=" << quoteFeed.internalId << "|"
            << "quoteRequestId" << "=" << quoteFeed.quoteRequestId << "|"
            << "strategyID" << "=" << quoteFeed.strategyId << "|"
            << "strategyLocalID" << "=" << quoteFeed.strategyLocalId << "|"
            << "portfolioID" << "=" << quoteFeed.portfolioId << "|"
            << "errorMessage" << "=" << quoteFeed.errorMessage << "|"
            //<< "basePrice" << "=" << quoteFeed.basePrice << "|"
            //<< "volatility" << "=" << quoteFeed.volatility << "|"
            //<< "basis" << "=" << quoteFeed.basis << "|"
            << "level" << "=" << quoteFeed.level
            << "}";
        return os;
    }

    bool terminated() const
    {
        if (bidSide.terminated() && askSide.terminated())
        {
            return true;
        }
        else
        {
            return false;
        }
    }
    bool onMarket() const
    {
        if (bidSide.onMarket() || askSide.onMarket())
        {
            return true;
        }
        else
        {
            return false;
        }
    }
	int prevInternalId = -1;
	char comments[CHAR_SMALL_SIZE] = { 0 };
	OrderStatus quoteStatus = STATUS_UNINITIALIZED;
	OrderMotive orderMotive = OrderMotive::Manual;

	TradingError errId = TradingError::NONE;
    uint64_t    timeOfMarketDataAtSend = 0; // 报单依据的行情时间
    uint64_t    timeOfMarketDataAtDelete = 0; // 撤单依据的行情时间

    uint64_t    timeInit = 0;   // 报单创建时间
    uint64_t    timeDelInit = 0; // 撤单创建时间
    uint64_t    timeSendCall = 0;   // 调用发单时间
    uint64_t    timeSend = 0;   // 发单时间
    uint64_t    timeFeed = 0;   // 发单后收到的第一次回报时间
    uint64_t    timeDeleteCall = 0; // 第一次调用撤单时间
    uint64_t    timeDelete = 0; // 第一次撤单时间
	PlatformId platformId = PLATFORM_UNINITIALIZED;

    uint64_t createCounterResponseTime = 0;
    uint64_t cancelCounterResponseTime = 0;

    uint64_t createTriggerTime = 0; // 触发时间, ns
    TriggerEvent createTriggerEvent = TriggerEvent::None;
    uint64_t cancelTriggerTime = 0; // 触发时间, ns
    TriggerEvent cancelTriggerEvent = TriggerEvent::None;

	double basePrice = NAN;
	PriceType minBidSpread = NAN;
	PriceType minAskSpread = NAN;

    PriceType suggestedMidPrice = NAN;
    PriceType baseOffset = NAN;

    uint64_t    ommBaseInstrumentMdTime = 0; // omm收到base合约行情的时间
    uint64_t    gatewayBaseInstrumentMdTime = 0; // 行情网关收到base合约行情的时间
	double      quoteVolatility = NAN; // 发单时刻该合约报价的波动率
	double      theoreticalVolatility = NAN; // 发单时刻该合约报价的波动率

    PriceType dynamicBasePrice = NAN; // dynamic base价格
	double basePenalty = NAN;
	double delta = 0;
	double vega = 0;
};

struct CreateQuoteRequest
{
    Quote quote;
};

struct CreateQuoteResponse
{
    RejectReason rejectReason = RejectReason::GatewaySuccess;
    Quote quote;
};

struct CancelQuoteRequest
{
    CancelQuoteRequest()
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;
    }
    CancelQuoteRequest(Quote const& quote_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;

        internalId = quote_.internalId;
        if (NULL != quote_.pInstrument)
        {
            timeOfMarketDataAtDelete = quote_.pInstrument->marketDataRecvOriginTime;
        }
        triggerTime = quote_.cancelTriggerTime;
        triggerEvent = quote_.cancelTriggerEvent;
    }
    CancelQuoteRequest(const InternalOrderIdType& internalId_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;

        internalId = internalId_;
    }
    CancelQuoteRequest(const InternalOrderIdType& internalId_, const uint64_t& triggerTime_, const TriggerEvent& triggerEvent_)
    {
        timespec ts;
        ::clock_gettime(CLOCK_REALTIME, &ts);
        cancelTime = ts.tv_sec * SECOND_TO_NANOSECOND + ts.tv_nsec;

        internalId = internalId_;
        triggerTime = triggerTime_;
        triggerEvent = triggerEvent_;
    }

    InternalOrderIdType internalId = UNINITIALIZED_INT;
	
    uint64_t    timeOfMarketDataAtDelete = 0;

    uint64_t triggerTime = 0; // 触发时间, ns
    TriggerEvent triggerEvent = TriggerEvent::None;
    uint64_t cancelTime = 0; // 撤单时间

    uint64_t ommBaseInstrumentMdTime = 0;
    uint64_t gatewayBaseInstrumentMdTime = 0;
};

struct CancelQuoteResponse
{
    RejectReason rejectReason = RejectReason::GatewaySuccess;
    InstrumentIdType instrumentId{};
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    int strategyLocalId = -1;
    char errorMessage[CHAR_MEDIAN_SIZE]  = {0};
    std::chrono::steady_clock::time_point timestamp;
};

struct Trade
{
public:
	char instrumentId[CHAR_SMALL_SIZE] = { 0 };
	Instrument* pInstrument = nullptr;
	uint64_t tradeId = UNINITIALIZED_UINT64T;
    char exchangeTradeId[21] = {0};
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;

	LongShort longShort = LONG_SHORT_UNINITIALIZED;
	OpenClose openClose = OPEN_CLOSE_UNINITIALIZED;
	InternalOrderIdType internalId = UNINITIALIZED_INT;
	int strategyId = UNINITIALIZED_INT;
    int strategyLocalId = -1;

	int portfolioId = UNINITIALIZED_INT;
	int volumeTraded = UNINITIALIZED_INT;
	PriceType tradedPrice = NAN;
	uint64_t tradeTime = UNINITIALIZED_UINT64T;

	double delta = 0;
	double vega = 0;

	double basePriceQuote = NAN;
	double volatilityQuote = NAN;
	PriceType theoreticalPriceQuote = NAN;
	PriceType baseInsprice = NAN; // 发单时base ins行情的价格
	double basisQuote = NAN;

	double basePriceTrade = NAN;
	double volatilityTrade = NAN;
	PriceType theoreticalPriceTrade = NAN;
	PriceType penaltyTrade = NAN;
	double basisTrade = NAN;
	
	PlatformId platformId = PLATFORM_UNINITIALIZED;
	int isDeleted = 0;
    OrderMotive orderMotive = OrderMotive::Manual;
    TriggerEvent triggerEvent = TriggerEvent::None;
	PriceType minBidSpread = NAN;
	PriceType minAskSpread = NAN;
	char comments[CHAR_MEDIAN_SIZE] = {0};
};

struct InstrumentFilteringCondition
{
	PlatformId platformId = PLATFORM_UNINITIALIZED;
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	std::string underlyingId = "";
};
struct QuoteRequest
{
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	char instrumentId[CHAR_SMALL_SIZE] = { 0 };
	char quoteRequestId[CHAR_SMALL_SIZE] = { 0 };
	char exchangeTime[CHAR_SMALL_SIZE] = { 0 };
	bool responsedFlag{ false };
	char internalQuoteRequestId[CHAR_SMALL_SIZE] = { 0 };
    uint64_t receiveTime; // nanosecond
};

namespace std
{
    template<> struct hash<ExpiryDateType>
    {
        std::size_t operator()(ExpiryDateType const& expiryDate_) const noexcept
        {
            return expiryDate_.time_since_epoch().count();
        }
    };
}

struct OverdueFeed
{
    InstrumentIdType instrumentId{};
    InternalOrderIdType internalId = UNINITIALIZED_INT;
};

struct OrderFeed
{
    PriceType price = NAN;
    LongShort longShort = LONG_SHORT_UNINITIALIZED;
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    OrderStatus orderStatus = STATUS_UNINITIALIZED;
    VolumeType volumeTraded = UNINITIALIZED_INT;
    VolumeType volumeTotal = UNINITIALIZED_INT;
    char errorMessage[CHAR_MEDIAN_SIZE] = {0};
	uint64_t userFieldInt = -1;
	uint64_t recvTime = 0;
	TradingError errId = TradingError::NONE;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const OrderFeed &orderFeed)
    {
        os << "OrderFeed={"
            << "orderStatus" << "=" << orderFeed.orderStatus << "|"
            << "price" << "=" << orderFeed.price << "|"
            << "volumeTotal" << "=" << orderFeed.volumeTotal << "|"
            << "volumeTraded" << "=" << orderFeed.volumeTraded << "|"
            << "internalId" << "=" << orderFeed.internalId << "|"
            << "longShort" << "=" << orderFeed.longShort << "|"
            << "errorMessage" << "=" << orderFeed.errorMessage
            << "}";
        return os;
    }
};

struct TradeFeed
{
	InstrumentIdType instrumentId{};
    char exchangeTradeId[21] = {0};
	uint64_t tradeId = UNINITIALIZED_UINT64T;

    LongShort longShort = LONG_SHORT_UNINITIALIZED;
	OpenClose openClose = OPEN_CLOSE_UNINITIALIZED;
    int internalId = UNINITIALIZED_INT;
    VolumeType volume = UNINITIALIZED_INT;
    PriceType price = 0;
    uint64_t recvTime = 0;
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	uint64_t tradeTime = UNINITIALIZED_UINT64T;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const TradeFeed &tradeFeed)
    {
        os << "TradeFeed={"
            << "tradeId" << "=" << tradeFeed.tradeId << "|"
            << "internalId" << "=" << tradeFeed.internalId << "|"
            << "longShort" << "=" << tradeFeed.longShort << "|"
            << "openClose" << "=" << tradeFeed.openClose << "|"
            << "tradeTime" << "=" << tradeFeed.tradeTime << "|"
            << "realPrice" << "=" << tradeFeed.price << "|"
            << "volume" << "=" << tradeFeed.volume
            << "}";
        return os;
    }
};

struct QuoteFeed
{
    struct QuoteFeedSide
    {
        InternalOrderIdType internalId = UNINITIALIZED_INT;
        PriceType price = NAN; // 真实价格
        VolumeType volumeTotal = 0;
        VolumeType volumeTraded = 0;
        OrderStatus orderStatus = STATUS_UNINITIALIZED;

        template<typename OStream>
            friend OStream &operator<<(OStream &os, const QuoteFeedSide &quoteSide)
            {
                os << "["
                    << "internalId" << "=" << quoteSide.internalId << "|"
                    << "volumeTraded" << "=" << quoteSide.volumeTraded << "|"
                    << "volumeTotal" << "=" << quoteSide.volumeTotal << "|"
                    << "price" << "=" << quoteSide.price << "|"
                    << "orderStatus" <<  "=" << quoteSide.orderStatus
                    << "]";
                return os;
            }
    };
    InternalOrderIdType internalId = UNINITIALIZED_INT;
	InstrumentIdType instrumentId{};
    QuoteFeedSide bidSide;
    QuoteFeedSide askSide;
    char errorMessage[CHAR_MEDIAN_SIZE]     = {0};
	uint64_t userFieldInt = -1;
    uint64_t    recvTime = 0;
	TradingError errId = TradingError::NONE;
    template<typename OStream>
    friend OStream &operator<<(OStream &os, const QuoteFeed &quoteFeed)
    {
        os << "QuoteFeed={"
            << "bidSide" << "=" << quoteFeed.bidSide << "|"
            << "askSide" << "=" << quoteFeed.askSide << "|"
            << "internalId" << "=" << quoteFeed.internalId << "|"
            << "errorMessage" << "=" << quoteFeed.errorMessage << "|"
            << "}";
        return os;
    }
};

struct ExecBase
{
public:
	ExecResult execResult = EXEC_UNKNOWN;
	ExecStatus execStatus = STATUS_UNINITIALIZED;
	char instrumentId[CHAR_SMALL_SIZE] = { 0 };
	int volume = UNINITIALIZED_INT;
	int internalExecId = UNINITIALIZED_INT;
	ExecIdType execId{};
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	PlatformId platformId = PLATFORM_UNINITIALIZED;
	uint64_t lastUpdateTime = UNINITIALIZED_UINT64T;
	char errorMessage[CHAR_MEDIAN_SIZE] = { 0 };
	ExecAction execType = EXEC_ACTION_UNINITIALIZED;
	OpenClose openClose = OPEN_CLOSE_UNINITIALIZED;
};

struct Exec : public ExecBase
{
    Instrument* pInstrument = NULL;
	InternalOrderIdType internalId = UNINITIALIZED_INT;
};

struct ExecFeed
{
	InternalOrderIdType internalId = UNINITIALIZED_INT;
	ExecResult execResult = EXEC_UNKNOWN;
	ExecStatus execStatus = STATUS_UNINITIALIZED;
	int volume = UNINITIALIZED_INT;
	char errorMessage[CHAR_MEDIAN_SIZE] = { 0 };
	ExecIdType execId{};
	uint64_t lastUpdateTime = UNINITIALIZED_UINT64T;
	ExecAction execType = EXEC_ACTION_UNINITIALIZED;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const ExecFeed& exec_)
    {
        os << "ExecFeed={"
            << "execStatus" << "=" << exec_.execStatus << "|"
            << "execResult" << "=" << exec_.execResult << "|" 
            << "volume" << "=" << exec_.volume << "|"
            << "execType" << "=" << EXEC_ACTION_NAMES[exec_.execType] << "|"
            << "internalId" << "=" << exec_.internalId << "|"
            << "execId" << "=" << exec_.execId << "|"
            << "errorMessage" << "=" << exec_.errorMessage
            << "}";
        return os;
    }
};

using OrderQuoteExec = std::variant<Order, Quote, Exec>;

struct CancelExecRequest
{
	int64_t internalId;
};

struct CancelAllRequest {
	void* sender = NULL;
};

struct QueryActiveOrdersRequest {
	void* sender = NULL;
};

struct QueryInstrumentsRequest {
	void* sender = NULL;
};

struct QueryPositionsRequest {
	void* sender = NULL;
};

struct QueryInstrumentsStatusRequest {
	void* sender = NULL;
};

enum Type : unsigned char {
	HEARTBEAT = 0,
	ORDERRESPONSE = 1,
	CREATEORDER = 2,
	CANCELORDER = 3,
	TRADE = 4,
	QUOTERESPONSE = 5,
	CREATEQUOTE = 6,
	CANCELQUOTE = 7,
	EXECRESPONSE = 8,
	CREATEEXEC = 9,
	CANCELEXEC = 10,
	QUERYACTIVEORDERSREQ = 11,
	CANCELALLORDERS = 12,
	QUERYINSTRUMENTS = 13,
	INSTRUMENTSRESPONSE = 14,
	QUERYPOSITIONS = 15,
	POSITIONSRESPONSE = 16,
	TRADINGSTATUS = 17,
	INSTRUMENTSRESPONSEEND = 18,    // 标记instrument response end
	POSITIONSRESPONSEEND = 19, // 标记position response end
	INSTRUMENTSTATUSREQ = 20, // 请求CTP合约状态信息
	INSTRUMENTSTATUSRES = 21, // 回复CTP合约状态信息
	EXCHANGETIMEOFFSETRES = 22, // 回复查询交易所时间偏差
};

// CTP合约状态信息
struct InstrumentStatusRes {
	char underlyingId[CHAR_SMALL_SIZE] = { 0 };    // 合约标的
	InstrumentTradingStatus tradingStatus = InstrumentTradingStatus::Unknown;   // 合约状态
};

// 交易所本地时间差信息
struct ExchangeTimeOffsetRes {
	std::chrono::seconds offsetCFFEX;
	std::chrono::seconds offsetDCE;
	std::chrono::seconds offsetCZCE;
	std::chrono::seconds offsetSHFE;
	std::chrono::seconds offsetSSE;
	std::chrono::seconds offsetSZSE;
	std::chrono::seconds offsetINE;
	std::chrono::seconds offsetGFEX;
};

template<typename T>
struct DataTypeTraits;

template<>
struct DataTypeTraits<Order> {
	static const char type_ = ORDERRESPONSE;
};

template<>
struct DataTypeTraits<Trade> {
	static const char type_ = QUOTERESPONSE;
};

template<>
struct DataTypeTraits<Quote> {
	static const char type_ = TRADE;
};

template<>
struct DataTypeTraits<CancelQuoteRequest> {
	static const char type_ = CANCELQUOTE;
};

// InfluxdbQuote, InfluxdbOrder, InfluxdbTrade结构体中字段的修改必须和persist client中的定义对齐
struct InfluxdbQuote : public Quote
{
    InfluxdbQuote() {}
    char        influxdb_note[CHAR_MEDIAN_SIZE] = {0}; // 记录入库备注信息
    uint64_t    influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};
struct InfluxdbQuoteFeed : public QuoteFeed
{
    InfluxdbQuoteFeed() {}
    char        influxdb_note[CHAR_MEDIAN_SIZE] = {0}; // 记录入库备注信息
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};

struct InfluxdbOrder : public Order
{
    InfluxdbOrder() {}
    char        influxdb_note[CHAR_MEDIAN_SIZE] = {0}; // 记录入库备注信息
    uint64_t    influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};

struct InfluxdbOrderFeed : public OrderFeed
{
    InfluxdbOrderFeed() {}
    char        influxdb_note[CHAR_MEDIAN_SIZE] = {0}; // 记录入库备注信息
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};

struct InfluxdbTrade : public Trade
{
    InfluxdbTrade() {}
    char        influxdb_note[CHAR_MEDIAN_SIZE] = {0}; // 记录入库备注信息
    uint64_t    influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};

struct InfluxdbRisk : public Risk {
    InfluxdbRisk() {}
    char influxdb_note[CHAR_MEDIAN_SIZE] = { 0 }; // 记录入库备注信息
    uint64_t influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
    bool        bInsertInfluxdb = false;    // 是否存入influxdb
};

struct AccountField
{
    ///交易所保证金
    double exchangeMargin = 0;
    // 冻结保证金
    double frozenMargin = 0;
    ///手续费
    double commission = 0;
    ///可用资金
    double available = 0;
    ///平仓盈亏
    double closeProfit = 0;
    ///持仓盈亏
    double positionProfit = 0;
    uint64_t updateTime = 0; // 资金更新时间, ns
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    double preEquity = 0; // 昨权益
    bool operator!=(const AccountField& rhs)
    {
        return ((exchangeMargin != rhs.exchangeMargin) || (commission != rhs.commission) || (available != rhs.available) || (closeProfit != rhs.closeProfit) || (positionProfit != rhs.positionProfit))
            // update interval time > 10s
            && (updateTime <= rhs.updateTime - 10000000000);
    }
};

struct CurveParameters
{
	char futureInstrumentId[CHAR_SMALL_SIZE] = { 0 };
	char baseInstrumentId[CHAR_SMALL_SIZE] = { 0 };
    uint64_t baseMarketDataTime = 0; // 收到的dynamic base行情时间
    PriceType dynamicBasePrice = NAN; // dynamic base价格
    PriceType baseOffset = NAN; 
	PriceType forwardPrice = NAN; // 对应计算moneyless log（F/K）的F价格
    uint64_t fitTime = 0; // 曲线拟合时间 
    double timeToExpiry = NAN; // 当前用于计算隐含波动率年化时间 
    double bestAtmvol = NAN; // 当前拟合参数结果
    double bestSkew = NAN; // 当前拟合参数结果
    double bestConvex = NAN; // 当前拟合参数结果
    double bestCslope = NAN; // 当前拟合参数结果
    double bestPslope = NAN; // 当前拟合参数结果
    double curAtmvol = NAN; // 当前报价参数结果
    double curSkew = NAN; // 当前报价参数结果
    double curConvex = NAN; // 当前报价参数结果
    double curCslope = NAN; // 当前报价参数结果
    double curPslope = NAN; //当前报价参数结果
};

struct AbnormalInfo
{
    std::string instrumentId;
    uint64_t time = 0;
    int level = -1;
    std::string abnormalInfo;
};

struct LogDataBase
{
    char        log_note[CHAR_LARGE_SIZE] = {0};
    uint64_t    log_time = 0;
    uint32_t    lineNum = 0;
	int         level = OMM_ALL_LOG_LEVEL;
	std::string logger_name{""};
};

using MulKeyValueType = std::variant<
        int,
        int64_t,
        uint32_t,
        uint64_t,
        long long,
        float,
        std::string,
        double
        >;
struct MulKeyValueItem
{
    std::string key;
    MulKeyValueType value;
};

template<class type>
class LogVec : public std::vector<type>
{
public:
    LogVec& add(const type &A)
    {
        this->emplace_back(A);
        return *this;
    }
};

using LogVecType = LogVec<MulKeyValueItem>;

struct MulKeyValue : public LogDataBase
{
    LogVec<MulKeyValueItem> mulKeyValue;
};

template<class T>
struct LogKeyValue : public LogDataBase
{
    T value; 
};

struct LogMarketData : public LogDataBase
{
	MarketData market_data;
};

struct LogString : public LogDataBase
{
	std::string str;
};

struct LogOrder : public LogDataBase
{
	Order order;
};

struct LogRisk : public LogDataBase
{
	Risk risk;
};

struct LogQuote : public LogDataBase
{
	Quote quote;
};

struct LogTrade : public LogDataBase
{
	Trade trade;
};
