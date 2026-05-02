#pragma once

#include "datatypes.h"
#include <unordered_map>
#include <shared_mutex>
#include <vector>

inline bool CTP_TRADE_API_AVAILABLE_FLAG = false;
inline bool ESUNNY_TRADE_API_AVAILABLE_FLAG = false;
inline bool ROOTNET_TRADE_API_AVAILABLE_FLAG = false;
inline bool HUNDSUN_TRADE_API_AVAILABLE_FLAG = false;
inline bool HUNDSUN_O32_TRADE_API_AVAILABLE_FLAG = false;
inline bool TCPSHM_TRADE_API_AVAILABLE_FLAG = false;
inline bool DSTAR_TRADE_API_AVAILABLE_FLAG = false; // esunny v10
inline bool YD_TRADE_API_AVAILABLE_FLAG = false; // 易达

// SimNow 帐户
inline ParameterCString PATH_OF_LOCAL_FILES;
inline ParameterCString IP_ADDRESS_OF_TRADEFRONT;
inline ParameterCString IP_ADDRESS_OF_MARKETDATAFRONT;
inline ParameterCString INVESTOR_ID;
inline ParameterCString CTP_PASSWORD;
inline ParameterCString COMPANY_ID;
inline std::string PRODUCT_INFO;
inline std::string AUTH_CODE;
inline std::string APP_ID;

//MarketData
inline std::string IP_ADDRESS_OF_MARKETDATA_MQSERVER;
inline std::string MARKETDATA_MQ_TOPIC;

//Strategy
inline std::string STRATEGY_LOGGER_NAME;

// log level
inline int SET_ALL_LOG_LEVEL = OMM_INFO_LOG_LEVEL;
inline int PERSISTENCESERVICE_LOG_LEVEL = OMM_INFO_LOG_LEVEL;
inline int ORDERSERVICE_LOG_LEVEL = OMM_INFO_LOG_LEVEL;
inline int STRATEGY_LOG_LEVEL = OMM_INFO_LOG_LEVEL;
inline int MARKETDATA_LOG_LEVEL = OMM_INFO_LOG_LEVEL;
inline int COUNTER_LOG_LEVEL = OMM_INFO_LOG_LEVEL;

// log num
inline int CURVE_LOG_NUM = 20;
inline int EXPIRY_PRICING_LOG_NUM = 20;

// persist
inline bool PERSIST_ENABLE = false;
inline std::string PERSIST_LISTEN_ADDR;
inline unsigned short PERSIST_LISTEN_PORT;
inline std::string PERSIST_TCP_DIR;
inline std::string PERSIST_NAME;

// enable_switch
inline bool ENABLE_DELETED_ERR_RETRY = false;

// 绑核相关
inline int MD_SERVICE_CPU_AFFINITY_NUM = -1; // marketdata service 绑核配置
inline int VOL_SERVICE_CPU_AFFINITY_NUM = -1; // marketdata service 绑核配置
inline int ORDER_SERVICE_CPU_AFFINITY_NUM = -1; // order service 绑核配置
inline std::set<uint32_t> STRATEGY_CPU_AFFINITY_NUM_SET; // strategy 绑核配置

//Rootnet账户
inline ParameterCString ROOTNET_OPT_MODE;
inline ParameterCString ROOTNET_OPTION_ACCOUNT_ID;
inline ParameterCString ROOTNET_STOCK_ACCOUNT_ID;
inline ParameterCString ROOTNET_OPTION_ACCOUNT_PASSWORD;
inline ParameterCString ROOTNET_STOCK_ACCOUNT_PASSWORD;
inline ParameterCString ROOTNET_REG_ID;
inline ParameterCString ROOTNET_PASSWORD;
inline ParameterCString ROOTNET_OPT_ID;

//Hundsun
inline std::string HUNDSUN_CONFIG_FILE_PATH;

//Esunny
inline char ESUNNY_APIAUTHCODE[513];
inline char ESUNNY_AUTHCODE[51];
inline char ESUNNY_APPID[31];
inline char ESUNNY_KEY_OPERATION_LOG_PATH[301];
inline ParameterCString ESUNNY_LOG_PATH;
inline ParameterCString ESUNNY_SERVER_IP;
inline unsigned short ESUNNY_SERVER_PORT;
inline unsigned short ESUNNY_SERVER_QUOTE_PORT;
inline char ESUNNY_USERNAME[21];
inline char ESUNNY_PASSWORD[21];

