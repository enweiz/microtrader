#include <algorithm>
#include <log4cplus/loggingmacros.h>
#include "Strategy.h"
#include "functions.h"
#include "OrderService.h"
#include "InstrumentManager.h"
#include "StrategyManager.h"
#include "PortfolioManager.h"
#include "RiskService.h"
#include <sstream>
#include <thread>
#include <unistd.h>
#include <sys/syscall.h>

static std::mutex _cpuAffinityMutex;
constexpr int MAX_STOP_STRATEGY_RETRY = 60;

StrategyGroup::StrategyGroup(int id_) :_strategyGroupId(id_)
{
	auto loggerName = "StrategyGroup" + to_string(_strategyGroupId);
	initializeLogger(stringToTString(loggerName), 100 * (1 << 20), 10);
	_logger = log4cplus::Logger::getInstance(stringToTString(loggerName));
    _strategy_log_level = STRATEGY_LOG_LEVEL;

    if (OMM_INFO_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    }
    else if (OMM_WARN_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    }
    else if (OMM_ERROR_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    }
    else if (OMM_FATAL_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    }
    else
    {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }
}

void StrategyGroup::startStrategy(int strategyId_, std::shared_ptr<Strategy> pStrategy_)
{
	if (!pStrategy_) return;

	StrategyGroupMessage newMessage;
	newMessage.mandate = StrategyGroupMandate::START_STRATEGY;
	newMessage.pStrategy = pStrategy_;
	newMessage.strategyId = strategyId_;
	_strategyGroupMessageQueue.try_enqueue(newMessage);
	if (!_groupIsRunning)
	{
		if (_thread != nullptr && _thread->joinable()) _thread->join();

        StrategyGroupMessage newMessage;
        while (_strategyGroupMessageQueue.try_dequeue(newMessage))
        {
            onStrategyGroupMessage(newMessage);
        }
        for (auto it = _appliedStrategyMap.begin(); it != _appliedStrategyMap.end(); it++)
        {
            auto pStrategy = it->second;
            if (pStrategy->_isAffinity)
            {
                _isAffinity = true;
            }
            // 等到绑上核了，再设置成true
            pStrategy->_isAffinity = false;
        }

		_groupIsRunning = true;
		_thread = std::make_shared<thread>(&StrategyGroup::run, this);
		std::string str = "策略组开始 _strategyGroupId=";
		str += to_string(_strategyGroupId);
		pushLogForStrategy(_logger,  str.c_str(), "",  __LINE__, 0);
	}
}

void StrategyGroup::stopStrategy(int strategyId_)
{
	StrategyGroupMessage newMessage;
	newMessage.mandate = StrategyGroupMandate::STOP_STRATEGY;
	newMessage.strategyId = strategyId_;
	_strategyGroupMessageQueue.try_enqueue(newMessage);
}

void StrategyGroup::run()
{
    // 策略组线程绑核
    if (_isAffinity)
    {
        _isAffinity = false;
        unique_lock<mutex> lck(_cpuAffinityMutex);
        if (STRATEGY_CPU_AFFINITY_NUM_SET.size() > 0)
        {
            _cpu_affinity_num = *STRATEGY_CPU_AFFINITY_NUM_SET.begin();
            if (_cpu_affinity_num > 0)
            {
                cpu_set_t mySet;
                CPU_ZERO(&mySet);
                CPU_SET(_cpu_affinity_num, &mySet);
                if (sched_setaffinity(0, sizeof(cpu_set_t), &mySet))
                {
                    LOG4CPLUS_ERROR(_logger, "Set cpu affinity failed, _strategyGroupId:" << _strategyGroupId << " _cpu_affinity_num:" << _cpu_affinity_num);
                    _cpu_affinity_num = -1;
                }
                else
                {
                    STRATEGY_CPU_AFFINITY_NUM_SET.erase(_cpu_affinity_num);
                    _isAffinity = true;
                    for (auto it = _appliedStrategyMap.begin(); it != _appliedStrategyMap.end(); it++)
                    {
                        auto pStrategy = it->second;
                        pStrategy->_isAffinity = true;
                    }
                    LOG4CPLUS_WARN(_logger, "Set cpu affinity success, _strategyGroupId:" << _strategyGroupId
                            << " _cpu_affinity_num:" << _cpu_affinity_num << " threadid:" << syscall(SYS_gettid));
                }
            }
            else
            {
                LOG4CPLUS_WARN(_logger, "no cpu affinity, _strategyGroupId:" << _strategyGroupId << " _cpu_affinity_num:" << _cpu_affinity_num);
            }
        }
        lck.unlock();
    }
    for (auto it = _appliedStrategyMap.begin(); it != _appliedStrategyMap.end(); it++)
    {
        auto pStrategy = it->second;
        StrategyManager::getInstance().publishStrategy(pStrategy);
    }

	while (_groupIsRunning)
	{
		StrategyGroupMessage newMessage;
		while (_strategyGroupMessageQueue.try_dequeue(newMessage))
		{
			onStrategyGroupMessage(newMessage);
		}

		doStrategyGroupJob();

        updateLogLevel();
	}


    // affinity解绑定，回收相应affinity_num
    unique_lock<mutex> lckRoll(_cpuAffinityMutex);
    if (_cpu_affinity_num != -1)
    {
        STRATEGY_CPU_AFFINITY_NUM_SET.insert(_cpu_affinity_num);
        LOG4CPLUS_WARN(_logger, "release cpu affinity, _strategyGroupId:" << _strategyGroupId << " _cpu_affinity_num:" << _cpu_affinity_num);
        _cpu_affinity_num = -1;
        _isAffinity = false;
    }
    lckRoll.unlock();
}

