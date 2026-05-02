#include <dlfcn.h>
#include <unistd.h>
#include "StrategyManager.h"
#include <string>
#include <thread>
#include <cassert>
#include <log4cplus/loggingmacros.h>
#include "functions.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "RiskService.h"
#include "Strategy.h"
#include "Strategies/PairStrategy.h"
#include "Strategies/AutoTradingWithStopLoss.h"
#include "Strategies/ButterflyStrategy.h"
#include "Strategies/BoxStrategy.h"
#include "Strategies/QuoteResponseStrategy.h"
#include "Strategies/AveragePriceStrategy.h"
#include "Strategies/ScreenedAveragePriceStrategy.h"
#include "Strategies/DeltaAdjustedAveragePriceStrategy.h"
#include "Strategies/DeltaHedgedQuotingStrategy.h"
#include "Strategies/getTrendAnalysis.h"
#include "Strategies/ReBalanceStrategy.h"
#include "Strategies/PositionBuildStrategy.h"
#include "Strategies/QuotingSpreadAdjustStrategy.h"
#include "Strategies/QuotingAdjustStrategy.h"
#include "Strategies/FutureHedgeQuotingAdjustStrategy.h"
#include "Strategies/SpikeDetectionStrategy.h"
#include "Strategies/FutureMarketMakingStrategy.h"
#include "Strategies/FutureMarketMakingQuoteStrategy.h"
#include "Strategies/FlexibleHedgeFutureMarketMakingStrategy.h"
#include "Strategies/LimitFishingStrategy.h"
#include "Strategies/AutoCloseQuotingAdjustStrategy.h"
#include "Strategies/FutureHedgeQuotingAdjustStrategy4M.h"
#include "Strategies/EnhancedFutureHedgeQuotingAdjustStrategy.h"
#include "Strategies/EnhancedFutureHedgeDetectQuotingAdjustStrategy.h"
#include "Strategies/EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy.h"

StrategyManager::StrategyManager() : _isInitialized(false)
{
    _logger = log4cplus::Logger::getInstance( stringToTString("StrategyManager"));
    setupMessageProcessor();
}

StrategyManager& StrategyManager::getInstance()
{
    static StrategyManager instance;
    return instance;
}

StrategyManager::~StrategyManager()
{
    LOG4CPLUS_INFO(_logger, "Strategy Manager开始退出！");
}

