#include "unistd.h"
#include "ommglobals.h"
#include "functions.h"
#include "OrderService.h"
#include "MarketDataService.h"
#include "RiskControllerManager.h"
#include "MessagingService.h"
#include "InstrumentManager.h"
#include "DatabaseManager.h"
#include "RiskService.h"
#include "PortfolioManager.h"
#include "StrategyManager.h"
#include "PostTradeService.h"
#include "VolatilityService.h"
#include "LockFreeQueue.h"
#include "TradingTimeManager.h"
#include "Message/instrument.pb.h"
#include <ctime>
#include <limits>
#include <chrono>
#include <set>
#include <math.h>
#include <sys/syscall.h>

using namespace std;

OrderService& OrderService::getInstance()
{
	static OrderService instance;
	return instance;
}

OrderService::OrderService() : _isUp(false), _isRunning(false),
    _orderQuoteHash(new variant<Order, Quote, Exec>[_maxInternalIdAllowed / 3])
{
	_logger = log4cplus::Logger::getInstance(stringToTString("OrderService"));
    _log_level = ORDERSERVICE_LOG_LEVEL;
    if (OMM_INFO_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    } else if (OMM_WARN_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    } else if (OMM_ERROR_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    } else if (OMM_FATAL_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    } else {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }
}

OrderService::~OrderService()
{
	if(!_isStopOnUnexpectedExit)
    {
        shutdown();
    }
}

bool OrderService::stopOnUnexpectedExit()
{
    shutdown();
    _isStopOnUnexpectedExit = true;
    return true;
}

void OrderService::initialize()
{
	LOG4CPLUS_WARN(_logger, "订单服务开始初始化……");
	setupMessageProcessor();

	LOG4CPLUS_WARN(_logger, "订单服务初始化完成！");
	_isUp = true;

	getPostQuoteRequest();
}

void OrderService::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(ORDER_MESSAGE)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);

    // TODO use just one
    // quote message
    _quoteSession = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _quoteDestinationS2C.reset(_quoteSession->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _quoteDestinationC2S.reset(_quoteSession->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _quoteConsumer.reset(_quoteSession->createConsumer(_quoteDestinationC2S.get(), "Group=" + to_string(QUOTE_MESSAGE)));
    _quoteProducer.reset(_quoteSession->createProducer());
    _quoteProducer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);

    // 清空缓存的mq信息
    unique_ptr<Message> message = unique_ptr<Message>(_consumer->receiveNoWait());
    while (message)
    {
        message.reset(_consumer->receiveNoWait());
    }
    message = unique_ptr<Message>(_quoteConsumer->receiveNoWait());
    while (message)
    {
        message.reset(_quoteConsumer->receiveNoWait());
    }
}