void StrategyGroup::onStrategyGroupMessage(StrategyGroupMessage newMessage_)
{
	switch (newMessage_.mandate)
	{
	case StrategyGroupMandate::START_STRATEGY:
		doStartStrategy(newMessage_.strategyId, newMessage_.pStrategy);
		break;
	case StrategyGroupMandate::STOP_STRATEGY:
		doStopStrategy(newMessage_.strategyId);
		break;
	default:
		break;
	}
}

void StrategyGroup::doStartStrategy(int strategyId_, std::shared_ptr<Strategy> pStrategy_)
{
	if (pStrategy_->dependStart())
	{
	    if (_groupIsRunning && pStrategy_->_isAffinity != _isAffinity)
        {
            pStrategy_->_isAffinity = _isAffinity;
            auto databaseStrategy = pStrategy_->getDatabaseStrategy();
            if (false == DatabaseManager::getInstance().syncUpdateStrategy(databaseStrategy))
            {
                LOG4CPLUS_ERROR(_logger, "Strategy" << pStrategy_->getId() << "无法更新，因为数据库操作失败！");
            }
        }
		StrategyManager::getInstance().publishStrategy(pStrategy_);
		_appliedStrategyMap[strategyId_] = pStrategy_;
		pushLogForStrategy(_logger, "启动策略 ID=", strategyId_, __LINE__, 0);
	}
}

bool StrategyGroup::isStrategyStopped(int strategyId_)
{
	auto it = _appliedStrategyMap.find(strategyId_);
	if (it != _appliedStrategyMap.end())
    {
        return false;
    }
    else
    {
        return true;
    }
}

void StrategyGroup::doStopStrategy(int strategyId_)
{
	if (auto it = _appliedStrategyMap.find(strategyId_); it != _appliedStrategyMap.end())
	{
		auto pStrategy = it->second;
		pStrategy->dependStop();
		pushLogForStrategy(_logger, "策略停止中", strategyId_, __LINE__, 0);
		return;
	}
}

void StrategyGroup::doStrategyGroupJob()
{
	if (_appliedStrategyMap.empty())
	{
		_groupIsRunning = false;
		pushLogForStrategy(_logger, "策略组结束.ID=", _strategyGroupId, __LINE__, 0);
		return;
	}

	for (auto it = _appliedStrategyMap.begin(); it != _appliedStrategyMap.end(); ) {
		auto pStrategy = it->second;
		if (pStrategy->_isRunning)
        {
            pStrategy->doStrategyJobs();
			++it;
        }
		else
		{
			// 停策略清理留单的时间间隔1s，最大尝试60次
			if (std::chrono::system_clock::now() - pStrategy->_lastStopStrategyTime < 1s)
			{
				// 小于1s，不进行操作
				it++;
				continue;
			}

			if (pStrategy->_stopStrategyCount >= MAX_STOP_STRATEGY_RETRY)
			{
				// 大于等于60次，不进行操作
				// 但是不清理这个pStrategy
				// it++;
				// continue;

				// 第二种实现方式 清理掉 不影响策略组线程的退出
				pushLogForStrategy(pStrategy->_logger, "停止策略失败", pStrategy->getId(), __LINE__, 0);
				pStrategy->_strategyStatus = STRATEGY_STATUS_STOP_ERROR;
				it = _appliedStrategyMap.erase(it);

				// 给予策略重新启动的机会
				pStrategy->_canDoStop = false;
				pStrategy->_canDoStart = true;
				pStrategy->_stopStrategyCount = 0;
				// 给予策略重新启动的机会 end
				
				continue;
			}

			auto ret = pStrategy->cleanUpStrategyJobs();
			if (ret)
			{
				pStrategy->_strategyStatus = STRATEGY_STATUS_STOPPED;
				pStrategy->_canDoStop = false;
				pStrategy->_canDoStart = true;
				pStrategy->_stopStrategyCount = 0;
				pushLogForStrategy(pStrategy->_logger, "策略成功停止 ID=", pStrategy->getId(), __LINE__, 0);				
				it = _appliedStrategyMap.erase(it);
				
			}
			else
			{
				pushLogForStrategy(pStrategy->_logger, "停止策略失败", pStrategy->getId(), __LINE__, 0);
				pStrategy->_strategyStatus = STRATEGY_STATUS_STOP_ERROR;
				++it;
			}
			StrategyManager::getInstance().publishStrategy(pStrategy);
		}
	}
}

