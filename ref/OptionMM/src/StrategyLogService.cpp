#include "StrategyLogService.h"

#include "unistd.h"

#include "ommglobals.h"
#include "functions.h"

constexpr auto RETRY_MAX_COUNT = 100;

StrategyLogService& StrategyLogService::getInstance()
{
	static StrategyLogService instance;
	return instance;
}

StrategyLogService::StrategyLogService()
{
	_logger = log4cplus::Logger::getInstance("StrategyLogService");
    _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
}

StrategyLogService::~StrategyLogService()
{
    if(!_isStopOnUnexpectedExit)
    {
        stop();
    }
}

bool StrategyLogService::stopOnUnexpectedExit()
{
    _isStopOnUnexpectedExit = true;
    return stop();
}

void StrategyLogService::initialize()
{
	LOG4CPLUS_INFO(_logger, "策略日志开始初始化……");
}

bool StrategyLogService::start()
{
	try
    {
		if (_isRunning) return true;
		if (stop())
        {
			_isRunning = true;
			_logThread = std::make_shared<thread>(&StrategyLogService::runLog, this);
			_logProcessFlag = true;
			LOG4CPLUS_INFO(_logger, "策略日志启动成功！");
			return true;
		}
        else
        {
			LOG4CPLUS_INFO(_logger, "策略日志启动失败！因为无法停止之前的日志服务！");
            throw InternalErrorCode::STRATEGY_LOG_INIT_ERROR;
            return false;
		}
	}
	catch (const exception& e)
    {
		LOG4CPLUS_ERROR(_logger, "策略日志启动失败！原因：" << e.what());
        throw InternalErrorCode::STRATEGY_LOG_INIT_ERROR;
	}
	catch (...)
    {
		LOG4CPLUS_ERROR(_logger, "策略日志启动失败！");
        throw InternalErrorCode::STRATEGY_LOG_INIT_ERROR;
	}
	// return false;
}

bool StrategyLogService::stop()
{
	try {
		_isRunning = false;
		_logProcessFlag = false;
        if (_logThread != nullptr) {
            if (_logThread->joinable()) _logThread->join();
        }
		LOG4CPLUS_INFO(_logger, "策略日志停止成功！");
		return true;
	}
	catch (const exception& e) {
		LOG4CPLUS_ERROR(_logger, "策略日志停止失败！原因：" << e.what());
	}
	catch (...) {
		LOG4CPLUS_ERROR(_logger, "策略日志停止失败！");
	}
	return false;
}

void StrategyLogService::runLog()
{
	StrategyLogMessage message;
    while(_isRunning){
        if (_logQueue.wait_dequeue_timed(message, 1ms)){
            visit([this](auto&& arg){processLogMessage(arg);}, message);
        }
    }
}

// *** MulKeyValue 
bool StrategyLogService::logMessage(MulKeyValue const& message_) {
    int retries = 0;
    while (!_logQueue.try_enqueue(message_)) {
        if (retries++ > RETRY_MAX_COUNT){
            LOG4CPLUS_ERROR(_logger, "MulKeyValue try_enqueue discarded");
            return false;
        }
    }
    return true;
}

void StrategyLogService::processLogMessage(LogKeyValue<MarketData>& message_) {
    // 各个策略对于行情的日志可能是不同的
    // 使用message_.log_note进行差异化信息的输出
    auto logger = log4cplus::Logger::getInstance(message_.logger_name);
    std::stringstream ss;
	std::string id = "";
	if (message_.value.pInstrument) id = message_.value.pInstrument->instrumentId;
    ss << message_.log_note <<  ":[" << ::toString(message_.value) << "], log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";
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

void StrategyLogService::processLogMessage(LogKeyValue<Order>& message_) {
    auto logger = log4cplus::Logger::getInstance(message_.logger_name);
    std::stringstream ss;
    ss << message_.log_note << ":[" << message_.value << "]" << ", log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";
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

void StrategyLogService::processLogMessage(LogKeyValue<Risk>& message_) {
    auto logger = log4cplus::Logger::getInstance(message_.logger_name);
    std::stringstream ss;
    ss << message_.log_note << ":[" <<  toString(message_.value) << "], log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";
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

void StrategyLogService::processLogMessage(LogKeyValue<Quote>& message_) {
    auto logger = log4cplus::Logger::getInstance(message_.logger_name);
    std::stringstream ss;
    ss << message_.log_note << ":[" << message_.value << "], log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";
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

void StrategyLogService::processLogMessage(LogKeyValue<Trade>& message_) {
    auto logger = log4cplus::Logger::getInstance(message_.logger_name);
    std::stringstream ss;
    ss << message_.log_note << ":[" << message_.value << "], log_time=" << message_.log_time << ", lineNumber=[" << message_.lineNum << "]";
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