bool StrategyManager::initialize(MessagingService* pMessagingService_)
{
    bool result = false;
    try 
    {
        // 1. 初始化只可做一次
        if (_isInitialized)
        {
            LOG4CPLUS_ERROR(_logger, "StrategyManager只可以初始化一次！");
            return false;
        }
        auto strategies = DatabaseManager::getInstance().queryAllStrategies();
        for (DatabaseStrategy& strategy : strategies)
        {
            if (_size >= MAX_STRATEGY_NUM )
            {
                LOG4CPLUS_ERROR(_logger, "无法读取数据库中的策略, 超过最大策略数量" << MAX_STRATEGY_NUM);
            }
            else
            {
                LOG4CPLUS_INFO(_logger, "准备从数据库读取策略[" << strategy.toString() << "]……");
                std::set<int> emptySet;
                std::shared_ptr<Strategy> pStrategy;
                switch (strategy.strategyTypeId)
                {
                case DUMMY_STRATEGY:
                    pStrategy = make_shared<Strategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case AUTO_TRADING_WITH_STOPLOSS:
                    pStrategy = make_shared<AutoTradingWithStopLoss>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case PAIR_STRATEGY:
                    pStrategy = make_shared<PairStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case BUTTERFLY_STRATEGY:
                    pStrategy = make_shared<ButterflyStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case BOX_STRATEGY:
                    pStrategy = make_shared<BoxStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case QUOTE_RESPONSE_STRATEGY:
                    pStrategy = make_shared<QuoteResponseStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case AVERAGE_PRICE_STRATEGY:
                    pStrategy = make_shared<AveragePriceStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case SCREENED_AVERAGE_PRICE_STRATEGY:
                    pStrategy = make_shared<ScreenedAveragePriceStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case DELTA_ADJUSTED_AVERAGE_PRICE_STRATEGY:
                    pStrategy = make_shared<DeltaAdjustedAveragePriceStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case DELTA_HEDGED_QUOTING_STRATEGY:
                    pStrategy = make_shared<DeltaHedgedQuotingStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                             strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case POSITION_BUILD_STRATEGY:
                    pStrategy = make_shared<PositionBuildStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                            STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case GET_TREND_ANALYSIS:
                    pStrategy = make_shared<getTrendAnalysis>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                            STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case REBALANCE_STRATEGY:
                    pStrategy = make_shared<ReBalanceStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                            STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case QUOTING_SPREAD_ADJUST_STRATEGY:
                    pStrategy = make_shared<QuotingSpreadAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                case QUOTING_ADJUST_STRATEGY:
                    pStrategy = make_shared<QuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
				case FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY:
					pStrategy = make_shared<FutureHedgeQuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case SPIKE_DETECTION_STRATEGY:
					pStrategy = make_shared<SpikeDetectionStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case FUTURE_MARKETMAKING_STRATEGY:
                    pStrategy = make_shared<FutureMarketMakingStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
				case FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY:
					pStrategy = make_shared<FlexibleHedgeFutureMarketMakingStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case FUTURE_MARKETMAKING_QUOTE_STRATEGY:
					pStrategy = make_shared<FutureMarketMakingQuoteStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case LIMIT_FISHING_STRATEGY:
					pStrategy = make_shared<LimitFishingStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case AUTO_CLOSE_QUOTING_ADJUST_STRATEGY:
					pStrategy = make_shared<AutoCloseQuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY:
					pStrategy = make_shared<FutureHedgeQuotingAdjustStrategy4M>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY:
					pStrategy = make_shared<EnhancedFutureHedgeQuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY:
					pStrategy = make_shared<EnhancedFutureHedgeDetectQuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
				case ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY:
					pStrategy = make_shared<EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
						STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet,
						strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
					break;
                default:
                    pStrategy = make_shared<Strategy>(strategy.strategyId, strategy.priceSuggestor, strategy.portfolioId, strategy.strategyTypeId, strategy.isAlive,
                             STRATEGY_STATUS_STOPPED, strategy.parameters, emptySet, 
                            strategy.comments, strategy.level, strategy.isQuoting, strategy.useQuote, strategy.isQuoteDeleteRequired);
                    break;
                }
                _strategies[_size++] = pStrategy;
                _strategiesMap[strategy.strategyId] = pStrategy;
            }
        }
        _consumer->setMessageListener(this);
        LOG4CPLUS_INFO(_logger, "StrategyManager初始化完成！");
        result = true;
        _isInitialized = true;
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "策略初始化出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "策略初始化出现异常！");
    }
    return result;
}

array<shared_ptr<Strategy>, MAX_STRATEGY_NUM>& StrategyManager::getStrategies()
{
    return _strategies;
}

int StrategyManager::getStrategiesSize()
{
    if (!_isInitialized)
    {
        LOG4CPLUS_ERROR(_logger, "无法获取策略大小！StrategyManager未初始化完成！");
        return -1;
    }
    return _size;
}

void StrategyManager::applyToInstrument(const vector<string> &instrumentIds_, std::shared_ptr<Strategy> pStrategy_)
{
    if (!pStrategy_)
    {
        LOG4CPLUS_ERROR(_logger, "无法应用策略" << pStrategy_->getId() << "，因为没有此策略！");
        return;
    }
    if (pStrategy_->isRunning())
    {
        LOG4CPLUS_ERROR(_logger, "Strategy" << pStrategy_->getId() << "正在运行，无法应用策略！");
        return;
    }
    int level = pStrategy_->_level;
    auto instruments = InstrumentManager::getInstance().getInstruments();
    //auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    for (auto instrumentId : instrumentIds_)
    {
        auto index = hashInstrumentId(instrumentId);
        if (index < 0) LOG4CPLUS_ERROR(_logger, "无法应用策略，未知的合约代码" << instrumentId);
        //assert(index < instrumentsSize);

        Instrument &instrument = instruments[index];
        if (instrument.pStrategy[level])
        {
            LOG4CPLUS_ERROR(_logger, "无法应用策略，合约" << instrumentId << "的第" << level << "层已有策略.");
            continue;
        }
        instrument.pStrategy[level] = pStrategy_;
        pStrategy_->_appliedInstruments.insert(index);
        LOG4CPLUS_INFO(_logger, "策略" << pStrategy_->getId() << "在" <<instrumentId << "的第" << level << "层应用成功.");
    }
}

