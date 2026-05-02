#pragma once
#include "ommglobals.h"
//#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/fileappender.h"
#include "log4cplus/asyncappender.h"
#include "log4cplus/consoleappender.h"
#include "log4cplus/layout.h"
#include "log4cplus/loggingmacros.h"
#include <sstream>
#include <memory>
#include <vector>
#include <type_traits>
#include <iterator>
#include <chrono>
#include <cmath>
//#include <jni.h>
#include <cms/MapMessage.h>
#include <cms/Message.h>

#include "datatypes.h"
#include "IPlatformService.h"
#include "StrategyLogService.h"

using namespace std;
class StrategyLogService;

class InfluxdbGatewayCreateOrderResponse;
class InfluxdbGatewayCancelOrderResponse;
class InfluxdbGatewayCreateQuoteResponse;
class InfluxdbGatewayCancelQuoteResponse;

class CThostFtdcOrderField;
class CThostFtdcTradeField;
class CThostFtdcInputOrderActionField;
class CThostFtdcInputOrderField;
class CThostFtdcOrderActionField;
class CThostFtdcDepthMarketDataField;
class CThostFtdcForQuoteRspField;

class CThostFtdcQuoteField;
class CThostFtdcInputQuoteActionField;
class CThostFtdcInputQuoteField;
class CThostFtdcQuoteActionField;
class CThostFtdcExecOrderField;
class CThostFtdcInputExecOrderField;
class CThostFtdcInputExecOrderActionField;
class CThostFtdcExecOrderActionField;
class CThostFtdcInvestorPositionField;

struct TapAPITradeLoginRspInfo;
struct TapAPIAccountInfo;
struct TapAPIFundData;
struct TapAPICommodityInfo;
struct TapAPIPositionInfo;
struct TapAPIDeepQuoteQryRsp;
struct TapAPIExchangeStateInfo;
struct TapAPIOrderInfo;
struct TapAPIFillInfo;
struct TapAPINewOrder;

struct TapAPIReqQuoteNotice;
struct TapAPIQuotLoginRspInfo;
struct TapAPIQuoteWhole;

/* 日志相关帮助函数 */
void initializeLogger(const std::string& loggerName_, int singleFileSize_, int numOfFile_);

log4cplus::tostream& operator<<(log4cplus::tostream& os, Order const& order_);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcOrderField& orderFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputOrderActionField& inputOrderActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputOrderField& inputOrderFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcOrderActionField& orderActionFeed);

log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcQuoteField& quoteFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputQuoteActionField& inputQuoteActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputQuoteField& inputQuoteFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcQuoteActionField& quoteActionFeed);

log4cplus::tostream& operator<<(log4cplus::tostream& os, const QuoteRequest& quoteRequest_);

log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcTradeField& tradeFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, Trade const& tradeFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcDepthMarketDataField& mdFeed);

log4cplus::tostream& operator<<(log4cplus::tostream& outs, const std::string& string_);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInvestorPositionField& investorPositionFeed);

void loadConfigurationJSON(std::string const& path);
void reloadLogJSON(std::string const& path_);

/* FUN: 将字符串FeedCode转换为Instrument的数组Index
 *
 *  IN: original是FeedCode
 * OUT: 数组Index
 */
int hashInstrumentId(std::string const& instrumentCode_);


ExchangeId translateRootnetExchangeId(std::string const& exchangeId_);
ExchangeId translateCtpExchangeId(std::string const& exchangeId_);
bool cpupin(int cpuid);

template<typename Out> void split(const std::string& s, char delim, Out result);
std::vector<std::string> split(const std::string& s, char delim);

//void jstringToChar(JNIEnv *env, jstring jstr, char* rtn);

template<typename T> struct is_shared_ptr : std::false_type {};
template<typename T> struct is_shared_ptr<std::shared_ptr<T>> : std::true_type {};

template<typename Type, std::size_t Length>
std::string toString(std::array<Type, Length> const& array_)
{
	std::stringstream ss;
	for (auto const& e : array_)
	{
		if constexpr (is_shared_ptr<Type>::value)
			ss << (e ? e->getId() : -1) << INNER_LEVEL_1_DELIMINATOR;
		else
			ss << e << INNER_LEVEL_1_DELIMINATOR;
	}
	return ss.str();
}

