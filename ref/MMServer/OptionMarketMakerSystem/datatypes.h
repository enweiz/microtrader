#pragma once
#include <stdint.h>
#include <string>
#include <iostream>
#include <atomic>
#include <map>
#include <unordered_map>
#include <set>
#include <cstdint>
#include <array>
#include <limits>
#include <chrono>
#include <optional>
#include <variant>
#include "date.h"
#include <string.h>
#include "log4cplus/logger.h"
//#include "Package.h"

#define LEVEL_SIZE MAX_LEVEL * sizeof(int)
// 以下SIZE保证整除16
#define CHAR_SMALL_SIZE 32
#define CHAR_MEDIAN_SIZE 128
#define CHAR_LARGE_SIZE 1024

#define STRCPY strcpy
#define STRNCPY strncpy
#define SPRINTF sprintf
#define DLLHANDLE void*

// 下单层数，最大9
#define MAX_LEVEL 3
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

#define STOP_IF_POSITION_MISMATCH false 
static const int MAX_EXPIRY_NUM = 1 << 10;                   // 1024个期限应该足够
static const int MAX_INSTRUMENT_NUM = 1 << 14;                   // 1024个合约应该足够
static const int MAX_MESSAGE_LISTENER_NUM = 1 << 8;              // 消息订阅者数量
//static const int ExchangeId::MAX_EXCHANGE_NUM = 1 << 4;                      // 16个交易所应该足够
//static const int MAX_PLATFORM_NUM = 1 << 4;                      // 16个柜台应该足够
static const int MAXIMUM_PORTFOLIO_NUM = 1 << 10;                 // 64个持仓组合应该足够
static const int MAX_STRATEGY_NUM = 1 << 10;                      // 1024个策略
static const int MAX_QUEUE_LENGTH = 1 << 17;                     // 生产者消费者模型的队列默认长度128KB
const int MAX_SENDORDER_THREAD_FOR_ROOTNET = 20;
const int MAX_SENDORDER_THREAD_FOR_FTDC = 20;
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
static const unsigned int DOUBLE_MULTIPLIER = 10000;
static const unsigned int SECONDS_PER_DAY = 24 * 3600;
static const unsigned int SSE_SECONDS_PER_TRADE_DAY = 5 * 3600 + 1800;
static const unsigned int FIT_IMPLIED_SPOT_MAX_ITERATION = 500;
static const unsigned int UNINITIALIZED_UINT = std::numeric_limits<unsigned int>::max();
static const unsigned int DEFAULT_VOLATILITY = (unsigned int)(.1 * DOUBLE_MULTIPLIER + 0.5);
static const uint64_t UNINITIALIZED_UINT64T = std::numeric_limits<uint64_t>::max();
static const int UNINITIALIZED_INT = std::numeric_limits<int>::min();
static const double LN_ATM_UP_RANGE = 0.048790164; // ln(1+5%)
static const double LN_ATM_DN_RANGE = -0.051293294; // ln(1-5%)
static const double TIMEOUT_THRESHOLD = 5000.0; // 毫秒
static const double UNINITIALIZED_DOUBLE = std::numeric_limits<float>::lowest();
static const double EPSILON_FOR_ITERATION_CONVERGENCE = 1.0e-5;
static const double EPSILON_FOR_COMPUTATION_ACCURACY = 1.0e-8;
static const double EPSILON_FOR_EQUALITY_COMPARISON = 1.0e-6;
static const int TESTING_SNAPSHOT_CYCLE = 50;
static const int MAX_YIELD_CURVES_POINTS_NUM = 1 << 7;			//每条收益率曲线128个点
static const int MAX_YIELD_CURVES_NUM = 1 << 7;					//128条收益率曲线
static const double DEFAULT_RATE = 0.03;						//默认无风险收益率3%
static const int RISK_MATRIX_S_SIZE = 11;							//风险矩阵21x11维
static const int RISK_MATRIX_VOL_SIZE = 21;							//风险矩阵21x11维

// *****以下最终状态（已成、已撤、部撤）可以直接更新Instrument，因为
// *****    1、新的定单不可能在最终状态前发出，故之后返回的中间状态均属于同一笔委托
// *****    2、即使此最终状态先于某中间状态返回，依然是以此最终状态为准，中间状态忽略
// ***********************************************************************************************
// 以上直接更新的逻辑在一个情形下是不对的，首先由于一笔单子的委托回报回来时可能不只一个回报的状态
// 是已成，故当第一个已成回报被处理后，主循环即可下单（此时状态为PendingAdd），这样当第二个已成回
// 来时将PendingAdd覆盖了回去，导致主循环又可继续下单，故逻辑上应该对orderId进行判断
//
// 需要注意的是由于置状态为PendingAdd后，到得到根网下单的orderId还有一段时间，而此时成交回报回来
// 如果比较orderId一样会出错，故这里的解决办法是将PendingAdd后，将orderId置为-1，这样前一笔单的第二
// 个已成回报回来时将找不到原委托（无论是通过orderId还是InternalOrderId），就不会覆盖PendingAdd；
// 而这笔当前单后续的回报（已报，成交等）回来时，对于FTDC可以根据InternalOrderId找到原委托，由于
// 回报中的OrderId会大于-1，故会进行覆盖；另一方面，对于根网将找不到原委托，但由于这些委托回报的
// orderId会大于-1，所以不会被丢弃而是会不断重插队列直到被处理或丢弃，这里如果根网后续下单成功，
// orderId将被下单线程修改为正确的值，而此时对于之前不断重插的委托回报，属于前一笔单的将被丢弃，
// 属于当前单子的会被处理。
//
// 最后，对于下单失败的情况，FTDC和根网都会插入一个orderId=-2的INSERT_FAIL
// 的回报，这样通过orderId是找不到原委托了，但通过internalOrderId可以，注意这里根网也可以通过
// internalOrderId找到是因为下单失败是在下单线程中知道，那里internalOrderId是可以得到的；另外，
// 这里orderId=-2的原因是因为如果对下单失败使用-1的话会导致在多层下单后，每层的orderId都为-1，
// 而此时当某层下单失败后，INSERT_FAIL回报里的-1会和每一层都对上，找到的“原委托”自然就不对了，后续
// 更新状态就会出错，所以这里必须让INSERT_FAIL中的OrderId != -1。这样，当下单失败后，找到了原委托，
// 直接将status改回Ready，重新下单，此时虽然instrument中的OrderId仍然是-1，但就不会有错误，因为
// 这里下单会一直继续直到成功，而前一笔或当前单的委托回报会被一直重插直到被处理或丢弃，也即重复
// 上一段描述的过程。
// ***********************************************************************************************
static const int SPECIAL_ORDER_ID_FOR_STATUS_AFTER_PENDING_ADD = -1;
static const int SPECIAL_ORDER_ID_FOR_STATUS_AFTER_INSERT_FAILED = -2;