void StrategyManager::unapplyToInstrument(const vector<string> &instrumentIds_, std::shared_ptr<Strategy> pStrategy_)
{
    if (!pStrategy_)
    {
        LOG4CPLUS_ERROR(_logger, "无法反应用策略" << pStrategy_->getId() << "，因为没有此策略！");
        return;
    }
    if (pStrategy_->isRunning())
    {
        LOG4CPLUS_ERROR(_logger, "Strategy" << pStrategy_->getId() << "正在运行，无法反应用策略！");
        return;
    }
    int level = pStrategy_->_level;
    auto instruments = InstrumentManager::getInstance().getInstruments();
    //auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    for (auto instrumentId : instrumentIds_)
    {
        auto index = hashInstrumentId(instrumentId);
        if (index < 0) LOG4CPLUS_ERROR(_logger, "无法应用策略，未知的合约代码" << instrumentId);
        //assert(index < instrumentsSize);

        Instrument &instrument = instruments[index];
        if (instrument.pStrategy[level] != pStrategy_)
        {
            LOG4CPLUS_ERROR(_logger, "合约" << instrumentId << "未应用策略" << pStrategy_->_strategyId << ", 无法unapply...");
            continue;
        }
        instrument.pStrategy[level].reset();
        pStrategy_->_appliedInstruments.erase(index);
        LOG4CPLUS_INFO(_logger, "策略" << pStrategy_->getId() << "在" <<instrumentId << "的第" << level << "层反应用成功.");
    }
}

bool StrategyManager::deleteStrategy(int strategyId_)
{
    try
    {
        if (!_isInitialized)
        {
            LOG4CPLUS_ERROR(_logger, "无法禁用策略，Strategy Manager未初始化！");
            return false;
        }
        auto pStrategy = getStrategyById(strategyId_);
        if (pStrategy == nullptr)
        {
            LOG4CPLUS_ERROR(_logger, "无法禁用策略" << strategyId_ << "，因为没有此策略！");
            return false;
        }
        if (pStrategy->isRunning())
        {
            LOG4CPLUS_ERROR(_logger, "Strategy" << strategyId_ << "正在运行，无法禁用策略！");
            return false;
        }
        pStrategy->makeDead();
        if (false == pStrategy->syncDatabase())
        {
            pStrategy->makeAlive();
            LOG4CPLUS_ERROR(_logger, "Strategy" << strategyId_ << "无法禁用，因为数据库操作失败！");
            publishStrategy(pStrategy);
            return false;
        }
        LOG4CPLUS_INFO(_logger, "策略" << strategyId_ << "禁用成功！");
        publishStrategy(pStrategy);
        return true;
    }
    catch (const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "禁用策略出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "禁用策略出现异常！");
    }
    return false;
}

shared_ptr<Strategy> StrategyManager::getStrategyById(int strategyId_)
{
    if (!_isInitialized)
    {
        LOG4CPLUS_ERROR(_logger, "无法获取策略，Strategy Manager未初始化！");
        return nullptr;
    }
    auto it = _strategiesMap.find(strategyId_);
    if (it == _strategiesMap.end()) return nullptr;
    return it->second;
}

void StrategyManager::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(STRATEGY_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void StrategyManager::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_STRATEGIES:
            handleQueryAllStrategiesRequest(mapMessage);
            break;
        case UPDATE_STRATEGY:
            handleUpdateStrategyRequest(mapMessage);
            break;
        case APPLY_STRATEGY:
            handleApplyStrategyRequest(mapMessage);
            break;
        case UNAPPLY_STRATEGY:
            handleUnapplyStrategyRequest(mapMessage);
            break;
        case ADD_STRATEGY:
            handleAddStrategyRequest(mapMessage);
            break;
        case START_STRATEGY:
            handleStartStrategyRequest(mapMessage);
            break;
        case STOP_STRATEGY:
            handleStopStrategyRequest(mapMessage);
            break;
        default:
            break;
    }
}

void StrategyManager::handleQueryAllStrategiesRequest(cms::MapMessage const* message_)
{
    try
    {
        lock_guard<mutex> lck(_sessionMutex);
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (size_t i = 0; i < _size; ++i)
        {
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)STRATEGY_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_STRATEGIES);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
            toMapMessage(_strategies[i], message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Strategies[" << toString(message.get()) << "]");
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)STRATEGY_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_STRATEGIES);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send strategies snapshot:" << e.what());
    }
}