template<typename T, std::size_t Length>
typename std::enable_if<std::is_fundamental<T>::value, void>::type stringToIntArray(std::string const& str_, std::array<CopyableAtomic<T>, Length>& array_)
{
	std::stringstream ss(str_);
	std::string token;
	size_t i = 0;
	while (getline(ss, token, INNER_LEVEL_1_DELIMINATOR) && i < Length)
	{
		std::stringstream convert(token);
		T t;
		convert >> t;
		array_[i++] = t;
	}
}

template<typename T, std::size_t Length>
typename std::enable_if<std::is_enum<T>::value, void>::type stringToIntArray(std::string const& str_, std::array<CopyableAtomic<T>, Length>& array_)
{
	std::stringstream ss(str_);
	std::string token;
	int i = 0;
	while (getline(ss, token, INNER_LEVEL_1_DELIMINATOR) && i < Length)
	{
		std::stringstream convert(token);
		typename std::underlying_type<T>::type t;
		convert >> t;
		array_[i++] = static_cast<T>(t);
	}
}

template<typename Type>
std::string toString(Type const* array_, int length_)
{
	if (length_ <= 0) return "";
	std::string ret = "";
	for (int i = 0; i < length_; i++)
	{
		ret += std::to_string(array_[i]);
		ret += INNER_LEVEL_1_DELIMINATOR;
	}
	return ret;
}
template<typename T>
std::string toString(std::vector<T> const& vec_, char delim_ = INNER_LEVEL_1_DELIMINATOR)
{
	if (vec_.size() == 0) return "";
	std::stringstream ss;
	for (auto const& elem : vec_)
	{
		ss << elem << delim_;
	}
	std::string ret = ss.str();
	ret.pop_back();
	return ret;
}
template<typename T>
std::string toString(std::set<T> const& s_, char delim_)
{
	if (s_.size() == 0) return "";
	std::stringstream ss;
	for (T t : s_) ss << t << delim_;
	std::string ret = ss.str();
	ret.pop_back();
	return ret;
}
std::string toString(InstrumentFilteringCondition const& filter_);
std::string toString(Instrument const& instrument_);
std::string toString(Trade const& trade_);
std::string toString(Portfolio const& portfolio_);
std::string toString(Risk const& risk_);
std::string toString(const std::vector<std::string>& keyValuePairs_);
std::string toString(cms::Message const*);
std::string toString(cms::MapMessage const*);

std::vector<unsigned char> toByteArray(const volatile int* array_, int length_);
std::vector<unsigned char> toByteArray(const volatile OrderStatus* array_, int length_);
std::vector<unsigned char> toByteArray(const volatile PriceSuggestor* array_, int length_);
std::vector<unsigned char> toByteArray(const volatile ErrorId* array_, int length_);
std::vector<unsigned char> toByteArray(const volatile ExchangeId* array_, int length_);

template<typename T, std::size_t Size>
std::vector<unsigned char> toByteArray(std::array<std::atomic<T>, Size> const& array_)
{
	auto sizeT = sizeof(T);
	std::vector<unsigned char> arrayOfBytes(sizeT * Size);
	for (int i = 0; i < Size; ++i)
	{
		T value = array_[i];
		for (int j = 0; j < sizeT; j++)
			arrayOfBytes[sizeT * i + sizeT - 1 - j] = (value >> j * 8);
	}
	return arrayOfBytes;
}

template<typename T, std::size_t Size>
std::vector<unsigned char> toByteArray(std::array<T, Size> const& array_)
{
	auto sizeT = sizeof(T);
	std::vector<unsigned char> arrayOfBytes(sizeT * Size);
	for (size_t i = 0; i < Size; ++i)
	{
		T value = array_[i];
		for (size_t j = 0; j < sizeT; j++)
			if constexpr (is_shared_ptr<T>::value)
				arrayOfBytes[sizeT * i + sizeT - 1 - j] = ((value ? value->getId() : -1) >> j * 8);
			else
				arrayOfBytes[sizeT * i + sizeT - 1 - j] = (value >> j * 8);
	}
	return arrayOfBytes;
}

template<typename Iter>
std::vector<unsigned char> toByteArray(Iter begin_, Iter end_)
{
	auto sizeT = sizeof(*begin_);
	auto size = std::distance(begin_, end_);
	std::vector<unsigned char> arrayOfBytes(sizeT * size);
	size_t i = 0;
	for (; begin_ != end_; ++begin_)
	{
		for (int j = 0; j < sizeT; j++)
			arrayOfBytes[sizeT * i++ + sizeT - 1 - j] = (*begin_ >> j * 8);
	}
	return arrayOfBytes;
}

