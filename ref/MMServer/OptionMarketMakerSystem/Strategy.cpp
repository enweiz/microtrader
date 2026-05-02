#include <algorithm>
#include <log4cplus/loggingmacros.h>
#include "Strategy.h"
#include "functions.h"
#include "OrderService.h"
#include "QuoteService.h"
#include "InstrumentManager.h"
#include "StrategyManager.h"
#include "PortfolioManager.h"
#include "RiskService.h"
#include <sstream>

Strategy::Strategy(int id_, PriceSuggestor priceSuggestor_, int portfolioId_,
    StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
    std::set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired, MessagingService* pMessagingService_):
    _strategyId(id_), _priceSuggestor(priceSuggestor_), _portfolioId(portfolioId_), _strategyTypeId(strategyTypeId_),
    _isAlive(isAlive_), _strategyStatus(strategyStatus_), _comments(comments_), _canDoStart(true), _canDoStop(false), _isRunning(false),
    _appliedInstruments(appliedInstruments_), _parameterString(parameters_), _level(level_), _isQuotingStrategy(isQuotingStrategy_),
    _useQuote(useQuoteService_), _isQuoteDeleteRequired(isQuoteDeleteRequired), _pMessagingService(pMessagingService_)
{
    _loggerName = "Strategy" + to_string(_strategyId);
    initializeLogger(stringToTString(_loggerName), 200 * (1 << 20), 20);
    _logger = log4cplus::Logger::getInstance(stringToTString(_loggerName));
	_parameterNameList.push_back("default parameter");
    setParameters(parameters_);
}

void Strategy::processTrades()
{
    Trade trade;
    while (_tradeFeedQueue.try_dequeue(trade))
    {
        auto hashedInstrumentIndex = hashInstrumentId(trade.instrumentId);
        auto instrumentIndex = InstrumentManager::getInstance().getInstruments()[hashedInstrumentIndex].instrumentIndex;
        _tradeFeedByInstrument[instrumentIndex].push(trade);
    }
}

void Strategy::processOrders()
{
    Order order;
    while (_orderFeedQueue.try_dequeue(order))
    {
        _orderFeedsByInternalOrderId[order.internalOrderId] = order;
    }
}

void Strategy::processRisks()
{
    Risk risk;
    while (_riskQueue.try_dequeue(risk))
    {
        _riskMapCache[risk.instrumentId] = risk;
    }
}

bool Strategy::initStrategyJobs()
{
    try
    {
        if (_useQuote)
            QuoteService::getInstance().registerTradeListener(this);
        else
            OrderService::getInstance().registerTradeListener(this);
        OrderService::getInstance().registerOrderListener(this);
        RiskService::getInstance().registerRiskListener(this);
        return  true;
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "初始化策略的过程中出现异常.异常信息:" << e.what());
        _strategyStatus = STRATEGY_STATUS_START_ERROR;
        if (_useQuote)
            QuoteService::getInstance().unregisterTradeListener(this);
        else
            OrderService::getInstance().unregisterTradeListener(this);
        OrderService::getInstance().unregisterOrderListener(this);
        RiskService::getInstance().unregisterRiskListener(this);
        return false;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "初始化策略的过程中出现异常.异常信息: 无");
        _strategyStatus = STRATEGY_STATUS_START_ERROR;
        if (_useQuote)
            QuoteService::getInstance().unregisterTradeListener(this);
        else
            OrderService::getInstance().unregisterTradeListener(this);
        OrderService::getInstance().unregisterOrderListener(this);
        RiskService::getInstance().unregisterRiskListener(this);
        return false;
    }
}

bool Strategy::cleanUpStrategyJobs()
{
    OrderService::getInstance().unregisterOrderListener(this);
    if (_useQuote)
        QuoteService::getInstance().unregisterTradeListener(this);
    else
        OrderService::getInstance().unregisterTradeListener(this);
    RiskService::getInstance().unregisterRiskListener(this);
    return true;
}