void StrategyManager::handleUpdateStrategyRequest(cms::MapMessage const* mapMessage_)
{
    if (!mapMessage_->itemExists("strategyId"))
    {
        LOG4CPLUS_ERROR(_logger, "Update strategy failed, no strategyId in message");
        return;
    }
    auto strategyId = mapMessage_->getInt("strategyId");
    auto pStrategy = getStrategyById(strategyId);
    if (!pStrategy)
    {
        LOG4CPLUS_ERROR(_logger, "Strategy" << strategyId << "不存在，无法更新策略！");
        return;
    }
    if (pStrategy->isRunning())
    {
		LOG4CPLUS_INFO(_logger, "Strategy" << pStrategy->getId() << "正在运行，执行便捷更新");
		for (auto const& key : mapMessage_->getMapNames())
		{
			if (key == "parameters")
			{
				pStrategy->setQuickParameters(mapMessage_->getString(key));
			}
		}
    }
	else
	{
		for (auto const& key : mapMessage_->getMapNames())
		{
			if (key == "isAlive")
			{
				pStrategy->_isAlive = mapMessage_->getBoolean(key);
			}
			else if (key == "portfolioId")
			{
				pStrategy->_portfolioId = mapMessage_->getInt(key);
			}
			else if (key == "level")
			{
				pStrategy->_level = mapMessage_->getInt(key);
			}
			else if (key == "priceSuggestor")
			{
				pStrategy->_priceSuggestor = static_cast<PriceSuggestor>(mapMessage_->getByte(key));
			}
			else if (key == "strategyStatus")
			{
				pStrategy->_strategyStatus = static_cast<StrategyStatus>(mapMessage_->getByte(key));
			}
			else if (key == "strategyTypeId")
			{
				pStrategy->_strategyTypeId = static_cast<StrategyTypeId>(mapMessage_->getByte(key));
			}
			else if (key == "parameters")
			{
				pStrategy->setParameters(mapMessage_->getString(key));
			}
			else if (key == "comments")
			{
				pStrategy->_comments = mapMessage_->getString(key);
			}
			else if (key == "isQuotingStrategy")
			{
				pStrategy->_isQuotingStrategy = mapMessage_->getBoolean(key);
			}
			else if (key == "useQuote")
			{
				pStrategy->_useQuote = mapMessage_->getBoolean(key);
			}
			else if (key == "isQuoteDeleteRequired")
			{
				pStrategy->_isQuoteDeleteRequired = mapMessage_->getBoolean(key);
			}
			else if (key == "appliedInstruments")
			{
				auto instrumentIds = split(mapMessage_->getString(key), INNER_LEVEL_2_DELIMINATOR);
				applyToInstrument(instrumentIds, pStrategy);
			}
		}
	}
	if (false == pStrategy->syncDatabase())
	{
		LOG4CPLUS_ERROR(_logger, "Strategy" << pStrategy->getId() << "无法更新，因为数据库操作失败！");
	}
	LOG4CPLUS_INFO(_logger, "策略" << pStrategy->getId() << "更新成功！");
	publishStrategy(pStrategy);
}

void StrategyManager::handleApplyStrategyRequest(cms::MapMessage const* mapMessage_)
{
    if (!mapMessage_->itemExists("strategyId"))
    {
        LOG4CPLUS_ERROR(_logger, "Apply strategy failed, no strategyId in message");
        return;
    }
    auto strategyId = mapMessage_->getInt("strategyId");
    auto pStrategy = getStrategyById(strategyId);
    if (!pStrategy)
    {
        LOG4CPLUS_ERROR(_logger, "Unknown Strategy: strategyId=" << strategyId);
        return;
    }
    auto instrumentIds = split(mapMessage_->getString("appliedInstruments"), INNER_LEVEL_2_DELIMINATOR); 
    applyToInstrument(instrumentIds, pStrategy);
    publishStrategy(pStrategy);
}

void StrategyManager::handleUnapplyStrategyRequest(cms::MapMessage const* mapMessage_)
{
    if (!mapMessage_->itemExists("strategyId"))
    {
        LOG4CPLUS_ERROR(_logger, "Unapply strategy failed, no strategyId in message");
        return;
    }
    auto strategyId = mapMessage_->getInt("strategyId");
    auto pStrategy = getStrategyById(strategyId);
    if (!pStrategy)
    {
        LOG4CPLUS_ERROR(_logger, "Unknown Strategy: strategyId=" << strategyId);
        return;
    }
    auto instrumentIds = split(mapMessage_->getString("unappliedInstruments"), INNER_LEVEL_2_DELIMINATOR); 
    unapplyToInstrument(instrumentIds, pStrategy);
    publishStrategy(pStrategy);
}