Strategy::Strategy(int id_, PriceSuggestor priceSuggestor_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	std::set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired, bool beGrouped_, int groupId_, bool isAffinity_, MessagingService* pMessagingService_) :
	_strategyId(id_), _priceSuggestor(priceSuggestor_), _portfolioId(portfolioId_), _strategyTypeId(strategyTypeId_),
	_isAlive(isAlive_), _strategyStatus(strategyStatus_), _comments(comments_), _canDoStart(true), _canDoStop(false), _isRunning(false),
	_appliedInstruments(appliedInstruments_), _parameterString(parameters_), _level(level_), _isQuotingStrategy(isQuotingStrategy_),
	_useQuote(useQuoteService_), _isQuoteDeleteRequired(isQuoteDeleteRequired), _beGrouped(beGrouped_), _groupId(groupId_), _isAffinity(isAffinity_), _pMessagingService(pMessagingService_)
{
	_loggerName = "Strategy" + to_string(_strategyId);
	initializeLogger(stringToTString(_loggerName), 200 * (1 << 20), 20);
	_logger = log4cplus::Logger::getInstance(stringToTString(_loggerName));

    _strategy_log_level = STRATEGY_LOG_LEVEL;
    if (OMM_INFO_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    }
    else if (OMM_WARN_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    }
    else if (OMM_ERROR_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    }
    else if (OMM_FATAL_LOG_LEVEL == STRATEGY_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    }
    else
    {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }

	_parameterNameList.push_back("default parameter");
	setParameters(parameters_);
}


void Strategy::processMessage(Trade const& trade_)
{
}

void Strategy::processMessage(Order const& order_)
{
}

void Strategy::processMessage(Quote const& quote_)
{
}

void Strategy::processMessage(CreateQuoteResponse const& rsp_)
{
}
void Strategy::processMessage(CancelQuoteResponse const& rsp_)
{
}

void Strategy::processRisks()
{
	Risk risk;
	while (_riskQueue.try_dequeue(risk))
	{
		if (risk.portfolioId == _portfolioId)
		{
			_riskMapCache[risk.instrumentId] = risk;
		}
	}
}

bool Strategy::initStrategyJobs()
{
	try
	{
		OrderService::getInstance().registerTradeListener(this);
		RiskService::getInstance().registerRiskListener(this);
		return  true;
	}
	catch (exception& e)
	{
		pushLogForStrategy(_logger, "初始化策略的过程中出现异常.异常信息:", e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = STRATEGY_STATUS_START_ERROR;
		OrderService::getInstance().unregisterTradeListener(this);
		RiskService::getInstance().unregisterRiskListener(this);
		return false;
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "初始化策略的过程中出现异常.异常信息: 无", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = STRATEGY_STATUS_START_ERROR;
		OrderService::getInstance().unregisterTradeListener(this);
		RiskService::getInstance().unregisterRiskListener(this);
		return false;
	}
}

bool Strategy::cleanUpStrategyJobs()
{
	OrderService::getInstance().unregisterTradeListener(this);
	RiskService::getInstance().unregisterRiskListener(this);
	return true;
}

void Strategy::doStrategyJobs()
{
    Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto&& arg){processMessage(arg);}, feed);
    }

	processRisks();
	strategyMain();
}