void Strategy::doStrategyJobs()
{
    processTrades();
    processOrders();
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
            LOG4CPLUS_ERROR(_logger, "策略" << _strategyId << "已启动！不再重启！");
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
        _thread = std::make_shared<thread>(&Strategy::run, this);
        _canDoStop = true;
        LOG4CPLUS_INFO(_logger, "策略(" << _strategyId << ")准备开始.");
        return true;
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "运行策略的过程中出现异常.异常信息:" << e.what());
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
        LOG4CPLUS_ERROR(_logger, "运行策略的过程中出现异常.异常信息: 无");
        _strategyStatus = STRATEGY_STATUS_START_ERROR;
        _isRunning = false;
        if (_thread != nullptr &&_thread->joinable()) _thread->join();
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
        bool canDoStop = true;
        if (_canDoStop.compare_exchange_strong(canDoStop, false) == false)
        {
            LOG4CPLUS_ERROR(_logger, "策略" << _strategyId << "已停止！不再停止！");
            return false;
        }
        _isRunning = false;
        if (_thread->joinable()) _thread->join();
        cleanUpStrategyJobs();
        _thread = nullptr;
        _strategyStatus = STRATEGY_STATUS_STOPPED;
        _canDoStart = true;
        LOG4CPLUS_INFO(_logger, "策略(" << _strategyId << ")成功停止.");
        return true;
    }
    catch (const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "停止策略(ID:" <<_strategyId << ")时出现异常.异常信息:" << e.what());
        _strategyStatus = StrategyStatus::STRATEGY_STATUS_STOP_ERROR;
        cleanUpStrategyJobs();
        _canDoStop = true;
        _canDoStart = false;
        return false;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "停止策略(ID:" << _strategyId << ")时出现异常.异常信息:无");
        _strategyStatus = StrategyStatus::STRATEGY_STATUS_STOP_ERROR;
        _canDoStop = true;
        _canDoStart = false;
        return false;
    }
}

void Strategy::run()
{
    while (_isRunning)
    {
        if (_strategyStatus == STRATEGY_STATUS_STARTED)
        {
            try
            {
                doStrategyJobs();
            }
            catch (const exception &e)
            {
                LOG4CPLUS_ERROR(_logger, "运行策略过程中出现异常.异常信息：" << e.what());
                _strategyStatus = STRATEGY_STATUS_RUNNING_ERROR;
            }
            catch (...)
            {
                LOG4CPLUS_ERROR(_logger, "运行策略过程中出现异常.异常信息无.");
                _strategyStatus = STRATEGY_STATUS_RUNNING_ERROR;
            }
        }
    }
}

bool Strategy::applyToInstrument(const vector<int> &instrumentList_)
{
    try
    {
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i : instrumentList_)
        {
            if (i >= instrumentSize || i < 0)
            {
                stringstream ss;
                ss << "合约索引编号(" << i << ")超出范围[0," << instrumentSize << "]";
                throw out_of_range(ss.str());
            }
            if (instruments[i].pStrategy[_level])
            {
                LOG4CPLUS_ERROR(_logger, "策略配置失败,合约(" << instruments[i].instrumentId << ")上已有策略" << instruments[i].pStrategy[_level]->_strategyId << "在运行！");
                continue;
            }
            instruments[i].pStrategy[_level].reset(this);
            LOG4CPLUS_INFO(_logger, "策略应用->" << instruments[i].instrumentId << "=" << instruments[i].pStrategy[_level]->_strategyId);
            _appliedInstruments.insert(i);
        }
        return true;
    }
    catch (const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "为合约配置策略(" << _strategyId << ")时出现异常.异常信息:" << e.what());
        return false;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "为合约配置策略(" << _strategyId << ")时出现异常.异常信息:无");
        return false;
    }
}

std::string Strategy::getParameterNameList()
{
	std::stringstream ss;
	for (auto& parametername : _parameterNameList)
	{
		ss << parametername << INNER_LEVEL_1_DELIMINATOR;
	}
	//LOG4CPLUS_DEBUG(_logger, "策略：" << _strategyId << "，参数字符串：" << ss.str());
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
        << "isquoting" << LEVEL_3_DELIMINATOR << _isQuotingStrategy << LEVEL_2_DELIMINATOR;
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
    else
    {
        LOG4CPLUS_ERROR(_logger, "Get instruments array failed...");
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
        if(!_tradeFeedQueue.enqueue(trade_))
        {
            LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory.");
            exit(1);
        }
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }
}