bool OrderService::unregisterTradeListener(ITradeListener* pTradeListener_)
{
    if (NULL == pTradeListener_)
    {
		LOG4CPLUS_ERROR(_logger, "无法取消注册成交事件回调函数！");
        return false;
    }
    if (_unregisterMessageQueue.enqueue(pTradeListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool OrderService::registerTradeListener(ITradeListener* pTradeListener_)
{
    if (NULL == pTradeListener_)
    {
        LOG4CPLUS_ERROR(_logger, "成交事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
    if (_registerMessageQueue.enqueue(pTradeListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool OrderService::unregisterOrderListener(IOrderListener* pOrderListener_)
{
    if (NULL == pOrderListener_)
    {
		LOG4CPLUS_ERROR(_logger, "无法取消注册委托事件回调函数！");
        return false;
    }
    if (_unregisterMessageQueue.enqueue(pOrderListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool OrderService::registerOrderListener(IOrderListener* pOrderListener_)
{
    if (NULL == pOrderListener_)
    {
		LOG4CPLUS_ERROR(_logger, "委托事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
    if (_registerMessageQueue.enqueue(pOrderListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

void OrderService::run()
{
	try
	{
        if (ORDER_SERVICE_CPU_AFFINITY_NUM > 0)
        {
            cpu_set_t mySet;
            CPU_ZERO(&mySet);
            CPU_SET(ORDER_SERVICE_CPU_AFFINITY_NUM, &mySet);
            if (sched_setaffinity(0, sizeof(cpu_set_t), &mySet))
            {
		        LOG4CPLUS_WARN(_logger, "cpu affinity failed, ORDER_SERVICE_CPU_AFFINITY_NUM is " << ORDER_SERVICE_CPU_AFFINITY_NUM);
            }
            else
            {
		        LOG4CPLUS_WARN(_logger, "cpu affinity success, ORDER_SERVICE_CPU_AFFINITY_NUM is " << ORDER_SERVICE_CPU_AFFINITY_NUM << " threadid:" << syscall(SYS_gettid));
            }
        }

        OrderServiceMessage message;
		for (;;)
		{
			if (_isRunning && InstrumentManager::getInstance().isReady())
			{
                // 处理订单、回报等信息
                while (_messageQueueStrategy.try_dequeue(message))
                {
                    visit([this](auto&& arg){processMessage(arg);}, message);
                }

                // 处理订单、回报等信息
                if (_messageQueue.try_dequeue(message))
                {
                    visit([this](auto&& arg){processMessage(arg);}, message);
                }
			}
			else
			{
				if (!_isRunning)
				{
					break;
				}
			}
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "主循环core dump!!!!程序将退出！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "主循环core dump!!!!程序将退出！");
	}
}

void OrderService::processMessage(CreateOrderRequest& message_)
{
    Order& order = message_.order;
    order.newVolumeTraded = 0;
    OMM_LOG_INFO(_logger, "开始处理下单请求：" << order);

    // 处理合约信息
    if (!order.pInstrument)
    {
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        int instrumentIndex = hashInstrumentId(order.instrumentId);
        if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
        {
            LOG4CPLUS_WARN(_logger, "Unknown Instrument:" << order.instrumentId);
            return;
        }
        order.pInstrument = &(instruments[instrumentIndex]);
    }
    auto& instrument = *order.pInstrument;

    // 检查 instrumentId 是否有效
    if (strlen(order.instrumentId) == 0 && order.pInstrument != nullptr)
    {
        STRCPY(order.instrumentId, order.pInstrument->instrumentId);
    }

    // 检查 instrumentId和pInstrument是否匹配
    // if (strcmp(order.instrumentId, order.pInstrument->instrumentId) != 0)
    // {
    //     LOG4CPLUS_WARN(_logger, "instrumentId and pInstrument are not match.");
    //     return;
    // }

    // 处理柜台信息
    IPlatformService* platformService = instrument.platformService;
    // assert(platformService);
    if (platformService == nullptr)
    {
        LOG4CPLUS_WARN(_logger, "invalid platform service");
        return;
    }
    order.pPlatformService = platformService;
    order.platformId = platformService->getPlatformId();

    if (order.volumeOriginalTotal == 0) {
        LOG4CPLUS_WARN(_logger, "Invalid volume");
        order.orderStatus = INSERT_FAILED;
        if (order.orderMotive != OrderMotive::Manual) {
            if (++instrument.retries[order.level] >= instrument.maxRetries[order.level]) {
                LOG4CPLUS_WARN(_logger, "Order报废打满:" << order);
                pushAbnormalInfo(order.pInstrument, "order volume=0");
            }
        }
        if (order.sender) {
            static_cast<IOrderListener*>(order.sender)->onOrder(order);
        }
        for (size_t i = 0; i < _orderListenerSize; ++i)
        {
            IOrderListener* pOrderListener = _pOrderListeners[i];
            if (pOrderListener)
                pOrderListener->onOrder(order);
        }
        pushMsgForPersist(_logger, order, "OS准备下单失败-报单量为0", __FILE__, __LINE__, getNowTimeNs(), true);
        return;
    }

    // 处理下单信息
    setOpenClose(order, instrument);

    // 计算可平仓信息
    switch(order.longShort)
    {
        case LONG_:
            if (order.openClose == CLOSE)
            {
                instrument.totalClosableShortPosition -= order.volumeOriginalTotal;
            }
            else if (order.openClose == CLOSE_TODAY)
            {
                instrument.totalClosableShortPosition -= order.volumeOriginalTotal;
                instrument.todayClosableShortPosition -= order.volumeOriginalTotal;
            }
            break;
        case SHORT_:
            if (order.openClose == CLOSE)
            {
                instrument.totalClosableLongPosition -= order.volumeOriginalTotal;
            }
            else if (order.openClose == CLOSE_TODAY)
            {
                instrument.totalClosableLongPosition -= order.volumeOriginalTotal;
                instrument.todayClosableLongPosition -= order.volumeOriginalTotal;
            }
            break;
        default:
            LOG4CPLUS_ERROR(_logger, "No side info:" << order);
            return;
    }

    order.price = round2Tick(order.price, instrument.minimumTick);

    if (_maxInternalId + 3 >= _maxInternalIdAllowed)
    {
        order.orderStatus = INSERT_FAILED;
        strcpy(order.errorMessage, "maxInternalIdAllowed exceeded");
        if (order.sender) order.sender->onOrder(order);
        for (size_t i = 0; i < _orderListenerSize; ++i)
        {
            IOrderListener* pOrderListener = _pOrderListeners[i];
            if (pOrderListener)
                pOrderListener->onOrder(order);
        }
        return;
    }

    Order* pOrder = NULL;
    if (riskControlCheck(order)) {
        order.internalId = _maxInternalId;
        _maxInternalId += 3;
        GatewayCreateOrderRequest req;
        fill(req, order);

        order.timeSendCall = getNowTimeNs();
        platformService->pushMessage(req);

        auto timeSend = getNowTimeNs();
        pOrder = insertDataToVecCache(order);
        // 填充订单发送时间，对应的行情时间
        pOrder->timeSend = timeSend;

        updatePriceTable(order);
        _recentPeriodSendOrderCount++;

        // 用于反馈internalId，方便order撤单
        if (order.sender) {
            static_cast<IOrderListener*>(order.sender)->onOrder(order);
        }
        for (size_t i = 0; i < _orderListenerSize; ++i)
        {
            IOrderListener* pOrderListener = _pOrderListeners[i];
            if (pOrderListener)
                pOrderListener->onOrder(order);
        }

        instrument.aliveOrderSet.insert(order.internalId);

    } else {
        order.orderStatus = INSERT_FAILED;

        if (order.orderMotive != OrderMotive::Manual) {
            if (++instrument.retries[order.level] >= instrument.maxRetries[order.level]) {
                LOG4CPLUS_WARN(_logger, "Order报废打满:" << order);
                pushAbnormalInfo(order.pInstrument, order.errorMessage);
            }
        }

        // 报废 恢复可平仓信息
        switch(order.longShort)
        {
            case LONG_:
                if (order.openClose == CLOSE)
                {
                    instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                }
                else if (order.openClose == CLOSE_TODAY)
                {
                    instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                    instrument.todayClosableShortPosition += order.volumeOriginalTotal;
                }
                break;
            case SHORT_:
                if (order.openClose == CLOSE)
                {
                    instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                }
                else if (order.openClose == CLOSE_TODAY)
                {
                    instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                    instrument.todayClosableLongPosition += order.volumeOriginalTotal;
                }
                break;
            default:
                LOG4CPLUS_ERROR(_logger, "No side info:" << order);
                return;
        }

        // 把状态告知发送者
        // 发送者有两个可能 1 手动发单 2 策略发单
        if (order.sender) order.sender->onOrder(order);
        for (size_t i = 0; i < _orderListenerSize; ++i)
        {
            IOrderListener* pOrderListener = _pOrderListeners[i];
            if (pOrderListener)
                pOrderListener->onOrder(order);
        }
        pushMsgForPersist(_logger, order, "OS准备下单-风控失败", __FILE__, __LINE__, getNowTimeNs(), true);
        return;
    }

    // log persist
    pushMsgForPersist(_logger, *pOrder, "OS准备下单", __FILE__, __LINE__, pOrder->timeSend, true);

    // 更新合约做市状态信息
    updateInstrumentInfo(*pOrder);

    if (!_orderToPublishQueue.try_enqueue(order))
    {
        LOG4CPLUS_WARN(_logger, "Order Publish Failed[" << order << ']');
    }

    OMM_LOG_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
        << ", todayLongOpen=" << instrument.todayLongPosition
        << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
        << ", todayShortOpen=" << instrument.todayShortPosition
        << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
        << ", totalLongPosition=" << instrument.totalLongPosition
        << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
        << ", totalShortPosition=" << instrument.totalShortPosition
        << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
        << ", volume=" << order.volumeOriginalTotal
        << ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD
        << ", oc=" << order.openClose);
}

bool OrderService::checkCanSendToExchange(Instrument* pInstrument, int level, OrderMotive orderMotive, char* errorMessage, int msgLength, bool isDelete, MatchCondition matchCondition) const
{
    // 防止超量报撤单
    if (NULL != pInstrument)
    {
        switch (pInstrument->tradingStatus)
        {
            case InstrumentTradingStatus::PreStart:
            case InstrumentTradingStatus::MidBreak:
            case InstrumentTradingStatus::Close:
                SNPRINTF(errorMessage, msgLength, "not trading time");
                LOG4CPLUS_WARN(_logger, "非交易时间，停止报撤单.");
                return false;
            default:
                break;
        }
        
        if (!isDelete)
        {   // 报单
            if ((orderMotive != OrderMotive::Manual) && pInstrument->retries[level] >= pInstrument->maxRetries[level])
            {
                SNPRINTF(errorMessage, msgLength, "报单retries超限");
                LOG4CPLUS_WARN(_logger, "retries超限，停止报单. retries:" << pInstrument->retries[level] << " insid:" << pInstrument->instrumentId);
                return false;
            }
            // 期货非做市合约，每日撤单数不能超过上限
            if (InstrumentType::Futures == pInstrument->instrumentType && matchCondition == MatchCondition::GFD && false == pInstrument->isMM &&
                    ((pInstrument->aliveOrderSet.size() + pInstrument->totalCancelCount >= pInstrument->maxTotalCancelCount) ||
                     (pInstrument->aliveOrderSet.size() + pInstrument->totalCancelCount >= 500)))
            {
                SNPRINTF(errorMessage, msgLength, "在途单+撤单数超限");
                LOG4CPLUS_WARN(_logger, "撤单数超上限，停止报单. insid:" << pInstrument->instrumentId << " 在途单数:" << pInstrument->aliveOrderSet.size()
                        << " totalCancelCount:" << pInstrument->totalCancelCount << " maxTotalCancelCount:" << pInstrument->maxTotalCancelCount);
                return false;
            }
        }
        else
        {   // 撤单, 当retries数超过上限2倍时，不能撤单
            if ((orderMotive != OrderMotive::Manual) && pInstrument->retries[level] >= 2 * pInstrument->maxRetries[level])
            {
                SNPRINTF(errorMessage, msgLength, "撤单retries超限");
                LOG4CPLUS_WARN(_logger, "retries超限2倍，停止撤单. retries:" << pInstrument->retries[level] << " insid:" << pInstrument->instrumentId);
                return false;
            }
            // 期货非做市合约，每日撤单数不能超过上限
            if (InstrumentType::Futures == pInstrument->instrumentType && false == pInstrument->isMM &&
                    (pInstrument->totalCancelCount >= pInstrument->maxTotalCancelCount || pInstrument->totalCancelCount >= 500))
            {
                SNPRINTF(errorMessage, msgLength, "撤单数超限");
                LOG4CPLUS_WARN(_logger, "撤单数超上限，停止撤单. insid:" << pInstrument->instrumentId << " 在途单数:" << pInstrument->aliveOrderSet.size()
                        << " totalCancelCount:" << pInstrument->totalCancelCount << " maxTotalCancelCount:" << pInstrument->maxTotalCancelCount);
                return false;
            }
        }

    }
    return true;
}

void OrderService::processMessage(CancelOrderRequest& message_)
{
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& localOrder = get<Order>(_orderQuoteHash[internalIdIdx]);
        localOrder.newVolumeTraded = 0;

        if (!checkCanSendToExchange(localOrder.pInstrument, localOrder.level, localOrder.orderMotive, localOrder.errorMessage, sizeof(localOrder.errorMessage), true))
        {
            if (localOrder.sender)
            {
                static_cast<IOrderListener*>(localOrder.sender)->onOrder(localOrder);
            }

            for (size_t i = 0; i < _orderListenerSize; ++i)
            {
                IOrderListener* pOrderListener = _pOrderListeners[i];
                if (pOrderListener)
                    pOrderListener->onOrder(localOrder);
            }
            LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << localOrder.internalId);
            return;
        }

        auto& status = localOrder.orderStatus;

        // 只有中间状态才能撤单
        if (EXCHANGE_ORDER == status || PARTIAL_FILLED == status
            || (PENDING_ADD == status &&
                UNINITIALIZED_INT  != localOrder.internalId &&
                localOrder.pInstrument->exchangeId != ExchangeId::CZCE))
        {
            status = PENDING_DELETE;
        }
        else
        {
            if (localOrder.sender)
            {
                static_cast<IOrderListener*>(localOrder.sender)->onOrder(localOrder);
            }

            for (size_t i = 0; i < _orderListenerSize; ++i)
            {
                IOrderListener* pOrderListener = _pOrderListeners[i];
                if (pOrderListener)
                    pOrderListener->onOrder(localOrder);
            }
            LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << localOrder.internalId << ", orderStatus=" << status);
            return;
        }

        // 权益新增
        GatewayCancelOrderRequest req;
        req.pInstrument = localOrder.pInstrument;
        req.internalId = localOrder.internalId;
        req.userFieldInt = localOrder.userFieldInt;
        
        localOrder.timeDeleteCall = getNowTimeNs();
        localOrder.pPlatformService->pushMessage(req);
        localOrder.timeDelete = getNowTimeNs();

        _recentPeriodSendOrderCount++;

        localOrder.timeOfMarketDataAtDelete = message_.timeOfMarketDataAtDelete;
        localOrder.timeDelInit = message_.cancelTime;
        localOrder.cancelTriggerTime = message_.triggerTime;
        localOrder.cancelTriggerEvent = message_.triggerEvent;

        localOrder.ommBaseInstrumentMdTime = message_.ommBaseInstrumentMdTime;
        localOrder.gatewayBaseInstrumentMdTime = message_.gatewayBaseInstrumentMdTime;

        pushMsgForPersist(_logger, localOrder, "OS准备撤单", __FILE__, __LINE__, localOrder.timeDelete, true);
    } else {
        LOG4CPLUS_WARN(_logger, "撤单failed, invalid internalId. internalId=" << message_.internalId);
    }
}

// 处理过期回报，统计未处理的deleted order数
void OrderService::processMessage(OverdueFeed& feed_)
{
    OMM_LOG_INFO(_logger, "overdue feed, instrumentid:" << feed_.instrumentId << " internalId:" << feed_.internalId);
    bool isNeedAdd = false;
    // 去重，防止重复的order deleted回报
    auto iter = _outControlDeletedMap.find(feed_.instrumentId);
    if (iter != _outControlDeletedMap.end())
    {
        auto& set = iter->second;
        if (set.find(feed_.internalId) == set.end())
        {
            isNeedAdd = true;
            iter->second.insert(feed_.internalId);
        }
    }
    else
    {
        std::set<InternalOrderIdType> set;
        set.insert(feed_.internalId);
        _outControlDeletedMap.emplace(feed_.instrumentId, set);
        isNeedAdd = true;
    }

    if (isNeedAdd)
    {
		if (!InstrumentManager::getInstance().isReady())
        {
            LOG4CPLUS_WARN(_logger, "wrong instrument:" << feed_.instrumentId << " internalId:" << feed_.internalId);
            return; 
        }
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
		auto instrumentIndex = hashInstrumentId(feed_.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
            LOG4CPLUS_WARN(_logger, "wrong instrument:" << feed_.instrumentId << " internalId:" << feed_.internalId);
			return;
		}
		Instrument& instrument = instruments[instrumentIndex];
        instrument.totalCancelCount++;
        DatabaseManager::getInstance().updateInstrument(instrument);
        LOG4CPLUS_WARN(_logger, "存在撤单统计缺失，insid:" << feed_.instrumentId << " totalCancelCount:" << instrument.totalCancelCount << " internalId:" << feed_.internalId);
    }
}

void OrderService::processMessage(OrderFeed& orderFeed_)
{
    auto internalIdIdx = orderFeed_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        if (holds_alternative<Order>(orderQuote))
        {
            Order& order = get<Order>(orderQuote);
            Instrument& instrument = *order.pInstrument;
            int level = order.level;
            OMM_LOG_INFO(_logger, "PreUpdateOrder[" << order << "]");
            if (order.volumeTraded >= orderFeed_.volumeTraded)
            {

                order.newVolumeTraded = 0;
                switch(order.orderStatus)
                {
                    case FILLED:
                    case DELETED:
                        assert(order.volumeTotal == 0);
                        OMM_LOG_INFO(_logger, "Drop response for terminated order:" << orderFeed_);
                        pushMsgForPersist(_logger, order, "OS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);
                        return;
                    case INSERT_FAILED:
                        OMM_LOG_INFO(_logger, "Drop response for terminated order:" << orderFeed_);
                        pushMsgForPersist(_logger, order, "OS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);
                        return;
                    default:
                        break;
                }
            }
            else
            {
                order.newVolumeTraded = orderFeed_.volumeTraded - order.volumeTraded;
            }

            switch (orderFeed_.orderStatus)
            {
                case INSERT_FAILED:
                    LOG4CPLUS_WARN(_logger, "Order报废:" << orderFeed_);
                    order.orderStatus = INSERT_FAILED;
                    order.volumeTotal = 0;
                    STRCPY(order.errorMessage, orderFeed_.errorMessage);
                    switch(order.longShort)
                    {
                        case LONG_:
                            switch(order.openClose)
                            {
                                case CLOSE:
                                    instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                                    break;
                                case CLOSE_TODAY:
                                    instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                                    instrument.todayClosableShortPosition += order.volumeOriginalTotal;
                                    break;
                                default:
                                    break;
                            }
                            break;
                        case SHORT_:
                            switch(order.openClose)
                            {
                                case CLOSE:
                                    instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                                    break;
                                case CLOSE_TODAY:
                                    instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                                    instrument.todayClosableLongPosition += order.volumeOriginalTotal;
                                    break;
                                default:
                                    break;
                            }
                            break;
                        default:
                            break;
                    }
                    updatePriceTable(order);

                    if (order.orderMotive != OrderMotive::Manual)
                    {
                        if (++instrument.retries[level] >= instrument.maxRetries[level])
                        {
                            LOG4CPLUS_WARN(_logger, "Order报废打满:" << order);
                            pushAbnormalInfo(order.pInstrument, order.errorMessage);
                        }
                    }
                    break;  
                case DELETE_FAILED:
                    LOG4CPLUS_WARN(_logger, "Order撤废[" << orderFeed_ << "]");
                    if (UNINITIALIZED_INT != orderFeed_.volumeTotal)
                    {
                        order.volumeTotal = min(order.volumeTotal, orderFeed_.volumeTotal);
                    }
                    order.volumeTraded = max(order.volumeTraded, orderFeed_.volumeTraded);
                    STRCPY(order.errorMessage, orderFeed_.errorMessage);

                    if (order.volumeTotal != 0)
                    {
                        if (orderFeed_.errorMessage[0] != '\0' &&
                                (0 == strncmp(orderFeed_.errorMessage, ORDER_DELETED_STR.c_str(), ORDER_DELETED_STR.size()) ||
                                0 == strncmp(orderFeed_.errorMessage, ORDER_DELETED_OR_FILLED_STR.c_str(), ORDER_DELETED_OR_FILLED_STR.size())))
                        {   // 报重复撤单错误 
                            if (order.orderMotive != OrderMotive::Manual)
                            {
                                if (++instrument.retries[level] >= instrument.maxRetries[level])
                                {
                                    LOG4CPLUS_WARN(_logger, "Order撤废打满:" << order);
                                    pushAbnormalInfo(order.pInstrument, order.errorMessage);
                                }
                            }
                        }
                        else
                        {
                            order.orderStatus = EXCHANGE_ORDER;
                            OMM_LOG_INFO(_logger, "Order reset to ExchangeOrder:" << order);
                        }

                    }
                    else if (order.volumeTotal == 0)
                    {
                        if (order.volumeTraded == order.volumeOriginalTotal)
                        {
                            order.orderStatus = FILLED;
                            OMM_LOG_INFO(_logger, "Order reset to Filled:" << order);
                        }
                        else
                        {
                            order.orderStatus = DELETED;
                            OMM_LOG_INFO(_logger, "Order reset to Deleted:" << order);
                        }
                    }
                    break;  
                case DELETED:
                case FILLED:
                    if (ENABLE_DELETED_ERR_RETRY)
                    {
                        if (DELETED == orderFeed_.orderStatus &&
                                orderFeed_.errorMessage[0] != '\0')
                        {
                            STRCPY(order.errorMessage, orderFeed_.errorMessage);
                            if (order.orderMotive != OrderMotive::Manual)
                            {
                                ++instrument.retries[level];
                            }
                            LOG4CPLUS_ERROR(_logger, "error:" << orderFeed_.errorMessage << " internalId:" << orderFeed_.internalId);
                        }
                    }
                    else
                    {
                        if (DELETED == orderFeed_.orderStatus &&
                                orderFeed_.errorMessage[0] != '\0' &&
                                ExchangeId::DCE == instrument.exchangeId &&
                                0 == strncmp(DCE_ERROR_PREFIX.c_str(), orderFeed_.errorMessage, DCE_ERROR_PREFIX.size()))
                        {   // dce deleted状态可能出现‘DCE:开仓数量超过客户限制’、‘DCE:下单数量不在合理范围内’等错误
                            STRCPY(order.errorMessage, orderFeed_.errorMessage);
                            if (order.orderMotive != OrderMotive::Manual)
                            {
                                ++instrument.retries[level];
                            }
                            LOG4CPLUS_ERROR(_logger, "DCE error:" << orderFeed_.errorMessage << " internalId:" << orderFeed_.internalId);
                        }
                    }

                    if (order.orderStatus == OrderStatus::PENDING_ADD)
                    {
                        OMM_LOG_DEBUG(_logger, "报单数加1：原order状态=" << order.orderStatus);
                        instrument.totalSendCount += 1;
                        instrument.selfOrderSentVolume += order.volumeOriginalTotal;
                    }
                    else if (order.matchCondition == MatchCondition::GFD && orderFeed_.orderStatus == OrderStatus::DELETED)
                    {
                        OMM_LOG_DEBUG(_logger, "撤单数加1：原order状态=" << order.orderStatus);
                        instrument.totalCancelCount += 1;
                    }
                    order.orderStatus = orderFeed_.orderStatus;
                    if (UNINITIALIZED_INT != orderFeed_.volumeTotal)
                    {
                        order.volumeTotal = min(order.volumeTotal, orderFeed_.volumeTotal);
                    }
                    order.volumeTraded = max(order.volumeTraded, orderFeed_.volumeTraded);
                    switch (order.longShort)
                    {
                        case LONG_:
                            switch(order.openClose) 
                            {
                                case CLOSE:
                                    instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    break;
                                case CLOSE_TODAY:
                                    instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    instrument.todayClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    break;
                                default:
                                    break;
                            }
                            break;
                        case SHORT_:
                            switch (order.openClose) 
                            {
                                case CLOSE:
                                    instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    break;
                                case CLOSE_TODAY:
                                    instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    instrument.todayClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
                                    break;
                                default:
                                    break;
                            }
                            break;
                        default:
                            break;
                    }
                    updatePriceTable(order);
                    OMM_LOG_INFO(_logger, "PostUpdateOrder:" << order);
                    break;  
                case EXCHANGE_ORDER:
                    if (order.orderStatus == OrderStatus::PENDING_ADD)
                    {
                        OMM_LOG_DEBUG(_logger, "报单数加1：原order状态=" << order.orderStatus);
                        instrument.totalSendCount += 1;
                        instrument.selfOrderSentVolume += order.volumeOriginalTotal;
                    }
                    OMM_LOG_INFO(_logger, "ExchangeOrder:" << orderFeed_);
                    if (UNINITIALIZED_INT != orderFeed_.volumeTotal)
                    {
                        order.volumeTotal = min(order.volumeTotal, orderFeed_.volumeTotal);
                    }
                    order.volumeTraded = max(order.volumeTraded, orderFeed_.volumeTraded);
                    if (order.orderStatus != PENDING_DELETE)
                    {
                        order.orderStatus = orderFeed_.orderStatus;
                    }
                    if (-1 != orderFeed_.userFieldInt)
                    {
                        order.userFieldInt = orderFeed_.userFieldInt;
                    }
                    OMM_LOG_INFO(_logger, "PostUpdateOrder:" << order);
                    break;  
                case PENDING_ADD:
                    break;
                case PENDING_DELETE:
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "UnknownStatus:" << orderFeed_);
                    break;  
            }
            switch(order.orderStatus)
            {
                case EXCHANGE_ORDER:
                case INSERT_FAILED:
                case DELETED:
                case FILLED:
                    if (order.sender) {
                        order.sender->onOrder(order);
                    }
                    for (size_t i = 0; i < _orderListenerSize; ++i)
                    {
                        IOrderListener* pOrderListener = _pOrderListeners[i];
                        if (pOrderListener)
                            pOrderListener->onOrder(order);
                    }
                    // 终结态删除在途order缓存
                    if (order.orderStatus != EXCHANGE_ORDER)
                    {
                        auto& aliveOrderSet = instrument.aliveOrderSet;
                        auto iterSet = aliveOrderSet.find(order.internalId);
                        if (iterSet != aliveOrderSet.end())
                        {
                            aliveOrderSet.erase(iterSet);
                        }
                    }
                    if (!_orderToPublishQueue.try_enqueue(order))
                    {
                        LOG4CPLUS_WARN(_logger, "Order Publish Failed[" << order << ']');
                    }
                    break;
                default:
                    break;
            }

            order.timeFeed = orderFeed_.recvTime;
            pushMsgForPersist(_logger, order, "OS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);

            updateInstrumentInfo(order);

            OMM_LOG_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
                << ", todayLongOpen=" << instrument.todayLongPosition
                << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                << ", todayShortOpen=" << instrument.todayShortPosition
                << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                << ", totalLongPosition=" << instrument.totalLongPosition
                << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                << ", totalShortPosition=" << instrument.totalShortPosition
                << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                );
        }
        else if (holds_alternative<Quote>(orderQuote))
        {
            auto& quote = get<Quote>(orderQuote);
            Instrument& instrument = *quote.pInstrument;
            OMM_LOG_INFO(_logger, "PreUpdateOrder[" << quote << "]");
            QuoteSide* quoteSide = nullptr;
            switch(orderFeed_.longShort)
            {
                case LONG_:
                    quoteSide = &quote.bidSide;
                    break;
                case SHORT_:
                    quoteSide = &quote.askSide;
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown side in derived order:" << orderFeed_);
                    break;
            }
            if (quoteSide)
            {
                if (quoteSide->volumeTraded >= orderFeed_.volumeTraded)
                {
                    switch(quoteSide->orderStatus)
                    {
                        case FILLED:
                        case DELETED:
                            assert(quoteSide->volumeTotal == 0);
                            OMM_LOG_INFO(_logger, "Drop response for terminated order:" << orderFeed_);
                            pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);
                            return;
                        case INSERT_FAILED:
                            OMM_LOG_INFO(_logger, "Drop response for terminated order:" << orderFeed_);
                            pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);
                            return;
                        default:
                            break;
                    }
                }
                switch (orderFeed_.orderStatus)
                {
                    case INSERT_FAILED:
                        LOG4CPLUS_WARN(_logger, "Quote报废:[" << orderFeed_ << "]");
                        quoteSide->orderStatus = INSERT_FAILED;
                        quoteSide->volumeTotal = 0;
                        STRCPY(quote.errorMessage, orderFeed_.errorMessage);
                        switch(orderFeed_.longShort)
                        {
                            case LONG_:
                                switch(quoteSide->openClose)
                                {
                                    case CLOSE:
                                        instrument.totalClosableShortPosition += quoteSide->volumeOriginalTotal;
                                        break;
                                    case CLOSE_TODAY:
                                        instrument.totalClosableShortPosition += quoteSide->volumeOriginalTotal;
                                        instrument.todayClosableShortPosition += quoteSide->volumeOriginalTotal;
                                        break;
                                    default:
                                        break;
                                }
                                break;
                            case SHORT_:
                                switch(quoteSide->openClose)
                                {
                                    case CLOSE:
                                        instrument.totalClosableLongPosition += quoteSide->volumeOriginalTotal;
                                        break;
                                    case CLOSE_TODAY:
                                        instrument.totalClosableLongPosition += quoteSide->volumeOriginalTotal;
                                        instrument.todayClosableLongPosition += quoteSide->volumeOriginalTotal;
                                        break;
                                    default:
                                        break;
                                }
                                break;
                            default:
                                break;
                        }

                        if (quote.orderMotive != OrderMotive::Manual)
                        {
                            if (++instrument.retries[quote.level] >= instrument.maxRetries[quote.level])
                            {
                                LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote);
                            }
                        }
                        break;  
                    case DELETE_FAILED:
                        if (quote.orderMotive != OrderMotive::Manual)
                        {
                            STRCPY(quote.errorMessage, orderFeed_.errorMessage);
                            if (++instrument.retries[quote.level] >= instrument.maxRetries[quote.level])
                            {
                                LOG4CPLUS_WARN(_logger, "Quote撤废打满:" << quote);
                            }
                        }
                        LOG4CPLUS_WARN(_logger, "Quote撤废[" << orderFeed_ << "]");
                        break;  
                    case DELETED:
                    case FILLED:
                        {
                            if (ENABLE_DELETED_ERR_RETRY)
                            {
                                if (DELETED == orderFeed_.orderStatus &&
                                        orderFeed_.errorMessage[0] != '\0')
                                {
                                    STRCPY(quote.errorMessage, orderFeed_.errorMessage);
                                    if (quote.orderMotive != OrderMotive::Manual)
                                    {
                                        ++instrument.retries[quote.level];
                                    }
                                    LOG4CPLUS_ERROR(_logger, "error:" << orderFeed_.errorMessage << " internalId:" << orderFeed_.internalId);
                                }
                            }
                            else
                            {
                                if (DELETED == orderFeed_.orderStatus &&
                                        orderFeed_.errorMessage[0] != '\0' &&
                                        ExchangeId::DCE == instrument.exchangeId &&
                                        0 == strncmp(DCE_ERROR_PREFIX.c_str(), orderFeed_.errorMessage, DCE_ERROR_PREFIX.size()))
                                {   
                                    STRCPY(quote.errorMessage, orderFeed_.errorMessage);
                                    // dce deleted状态可能出现‘DCE:开仓数量超过客户限制’、‘DCE:下单数量不在合理范围内’等错误
                                    if (quote.orderMotive != OrderMotive::Manual)
                                    {
                                        ++instrument.retries[quote.level];
                                    }
                                    LOG4CPLUS_ERROR(_logger, "DCE error:" << orderFeed_.errorMessage << " internalId:" << orderFeed_.internalId);
                                }
                            }

                            auto oldStatus = quoteSide->orderStatus;
                            quoteSide->orderStatus = orderFeed_.orderStatus;
                            if (UNINITIALIZED_INT != orderFeed_.volumeTotal)
                            {
                                quoteSide->volumeTotal = min(quoteSide->volumeTotal, orderFeed_.volumeTotal);
                            }
                            quoteSide->volumeTraded = max(quoteSide->volumeTraded, orderFeed_.volumeTraded);
                            // ctp deleted回报会随机返回一个quote、2个order回报,需要判断oldstatus是否为DELETED来防止重复操作.
                            if (oldStatus != DELETED)
                            {
                                switch (orderFeed_.longShort)
                                {
                                    case LONG_:
                                        switch(quoteSide->openClose) 
                                        {
                                            case CLOSE:
                                                instrument.totalClosableShortPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                break;
                                            case CLOSE_TODAY:
                                                instrument.totalClosableShortPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                instrument.todayClosableShortPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                break;
                                            default:
                                                break;
                                        }
                                        break;
                                    case SHORT_:
                                        switch (quoteSide->openClose) 
                                        {
                                            case CLOSE:
                                                instrument.totalClosableLongPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                break;
                                            case CLOSE_TODAY:
                                                instrument.totalClosableLongPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                instrument.todayClosableLongPosition += (quoteSide->volumeOriginalTotal - quoteSide->volumeTraded);
                                                break;
                                            default:
                                                break;
                                        }
                                        break;
                                    default:
                                        break;
                                }
                            }
                            OMM_LOG_INFO(_logger, "PostUpdateQuote:" << quote);
                        }
                        break;  
                    case EXCHANGE_ORDER:
                        OMM_LOG_INFO(_logger, "ExchangeOrder:" << orderFeed_);
                        if (UNINITIALIZED_INT != orderFeed_.volumeTotal)
                        {
                            quoteSide->volumeTotal = min(quoteSide->volumeTotal, orderFeed_.volumeTotal);
                        }
                        quoteSide->volumeTraded = max(quoteSide->volumeTraded, orderFeed_.volumeTraded);
                        quoteSide->orderStatus = orderFeed_.orderStatus;
                        /*
                        if (-1 != orderFeed_.userFieldInt)
                        {
                            quote.userFieldInt = orderFeed_.userFieldInt;
                        }
                        */
                        OMM_LOG_INFO(_logger, "PostUpdateQuote:" << quote);
                        break;  
                    default:
                        LOG4CPLUS_ERROR(_logger, "UnknownStatus:" << orderFeed_);
                        break;  
                }

                updateQuoteStatus(quote, instrument);

                if (quote.sender)
                {
                    quote.sender->onQuote(quote);
                }
                for (size_t i = 0; i < _quoteListenerSize; ++i)
                {
                    IQuoteListener* pQuoteListener = _pQuoteListeners[i];
                    if (pQuoteListener)
                        pQuoteListener->onQuote(quote);
                }

                quote.timeFeed = orderFeed_.recvTime;
                pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);

                updateInstrumentInfo(quote, true);
                updatePriceTable(quote);

                if (quote.orderMotive == OrderMotive::Manual)
                {
                    if (!_quoteToPublishQueue.try_enqueue(quote))
                    {
                        LOG4CPLUS_WARN(_logger, "Quote Publish Failed[" << quote << ']');
                    }
                }
                else if (instrument.retries[quote.level] == instrument.maxRetries[quote.level])
                {
                    _quoteToPublishQueue.try_enqueue(quote);
                    pushAbnormalInfo(quote.pInstrument, quote.errorMessage);
                }

            }
            else
            {
                // 兼容quote pendingadd状态撤单，只给ask order撤废回报的情况,此时没有longshort
                if (DELETE_FAILED == orderFeed_.orderStatus)
                {
                    updateQuoteStatus(quote, instrument, true);

                    if (quote.sender)
                    {
                        quote.sender->onQuote(quote);
                    }
                    for (size_t i = 0; i < _quoteListenerSize; ++i)
                    {
                        IQuoteListener* pQuoteListener = _pQuoteListeners[i];
                        if (pQuoteListener)
                            pQuoteListener->onQuote(quote);
                    }

                    quote.timeFeed = orderFeed_.recvTime;
                    pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, orderFeed_.recvTime, true);
                }
            }
            OMM_LOG_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
                << ", todayLongOpen=" << instrument.todayLongPosition
                << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                << ", todayShortOpen=" << instrument.todayShortPosition
                << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                << ", totalLongPosition=" << instrument.totalLongPosition
                << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                << ", totalShortPosition=" << instrument.totalShortPosition
                << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                );
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "invalid orderFeed internalId[" << orderFeed_ << "]");
    }
}

void OrderService::processMessage(CreateQuoteRequest& message_)
{
    Quote& quote_ = message_.quote;
    // OMM_LOG_INFO(_logger, "开始处理Quote下单请求：" << quote_);

    if (NULL == quote_.pInstrument)
    {
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto index = hashInstrumentId(quote_.instrumentId);
        if (index < 0 || index > InstrumentManager::getInstance().getInstrumentsSize())
        {
            LOG4CPLUS_WARN(_logger, "Unknown Instrument:" << quote_.instrumentId);
            return;
        }
        quote_.pInstrument = &(instruments[index]);
    }
    auto& instrument = *quote_.pInstrument;

    // 检查 instrumentId 是否有效
    if (strlen(quote_.instrumentId) == 0 && quote_.pInstrument != nullptr)
    {
        STRCPY(quote_.instrumentId, quote_.pInstrument->instrumentId);
    }

    // 检查 instrumentId和pInstrument是否匹配
    // if (strcmp(quote_.instrumentId, quote_.pInstrument->instrumentId) != 0)
    // {
    //     LOG4CPLUS_WARN(_logger, "instrumentId and pInstrument are not match.");
    //     return;
    // }

    if (InstrumentType::Futures == instrument.instrumentType && false == instrument.isMM)
    {
        quote_.quoteStatus = INSERT_FAILED;
        quote_.bidSide.orderStatus = INSERT_FAILED;
        quote_.askSide.orderStatus = INSERT_FAILED;
        SNPRINTF(quote_.errorMessage, sizeof(quote_.errorMessage), "not MM ins, cannot quote");
        if (quote_.orderMotive != OrderMotive::Manual) {
            if (++instrument.retries[quote_.level] >= instrument.maxRetries[quote_.level]) {
                LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote_);
            }
        }
        if (quote_.sender) static_cast<IQuoteListener*>(quote_.sender)->onQuote(quote_);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote_);
        }

        if (quote_.orderMotive == Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote_);
        }
        else if (instrument.retries[quote_.level] == instrument.maxRetries[quote_.level])
        {
            _quoteToPublishQueue.try_enqueue(quote_);
            pushAbnormalInfo(quote_.pInstrument, quote_.errorMessage);
        }
        LOG4CPLUS_WARN(_logger, "非做市合约,不能报quote单.Instrument:" << quote_.instrumentId);
        return;
    }

    if (quote_.bidSide.volumeOriginalTotal == 0
        && quote_.askSide.volumeOriginalTotal == 0) 
    {
        quote_.quoteStatus = INSERT_FAILED;
        quote_.bidSide.orderStatus = INSERT_FAILED;
        quote_.askSide.orderStatus = INSERT_FAILED;
        if (quote_.orderMotive != OrderMotive::Manual) {
            if (++instrument.retries[quote_.level] >= instrument.maxRetries[quote_.level]) {
                LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote_);
            }
        }
        if (quote_.sender) static_cast<IQuoteListener*>(quote_.sender)->onQuote(quote_);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote_);
        }

        if (quote_.orderMotive == Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote_);
        }
        else if (instrument.retries[quote_.level] == instrument.maxRetries[quote_.level])
        {
            _quoteToPublishQueue.try_enqueue(quote_);
            pushAbnormalInfo(quote_.pInstrument, "QS准备下单失败-报单量为0");
        }
        pushMsgForPersist(_logger, quote_, "QS准备下单失败-报单量为0", __FILE__, __LINE__, getNowTimeNs(), true);
        return;
    }

    IPlatformService* platformService = instrument.platformService;
    // assert(platformService);
    if (platformService == nullptr)
    {
        LOG4CPLUS_WARN(_logger, "invalid platform service");
        return;
    }
    quote_.pPlatformService = platformService;
	quote_.platformId = platformService->getPlatformId();

	OpenClose ocBid = OPEN;
	OpenClose ocAsk = OPEN;
    setOpenClose(quote_, instrument, ocBid, ocAsk);

    // if (quote_.orderMotive == OrderMotive::Manual)
    {
        if (ocBid == CLOSE)
        {
            instrument.totalClosableShortPosition -= quote_.bidSide.volumeOriginalTotal;
        }
        else if (ocBid == CLOSE_TODAY)
        {
            instrument.totalClosableShortPosition -= quote_.bidSide.volumeOriginalTotal;
            instrument.todayClosableShortPosition -= quote_.bidSide.volumeOriginalTotal;
        }
        if (ocAsk == CLOSE)
        {
            instrument.totalClosableLongPosition -= quote_.askSide.volumeOriginalTotal;
        }
        else if (ocAsk == CLOSE_TODAY)
        {
            instrument.totalClosableLongPosition -= quote_.askSide.volumeOriginalTotal;
            instrument.todayClosableLongPosition -= quote_.askSide.volumeOriginalTotal;
        }
    }

    quote_.bidSide.price = round2Tick(quote_.bidSide.price, instrument.minimumTick);
    quote_.askSide.price = round2Tick(quote_.askSide.price, instrument.minimumTick);

    if (_maxInternalId + 3 >= _maxInternalIdAllowed)
    {
        strcpy(quote_.errorMessage, "maxInternalIdAllowed exceeded");
        quote_.bidSide.orderStatus = INSERT_FAILED;
        quote_.askSide.orderStatus = INSERT_FAILED;
        quote_.quoteStatus = INSERT_FAILED;
        if (quote_.sender) quote_.sender->onQuote(quote_);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote_);
        }
        return;
    }

    Quote* pQuote = nullptr;
    if (riskControlCheck(quote_)) {
        quote_.internalId = _maxInternalId;
        quote_.askSide.internalId = _maxInternalId + 1;
        quote_.bidSide.internalId = _maxInternalId + 2;
        _maxInternalId += 3;

        GatewayCreateQuoteRequest req;
        fill(req, quote_);

        quote_.timeSendCall = getNowTimeNs();
        platformService->pushMessage(req);

        auto timeSend = getNowTimeNs();
        pQuote = insertDataToVecCache(quote_);
        pQuote->timeSend = timeSend;

        // 兼容单边quote单
        if (0 == pQuote->bidSide.volumeOriginalTotal)
        {
            pQuote->bidSide.orderStatus = READY;
        }
        if (0 == pQuote->askSide.volumeOriginalTotal)
        {
            pQuote->askSide.orderStatus = READY;
        }

        updatePriceTable(quote_);
        _recentPeriodSendOrderCount++;

        if (quote_.sender)
        {
            static_cast<IQuoteListener*>(quote_.sender)->onQuote(quote_);
        }
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote_);
        }
    }
    else
    {
        quote_.quoteStatus = INSERT_FAILED;
        quote_.bidSide.orderStatus = INSERT_FAILED;
        quote_.askSide.orderStatus = INSERT_FAILED;

        if (quote_.orderMotive != OrderMotive::Manual) {
            if (++instrument.retries[quote_.level] >= instrument.maxRetries[quote_.level]) {
                LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote_);
            }
        }

        // 恢复可平仓信息 策略单也需要在这个点位恢复可平
        // 暂时不修复
        // if (quote_.orderMotive == OrderMotive::Manual)
        {
            if (ocBid == CLOSE)
            {
                instrument.totalClosableShortPosition += quote_.bidSide.volumeOriginalTotal;
            }
            else if (ocBid == CLOSE_TODAY)
            {
                instrument.totalClosableShortPosition += quote_.bidSide.volumeOriginalTotal;
                instrument.todayClosableShortPosition += quote_.bidSide.volumeOriginalTotal;
            }
            if (ocAsk == CLOSE)
            {
                instrument.totalClosableLongPosition += quote_.askSide.volumeOriginalTotal;
            }
            else if (ocAsk == CLOSE_TODAY)
            {
                instrument.totalClosableLongPosition += quote_.askSide.volumeOriginalTotal;
                instrument.todayClosableLongPosition += quote_.askSide.volumeOriginalTotal;
            }
        }

        if (quote_.sender) static_cast<IQuoteListener*>(quote_.sender)->onQuote(quote_);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote_);
        }

        if (quote_.orderMotive == Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote_);
        }
        else if (instrument.retries[quote_.level] == instrument.maxRetries[quote_.level])
        {
            _quoteToPublishQueue.try_enqueue(quote_);
            pushAbnormalInfo(quote_.pInstrument, quote_.errorMessage);
        }
        pushMsgForPersist(_logger, quote_, "QS准备下单-风控失败", __FILE__, __LINE__, getNowTimeNs(), true);
        return;
    }

    pushMsgForPersist(_logger, *pQuote, "QS准备下单", __FILE__, __LINE__, pQuote->timeSend, true);

    // 更新合约做市状态信息
    updateInstrumentInfo(*pQuote);
    return;
}