typedef void const* vcp;
typedef void* vp;
typedef const char* const ccharpc;
typedef char * const charpc;
typedef char InstrumentNameType[CHAR_SMALL_SIZE];
typedef char ParameterCString[CHAR_SMALL_SIZE];
using PriceType = int;
using VolumeType = int;
using MoneyType = double;
using InternalIdType = int;
using OrderIdType = char[32];
using QuoteIdType = OrderIdType;
using ExecIdType = OrderIdType;
using InstrumentIdType = char[CHAR_SMALL_SIZE];
using ExpiryDateType = date::sys_days;

struct Instrument;
struct Risk;
struct Portfolio;
class IPlatformService;
class VolatilityCurveBase;
class OrderService;
class IInstrumentConsolidator;
struct Order;
struct Trade;

inline log4cplus::Logger logger, performanceLogger, jniLogger, optionPricingLogger, errorOrdersAndTradesLogger;

// Strategy函数原型
typedef void(*RunStrategy)(std::vector<Instrument*> const& instruments_, int strategyId_, int portfolioId_, const log4cplus::tstring &loggerName_, 
        std::atomic<uint64_t> & orderIdGenerator_, std::unordered_map<int, Risk> & riskMap_, 
        std::map<int, Order> & orderFeeds_, std::map<int, std::vector<Trade>> & newTrades_, 
        OrderService & orderService_, std::map<std::string, int> const& parameters_);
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

static ccharpc CURVE_TYPE_IDS[] = { "CURVE_TYPE_UNINITIALIZED", "CURVE_TYPE_UNKNOWN", "CURVE_TYPE_WING_CURVE", "CURVE_TYPE_CUBIC_SPLINE", "CURVE_TYPE_LOCAL_LINEAR", "CURVE_TYPE_COMBINE_MA", "MARKET_IMPLIED", "WEIGHTED_AVERAGE", "VC_FITTED_WING", "ENHANCED_WING_CURVE_VC", "ENHANCED_WING_CURVE_VCSC", "RestrainedMarketImplied"};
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
    PreStart,
    Auction,
    OpenAuction,
    Trading,
    MidBreak,
    CloseAuction,
    Close,
    SupervisedStop,
    Halt,
    Unknown,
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
    "NO_STRATEGY", "NO_PORTFOLIO", "NO_PRICE_SUGGESTOR","PLATFORM_NOT_AVAILABLE", "NO_ERROR", "QUOTE_CALL_AUTCION", "QUOTE_NOT_AVAILABLE", "CURVE_NOT_FITTED", "QUOTE_ERROR", "ORDER_FEED_SANITY_CHECK_FAILED", "INTERNAL_ORDER_ID_MISMATCH", "ORDER_NOT_IN_ORDER_MAP", "ORDER_MAP_INCONSISTENT_WITH_INSTRUMENT", "NO_BASE_INSTRUMENT", "MARKET_CLOSED", "INVALID_PRICE"};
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
};

// 此类型值会作为数组（非PLATFORM_IDS）下标使用
static ccharpc PLATFORM_IDS[] = { "PLATFORM_UNINITIALIZED", "UNKNOWN_GATEWAY", "ROOTNET", "FTDC", "HUNDSUN", "ESUNNY", "HUNDSUN_O32" };
enum PlatformId : unsigned char
{
    PLATFORM_UNINITIALIZED,
    UNKNOWN_PLATFORM,
    ROOTNET,
    FTDC,
    HUNDSUN,
	ESUNNY,
	HUNDSUN_O32,
    MAX_PLATFORM_NUM,
};

// 未区分同交易所下期权与期货/现货
// 此类型值会作为数组（非EXCHANGE_IDS）下标使用
static ccharpc EXCHANGE_IDS[] = { "EXCHANGE_UNINITIALIZED", "UNKNOWN", "SSE", "SZSE", "CFFEX", "SHFE", "DCE", "CZCE", "INE" };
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

static ccharpc STRATEGY_TYPE_IDS[] = {"UNINITIALZIED", "DUMMY_STRATEGY", "AUTO_TRADING_WITH_STOP_LOSS", "PAIR_STRATEGY", "BUTTERFLY_STRATEGY", "BOX_STRATEGY", "QUOTE_RESPONSE_STRATEGY"};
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