void StrategyManager::handleAddStrategyRequest(cms::MapMessage const* mapMessage_)
{
    if (_size == MAX_STRATEGY_NUM - 1)
    {
        LOG4CPLUS_ERROR(_logger, "无法添加策略,策略数量达到最大值" << MAX_STRATEGY_NUM);
        return;
    }            
    LOG4CPLUS_DEBUG(_logger, "开始添加策略...");
    while(_strategies[_size]) _size++;
    size_t id = _size;
    StrategyTypeId strategyTypeId = (StrategyTypeId)mapMessage_->getByte("strategyTypeId");
    PriceSuggestor priceSuggestor = (PriceSuggestor)mapMessage_->getByte("priceSuggestor");
    StrategyStatus strategyStatus = (StrategyStatus)mapMessage_->getByte("strategyStatus");
    bool isAlive = mapMessage_->getBoolean("isAlive");
    string parameters = mapMessage_->getString("parameters");
    string comments = mapMessage_->getString("comments");
    int level = mapMessage_->getInt("level");
    int portfolioId = mapMessage_->getInt("portfolioId");
    bool isQuoting = mapMessage_->getBoolean("isQuotingStrategy");
    bool useQuote = mapMessage_->getBoolean("useQuote");
    bool isQuoteDeleteRequired = mapMessage_->getBoolean("isQuoteDeleteRequired");
    shared_ptr<Strategy> pStrategy;

    switch (strategyTypeId)
    {
    case DUMMY_STRATEGY:
        pStrategy = make_shared<Strategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case AUTO_TRADING_WITH_STOPLOSS:
        pStrategy = make_shared<AutoTradingWithStopLoss>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case PAIR_STRATEGY:
        pStrategy = make_shared<PairStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case BUTTERFLY_STRATEGY:
        pStrategy = make_shared<ButterflyStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case BOX_STRATEGY:
        pStrategy = make_shared<BoxStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case QUOTE_RESPONSE_STRATEGY:
        pStrategy = make_shared<QuoteResponseStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case AVERAGE_PRICE_STRATEGY:
        pStrategy = make_shared<AveragePriceStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case SCREENED_AVERAGE_PRICE_STRATEGY:
        pStrategy = make_shared<ScreenedAveragePriceStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case DELTA_ADJUSTED_AVERAGE_PRICE_STRATEGY:
        pStrategy = make_shared<DeltaAdjustedAveragePriceStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case DELTA_HEDGED_QUOTING_STRATEGY:
        pStrategy = make_shared<DeltaHedgedQuotingStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case POSITION_BUILD_STRATEGY:
        pStrategy = make_shared<PositionBuildStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case GET_TREND_ANALYSIS:
        pStrategy = make_shared<getTrendAnalysis>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case REBALANCE_STRATEGY:
        pStrategy = make_shared<ReBalanceStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case QUOTING_SPREAD_ADJUST_STRATEGY:
        pStrategy = make_shared<QuotingSpreadAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    case QUOTING_ADJUST_STRATEGY:
        pStrategy = make_shared<QuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
	case FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY:
		pStrategy = make_shared<FutureHedgeQuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case SPIKE_DETECTION_STRATEGY:
		pStrategy = make_shared<SpikeDetectionStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case FUTURE_MARKETMAKING_STRATEGY:
        pStrategy = make_shared<FutureMarketMakingStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
	case FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY:
		pStrategy = make_shared<FlexibleHedgeFutureMarketMakingStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case FUTURE_MARKETMAKING_QUOTE_STRATEGY:
		pStrategy = make_shared<FutureMarketMakingQuoteStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case LIMIT_FISHING_STRATEGY:
		pStrategy = make_shared<LimitFishingStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case AUTO_CLOSE_QUOTING_ADJUST_STRATEGY:
		pStrategy = make_shared<AutoCloseQuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY:
		pStrategy = make_shared<FutureHedgeQuotingAdjustStrategy4M>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY:
		pStrategy = make_shared<EnhancedFutureHedgeQuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY:
		pStrategy = make_shared<EnhancedFutureHedgeDetectQuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
	case ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY:
		pStrategy = make_shared<EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
			strategyStatus, parameters, set<int>(),
			comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
		break;
    default:
        pStrategy = make_shared<Strategy>(id, priceSuggestor, portfolioId, strategyTypeId, isAlive,
                strategyStatus, parameters, set<int>(),  
                comments, level, isQuoting, useQuote, isQuoteDeleteRequired);
        break;
    }
	auto databaseStrategy = pStrategy->getDatabaseStrategy();
    if (false == DatabaseManager::getInstance().syncInsertStrategy(databaseStrategy))
    {
        LOG4CPLUS_ERROR(_logger, "策略插入数据库失败，添加策略失败。");
        return;
    }
    _strategies[id] = pStrategy;
    if (id >= _size) _size = id + 1;
    _strategiesMap[id] = pStrategy;
    LOG4CPLUS_INFO(_logger, "策略" << id << "添加成功");
    publishStrategy(pStrategy);
}