/*
 * quote撤单函数
 */
void OrderService::processMessage(CancelQuoteRequest& message_)
{
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        Quote& localQuote = get<Quote>(_orderQuoteHash[internalIdIdx]);

        if (!checkCanSendToExchange(localQuote.pInstrument, localQuote.level, localQuote.orderMotive, localQuote.errorMessage, sizeof(localQuote.errorMessage), true))
        {
            if (localQuote.sender)
            {
                static_cast<IQuoteListener*>(localQuote.sender)->onQuote(localQuote);
            }
            for (size_t i = 0; i < _quoteListenerSize; ++i)
            {
                IQuoteListener* pQuoteListener = _pQuoteListeners[i];
                if (pQuoteListener)
                    pQuoteListener->onQuote(localQuote);
            }
            LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << localQuote.internalId << ", quoteStatus=" << localQuote.quoteStatus);
            return;
        }
        
        if ((!localQuote.terminated() && PENDING_DELETE != localQuote.quoteStatus && PENDING_ADD != localQuote.quoteStatus && DELETED != localQuote.quoteStatus)
                || (PENDING_ADD == localQuote.quoteStatus &&
                    UNINITIALIZED_INT  != localQuote.internalId &&
                    localQuote.pInstrument->exchangeId != ExchangeId::CZCE))
        {
            localQuote.quoteStatus = PENDING_DELETE;

            // 权益新增逻辑
            GatewayCancelQuoteRequest req;
            req.internalId = localQuote.internalId;
            req.userFieldInt = localQuote.userFieldInt;
            req.pInstrument = localQuote.pInstrument;

            // localQuote改为req
            localQuote.timeDeleteCall = getNowTimeNs();
            localQuote.pPlatformService->pushMessage(req);
            localQuote.timeDelete = getNowTimeNs();
            _recentPeriodSendOrderCount++;

            localQuote.timeOfMarketDataAtDelete = message_.timeOfMarketDataAtDelete;
            localQuote.timeDelInit = message_.cancelTime;
            localQuote.cancelTriggerTime = message_.triggerTime;
            localQuote.cancelTriggerEvent = message_.triggerEvent;
            localQuote.ommBaseInstrumentMdTime = message_.ommBaseInstrumentMdTime;
            localQuote.gatewayBaseInstrumentMdTime = message_.gatewayBaseInstrumentMdTime;

            pushMsgForPersist(_logger, localQuote, "QS准备撤单", __FILE__, __LINE__, localQuote.timeDelete, true);
        }
        else
        {
            if (localQuote.sender)
            {
                static_cast<IQuoteListener*>(localQuote.sender)->onQuote(localQuote);
            }
            for (size_t i = 0; i < _quoteListenerSize; ++i)
            {
                IQuoteListener* pQuoteListener = _pQuoteListeners[i];
                if (pQuoteListener)
                    pQuoteListener->onQuote(localQuote);
            }
            LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << localQuote.internalId << ", quoteStatus=" << localQuote.quoteStatus);
            return;
        }
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "撤单failed, invalid internalId. internalId=" << message_.internalId);
    }
    return;
}

void OrderService::processMessage(GatewayCreateQuoteResponse& message_)
{
    OMM_LOG_INFO(_logger, message_);
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        assert(holds_alternative<Quote>(orderQuote));
        auto& quote = get<Quote>(orderQuote);
        Instrument& instrument = *quote.pInstrument;
        switch(message_.rejectReason)
        {
            case RejectReason::Error:
                STRCPY(quote.errorMessage, message_.errorMessage);
                if (INSERT_FAILED != quote.bidSide.orderStatus)
                {
                    quote.bidSide.orderStatus = INSERT_FAILED;
                    quote.bidSide.volumeTotal = 0;
                    switch(quote.bidSide.openClose)
                    {
                        case CLOSE:
                            instrument.totalClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                            break;
                        case CLOSE_TODAY:
                            instrument.totalClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                            instrument.todayClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                            break;
                        default:
                            break;
                    }
                }
                if (INSERT_FAILED != quote.askSide.orderStatus)
                {
                    quote.askSide.orderStatus = INSERT_FAILED;
                    quote.askSide.volumeTotal = 0;
                    switch(quote.askSide.openClose)
                    {
                        case CLOSE:
                            instrument.totalClosableLongPosition += quote.askSide.volumeOriginalTotal;
                            break;
                        case CLOSE_TODAY:
                            instrument.totalClosableLongPosition += quote.askSide.volumeOriginalTotal;
                            instrument.todayClosableLongPosition += quote.askSide.volumeOriginalTotal;
                            break;
                        default:
                            break;
                    }
                }

                if (quote.orderMotive != OrderMotive::Manual)
                {
                    if (++instrument.retries[quote.level] >= instrument.maxRetries[quote.level])
                    {
                        LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote);
                    }
                }
                break;
            case RejectReason::CounterSuccess:
                if (0 == quote.createCounterResponseTime)
                {
                    quote.createCounterResponseTime = message_.timeFeed;
                }
                return;
            case RejectReason::ExchangeSuccess:
                {
                    quote.userFieldInt = message_.userFieldInt;
                    // quote.quoteStatus = EXCHANGE_ORDER;
                    if (quote.bidSide.orderStatus == PENDING_ADD && quote.askSide.orderStatus == PENDING_ADD)
                    {
                        quote.bidSide.orderStatus = EXCHANGE_ORDER;
                        quote.askSide.orderStatus = EXCHANGE_ORDER;
                    }
                    else if (quote.bidSide.orderStatus == PENDING_ADD)
                    {
                        quote.bidSide.orderStatus = EXCHANGE_ORDER;
                    }
                    else if (quote.askSide.orderStatus == PENDING_ADD)
                    {
                        quote.askSide.orderStatus = EXCHANGE_ORDER;
                    }
                }
                break;
            default:
                break;
        }
        updateQuoteStatus(quote, instrument);

        updatePriceTable(quote);
        updateInstrumentInfo(quote, true);

        quote.timeFeed = message_.timeFeed;

        pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, quote.timeFeed, true);

        if (quote.sender) static_cast<IQuoteListener*>(quote.sender)->onQuote(quote);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote);
        }

        if (quote.orderMotive == OrderMotive::Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote);
        }
        if (instrument.retries[quote.level] == instrument.maxRetries[quote.level])
        {
            _quoteToPublishQueue.try_enqueue(quote);
            pushAbnormalInfo(quote.pInstrument, quote.errorMessage);
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Unknown internal quote id:" << message_.internalId);
    }
}

void OrderService::processMessage(GatewayCreateOrderResponse& message_)
{
    OMM_LOG_INFO(_logger, "GatewayCreateOrderResponse Received[" << message_ << "]");
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        if (!holds_alternative<Order>(orderQuote))
        {
            return;
        }
        auto& order = get<Order>(orderQuote);
        order.newVolumeTraded = 0;
        Instrument& instrument = *order.pInstrument;
        switch(message_.rejectReason)
        {
            case RejectReason::Error:
                STRCPY(order.errorMessage, message_.errorMessage);
                order.orderStatus = INSERT_FAILED;
                order.volumeTotal = 0;
                switch(order.longShort)
                {
                    case LONG_:
                        switch(order.openClose)
                        {
                            case CLOSE:
                                instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                                break;
                            case CLOSE_TODAY:
                                instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                                instrument.todayClosableShortPosition += order.volumeOriginalTotal;
                                break;
                            default:
                                break;
                        }
                        break;
                    case SHORT_:
                        switch(order.openClose)
                        {
                            case CLOSE:
                                instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                                break;
                            case CLOSE_TODAY:
                                instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                                instrument.todayClosableLongPosition += order.volumeOriginalTotal;
                                break;
                            default:
                                break;
                        }
                        break;
                    default:
                        assert(false);
                        break;
                }

                if (order.orderMotive != OrderMotive::Manual)
                {
                    if (++instrument.retries[order.level] >= instrument.maxRetries[order.level])
                    {
                        LOG4CPLUS_WARN(_logger, "Order报废打满:" << order);
                        pushAbnormalInfo(order.pInstrument, order.errorMessage);
                    }
                }
                break;
            case RejectReason::CounterSuccess:
                if (0 == order.createCounterResponseTime)
                {
                    order.createCounterResponseTime = message_.timeFeed;
                }
                return;
            default:
                break;
        }
        updatePriceTable(order);
        updateInstrumentInfo(order);

        if (order.sender) static_cast<IOrderListener*>(order.sender)->onOrder(order);
        for (size_t i = 0; i < _orderListenerSize; ++i)
        {
            IOrderListener* pOrderListener = _pOrderListeners[i];
            if (pOrderListener)
                pOrderListener->onOrder(order);
        }

        order.timeFeed = message_.timeFeed;
        pushMsgForPersist(_logger, order, "OS_final_status", __FILE__, __LINE__, order.timeFeed, true);

        if (order.terminated())
        {
            // 终结态删除在途order缓存
            auto& aliveOrderSet = instrument.aliveOrderSet;
            auto iterSet = aliveOrderSet.find(order.internalId);
            if (iterSet != aliveOrderSet.end())
            {
                aliveOrderSet.erase(iterSet);
            }
        }

        if (!_orderToPublishQueue.try_enqueue(order))
        {
            LOG4CPLUS_WARN(_logger, "Order Publish Failed[" << order << ']');
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Unknown internal order id:" << message_.internalId);
    }
}

void OrderService::processMessage(GatewayCancelQuoteResponse& message_)
{
    OMM_LOG_INFO(_logger, "GatewayCancelQuoteResponse Received[" << message_ << "]");
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        assert(holds_alternative<Quote>(orderQuote));
        auto& quote = get<Quote>(orderQuote);
        switch(message_.rejectReason)
        {
            case RejectReason::Error:
                STRCPY(quote.errorMessage, message_.errorMessage);

                if (quote.bidSide.volumeTotal != 0 && quote.bidSide.orderStatus != PENDING_ADD)
                {
                    quote.bidSide.orderStatus = EXCHANGE_ORDER;
                    LOG4CPLUS_WARN(_logger, "Quote bid side reset to ExchangeOrder:" << quote);
                }
                else if (quote.bidSide.volumeTotal == 0)
                {
                    if (quote.bidSide.volumeTraded == quote.bidSide.volumeOriginalTotal)
                    {
                        quote.bidSide.orderStatus = FILLED;
                        LOG4CPLUS_WARN(_logger, "Quote bid side reset to Filled:" << quote);
                    }
                    else
                    {
                        quote.bidSide.orderStatus = DELETED;
                        LOG4CPLUS_WARN(_logger, "Quote bid side reset to Deleted:" << quote);
                    }
                }
                if (quote.askSide.volumeTotal != 0 && quote.askSide.orderStatus != PENDING_ADD)
                {
                    quote.askSide.orderStatus = EXCHANGE_ORDER;
                    LOG4CPLUS_WARN(_logger, "Quote ask side reset to ExchangeOrder:" << quote);
                }
                else if (quote.askSide.volumeTotal == 0)
                {
                    if (quote.askSide.volumeTraded == quote.askSide.volumeOriginalTotal)
                    {
                        quote.askSide.orderStatus = FILLED;
                        LOG4CPLUS_WARN(_logger, "Quote ask side reset to Filled:" << quote);
                    }
                    else
                    {
                        quote.askSide.orderStatus = DELETED;
                        LOG4CPLUS_WARN(_logger, "Quote ask side reset to Deleted:" << quote);
                    }
                }

                if (quote.orderMotive != OrderMotive::Manual)
                {
                    // 易达已撤单重撤不记录retry++
                    if (quote.platformId != PlatformId::YD ||
                        (quote.platformId == PlatformId::YD && strcmp(quote.errorMessage, "YD_ERROR_QuoteFinished") != 0))
                    {
                        if (++quote.pInstrument->retries[quote.level] >= quote.pInstrument->maxRetries[quote.level])
                        {
                            LOG4CPLUS_WARN(_logger, "Quote撤废打满:" << quote);
                        }
                    }
                }
                break;  
            case RejectReason::CounterSuccess:
                if (0 == quote.cancelCounterResponseTime)
                {
                    quote.cancelCounterResponseTime = message_.timeFeed;
                }
                return;
            default:
                break;
        }

        updateQuoteStatus(quote, *quote.pInstrument, true);

        if (quote.sender) static_cast<IQuoteListener*>(quote.sender)->onQuote(quote);
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote);
        }
        if (quote.orderMotive == OrderMotive::Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote);
        }
        else if (quote.pInstrument->retries[quote.level] == quote.pInstrument->maxRetries[quote.level])
        {
            _quoteToPublishQueue.try_enqueue(quote);
            pushAbnormalInfo(quote.pInstrument, quote.errorMessage);
        }

        quote.timeFeed = message_.timeFeed;

        pushMsgForPersist(_logger, quote, "QS_cancel", __FILE__, __LINE__, quote.timeFeed, true);
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Unknown internal quote id:" << message_.internalId);
    }
}

void OrderService::processMessage(GatewayCancelOrderResponse& message_)
{
    auto internalIdIdx = message_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        if (holds_alternative<Order>(orderQuote))
        {
            auto& order = get<Order>(orderQuote);
            order.newVolumeTraded = 0;
            switch(message_.rejectReason)
            {
                case RejectReason::Error:
                    STRCPY(order.errorMessage, message_.errorMessage);

                    switch(order.longShort)
                    {
                        case LONG_:
                            if (order.volumeTotal != 0)
                            {
                                order.orderStatus = EXCHANGE_ORDER;
                                LOG4CPLUS_WARN(_logger, "Order reset to ExchangeOrder:" << order);
                            }
                            else if (order.volumeTotal == 0)
                            {
                                if (order.volumeTraded == order.volumeOriginalTotal)
                                {
                                    order.orderStatus = FILLED;
                                    LOG4CPLUS_WARN(_logger, "Order reset to Filled:" << order);
                                }
                                else
                                {
                                    order.orderStatus = DELETED;
                                    LOG4CPLUS_WARN(_logger, "Order reset to Deleted:" << order);
                                }
                            }
                            break;
                        case SHORT_:
                            if (order.volumeTotal != 0)
                            {
                                order.orderStatus = EXCHANGE_ORDER;
                                LOG4CPLUS_WARN(_logger, "Order reset to ExchangeOrder:" << order);
                            }
                            else if (order.volumeTotal == 0)
                            {
                                if (order.volumeTraded == order.volumeOriginalTotal)
                                {
                                    order.orderStatus = FILLED;
                                    LOG4CPLUS_WARN(_logger, "Order reset to Filled:" << order);
                                }
                                else
                                {
                                    order.orderStatus = DELETED;
                                    LOG4CPLUS_WARN(_logger, "Order reset to Deleted:" << order);
                                }
                            }
                            break;
                        default:
                            assert(false);
                            break;
                    }

                    // 在途单撤单失败，retry++
                    if (EXCHANGE_ORDER == order.orderStatus && (order.orderMotive != OrderMotive::Manual))
                    {
                        if (++order.pInstrument->retries[order.level] >= order.pInstrument->maxRetries[order.level])
                        {
                            LOG4CPLUS_WARN(_logger, "Order撤废打满:" << order);
                        }
                    }
                    break;  
                case RejectReason::CounterSuccess:
                    if (0 == order.cancelCounterResponseTime)
                    {
                        order.cancelCounterResponseTime = message_.timeFeed;
                    }
                    return;
                default:
                    break;
            }

            if (order.sender) static_cast<IOrderListener*>(order.sender)->onOrder(order);
            for (size_t i = 0; i < _orderListenerSize; ++i)
            {
                IOrderListener* pOrderListener = _pOrderListeners[i];
                if (pOrderListener)
                    pOrderListener->onOrder(order);
            }
            if (!_orderToPublishQueue.try_enqueue(order))
            {
                LOG4CPLUS_WARN(_logger, "Order Publish Failed[" << order << ']');
            }
            order.timeFeed = message_.timeFeed;
            pushMsgForPersist(_logger, order, "OS_cancel", __FILE__, __LINE__, order.timeFeed, true);


            if (order.terminated())
            {
                // 终结态删除在途order缓存
                auto& aliveOrderSet = order.pInstrument->aliveOrderSet;
                auto iterSet = aliveOrderSet.find(order.internalId);
                if (iterSet != aliveOrderSet.end())
                {
                    aliveOrderSet.erase(iterSet);
                }
            }
        }
        else if (holds_alternative<Quote>(orderQuote))
        {
            // 兼容易达撤quote单时，交易所全拒单回报
            auto& quote = get<Quote>(orderQuote);
            switch(message_.rejectReason)
            {
                case RejectReason::Error:
                    STRCPY(quote.errorMessage, message_.errorMessage);

                    if (quote.bidSide.volumeTotal != 0 && quote.bidSide.orderStatus != PENDING_ADD)
                    {
                        quote.bidSide.orderStatus = EXCHANGE_ORDER;
                        LOG4CPLUS_WARN(_logger, "Quote bid side reset to ExchangeOrder:" << quote);
                    }
                    else if (quote.bidSide.volumeTotal == 0)
                    {
                        if (quote.bidSide.volumeTraded == quote.bidSide.volumeOriginalTotal)
                        {
                            quote.bidSide.orderStatus = FILLED;
                            LOG4CPLUS_WARN(_logger, "Quote bid side reset to Filled:" << quote);
                        }
                        else
                        {
                            quote.bidSide.orderStatus = DELETED;
                            LOG4CPLUS_WARN(_logger, "Quote bid side reset to Deleted:" << quote);
                        }
                    }
                    if (quote.askSide.volumeTotal != 0 && quote.askSide.orderStatus != PENDING_ADD)
                    {
                        quote.askSide.orderStatus = EXCHANGE_ORDER;
                        LOG4CPLUS_WARN(_logger, "Quote ask side reset to ExchangeOrder:" << quote);
                    }
                    else if (quote.askSide.volumeTotal == 0)
                    {
                        if (quote.askSide.volumeTraded == quote.askSide.volumeOriginalTotal)
                        {
                            quote.askSide.orderStatus = FILLED;
                            LOG4CPLUS_WARN(_logger, "Quote ask side reset to Filled:" << quote);
                        }
                        else
                        {
                            quote.askSide.orderStatus = DELETED;
                            LOG4CPLUS_WARN(_logger, "Quote ask side reset to Deleted:" << quote);
                        }
                    }

                    if (quote.orderMotive != OrderMotive::Manual)
                    {
                        // 易达已撤单重撤不记录retry++
                        // 大商所   41040   完全成交
                        // 大商所   41039   已经撤单
                        // 如果quote顶单和quote撤单同时发送成功，易达柜台可能收到交易所的order撤废回报（错误信息：41040,41039）
                        if (quote.platformId != PlatformId::YD ||
                            (quote.platformId == PlatformId::YD && strcmp(quote.errorMessage, "YD_ERROR_QuoteFinished") != 0
                             && strcmp(quote.errorMessage, "41040") != 0
                             && strcmp(quote.errorMessage, "41039") != 0))
                        {
                            if (++quote.pInstrument->retries[quote.level] >= quote.pInstrument->maxRetries[quote.level])
                            {
                                LOG4CPLUS_WARN(_logger, "Quote撤废打满:" << quote);
                            }
                        }
                    }
                    break;  
                case RejectReason::CounterSuccess:
                    if (0 == quote.cancelCounterResponseTime)
                    {
                        quote.cancelCounterResponseTime = message_.timeFeed;
                    }
                    return;
                default:
                    break;
            }

            updateQuoteStatus(quote, *quote.pInstrument, true);

            if (quote.sender) static_cast<IQuoteListener*>(quote.sender)->onQuote(quote);
            for (size_t i = 0; i < _quoteListenerSize; ++i)
            {
                IQuoteListener* pQuoteListener = _pQuoteListeners[i];
                if (pQuoteListener)
                    pQuoteListener->onQuote(quote);
            }
            if (quote.orderMotive == OrderMotive::Manual)
            {
                if (!_quoteToPublishQueue.try_enqueue(quote))
                {
                    LOG4CPLUS_WARN(_logger, "Quote Publish Failed[" << quote << ']');
                }
            }
            else if (quote.pInstrument->retries[quote.level] == quote.pInstrument->maxRetries[quote.level])
            {
                _quoteToPublishQueue.try_enqueue(quote);
                pushAbnormalInfo(quote.pInstrument, quote.errorMessage);
            }

            quote.timeFeed = message_.timeFeed;

            pushMsgForPersist(_logger, quote, "QS_cancel", __FILE__, __LINE__, quote.timeFeed, true);
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Unknown internal quote id:" << message_.internalId);
    }
}