// 客户端通过MQ调用服务器的函数后，
// 服务器端将调用结果传回给客户端时指定的调用请求
enum GreeksType : unsigned char
{
    DELTA,
    GAMMA,
    THETA,
    VEGA,
    RHO,
    SLOPE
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
    OPTION_EXERCISE,                         // 0
    PNL_RESET,                               // 1
    RUN_SCENARIO,                            // 2
    QUERY_ALL_ORDERS,                        // 3
    MANUAL_DELETE_ORDER,                     // 4
    ADD_STRATEGY,                            // 5
    UPDATE_STRATEGY,                         // 6
    DELETE_STRATEGY,                         // 7
    QUERY_ALL_STRATEGIES,                    // 8
    APPLY_STRATEGY,                          // 9
    LOAD_STRATEGY,                           // 10
    UNLOAD_STRATEGY,                         // 11
    START_STRATEGY,                          // 12
    STOP_STRATEGY,                           // 13
    QUERY_TRADES,                            // 14
    MANUAL_INSERT_TRADES,                    // 15
    MANUAL_UPDATE_TRADES,                    // 16
    QUIT,                                    // 17
    PUBLISH_TRADE,                           // 18
    PUBLISH_ORDER,                           // 19
    PUBLISH_INSTRUMENT,                      // 20
    PUBLISH_CURVE,                           // 21
    PUBLISH_RISK,                            // 22
    PUBLISH_STRATEGY,                        // 23
    QUERY_ALL_INSTRUMENTS,                   // 24
    DOWNLOAD_INSTRUMENT_BY_CONDITION,        // 25
    DOWNLOAD_ALL_INSTRUMENTS,                // 26
    ASYNC_UPDATE_INSTRUMENT,                 // 27
    SYNC_UPDATE_INSTRUMENT,                  // 28
    DELETE_INSTRUMENT_BY_CONDITION,          // 29
    DELETE_ALL_INSTRUMENTS,                  // 30
    CLEANUP_EXPIRED_INSTRUMENTS,             // 31
    QUERY_ALL_PORTFOLIOS,                    // 32
    UPDATE_PORTFOLIO,                        // 33
    ADD_PORTFOLIO,                           // 34
    QUERY_ALL_RISKS,                         // 35
    UPDATE_RISK,                             // 36
    ADD_VOLATILITY_CURVE,                    // 37
    QUERY_ALL_VOLATILITY_CURVES,             // 38
    UPDATE_VOLATILITY_CURVE,                 // 39
    APPLY_VOLATILITY_CURVE,                  // 40
    CLIENT_LOGIN,                            // 41
    QUERY_ALL_EXCHANGE_AND_UNDERLYINGS,      // 42
    PUBLISH_PORTFOLIO,                       // 43
    PUBLISH_NEW_INSTRUMENT,                  // 44
    PUBLISH_DELETE_INSTRUMENT,               // 45
    MANUAL_SEND_ORDER,                       // 46
	PUBLISH_YIELD_CURVE,					 // 47
	QUERY_ALL_YIELDCURVES,					 // 48
	ADD_YIELDCURVE,							 // 49
	UPDATE_YIELDCURVE,						 // 50
	CHANGE_NAME_YIELDCURVE,					 // 51
    CLIENT_HEARTBEAT,                        // 52
    SERVER_HEARTBEAT,                        // 53
    CLIENT_LOGOUT,                           // 54
	EMERGENCY_STOP,
	QUERY_RISK_CONTROL_PARAMETERS,
	UPDATE_RISK_CONTROL_PARAMETERS,
	PUBLISH_RISK_CONTROL_PARAMETERS,
	PUBLISH_NOTIFICATION_MESSAGE,
	QUERY_ALL_NOTIFICATION_MESSAGE,
	ADD_INSTRUMENT,
    UNAPPLY_STRATEGY,
    PUBLISH_DELETE_COUNT,
    QUERY_ALL_DELETE_COUNTS,
    QUERY_ALL_EXCHANGE_TIMES,
    QUERY_ALL_QUOTE_REQUESTS,
    PUBLISH_QUOTE_REQUEST,

	SERVER_LOGOUT_NOTICE,

	UPDATE_POSITION,
	RESET_PNL,

	PUBLISH_NEW_EXPIRY,
	PUBLISH_EXPIRY,
	ASYNC_UPDATE_EXPIRY,

	QUERY_ALL_EXECS,
	MANUAL_SEND_EXEC,
	MANUAL_DELETE_EXEC,
	PUBLISH_EXEC,

	QUERY_RISK_MATRIX,
	PUBLISH_RISK_MATRIX,
	QUERY_RISK_MATRIX_DETAIL,
	PUBLISH_RISK_MATRIX_DETAIL,

	ADJUST_PORTFOLIO,
    MANUAL_SEND_QUOTE,
    MANUAL_DELETE_QUOTE,
    QUERY_ALL_MANUAL_QUOTES,
    PUBLISH_MANUAL_QUOTE,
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
};

enum OrderReturnType : unsigned char
{
    //委托确认成功
    RETURN_TYPE_CONFIRM = 0,
    //委托确认非法
    RETURN_TYPE_CONFIRM_INVALID = 1,
    //成交
    RETURN_TYPE_KNOCK = 2,
    //交易所撤单成功
    RETURN_TYPE_WITHDRAW_EXCHANGE = 3,
    //根网系统内部撤单成功
    RETURN_TYPE_WITHDRAW_INTERNAL = 4,
    //交易所撤单非法
    RETURN_TYPE_WITHDRAW_REJECT = 5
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
	CLOSE_SELF, //只平自身持仓,用于豆粕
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
    DownloadInstrumentsFailure
};

enum class OrderActionStatus : unsigned char
{
    READY,
    PENDING_ADD,
    ADDED,
    PENDING_DELETE,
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
    ERROR_STATUS,              // 10
    STATUS_UNINITIALIZED,      // 11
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
    std::string portfolioName   = "";
    int portfolioId        = UNINITIALIZED_INT;
};

template<class T>
class CopyableAtomic : public std::atomic<T>
{
public:
    CopyableAtomic() = default;

    constexpr CopyableAtomic(T desired) : 
        std::atomic<T>(desired) 
    {}

    constexpr CopyableAtomic(const CopyableAtomic<T>& other) :
        CopyableAtomic(other.load(std::memory_order_relaxed))
    {}