std::unique_ptr<cms::MapMessage> toMapMessage(InstrumentFilteringCondition const&);
std::unique_ptr<cms::MapMessage> toMapMessage(Instrument const&);
std::unique_ptr<cms::MapMessage> toMapMessage(Trade const&);
std::unique_ptr<cms::MapMessage> toMapMessage(Portfolio const&);
std::unique_ptr<cms::MapMessage> toMapMessage(Risk const&);
std::unique_ptr<cms::MapMessage> toMapMessage(std::vector<std::string> const&);

std::string getDateTimeString(std::chrono::system_clock::time_point t);
std::string gb2312ToUtf8(const char* charGb2312);
std::string systemTimePointToString(std::chrono::system_clock::time_point time_);

inline int64_t expiryDateToLong(ExpiryDateType expiryDate_)
{
	return expiryDate_.time_since_epoch().count();
}

inline ExpiryDateType longToExpiryDate(int64_t expiryDate_)
{
	return ExpiryDateType{ date::days{expiryDate_} };
}

inline ExpiryDateType intDateToExpiryDate(int intDate_)
{
	date::year year{ intDate_ / 10000 };
	date::month month{ static_cast<unsigned>(intDate_ / 100 % 100) };
	date::day day{ static_cast<unsigned>(intDate_ % 100) };
	return ExpiryDateType{ year / month / day };
}
enum class RoundPolicy
{
    RoundToNearest,
    RoundDown,
    RoundUp,
};
double round2Tick(double price_, double tick_, RoundPolicy roundPolicy_ = RoundPolicy::RoundToNearest);


inline log4cplus::tostream& operator<<(log4cplus::tostream& os, const TradingError& te) {
	os << static_cast<std::underlying_type<TradingError>::type>(te);
	return os;
}

log4cplus::tostream& operator<<(log4cplus::tostream& os, InfluxdbOrder const& order_);
log4cplus::tostream& operator<<(log4cplus::tostream& os, InfluxdbOrderFeed const& order_);
log4cplus::tostream& operator<<(log4cplus::tostream& os, Quote const& quoteFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, InfluxdbQuote const& quoteFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, InfluxdbQuoteFeed const& quoteFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, Exec const& exec_);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcExecOrderActionField& execActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputExecOrderField& inputExecActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputExecOrderActionField& execActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcExecOrderField& execActionFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, InfluxdbTrade const& tradeFeed);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const CThostFtdcForQuoteRspField& mdFeed);
log4cplus::tstring stringToTString(const std::string& str);

log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPITradeLoginRspInfo& loginRspInfo);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIAccountInfo& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIFundData& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPICommodityInfo& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIPositionInfo& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIDeepQuoteQryRsp& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIExchangeStateInfo& info);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIOrderInfo& OrderInfo);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIFillInfo& TradeInfo);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPINewOrder& order);

log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIReqQuoteNotice& pForQuoteRsp);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIQuotLoginRspInfo& loginRspInfo);
log4cplus::tostream& operator<<(log4cplus::tostream& os, const TapAPIQuoteWhole& info);
void loadTradeApiConfigurationJSON(std::string const& path);
ExchangeId translateEsunnyExchangeId(std::string const& exchangeId_);
std::string toString(InfluxdbRisk const& risk_);
std::string toString(PortfolioAdjust const& adjust_);
std::string toString(PositionRecord const& positionRecord_);
std::string toString(QuoteRequest const& quoteRequest_);
std::string toString(InfluxdbTrade const& trade_);

std::string toString(MarketData const& marketData);
std::string toString(Pricing const& marketData);
std::string systemDateTimePointToString(std::chrono::system_clock::time_point time_);

string toString(AbnormalInfo const& info_);
string toString(CurveParameters const& info_);

inline std::string getLocalTimeMicro()
{
	char tmBuf[80] = { 0 };
	auto tp = std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::system_clock::now());
	int _micro = (int)((std::uint64_t)tp.time_since_epoch().count() % 1000000);
	time_t unixTimestamp = std::chrono::system_clock::to_time_t(tp);
	tm* ptm = std::localtime(&unixTimestamp);
	std::snprintf(tmBuf, sizeof(tmBuf), "%04d-%02d-%02d %02d:%02d:%02d.%06d",
		ptm->tm_year + 1900, ptm->tm_mon + 1, ptm->tm_mday, ptm->tm_hour, ptm->tm_min, ptm->tm_sec, _micro);
	return tmBuf;
}