void OrderService::processMessage(QuoteFeed& quoteFeed_)
{
    OMM_LOG_INFO(_logger, "QuoteFeed Received[" << quoteFeed_ << "]");
    auto internalIdIdx = quoteFeed_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& quote = get<Quote>(_orderQuoteHash[internalIdIdx]);
        Instrument& instrument = *quote.pInstrument;
        OMM_LOG_INFO(_logger, "PreUpdateQuote[" << quote << "]");
        if (quote.bidSide.volumeTraded >= quoteFeed_.bidSide.volumeTraded && quote.askSide.volumeTraded >= quoteFeed_.askSide.volumeTraded)
        {
            if (quote.terminated())
            {
                OMM_LOG_INFO(_logger, "Drop response for terminated order:" << quoteFeed_);
                pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, quoteFeed_.recvTime, true);
                return;
            }
        }
        switch (quoteFeed_.bidSide.orderStatus)
        {
            case INSERT_FAILED:
                LOG4CPLUS_WARN(_logger, "InsertFailed[" << quoteFeed_ << "]");
                quote.bidSide.orderStatus = INSERT_FAILED;
                quote.bidSide.volumeTotal = 0;
                quote.askSide.orderStatus = INSERT_FAILED;
                quote.askSide.volumeTotal = 0;
                STRCPY(quote.errorMessage, quoteFeed_.errorMessage);
                switch(quote.bidSide.openClose)
                {
                    case CLOSE:
                        instrument.totalClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                        break;
                    case CLOSE_TODAY:
                        instrument.totalClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                        instrument.todayClosableShortPosition += quote.bidSide.volumeOriginalTotal;
                        break;
                    default:
                        break;
                }
                switch(quote.askSide.openClose)
                {
                    case CLOSE:
                        instrument.totalClosableLongPosition += quote.askSide.volumeOriginalTotal;
                        break;
                    case CLOSE_TODAY:
                        instrument.totalClosableLongPosition += quote.askSide.volumeOriginalTotal;
                        instrument.todayClosableLongPosition += quote.askSide.volumeOriginalTotal;
                        break;
                    default:
                        break;
                }
                if (quote.orderMotive != OrderMotive::Manual)
                {
                    if (++instrument.retries[quote.level] >= instrument.maxRetries[quote.level])
                    {
                        LOG4CPLUS_WARN(_logger, "Quote报废打满:" << quote);
                    }
                }
                break;  
            case DELETED:
            case FILLED:
                {
                    if (ENABLE_DELETED_ERR_RETRY)
                    {
                        if (DELETED == quoteFeed_.bidSide.orderStatus &&
                                quoteFeed_.errorMessage[0] != '\0')
                        {
                            STRCPY(quote.errorMessage, quoteFeed_.errorMessage);
                            if (quote.orderMotive != OrderMotive::Manual)
                            {
                                ++instrument.retries[quote.level];
                            }
                            LOG4CPLUS_ERROR(_logger, "error:" << quoteFeed_.errorMessage << " internalId:" << quoteFeed_.internalId);
                        }
                    }
                    else
                    {
                        if (DELETED == quoteFeed_.bidSide.orderStatus &&
                                quoteFeed_.errorMessage[0] != '\0' &&
                                ExchangeId::DCE == instrument.exchangeId &&
                                0 == strncmp(DCE_ERROR_PREFIX.c_str(), quoteFeed_.errorMessage, DCE_ERROR_PREFIX.size()))
                        {   
                            STRCPY(quote.errorMessage, quoteFeed_.errorMessage);
                            // dce deleted状态可能出现‘DCE:开仓数量超过客户限制’、‘DCE:下单数量不在合理范围内’等错误
                            if (quote.orderMotive != OrderMotive::Manual)
                            {
                                ++instrument.retries[quote.level];
                            }
                            LOG4CPLUS_ERROR(_logger, "DCE error:" << quoteFeed_.errorMessage << " quote internalId:" << quoteFeed_.internalId);
                        }
                    }

                    auto oldStatus = quote.bidSide.orderStatus;
                    quote.bidSide.orderStatus = quoteFeed_.bidSide.orderStatus;
                    quote.bidSide.volumeTotal = min(quote.bidSide.volumeTotal, quoteFeed_.bidSide.volumeTotal);
                    quote.bidSide.volumeTraded = max(quote.bidSide.volumeTraded, quoteFeed_.bidSide.volumeTraded);
                    // ctp deleted回报会随机返回一个quote、2个order回报,需要判断oldstatus是否为DELETED来防止重复操作.
                    if (DELETED != oldStatus)
                    {
                        switch(quote.bidSide.openClose) 
                        {
                            case CLOSE:
                                instrument.totalClosableShortPosition += (quote.bidSide.volumeOriginalTotal - quote.bidSide.volumeTraded);
                                break;
                            case CLOSE_TODAY:
                                instrument.totalClosableShortPosition += (quote.bidSide.volumeOriginalTotal - quote.bidSide.volumeTraded);
                                instrument.todayClosableShortPosition += (quote.bidSide.volumeOriginalTotal - quote.bidSide.volumeTraded);
                                break;
                            default:
                                break;
                        }
                    }
                }
                break;  
            case EXCHANGE_ORDER:
                
                quote.bidSide.volumeTotal = min(quote.bidSide.volumeTotal, quoteFeed_.bidSide.volumeTotal);
                quote.bidSide.volumeTraded = max(quote.bidSide.volumeTraded, quoteFeed_.bidSide.volumeTraded);
                if (quote.bidSide.volumeTraded == quote.bidSide.volumeOriginalTotal)
                {   // 易盛单腿成交返回EXCHANGE_ORDER，故如此操作
                    quote.bidSide.orderStatus = FILLED;
                }
                else
                {
                    quote.bidSide.orderStatus = quoteFeed_.bidSide.orderStatus;
                }
                break;  
            default:
                LOG4CPLUS_ERROR(_logger, "UnknownStatus:" << quoteFeed_);
                break;  
        }
        switch (quoteFeed_.askSide.orderStatus)
        {
            case DELETED:
            case FILLED:
                {
                    auto oldStatus = quote.askSide.orderStatus;
                    quote.askSide.orderStatus = quoteFeed_.askSide.orderStatus;
                    quote.askSide.volumeTotal = min(quote.askSide.volumeTotal, quoteFeed_.askSide.volumeTotal);
                    quote.askSide.volumeTraded = max(quote.askSide.volumeTraded, quoteFeed_.askSide.volumeTraded);
                    // ctp deleted回报会随机返回一个quote、2个order回报,需要判断oldstatus是否为DELETED来防止重复操作.
                    if (DELETED != oldStatus)
                    {
                        switch (quote.askSide.openClose) 
                        {
                            case CLOSE:
                                instrument.totalClosableLongPosition += (quote.askSide.volumeOriginalTotal - quote.askSide.volumeTraded);
                                break;
                            case CLOSE_TODAY:
                                instrument.totalClosableLongPosition += (quote.askSide.volumeOriginalTotal - quote.askSide.volumeTraded);
                                instrument.todayClosableLongPosition += (quote.askSide.volumeOriginalTotal - quote.askSide.volumeTraded);
                                break;
                            default:
                                break;
                        }
                    }
                }
                break;  
            case EXCHANGE_ORDER:
                quote.askSide.volumeTotal = min(quote.askSide.volumeTotal, quoteFeed_.askSide.volumeTotal);
                quote.askSide.volumeTraded = max(quote.askSide.volumeTraded, quoteFeed_.askSide.volumeTraded);
                if (quote.askSide.volumeTraded == quote.askSide.volumeOriginalTotal)
                {   // 易盛单腿成交返回EXCHANGE_ORDER，故如此操作
                    quote.askSide.orderStatus = FILLED;
                }
                else
                {
                    quote.askSide.orderStatus = quoteFeed_.askSide.orderStatus;
                }
                break;  
            default:
                LOG4CPLUS_ERROR(_logger, "UnknownStatus:" << quoteFeed_);
                break;  
        }
        bool isDeleteFailed = (quoteFeed_.askSide.orderStatus == DELETE_FAILED) && (quoteFeed_.bidSide.orderStatus == DELETE_FAILED);

        updateQuoteStatus(quote, instrument, isDeleteFailed);

        if (-1 != quoteFeed_.userFieldInt)
        {
            quote.userFieldInt = quoteFeed_.userFieldInt;
        }

        if (quote.sender)
        {
            static_cast<IQuoteListener*>(quote.sender)->onQuote(quote);
        }
        for (size_t i = 0; i < _quoteListenerSize; ++i)
        {
            IQuoteListener* pQuoteListener = _pQuoteListeners[i];
            if (pQuoteListener)
                pQuoteListener->onQuote(quote);
        }

        quote.timeFeed = quoteFeed_.recvTime;
        pushMsgForPersist(_logger, quote, "QS_final_status", __FILE__, __LINE__, quoteFeed_.recvTime, true);

        if (quote.orderMotive == OrderMotive::Manual)
        {
            _quoteToPublishQueue.try_enqueue(quote);
        }
        else if (instrument.retries[quote.level] == instrument.maxRetries[quote.level])
        {
            _quoteToPublishQueue.try_enqueue(quote);
            pushAbnormalInfo(quote.pInstrument, quote.errorMessage);
        }

        OMM_LOG_INFO(_logger, "PostUpdateQuote[" << quote << "]");
        updatePriceTable(quote);
        updateInstrumentInfo(quote, true);
    }
}

void OrderService::processMessage(TradeFeed& tradeFeed_)
{
    if (tradeFeed_.internalId == UNINITIALIZED_INT)
    {
        LOG4CPLUS_WARN(_logger, "成交[" << tradeFeed_ << "]目前无法处理，已加入重试列表！");
        return;
    }

    Trade trade;
    trade.longShort = tradeFeed_.longShort;
    trade.volumeTraded = tradeFeed_.volume;
    trade.internalId = tradeFeed_.internalId;
    trade.tradeId = tradeFeed_.tradeId;
    trade.exchangeId = tradeFeed_.exchangeId;
    STRCPY(trade.exchangeTradeId, tradeFeed_.exchangeTradeId);
    trade.tradeTime = TradingTimeManager::getInstance().getExchangeTimeNum(trade.exchangeId);

    auto internalIdIdx = tradeFeed_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& orderQuote = _orderQuoteHash[internalIdIdx];
        if(holds_alternative<Order>(orderQuote))
        {
            auto& order = get<Order>(orderQuote);
            auto const& instrument = *order.pInstrument;
            trade.pInstrument = order.pInstrument;
            STRCPY(trade.instrumentId, order.instrumentId);
            trade.tradedPrice = tradeFeed_.price;
            if (EXCHANGE_UNINITIALIZED == trade.exchangeId)
            {
                trade.exchangeId = instrument.exchangeId;
            }
            trade.openClose = order.openClose;
            trade.portfolioId = order.portfolioId;
            trade.strategyId = order.strategyId;
            trade.strategyLocalId = order.strategyLocalId;

            if (!RISK_FUTURE_MODE)
            {
                // 期权做市(包括期权合约和期货合约)
                trade.delta = instrument.shadowDelta;
                trade.vega = instrument.vega;
                trade.theoreticalPriceTrade = trade.pInstrument->suggestedMidPrice;
                trade.penaltyTrade = trade.pInstrument->theoreticalPrice - trade.pInstrument->suggestedMidPrice;
                trade.theoreticalPriceQuote = trade.pInstrument->theoreticalPrice;
                //适配dev
                if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
                {
                    switch(trade.pInstrument->instrumentType)
                    {
                        case InstrumentType::Options:
                            trade.volatilityTrade = trade.pInstrument->quoteVolatility;
                            break;
                        default:
                            trade.volatilityTrade = 0;
                            break;
                    }
                    trade.basisTrade = pExpiry->baseOffset;
                    // base永远等于mid-基差 不直接使用base价格
                    trade.basePriceTrade = pExpiry->theoreticalPrice - pExpiry->baseOffset;
                }
                //适配dev end
            }
            else
            {
                // 期货做市
                trade.delta = instrument.delta;
                trade.theoreticalPriceTrade = trade.pInstrument->suggestedMidPrice;
                trade.penaltyTrade = 0;
                if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
                {
                    trade.basisTrade = pExpiry->baseOffset;
                    trade.basePriceTrade = trade.theoreticalPriceTrade - trade.basisTrade;
                }
            }

            trade.orderMotive = order.orderMotive;
            STRCPY(trade.comments, order.comments);
            trade.triggerEvent = order.createTriggerEvent;
            doPostTradeJobs(*order.pInstrument, trade, order.level);
        }
        else if(holds_alternative<Quote>(orderQuote))
        {
            auto& quote = get<Quote>(orderQuote);
            auto const& instrument = *quote.pInstrument;
            trade.pInstrument = quote.pInstrument;
            STRCPY(trade.instrumentId, quote.instrumentId);
            trade.tradedPrice = tradeFeed_.price;
            if (EXCHANGE_UNINITIALIZED == trade.exchangeId)
            {
                trade.exchangeId = instrument.exchangeId;
            }
            trade.portfolioId = quote.portfolioId;
            trade.strategyId = quote.strategyId;
            trade.strategyLocalId = quote.strategyLocalId;
            switch(trade.longShort)
            {
                case LONG_:
                    assert(trade.internalId == quote.bidSide.internalId);
                    trade.openClose = quote.bidSide.openClose;
                    break;
                case SHORT_:
                    assert(trade.internalId == quote.askSide.internalId);
                    trade.openClose = quote.askSide.openClose;
                    break;
                default:
                    assert(false);
                    break;
            }

            // 适配dev
            if (!RISK_FUTURE_MODE)
            {
                // 期权做市(包括期权合约和期货合约)
                trade.delta = instrument.shadowDelta;
                trade.vega = instrument.vega;
                trade.theoreticalPriceTrade = trade.pInstrument->suggestedMidPrice;
                trade.penaltyTrade = trade.pInstrument->theoreticalPrice - trade.pInstrument->suggestedMidPrice;
                trade.theoreticalPriceQuote = trade.pInstrument->theoreticalPrice;
                // 适配dev
                if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
                {
                    switch(trade.pInstrument->instrumentType)
                    {
                        case InstrumentType::Options:
                            trade.volatilityTrade = trade.pInstrument->quoteVolatility;
                            break;
                        default:
                            trade.volatilityTrade = 0;
                            break;
                    }
                    trade.basisTrade = pExpiry->baseOffset;
                    trade.basePriceTrade = pExpiry->theoreticalPrice - pExpiry->baseOffset;
                    trade.minBidSpread = quote.minBidSpread;
                    trade.minAskSpread = quote.minAskSpread;
                }
                // 适配dev end
            }
            else
            {
                // 期货做市
                trade.delta = instrument.delta;
                trade.theoreticalPriceTrade = trade.pInstrument->suggestedMidPrice;
                trade.penaltyTrade = 0;
                if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
                {
                    trade.basisTrade = pExpiry->baseOffset;
                    trade.basePriceTrade = trade.theoreticalPriceTrade - trade.basisTrade;
                }
            }

            trade.orderMotive = OrderMotive::MarketMaking;
            STRCPY(trade.comments, quote.comments);
            trade.triggerEvent = quote.createTriggerEvent;
            doPostTradeJobs(*quote.pInstrument, trade, quote.level);
        }

        pushMsgForPersist(_logger, trade, "OS收到Trade回报", __FILE__, __LINE__, tradeFeed_.recvTime, true);

        // 判断是否有自成交(TODO: 后期补充易达柜台)
        if (PlatformId::ESUNNY == trade.pInstrument->platformId || PlatformId::YD == trade.pInstrument->platformId)
        {
            auto iter = _tradeId.find(trade.tradeId);
            if (iter == _tradeId.end())
            {
                _tradeId.insert(trade.tradeId);
            }
            else
            {
                pushMsgForPersist(_logger, trade, "trade自成交", __FILE__, __LINE__, tradeFeed_.recvTime, false);
                AbnormalInfo abnormalMessage;
                abnormalMessage.instrumentId = trade.pInstrument->instrumentId;
                abnormalMessage.time = tradeFeed_.recvTime;
                abnormalMessage.abnormalInfo = "发生自成交 tid:" + std::to_string(trade.tradeId) + " p:" + std::to_string(trade.tradedPrice);
                InstrumentManager::getInstance().sendAbnormalInfo(abnormalMessage);
            }
        }
        else if (PlatformId::FTDC == trade.pInstrument->platformId)
        {
            auto iter = _tradeIdString.find(trade.exchangeTradeId);
            if (iter == _tradeIdString.end())
            {
                _tradeIdString.insert(trade.exchangeTradeId);
            }
            else
            {
                pushMsgForPersist(_logger, trade, "trade自成交", __FILE__, __LINE__, tradeFeed_.recvTime, false);
                AbnormalInfo abnormalMessage;
                abnormalMessage.instrumentId = trade.pInstrument->instrumentId;
                abnormalMessage.time = tradeFeed_.recvTime;
                abnormalMessage.abnormalInfo = "发生自成交 tid:" + std::to_string(trade.tradeId) + " p:" + std::to_string(trade.tradedPrice);
                InstrumentManager::getInstance().sendAbnormalInfo(abnormalMessage);
            }
        }
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "成交 internalId error[" << tradeFeed_ << "]");
        // TODO push abnormal pb to client
    }
}

void OrderService::processMessage(QueryActiveQuotesReq const& req_)
{
    if(req_.pStrategy)
    {
        auto strategyId = req_.pStrategy->getId();
        for (int i = 0; i < _maxInternalId; i += 3)
        {
            auto const& orderQuote = _orderQuoteHash[i / 3];
            if (holds_alternative<Quote>(orderQuote))
            {
                auto& quote = get<Quote>(orderQuote);
                if (quote.strategyId == strategyId)
                {
                    if (!quote.terminated())
                    {
                        req_.pStrategy->onQuote(quote);
                    }
                }
            }
        }
        Quote terminateQuote;
        terminateQuote.strategyId = strategyId;
        req_.pStrategy->onQuote(terminateQuote);
    }
}

void OrderService::processMessage(QueryActiveOrdersReq const& req_)
{
    if(req_.pStrategy)
    {
        auto strategyId = req_.pStrategy->getId();
        for (int i = 0; i < _maxInternalId; i += 3)
        {
            auto const& orderQuote = _orderQuoteHash[i / 3];
            if (holds_alternative<Order>(orderQuote))
            {
                auto& order = get<Order>(orderQuote);
                if (order.strategyId == strategyId)
                {
                    switch(order.orderStatus)
                    {
                        case EXCHANGE_ORDER:
                            req_.pStrategy->onOrder(order);
                            break;
                        default:
                            break;
                    }
                }
            }
        }
        Order terminateOrder;
        terminateOrder.strategyId = strategyId;
        req_.pStrategy->onOrder(terminateOrder);
    }
}

void OrderService::processMessage(QuoteRequest const& message_)
{
    OMM_LOG_INFO(_logger, "Rfq:" << message_);
    _quoteRequestsHash[message_.instrumentId] = message_;
    for(auto& s : _rfqSubscriberHash[message_.instrumentId])
    {
        if (s)
        {
            s->onQuoteRequest(message_);
        }
    }
    int retries = 0;
    while (retries++ < MAX_SEND_RETRIES && !_quoteRequestsToPublishQueue.try_enqueue(message_));
    if (retries >= MAX_SEND_RETRIES)
    {
        LOG4CPLUS_ERROR(_logger, "将QuoteRequest(" << message_ << ")推入队列时出现超过最大尝试次数.");
    }
}

void OrderService::processMessage(SubscribeRfqReq const& req_)
{
    _rfqSubscriberHash[req_.instrumentId].insert(req_.pSubscriber);
    if (auto it = _quoteRequestsHash.find(req_.instrumentId); it != _quoteRequestsHash.end())
    {
        req_.pSubscriber->onQuoteRequest(it->second);
    }
}

void OrderService::processMessage(UnsubscribeRfqReq const& req_)
{
    _rfqSubscriberHash[req_.instrumentId].erase(req_.pSubscriber);
}

