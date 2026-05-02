#pragma once
#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <variant>
#include "datatypes.h"

using namespace std;

#define STRATEGY_ASYNC_LOG_WARN(logger, args...)                \
    do {                                                   \
		pushLogForStrategy(OMM_WARN_LOG_LEVEL, __LINE__, logger, ##args); \
    } while (0)
#define STRATEGY_ASYNC_LOG_ERROR(logger, args...)                \
    do {                                                   \
		pushLogForStrategy(OMM_ERROR_LOG_LEVEL, __LINE__, logger, ##args); \
    } while (0)
#define STRATEGY_ASYNC_LOG_FATAL(logger, args...)                \
    do {                                                   \
		pushLogForStrategy(OMM_FATAL_LOG_LEVEL, __LINE__, logger, ##args); \
    } while (0)


#define STRATEGY_ASYNC_MKV_LOG_START(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::INFO_LOG_LEVEL), INFO_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_START_INFO(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::INFO_LOG_LEVEL), INFO_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_START_DEBUG(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::DEBUG_LOG_LEVEL), DEBUG_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_START_WARN(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::WARN_LOG_LEVEL), WARN_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_START_ERROR(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::ERROR_LOG_LEVEL), ERROR_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_START_FATAL(logger)                          \
    do {                                                        \
        auto& lg = logger;                                      \
        if (LOG4CPLUS_MACRO_LOGLEVEL_PRED (                             \
                lg.isEnabledFor (log4cplus::FATAL_LOG_LEVEL), FATAL_LOG_LEVEL)) {     \
            LogVecType logV;                                        \

#define STRATEGY_ASYNC_MKV_LOG_ADD(key, value)                  \
        logV.add({key, value});                                   \
        
#define STRATEGY_ASYNC_MKV_LOG_END(key)                  \
		    pushLogForStrategy(OMM_INFO_LOG_LEVEL, __LINE__, lg, key, logV, 0); \
        }                                                       \
    } while(0)                                                  \



#ifndef MM_NO_LOG

#define STRATEGY_ASYNC_LOG_INFO(logger, args...)                \
    do {                                                   \
		pushLogForStrategy(OMM_INFO_LOG_LEVEL, __LINE__, logger, ##args); \
    } while (0)
#define STRATEGY_ASYNC_LOG_DEBUG(logger, args...)                \
    do {                                                   \
		pushLogForStrategy(OMM_ALL_LOG_LEVEL, __LINE__, logger, ##args); \
    } while (0)

/*
#define STRATEGY_KV_LOG_INFO(logger, key, value, time)                \
    do {                                                   \
		pushLogForStrategy(OMM_INFO_LOG_LEVEL, __LINE__, logger, key, value, time); \
    } while (0)

#define STRATEGY_KV_LOG_DEBUG(logger, key, value, time)                \
    do {                                                   \
		pushLogForStrategy(OMM_ALL_LOG_LEVEL, __LINE__, logger, key, value, time); \
    } while (0)

#define STRATEGY_KV_LOG_WARN(logger, key, value, time)                \
    do {                                                   \
		pushLogForStrategy(OMM_WARN_LOG_LEVEL, __LINE__, logger, key, value, time); \
    } while (0)

#define STRATEGY_KV_LOG_ERROR(logger, key, value, time)                \
    do {                                                   \
		pushLogForStrategy(OMM_ERROR_LOG_LEVEL, __LINE__, logger, key, value, time); \
    } while (0)



#define STRATEGY_MKV_LOG_INFO(logger, mkv, time)                \
    do {                                                   \
		pushLogForStrategy(OMM_INFO_LOG_LEVEL, __LINE__, logger, "", mkv, time); \
    } while (0)

#define STRATEGY_MKV_LOG_DEBUG(logger, logEvent)                \
    do {                                                   \
		pushLogForStrategy(OMM_ALL_LOG_LEVEL, __LINE__, logger, "", mkv, time); \
    } while (0)

#define STRATEGY_MKV_LOG_WARN(logger, logEvent)                \
    do {                                                   \
		pushLogForStrategy(OMM_WARN_LOG_LEVEL, __LINE__, logger, "", mkv, time); \
    } while (0)

#define STRATEGY_MKV_LOG_ERROR(logger, logEvent)                \
    do {                                                   \
		pushLogForStrategy(OMM_ERROR_LOG_LEVEL, __LINE__, logger, "", mkv, time); \
    } while (0)
    */


#define STRATEGY_LOG_INFO(logger, logEvent)                \
    do {                                                   \
		stringstream ss;                                   \
		ss << logEvent;                                    \
		pushLogForStrategy(logger, "", ss.str().c_str(), __LINE__, 0, OMM_INFO_LOG_LEVEL); \
    } while (0)

#define STRATEGY_LOG_DEBUG(logger, logEvent)                \
    do {                                                   \
		stringstream ss;                                   \
		ss << logEvent;                                    \
		pushLogForStrategy(logger, "", ss.str().c_str(), __LINE__, 0, OMM_ALL_LOG_LEVEL); \
    } while (0)


#define STRATEGY_LOG_WARN(logger, logEvent)                \
    do {                                                   \
		stringstream ss;                                   \
		ss << logEvent;                                    \
		pushLogForStrategy(logger, "", ss.str().c_str(), __LINE__, 0, OMM_WARN_LOG_LEVEL); \
    } while (0)

#define STRATEGY_LOG_ERROR(logger, logEvent)                \
    do {                                                   \
		stringstream ss;                                   \
		ss << logEvent;                                    \
		pushLogForStrategy(logger, "", ss.str().c_str(), __LINE__, 0, OMM_ERROR_LOG_LEVEL); \
    } while (0)
#else
    #define STRATEGY_LOG_INFO(logger, logEvent)
    #define STRATEGY_LOG_DEBUG(logger, logEvent)
    #define STRATEGY_LOG_WARN(logger, logEvent)
    #define STRATEGY_LOG_ERROR(logger, logEvent)
    #define STRATEGY_ASYNC_LOG_INFO(logger, args...)
    #define STRATEGY_ASYNC_LOG_DEBUG(logger, args...)
#endif

class StrategyLogService
{
public:
	static StrategyLogService& getInstance();
	// 行情与交易接口的连接、登录事件处理
	void initialize();
	// 资源释放
	bool start();
	bool stop();

	void operator=(StrategyLogService const&) = delete;
	StrategyLogService(StrategyLogService const&) = delete;

	bool logMessage(MulKeyValue const& message_);

    template<class T>
	bool logMessage(LogKeyValue<T> const& message_);

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
    using StrategyLogMessage = std::variant<
            LogKeyValue<int>,
            LogKeyValue<int64_t>,
            LogKeyValue<uint32_t>,
            LogKeyValue<uint64_t>,
            LogKeyValue<long long>,
            LogKeyValue<float>,
            LogKeyValue<double>,
            LogKeyValue<std::string>,
            LogKeyValue<MarketData>,
            LogKeyValue<Order>,
            LogKeyValue<Risk>,
            LogKeyValue<Trade>,
            LogKeyValue<Quote>,
            MulKeyValue
            >;

    void processLogMessage(LogKeyValue<MarketData>& message_);
    //void processLogMessage(LogString& message_);
    void processLogMessage(LogKeyValue<Order>& message_);
    void processLogMessage(LogKeyValue<Risk>& message_);
    void processLogMessage(LogKeyValue<Quote>& message_);
    void processLogMessage(LogKeyValue<Trade>& message_);

    void processLogMessage(MulKeyValue& message_)
    {
        auto logger = log4cplus::Logger::getInstance(message_.logger_name);
        std::stringstream ss;
        ss << message_.log_note << ":[";
        for (auto& item : message_.mulKeyValue)
        {
            if (holds_alternative<int>(item.value))
            {
                ss << item.key << ":" << std::get<int>(item.value) << "|";
            }
            else if (holds_alternative<int64_t>(item.value))
            {
                ss << item.key << ":" << std::get<int64_t>(item.value) << "|";
            }
            else if (holds_alternative<uint32_t>(item.value))
            {
                ss << item.key << ":" << std::get<uint32_t>(item.value) << "|";
            }
            else if (holds_alternative<uint64_t>(item.value))
            {
                ss << item.key << ":" << std::get<uint64_t>(item.value) << "|";
            }
            else if (holds_alternative<long long>(item.value))
            {
                ss << item.key << ":" << std::get<long long>(item.value) << "|";
            }
            else if (holds_alternative<float>(item.value))
            {
                ss << item.key << ":" << std::get<float>(item.value) << "|";
            }
            else if (holds_alternative<double>(item.value))
            {
                ss << item.key << ":" << std::get<double>(item.value) << "|";
            }
            else if (holds_alternative<std::string>(item.value))
            {
                ss << item.key << ":" << std::get<std::string>(item.value) << "|";
            }
        }
        ss << "]";

        ss << ", log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";

        switch (message_.level)
        {
            case OMM_ALL_LOG_LEVEL:
                LOG4CPLUS_DEBUG(logger, ss.str());
                break;
            case OMM_INFO_LOG_LEVEL:
                LOG4CPLUS_INFO(logger, ss.str());
                break;
            case OMM_WARN_LOG_LEVEL:
                LOG4CPLUS_WARN(logger, ss.str());
                break;
            case OMM_ERROR_LOG_LEVEL:
                LOG4CPLUS_ERROR(logger, ss.str());
                break;
            case OMM_FATAL_LOG_LEVEL:
                LOG4CPLUS_FATAL(logger, ss.str());
                break;
            default:
                break;
        }
    }

    template<class T>
    void processLogMessage(LogKeyValue<T>& message_)
    {
        auto logger = log4cplus::Logger::getInstance(message_.logger_name);
        std::stringstream ss;
        ss << message_.log_note << ":" << message_.value << ", log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";

        switch (message_.level)
        {
            case OMM_ALL_LOG_LEVEL:
                LOG4CPLUS_DEBUG(logger, ss.str());
                break;
            case OMM_INFO_LOG_LEVEL:
                LOG4CPLUS_INFO(logger, ss.str());
                break;
            case OMM_WARN_LOG_LEVEL:
                LOG4CPLUS_WARN(logger, ss.str());
                break;
            case OMM_ERROR_LOG_LEVEL:
                LOG4CPLUS_ERROR(logger, ss.str());
                break;
            case OMM_FATAL_LOG_LEVEL:
                LOG4CPLUS_FATAL(logger, ss.str());
                break;
            default:
                break;
        }
    }

    void runLog();

	StrategyLogService();
	virtual ~StrategyLogService();
	log4cplus::Logger _logger;
    bool _logProcessFlag{false};
    std::atomic<bool> _isRunning{false};
	BlockingLockFreeMPMCQueue<StrategyLogMessage> _logQueue{1 << 20};
	std::shared_ptr<std::thread> _logThread;

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};

template<class T>
bool StrategyLogService::logMessage(LogKeyValue<T> const& message_) {
    int retries = 0;
    while (!_logQueue.try_enqueue(message_)) {
        if (retries++ > 100){
            LOG4CPLUS_ERROR(_logger, "keyValue try_enqueue discarded");
            return false;
        }
    }
    return true;
}