    CopyableAtomic& operator=(const CopyableAtomic<T>& other) {
        this->store(other.load(std::memory_order_release), std::memory_order_acquire);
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
    int                    portfolioId                   = UNINITIALIZED_INT;
    char                   instrumentId[CHAR_SMALL_SIZE] = {0};
    ExchangeId             exchangeId                    = EXCHANGE_UNINITIALIZED;
    CopyableAtomic<double>        skewCashDelta                 = 0;
    CopyableAtomic<double>        skewCashGamma                 = 0;
    CopyableAtomic<double>        vega                          = 0;
    CopyableAtomic<double>        theta                         = 0;
    CopyableAtomic<double>        slope                         = 0;
    CopyableAtomic<int64_t>               updateTime                    = 0;
    CopyableAtomic<int>  longPosition                  = 0;
    CopyableAtomic<int>  shortPosition                 = 0;
    CopyableAtomic<double>        marketPositionPnL             = 0;
    CopyableAtomic<double>        marketTradingPnL              = 0;
    CopyableAtomic<double>        theoreticalPositionPnL        = 0;
    CopyableAtomic<double>        theoreticalTradingPnL         = 0;
	CopyableAtomic<double>        theoreticalBeforeResetPositionPnL   = 0;
    CopyableAtomic<double>        theoreticalAfterResetTradingPnL    = 0;
    CopyableAtomic<double>        theoreticalVolatility         = 0;
    CopyableAtomic<double>        marketPrice                   = 0;
    CopyableAtomic<double>        theoreticalPrice              = 0;
    CopyableAtomic<double>        theoreticalBasePrice          = 0;
    CopyableAtomic<double>        averageBuyPrice               = 0;
    CopyableAtomic<double>        averageSellPrice              = 0;
    CopyableAtomic<int>           intradayLongPosition          = 0;
    CopyableAtomic<int>           intradayShortPosition         = 0;
    char                   resetTime[CHAR_SMALL_SIZE]    = {0};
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
};

struct MarketDataInformation
{
    CopyableAtomic<int64_t> bid1PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> ask1PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> bid2PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> ask2PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> bid3PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> ask3PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> bid4PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> ask4PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> bid5PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> ask5PriceOnMarket{0};                                         // TODO 5档
    CopyableAtomic<int64_t> bid1VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> ask1VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> bid2VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> ask2VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> bid3VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> ask3VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> bid4VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> ask4VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> bid5VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> ask5VolumeOnMarket{0};                                        // TODO 5档
    CopyableAtomic<int64_t> lastPriceOnMarket{0};                                         // 最新成交价
    CopyableAtomic<int64_t> upperLimit{0};                                                // 涨停价
    CopyableAtomic<int64_t> lowerLimit{0};                                                // 跌停价
    CopyableAtomic<int64_t> marketVolume{0};                                              // 市场成交量
    CopyableAtomic<int64_t> marketTurnover{0};                                            // 市场成交额
    CopyableAtomic<InstrumentTradingStatus> tradingStatus{InstrumentTradingStatus::Unknown}; // TradingStatus
};

struct TradingInformation
{
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidOrderPrice{REPEAT(MAX_LEVEL, 0)};    // 报单自买价
    std::array<CopyableAtomic<int>, MAX_LEVEL> askOrderPrice{REPEAT(MAX_LEVEL, 0)};    // 报单自卖价
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidVolume{REPEAT(MAX_LEVEL, 0)};    // 当前报单剩余未成交自买量
    std::array<CopyableAtomic<int>, MAX_LEVEL> askVolume{REPEAT(MAX_LEVEL, 0)};    // 当前报单剩余未成交自卖量
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidMinVolume{REPEAT(MAX_LEVEL, 0)};    // 报单最小未自成交量（低于该量需requote）
    std::array<CopyableAtomic<int>, MAX_LEVEL> askMinVolume{REPEAT(MAX_LEVEL, 0)};    // 报单最小未自成交量
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidQuantity{REPEAT(MAX_LEVEL, 0)};    // 报单原始自买量
    std::array<CopyableAtomic<int>, MAX_LEVEL> askQuantity{REPEAT(MAX_LEVEL, 0)};    // 报单原始自卖量
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTraded{{REPEAT(MAX_LEVEL, 0)}};    // 当前连续买成交量
    std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTraded{{REPEAT(MAX_LEVEL, 0)}};    // 当前连续卖成交量
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradesAllowed{{REPEAT(MAX_LEVEL, 0)}};    // 当前连续买成交量
    std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradesAllowed{{REPEAT(MAX_LEVEL, 0)}};    // 当前连续卖成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradedToClear{ {REPEAT(MAX_LEVEL, 0)} };    // 可自动清成交当前连续买成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradedToClear{ {REPEAT(MAX_LEVEL, 0)} };    // 可自动清成交当前连续卖成交量
	std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradesAutoClearAllowed{ {REPEAT(MAX_LEVEL, 1000000000)} };    // 可自动清成交连续买成交量阈值
	std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradesAutoClearAllowed{ {REPEAT(MAX_LEVEL, 1000000000)} };    // 可自动清成交连续卖成交量阈值
    std::array<CopyableAtomic<OrderStatus>, MAX_LEVEL> bidSideStatus{{REPEAT(MAX_LEVEL, READY)}}; // 当前买报单状态
    std::array<CopyableAtomic<OrderStatus>, MAX_LEVEL> askSideStatus{{REPEAT(MAX_LEVEL, READY)}}; // 当前卖报单状态
    std::array<CopyableAtomic<QuoteStatus>, MAX_LEVEL> quoteStatus{{REPEAT(MAX_LEVEL, READY)}};   // 当前Quote状态
    std::array<QuoteIdType, MAX_LEVEL> quoteId{};    // 当前买报单号
    std::array<CopyableAtomic<int>, MAX_LEVEL> internalQuoteId{REPEAT(MAX_LEVEL, -1)};    // 当前买报单号
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidInternalId{REPEAT(MAX_LEVEL, -1)};    // 当前内部买报单号
    std::array<CopyableAtomic<int>, MAX_LEVEL> askInternalId{REPEAT(MAX_LEVEL, -1)};    // 当前内部卖报单号
    std::array<OrderIdType, MAX_LEVEL> bidSideOrderId{};    // 当前买报单号
    std::array<OrderIdType, MAX_LEVEL> askSideOrderId{};    // 当前卖报单号
    std::array<std::optional<CopyableAtomic<PriceType>>, MAX_LEVEL> suggestedBidPrice{REPEAT(MAX_LEVEL, -1)};                       
    std::array<std::optional<CopyableAtomic<PriceType>>, MAX_LEVEL> suggestedAskPrice{REPEAT(MAX_LEVEL, -1)};                       
};
// 1. 设计为Field Based (Column Based)
//   1.a 即每个属性为一个数组，数组各元素代表某合约该属性的值
//   1.b 另一种方式是Instrument Based，与1.a正好相反
//   1.c 偏好1.a而非1.b的理由是：
//       * 各Service（跑在不同线程/不同CPU-Core）存取（关心）的属性大约是不同的，Column Based这样设计能更好利用CPU Cache
//       * 有些各Service都要用到的属性是否可以移出？例如像InstrumentID这种可能就根本不需要？
//       * 另一个不算理由的理由是KDB这个行业公认的快速数据库就是Column Based
//       * https://stackoverflow.com/questions/763262/how-does-one-write-code-that-best-utilizes-the-cpu-cache-to-improve-performance
// *************************************************************************************************************************************
// *************************************************************************************************************************************
// *以上改为Instrument Based（即基于行）************************************************************************************************
// *理由是通过实际写程序发现多数情况下，还是按照Instrument那样一个一个操作**************************************************************
// *************************************************************************************************************************************
// *************************************************************************************************************************************
// 2. 行情，牵涉double的都先转为integer，这样
//   2.a 保持精度，减少存储(8B->4B)
//   2.b 保证4字节对齐，从而在x86-64下，行情更新与读取只要volatile而不需atomic（操作相对volatile慢）因为没有cross cache line boundary
//       * https://stackoverflow.com/questions/46092373/are-reads-and-writes-of-an-int-in-c-atomic-on-x86-64-multi-core-machine
//       * https://stackoverflow.com/questions/54188/are-c-reads-and-writes-of-an-int-atomic
//       * https://stackoverflow.com/questions/2484980/why-is-volatile-not-considered-useful-in-multithreaded-c-or-c-programming
//       * https://stackoverflow.com/questions/1[MAX_INSTRUMENT_NUM]50994/is-it-safe-to-read-an-integer-variable-thats-being-concurrently-modified-withou
//       * https://wr.informatik.uni-hamburg.de/_media/teaching/wintersemester_201[MAX_INSTRUMENT_NUM]_2014/epc-14-haase-svenhendrik-alignmentinc-paper.pdf
//       * https://brooker.co.za/blog/201[MAX_INSTRUMENT_NUM]/01/06/volatile.html
//       * http://brooker.co.za/blog/2012/11/1[MAX_INSTRUMENT_NUM]/increment.html
// 3. 针对同一Portfolio
class Strategy;
class YieldCurveClass;

//只对期权有效，其他类型合约默认指向空结构体
struct ExpirySetting
{
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;									// 交易所
	char underlyingId[CHAR_SMALL_SIZE] = { 0 };                                     // 合约标的
	ExpiryDateType expDate;
	