//Esunny V10
inline std::string DSTAR_LOGPATH;
inline std::string DSTAR_ADDR;
inline unsigned short DSTAR_PORT;
inline std::string DSTAR_ORDER_ADDR;
inline unsigned short DSTAR_ORDER_PORT;
inline std::string DSTAR_ACCOUNTNO;
inline std::string DSTAR_PASSWORD;
inline std::string DSTAR_APPID;
inline std::string DSTAR_LICENSENO;
inline int32_t RECV_DATA_CPU_ID;

// YD
inline std::string YD_USERNAME;
inline std::string YD_PASSWORD;
inline std::string YD_APPID;
inline std::string YD_AUTHCODE;

//Tcpshm Trade
inline bool USE_SHM = true;
inline std::string  TRADE_SERVER_IP;
inline unsigned short  TRADE_SERVER_PORT;
inline std::string TRADE_CLIENT_NAME;
inline std::string GATEWAY;

//Message MQ
inline std::string MESSAGE_MQ_ADDRESS;
inline std::string SERVER_PUBLISH_TOPIC_NAME;
inline std::string CLIENT_DEMAND_QUEUE_NAME;

//Database
inline std::string DATABASE_FILE_NAME;
inline std::string REDIS_HOST;
inline int REDIS_PORT;
inline int REDIS_DATABASE;
inline std::string REDIS_PWD;

//Risk
inline int RISK_CALCULATION_INTERVAL; //毫秒
inline int RISK_PUBLISH_INTERVAL;    //毫秒
inline bool RISK_FUTURE_MODE = false;	// 使用期货做市系统风险计算方式
inline bool ENABLE_FIRST_PACKET = false;	// DCE FUTURE 收抓包信息

//Order/Quote
inline int MAX_OUTSTANDING_POSITION_THRESHOLD;
inline std::atomic<bool> IS_UPDATING_POSITION;

// optimization
inline bool ENABLE_NO_DELETE_AGAIN = false;
inline bool ENABLE_CLOSE_SWITCH_OPEN = false;
inline bool ENABLE_SUSPEND = false;
inline int ERR_SUSPEND_TIME;
inline int TIMEOUT_UPPER_LIMIT;
inline int TIMEOUT_SUSPEND_TIME;

// 流控报警
inline bool SPEED_ALARM_ENABLE = false; // 流控报警开关
inline uint64_t SPEED_LIMIT_TIME_INTERVAL = (uint64_t)60000000000; // 每周期流速统计时长, default: 60s, unit: nanosecond
inline uint32_t MAX_SPEED_LIMIT_PER_PERIOD = 10; // 每周期报单数量报警阈值
inline uint32_t MAX_SUCCESSION_SPEED_LIMIT_EXCEEDED_LIMIT = 10; // 连续超过报警阈值的周期数上限

//FutureObligation
struct FutureObligation
{
	int maxTick = 0;
	int minVolume = 0;
};
inline std::unordered_map<std::string, FutureObligation> FUTURE_OBLIGATION_MAP;

const int SR_TICK = 1;
const int M_TICK = 1;

const int SR_MIN_STRIKE = 5000 + '0' * 1000 + '0' * 100 + '0' * 10 + '0';
const int M_MIN_STRIKE = 2400 + '0' * 1000 + '0' * 100 + '0' * 10 + '0';
const int IO_MIN_STRIKE = 3000 + '0' * 1000 + '0' * 100 + '0' * 10 + '0';

const int BASE_MONTH_3D = '8' * 12 + '0' * 10 + '1';
const int BASE_MONTH_4D = '1' * 10 * 12 + '8' * 12 + '0' * 10 + '1';

inline std::unordered_map<std::string, int> INSTRUMENT_HASH_TABLE;
inline std::shared_mutex HASH_INSTRUMENT_MUTEX;
inline std::atomic<uint64_t> orderIdGenerator = 0;
inline std::atomic<uint64_t> quoteIdGenerator = 0;

// 用于和外部柜台交互时生成id，防止出现“不允许重复报单”的错误
inline std::atomic<int> externalIdGenerator = 1;

const char LEVEL_1_DELIMINATOR = '$';
const char LEVEL_2_DELIMINATOR = '|';
const char LEVEL_3_DELIMINATOR = '=';
const char INNER_LEVEL_1_DELIMINATOR = ';';
const char INNER_LEVEL_2_DELIMINATOR = '^';
const char INNER_LEVEL_3_DELIMINATOR = '~';

const inline char* base64char = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const inline char padding_char = '=';

inline std::string DCE_ERROR_PREFIX = "DCE:";
inline std::string ORDER_DELETED_STR = "报单已经撤销";
inline std::string ORDER_DELETED_OR_FILLED_STR = "CTP:报单已全成交或已撤销";

inline std::vector<int> SEAT_VEC;

inline int STOP_MM_DAY = 9;