void StrategyManager::handleStartStrategyRequest(MapMessage const* message_)
{
    for (auto index : message_->getMapNames())
    {
        auto strategyId = message_->getInt(index);
        auto pStrategy = getStrategyById(strategyId);
        if (pStrategy) 
        {
            pStrategy->start();
            publishStrategy(pStrategy);
        }
    }
}

void StrategyManager::handleStopStrategyRequest(MapMessage const* message_)
{
    for (auto index : message_->getMapNames())
    {
        auto strategyId = message_->getInt(index);
        auto pStrategy = getStrategyById(strategyId);
        if (pStrategy) 
        {
            pStrategy->stop();
            publishStrategy(pStrategy);
        }
    }
}

void StrategyManager::toMapMessage(Strategy* strategy_, std::unique_ptr<cms::MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Instrument消息失败，创建的message为空");
		return;
	}
	message_->setInt("strategyId", strategy_->_strategyId);
	message_->setBoolean("isAlive", strategy_->_isAlive);
	message_->setInt("portfolioId", strategy_->_portfolioId);
	message_->setByte("priceSuggestor", (unsigned char)strategy_->_priceSuggestor.load());
	message_->setByte("strategyStatus", (unsigned char)strategy_->_strategyStatus.load());
	message_->setByte("strategyTypeId", (unsigned char)strategy_->_strategyTypeId);
	auto instruments = InstrumentManager::getInstance().getInstruments();
	if (!instruments)
	{
		LOG4CPLUS_ERROR(_logger, "Cannot get instruments array...");
		message_->setString("appliedInstruments", "");
	}
	else
	{
		vector<string> instrumentIds;
		auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
		for (auto index : strategy_->_appliedInstruments)
		{
			if (index < 0 || index >= instrumentsSize) continue;
			instrumentIds.push_back(instruments[index].instrumentId);
		}
		message_->setString("appliedInstruments", toString(instrumentIds, INNER_LEVEL_2_DELIMINATOR));
	}
	message_->setString("parameters", strategy_->getParameters());
	message_->setString("comments", strategy_->_comments);
	message_->setBoolean("isQuotingStrategy", strategy_->_isQuotingStrategy.load());
	message_->setBoolean("isQuoteDeleteRequired", strategy_->_isQuoteDeleteRequired.load());
	message_->setBoolean("useQuote", strategy_->_useQuote.load());
	message_->setInt("level", strategy_->_level);
	message_->setString("parameternamelist", strategy_->getParameterNameList());
}

void StrategyManager::toMapMessage(std::shared_ptr<Strategy> strategy_, std::unique_ptr<cms::MapMessage> &message_)
{
	return toMapMessage(strategy_.get(), message_);
}

void StrategyManager::publishStrategy(std::shared_ptr<Strategy> strategy_)
{
	return publishStrategy(strategy_.get());
}

void StrategyManager::publishStrategy(Strategy* strategy_)
{
	lock_guard<mutex> lck(_sessionMutex);
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)STRATEGY_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_STRATEGY);
	toMapMessage(strategy_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(message.get()) << "]");
}

void StrategyManager::stopAllStrategies()
{
    for (auto pStrategy : _strategies)
    {
        if (pStrategy) 
        {
            pStrategy->stop();
            publishStrategy(pStrategy);
        }
    }
}