	CopyableAtomic<bool> isDeleted{ false };

	//这个量只对期权有效，其他类型的合约应从合约结构体取此字段
	int minTickMultiplier = UNINITIALIZED_INT;                         // 1 / Minimum Tick, 3 != 1 / 0.3, eg. 2 != 1 / 0.4

	CopyableAtomic<int> impliedBaseOffset{ 0 };//市场隐含基差
	CopyableAtomic<int> baseOffset{ 0 };                                            // base基差
	CopyableAtomic<int> volOffset{ 0 };												// vol基差
	CopyableAtomic<int> panicModeMultiplier{ DOUBLE_MULTIPLIER };//初始值等效为1
	CopyableAtomic<int> spreadManualMultiplier{ DOUBLE_MULTIPLIER };//初始值等效为1
	
	bool operator==(const ExpirySetting& rhs)
	{
		return exchangeId == rhs.exchangeId && !strcmp(underlyingId, rhs.underlyingId) && expDate == rhs.expDate && isDeleted == rhs.isDeleted && baseOffset == rhs.baseOffset && volOffset == rhs.volOffset;
	}
};

struct Instrument : public MarketDataInformation, public TradingInformation
{
    // instrumentId, instrumentIndex, instrumentName的区别：
    // 1. instrumentId（例如10000777，IO1801-C-3000等）是字符型的，唯一标识了一个Instrument；
    // 2. instrumentIndex与instrumentId一一对应，代表了某个Instrument在整个Instruments数组中的下标，该值可通过hashInstrumentId函数得到；
    // 3. instrumentName是某个Instrument的名称，例如10000777的名称可能是“50ETF 购 3400”
    int instrumentIndex{-1};                         // 合约序号
    PlatformId platformId{PLATFORM_UNINITIALIZED};
    char instrumentId[CHAR_SMALL_SIZE]                = {0};                                       // 合约标识符
    CallPutType isCall{CALL_PUT_UNINITIALIZED};                    // 认购或认沽
    std::array<CopyableAtomic<int>, MAX_LEVEL> bidSideTradingFlag{REPEAT(MAX_LEVEL, 0)};    // 是否自动报买单，0为否，1为是
    std::array<CopyableAtomic<int>, MAX_LEVEL> askSideTradingFlag{REPEAT(MAX_LEVEL, 0)};    // 是否自动报卖单，0为否，1为是
    std::array<CopyableAtomic<int>, MAX_LEVEL> retries{REPEAT(MAX_LEVEL, 0)};    // 当前出错次数
    std::array<CopyableAtomic<int>, MAX_LEVEL> maxRetries{REPEAT(MAX_LEVEL, 0)};    // 最大出错次数，超过此数，主循环对此合约不再处理
    std::array<std::shared_ptr<Strategy>, MAX_LEVEL> pStrategy;    // 合约当前指定的策略编号
    ExchangeId exchangeId                             = EXCHANGE_UNINITIALIZED;                    // 交易所
    IPlatformService* platformService                 = nullptr;                                   // 柜台服务