bool Strategy::start()
{
	try
	{
		bool canDoStart = true;
		if (_canDoStart.compare_exchange_strong(canDoStart, false) == false)
		{
			pushLogForStrategy(_logger, "已启动！不再重启！", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
			return false;
		}
		if (!initStrategyJobs())
		{
			cleanUpStrategyJobs();
			_canDoStart = true;
			return false;
		}
		_strategyStatus = STRATEGY_STATUS_STARTED;
		_isRunning = true;
		if (_thread != nullptr && _thread->joinable()) _thread->join();
		_thread = std::make_shared<thread>(&Strategy::run, this);
		_canDoStop = true;
		pushLogForStrategy(_logger, "策略准备开始 ID=", _strategyId, __LINE__, 0);
		return true;
	}
	catch (exception& e)
	{
		pushLogForStrategy(_logger, "运行策略的过程中出现异常.异常信息:", e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = STRATEGY_STATUS_START_ERROR;
		_isRunning = false;
		if (_thread != nullptr && _thread->joinable()) _thread->join();
		_thread = nullptr;
		_canDoStop = false;
		_canDoStart = true;
		return false;
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "运行策略的过程中出现异常.异常信息: 无", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = STRATEGY_STATUS_START_ERROR;
		_isRunning = false;
		if (_thread != nullptr && _thread->joinable()) _thread->join();
		_thread = nullptr;
		_canDoStop = false;
		_canDoStart = true;
		return false;
	}
}

bool Strategy::stop()
{
	try
	{
        if (_canDoStop)
        {
            _isRunning = false;
			return true;
        }
        else
        {
            pushLogForStrategy(_logger, "策略已停止！不再停止！ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
        }
        return true;
	}
	catch (const exception& e)
	{
		std::string str = "停止策略时出现异常, ID=";
		str += to_string(_strategyId);
		str += " 异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = StrategyStatus::STRATEGY_STATUS_STOP_ERROR;
		cleanUpStrategyJobs();
		_canDoStop = true;
		_canDoStart = false;
		return false;
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "停止策略时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		_strategyStatus = StrategyStatus::STRATEGY_STATUS_STOP_ERROR;
		_canDoStop = true;
		_canDoStart = false;
		return false;
	}
}

void Strategy::run()
{
    // 策略线程绑核
    if (_isAffinity)
    {
        _isAffinity = false;
        unique_lock<mutex> lck(_cpuAffinityMutex);
        if (STRATEGY_CPU_AFFINITY_NUM_SET.size() > 0)
        {
            _cpu_affinity_num = *STRATEGY_CPU_AFFINITY_NUM_SET.begin();
            if (_cpu_affinity_num > 0)
            {
                cpu_set_t mySet;
                CPU_ZERO(&mySet);
                CPU_SET(_cpu_affinity_num, &mySet);
                if (sched_setaffinity(0, sizeof(cpu_set_t), &mySet))
                {
                    LOG4CPLUS_ERROR(_logger, "Set cpu affinity failed, _strategyId:" << _strategyId << " _cpu_affinity_num:" << _cpu_affinity_num);
                    _cpu_affinity_num = -1;
                }
                else
                {
                    _isAffinity = true;
                    STRATEGY_CPU_AFFINITY_NUM_SET.erase(_cpu_affinity_num);
                    LOG4CPLUS_WARN(_logger, "Set cpu affinity success, _strategyId:" << _strategyId
                            << " _cpu_affinity_num:" << _cpu_affinity_num << " threadid:" << syscall(SYS_gettid));
                }
            }
            else
            {
                LOG4CPLUS_WARN(_logger, "no cpu affinity, _strategyId:" << _strategyId << " _cpu_affinity_num:" << _cpu_affinity_num);
            }
        }
        lck.unlock();
    }
	StrategyManager::getInstance().publishStrategy(this);

	while (_isRunning)
	{
		if (_strategyStatus == STRATEGY_STATUS_STARTED)
		{
			try
			{
				doStrategyJobs();
                updateLogLevel();
			}
			catch (const exception& e)
			{
				pushLogForStrategy(_logger, "运行策略过程中出现异常.异常信息：", e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
				_strategyStatus = STRATEGY_STATUS_RUNNING_ERROR;
			}
			catch (...)
			{
				pushLogForStrategy(_logger, "运行策略过程中出现异常.异常信息无.", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
				_strategyStatus = STRATEGY_STATUS_RUNNING_ERROR;
			}
		}
	}

	// 策略自己负责撤单的逻辑执行
	while (_canDoStop)
	{
		auto ret = cleanUpStrategyJobs();
		if (ret)
		{
			_strategyStatus = STRATEGY_STATUS_STOPPED;
			_canDoStop = false;
			_canDoStart = true;
			_stopStrategyCount = 0;
			pushLogForStrategy(_logger, "策略成功停止 ID=", _strategyId, __LINE__, 0);
		}
		else
		{
			pushLogForStrategy(_logger, "策略停止失败 ID=", _strategyId, __LINE__, 0);
			_strategyStatus = STRATEGY_STATUS_STOP_ERROR;
		}
		StrategyManager::getInstance().publishStrategy(this);
		std::this_thread::sleep_for(std::chrono::milliseconds(1000));
		// 尝试60次 大概1min的时间 如果策略没有停成功 该线程退出 使用stopButton或者重启服务端进行撤单动作
		if (_stopStrategyCount >= MAX_STOP_STRATEGY_RETRY)
		{
			// 给予策略重新启动的机会
			_canDoStop = false;
			_canDoStart = true;
			_stopStrategyCount = 0;
			// 给予策略重新启动的机会 end

			break;
		}
	}

    // affinity解绑定，回收相应affinity_num
    unique_lock<mutex> lckRoll(_cpuAffinityMutex);
    if (_cpu_affinity_num != -1)
    {
        STRATEGY_CPU_AFFINITY_NUM_SET.insert(_cpu_affinity_num);
        LOG4CPLUS_WARN(_logger, "release cpu affinity, _strategyId:" << _strategyId << " _cpu_affinity_num:" << _cpu_affinity_num);
        _cpu_affinity_num = -1;
    }
    lckRoll.unlock();
}

std::string Strategy::getParameterNameList()
{
	std::stringstream ss;
	for (auto& parametername : _parameterNameList)
	{
		ss << parametername << INNER_LEVEL_1_DELIMINATOR;
	}
	return ss.str();
}

std::string Strategy::toString() const
{
	std::stringstream ss;
	ss << "strategyid" << LEVEL_3_DELIMINATOR << _strategyId << LEVEL_2_DELIMINATOR
		<< "pricesuggestor" << LEVEL_3_DELIMINATOR << static_cast<int>(_priceSuggestor) << LEVEL_2_DELIMINATOR
		<< "portfolioid" << LEVEL_3_DELIMINATOR << _portfolioId << LEVEL_2_DELIMINATOR
		<< "strategytypeid" << LEVEL_3_DELIMINATOR << _strategyTypeId << LEVEL_2_DELIMINATOR
		<< "comments" << LEVEL_3_DELIMINATOR << _comments << LEVEL_2_DELIMINATOR
		<< "isalive" << LEVEL_3_DELIMINATOR << _isAlive << LEVEL_2_DELIMINATOR
		<< "strategystatus" << LEVEL_3_DELIMINATOR << static_cast<int>(_strategyStatus) << LEVEL_2_DELIMINATOR
		<< "level" << LEVEL_3_DELIMINATOR << _level << LEVEL_2_DELIMINATOR
		<< "isquoting" << LEVEL_3_DELIMINATOR << _isQuotingStrategy << LEVEL_2_DELIMINATOR
		<< "begrouped" << LEVEL_3_DELIMINATOR << _beGrouped << LEVEL_2_DELIMINATOR
		<< "groupid" << LEVEL_3_DELIMINATOR << _groupId << LEVEL_2_DELIMINATOR
		<< "isAffinity" << LEVEL_3_DELIMINATOR << _isAffinity << LEVEL_2_DELIMINATOR;
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	size_t instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	if (instruments)
	{
		int count = 0;
		for (auto instrumentIndex : _appliedInstruments)
		{
			if (instrumentIndex < 0 || static_cast<unsigned>(instrumentIndex) >= instrumentsSize) continue;
			ss << instruments[instrumentIndex].instrumentId;
			if (count++ == 0) ss << INNER_LEVEL_1_DELIMINATOR;
		}
	}
	ss << LEVEL_2_DELIMINATOR;
	ss << "parameters" << LEVEL_3_DELIMINATOR << getParameters() << LEVEL_2_DELIMINATOR;
	ss << "parameternamelist" << LEVEL_3_DELIMINATOR;
	for (auto& parameterName : _parameterNameList)
	{
		ss << parameterName << INNER_LEVEL_1_DELIMINATOR;
	}
	return ss.str();
}

void Strategy::onTrade(Trade const& trade_)
{
	try
	{
		if (trade_.strategyId != _strategyId)
			return;
		if (!_feedQueue.try_enqueue(trade_))
		{
			pushLogForStrategy(_logger, "Failed Allocating Memory.", "", __LINE__, 0, OMM_FATAL_LOG_LEVEL);
			assert(false); return;
		}
	}
	catch (std::exception const& e)
	{
		std::string str = "将Trade推入队列时出现异常, ID=";
		str += to_string(_strategyId);
		str += " 异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "将Trade推入队列时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

void Strategy::onOrder(Order const& order_)
{
	try
	{
		if (order_.strategyId != _strategyId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
		if (retries >= MAX_SEND_RETRIES) {
			std::string str = "将Order推入队列(";
			str += to_string(_strategyId);
			str += ")时出现超过最大尝试次数. Order:";
			pushLogForStrategy(_logger, order_, str.c_str(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		}
	}
	catch (std::exception const& e)
	{
		std::string str = "将Order推入队列时出现异常, ID=";
		str += to_string(_strategyId);
		str += " 异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "将Order推入队列时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

void Strategy::onQuote(Quote const& quote_)
{
	try
	{
		if (quote_.strategyId != _strategyId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(quote_));
		if (retries >= MAX_SEND_RETRIES) {
			std::string str = "将Quote推入队列(";
			str += to_string(_strategyId);
			str += ")时出现超过最大尝试次数. Quote:";
			pushLogForStrategy(_logger, quote_, str.c_str(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		}
	}
	catch (std::exception const& e)
	{
		std::string str = "将Quote推入队列时出现异常, ID=";
		str += to_string(_strategyId);
		str += " 异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "将Quote推入队列时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

//dev新增
void Strategy::onQuoteResponse(CreateQuoteResponse const& rsp_)
{
    if(!_feedQueue.try_enqueue(rsp_))
    {
        LOG4CPLUS_WARN(_logger, "CreateQuoteResponse enqueue failed.");
    }
}
void Strategy::onQuoteResponse(CancelQuoteResponse const& rsp_)
{
    if(!_feedQueue.try_enqueue(rsp_))
    {
        LOG4CPLUS_WARN(_logger, "CancelQuoteResponse enqueue failed.");
    }
}

bool Strategy::deleteQuote(InternalOrderIdType internalId_, Quote & quote_)
{
    CancelQuoteRequest request;
    LOG4CPLUS_DEBUG(_logger, "Delete Quote[" << internalId_ << "]");
    request.internalId = internalId_;
    if (quote_.cancelTriggerTime == 0)
    {
        request.triggerTime = _eventTriggerTime;
    }
    else
    {
        request.triggerTime = quote_.cancelTriggerTime;
    }

    if (quote_.cancelTriggerEvent == TriggerEvent::None)
    {
        request.triggerEvent = _currentTriggerEvent;
    }
    else
    {
        request.triggerEvent = quote_.cancelTriggerEvent;
    }

    if (NULL != quote_.pInstrument)
    {
        auto const& instrument = *quote_.pInstrument;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                request.ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                request.gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }
    }

    OrderService::getInstance().pushMessage(request);
    return true;
}

//dev新增end

void Strategy::onRisk(Risk const& risk_)
{
	try
	{
		if (_appliedInstruments.find(hashInstrumentId(risk_.instrumentId)) == _appliedInstruments.end() || risk_.portfolioId != _portfolioId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_riskQueue.try_enqueue(risk_));
		if (retries >= MAX_SEND_RETRIES)
		{
			std::string str = "将Risk推入队列时出现超过最大尝试次数, ID=";
			str += to_string(_strategyId);
			str += " Risk:";
			pushLogForStrategy(_logger, risk_, str.c_str(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		}
	}
	catch (std::exception const& e)
	{
		std::string str = "将Risk推入队列时出现异常, ID=";
		str += to_string(_strategyId);
		str += " 异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "将Risk推入队列时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

bool Strategy::sendOrder(Order& order_)
{
	order_.volumeTotal = order_.volumeOriginalTotal;
	order_.volumeTraded = 0;
	order_.orderStatus = PENDING_ADD;
	order_.level = _level;
	order_.strategyId = _strategyId;
	order_.portfolioId = _portfolioId;
	order_.sender = this;
    if (order_.createTriggerEvent == TriggerEvent::None)
    {
        order_.createTriggerEvent = _currentTriggerEvent;
    }
    if (order_.createTriggerTime == 0)
    {
        order_.createTriggerTime = _eventTriggerTime;
    }
	pushLogForStrategy(_logger, order_, "策略准备下单, order:", __LINE__, 0, OMM_ALL_LOG_LEVEL);

    if (NULL != order_.pInstrument)
    {
        auto const& instrument = *order_.pInstrument;

        order_.timeOfMarketDataAtSend = instrument.marketDataRecvOriginTime;
        order_.suggestedMidPrice = instrument.suggestedMidPrice;
        order_.minBidSpread = instrument.minBidSpread;
        order_.minAskSpread = instrument.minAskSpread;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                order_.ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                order_.gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }
    }
    CreateOrderRequest request;
    request.order = order_;
	return OrderService::getInstance().pushMessage(request);
}

bool Strategy::sendOrderWithoutFeedBack(Order& order_)
{
	order_.volumeTotal = order_.volumeOriginalTotal;
	order_.volumeTraded = 0;
	order_.orderStatus = PENDING_ADD;
	order_.level = _level;
	order_.strategyId = _strategyId;
	order_.portfolioId = _portfolioId;
	//order_.sender = this;
    if (order_.createTriggerEvent == TriggerEvent::None)
    {
        order_.createTriggerEvent = _currentTriggerEvent;
    }
    if (order_.createTriggerTime == 0)
    {
        order_.createTriggerTime = _eventTriggerTime;
    }
	pushLogForStrategy(_logger, order_, "策略准备下单, order:", __LINE__, 0, OMM_ALL_LOG_LEVEL);

    if (NULL != order_.pInstrument)
    {
        auto const& instrument = *order_.pInstrument;

        order_.timeOfMarketDataAtSend = instrument.marketDataRecvOriginTime;

        order_.suggestedMidPrice = instrument.suggestedMidPrice;
        order_.minBidSpread = instrument.minBidSpread;
        order_.minAskSpread = instrument.minAskSpread;
    }
    CreateOrderRequest request;
    request.order = order_;
	return OrderService::getInstance().pushMessage(request);
}


bool Strategy::deleteOrder(Order& order_)
{
	order_.orderStatus = PENDING_DELETE;
	pushLogForStrategy(_logger, order_, "策略准备撤单, order:", __LINE__, 0, OMM_ALL_LOG_LEVEL);

    uint64_t ommBaseInstrumentMdTime = 0;
    uint64_t gatewayBaseInstrumentMdTime = 0;
    if (NULL != order_.pInstrument)
    {
        auto const& instrument = *order_.pInstrument;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }
    }

    if (order_.cancelTriggerEvent == TriggerEvent::None)
    {
        CancelOrderRequest request(order_.internalId, _eventTriggerTime, _currentTriggerEvent);
        request.ommBaseInstrumentMdTime = ommBaseInstrumentMdTime;
        request.gatewayBaseInstrumentMdTime = gatewayBaseInstrumentMdTime;
        return OrderService::getInstance().pushMessage(request);
    }
    else
    {
        CancelOrderRequest request(order_.internalId, order_.cancelTriggerTime, order_.cancelTriggerEvent);
        request.ommBaseInstrumentMdTime = ommBaseInstrumentMdTime;
        request.gatewayBaseInstrumentMdTime = gatewayBaseInstrumentMdTime;
        return OrderService::getInstance().pushMessage(request);
    }
}


bool Strategy::sendQuote(Quote & quote_)
{
    quote_.quoteStatus = PENDING_ADD;
    quote_.orderMotive = OrderMotive::MarketMaking;
    quote_.bidSide.volumeTotal = quote_.bidSide.volumeOriginalTotal;
    quote_.bidSide.volumeTraded = 0;
    quote_.bidSide.orderStatus = PENDING_ADD;
    quote_.askSide.volumeTotal = quote_.askSide.volumeOriginalTotal;
    quote_.askSide.volumeTraded = 0;
    quote_.askSide.orderStatus = PENDING_ADD;
    quote_.level = _level;
    quote_.strategyId = _strategyId;
    quote_.portfolioId = _portfolioId;
    quote_.sender = this;
    if (quote_.createTriggerEvent == TriggerEvent::None)
    {
        quote_.createTriggerEvent = _currentTriggerEvent;
    }
    if (quote_.createTriggerTime == 0)
    {
        quote_.createTriggerTime = _eventTriggerTime;
    }
	pushLogForStrategy(_logger, quote_, "Send Quote, Quote:", __LINE__, 0, OMM_ALL_LOG_LEVEL);
    if (NULL != quote_.pInstrument)
    {
        auto const& instrument = *quote_.pInstrument;
        quote_.timeOfMarketDataAtSend = instrument.marketDataRecvOriginTime;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                quote_.ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                quote_.gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }

        quote_.quoteVolatility = instrument.quoteVolatility;
        quote_.theoreticalVolatility = instrument.theoreticalVolatility;
    }

    CreateQuoteRequest request;
    request.quote = quote_;
    OrderService::getInstance().pushMessage(request);
    return true;
}

bool Strategy::deleteQuote(InternalOrderIdType internalId_)
{
    CancelQuoteRequest request(internalId_, _eventTriggerTime, _currentTriggerEvent);
	pushLogForStrategy(_logger, "Delete Quote, internalId_:", to_string(internalId_), __LINE__, 0, OMM_ALL_LOG_LEVEL);
    OrderService::getInstance().pushMessage(request);
    return true;
}

DatabaseStrategy Strategy::getDatabaseStrategy()
{
	DatabaseStrategy dbStrategy;
	dbStrategy.strategyId = _strategyId;
	dbStrategy.strategyTypeId = _strategyTypeId;
	dbStrategy.portfolioId = _portfolioId;
	dbStrategy.level = _level;
	dbStrategy.priceSuggestor = _priceSuggestor;
	dbStrategy.isAlive = _isAlive;
	dbStrategy.comments = _comments;
	dbStrategy.parameters = getParameters();
	dbStrategy.isQuoting = _isQuotingStrategy;
	dbStrategy.useQuote = _useQuote;
	dbStrategy.isQuoteDeleteRequired = _isQuoteDeleteRequired;
	dbStrategy.beGrouped = _beGrouped;
	dbStrategy.groupId = _groupId;
    dbStrategy.isAffinity = _isAffinity;

	return dbStrategy;
}

Order* Strategy::sendOrderWithoutInternalOrderId(Order& order_, int level_, bool MMflag)
{
	order_.volumeTotal = order_.volumeOriginalTotal;
	order_.volumeTraded = 0;
	order_.orderStatus = PENDING_ADD;
	order_.level = level_;
	order_.strategyId = _strategyId;
	order_.portfolioId = _portfolioId;
	order_.strategyLocalId = orderIdGenerator++;
	order_.sender = this;
    if (MMflag)
	{
		order_.orderMotive = OrderMotive::MarketMaking;
	}
	else
	{
		order_.orderMotive = OrderMotive::Manual;
	}

    if (NULL != order_.pInstrument)
    {
        auto const& instrument = *order_.pInstrument;

        order_.timeOfMarketDataAtSend = instrument.marketDataRecvOriginTime;

        order_.suggestedMidPrice = instrument.suggestedMidPrice;
        order_.minBidSpread = instrument.minBidSpread;
        order_.minAskSpread = instrument.minAskSpread;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                order_.ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                order_.gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }
    }
    if (order_.createTriggerEvent == TriggerEvent::None)
    {
        order_.createTriggerEvent = _currentTriggerEvent;
    }
    if (order_.createTriggerTime == 0)
    {
        order_.createTriggerTime = _eventTriggerTime;
    }
    CreateOrderRequest request;
    request.order = order_;
	if (OrderService::getInstance().pushMessage(request))
	{
		pushLogForStrategy(_logger, order_, "策略准备下单, order:", __LINE__, 0);
		_orderFeedsByInternalOrderId[order_.strategyLocalId] = order_;
		return &_orderFeedsByInternalOrderId[order_.strategyLocalId];
	}
	else
	{
		pushLogForStrategy(_logger, order_, "策略下单失败, order:", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		return nullptr;
	}
}

bool Strategy::dependStart()
{
	bool canDoStart = true;
	if (_canDoStart.compare_exchange_strong(canDoStart, false) == false)
	{
		pushLogForStrategy(_logger, "策略已启动！不再重启！ID=", to_string(_strategyId), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		return false;
	}
	if (!initStrategyJobs())
	{
		cleanUpStrategyJobs();
		_canDoStart = true;
		return false;
	}
	_strategyStatus = STRATEGY_STATUS_STARTED;
	_isRunning = true;
	_canDoStop = true;
	pushLogForStrategy(_logger, "策略准备开始 ID=", to_string(_strategyId), __LINE__, 0);
	return true;
}

bool Strategy::dependStop()
{
    if (_canDoStop)
    {
        _isRunning = false;
		return true;
    }
    else
    {
		pushLogForStrategy(_logger, "策略已停止！不再停止！ID=", to_string(_strategyId), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
    }
    return true;
}