void Strategy::onOrder(Order const& order_)
{
    try
    {
        if (order_.strategyId != _strategyId)
            return;
        int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !_orderFeedQueue.try_enqueue(order_));
        if (retries >= MAX_SEND_RETRIES)
            LOG4CPLUS_ERROR(_logger, "将Order(" << order_  <<")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");

    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }

}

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
            LOG4CPLUS_ERROR(_logger, "将Risk(" << ::toString(risk_) << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
        }
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "将Risk推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "将Risk推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }
}

bool Strategy::sendOrder(int instrumentIndex_, int price_, int quantity_, LongShort longShort_, OpenClose openClose_, 
    ExchangeId exchangeId_, OrderType orderType_, MatchCondition matchCondition_, int internalOrderId_)
{
    Order order;
    order.orderPrice = price_;
    order.longShort = longShort_;
    order.openClose = openClose_;
    order.volumeOriginalTotal = quantity_;
    order.volumeTotal = quantity_;
    order.volumeTraded = 0;
    order.orderType = orderType_;
    order.matchCondition = matchCondition_;
    order.orderStatus = PENDING_ADD;
    order.instrumentId = InstrumentManager::getInstance().getInstruments()[instrumentIndex_].instrumentId;
    order.level = _level;
    order.strategyId = _strategyId;
    order.portfolioId = _portfolioId;
    order.sourceId = SOURCE_AUTO_TRADING;
    order.internalOrderId = internalOrderId_;
    order.exchangeId = exchangeId_;
    LOG4CPLUS_DEBUG(_logger, "策略准备下单[" << order << "]");
    return OrderService::getInstance().sendOrder(order);
}

bool Strategy::sendOrder(Order & order_)
{
    order_.volumeTotal = order_.volumeOriginalTotal;
    order_.volumeTraded = 0;
    order_.orderStatus = PENDING_ADD;
    order_.level = _level;
    order_.strategyId = _strategyId;
    order_.portfolioId = _portfolioId;
    order_.sourceId = SOURCE_AUTO_TRADING;
    LOG4CPLUS_DEBUG(_logger, "策略准备下单[" << order_ << "]");
    return OrderService::getInstance().sendOrder(order_);
}

bool Strategy::sendOrder(Order & order_, int level_)
{
	order_.volumeTotal = order_.volumeOriginalTotal;
	order_.volumeTraded = 0;
	order_.orderStatus = PENDING_ADD;
	order_.level = level_;
	order_.strategyId = _strategyId;
	order_.portfolioId = _portfolioId;
	order_.sourceId = SOURCE_AUTO_TRADING;
	LOG4CPLUS_DEBUG(_logger, "策略准备下单[" << order_ << "]");
	return OrderService::getInstance().sendOrder(order_);
}

Order* Strategy::sendOrderWithoutInternalOrderId(Order& order_, int level_, bool MMflag)
{
	order_.volumeTotal = order_.volumeOriginalTotal;
	order_.volumeTraded = 0;
	order_.orderStatus = PENDING_ADD;
	order_.level = level_;
	order_.strategyId = _strategyId;
	order_.portfolioId = _portfolioId;
	order_.internalOrderId = orderIdGenerator++;
	if (MMflag)
	{
		order_.sourceId = SOURCE_AUTO_TRADING;
	}
	else
	{
		order_.sourceId = SOURCE_MANUAL;
	}

	if (OrderService::getInstance().sendOrder(order_))
	{
		LOG4CPLUS_INFO(_logger, "策略准备下单[" << order_ << "]");
		_orderFeedsByInternalOrderId[order_.internalOrderId] = order_;
		return &_orderFeedsByInternalOrderId[order_.internalOrderId];
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "策略下单失败[" << order_ << "]");
		return nullptr;
	}
}

bool Strategy::deleteOrder(Order & order_)
{
    order_.orderStatus = PENDING_DELETE;
    LOG4CPLUS_DEBUG(_logger, "策略准备撤单[" << order_ << "]");
    return OrderService::getInstance().sendOrder(order_);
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

	return dbStrategy;
}

bool Strategy::syncDatabase()
{
	return DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
}