    std::array<CopyableAtomic<int>, MAX_LEVEL> sensitivity{REPEAT(MAX_LEVEL, 0)};    // 撤单重报的价格条件阈值，单位千分之一
    std::array<CopyableAtomic<int>, MAX_LEVEL> lots{REPEAT(MAX_LEVEL, 0)};    // 每次下单手数
    CopyableAtomic<int> minVolume{0};
    CopyableAtomic<int> targetPosition{0};                         // 目标持仓
    CopyableAtomic<int> totalLongPosition{0};                         // 同帐号总多头头寸用于开平仓，绝对数概念，值>=0
    CopyableAtomic<int> totalShortPosition{0};                         // 同帐号总可平空头头寸，绝对数概念，值>=0
	CopyableAtomic<int> totalClosableSelfLongPosition{ 0 };                         // 同帐号自身交易总可平多头头寸，绝对数概念，值>=0，针对豆粕这种与其他人共用账号的品种记录自己交易的持仓
	CopyableAtomic<int> totalClosableSelfShortPosition{ 0 };                         // 同帐号自身交易总可平空头头寸，绝对数概念，值>=0，针对豆粕这种与其他人共用账号的品种记录自己交易的持仓
	CopyableAtomic<int> totalClosableLongPosition{0};                         // 同帐号总可平多头头寸，绝对数概念，值>=0
    CopyableAtomic<int> totalClosableShortPosition{0};                         // 同帐号总空头头寸用于开平仓，绝对数概念，值>=0
    CopyableAtomic<int> todayLongPosition{0};                           // 同帐号总今开多头，绝对数概念，值>=0
    CopyableAtomic<int> todayShortPosition{0};                          // 同帐号总今开空头，绝对数概念，值>=0
    CopyableAtomic<int> todayClosableLongPosition{0};                          // 同帐号总可平今多头头寸，绝对数概念，值>=0
    CopyableAtomic<int> todayClosableShortPosition{0};                         // 同帐号总可平今空头头寸，绝对数概念，值>=0
    int minTickMultiplier                             = UNINITIALIZED_INT;                         // 1 / Minimum Tick, 3 != 1 / 0.3, eg. 2 != 1 / 0.4
    int baseInstrumentMultiplier                      = 1;                                         // 标的合约的乘数
    char baseInstrumentId[CHAR_SMALL_SIZE]            = {0};                                       // 定价标的
    Instrument* pBaseInstrument = nullptr;
    //char hedgeInstrumentId[CHAR_SMALL_SIZE]           = {0};                                       // 对冲合约:

    std::shared_ptr<VolatilityCurveBase> pCurve;                                   // 合约当前指定的波动率曲线
    std::array<CopyableAtomic<int>, MAX_LEVEL> volatilityBidSpread{REPEAT(MAX_LEVEL, 0) };   // 波动率买价差
    std::array<CopyableAtomic<int>, MAX_LEVEL> volatilityAskSpread{REPEAT(MAX_LEVEL, 0) };   // 波动率卖价差
    std::array<CopyableAtomic<int>, MAX_LEVEL> baseBidSpread{REPEAT(MAX_LEVEL, 0) };   // 标的买价差
    std::array<CopyableAtomic<int>, MAX_LEVEL> baseAskSpread{REPEAT(MAX_LEVEL, 0) };   // 标的卖价差
    //CopyableAtomic<int> baseOffset{0};                                             // 基差
    CopyableAtomic<int> theoreticalVolatility{UNINITIALIZED_INT};                        // 理论拟合波动率
    CopyableAtomic<PriceType> theoreticalPrice{UNINITIALIZED_INT};                             // 理论价格
    CopyableAtomic<double> bidImpliedVolatility{-1};
    CopyableAtomic<double> askImpliedVolatility{-1};
    CopyableAtomic<int> offsetAdjustment{0};                                       // 基差调整，可追基差趋势
    CopyableAtomic<int> volatilityAdjustment{0};                                   // 波动率调整，可追波动率趋势或者对某个strike单独调整
    CopyableAtomic<int> bidOffset{0};                                              // 手续费（买）
    CopyableAtomic<int> askOffset{0};                                              // 手续费（卖）
    CopyableAtomic<int> bidFader{0};
    CopyableAtomic<int> askFader{0};
    CopyableAtomic<int> netVolumeTraded{0};
    CopyableAtomic<double> askForwardVolumeMultiplier{1};
    CopyableAtomic<double> bidForwardVolumeMultiplier{1};
    CopyableAtomic<int64_t> skewCashDelta{0};
    CopyableAtomic<int64_t> skewCashGamma{0};
    CopyableAtomic<int64_t> vega{0};
    CopyableAtomic<int64_t> theta{0};
    CopyableAtomic<uint64_t> lastRiskUpdateTime              = UNINITIALIZED_UINT64T;
    int callPutMapIndex                               = UNINITIALIZED_INT;                         // 对应的call或put的InstrumentIndex
    Instrument *pPairInstrument = nullptr;
    int preclosePrice                                 = 0;                         // 前收盘价
    int presettlePrice                                = 0;                         // 前结算价
    char underlyingId[CHAR_SMALL_SIZE]                = {0};                                       // 合约标的
    char instrumentName[CHAR_SMALL_SIZE]              = {0};                                       // 合约名称
    int strike                                        = 0;                                         // 期权执行价
    ExpiryDateType expDate;                         // 合约到期日
    int64_t daysToExpiry;
    std::array<CopyableAtomic<ErrorId>, MAX_LEVEL> errorId{REPEAT(MAX_LEVEL, ERROR_ID_UNINITIALIZED)};// 错误代码
    int instrumentMultiplier                          = UNINITIALIZED_INT;                         // 合约乘数，50ETF期权，一张一般对应10000股现货
    double minimumTick                                = UNINITIALIZED_DOUBLE;                      // 合约报价单位
    CopyableAtomic<bool> isDeleted{false};
    InstrumentType instrumentType                     = InstrumentType::Unknown; 
    std::shared_ptr<IInstrumentConsolidator> pInstrumentConsolidator;

    char quoteRequestId[CHAR_SMALL_SIZE] = {0};
    QuoteResponseStatus quoteResponseStatus = QuoteResponseStatus::WaitingForRequest;