inline std::string getLocalTimeSec()
{
	char tmBuf[80] = { 0 };
	auto tp = std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::system_clock::now());
	time_t unixTimestamp = std::chrono::system_clock::to_time_t(tp);
	tm* ptm = std::localtime(&unixTimestamp);
	std::snprintf(tmBuf, sizeof(tmBuf), "%04d%02d%02d%02d%02d%02d",
		ptm->tm_year + 1900, ptm->tm_mon + 1, ptm->tm_mday, ptm->tm_hour, ptm->tm_min, ptm->tm_sec);
	return tmBuf;
}

inline uint64_t getNowTimeNs() {
    timespec ts;
    ::clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec * 1000000000 + ts.tv_nsec;
}

inline uint64_t getNowTimeS() {
    timespec ts;
    ::clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec;
}

bool pushMsgForPersist(log4cplus::Logger& logger, Quote& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger& logger, QuoteFeed& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger& logger, Order& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger& logger, OrderFeed& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger logger, Trade& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger& logger, std::string& noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_);
bool pushMsgForPersist(log4cplus::Logger logger, Risk& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb = false);
bool pushMsgForPersist(log4cplus::Logger logger, GatewayCreateOrderResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_);
bool pushMsgForPersist(log4cplus::Logger logger, GatewayCancelOrderResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_);
bool pushMsgForPersist(log4cplus::Logger logger, GatewayCreateQuoteResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_);
bool pushMsgForPersist(log4cplus::Logger logger, GatewayCancelQuoteResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_);
bool pushMsgForPersist(const Instrument& arg, bool isAfterReset = false);

bool pushMsgForPersist(log4cplus::Logger logger, CurveParameters& arg);
bool pushMsgForPersist(const Pricing& arg);

// 策略的所有日志归一到一个统一的日志服务
// MarketData Order Quote Trade Risk std::string

bool pushLogForStrategy(log4cplus::Logger& logger, const MarketData& arg, char const* noteStr, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL);
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const MarketData& arg, uint64_t nowTime_=0)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const MarketData& arg, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Order &arg, char const* noteStr, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL);
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const Order &arg, uint64_t nowTime_=0)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const Order &arg, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Risk &arg, char const* noteStr, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL);
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const Risk &arg, uint64_t nowTime_=0)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const Risk &arg, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Quote &arg, char const* noteStr, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL);
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const Quote &arg, uint64_t nowTime_=0)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const Quote &arg, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Trade &arg, char const* noteStr, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL);
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const Trade &arg, uint64_t nowTime_=0)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const Trade &arg, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(logger, arg, noteStr, lineNum_, nowTime_, level);
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, LogVec<MulKeyValueItem>& mkv, uint64_t nowTime_=0);

template<typename T>
inline bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const T& value, uint64_t nowTime_=0)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}

    LogKeyValue<T> log;
    log.value = value;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, noteStr << ":" << value);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, noteStr << ":" << value);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, noteStr << ":" << value);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, noteStr << ":" << value);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, noteStr << ":" << value);
			break;
		default:
			break;
		}
    }
    return ret;
}
template<typename T>
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const T& value, const uint32_t lineNum_, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy<T>(level, lineNum_, logger, noteStr, value, nowTime_);
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const std::string& value, uint64_t nowTime_=0);
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, const std::string& value, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(level, lineNum_, logger, noteStr, value, nowTime_);
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, char const* value="", uint64_t nowTime_=0);
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, char const* value="", const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(level, lineNum_, logger, noteStr, value, nowTime_);
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, char* value, uint64_t nowTime_=0);
inline bool pushLogForStrategy(log4cplus::Logger& logger, char const* noteStr, char* value, const uint32_t lineNum_=__LINE__, uint64_t nowTime_=0, int level=OMM_INFO_LOG_LEVEL)
{
    return pushLogForStrategy(level, lineNum_, logger, noteStr, value, nowTime_);
}

inline bool doubleDiffCheck(double const& v1, double const& v2, double threshold=EPSILON_FOR_EQUALITY_COMPARISON) {
	auto diff = abs(v1 - v2);
	if (!(isnan(v1) && isnan(v2))
		&& (diff >= threshold || isnan(diff)))
	{
		return true;
	}
	return false;
}

template<std::size_t Size>
bool DoubleArrayDiffCheck(std::array<CopyableAtomic<double>, Size> const& array1, std::array<CopyableAtomic<double>, Size> const& array2, double threshold=EPSILON_FOR_EQUALITY_COMPARISON)
{
	for (size_t i = 0; i < Size; ++i)
	{
		if (doubleDiffCheck(array1[i], array2[i], threshold)) {
			return true;
		}
	}
	return false;
}