void OrderService::doPostTradeJobs(Instrument& instrument, Trade& trade_, int level_)
{
    int tries = 0;
    bool success = false;
    switch (trade_.longShort)
    {
        case LONG_:
            if (level_ >= 0 && level_ < MAX_LEVEL)
            {
                instrument.bidSideTraded[level_] += trade_.volumeTraded;
                instrument.bidSideTradedToClear[level_] += trade_.volumeTraded;
            }
            instrument.netVolumeTraded += trade_.volumeTraded;
            switch (trade_.openClose)
            {
                case OPEN:
                    instrument.totalLongPosition += trade_.volumeTraded;
                    instrument.todayLongPosition += trade_.volumeTraded;
                    instrument.todayClosableLongPosition += trade_.volumeTraded;
                    instrument.totalClosableLongPosition += trade_.volumeTraded;
                    break;
                case CLOSE:
                case FORCE_CLOSE:
                    instrument.totalShortPosition -= trade_.volumeTraded;
                    break;
                case CLOSE_TODAY:
                    instrument.todayShortPosition -= trade_.volumeTraded;
                    instrument.totalShortPosition -= trade_.volumeTraded;
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Trade No OpenClose:" << toString(trade_));
                    break;
            }
            //dev新增
            instrument.portfolioPosition[trade_.portfolioId] += trade_.volumeTraded;
            //dev新增end
            while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
            {
                success = RiskService::getInstance().pushTrade(trade_);
            }
            break;
        case SHORT_:
            if (level_ >= 0 && level_ < MAX_LEVEL)
            {
                instrument.askSideTraded[level_] += trade_.volumeTraded;
                instrument.askSideTradedToClear[level_] += trade_.volumeTraded;
            }
            instrument.netVolumeTraded -= trade_.volumeTraded;
            switch (trade_.openClose)
            {
                case OPEN:
                    instrument.totalShortPosition += trade_.volumeTraded;
                    instrument.todayShortPosition += trade_.volumeTraded;
                    instrument.todayClosableShortPosition += trade_.volumeTraded;
                    instrument.totalClosableShortPosition += trade_.volumeTraded;
                    break;
                case CLOSE:
                case FORCE_CLOSE:
                    instrument.totalLongPosition -= trade_.volumeTraded;
                    break;
                case CLOSE_TODAY:
                    instrument.todayLongPosition -= trade_.volumeTraded;
                    instrument.totalLongPosition -= trade_.volumeTraded;
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Trade No OpenClose:" << toString(trade_));
                    break;
            }
            //dev新增
            instrument.portfolioPosition[trade_.portfolioId] -= trade_.volumeTraded;
            //dev新增end
            while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
            {
                success = RiskService::getInstance().pushTrade(trade_);
            }
            break;
        default:
            LOG4CPLUS_ERROR(_logger, "Trade No LongShort:" << toString(trade_));
            break;
    }

    PostTradeService::getInstance().pushMessage(trade_);
    for (size_t i = 0; i < _tradeListenerSize; ++i)
    {
        ITradeListener* pTradeListener = _pTradeListeners[i];
        if (pTradeListener)
            pTradeListener->onTrade(trade_);
    }
}

void OrderService::shutdown()
{
	if (_isUp == false)
	{
		LOG4CPLUS_WARN(_logger, "Order Service已关闭！");
		return;
	}
	string msg = "Order Service准备关机！";
	std::cerr << msg << std::endl;
	LOG4CPLUS_INFO(_logger, msg);
	stop();
	if (doDeleteAllOrders() == false)
	{
		LOG4CPLUS_ERROR(_logger, "无法关闭Order Service，因为撤单失败！");
		return;
	}
	stop();
	// 10秒钟等撤单回报
	std::this_thread::sleep_for(std::chrono::seconds(1));

    // 处理订单、回报等信息
    OrderServiceMessage message;
    while (_messageQueue.try_dequeue(message))
    {
        visit([this](auto&& arg){processMessage(arg);}, message);
    }

    if (InstrumentManager::getInstance().isReady() && DatabaseManager::getInstance().isReady())
    {
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i = 0; i < instrumentsSize; i++)
        {
            auto& instrument = instruments[i];
            DatabaseManager::getInstance().syncUpdateInstrument(instrument);
	        // cout << "omm退出, flush to db. instumentid:" << instrument.instrumentId << endl;
        }
    }

	_isUp = false;
}

bool OrderService::start(bool restartIfRunning_)
{
	try
	{
		if (_isRunning && !restartIfRunning_) return true;
		if (stop())
		{
			_isRunning = true;
			_orderThread = thread(&OrderService::run, this);
			_messageProcessFlag = true;
			// _messageFuture = async(launch::async, &OrderService::doMessage, this);
			_doMessageThread = thread(&OrderService::doMessage, this);
			LOG4CPLUS_WARN(_logger, "下单主循环启动成功！");
			return true;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "下单主循环启动失败！因为无法停止之前的服务！");
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！原因：" << e.what());
        return false;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！");
        return false;
	}
	return false;
}

bool OrderService::stop()
{
	try
	{
		_isRunning = false;
		_messageProcessFlag = false;
		if (_orderThread.joinable()) _orderThread.join();
		if (_doMessageThread.joinable()) _doMessageThread.join();
		// if (_messageFuture.valid()) _messageFuture.get();
		LOG4CPLUS_WARN(_logger, "下单主循环停止成功！");
		return true;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！");
	}
	return false;
}

void OrderService::onMessage(Message const* message_)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	LOG4CPLUS_WARN(_logger, "Get Message: " << toString(mapMessage));
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case QUERY_ORDERS:
		handleQueryAllOrdersRequest(mapMessage);
		break;
    case QUERY_ALL_DELETE_COUNTS:
		handleQueryAllDeleteCountsRequest(mapMessage);
		break;
	case MANUAL_SEND_ORDER:
		handleSendOrderRequest(mapMessage);
		break;
	case MANUAL_DELETE_ORDER:
		handleDeleteOrderRequest(mapMessage);
		break;
	case QUERY_ALL_EXECS:
		handleQueryAllExecsRequest(mapMessage);
		break;
	case MANUAL_SEND_EXEC:
		handleSendExecRequest(mapMessage);
		break;
	case MANUAL_DELETE_EXEC:
		handleDeleteExecRequest(mapMessage);
		break;
    case QUERY_ALL_QUOTE_REQUESTS:
        handleQueryAllQuoteRequestsRequest(mapMessage);
        break;
    case MANUAL_SEND_QUOTE:
        handleManualSendQuote(mapMessage);
        break;
    case MANUAL_DELETE_QUOTE:
        handleManualDeleteQuote(mapMessage);
        break;
    case QUERY_ALL_MANUAL_QUOTES:
        handleQueryAllManualQuotes(mapMessage);
        break;
	default:
		break;
	}
}

void OrderService::handleQueryAllDeleteCountsRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		{
			unique_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_DELETE_COUNTS);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBoolean("IsLast", false);
			message->setString("underlying", "510050");
			message->setInt("deleteCount", 0);
			_producer->send(tmpDest.get(), message.get());
			OMM_LOG_INFO(_logger, "Publish All Delete CountS[" << toString(message.get()) << "]");
		}
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_DELETE_COUNTS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleQueryAllDeleteCountsRequest 处理异常！原因：" << e.what());
    }
}

void OrderService::handleQueryAllOrdersRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		for (auto const& pair : _ordersMapCache)
		{
			auto const& order = pair.second;
			switch (order.orderStatus)
			{
			case PENDING_ADD:
			case PENDING_DELETE:
			case EXCHANGE_ORDER:
			case PARTIAL_FILLED:
			{
                unique_ptr<TextMessage> message(_session->createTextMessage());
				message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
				message->setByteProperty("Type", (unsigned char)QUERY_ORDERS);
				message->setCMSCorrelationID(message_->getCMSMessageID());

                message->setBooleanProperty("IsLast", false);

                auto protoMessage = toMessage(order);
                string text;
                if (protoMessage.SerializeToString(&text))
                {
                    message->setText(text);
                    _producer->send(tmpDest.get(), message.get());
                    OMM_LOG_INFO(_logger, "Publish All Orders[" << protoMessage.ShortDebugString() << "]");
                }
                else
                {
                    LOG4CPLUS_ERROR(_logger, "Serialization Failed when Publish All Orders[" << protoMessage.ShortDebugString() << "]");
                }
			}
			break;
			default:
				break;
			}
		}
        unique_ptr<TextMessage> message(_session->createTextMessage());
		message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ORDERS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBooleanProperty("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
        OMM_LOG_INFO(_logger, "Finished Publishing All Orders.");
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleQueryAllOrdersRequest 处理异常！原因：" << e.what());
    }
}

void OrderService::handleSendOrderRequest(cms::MapMessage const* message_)
{
	try
	{
		Order order;
		STRNCPY(order.instrumentId, message_->getString("instrumentId").c_str(), sizeof(order.instrumentId));
		order.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
		order.price = message_->getDouble("orderPrice");
		order.volumeOriginalTotal = message_->getInt("volumeOriginalTotal");
		order.volumeTotal = order.volumeOriginalTotal;
		order.volumeTraded = 0;
		order.longShort = static_cast<LongShort>(message_->getByte("longShort"));
		order.orderType = static_cast<OrderType>(message_->getByte("orderType"));
		order.matchCondition = static_cast<MatchCondition>(message_->getByte("matchCondition"));
		order.openClose = static_cast<OpenClose>(message_->getByte("openClose"));
		order.orderStatus = PENDING_ADD;
		order.orderMotive = OrderMotive::Manual;
		STRCPY(order.comments, "Manual");
        order.createTriggerEvent = TriggerEvent::Manual;
        order.createTriggerTime = getNowTimeNs();
		order.portfolioId = message_->getInt("portfolioId");
        order.sender = this;
		order.level = 0;

		if (InstrumentManager::getInstance().isReady() == false) return;
        CreateOrderRequest request;
        request.order = order;
		pushMessage(request);
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process SendOrderRequest: " << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleSendOrderRequest 处理异常！原因：" << e.what());
    }
}

void OrderService::handleDeleteOrderRequest(MapMessage const* message_)
{
	try
	{
		uint64_t internalIdIdx = message_->getInt("internalId") / 3;
        if (isValidInternalId(internalIdIdx))
		{
			const Order& order = get<Order>(_orderQuoteHash[internalIdIdx]);

            CancelOrderRequest request(order.internalId, getNowTimeNs(), TriggerEvent::Manual);
			pushMessage(request);
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "No order with ID(" << message_->getInt("internalId") << ") in _orderQuoteHash");
		}
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process DeleteOrderRequest: " << e.what());
	}
}

void OrderService::publishOrder(Order const& order_)
{
    unique_ptr<TextMessage> message(_session->createTextMessage());
	message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_ORDER);

    // 迁移权益的版本 protobuf发送order信息
    auto protoMessage = toMessage(order_);
    std::string text;
    if (protoMessage.SerializeToString(&text))
    {
        message->setText(text);
        _producer->send(_destinationS2C.get(), message.get());
        OMM_LOG_INFO(_logger, "Publish Message[" << protoMessage.ShortDebugString() << "]");
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Serialization Failed when Publish Order[" << protoMessage.ShortDebugString() << "]");
    }
}

void OrderService::doMessage()
{
	Order order;
	Exec exec;
    Quote quote;
    QuoteRequest quoteRequest;
    while (_messageProcessFlag)
    {
        try
        {
            upateLogLevel();
            speedAlarmCount();
            // 处理注册信息
            processRegisterEvent();

            if (_urgencyDeleteFlag)
            {
                doDeleteAllOrders();
                _urgencyDeleteFlag = false;
            }
        }
        catch(const std::exception& e)
        {
            std::cerr << e.what() << '\n';
            LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
        }
        catch (...)
        {
            LOG4CPLUS_ERROR(_logger, "doMessage 线程异常");
        }
        
        try
        {
            try
            {
                unique_ptr<Message> message(_consumer->receiveNoWait());
                if (message) onMessage(message.get());
            }
            catch(const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
            }
            
            try
            {
                while (_orderToPublishQueue.try_dequeue(order))
                {
                    _ordersMapCache.insert_or_assign(order.internalId, order);
                    publishOrder(order);
                }
            }
            catch(const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
            }

            try
            {
                unique_ptr<Message> quoteMessage(_quoteConsumer->receiveNoWait());
                if (quoteMessage) onMessage(quoteMessage.get());
            }
            catch(const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
            }
            
            try
            {
                while (_quoteToPublishQueue.try_dequeue(quote))
                {
                    _quoteCache.insert_or_assign(quote.internalId, quote);
                    publishQuote(quote);
                }
            }
            catch(const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
            }
            
            try
            {
                while (_quoteRequestsToPublishQueue.try_dequeue(quoteRequest))
                {
                    if (!InstrumentManager::getInstance().isReady())
                    {
                        continue;
                    }
                    auto hashId = hashInstrumentId(quoteRequest.instrumentId);
                    if (-1 != hashId)
                    {
                        auto iter = _quoteRequestCache.find(quoteRequest.quoteRequestId);
                        if (iter == _quoteRequestCache.end())
                        {
                            DatabaseManager::getInstance().upsertQuoteRequest(quoteRequest);
                            
                            _quoteRequestCache.insert_or_assign(quoteRequest.quoteRequestId, quoteRequest);
                            
                            publishQuoteRequest(quoteRequest);
                        }
                        else if (false == iter->second.responsedFlag && true == quoteRequest.responsedFlag)
                        {
                            // 已经存在的询价信息, 只有回应状态变化才下发
                            // 保证重复发送的询价合约internalQuoteRequestId一致
                            STRCPY(quoteRequest.internalQuoteRequestId, iter->second.internalQuoteRequestId);
                            DatabaseManager::getInstance().upsertQuoteRequest(quoteRequest);
                            
                            _quoteRequestCache.insert_or_assign(quoteRequest.quoteRequestId, quoteRequest);

                            publishQuoteRequest(quoteRequest);
                        }
                    }
                    else
                    {
                        LOG4CPLUS_ERROR(_logger, "hashId is -1, quoteRequest:" << quoteRequest);
                    }
                }
            }
            catch(const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
            }
        }
        catch (CMSException& e)
        {
            std::cerr << e.getMessage().c_str() << '\n';
            LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.getMessage().c_str());
        }
        catch(const std::exception& e)
        {
            std::cerr << e.what() << '\n';
            LOG4CPLUS_ERROR(_logger, "doMessage 线程异常！原因：" << e.what());
        }
        catch (...)
        {
            LOG4CPLUS_ERROR(_logger, "doMessage 线程异常");
        }
    }
    
}

bool OrderService::selfTradeCheck(Order & order_) const noexcept
{
    Instrument& instrument = *order_.pInstrument;
    auto &bidOrderPriceTable = instrument.bidPriceTable;
    auto &askOrderPriceTable = instrument.askPriceTable;
    auto &bidQuotePriceTable = instrument.bidQuotePriceTable;
    auto &askQuotePriceTable = instrument.askQuotePriceTable;
    switch(order_.longShort)
    {
        case LONG_:
            if (!askOrderPriceTable.empty() && order_.price >= askOrderPriceTable.begin()->first)   // 如果自成交
            {
                SPRINTF(order_.errorMessage, 
                        "Self Trade:Bid[%d@%f] crossed Order Ask[%d@%f]", 
                        order_.internalId,
                        order_.price,
                        *(askOrderPriceTable.begin()->second.begin()),
                        askOrderPriceTable.begin()->first);
                return false;
            }
            else if (!askQuotePriceTable.empty() && order_.price >= askQuotePriceTable.begin()->first)   // 如果自成交
            {
                SPRINTF(order_.errorMessage, 
                        "Self Trade:Bid[%d@%f] crossed Quote Ask[%d@%f]", 
                        order_.internalId,
                        order_.price,
                        *(askQuotePriceTable.begin()->second.begin()),
                        askQuotePriceTable.begin()->first);
                return false;
            }
            else
            {
                return true;
            }
            break;
        case SHORT_:
            if (!bidOrderPriceTable.empty() && order_.price <= bidOrderPriceTable.rbegin()->first)
            {
                SPRINTF(order_.errorMessage, 
                        "Self Trade:Ask[%d@%f] crossed Order Bid[%d@%f]", 
                        order_.internalId,
                        order_.price,
                        *(bidOrderPriceTable.rbegin()->second.begin()),
                        bidOrderPriceTable.rbegin()->first);
                return false;
            }
            else if (!bidQuotePriceTable.empty() && order_.price <= bidQuotePriceTable.rbegin()->first)
            {
                SPRINTF(order_.errorMessage, 
                        "Self Trade:Ask[%d@%f] crossed Quote Bid[%d@%f]", 
                        order_.internalId,
                        order_.price,
                        *(bidQuotePriceTable.rbegin()->second.begin()),
                        bidQuotePriceTable.rbegin()->first);
                return false;
            }
            else
            {
                return true;
            }
            break;
        default:
            SPRINTF(order_.errorMessage, "No LongShort");
            return false;
    }
}

bool OrderService::selfTradeCheck(Quote & quote_) const noexcept
{
    Instrument& instrument = *quote_.pInstrument;
    auto &bidOrderPriceTable = instrument.bidPriceTable;
    auto &askOrderPriceTable = instrument.askPriceTable;
    if (quote_.bidSide.price >= quote_.askSide.price)
    {
        SPRINTF(quote_.errorMessage,
                "Self Trade:Bid[%d@%f] crossed Ask[%d@%f]",
                quote_.bidSide.internalId,
                quote_.bidSide.price,
                quote_.askSide.internalId,
                quote_.askSide.price);
        return false;
    }
    if (!askOrderPriceTable.empty() && quote_.bidSide.price >= askOrderPriceTable.begin()->first)   // 如果自成交
    {
        SPRINTF(quote_.errorMessage, 
                "Self Trade:Bid[%d@%f] crossed Ask[%d@%f]", 
                quote_.bidSide.internalId,
                quote_.bidSide.price,
                *(askOrderPriceTable.begin()->second.begin()),
                askOrderPriceTable.begin()->first);
        return false;
    }
    if (!bidOrderPriceTable.empty() && quote_.askSide.price <= bidOrderPriceTable.rbegin()->first)
    {
        SPRINTF(quote_.errorMessage, 
                "Self Trade:Ask[%d@%f] crossed Bid[%d@%f]", 
                quote_.askSide.internalId,
                quote_.askSide.price,
                *(bidOrderPriceTable.rbegin()->second.begin()),
                bidOrderPriceTable.rbegin()->first);
        return false;
    }

    // 大商所单腿quote相当于order
    if (DCE == instrument.exchangeId)
    {
        if (0 == quote_.bidSide.volumeOriginalTotal)
        {   // bid为空，比对ask是否有自成交
            auto& bidQuotePriceTable = instrument.bidQuotePriceTable;
            if (!bidQuotePriceTable.empty() && quote_.askSide.price <= bidQuotePriceTable.rbegin()->first)
            {
                SPRINTF(quote_.errorMessage,
                        "Self Trade:Ask[%d@%lf] crossed Quote Bid[%d@%lf]",
                        quote_.askSide.internalId,
                        quote_.askSide.price,
                        *(bidQuotePriceTable.begin()->second.begin()),
                        bidQuotePriceTable.begin()->first);
                return false;
            }
        }
        else if (0 == quote_.askSide.volumeOriginalTotal)
        {   // ask为空，比对bid是否有自成交
            auto& askQuotePriceTable = instrument.askQuotePriceTable;
            if (!askQuotePriceTable.empty() && quote_.bidSide.price >= askQuotePriceTable.begin()->first)
            {
                SPRINTF(quote_.errorMessage,
                        "Self Trade:Bid[%d@%lf] crossed Quote Ask[%d@%lf]",
                        quote_.bidSide.internalId,
                        quote_.bidSide.price,
                        *(askQuotePriceTable.begin()->second.begin()),
                        askQuotePriceTable.begin()->first);
                return false;
            }
        }
    }
    return true;
}