	CopyableAtomic<bool> hedgingFlag{ false };
	CopyableAtomic<bool> followMarketDataRefreshFlag{ false };
	CopyableAtomic<bool> activeAvoidFlag{ false };//主动操作时停止报单

    CopyableAtomic<bool> isResponding{false};
    std::chrono::seconds obligatedResponseSec{20};
    std::chrono::steady_clock::time_point responseExpiryTime;
    std::chrono::seconds responseRemainingSec{20};
	std::chrono::steady_clock::time_point responseWaitExpiryTime;
	std::chrono::steady_clock::time_point responseLatestStartTime;
	std::chrono::seconds maxResponseDelaySec{0};

    CopyableAtomic<OptionPricingModel> optionPricingModel{OptionPricingModel::BLACKS76};
	CopyableAtomic<bool> isExcludeFromCurveFitting{false};
	YieldCurveClass* pYieldCurveClass{ nullptr };

	ExpirySetting* pExpiry{ nullptr };

	int statisticTradingDay = 0;//YYYYMMDD
	CopyableAtomic<int> obligationFullfilCount = 0;//本交易日满足义务连续报价取样数//满足义务时间ms
	CopyableAtomic<int> obligationCheckCount = 0;//本交易日连续报价总取样数
	CopyableAtomic<int> totalCancelCount{ 0 }; //本交易日撤单计数
	CopyableAtomic<int> maxTotalCancelCount{ 1000000000 }; //设定本交易日最大撤单计数
	CopyableAtomic<int> totalSendCount{ 0 }; //本交易日报单计数
	CopyableAtomic<int> selfOrderSentVolume{ 0 }; //本交易日委托手数
};

struct InstrumentBaseInformation
{
    char instrumentId[CHAR_SMALL_SIZE];
    char instrumentName[CHAR_SMALL_SIZE];
    int preclosePrice;
    int presettlePrice;
    char underlyingId[CHAR_SMALL_SIZE];
    int strike;
    int expDate;
    int minTickMultiplier;
    CallPutType isCall;
    ErrorId errorId;
    double instrumentMultiplier;
    double minimumTick;
};

// 下单与委托回报结构体
struct Order
{
    // char instrumentId[CHAR_SMALL_SIZE] = {0};
    std::string instrumentId;
    // 下单价格
    int orderPrice                          = UNINITIALIZED_INT;
    // 下单标的价格
    int basePrice                           = UNINITIALIZED_INT;
    // 下单数量
    int volumeOriginalTotal                 = UNINITIALIZED_INT;
    // 买卖标志
    LongShort longShort                     = LONG_SHORT_UNINITIALIZED;
    // 开平标志
    OpenClose openClose                     = OPEN_CLOSE_UNINITIALIZED;
    // 限价单或市价单
    OrderType orderType                     = ORDER_TYPE_UNINITIALIZED;
    // 有效期
    MatchCondition matchCondition           = MATCH_CONDITION_UNINITIALIZED;
    // 内部报单编号，根网不支持，FTDC支持
    int internalOrderId                     = UNINITIALIZED_INT;
    // 报单编号(根网的cnum)
    OrderIdType orderId{};
    // InstrumentID经Hash后的索引值(0 <        = instrumentIndex < MAX_INSTRUMENT_NUM)
    // int instrumentIndex                     = UNINITIALIZED_INT;
    // 下单层次
    int level                               = UNINITIALIZED_INT;
    // 策略编号
    int strategyId                          = UNINITIALIZED_INT;
    // 持仓组合
    int portfolioId                         = UNINITIALIZED_INT;
    // 交易所
    ExchangeId exchangeId                   = EXCHANGE_UNINITIALIZED;
    // 下单者
    SourceId sourceId                       = SOURCE_UNINITIALIZED;
    // 下单平台
    PlatformId platformId                   = PLATFORM_UNINITIALIZED;
    // 委托状态
    OrderStatus orderStatus                 = STATUS_UNINITIALIZED; 
    // 价格(已除MIN_TICK)(根网KnockPrice)
    int tradedPrice                         = UNINITIALIZED_INT;
    // 今成交数量
    int volumeTraded                        = UNINITIALIZED_INT;
    // 剩余数量
    int volumeTotal                         = UNINITIALIZED_INT;
    // 最新成交时间
    uint64_t lastTradedTime                 = UNINITIALIZED_UINT64T;
    // 最新更新时间
    uint64_t lastUpdateTime                 = UNINITIALIZED_UINT64T;
    // 最新更新时间
    uint64_t correlatedQuoteId              = UNINITIALIZED_UINT64T;
    // 错误信息(根网memo)
    char errorMessage[CHAR_MEDIAN_SIZE]     = {0};
	// 备注
	char comments[CHAR_LARGE_SIZE] = { 0 };

