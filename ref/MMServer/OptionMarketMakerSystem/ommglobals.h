#pragma once

#include "datatypes.h"
#include <unordered_map>
#include <shared_mutex>

inline bool CTP_TRADE_API_AVAILABLE_FLAG = false;
inline bool ESUNNY_TRADE_API_AVAILABLE_FLAG = false;
inline bool ROOTNET_TRADE_API_AVAILABLE_FLAG = false;
inline bool HUNDSUN_TRADE_API_AVAILABLE_FLAG = false;
inline bool HUNDSUN_O32_TRADE_API_AVAILABLE_FLAG = false;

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

//Message MQ
inline std::string MESSAGE_MQ_ADDRESS;
inline std::string SERVER_PUBLISH_TOPIC_NAME;
inline std::string CLIENT_DEMAND_QUEUE_NAME;

//Database
inline std::string DATABASE_FILE_NAME;
inline std::string REDIS_HOST;
inline int REDIS_PORT;
inline int REDIS_DATABASE;

//Risk
inline int RISK_CALCULATION_INTERVAL; //毫秒
inline int RISK_PUBLISH_INTERVAL;    //毫秒

//Order/Quote
inline int MAX_OUTSTANDING_POSITION_THRESHOLD;
inline std::atomic<bool> IS_UPDATING_POSITION;

//OptionPricingUtility
inline double HOLIDAY_WEIGHT;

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
inline std::atomic<uint64_t> orderIdGenerator;
inline std::atomic<uint64_t> quoteIdGenerator;

const char LEVEL_1_DELIMINATOR = '$';
const char LEVEL_2_DELIMINATOR = '|';
const char LEVEL_3_DELIMINATOR = '=';
const char INNER_LEVEL_1_DELIMINATOR = ';';
const char INNER_LEVEL_2_DELIMINATOR = '^';
const char INNER_LEVEL_3_DELIMINATOR = '~';

const inline char *base64char = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const inline char padding_char = '=';