bool OrderService::riskControlCheck(Order& order_) const noexcept
{
    if (_speedLimitFlag)
    {
        SNPRINTF(order_.errorMessage, sizeof(order_.errorMessage), "speed limit exceeded");
        return false;
    }
    Instrument& instrument = *order_.pInstrument;

    if (!checkCanSendToExchange(order_.pInstrument, order_.level, order_.orderMotive, order_.errorMessage, sizeof(order_.errorMessage), false, order_.matchCondition))
    {
        return false;
    }

    // 验券
    if (instrument.exchangeId != ExchangeId::SHFE &&
            instrument.exchangeId != ExchangeId::INE &&
            instrument.exchangeId != ExchangeId::CFFEX)
    {
        if ((instrument.totalClosableShortPosition < 0 && order_.longShort == LONG_ && order_.openClose == CLOSE) ||
            (instrument.totalClosableLongPosition < 0 && order_.longShort == SHORT_ && order_.openClose == CLOSE))
        {
            SNPRINTF(order_.errorMessage, sizeof(order_.errorMessage), "riskCtl:平仓量超过持仓量");
            return false;
        }
    }
    else
    {
        if ((instrument.totalClosableShortPosition - instrument.todayClosableShortPosition < 0 && order_.longShort == LONG_ && order_.openClose == CLOSE) ||
            (instrument.todayClosableShortPosition < 0 && order_.longShort == LONG_ && order_.openClose == CLOSE_TODAY) ||
            (instrument.totalClosableLongPosition - instrument.todayClosableLongPosition < 0 && order_.longShort == SHORT_ && order_.openClose == CLOSE) ||
            (instrument.todayClosableLongPosition < 0 && order_.longShort == SHORT_ && order_.openClose == CLOSE_TODAY))
        {
            SNPRINTF(order_.errorMessage, sizeof(order_.errorMessage), "riskCtl:平仓量超过持仓量");
            return false;
        }

    }

    auto const& riskParam = RiskControllerManager::getInstance().getRiskControlParameters(order_.instrumentId);
	int volumeLimit = riskParam.volumeLimit;
	int positionLimit = riskParam.positionLimit;
	double relativePriceDeviationLimit = riskParam.relativePriceLimit;
	int absolutePriceDeviationLimit = riskParam.absolutePriceLimit;
	double tick = instrument.minimumTick;

    OMM_LOG_DEBUG(_logger, "riskParam: insid " << order_.instrumentId  << " volumeLimit " << volumeLimit << " positionLimit " << positionLimit << " relativePriceDeviationLimit " << relativePriceDeviationLimit << " absolutePriceDeviationLimit " << absolutePriceDeviationLimit << " tick " << tick);

	if (order_.volumeOriginalTotal > volumeLimit)
	{
		SPRINTF(order_.errorMessage, "Volume limit exceeded, volume %d > %d", order_.volumeOriginalTotal, volumeLimit);
		return false;
	}
	switch (order_.longShort)
	{
        case LONG_:
            if (instrument.totalLongPosition + order_.volumeOriginalTotal > positionLimit)
            {
                SPRINTF(order_.errorMessage,
                    "Long Position limit exceeded,position[%d]+volume[%d]>limit[%d]",
                    instrument.totalLongPosition.load(),
                    order_.volumeOriginalTotal,
                    positionLimit);
                return false;
            }
            switch(instrument.tradingStatus)
            {   
                case InstrumentTradingStatus::OpenAuction:
                case InstrumentTradingStatus::CloseAuction:
                case InstrumentTradingStatus::SupervisedStop:
                case InstrumentTradingStatus::Auction:
                    break;
                default:
                    if (instrument.pMarketData == nullptr) {
                        break;
                    }
                    if (instrument.pMarketData->asks[0]->volume != 0
                        && order_.price > instrument.pMarketData->asks[0]->price * (1 + relativePriceDeviationLimit)
                        && order_.price > instrument.pMarketData->asks[0]->price + absolutePriceDeviationLimit * tick)
                    {
                        SPRINTF(order_.errorMessage,
                            "Deviation limit exceeded,bidPrice[%lf]>marketAsk[%lf]*(1+deviation[%f])",
                            order_.price,
                            instrument.pMarketData->asks[0]->price,
                            relativePriceDeviationLimit);
                        return false;
                    }
                    if (order_.price > instrument.pMarketData->lastPrice * (1 + relativePriceDeviationLimit)
                        && order_.price > instrument.pMarketData->lastPrice + absolutePriceDeviationLimit * tick)
                    {
                        SPRINTF(order_.errorMessage,
                            "Deviation limit exceeded,bidPrice[%lf]>marketLast[%lf]*(1+deviation[%f])",
                            order_.price,
                            instrument.pMarketData->lastPrice,
                            relativePriceDeviationLimit);
                        return false;
                    }
                    break;
            }
            break;
        case SHORT_:
            if (instrument.totalShortPosition + order_.volumeOriginalTotal > positionLimit)
            {
                SPRINTF(order_.errorMessage,
                    "Short Position limit exceeded,position[%d]+volume[%d]>limit[%d]",
                    instrument.totalShortPosition.load(),
                    order_.volumeOriginalTotal,
                    positionLimit);
                return false;
            }
            switch(instrument.tradingStatus)
            {   
                case InstrumentTradingStatus::OpenAuction:
                case InstrumentTradingStatus::CloseAuction:
                case InstrumentTradingStatus::SupervisedStop:
                case InstrumentTradingStatus::Auction:
                    break;
                default:
                    if (instrument.pMarketData == nullptr) {
                        break;
                    }
                    if (instrument.pMarketData->bids[0]->volume != 0
                        && order_.price * (1 + relativePriceDeviationLimit) < instrument.pMarketData->bids[0]->price
                        && order_.price < instrument.pMarketData->bids[0]->price - absolutePriceDeviationLimit * tick)
                    {
                        SPRINTF(order_.errorMessage,
                            "Deviation limit exceeded,askPrice[%lf]<marketBid[%lf]/(1+deviation[%f])",
                            order_.price,
                            instrument.pMarketData->bids[0]->price,
                            relativePriceDeviationLimit);
                        return false;
                    }
                    if (order_.price * (1 + relativePriceDeviationLimit) < instrument.pMarketData->lastPrice
                        && order_.price < instrument.pMarketData->lastPrice - absolutePriceDeviationLimit * tick)
                    {
                        SPRINTF(order_.errorMessage,
                            "Deviation limit exceeded,askPrice[%lf]<marketLast[%lf]/(1+deviation[%f])",
                            order_.price,
                            instrument.pMarketData->lastPrice,
                            relativePriceDeviationLimit);
                        return false;
                    }
                    break;
            }
            break;
        default:
            SPRINTF(order_.errorMessage, "No LongShort");
            return false;
	}

    switch(instrument.exchangeId)
    {
        case SSE:
        case SZSE:
            return selfTradeCheck(order_);
        case CFFEX:
        case CZCE:
        case DCE:
        case SHFE:
        case INE:
        case GFEX:
            switch(order_.matchCondition)
            {
                case FOK:
                case FAK:
                    // 做市合約需要防止fak自成交
                    if ((DCE == instrument.exchangeId || CZCE == instrument.exchangeId) && instrument.isMM)
                    {
                        return selfTradeCheck(order_); 
                    }
                    return true;
                case LIMIT:
                    return selfTradeCheck(order_);
                default:
                    SPRINTF(order_.errorMessage, "UnknownOrderType");
                    return false;
            }
        default:
            SPRINTF(order_.errorMessage, "UnknownExchange");
            return false;
    }
}

bool OrderService::riskControlCheck(Quote& quote_) const noexcept
{
    if (_speedLimitFlag)
    {
        SNPRINTF(quote_.errorMessage, sizeof(quote_.errorMessage), "speed limit exceeded");
        return false;
    }
    Instrument& instrument = *quote_.pInstrument;

    if (!checkCanSendToExchange(&instrument, quote_.level, quote_.orderMotive, quote_.errorMessage, sizeof(quote_.errorMessage), false))
    {
        return false;
    }

    // 验券
    if (instrument.exchangeId != ExchangeId::SHFE &&
            instrument.exchangeId != ExchangeId::INE &&
            instrument.exchangeId != ExchangeId::CFFEX)
    {
        if ((instrument.totalClosableShortPosition < 0 && quote_.bidSide.openClose == CLOSE) ||
            (instrument.totalClosableLongPosition < 0 && quote_.askSide.openClose == CLOSE))
        {
            SNPRINTF(quote_.errorMessage, sizeof(quote_.errorMessage), "riskCtl:平仓量超过持仓量");
            return false;
        }
    }
    else
    {
        if ((instrument.totalClosableShortPosition - instrument.todayClosableShortPosition < 0 && quote_.bidSide.openClose == CLOSE) ||
            (instrument.todayClosableShortPosition < 0 && quote_.bidSide.openClose == CLOSE_TODAY) ||
            (instrument.totalClosableLongPosition - instrument.todayClosableLongPosition < 0 && quote_.askSide.openClose == CLOSE) ||
            (instrument.todayClosableLongPosition < 0 && quote_.askSide.openClose == CLOSE_TODAY))
        {
            SNPRINTF(quote_.errorMessage, sizeof(quote_.errorMessage), "riskCtl:平仓量超过持仓量");
            return false;
        }
    }

    auto const& riskParam = RiskControllerManager::getInstance().getRiskControlParameters(quote_.instrumentId);
	int volumeLimit = riskParam.volumeLimit;
	int positionLimit = riskParam.positionLimit;
	double relativePriceDeviationLimit = riskParam.relativePriceLimit;
	int absolutePriceDeviationLimit = riskParam.absolutePriceLimit;
	double tick = instrument.minimumTick;

    OMM_LOG_DEBUG(_logger, "riskParam: insid " << quote_.instrumentId  << " volumeLimit " << volumeLimit << " positionLimit " << positionLimit << " relativePriceDeviationLimit " << relativePriceDeviationLimit << " absolutePriceDeviationLimit " << absolutePriceDeviationLimit << " tick " << tick);

	if (quote_.bidSide.volumeOriginalTotal > volumeLimit)
	{
		SPRINTF(quote_.errorMessage, "Bid volume limit exceeded, volume %d > %d", quote_.bidSide.volumeOriginalTotal, volumeLimit);
        return false;
	}
	if (quote_.askSide.volumeOriginalTotal > volumeLimit)
	{
		SPRINTF(quote_.errorMessage, "Aid volume limit exceeded, volume %d > %d", quote_.askSide.volumeOriginalTotal, volumeLimit);
		return false;
	}
	if (instrument.totalLongPosition + quote_.bidSide.volumeOriginalTotal > positionLimit)
	{
		SPRINTF(quote_.errorMessage,
			"Long Position limit exceeded,position[%d]+volume[%d]>limit[%d]",
			instrument.totalLongPosition.load(),
			quote_.bidSide.volumeOriginalTotal,
			positionLimit);
		return false;
	}
	if (instrument.totalShortPosition + quote_.askSide.volumeOriginalTotal > positionLimit)
	{
		SPRINTF(quote_.errorMessage,
			"Short Position limit exceeded,position[%d]+volume[%d]>limit[%d]",
			instrument.totalShortPosition.load(),
			quote_.askSide.volumeOriginalTotal,
			positionLimit);
		return false;
	}

    switch(instrument.tradingStatus)
    {
        case InstrumentTradingStatus::OpenAuction:
        case InstrumentTradingStatus::CloseAuction:
        case InstrumentTradingStatus::SupervisedStop:
        case InstrumentTradingStatus::Auction:
            break;
        default:
            if (!instrument.pMarketData) break;
            if (instrument.pMarketData->asks[0]->volume != 0
                && quote_.bidSide.price > instrument.pMarketData->asks[0]->price * (1 + relativePriceDeviationLimit)
                && quote_.bidSide.price > instrument.pMarketData->asks[0]->price + absolutePriceDeviationLimit * tick)
            {
                SPRINTF(quote_.errorMessage,
                    "Deviation limit exceeded,bidPrice[%lf]>marketAsk[%lf]*(1+deviation[%f])",
                    quote_.bidSide.price,
                    instrument.pMarketData->asks[0]->price,
                    relativePriceDeviationLimit);
                return false;
            }
            if (instrument.pMarketData->bids[0]->volume != 0
                && quote_.askSide.price * (1 + relativePriceDeviationLimit) < instrument.pMarketData->bids[0]->price
                && quote_.askSide.price < instrument.pMarketData->bids[0]->price - absolutePriceDeviationLimit * tick)
            {
                SPRINTF(quote_.errorMessage,
                    "Deviation limit exceeded,askPrice[%lf]<marketBid[%lf]/(1+deviation[%f])",
                    quote_.askSide.price,
                    instrument.pMarketData->bids[0]->price,
                    relativePriceDeviationLimit);
                return false;
            }
            if (instrument.pMarketData->tradedVolume != 0
                && quote_.bidSide.price > instrument.pMarketData->lastPrice * (1 + relativePriceDeviationLimit)
                && quote_.bidSide.price > instrument.pMarketData->lastPrice + absolutePriceDeviationLimit * tick)
            {
                SPRINTF(quote_.errorMessage,
                    "Deviation limit exceeded,bidPrice[%lf]>marketLast[%lf]*(1+deviation[%f])",
                    quote_.bidSide.price,
                    instrument.pMarketData->lastPrice,
                    relativePriceDeviationLimit);
                return false;
            }
            if (instrument.pMarketData->tradedVolume != 0
                && quote_.askSide.price * (1 + relativePriceDeviationLimit) < instrument.pMarketData->lastPrice
                && quote_.askSide.price < instrument.pMarketData->lastPrice - absolutePriceDeviationLimit * tick)
            {
                SPRINTF(quote_.errorMessage,
                    "Deviation limit exceeded,askPrice[%lf]<marketLast[%lf]/(1+deviation[%f])",
                    quote_.askSide.price,
                    instrument.pMarketData->lastPrice,
                    relativePriceDeviationLimit);
                return false;
            }
    }
	return selfTradeCheck(quote_);
}

void OrderService::updatePriceTable(Order const& order_) noexcept
{
    Instrument& instrument = *order_.pInstrument;
    switch(instrument.exchangeId)
    {
        case CFFEX:
        case CZCE:
        case DCE:
        case SHFE:
        case INE:
        case GFEX:
            switch(order_.matchCondition)
            {
                case FOK:
                case FAK:
                    return;
                default:
                    break;
            }
        default:
            break;
    }
    auto &bidPriceTable = instrument.bidPriceTable;
    auto &askPriceTable = instrument.askPriceTable;
    switch(order_.longShort)
    {
        case LONG_:
            {
                switch(order_.orderStatus)
                {
                    case PENDING_ADD:
                        bidPriceTable[order_.price].insert(order_.internalId);
                        break;
                    case INSERT_FAILED:
                    case DELETED:
                    case PARTIAL_DELETED:
                    case FILLED:
                        if(auto it = bidPriceTable.find(order_.price);it != bidPriceTable.end())
                        {
                            it->second.erase(order_.internalId);
                            if (it->second.empty()) bidPriceTable.erase(it);
                        }
                        break;
                    default:
                        break;
                }
            }
            break;
        case SHORT_:
            {
                switch(order_.orderStatus)
                {
                    case PENDING_ADD:
                        askPriceTable[order_.price].insert(order_.internalId);
                        break;
                    case INSERT_FAILED:
                    case DELETED:
                    case PARTIAL_DELETED:
                    case FILLED:
                        if (auto it = askPriceTable.find(order_.price); it != askPriceTable.end())
                        {
                            it->second.erase(order_.internalId);
                            if (it->second.empty()) askPriceTable.erase(it);
                        }
                        break;
                    default:
                        break;
                }
            }
            break;
        default:
            break;
    }
}

void OrderService::updatePriceTable(Quote const& quote_) noexcept
{   // 默认quote都是顶单
    Instrument& instrument = *quote_.pInstrument;
    PriceTable& bidPriceTable = instrument.bidQuotePriceTable;
    PriceTable& askPriceTable = instrument.askQuotePriceTable;
    switch(quote_.bidSide.orderStatus)
    {
        case PENDING_ADD:
            if (!(DCE == instrument.exchangeId &&
                    (0 == quote_.bidSide.volumeOriginalTotal || 0 == quote_.askSide.volumeOriginalTotal)))
            {
                bidPriceTable[quote_.bidSide.price].insert(quote_.bidSide.internalId);
            }
            else
            {   // 大商所单腿quote当order处理
                if (0 != quote_.bidSide.volumeOriginalTotal)
                {
                    instrument.bidPriceTable[quote_.bidSide.price].insert(quote_.bidSide.internalId);
                }
            }
            break;
        case INSERT_FAILED:
        case DELETED:
        case PARTIAL_DELETED:
        case FILLED:
            if (!(DCE == instrument.exchangeId &&
                    (0 == quote_.bidSide.volumeOriginalTotal || 0 == quote_.askSide.volumeOriginalTotal)))
            {
                if(auto it = bidPriceTable.find(quote_.bidSide.price);it != bidPriceTable.end())
                {
                    it->second.erase(quote_.bidSide.internalId);
                    if (it->second.empty()) bidPriceTable.erase(it);
                }
            }
            else
            {   // 大商所单腿quote当order处理
                if (0 != quote_.bidSide.volumeOriginalTotal)
                {
                    auto& orderPriceTable = instrument.bidPriceTable;
                    PriceTable::iterator it = orderPriceTable.find(quote_.bidSide.price);
                    if (it != orderPriceTable.end())
                    {
                        it->second.erase(quote_.bidSide.internalId);
                        if (it->second.empty()) orderPriceTable.erase(it);
                    }
                }
            }
            break;
        default:
            break;
    }
    switch(quote_.askSide.orderStatus)
    {
        case PENDING_ADD:
            if (!(DCE == instrument.exchangeId &&
                    (0 == quote_.bidSide.volumeOriginalTotal || 0 == quote_.askSide.volumeOriginalTotal)))
            {
                askPriceTable[quote_.askSide.price].insert(quote_.askSide.internalId);
            }
            else
            {   // 大商所单腿quote当order处理
                if (0 != quote_.askSide.volumeOriginalTotal)
                {
                    instrument.askPriceTable[quote_.askSide.price].insert(quote_.askSide.internalId);
                }
            }
            break;
        case INSERT_FAILED:
        case DELETED:
        case PARTIAL_DELETED:
        case FILLED:
            if (!(DCE == instrument.exchangeId &&
                    (0 == quote_.bidSide.volumeOriginalTotal || 0 == quote_.askSide.volumeOriginalTotal)))
            {
                if (auto it = askPriceTable.find(quote_.askSide.price); it != askPriceTable.end())
                {
                    it->second.erase(quote_.askSide.internalId);
                    if (it->second.empty()) askPriceTable.erase(it);
                }
            }
            else
            {
                if (0 != quote_.askSide.volumeOriginalTotal)
                {
                    auto& orderPriceTable = instrument.askPriceTable;
                    PriceTable::iterator it = orderPriceTable.find(quote_.askSide.price);
                    if (it != orderPriceTable.end())
                    {
                        it->second.erase(quote_.askSide.internalId);
                        if (it->second.empty()) orderPriceTable.erase(it);
                    }
                }
            }
            break;
        default:
            break;
    }
}

OrderMessage OrderService::toMessage(Order const& order_)
{
    OrderMessage orderMessage;
    orderMessage.set_instrument_id(order_.instrumentId);
    orderMessage.set_price(order_.price);
    orderMessage.set_volume_original_total(order_.volumeOriginalTotal);
    orderMessage.set_volume_total(order_.volumeTotal);
    orderMessage.set_volume_traded(order_.volumeTraded);
    switch(order_.longShort)
    {
        case LONG_:
            orderMessage.set_side(OrderMessage::BUY);
            break;
        case SHORT_:
            orderMessage.set_side(OrderMessage::SELL);
            break;
        default:
            assert(false);
            break;
    }
    switch(order_.openClose)
    {
        case OPEN:
            orderMessage.set_position_effect(OrderMessage::OPEN);
            break;
        case CLOSE:
            orderMessage.set_position_effect(OrderMessage::CLOSE);
            break;
        case CLOSE_TODAY:
            orderMessage.set_position_effect(OrderMessage::CLOSE_TODAY);
            break;
        case FORCE_CLOSE:
            orderMessage.set_position_effect(OrderMessage::FORCE_CLOSE);
            break;
        case AUTO_OPEN_CLOSE:
        case OPEN_CLOSE_UNINITIALIZED:
            orderMessage.set_position_effect(OrderMessage::AUTO_OPEN_CLOSE);
            break;
        default:
            assert(false);
            break;
    }
    switch(order_.orderType)
    {
        case LIMIT:
            orderMessage.set_order_type(OrderMessage::LIMIT);
            break;
        case ANY:
            orderMessage.set_order_type(OrderMessage::ANY);
            break;
        default:
            assert(false);
            break;
    }
    switch(order_.matchCondition)
    {
        case GFD:
            orderMessage.set_match_condition(OrderMessage::GFD);
            break;
        case FOK:
            orderMessage.set_match_condition(OrderMessage::FOK);
            break;
        case FAK:
            orderMessage.set_match_condition(OrderMessage::FAK);
            break;
        default:
            assert(false);
            break;
    }
    switch(order_.orderStatus)
    {
        case PENDING_ADD:
            orderMessage.set_order_status(OrderMessage::PENDING_ADD);
            break;
        case PENDING_DELETE:
            orderMessage.set_order_status(OrderMessage::PENDING_DELETE);
            break;
        case EXCHANGE_ORDER:
            orderMessage.set_order_status(OrderMessage::EXCHANGE_ORDER);
            break;
        case FILLED:
            orderMessage.set_order_status(OrderMessage::FILLED);
            break;
        case DELETED:
            orderMessage.set_order_status(OrderMessage::DELETED);
            break;
        case READY:
            orderMessage.set_order_status(OrderMessage::READY);
            break;
        case INSERT_FAILED:
            orderMessage.set_order_status(OrderMessage::INSERT_FAILED);
            break;
        case DELETE_FAILED:
            orderMessage.set_order_status(OrderMessage::DELETE_FAILED);
            break;
        default:
            assert(false);
            break;
    }
    switch(order_.orderMotive)
    {
        case OrderMotive::MarketMaking:
            orderMessage.set_source_id(OrderMessage::MARKET_MAKING);
            break;
        case OrderMotive::Manual:
            orderMessage.set_source_id(OrderMessage::MANUAL);
            break;
        case OrderMotive::Hit:
        case OrderMotive::Hedge:
        case OrderMotive::Dime:
        case OrderMotive::MakeVolume:
            orderMessage.set_source_id(OrderMessage::AUTO_TRADING);
            break;
        default:
            orderMessage.set_source_id(OrderMessage::OTHER_SOURCE);
            break;
    }
    switch(order_.pPlatformService->getPlatformId())
    {
        case ROOTNET:
            orderMessage.set_platform_id(OrderMessage::ROOTNET);
            break;
        case FTDC:
            orderMessage.set_platform_id(OrderMessage::FTDC);
            break;
        case HUNDSUN:
            orderMessage.set_platform_id(OrderMessage::HUNDSUN);
            break;
        case ESUNNY:
            orderMessage.set_platform_id(OrderMessage::ESUNNY);
            break;
        default:
            orderMessage.set_platform_id(OrderMessage::OTHER_PLATFORM);
            break;
    }
    orderMessage.set_internal_id(order_.internalId);
    orderMessage.set_portfolio_id(order_.portfolioId);
    orderMessage.set_error_message(order_.errorMessage);
    orderMessage.set_strategy_id(order_.strategyId);
    orderMessage.set_level(order_.level);
    switch(order_.exchangeId)
    {
        case SSE:
            orderMessage.set_exchange_id(OrderMessage::SSE);
            break;
        case SZSE:
            orderMessage.set_exchange_id(OrderMessage::SZSE);
            break;
        case DCE:
            orderMessage.set_exchange_id(OrderMessage::DCE);
            break;
        case CZCE:
            orderMessage.set_exchange_id(OrderMessage::CZCE);
            break;
        case SHFE:
            orderMessage.set_exchange_id(OrderMessage::SHFE);
            break;
        case CFFEX:
            orderMessage.set_exchange_id(OrderMessage::CFFEX);
            break;
        case INE:
            orderMessage.set_exchange_id(OrderMessage::INE);
            break;
        case GFEX:
            orderMessage.set_exchange_id(OrderMessage::GFEX);
            break;
        default:
            orderMessage.set_exchange_id(OrderMessage::OTHER_EXCHANGE);
            break;
    }
    orderMessage.set_comments(order_.comments);
    return orderMessage;
}

void OrderService::updateInstrumentInfo(Order const& order_)
{
    Instrument& instrument = *order_.pInstrument;
    auto const& level = order_.level;
    switch(order_.orderMotive)
    {
        case OrderMotive::MarketMaking:
        // case OrderMotive::Hit: // Hit单不进行客户端 owna ownb展示
        case OrderMotive::Hedge:
        // case OrderMotive::Dime: // Dime单 临时关闭 todo
            if (level > static_cast<int>(instrument.bidOrderPrice.size()))
            {
                return;
            }
            // FAK FOK不进行客户端 owna ownb展示
            if (order_.matchCondition == FAK || order_.matchCondition == FOK)
            {
                return;
            }
            switch(order_.longShort)
            {
                case LONG_:
                    if (order_.internalId >= instrument.bidInternalId[level])
                    {
                        instrument.bidSideStatus[level] = order_.orderStatus;
                        instrument.bidQuantity[level] = order_.volumeOriginalTotal;
                        instrument.bidVolume[level] = order_.volumeTotal;
                        instrument.bidOrderPrice[level] = order_.price;
                        instrument.bidInternalId[level] = order_.internalId;
                    }
                    break;
                case SHORT_:
                    if (order_.internalId >= instrument.askInternalId[level])
                    {
                        instrument.askSideStatus[level] = order_.orderStatus;
                        instrument.askQuantity[level] = order_.volumeOriginalTotal;
                        instrument.askVolume[level] = order_.volumeTotal;
                        instrument.askOrderPrice[level] = order_.price;
                        instrument.askInternalId[level] = order_.internalId;
                    }
                    break;
                default:
                    break;
            }

            break;
        default:
            break;
    }

    OMM_LOG_DEBUG(_logger, "instrument info [" << toString(instrument));
}