    bool isDerived = false;
};

struct Quote
{
    // 报价编号
    QuoteIdType quoteId{};
    // 内部报价编号
    int internalQuoteId                        = UNINITIALIZED_INT;
    int prevInternalQuoteId                        = UNINITIALIZED_INT;
    // 报价状态
    OrderStatus quoteStatus                    = STATUS_UNINITIALIZED;
    // 合约代码
    // char instrumentId[CHAR_SMALL_SIZE] = {0};
    std::string instrumentId;
    // 下单价格
    int bidOrderPrice                          = UNINITIALIZED_INT;
    int askOrderPrice                          = UNINITIALIZED_INT;
    // 下单标的价格
    int baseBidPrice                      = UNINITIALIZED_INT;
    int baseAskPrice                      = UNINITIALIZED_INT;
    // 下单数量
    int bidVolumeOriginalTotal                 = UNINITIALIZED_INT;
    int askVolumeOriginalTotal                 = UNINITIALIZED_INT;
    // 买卖标志
    OpenClose bidOpenClose                     = OPEN_CLOSE_UNINITIALIZED;
    OpenClose askOpenClose                     = OPEN_CLOSE_UNINITIALIZED;
    // 内部报单编号，根网不支持，FTDC支持
    int bidInternalOrderId                     = UNINITIALIZED_INT;
    int askInternalOrderId                     = UNINITIALIZED_INT;
    // 报单编号(根网的cnum)
    OrderIdType bidOrderId{};
    OrderIdType askOrderId{};
    // 委托状态
    OrderStatus bidOrderStatus                 = STATUS_UNINITIALIZED; 
    OrderStatus askOrderStatus                 = STATUS_UNINITIALIZED; 
    // 今成交数量
    int bidVolumeTraded                        = UNINITIALIZED_INT;
    int askVolumeTraded                        = UNINITIALIZED_INT;
    // 剩余数量
    int bidVolumeTotal                         = UNINITIALIZED_INT;
    int askVolumeTotal                         = UNINITIALIZED_INT;
    // 对应的询价编号
    char quoteRequestId[CHAR_SMALL_SIZE] = {-1};
    // InstrumentID经Hash后的索引值(0 <        = instrumentIndex < MAX_INSTRUMENT_NUM)
    // int instrumentIndex                     = UNINITIALIZED_INT;
    // 下单层次
    int level                               = UNINITIALIZED_INT;
    // 策略编号
    int strategyId                          = UNINITIALIZED_INT;
    // 持仓组合
    int portfolioId                         = UNINITIALIZED_INT;
    // 交易所
    ExchangeId exchangeId                   = EXCHANGE_UNINITIALIZED;
    // 下单者
    SourceId sourceId                       = SOURCE_UNINITIALIZED;
    // 下单平台
    PlatformId platformId                   = PLATFORM_UNINITIALIZED;
    // 价格(已除MIN_TICK)(根网KnockPrice)
    int tradedPrice                         = UNINITIALIZED_INT;
    // 最新成交时间
    uint64_t lastTradedTime                 = UNINITIALIZED_UINT64T;
    // 最新更新时间
    uint64_t insertTime                 = UNINITIALIZED_INT;
    uint64_t cancelTime                 = UNINITIALIZED_INT;
    // 错误信息(根网memo)
    char errorMessage[CHAR_MEDIAN_SIZE]     = {0};
	// 备注
	char comments[CHAR_LARGE_SIZE] = { 0 };
};

// 成交回报结构体
struct Trade
{
    // char instrumentId[CHAR_SMALL_SIZE] = {0};
    std::string instrumentId;
    // InstrumentID经Hash后的索引值(0 <= instrumentIndex < MAX_INSTRUMENT_NUM)
    // int instrumentIndex                                = UNINITIALIZED_INT;
    // 成交编号
    uint64_t tradeId                                   = UNINITIALIZED_UINT64T;
    // 报单编号
    OrderIdType orderId{};
    // 内部报单编号，根网不支持，FTDC支持
    int internalOrderId                                = UNINITIALIZED_INT;
    // 策略编号
    int strategyId                                     = UNINITIALIZED_INT;
    // 持仓组合
    int portfolioId                                    = UNINITIALIZED_INT;
    // 交易所
    ExchangeId exchangeId                              = EXCHANGE_UNINITIALIZED;
    // 买卖方向
    LongShort longShort                                = LONG_SHORT_UNINITIALIZED;
    // 开平标志
    OpenClose openClose                                = OPEN_CLOSE_UNINITIALIZED;
    // 成交数量
    int volumeTraded                                   = UNINITIALIZED_INT;
    // 报单数量(根网orderQty)
    //int volumeOriginalTotal                          = UNINITIALIZED_INT;
    // 成交均价
    int tradedPrice                                    = UNINITIALIZED_INT;
    // 成交标的均价
    int tradedBasePrice                                = UNINITIALIZED_INT;
    double delta = 0;
    // 成交时间
    uint64_t tradeTime                                 = UNINITIALIZED_UINT64T;
    // 删除标志
    int isDeleted                                      = 0;
    // 下单平台
    PlatformId platformId                              = PLATFORM_UNINITIALIZED;
    // 备注
    char comments[CHAR_LARGE_SIZE]                     = { 0 };
};

//行权期权回报结构体
struct Exec
{
	// 执行结果
	ExecResult execResult = EXEC_UNKNOWN;
	// 执行状态
	ExecStatus execStatus = STATUS_UNINITIALIZED;
	// 合约编码
	std::string instrumentId;
	// 下单数量
	int volume = UNINITIALIZED_INT;
	// 内部报单编号，根网不支持，FTDC支持
	int internalExecId = UNINITIALIZED_INT;
	// 执行宣告操作编号
	ExecIdType execId{};
	// 交易所
	ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	// 下单平台
	PlatformId platformId = PLATFORM_UNINITIALIZED;
	// 最新更新时间
	uint64_t lastUpdateTime = UNINITIALIZED_UINT64T;
	// 错误信息
	char errorMessage[CHAR_MEDIAN_SIZE] = { 0 };
	//行权类型
	ExecAction execType = EXEC_ACTION_UNINITIALIZED;
	//平今平昨
	OpenClose openClose = OPEN_CLOSE_UNINITIALIZED;
};
using OrderQuoteExec = std::variant<Order, Quote, Exec>;

struct InstrumentFilteringCondition
{
    PlatformId platformId = PLATFORM_UNINITIALIZED;
    ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
	std::string underlyingId = "";
};
struct QuoteRequest
{
    // 交易所Id
    ExchangeId exchangeId= EXCHANGE_UNINITIALIZED;
    // 合约Id
    char instrumentId[CHAR_SMALL_SIZE] = { 0 };
    // 询价指令编号
    char quoteRequestId[CHAR_SMALL_SIZE] = { 0 };
    char exchangeTime[CHAR_SMALL_SIZE] = {0};
	//已回应标签
	bool responsedFlag{ false };
	//内部编号，用于唯一标识
	char internalQuoteRequestId[CHAR_SMALL_SIZE] = { 0 };
};

struct YieldCurvePoint
{
	int dayT = -1;
	double rate = 0.0;
};

typedef std::array<YieldCurvePoint, MAX_YIELD_CURVES_POINTS_NUM> YieldCurve;