void OrderService::updateInstrumentInfo(Quote const& quote_, bool isFeed)
{
    Instrument& instrument = *quote_.pInstrument;
    auto& level = quote_.level;
    if (quote_.orderMotive != OrderMotive::Manual)
    {
        if (level > static_cast<int>(instrument.bidOrderPrice.size())) return;

        if (quote_.bidSide.internalId >= instrument.bidInternalId[level] ||
                quote_.askSide.internalId >= instrument.askInternalId[level])
        {
            if (!isFeed)
            {   // 表示quote发单
                instrument.bidInternalId[level] = quote_.bidSide.internalId;
                instrument.askInternalId[level] = quote_.askSide.internalId;
                instrument.bidOrderPrice[level] = quote_.bidSide.price;
                instrument.askOrderPrice[level] = quote_.askSide.price;
                instrument.bidVolume[level] = quote_.bidSide.volumeTotal;
                instrument.askVolume[level] = quote_.askSide.volumeTotal;
                instrument.suggestedBidPrice[level] = quote_.bidSide.price;
                instrument.suggestedAskPrice[level] = quote_.askSide.price;
                instrument.bidSideStatus[level] = quote_.bidSide.orderStatus;
                instrument.askSideStatus[level] = quote_.askSide.orderStatus;
                instrument.quoteStatus[level] = quote_.quoteStatus;
                instrument.bidQuantity[level] = quote_.bidSide.volumeOriginalTotal;
                instrument.askQuantity[level] = quote_.askSide.volumeOriginalTotal;
                instrument.internalId[level] = quote_.internalId;
            }
            else
            {   // 处理quote回报
                switch (quote_.quoteStatus)
                {
                    case INSERT_FAILED:
                    case DELETED:
                        if (isValidInternalId(quote_.prevInternalId))
                        {
                            auto const& oldQuote = get<Quote>(_orderQuoteHash[quote_.prevInternalId / 3]);
                            instrument.bidInternalId[level] = oldQuote.bidSide.internalId;
                            instrument.askInternalId[level] = oldQuote.askSide.internalId;
                            instrument.bidOrderPrice[level] = oldQuote.bidSide.price;
                            instrument.askOrderPrice[level] = oldQuote.askSide.price;
                            instrument.bidVolume[level] = oldQuote.bidSide.volumeTotal;
                            instrument.askVolume[level] = oldQuote.askSide.volumeTotal;
                            instrument.suggestedBidPrice[level] = oldQuote.bidSide.price;
                            instrument.suggestedAskPrice[level] = oldQuote.askSide.price;
                            instrument.bidSideStatus[level] = oldQuote.bidSide.orderStatus;
                            instrument.askSideStatus[level] = oldQuote.askSide.orderStatus;
                            instrument.quoteStatus[level] = oldQuote.quoteStatus;
                            instrument.bidQuantity[level] = oldQuote.bidSide.volumeOriginalTotal;
                            instrument.askQuantity[level] = oldQuote.askSide.volumeOriginalTotal;
                            instrument.internalId[level] = oldQuote.internalId;
                        }
                        else
                        {
                            instrument.bidSideStatus[level] = quote_.bidSide.orderStatus;
                            instrument.askSideStatus[level] = quote_.askSide.orderStatus;
                            instrument.quoteStatus[level] = quote_.quoteStatus;
                            instrument.bidVolume[level] = quote_.bidSide.volumeTotal;
                            instrument.askVolume[level] = quote_.askSide.volumeTotal;
                        }
                        break;
                    default:
                        instrument.bidSideStatus[level] = quote_.bidSide.orderStatus;
                        instrument.askSideStatus[level] = quote_.askSide.orderStatus;
                        instrument.quoteStatus[level] = quote_.quoteStatus;
                        instrument.bidVolume[level] = quote_.bidSide.volumeTotal;
                        instrument.askVolume[level] = quote_.askSide.volumeTotal;
                        break;
                }
            }
        }
    }

    OMM_LOG_DEBUG(_logger, "instrument info [" << toString(instrument));
}

void OrderService::deleteAllOrders()
{
	_urgencyDeleteFlag = true;
}

bool OrderService::doDeleteAllOrders()
{
	try
	{
		if (!_isUp)
		{
			return false;
		}
		LOG4CPLUS_WARN(_logger, "开始全撤！");

		if (InstrumentManager::getInstance().isReady())
		{
            auto triggerTime = getNowTimeNs();
			for (int i = 0; i < _maxInternalId; i += 3)
            {
                auto& item = _orderQuoteHash[i / 3];
                if (holds_alternative<Order>(item))
                {
                    auto& order = get<Order>(item);
                    if (order.terminated())
                    {
                        continue;
                    }

                    if (!checkCanSendToExchange(order.pInstrument, order.level, order.orderMotive, order.errorMessage, sizeof(order.errorMessage), true))
                    {
                        LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << order.internalId);
                        continue;
                    }

                    order.orderStatus = PENDING_DELETE;
                    GatewayCancelOrderRequest req;
                    req.pInstrument = order.pInstrument;
                    req.internalId = order.internalId;
                    req.userFieldInt = order.userFieldInt;

                    order.timeDeleteCall = getNowTimeNs();
                    order.pPlatformService->pushMessage(req);

                    order.timeDelete = getNowTimeNs();
                    order.timeOfMarketDataAtDelete = order.pInstrument->marketDataRecvOriginTime;

                    order.cancelTriggerEvent = TriggerEvent::DeleteAll;
                    order.cancelTriggerTime = triggerTime;
                    _recentPeriodSendOrderCount++;
                    pushMsgForPersist(_logger, order, "OS准备撤单", __FILE__, __LINE__, order.timeDelete, true);
                }
                else if (holds_alternative<Quote>(item))
                {
                    auto& quote = get<Quote>(item);
                    if (quote.terminated())
                    {
                        continue;
                    }

                    /*
                    if (!checkCanSendToExchange(quote.pInstrument, quote.level, quote.orderMotive, quote.errorMessage, sizeof(quote.errorMessage), true))
                    {
                        LOG4CPLUS_WARN(_logger, "撤单failed, internalId=" << quote.internalId);
                        continue;
                    }
                    */

                    quote.quoteStatus = PENDING_DELETE;
                    
                    GatewayCancelQuoteRequest req;
                    req.internalId = quote.internalId;
                    req.userFieldInt = quote.userFieldInt;
                    req.pInstrument = quote.pInstrument;

                    quote.timeDeleteCall = getNowTimeNs();
                    quote.pPlatformService->pushMessage(req);

                    quote.timeDelete = getNowTimeNs();
                    quote.timeOfMarketDataAtDelete = quote.pInstrument->marketDataRecvOriginTime;

                    quote.cancelTriggerEvent = TriggerEvent::DeleteAll;
                    quote.cancelTriggerTime = triggerTime;
                    _recentPeriodSendOrderCount++;
                    pushMsgForPersist(_logger, quote, "QS准备撤单", __FILE__, __LINE__, quote.timeDelete, true);
                }
			}
			start(false);
			return true;
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "全部撤单失败！因为Instrument Manager is not ready!");
			return false;
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "全部撤单失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "全部撤单失败！");
	}
	return false;
}

bool OrderService::toMapMessage(Exec const& exec_, unique_ptr<MapMessage>& message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Exec消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", exec_.instrumentId);
	message_->setString("execId", exec_.execId);
    message_->setInt("internalId", exec_.internalId);

	message_->setInt("volume", exec_.volume);
	message_->setByte("openClose", (unsigned char)exec_.openClose);
	message_->setByte("execStatus", (unsigned char)exec_.execStatus);
	message_->setByte("execType", (unsigned char)exec_.execType);

	message_->setByte("platformId", (unsigned char)exec_.platformId);
	message_->setByte("exchangeId", (unsigned char)exec_.exchangeId);

	message_->setString("errorMessage", exec_.errorMessage);
	message_->setLong("updateTime", exec_.lastUpdateTime);
	return true;
}

void OrderService::handleQueryAllExecsRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		for (auto const& pair : _execsMapCache)
		{
			auto const& exec = pair.second;
			switch (exec.execStatus)
			{
			case PENDING_ADD:
			case PENDING_DELETE:
			case EXCHANGE_ORDER:
			{
				unique_ptr<MapMessage> message(_session->createMapMessage());
				message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
				message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXECS);
				message->setCMSCorrelationID(message_->getCMSMessageID());
				message->setBoolean("IsLast", false);
				toMapMessage(exec, message);
				_producer->send(tmpDest.get(), message.get());
				OMM_LOG_INFO(_logger, "Publish All Execs[" << toString(message.get()) << "]");
			}
			break;
			default:
				break;
			}
		}
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXECS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleQueryAllExecsRequest 处理异常！原因：" << e.what());
    }
}

bool OrderService::isFinalStatus(OrderStatus status_)
{
	switch (status_)
	{
	case DELETED:
	case FILLED:
	case INSERT_FAILED:
	case PARTIAL_DELETED:
	case READY:
		return true;
	default:
		return false;
	}
}

void OrderService::publishQuoteRequest(QuoteRequest const& quoteRequest_)
{
	unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
	message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_QUOTE_REQUEST);
	toMapMessage(quoteRequest_, message);
	_quoteProducer->send(_quoteDestinationS2C.get(), message.get());
	OMM_LOG_INFO(_logger, "Publish Message[" << toString(message.get()) << "]");
}

void OrderService::publishQuote(Quote const& quote_)
{
	unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
	message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_MANUAL_QUOTE);
	toMapMessage(quote_, message);
	_quoteProducer->send(_quoteDestinationS2C.get(), message.get());
	OMM_LOG_INFO(_logger, "Publish Quote Message[" << toString(message.get()) << "]");
}

void OrderService::setOpenClose(Quote& quote_, Instrument& instrument, OpenClose& ocBid, OpenClose& ocAsk)
{
    // manual quote bid方向判断openclose
	// if (quote_.orderMotive == OrderMotive::Manual && quote_.bidSide.openClose != OPEN)
	if (quote_.bidSide.openClose != OPEN)
	{
		if (instrument.exchangeId == SHFE || instrument.exchangeId == INE)
		{
			if (quote_.bidSide.volumeOriginalTotal > instrument.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold)
			{
				ocBid = OPEN;
			}
			else if (quote_.bidSide.volumeOriginalTotal <= instrument.todayClosableShortPosition)
			{
				ocBid = CLOSE_TODAY;
			}
			else if (quote_.bidSide.volumeOriginalTotal <= instrument.totalClosableShortPosition - instrument.todayClosableShortPosition)
			{
				ocBid = CLOSE;
			}
			else
			{
				ocBid = OPEN;
			}
		}
		else
		{
			if (quote_.bidSide.volumeOriginalTotal == 0) {
				ocBid = OPEN;
			}
			else {
				ocBid = (quote_.bidSide.volumeOriginalTotal <= instrument.totalClosableShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold) ? CLOSE : OPEN;
			}
		}
		quote_.bidSide.openClose = ocBid;
	}

    // manual quote ask方向判断openclose
	// if (quote_.orderMotive == OrderMotive::Manual && quote_.askSide.openClose != OPEN)
	if (quote_.askSide.openClose != OPEN)
	{
		if (instrument.exchangeId == SHFE || instrument.exchangeId == INE)
		{
			if (quote_.askSide.volumeOriginalTotal > instrument.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold)
			{
				ocAsk = OPEN;
			}
			else if (quote_.askSide.volumeOriginalTotal <= instrument.todayClosableLongPosition)
			{
				ocAsk = CLOSE_TODAY;
			}
			else if (quote_.askSide.volumeOriginalTotal <= instrument.totalClosableLongPosition - instrument.todayClosableLongPosition)
			{
				ocAsk = CLOSE;
			}
			else
			{
				ocAsk = OPEN;
			}
		}
		else
		{
			if (quote_.askSide.volumeOriginalTotal == 0)
			{
				ocAsk = OPEN;
			}
			else
			{
				ocAsk = (quote_.askSide.volumeOriginalTotal <= instrument.totalClosableLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold) ? CLOSE : OPEN;
			}
		}
		quote_.askSide.openClose = ocAsk;
	}

}

// 更新quoteStatus
void OrderService::updateQuoteStatus(Quote& quote, Instrument& instrument, bool isDeleteFailed)
{
    auto& quoteStatus = quote.quoteStatus;
    if (isFinalStatus(quoteStatus))
    {
        return;
    }
    auto const oldQuoteStatus = quoteStatus;

    auto const& bidStatus = quote.bidSide.orderStatus;
    auto const& askStatus = quote.askSide.orderStatus;

    if (quote.bidSide.volumeTraded == 0 && quote.askSide.volumeTraded == 0)
    {   // no traded
        if (bidStatus == INSERT_FAILED || askStatus == INSERT_FAILED)
        {
            quoteStatus = INSERT_FAILED;
        }
        else if (bidStatus == DELETED || askStatus == DELETED)
        {
            quoteStatus = DELETED;
        }
        else if (bidStatus == EXCHANGE_ORDER || askStatus == EXCHANGE_ORDER)
        {
            if (quoteStatus != PENDING_DELETE || isDeleteFailed)
            {
                if (instrument.platformId != PlatformId::YD)
                {
                    quoteStatus = EXCHANGE_ORDER;
                }
                else if (quote.userFieldInt != -1)
                {   // 易达必须有撤单id才能撤单，由于易盛只有quote回报不需要此操作
                    quoteStatus = EXCHANGE_ORDER;
                }
            }
        }
        else if (bidStatus == PENDING_ADD|| askStatus == PENDING_ADD)
        {   // 兼容pending_add状态撤单的情况
            if (quoteStatus != PENDING_DELETE || isDeleteFailed)
            {
                quoteStatus = PENDING_ADD;
            }
        }
    }
    else if (quote.bidSide.volumeTraded == quote.bidSide.volumeOriginalTotal && quote.askSide.volumeTraded == quote.askSide.volumeOriginalTotal)
    {   // all traded
        quoteStatus = FILLED;                    
    }
    else
    {   // partial traded
        if (bidStatus == DELETED || askStatus == DELETED)
        {
            quoteStatus = DELETED;
        }
        else
        {
            if (quoteStatus != PENDING_DELETE || isDeleteFailed)
            {
                if (instrument.platformId != PlatformId::YD)
                {
                    quoteStatus = EXCHANGE_ORDER;
                }
                else if (quote.userFieldInt != -1)
                {   // 易达必须有撤单id才能撤单，由于易盛只有quote回报不需要此操作
                    quoteStatus = EXCHANGE_ORDER;
                }
            }
        }
    }

    switch (quoteStatus)
    {
        case PARTIAL_FILLED:
        case EXCHANGE_ORDER:
        case FILLED:
            quote.prevInternalId = -1;
            if (oldQuoteStatus == PENDING_ADD) 
            {
                if (instrument.exchangeId == ExchangeId::CZCE)
                {
                    OMM_LOG_DEBUG(_logger, "报单数加1：原quote状态=" << quoteStatus);
                    instrument.totalSendCount += 1;
                }
                else
                {
                    OMM_LOG_DEBUG(_logger, "报单数加2：原quote状态=" << quoteStatus);
                    instrument.totalSendCount += 2;
                }
                instrument.selfOrderSentVolume += quote.bidSide.volumeOriginalTotal + quote.askSide.volumeOriginalTotal;
            }
            break;
        case DELETED:
            if (oldQuoteStatus == PENDING_ADD) 
            {
                if (instrument.exchangeId == ExchangeId::CZCE)
                {
                    OMM_LOG_DEBUG(_logger, "报单数加1：原quote状态=" << quoteStatus);
                    instrument.totalSendCount += 1;
                }
                else
                {
                    OMM_LOG_DEBUG(_logger, "报单数加2：原quote状态=" << quoteStatus);
                    instrument.totalSendCount += 2;
                }
                instrument.selfOrderSentVolume += quote.bidSide.volumeOriginalTotal + quote.askSide.volumeOriginalTotal;
            }
            OMM_LOG_DEBUG(_logger, "撤单数加1：原quote状态=" << oldQuoteStatus);
            instrument.totalCancelCount += 1;
            break;
        default:
            break;
    }
}

bool OrderService::toMapMessage(Quote const& quote_, unique_ptr<MapMessage>& message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Quote消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", quote_.instrumentId);
	message_->setString("quoteId", "");
	message_->setDouble("askOrderPrice", quote_.askSide.price);
	message_->setDouble("bidOrderPrice", quote_.bidSide.price);
	message_->setInt("askVolumeOriginalTotal", quote_.askSide.volumeOriginalTotal);
	message_->setInt("bidVolumeOriginalTotal", quote_.bidSide.volumeOriginalTotal);
	message_->setInt("askVolumeTotal", quote_.askSide.volumeTotal);
	message_->setInt("bidVolumeTotal", quote_.bidSide.volumeTotal);
	message_->setInt("askVolumeTraded", quote_.askSide.volumeTraded);
	message_->setInt("bidVolumeTraded", quote_.bidSide.volumeTraded);
	message_->setByte("askOpenClose", (unsigned char)quote_.askSide.openClose);
	message_->setByte("bidOpenClose", (unsigned char)quote_.bidSide.openClose);
	message_->setByte("askOrderStatus", (unsigned char)quote_.askSide.orderStatus);
	message_->setByte("bidOrderStatus", (unsigned char)quote_.bidSide.orderStatus);
	message_->setByte("quoteStatus", (unsigned char)quote_.quoteStatus);
	message_->setByte("sourceId", (unsigned char)quote_.orderMotive);
	message_->setByte("platformId", (unsigned char)quote_.platformId);
	message_->setInt("askInternalOrderId", quote_.askSide.internalId);
	message_->setInt("bidInternalOrderId", quote_.bidSide.internalId);
	message_->setInt("internalId", quote_.internalId);
	message_->setInt("portfolioId", quote_.portfolioId);
	message_->setString("errorMessage", quote_.errorMessage);
	message_->setInt("strategyId", quote_.strategyId);
	message_->setInt("level", quote_.level);
	message_->setByte("exchangeId", (unsigned char)quote_.exchangeId);
	message_->setLong("tradeTime", 0);
	return true;
}

bool OrderService::toMapMessage(QuoteRequest const& quoteRequest_, unique_ptr<MapMessage>& message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成QuoteRequest消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", quoteRequest_.instrumentId);
	message_->setString("quoteRequestId", quoteRequest_.quoteRequestId);
	message_->setString("requestedTime", quoteRequest_.exchangeTime);
	message_->setBoolean("responsedFlag", quoteRequest_.responsedFlag);
	return true;
}

void OrderService::getPostQuoteRequest()
{
	_quoteRequestCache.clear();

	time_t rawtime;
	time(&rawtime);
	auto thisDayInfo = localtime(&rawtime);//注意不可重入
	string start, end;

	if (thisDayInfo->tm_hour > 5 && thisDayInfo->tm_hour < 16)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 15:59:59.999";

		time_t lastTradeDay;
		if (thisDayInfo->tm_wday == 1)
		{
			lastTradeDay = rawtime - 3 * 24 * 3600;
		}
		else
		{
			lastTradeDay = rawtime - 24 * 3600;
		}
		auto lastTradeDayInfo = localtime(&lastTradeDay);
		char lastTradeDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastTradeDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastTradeDayInfo);
		start = string(lastTradeDayTimeString) + " 16:00:00.000";
	}
	else if (thisDayInfo->tm_hour >= 16)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		start = string(thisDayTimeString) + " 16:00:00.000";
		end = string(thisDayTimeString) + " 23:59:59.999";
	}
	else// thisDayInfo->tm_hour <= 5
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 16:00:00.000";

		auto lastDay = rawtime - 24 * 3600;
		auto lastDayInfo = localtime(&lastDay);
		char lastDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastDayInfo);
		start = string(lastDayTimeString) + " 16:00:00.000";
	}

	auto quoteRequests = DatabaseManager::getInstance().queryQuoteRequestsByTime(start, end);
	for (auto& quoteRequest : quoteRequests)
	{
		_quoteRequestCache[quoteRequest.quoteRequestId] = quoteRequest;
	}
}

void OrderService::processRegisterEvent()
{
    std::variant<ITradeListener*, IOrderListener*, IQuoteListener*> message;
	while (_registerMessageQueue.try_dequeue(message))
	{
        visit([&](auto&& arg)
        {
            using T = decay_t<decltype(arg)>;
            if constexpr (is_same_v<T, ITradeListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备注册成交事件回调……");
                if (arg != nullptr)
                {
                    size_t currentSize = _tradeListenerSize++;
                    if (currentSize >= _pTradeListeners.size())
                    {
                        _tradeListenerSize--;
                        LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
                        return;
                    }
                    _pTradeListeners[currentSize] = arg;
                    LOG4CPLUS_WARN(_logger, "成交事件回调函数注册成功！");
                    return;
                }
            }
            else if constexpr (is_same_v<T, IOrderListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备注册委托事件回调……");
                if (arg != nullptr)
                {
                    size_t currentSize = _orderListenerSize++;
                    if (currentSize >= _pOrderListeners.size())
                    {
                        _orderListenerSize--;
                        LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
                        return;
                    }
                    _pOrderListeners[currentSize] = arg;
                    LOG4CPLUS_WARN(_logger, "委托事件回调函数注册成功！");
                    return;
                }
            }
            else if constexpr (is_same_v<T, IQuoteListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备注册Quote事件回调……");
                if (arg != nullptr)
                {
                    size_t currentSize = _quoteListenerSize++;
                    if (currentSize >= _pQuoteListeners.size())
                    {
                        _quoteListenerSize--;
                        LOG4CPLUS_ERROR(_logger, "Quote订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
                        return;
                    }
                    _pQuoteListeners[currentSize] = arg;
                    LOG4CPLUS_WARN(_logger, "Quote事件回调函数注册成功！");
                    return;
                }
            }
        }, message);
    }
	while (_unregisterMessageQueue.try_dequeue(message))
	{
        visit([&](auto&& arg)
        {
            using T = decay_t<decltype(arg)>;
            if constexpr (is_same_v<T, ITradeListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备取消注册成交事件回调……");
                auto it = find(_pTradeListeners.begin(), _pTradeListeners.end(), arg);
                if (it != _pTradeListeners.end())
                {
                    *it = nullptr;
                    std::swap(*it, _pTradeListeners[--_tradeListenerSize]);
                    LOG4CPLUS_WARN(_logger, "已成功取消注册成交事件回调函数！");
                    return;
                }
            }
            else if constexpr (is_same_v<T, IOrderListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备取消注册委托事件回调……");
                auto it = find(_pOrderListeners.begin(), _pOrderListeners.end(), arg);
                if (it != _pOrderListeners.end())
                {
                    *it = nullptr;
                    std::swap(*it, _pOrderListeners[--_orderListenerSize]);
                    LOG4CPLUS_WARN(_logger, "已成功取消注册委托事件回调函数！");
                    return;
                }
            }
            else if constexpr (is_same_v<T, IQuoteListener*>)
            {
                LOG4CPLUS_WARN(_logger, "准备取消注册Quote事件回调……");
                auto it = find(_pQuoteListeners.begin(), _pQuoteListeners.end(), arg);
                if (it != _pQuoteListeners.end())
                {
                    *it = nullptr;
                    std::swap(*it, _pQuoteListeners[--_quoteListenerSize]);
                    LOG4CPLUS_WARN(_logger, "已成功取消注册Quote事件回调函数！");
                    return;
                }
            }
        }, message);
    }
}

bool OrderService::unregisterQuoteListener(IQuoteListener* pQuoteListener_)
{
    if (NULL == pQuoteListener_)
    {
		LOG4CPLUS_ERROR(_logger, "无法取消注册Quote事件回调函数！");
        return false;
    }
    if (_unregisterMessageQueue.enqueue(pQuoteListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool OrderService::registerQuoteListener(IQuoteListener* pQuoteListener_)
{
    if (NULL == pQuoteListener_)
    {
		LOG4CPLUS_ERROR(_logger, "Quote事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
    if (_registerMessageQueue.enqueue(pQuoteListener_))
    {
        return true;
    }
    else
    {
        return false;
    }
}

void OrderService::speedAlarmCount()
{
    static uint64_t speedLimitCountTime = getNowTimeNs(); // 流控统计开始时间
    static uint32_t speedLimitExceedSuccessionPeriodCount = 0; // 连续超过发单流控限制的周期计数

    if (SPEED_ALARM_ENABLE) 
    {   // 流控报警
        uint64_t nowTime = getNowTimeNs();
        if (nowTime - speedLimitCountTime >= SPEED_LIMIT_TIME_INTERVAL)
        {   // 超过一个统计周期
            if (_recentPeriodSendOrderCount <= MAX_SPEED_LIMIT_PER_PERIOD)
            {
                speedLimitExceedSuccessionPeriodCount = 0;
            }
            else
            {   // 一个统计周期内，下单速度超限
                speedLimitExceedSuccessionPeriodCount++;
                LOG4CPLUS_WARN(_logger, "exceeded speed limit: recentPeriodSendOrderCount=" << _recentPeriodSendOrderCount
                        << " speedLimitExceedSuccessionPeriodCount=" << speedLimitExceedSuccessionPeriodCount
                        << " nowTime=" << nowTime
                        << " startTime=" << speedLimitCountTime
                        << " timeInterval=" << SPEED_LIMIT_TIME_INTERVAL);
            }
            if (speedLimitExceedSuccessionPeriodCount < MAX_SUCCESSION_SPEED_LIMIT_EXCEEDED_LIMIT)
            {
                _speedLimitFlag = false;
                OMM_LOG_DEBUG(_logger, "reset speedLimitFlag"); 
            }
            else
            {   // 下单速度连续超限达到阈值
                _speedLimitFlag = true;
                LOG4CPLUS_WARN(_logger, "exceeded succession speed limit: speedLimitExceedSuccessionPeriodCount=" << speedLimitExceedSuccessionPeriodCount); 
            }
            // reset
            _recentPeriodSendOrderCount = 0;
            speedLimitCountTime = nowTime;
        }
    }
}

bool OrderService::pushMessage(Exec const& exec_)
{
	OMM_LOG_DEBUG(_logger, "收到行弃权请求：" << exec_);
	try
	{
		if (exec_.internalId == UNINITIALIZED_INT)
        {
            return false;
        }
		int t = 0;
		bool success = _messageQueue.try_enqueue(exec_);
		while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
		{
			success = _messageQueue.try_enqueue(exec_);
		}
		return success;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "插入行弃权请求失败！");
	}
	return false;
}


void OrderService::processMessage(Exec& exec)
{
    int tryCount = 0;
    OMM_LOG_INFO(_logger, "开始处理行弃权请求: " << exec);

    // 处理合约信息
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
    int instrumentIndex = hashInstrumentId(exec.instrumentId);
    if (instrumentIndex < 0 || instrumentIndex >= instrumentSize)
    {
        LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为对应合约不存在!");
        return;
    }
    auto& instrument = instruments[instrumentIndex];
    exec.pInstrument = &instrument;

    // 合法性校验
    if (instrument.instrumentType != InstrumentType::Options)
    {
        LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为不是期权类型合约!");
        exec.execStatus = INSERT_FAILED;
        STRCPY(exec.errorMessage, "Invalid Instrument Type");
        insertDataToVecCache(exec);

        ExecFeed execResponse;
        execResponse.internalId = exec.internalId;
        execResponse.execStatus = INSERT_FAILED;
        bool success = _messageQueue.try_enqueue(execResponse);
        while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
        {
            success = _messageQueue.try_enqueue(exec);
        }
        if (!success)
        {
            LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
        }
        return;
    }
    IPlatformService* platformService = instrument.platformService;
    if (platformService == nullptr || platformService->getPlatformId() != FTDC)
    {
        exec.execStatus = INSERT_FAILED;
        exec.platformId = platformService ? platformService->getPlatformId() : PLATFORM_UNINITIALIZED;
        STRCPY(exec.errorMessage, "Invalid Platform");
        LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为行弃权柜台未指定或不是CTP!");
        insertDataToVecCache(exec);

        ExecFeed execResponse;
        execResponse.internalId = exec.internalId;
        execResponse.execStatus = INSERT_FAILED;
        bool success = _messageQueue.try_enqueue(execResponse);
        while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
        {
            success = _messageQueue.try_enqueue(execResponse);
        }
        if (!success)
        {
            LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
        }
        return;
    }
    exec.platformId = instrument.platformService->getPlatformId();

    _execToPublishQueue.try_enqueue(exec);

    switch (exec.execStatus)
    {
        case PENDING_ADD: // 下行弃权单
            if (instrument.totalClosableLongPosition < exec.volume)
            {
                LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为持仓数量不足!");
                exec.execStatus = INSERT_FAILED;
                STRCPY(exec.errorMessage, "Invalid Volume");
                insertDataToVecCache(exec);

                ExecFeed execResponse;
                execResponse.internalId = exec.internalId;
                execResponse.execStatus = INSERT_FAILED;
                bool success = _messageQueue.try_enqueue(execResponse);
                while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
                {
                    success = _messageQueue.try_enqueue(execResponse);
                }
                if (!success)
                {
                    LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
                }
                return;
            }
            if (exec.openClose == CLOSE_TODAY)
            {
                instrument.todayClosableLongPosition -= exec.volume;
            }
            instrument.totalClosableLongPosition -= exec.volume;

            OMM_LOG_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
                << ", todayLongOpen=" << instrument.todayLongPosition
                << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                << ", todayShortOpen=" << instrument.todayShortPosition
                << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                << ", totalLongPosition=" << instrument.totalLongPosition
                << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                << ", totalShortPosition=" << instrument.totalShortPosition
                << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                << ", volume=" << exec.volume
                << ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD);
            OMM_LOG_INFO(_logger, "准备下行弃权单[" << exec << "]……");
            insertDataToVecCache(exec);
            if (platformService->pushMessage(exec) != Success)
            {
                ExecFeed execResponse;
                execResponse.internalId = exec.internalId;
                execResponse.execStatus = INSERT_FAILED;
                SPRINTF(execResponse.errorMessage, "Enqueue Failed");
                bool success = _messageQueue.try_enqueue(execResponse);
                while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
                {
                    success = _messageQueue.try_enqueue(execResponse);
                }
                if (!success)
                {
                    LOG4CPLUS_ERROR(_logger, "FATAL ERROR!无法推送下行弃权单失败的委托回报！");
                }
                return;
            }
            break;
        case PENDING_DELETE: // 撤行弃权单
            OMM_LOG_DEBUG(_logger, "准备撤执行单[" << exec << "]……");
            if (platformService->pushMessage(exec) != Success)
            {
                ExecFeed execResponse;
                execResponse.internalId = exec.internalId;
                execResponse.execStatus = DELETE_FAILED;
                bool success = _messageQueue.try_enqueue(execResponse);
                while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
                {
                    success = _messageQueue.try_enqueue(execResponse);
                }
                if (!success)
                {
                    LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送撤执行单失败的委托回报！");
                }
                return;
            }
            break;
        default:
            break;
    }
}


void OrderService::setOpenClose(Order& order, Instrument& instrument)
{
    if (order.longShort == LONG_)
    {
        switch (order.openClose)
        {
            case OPEN:
            case CLOSE:
            case CLOSE_TODAY:
            case FORCE_CLOSE:
                break;
            case AUTO_OPEN_CLOSE:
            case OPEN_CLOSE_UNINITIALIZED:
                switch (instrument.instrumentType)
                {
                    case InstrumentType::Stock:
                    case InstrumentType::ETF:
                        order.openClose = OPEN;
                        break;
                    default:
                        if (instrument.exchangeId == SHFE || instrument.exchangeId == INE)
                        {
                            if (order.volumeOriginalTotal > instrument.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold)
                            {
                                order.openClose = OPEN;
                            }
                            else if (order.volumeOriginalTotal <= instrument.todayClosableShortPosition)
                            {
                                order.openClose = CLOSE_TODAY;
                            }
                            else if (order.volumeOriginalTotal <= instrument.totalClosableShortPosition - instrument.todayClosableShortPosition)
                            {
                                order.openClose = CLOSE;
                            }
                            else
                            {
                                order.openClose = OPEN;
                            }
                        }
                        else
                        {
                            order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold) ? CLOSE : OPEN;
                        }
                        break;
                }
                break;
            default:
                LOG4CPLUS_ERROR(_logger, "openclose error, order strategyLocalId:" << order.strategyLocalId << " openclose:" << order.openClose);
                break;
        }

    }
    else
    {
        switch (order.openClose)
        {
            case OPEN:
            case CLOSE:
            case CLOSE_TODAY:
            case FORCE_CLOSE:
                break;
            case AUTO_OPEN_CLOSE:
            case OPEN_CLOSE_UNINITIALIZED:
                switch (instrument.instrumentType)
                {
                    case InstrumentType::Stock:
                    case InstrumentType::ETF:
                        order.openClose = CLOSE;
                        break;
                    default:
                        if (instrument.exchangeId == SHFE || instrument.exchangeId == INE)
                        {
                            if (order.volumeOriginalTotal > instrument.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold)
                            {
                                order.openClose = OPEN;
                            }
                            else if (order.volumeOriginalTotal <= instrument.todayClosableLongPosition)
                            {
                                order.openClose = CLOSE_TODAY;
                            }
                            else if (order.volumeOriginalTotal <= instrument.totalClosableLongPosition - instrument.todayClosableLongPosition)
                            {
                                order.openClose = CLOSE;
                            }
                            else
                            {
                                order.openClose = OPEN;
                            }
                        }
                        else
                        {
                            order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD - instrument.hold) ? CLOSE : OPEN;
                        }
                        break;
                }
                break;
            default:
                LOG4CPLUS_ERROR(_logger, "openclose error, order strategyLocalId:" << order.strategyLocalId << " openclose:" << order.openClose);
                break;
        }

    }
}

void OrderService::handleManualDeleteQuote(MapMessage const* mapMessage_)
{
	try
	{
		uint64_t internalIdIdx = mapMessage_->getInt("internalId") / 3;
        if (isValidInternalId(internalIdIdx))
		{
			const Quote& quote = get<Quote>(_orderQuoteHash[internalIdIdx]);

            CancelQuoteRequest cancelQuote(quote.internalId, getNowTimeNs(), TriggerEvent::Manual);
			pushMessage(cancelQuote);
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "No quote with ID(" << mapMessage_->getInt("internalId") << ") in _orderQuoteHash");
		}
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process DeleteOrderRequest: " << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleManualDeleteQuote 处理异常！原因：" << e.what());
    }
}

void OrderService::handleQueryAllManualQuotes(MapMessage const* mapMessage_)
{
	try
	{
		unique_ptr<Destination> tmpDest(mapMessage_->getCMSReplyTo()->clone());
		for (auto const& pair : _quoteCache)
		{
			auto const& quote = pair.second;
			if (quote.orderMotive != OrderMotive::Manual) continue;
			switch (quote.quoteStatus)
			{
			case PENDING_ADD:
			case PENDING_DELETE:
			case EXCHANGE_ORDER:
			case PARTIAL_FILLED:
			{
				unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
				message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
				message->setByteProperty("Type", (unsigned char)QUERY_ALL_MANUAL_QUOTES);
				message->setCMSCorrelationID(mapMessage_->getCMSMessageID());
				message->setBoolean("IsLast", false);
				toMapMessage(quote, message);
				_quoteProducer->send(tmpDest.get(), message.get());
				OMM_LOG_INFO(_logger, "Publish All Manual Quotes[" << toString(message.get()) << "]");
			}
			break;
			default:
				break;
			}
		}
		unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
		message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_MANUAL_QUOTES);
		message->setCMSCorrelationID(mapMessage_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_quoteProducer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send all manual quotes:" << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleQueryAllManualQuotes 处理异常！原因：" << e.what());
    }
}

void OrderService::handleManualSendQuote(MapMessage const* message_)
{
	try
    {
		Quote quote;
		STRCPY(quote.instrumentId, message_->getString("instrumentId").c_str());
		quote.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
		quote.askSide.price = message_->getDouble("askOrderPrice");
		quote.bidSide.price = message_->getDouble("bidOrderPrice");
		quote.bidSide.volumeOriginalTotal = message_->getInt("bidVolumeOriginalTotal");
		quote.askSide.volumeOriginalTotal = message_->getInt("askVolumeOriginalTotal");
		quote.askSide.volumeTotal = quote.askSide.volumeOriginalTotal;
		quote.bidSide.volumeTotal = quote.bidSide.volumeOriginalTotal;
		quote.askSide.volumeTraded = 0;
		quote.bidSide.volumeTraded = 0;
		quote.askSide.openClose = static_cast<OpenClose>(message_->getByte("askOpenClose"));
		quote.bidSide.openClose = static_cast<OpenClose>(message_->getByte("bidOpenClose"));
		quote.askSide.orderStatus = PENDING_ADD;
		quote.bidSide.orderStatus = PENDING_ADD;
		quote.quoteStatus = PENDING_ADD;
		quote.orderMotive = OrderMotive::Manual;
		STRCPY(quote.comments, "Manual");
        quote.createTriggerEvent = TriggerEvent::Manual;
        quote.createTriggerTime = getNowTimeNs();
		quote.portfolioId = message_->getInt("portfolioId");
		quote.level = 0;

        if (InstrumentManager::getInstance().isReady() == false) return;

        int id = hashInstrumentId(quote.instrumentId);
        if (id == -1) {
            LOG4CPLUS_ERROR(_logger, "instrumentId check failed");
            return;
        }

        CreateQuoteRequest request;
        request.quote = quote;
		pushMessage(request);
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process SendQuoteRequest: " << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleManualSendQuote 处理异常！原因：" << e.what());
    }
}

void OrderService::handleQueryAllQuoteRequestsRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		for (auto& pair : _quoteRequestCache)
		{
			auto& quoteRequest = pair.second;
			unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
			message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_QUOTE_REQUESTS);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBoolean("IsLast", false);
			toMapMessage(quoteRequest, message);
			_quoteProducer->send(tmpDest.get(), message.get());
			OMM_LOG_INFO(_logger, "Publish All Quote Requests[" << toString(message.get()) << "]");
		}
		unique_ptr<MapMessage> message(_quoteSession->createMapMessage());
		message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_QUOTE_REQUESTS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_quoteProducer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send quote requests snapshot:" << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleQueryAllQuoteRequestsRequest 处理异常！原因：" << e.what());
    }
}

void OrderService::publishExec(Exec const& exec_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_EXEC);
	toMapMessage(exec_, message);
	_producer->send(_destinationS2C.get(), message.get());
	OMM_LOG_INFO(_logger, "Publish Exec Message[" << toString(message.get()) << "]");
}

void OrderService::handleSendExecRequest(MapMessage const* message_)
{
	try
	{
		Exec exec;
		STRNCPY(exec.instrumentId, message_->getString("instrumentId").c_str(), sizeof(exec.instrumentId));

		exec.volume = message_->getInt("volume");
		exec.execType = static_cast<ExecAction>(message_->getByte("execType"));
		exec.openClose = static_cast<OpenClose>(message_->getByte("openClose"));
		exec.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
		exec.platformId = static_cast<PlatformId>(message_->getByte("platformId"));

		exec.execStatus = PENDING_ADD;
		exec.internalId = orderIdGenerator++;
		pushMessage(exec);
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process handleSendExecRequest: " << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleSendExecRequest 处理异常！原因：" << e.what());
    }
}

void OrderService::handleDeleteExecRequest(MapMessage const* message_)
{
	try
	{
        uint64_t internalIdIdx = message_->getInt("internalId") / 3;
        if (isValidInternalId(internalIdIdx))
        {
            Exec exec = get<Exec>(_orderQuoteHash[internalIdIdx]);
			exec.execStatus = PENDING_DELETE;
			pushMessage(exec);
        }
		else
		{
            LOG4CPLUS_ERROR(_logger, "No exec with ID(" << message_->getInt("internalId") << ") in ExecMap");
		}
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process handleDeleteExecRequest: " << e.what());
	}
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        LOG4CPLUS_ERROR(_logger, "handleDeleteExecRequest 处理异常！原因：" << e.what());
    }
}
void OrderService::processMessage(ExecFeed& execResponse_)
{
	if (execResponse_.internalId == UNINITIALIZED_INT)
	{
		LOG4CPLUS_WARN(_logger, "执行委托[" << execResponse_ << "]没有内部id，目前无法处理，已加入重试列表！");
		return;
	}

    auto internalIdIdx = execResponse_.internalId / 3;
    if (isValidInternalId(internalIdIdx))
    {
        auto& exec = get<Exec>(_orderQuoteHash[internalIdIdx]);
        if (execResponse_.execId[0])
        {
            STRCPY(exec.execId, execResponse_.execId);
        }
        if (execResponse_.execResult == NO_EXEC)
        {
            LOG4CPLUS_WARN(_logger, "执行委托回报未执行，是确认性回报[" << execResponse_ << "]");
        }
        if (execResponse_.execStatus == ERROR_STATUS)
        {
            if (exec.execStatus == PENDING_ADD)
            {
                execResponse_.execStatus = INSERT_FAILED;
            }
            else if (exec.execStatus == PENDING_DELETE)
            {
                execResponse_.execStatus = DELETE_FAILED;
            }
            else if (exec.execStatus == INSERT_FAILED)
            {
                OMM_LOG_INFO(_logger, "错误执行委托回报已处理[" << execResponse_ << "]");
                return;
            }
            else
            {
                LOG4CPLUS_FATAL(_logger, "FATAL ERROR! 错误执行委托回报[" << execResponse_ << "]vs[" << exec << "]不符合预期！");
                assert(false);
                return;
            }
        }
        if (exec.execStatus == DELETED || exec.execStatus == FILLED || exec.execStatus == INSERT_FAILED)
        {
            OMM_LOG_INFO(_logger, "Exec处于已终结状态oldExec[" << exec << "]vs[" << execResponse_ << "]已忽略");
        }
        else
        {
            auto& instrument = *exec.pInstrument;
            switch (execResponse_.execStatus)
            {
                case INSERT_FAILED:
                    OMM_LOG_INFO(_logger, "开始处理废执行单回报[" << execResponse_ << "]……");
                    STRCPY(exec.errorMessage, execResponse_.errorMessage);
                    exec.lastUpdateTime = execResponse_.lastUpdateTime;
                    exec.execStatus = INSERT_FAILED;
                    switch (exec.openClose)
                    {
                        case CLOSE:
                            instrument.totalClosableLongPosition += exec.volume;
                            break;
                        case CLOSE_TODAY:
                            instrument.totalClosableLongPosition += exec.volume;
                            instrument.todayClosableLongPosition += exec.volume;
                            break;
                        default:
                            break;
                    }
                    break;
                case DELETE_FAILED:
                    OMM_LOG_INFO(_logger, "开始处理撤废执行单回报[" << execResponse_ << "]，执行状态恢复为已报！");
                    STRCPY(exec.errorMessage, execResponse_.errorMessage);
                    exec.execStatus = EXCHANGE_ORDER;
                    exec.lastUpdateTime = execResponse_.lastUpdateTime;
                    break;
                case DELETED:
                    OMM_LOG_INFO(_logger, "开始处理已撤执行单回报[" << execResponse_ << "]");
                    STRCPY(exec.errorMessage, execResponse_.errorMessage);
                    exec.execStatus = DELETED;
                    exec.lastUpdateTime = execResponse_.lastUpdateTime;
                    switch (exec.openClose)
                    {
                        case CLOSE:
                            instrument.totalClosableLongPosition += exec.volume;
                            break;
                        case CLOSE_TODAY:
                            instrument.totalClosableLongPosition += exec.volume;
                            instrument.todayClosableLongPosition += exec.volume;
                            break;
                        default:
                            break;
                    }
                    break;
                case EXCHANGE_ORDER:
                    OMM_LOG_INFO(_logger, "开始处理已报执行单回报：" << execResponse_);
                    STRCPY(exec.errorMessage, execResponse_.errorMessage);
                    exec.execStatus = EXCHANGE_ORDER;
                    exec.lastUpdateTime = execResponse_.lastUpdateTime;
                    break;
                default:
                    break;
            }

            OMM_LOG_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
                << ", todayLongOpen=" << instrument.todayLongPosition
                << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                << ", todayShortOpen=" << instrument.todayShortPosition
                << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                << ", totalLongPosition=" << instrument.totalLongPosition
                << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                << ", totalShortPosition=" << instrument.totalShortPosition
                << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                );
        }
        if (!_execToPublishQueue.try_enqueue(exec))
        {
            LOG4CPLUS_WARN(_logger, "Exec Publish Failed[" << exec << ']');
        }
    }
}
