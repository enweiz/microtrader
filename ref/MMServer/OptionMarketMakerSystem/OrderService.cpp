#include "unistd.h"
#include "ommglobals.h"
#include "functions.h"
#include "OrderService.h"
#include "MarketDataService.h"
#include "MessagingService.h"
#include "InstrumentManager.h"
#include "DatabaseManager.h"
#include "RiskService.h"
#include "PriceManager.h"
#include "PortfolioManager.h"
#include "StrategyManager.h"
#include "VolatilityService.h"
#include "LockFreeMPMCQueue.h"
//#include "RootnetService.h"
//#include "HundsunService.h"
#include <ctime>
#include <limits>
#include <chrono>
#include <set>

using namespace std;

OrderService& OrderService::getInstance()
{
    static OrderService instance;
    return instance;
}

OrderService::OrderService() :  _todayTradeId(0), _isUp(false), _isRunning(false) 
{
    _logger = log4cplus::Logger::getInstance( stringToTString("OrderService"));
}

OrderService::~OrderService()
{
    shutdown();
}

void OrderService::initialize()
{
    _redisClient.connect(REDIS_HOST, REDIS_PORT);
    future<cpp_redis::reply> _selectFuture = _redisClient.select(REDIS_DATABASE);
    _redisClient.sync_commit();
    future<cpp_redis::reply> replyFuture = _redisClient.get("DeleteCount:510050");
    _redisClient.commit();
    _testingLogger = log4cplus::Logger::getInstance( stringToTString("TestingSnapshot"));
    LOG4CPLUS_INFO(_logger, "订单服务开始初始化……");
    setupMessageProcessor();
    _pMessagingService = &MessagingService::getInstance();
    // 根据日期初始化tradeId
    time_t rawtime;
    time (&rawtime);
    tm utcInfo;
    localtime_r(&rawtime, &utcInfo);
    char timeString[CHAR_SMALL_SIZE];
    strftime(timeString, CHAR_SMALL_SIZE, "%Y%m%d", &utcInfo);
    _todayTradeId = atoll(timeString) * 1000000;
    LOG4CPLUS_INFO(_logger, "订单服务tradeId初始化为" << _todayTradeId);
    LOG4CPLUS_INFO(_logger, "订单服务初始化完成！");
    _isUp = true;
    auto reply = replyFuture.get();
    if (!reply)
    {
        _deleteCount510050 = 0;
        future<cpp_redis::reply> setFuture =_redisClient.set("DeleteCount:510050", "0");
        future<cpp_redis::reply> expireFuture = _redisClient.expire("DeleteCount:510050", 12 * 3600);
        _redisClient.commit();
        setFuture.get();
        expireFuture.get();
    }
    else
    {
        _deleteCount510050 = stoi(reply.as_string());
    }
}

void OrderService::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(ORDER_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool OrderService::unregisterTradeListener(ITradeListener* pTradeListener_)
{
    LOG4CPLUS_INFO(_logger, "准备取消注册成交事件回调……");
    auto it = find(_pTradeListeners.begin(), _pTradeListeners.end(), pTradeListener_);
    if (it != _pTradeListeners.end())
    {
        *it = nullptr;
        LOG4CPLUS_INFO(_logger, "已成功取消注册成交事件回调函数！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "无法取消注册成交事件回调函数！");
        return false;
    }
}

bool OrderService::registerTradeListener(ITradeListener* pTradeListener_)
{
    LOG4CPLUS_INFO(_logger, "准备注册成交事件回调……");
    if (pTradeListener_ != nullptr)
    {
        size_t currentSize = _tradeListenerSize++;
        if (currentSize >= _pTradeListeners.size())
        {
            LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
            return false;
        }
        _pTradeListeners[currentSize] = pTradeListener_;
        LOG4CPLUS_INFO(_logger, "成交事件回调函数注册成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "成交事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
}

bool OrderService::unregisterOrderListener(IOrderListener* pOrderListener_)
{
    LOG4CPLUS_INFO(_logger, "准备取消注册委托事件回调……");
    auto it = find(_pOrderListeners.begin(), _pOrderListeners.end(), pOrderListener_);
    if (it != _pOrderListeners.end())
    {
        *it = nullptr;
        LOG4CPLUS_INFO(_logger, "已成功取消注册委托事件回调函数！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "无法取消注册委托事件回调函数！");
        return false;
    }
}

bool OrderService::registerOrderListener(IOrderListener* pOrderListener_)
{
    LOG4CPLUS_INFO(_logger, "准备注册委托事件回调……");
    if (pOrderListener_ != nullptr)
    {
        size_t currentSize = _orderListenerSize++;
        if (currentSize >= _pOrderListeners.size())
        {
            LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
            return false;
        }
        _pOrderListeners[currentSize] = pOrderListener_;
        LOG4CPLUS_INFO(_logger, "委托事件回调函数注册成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "委托事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
}

inline void OrderService::runQuoting(Instrument& instrument, int level_)
{
    auto &priceManager = PriceManager::getInstance();
    switch (quoteStatusSwitch(translateOrderStatus(instrument.bidSideStatus[level_]),
                translateOrderStatus(instrument.askSideStatus[level_])))
    {
    case quoteStatusSwitch(SimpleOrderStatus::Terminated, SimpleOrderStatus::Terminated):
        if (instrument.bidSideTraded[level_] < instrument.bidSideTradesAllowed[level_]
            && instrument.askSideTraded[level_] < instrument.askSideTradesAllowed[level_]
			&& instrument.bidSideTradedToClear[level_] < instrument.bidSideTradesAutoClearAllowed[level_]
			&& instrument.askSideTradedToClear[level_] < instrument.askSideTradesAutoClearAllowed[level_]
			&& !instrument.activeAvoidFlag)
        {
            instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
            instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);
            sendOrderByInstrument(instrument, level_, LongShort::LONG_);
            sendOrderByInstrument(instrument, level_, LongShort::SHORT_);
        }
        break;  
    case quoteStatusSwitch(SimpleOrderStatus::ExchangeOrder, SimpleOrderStatus::ExchangeOrder):
        if (isAuction(instrument))
        {
            break;
        }
        assert(_ordersMap.find(getMapKey(instrument.bidInternalId[level_])) != _ordersMap.end());

        instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
        instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);
        if (instrument.bidSideTraded[level_] < instrument.bidSideTradesAllowed[level_]
            && instrument.askSideTraded[level_] < instrument.askSideTradesAllowed[level_]
			&& instrument.bidSideTradedToClear[level_] < instrument.bidSideTradesAutoClearAllowed[level_]
			&& instrument.askSideTradedToClear[level_] < instrument.askSideTradesAutoClearAllowed[level_]
			&& !instrument.activeAvoidFlag)
        {
            if (priceManager.needChange(instrument, level_, LONG_)
                || priceManager.needChange(instrument, level_, SHORT_))
            {
                deleteOrderByInstrument(instrument, level_, LONG_);
                deleteOrderByInstrument(instrument, level_, SHORT_);
            }
        }
        else
        {
            deleteOrderByInstrument(instrument, level_, LONG_);
            deleteOrderByInstrument(instrument, level_, SHORT_);
        }
        break;
    case quoteStatusSwitch(SimpleOrderStatus::PendingAdd, SimpleOrderStatus::PendingAdd):
    case quoteStatusSwitch(SimpleOrderStatus::PendingDelete, SimpleOrderStatus::PendingDelete):
    case quoteStatusSwitch(SimpleOrderStatus::PendingAdd, SimpleOrderStatus::Terminated):
    case quoteStatusSwitch(SimpleOrderStatus::Terminated, SimpleOrderStatus::PendingAdd):
    case quoteStatusSwitch(SimpleOrderStatus::PendingDelete, SimpleOrderStatus::Terminated):
    case quoteStatusSwitch(SimpleOrderStatus::Terminated, SimpleOrderStatus::PendingDelete):
    case quoteStatusSwitch(SimpleOrderStatus::PendingAdd, SimpleOrderStatus::ExchangeOrder):
    case quoteStatusSwitch(SimpleOrderStatus::ExchangeOrder, SimpleOrderStatus::PendingAdd):
        break;
    case quoteStatusSwitch(SimpleOrderStatus::ExchangeOrder, SimpleOrderStatus::PendingDelete):
    case quoteStatusSwitch(SimpleOrderStatus::ExchangeOrder, SimpleOrderStatus::Terminated):
        deleteOrderByInstrument(instrument, level_, LONG_);
        break;
    case quoteStatusSwitch(SimpleOrderStatus::PendingDelete, SimpleOrderStatus::ExchangeOrder):
    case quoteStatusSwitch(SimpleOrderStatus::Terminated, SimpleOrderStatus::ExchangeOrder):
        deleteOrderByInstrument(instrument, level_, SHORT_);
        break;
    default:
        LOG4CPLUS_FATAL(_logger, "Unhandled switch case, bid status: " << instrument.bidSideStatus[level_]
                << ", ask status" <<instrument.askSideStatus[level_]);
        assert(false);
        break;
    }
}

inline void OrderService::runBidQuoting(Instrument& instrument, int level_)
{
    auto &priceManager = PriceManager::getInstance();
    switch (instrument.bidSideStatus[level_])
    {
    case PENDING_ADD:
    case PENDING_DELETE:
        break;
    case PARTIAL_FILLED:
    case EXCHANGE_ORDER:
        if (isAuction(instrument))
        {
            break;
        }
        assert(_ordersMap.find(getMapKey(instrument.bidInternalId[level_])) != _ordersMap.end());

        instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
        if (instrument.bidSideTraded[level_] < instrument.bidSideTradesAllowed[level_]
			&& instrument.bidSideTradedToClear[level_] < instrument.bidSideTradesAutoClearAllowed[level_]
			&& !instrument.activeAvoidFlag)
        {
            if (priceManager.needChange(instrument, level_, LONG_))
            {
                deleteOrderByInstrument(instrument, level_, LONG_);
            }
        }
        else
        {
            deleteOrderByInstrument(instrument, level_, LONG_);
        }
        break;  
    case INSERT_FAILED:
    case FILLED:
    case DELETED:
    case PARTIAL_DELETED:
    case READY:
        if (instrument.bidSideTraded[level_] >= instrument.bidSideTradesAllowed[level_]
			|| instrument.bidSideTradedToClear[level_] >= instrument.bidSideTradesAutoClearAllowed[level_]
			|| instrument.activeAvoidFlag)
        {
            break;
        }
        instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
        sendOrderByInstrument(instrument, level_, LongShort::LONG_);
        break;  
    case DELETE_FAILED:
    default:
		cout << "OrderService FATAL: Unknown Bid Order Status:[" << toString(instrument) << "]" << endl;
        LOG4CPLUS_FATAL(_logger, "Unknown Bid Order Status:[" << toString(instrument) << "]");
        _isRunning = false;
        break;  
    }
}

inline void OrderService::runAskQuoting(Instrument& instrument, int level_)
{
    auto &priceManager = PriceManager::getInstance();
    switch (instrument.askSideStatus[level_])
    {
    case PENDING_ADD:
    case PENDING_DELETE:
        break;
    case PARTIAL_FILLED:
    case EXCHANGE_ORDER:
        if (isAuction(instrument))
        {
            break;
        }
        assert(_ordersMap.find(getMapKey(instrument.askInternalId[level_])) != _ordersMap.end());

        instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);
        if (instrument.askSideTraded[level_] < instrument.askSideTradesAllowed[level_]
			&& instrument.askSideTradedToClear[level_] < instrument.askSideTradesAutoClearAllowed[level_]
			&& !instrument.activeAvoidFlag)
        {
            if (priceManager.needChange(instrument, level_, SHORT_))
            {
                deleteOrderByInstrument(instrument, level_, SHORT_);
            }
        }
        else
        {
            deleteOrderByInstrument(instrument, level_, SHORT_);
        }
        break;  
    case INSERT_FAILED:
    case FILLED:
    case DELETED:
    case PARTIAL_DELETED:
    case READY:
        if (instrument.askSideTraded[level_] >= instrument.askSideTradesAllowed[level_]
			|| instrument.askSideTradedToClear[level_] >= instrument.askSideTradesAutoClearAllowed[level_]
			|| instrument.activeAvoidFlag)
        {
            break;
        }
        instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);
        sendOrderByInstrument(instrument, level_, LongShort::SHORT_);
        break;  
    case DELETE_FAILED:
    default:
		cout << "OrderService FATAL: Unknown Ask Order Status:[" << toString(instrument) << "]" << endl;
        LOG4CPLUS_FATAL(_logger, "Unknown Ask Order Status:[" << toString(instrument) << "]");
        _isRunning = false;
        break;  
    }

}

void OrderService::run()
{
    try
    {
        for (;;)
        {
            if (_isRunning && InstrumentManager::getInstance().isReady())
            {
                size_t size = InstrumentManager::getInstance().getInstrumentsSize();
                Instrument* instruments = InstrumentManager::getInstance().getInstruments();
                redoErrorOrdersAndTrades();
                processUpdatingOrders();
                processOrderRequests();
				processExecRequests();
                processOrderFeeds();
                processTradeFeeds();
				processExecFeeds();

				if (_urgencyDeleteFlag)
				{
					doDeleteAllOrders();
					_urgencyDeleteFlag = false;
				}

                for (size_t i = 0; i < size; i++)
                {
                    auto& instrument = instruments[i];
                    if (instrument.isDeleted == 1 || instrument.instrumentId[0] == '\0') continue;
                    for (int j = 0; j < MAX_LEVEL; j++)
                    {
                        auto pStrategy = instrument.pStrategy[j];
                        if(!pStrategy)
                        {
                            instrument.errorId[j] = ERROR_ID_NO_STRATEGY;
                            continue;
                        }
                        else if (pStrategy->getPriceSuggestor() == NO_SUGGESTOR || pStrategy->getPriceSuggestor() == SUGGESTOR_UNINITIALIZED)
                        {
                            instrument.errorId[j] = ERROR_ID_NO_PRICESUGGESTOR;
                            continue;
                        }
                        if (!pStrategy->getIsQuoting())
                        {
                            continue;
                        }
                        if (pStrategy->useQuoteService() || instrument.instrumentType == InstrumentType::Futures)
                        {
                            continue;
                        }

                        int portfolioId = pStrategy->getPortfolioId();
                        if (portfolioId < 0 || portfolioId >= MAXIMUM_PORTFOLIO_NUM)
                        {
                            instrument.errorId[j] = ERROR_ID_NO_PORTFOLIO;
                            continue;
                        }
                        IPlatformService* platformService = instrument.platformService;
                        if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM || !platformService->isLive())
                        {
                            instrument.errorId[j] = ERROR_ID_PLATFORM_NOT_AVAILABLE;
                            continue;
                        }
                        if (!instrument.pBaseInstrument)
                        {
                            continue;
                        }

                        InstrumentTradingStatus instrumentStatus = instrument.tradingStatus;
                        switch(instrumentStatus)
                        {
                            case InstrumentTradingStatus::PreStart:
                            case InstrumentTradingStatus::MidBreak:
                            case InstrumentTradingStatus::Close:
                            case InstrumentTradingStatus::Unknown:
                                instrument.errorId[j] = ERROR_ID_MARKET_CLOSED;
                                continue;
                            default:
                                break;
                        }

                        if ( !(instrument.instrumentType == InstrumentType::Futures) &&
							(instrument.pCurve == nullptr
                            || (instrument.pCurve->shouldAutoFitCurve()
                                && !instrument.pCurve->isJustFitted())))
                        {
							if (instrument.bidSideTradingFlag[j] || instrument.askSideTradingFlag[j])
							{
								if (!instrument.pCurve)
								{
									LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
										<< ", pCurve=null");
								}
								else
								{
									LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
										<< ", pCurve=valid, shouldAutoFitCurve=" << instrument.pCurve->shouldAutoFitCurve()
										<< ", isJustFitted=" << instrument.pCurve->isJustFitted());
								}
							}

                            instrument.errorId[j] = ERROR_ID_CURVE_NOT_FITTED;
                            instrument.bidSideTradingFlag[j] = 0;
                            instrument.askSideTradingFlag[j] = 0;
                        }
                        else if (instrument.retries[j] >= instrument.maxRetries[j])
                        {
							if (instrument.bidSideTradingFlag[j] || instrument.askSideTradingFlag[j])
							{
								LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
									<< ", retries" << instrument.retries[j] << ", maxRetries=" << instrument.maxRetries[j]);
							}

                            instrument.bidSideTradingFlag[j] = 0;
                            instrument.askSideTradingFlag[j] = 0;
                        }
                        else
                        {
                            instrument.errorId[j] = ERROR_ID_NO_ERROR;
                        }

						if (instrument.bidSideTradingFlag[j]
							&& instrument.askSideTradingFlag[j]
							&& pStrategy->isRunning())
						{
							if (!instrument.isResponding)
							{
								runQuoting(instrument, j);
							}
						}
						else
						{
							if (instrument.bidSideTradingFlag[j] && pStrategy->isRunning())
							{
								if (!instrument.isResponding)
								{
									runBidQuoting(instrument, j);
								}
							}
							else
							{
								switch (instrument.bidSideStatus[j])
								{
								case PENDING_ADD:
								case PENDING_DELETE:
								case INSERT_FAILED:
								case FILLED:
								case DELETED:
								case PARTIAL_DELETED:
								case READY:
									break;
								case PARTIAL_FILLED:
								case EXCHANGE_ORDER:
									if (isAuction(instrument))
									{
										break;
									}
									deleteOrderByInstrument(instrument, j, LongShort::LONG_);
									break;
								case DELETE_FAILED:
								default:
									LOG4CPLUS_FATAL(_logger, "Unknown Status When deleting Bid Order[" << toString(instrument) << "]");
									_isRunning = false;
									break;
								}
							}
							if (instrument.askSideTradingFlag[j] && pStrategy->isRunning())
							{
								if (!instrument.isResponding)
								{
									runAskQuoting(instrument, j);
								}
							}
							else
							{
								switch (instrument.askSideStatus[j])
								{
								case PENDING_ADD:
								case PENDING_DELETE:
								case INSERT_FAILED:
								case FILLED:
								case DELETED:
								case PARTIAL_DELETED:
								case READY:
									break;
								case PARTIAL_FILLED:
								case EXCHANGE_ORDER:
									if (isAuction(instrument))
									{
										break;
									}
									deleteOrderByInstrument(instrument, j, LongShort::SHORT_);
									break;
								case DELETE_FAILED:
								default:
									LOG4CPLUS_FATAL(_logger, "Unknown Status When deleting Ask Order[" << toString(instrument) << "]");
									_isRunning = false;
									break;
								}
							}
						}
                    }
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
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "主循环core dump!!!!程序将退出！");
    }
}

// 在委托回报线程调用
void OrderService::pushTrade(Trade const& trade_)
{
    LOG4CPLUS_INFO(_logger, "收到成交回报：" << trade_);
    if (!_tradeQueue.enqueue(trade_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory.");
        exit(1);
    }
}
// 在下单线程调用
void OrderService::updateOrderId(Order const& order_)
{
    //LOG4CPLUS_INFO(_logger, "收到更新委托的请求：" << order_);
    try
    {
        bool success = _orderIdsToUpdate.try_enqueue(order_);
        while (!success)
        {
            // TODO: 反复出错怎么办？
            success = _orderIdsToUpdate.try_enqueue(order_);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    catch(...)
    {
        // TODO SEND OUT
        LOG4CPLUS_ERROR(_logger, "FATAL!!!插入委托回报请求失败！");
    }
}

bool OrderService::sendOrder(Order const& order_)
{
    //LOG4CPLUS_INFO(_logger, "收到委托请求：" << order_);
    try
    {
        // 由于下单是通过放入下单队列（不同线程）实现的，故当出现下单线程中未到达根网即下单失败的情况时（如价格检查失败等情况）
        // 下单调用方将无法知晓下单是否成功，因为不会有后续的回报出现
        // 为了解决这个问题，可以在下单线程未到达根网即下单失败时，仍将order插入_ordersMap中，同时将状态置为INSERT_FAILED，这样调用者就知道下单是否成功
        // 所以这里order_.internalOrderId必须不为空，否则无法插入_ordersMap
        if (order_.internalOrderId == UNINITIALIZED_INT) return false;
        int t = 0;
        bool success = _orderRequests.try_enqueue(order_);
        while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
        {
            success = _orderRequests.try_enqueue(order_);
        }
        return success;
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "插入委托请求失败！");
    }
    return false;
}

bool OrderService::sendExec(Exec const& exec_)
{
	//LOG4CPLUS_INFO(_logger, "收到行弃权请求：" << exec_);
	try
	{
		if (exec_.internalExecId == UNINITIALIZED_INT) return false;
		int t = 0;
		bool success = _execRequests.try_enqueue(exec_);
		while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
		{
			success = _execRequests.try_enqueue(exec_);
		}
		return success;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "插入行弃权请求失败！");
	}
	return false;
}

// 在委托回报线程调用
void OrderService::pushOrder(Order const& order_)
{
    //LOG4CPLUS_INFO(_logger, "收到委托回报：" << order_);
    if (!_orderResponseQueue.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory.");
        exit(1);
    }
}

void OrderService::pushExec(Exec const& exec_)
{
	//LOG4CPLUS_INFO(_logger, "收到行弃权回报：" << exec_);
	if (!_execResponseQueue.enqueue(exec_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory.");
		exit(1);
	}
}

void OrderService::processTradeFeeds()
{
    Trade trade;
    while (_tradeQueue.try_dequeue(trade))
    {
        LOG4CPLUS_INFO(_logger, "开始处理成交回报：" << trade);
        doTradeFeed(trade);
    }
}

void OrderService::processOrderFeeds()
{
    Order order;
    while (_orderResponseQueue.try_dequeue(order))
    {
        LOG4CPLUS_INFO(_logger, "开始处理委托回报：" << order);
        doOrderFeed(order);
    }
}

void OrderService::processExecFeeds()
{
	Exec exec;
	while (_execResponseQueue.try_dequeue(exec))
	{
		LOG4CPLUS_INFO(_logger, "开始处理行弃权回报：" << exec);
		doExecFeed(exec);
	}
}

// 只在主循环中调用
void OrderService::processUpdatingOrders()
{
    Order order;
    if (!InstrumentManager::getInstance().isReady()) return;
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    while (_orderIdsToUpdate.try_dequeue(order))
    {
        Instrument& instrument = instruments[hashInstrumentId(order.instrumentId)];
        int key = getMapKey(order);
        // 保证线程安全，_ordersMap必须只在主循环中使用
        if (_ordersMap.find(key) == _ordersMap.end())
        {
            LOG4CPLUS_ERROR(_logger, "ordersMap中找不到key=" << key << ", order=" << order);
            //exit(1);
            return;
        }
        auto &localOrder = _ordersMap[key];
        LOG4CPLUS_INFO(_logger, "开始更新委托[" << localOrder << "]的orderId！");
        strcpy(localOrder.orderId, order.orderId);
        bool isAT = localOrder.sourceId == SOURCE_AUTO_TRADING;
        bool isMM = localOrder.sourceId == SOURCE_MMSYSTEM;
        if (isMM || isAT)
        {
            switch (localOrder.longShort)
            {
            case LONG_:
                if (order.internalOrderId != UNINITIALIZED_INT && order.internalOrderId == instrument.bidInternalId[localOrder.level])
                    strcpy(instrument.bidSideOrderId[localOrder.level], order.orderId);
                break;
            case SHORT_:
                if (order.internalOrderId != UNINITIALIZED_INT && order.internalOrderId == instrument.askInternalId[localOrder.level])
                    strcpy(instrument.askSideOrderId[localOrder.level], order.orderId);
                break;
            default:
                break;
            }
            LOG4CPLUS_DEBUG(_logger, "Instrument is:" << toString(instrument));
        }
        if (order.orderId[0] != '\0') _orderIdToInternalOrderIdMap[localOrder.orderId] = key;
    }
}

void OrderService::processExecRequests()
{
	Exec exec;
	while (_execRequests.try_dequeue(exec))
	{
		int tryCount = 0;
		LOG4CPLUS_INFO(_logger, "开始处理行弃权请求: " << exec);
		Instrument* instruments = InstrumentManager::getInstance().getInstruments();
		int instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
		int instrumentIndex = hashInstrumentId(exec.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentSize)
		{
			// TODO: SEND OUT
			LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为对应合约不存在!");
			exec.execStatus = INSERT_FAILED;
			strcpy(exec.errorMessage, "Instrument Uninitialized");
			_execsMap[getMapKey(exec)] = exec;
			bool success = _execResponseQueue.try_enqueue(exec);
			while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
			{
				success = _execResponseQueue.try_enqueue(exec);
			}
			// TODO: SEND OUT
			if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
			continue;
		}
		auto &instrument = instruments[instrumentIndex];
		if (instrument.instrumentType != InstrumentType::Options)
		{
			LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为不是期权类型合约!");
			exec.execStatus = INSERT_FAILED;
			strcpy(exec.errorMessage, "Invalid Instrument Type");
			_execsMap[getMapKey(exec)] = exec;
			bool success = _execResponseQueue.try_enqueue(exec);
			while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
			{
				success = _execResponseQueue.try_enqueue(exec);
			}
			// TODO: SEND OUT
			if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
			continue;
		}
		IPlatformService* platformService = instrument.platformService;
		if (platformService == nullptr || platformService->getPlatformId() != FTDC)
		{
			exec.execStatus = INSERT_FAILED;
			exec.platformId = platformService ? platformService->getPlatformId() : PLATFORM_UNINITIALIZED;
			strcpy(exec.errorMessage, "Invalid Platform");
			LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为行弃权柜台未指定或不是CTP!");
			_execsMap[getMapKey(exec)] = exec;
			bool success = _execResponseQueue.try_enqueue(exec);
			while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
			{
				success = _execResponseQueue.try_enqueue(exec);
			}
			// TODO: SEND OUT
			if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
			continue;
		}
		exec.platformId = instrument.platformService->getPlatformId();
		_execToPublishQueue.try_enqueue(exec);
		switch (exec.execStatus)
		{
		case PENDING_ADD:
			// 下行弃权单
			if (instrument.totalClosableLongPosition < exec.volume)
			{
				LOG4CPLUS_ERROR(_logger, "行弃权单跳过[" << exec << "], 因为持仓数量不足!");
				exec.execStatus = INSERT_FAILED;
				strcpy(exec.errorMessage, "Invalid Volume");
				_execsMap[getMapKey(exec)] = exec;
				bool success = _execResponseQueue.try_enqueue(exec);
				while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
				{
					success = _execResponseQueue.try_enqueue(exec);
				}
				// TODO: SEND OUT
				if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送行弃权失败的委托回报!");
				continue;
			}
			if (exec.openClose == CLOSE_TODAY)
			{
				instrument.todayClosableLongPosition -= exec.volume;
			}
			instrument.totalClosableLongPosition -= exec.volume;
			instrument.totalClosableSelfLongPosition -= exec.volume;

			//LOG4CPLUS_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
			//	<< ", todayLongOpen=" << instrument.todayLongPosition
			//	<< ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
			//	<< ", todayShortOpen=" << instrument.todayShortPosition
			//	<< ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
			//	<< ", totalLongPosition=" << instrument.totalLongPosition
			//	<< ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
			//	<< ", totalClosableSelfLongPosition=" << instrument.totalClosableSelfLongPosition
			//	<< ", totalShortPosition=" << instrument.totalShortPosition
			//	<< ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
			//	<< ", totalClosableSelfShortPosition=" << instrument.totalClosableSelfShortPosition
			//	<< ", volume=" << exec.volume
			//	<< ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD);
			LOG4CPLUS_DEBUG(_logger, "准备下行弃权单[" << exec << "]……");
			if (platformService->sendExec(exec) == Success)
			{
				_execsMap[getMapKey(exec)] = exec;
			}
			else
			{
				exec.execStatus = INSERT_FAILED;
				sprintf(exec.errorMessage, "Enqueue Failed");
				_execsMap[getMapKey(exec)] = exec;
				bool success = _execResponseQueue.try_enqueue(exec);
				while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
				{
					success = _execResponseQueue.try_enqueue(exec);
				}
				// TODO: SEND OUT
				if (!success) LOG4CPLUS_ERROR(_logger, "FATAL ERROR!无法推送下行弃权单失败的委托回报！");
				return;
			}
			break;
		case PENDING_DELETE:
			// 撤行弃权单
			LOG4CPLUS_DEBUG(_logger, "准备撤执行单[" << exec << "]……");
			if (platformService->deleteExec(exec) != Success)
			{
				exec.execStatus = DELETE_FAILED;
				bool success = _execResponseQueue.try_enqueue(exec);
				while (tryCount++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
				{
					success = _execResponseQueue.try_enqueue(exec);
				}
				// TODO: SEND OUT
				if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送撤执行单失败的委托回报！");
				return;
			}
			break;
		default:
			break;
		}
	}
}

void OrderService::processOrderRequests()
{
    int t = 0;
    Order order;
    if (_orderRequests.try_dequeue(order))
    {
        LOG4CPLUS_INFO(_logger, "开始处理下单请求：" << order);
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int instrumentIndex = hashInstrumentId(order.instrumentId);
        auto &instrument = instruments[instrumentIndex];

        if (instruments == nullptr)
        {
            // TODO: SEND OUT
            LOG4CPLUS_FATAL(_logger, "FATAL ERROR!下单终止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
            order.orderStatus = INSERT_FAILED;
            strcpy(order.errorMessage, "Instrument Uninitialized");
            _ordersMap[getMapKey(order)] = order;
            bool success = _orderResponseQueue.try_enqueue(order);
            while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
            {
                success = _orderResponseQueue.try_enqueue(order);
            }
            // TODO: SEND OUT
            if (!success) LOG4CPLUS_ERROR(_logger, "FATAL ERROR!无法推送下单失败的委托回报！");
            return;
        }
        IPlatformService* platformService = instrument.platformService;
        if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM)
        {
            LOG4CPLUS_ERROR(_logger, "手动下单跳过[" << order << "]，因为没有指定下单柜台！");
            order.orderStatus = INSERT_FAILED;
            order.platformId = UNKNOWN_PLATFORM;
            strcpy(order.errorMessage, "Unkown Platform");
            _ordersMap[getMapKey(order)] = order;
            bool success = _orderResponseQueue.try_enqueue(order);
            while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
            {
                success = _orderResponseQueue.try_enqueue(order);
            }
            // TODO: SEND OUT
            if (!success) LOG4CPLUS_ERROR(_logger, "FATAL ERROR!无法推送下单失败的委托回报！");
            return;
        }
        order.platformId = instrument.platformService->getPlatformId();
        _orderToPublishQueue.try_enqueue(order);
        switch(order.orderStatus)
        {
        case PENDING_ADD:
            // 手动下单
            if (order.longShort == LONG_)
            {
                switch(instrument.instrumentType)
                {
                case InstrumentType::Stock:
                case InstrumentType::ETF:
                    order.openClose = OPEN;
                    break;
                default:
					if (order.openClose == CLOSE_SELF)
					{
						order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableSelfShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
					}
					else if (order.openClose != OPEN)
					{
						if (instrument.exchangeId == SHFE)
						{
							if (order.volumeOriginalTotal > instrument.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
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
							order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
						}
					}
                    break;
                }
                if (order.openClose == CLOSE)
                {
					instrument.totalClosableShortPosition -= order.volumeOriginalTotal;
					instrument.totalClosableSelfShortPosition -= order.volumeOriginalTotal;
                }
                else if (order.openClose == CLOSE_TODAY)
                {
					instrument.totalClosableShortPosition -= order.volumeOriginalTotal;
					instrument.todayClosableShortPosition -= order.volumeOriginalTotal;
					instrument.totalClosableSelfShortPosition -= order.volumeOriginalTotal;
                }
            }
            else
            {
                switch(instrument.instrumentType)
                {
                case InstrumentType::Stock:
                case InstrumentType::ETF:
                    order.openClose = CLOSE;
                    break;
                default:
					if (order.openClose == CLOSE_SELF)
					{
						order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableSelfLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
					}
					else if (order.openClose != OPEN)
					{
						if (instrument.exchangeId == SHFE)
						{
							if (order.volumeOriginalTotal > instrument.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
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
							order.openClose = (order.volumeOriginalTotal <= instrument.totalClosableLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
						}
					}
					break;
                }
				if (order.openClose == CLOSE)
				{
					instrument.totalClosableLongPosition -= order.volumeOriginalTotal;
					instrument.totalClosableSelfLongPosition -= order.volumeOriginalTotal;
				}
				else if (order.openClose == CLOSE_TODAY)
                {
					instrument.totalClosableLongPosition -= order.volumeOriginalTotal;
					instrument.todayClosableLongPosition -= order.volumeOriginalTotal;
					instrument.totalClosableSelfLongPosition -= order.volumeOriginalTotal;
                }
            }
			//LOG4CPLUS_DEBUG(_logger, "InstrumentId=" << instrument.instrumentId
			//	<< ", todayLongOpen=" << instrument.todayLongPosition
			//	<< ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
			//	<< ", todayShortOpen=" << instrument.todayShortPosition
			//	<< ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
			//	<< ", totalLongPosition=" << instrument.totalLongPosition
			//	<< ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
			//	<< ", totalClosableSelfLongPosition=" << instrument.totalClosableSelfLongPosition
			//	<< ", totalShortPosition=" << instrument.totalShortPosition
			//	<< ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
			//	<< ", totalClosableSelfShortPosition=" << instrument.totalClosableSelfShortPosition
			//	<< ", volume=" << order.volumeOriginalTotal
			//	<< ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD
			//	<< ", oc=" << order.openClose);

            // 将订单推向柜台下单队列之前的订单状态置为Pending Add, 之后有两种情况:
            // 1. 由于合约未初始化，价格检查失败或没有指定下单柜台，委托没有推向队列，但在回报队列中插入了INSERT FAILED回报，在处理委托回报时会按照正常流程处理
            // 2. 委托成功推向了队列，委托回报由其他模块生成，仍按正常流程处理
            // 在这两种情况中，order中的信息出了status之外，在收到汇报之前都是不变的
            if (order.sourceId == SOURCE_MMSYSTEM || order.sourceId == SOURCE_AUTO_TRADING)
            {
                if (order.longShort == LongShort::LONG_)
                {
					instrument.bidSideStatus[order.level] = PENDING_ADD;
					instrument.bidQuantity[order.level] = order.volumeOriginalTotal;
					instrument.bidVolume[order.level] = order.volumeOriginalTotal;
					instrument.bidOrderPrice[order.level] = order.orderPrice;
					instrument.bidInternalId[order.level] = order.internalOrderId;
                    strcpy(instrument.bidSideOrderId[order.level], order.orderId);
                }
                else
                {
					instrument.askSideStatus[order.level] = PENDING_ADD;
					instrument.askQuantity[order.level] = order.volumeOriginalTotal;
					instrument.askVolume[order.level] = order.volumeOriginalTotal;
					instrument.askOrderPrice[order.level] = order.orderPrice;
					instrument.askInternalId[order.level] = order.internalOrderId;
                    strcpy(instrument.askSideOrderId[order.level], order.orderId);
                }
            }

                order.platformId = platformService->getPlatformId();
                LOG4CPLUS_DEBUG(_logger, "准备下单[" << order << "]……");
                if (platformService->sendOrder(order) == Success)
                {
                    _ordersMap[getMapKey(order)] = order;
                }
                else
                {
                    order.orderStatus = INSERT_FAILED;
                    sprintf(order.errorMessage, "Enqueue Failed");
                    _ordersMap[getMapKey(order)] = order;
                    bool success = _orderResponseQueue.try_enqueue(order);
                    while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
                    {
                        success = _orderResponseQueue.try_enqueue(order);
                    }
                    // TODO: SEND OUT
                    if (!success) LOG4CPLUS_ERROR(_logger, "FATAL ERROR!无法推送下单失败的委托回报！");
                    return;
                }
                break;
            case PENDING_DELETE:
                LOG4CPLUS_DEBUG(_logger, "准备撤单[" << order << "]……");
                if (platformService->deleteOrder(order) != Success)
                {
                    order.orderStatus = DELETE_FAILED;
                    bool success = _orderResponseQueue.try_enqueue(order);
                    while (t++ <= MAX_PUSHORDERTRADE_TRIALS && !success)
                    {
                        success = _orderResponseQueue.try_enqueue(order);
                    }
                    // TODO: SEND OUT
                    if (!success) LOG4CPLUS_FATAL(_logger, "FATAL ERROR!无法推送下单失败的委托回报！");
                    return;
                }
                break;
            default:
                break;
        }
    }
}

void OrderService::doExecFeed(Exec& execResponse_)
{
	if (InstrumentManager::getInstance().isReady() == false)
	{
		// TODO SEND OUT
		LOG4CPLUS_ERROR(_logger, "执行委托处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
		exit(1);//return;
	}
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentIndex = hashInstrumentId(execResponse_.instrumentId);
	auto& instrument = instruments[instrumentIndex];
	
	if (execResponse_.internalExecId == UNINITIALIZED_INT)
	{
		LOG4CPLUS_DEBUG(_logger, "执行委托[" << execResponse_ << "]没有内部id，目前无法处理，已加入重试列表！");
		return;
	}

	uint64_t key = getMapKey(execResponse_);
	if (execResponse_.execId[0] && _execsMap.find(key) == _execsMap.end())
	{
		LOG4CPLUS_WARN(_logger, "未知的执行委托[" << execResponse_ << "]不在exec map中！");
		return;
	}
	else if (_execsMap.find(key) == _execsMap.end())
	{
		// TODO SEND OUT
		LOG4CPLUS_FATAL(_logger, "FATAL ERROR! 委托回报[" << execResponse_ << "]不在exec map中！");
		exit(1);//return;
	}

	auto& exec = _execsMap[key];
	if (execResponse_.execId[0])
	{
		strcpy(exec.execId, execResponse_.execId);
	}
	if (execResponse_.execResult == NO_EXEC)
	{
		LOG4CPLUS_INFO(_logger, "执行委托回报未执行，是确认性回报[" << execResponse_ << "]");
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
			LOG4CPLUS_INFO(_logger, "错误执行委托回报已处理[" << execResponse_ << "]");
			return;
		}
		else
		{
			// TODO SEND OUT
			LOG4CPLUS_FATAL(_logger, "FATAL ERROR! 错误执行委托回报[" << execResponse_ << "]vs[" << exec << "]不符合预期！");
			exit(1);//return;
		}
	}
	if (exec.execStatus == DELETED || exec.execStatus == FILLED || exec.execStatus == INSERT_FAILED)
	{
		LOG4CPLUS_INFO(_logger, "Exec处于已终结状态oldExec[" << exec << "]vs[" << execResponse_ << "]已忽略");
	}
	else
	{
		switch (execResponse_.execStatus)
		{
		case INSERT_FAILED:
			LOG4CPLUS_INFO(_logger, "开始处理废执行单回报[" << execResponse_ << "]……");
			strcpy(exec.errorMessage, execResponse_.errorMessage);
			exec.lastUpdateTime = execResponse_.lastUpdateTime;
			exec.execStatus = INSERT_FAILED;
			switch (exec.openClose)
			{
			case CLOSE:
				instrument.totalClosableLongPosition += exec.volume;
				instrument.totalClosableSelfLongPosition += exec.volume;
				break;
			case CLOSE_TODAY:
				instrument.totalClosableLongPosition += exec.volume;
				instrument.todayClosableLongPosition += exec.volume;
				instrument.totalClosableSelfLongPosition += exec.volume;
				break;
			default:
				break;
			}
			break;
		case DELETE_FAILED:
			LOG4CPLUS_INFO(_logger, "开始处理撤废执行单回报[" << execResponse_ << "]，执行状态恢复为已报！");
			strcpy(exec.errorMessage, execResponse_.errorMessage);
			exec.execStatus = EXCHANGE_ORDER;
			exec.lastUpdateTime = execResponse_.lastUpdateTime;
			break;
		case DELETED:
			LOG4CPLUS_INFO(_logger, "开始处理已撤执行单回报[" << execResponse_ << "]");
			strcpy(exec.errorMessage, execResponse_.errorMessage);
			exec.execStatus = DELETED;
			exec.lastUpdateTime = execResponse_.lastUpdateTime;
			switch (exec.openClose)
			{
			case CLOSE:
				instrument.totalClosableLongPosition += exec.volume;
				instrument.totalClosableSelfLongPosition += exec.volume;
				break;
			case CLOSE_TODAY:
				instrument.totalClosableLongPosition += exec.volume;
				instrument.todayClosableLongPosition += exec.volume;
				instrument.totalClosableSelfLongPosition += exec.volume;
				break;
			default:
				break;
			}
			break;
		case EXCHANGE_ORDER:
			LOG4CPLUS_INFO(_logger, "开始处理已报执行单回报：" << execResponse_);
			strcpy(exec.errorMessage, execResponse_.errorMessage);
			exec.execStatus = EXCHANGE_ORDER;
			exec.lastUpdateTime = execResponse_.lastUpdateTime;
			break;
		default:
			break;
		}
	}
	if (!_execToPublishQueue.try_enqueue(exec))
	{
		LOG4CPLUS_WARN(_logger, "Exec Publish Failed[" << exec << ']');
	}
}

// 以下函数仅可在主循环调用，否则线程不安全
void OrderService::doOrderFeed(Order& orderResponse_)
{
    if (InstrumentManager::getInstance().isReady() == false)
    {
        // TODO SEND OUT
        LOG4CPLUS_ERROR(_logger, "委托处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
        exit(1);//return;
    }
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentIndex = hashInstrumentId(orderResponse_.instrumentId);
    Instrument& instrument = instruments[instrumentIndex];
    // 关于internalOrderId及orderId何时为空：
    // 1. 正常的委托回报，internalOrderId为空，orderId不为空，此时可以根据_orderIdToInternalOrderIdMap找到internalOrderId，进而getMapKey
    // 2. 下单失败回报，internalOrderId不为空，orderResponse_.orderId为-1，此时可以getMapKey，且_ordersMap[key].orderId=-1，故sanity check没问题
    // 3. 撤单失败回报，internalOrderId与orderId都不为空
    // 4. 无论saveOrder在哪做，下单后在根网给orderId之前（或主循环还未processSavingOrder前）交易所回报已回来
    //    此时internalOrderId为空且orderIdToInternalOrderIdMap无此orderId
    if (orderResponse_.internalOrderId == UNINITIALIZED_INT
        && _orderIdToInternalOrderIdMap.find(orderResponse_.orderId) == _orderIdToInternalOrderIdMap.end())
    {
        stringstream ss;
        ss << "OrderId[bid,ask]=";
        for (int level = 0; level < MAX_LEVEL; level++) ss << "(" << instrument.bidSideOrderId[level] << "," << instrument.askSideOrderId[level] << "),";
        LOG4CPLUS_DEBUG(_logger, orderResponse_ << "找不到原委托！" << ss.str() << "--->准备加入重试列表待稍后重试！");
        while (_errorOrderQueue.try_enqueue(orderResponse_) == false);
        LOG4CPLUS_DEBUG(_logger, "委托[" << orderResponse_ << "]目前无法处理，已加入重试列表！");
        return;
    }
    if (orderResponse_.internalOrderId == UNINITIALIZED_INT)
    {
        orderResponse_.internalOrderId = _orderIdToInternalOrderIdMap[orderResponse_.orderId];
        //HundsunService::getInstance().updateSelfTradeCheck(orderResponse_);
    }
    uint64_t key = getMapKey(orderResponse_);

    // 当FTDC委托返回时OrderResponse一定会有internalOrderId，但有可能不在order map中，这是正常的
    if (orderResponse_.internalOrderId != UNINITIALIZED_INT && orderResponse_.orderId[0] != '\0'
        && _ordersMap.find(key) == _ordersMap.end())
    {
        LOG4CPLUS_WARN(_logger, "未知的委托[" << orderResponse_ << "]不在order map中！");
        return;
    }
    else if (_ordersMap.find(key) == _ordersMap.end())
    {
        // TODO SEND OUT
        LOG4CPLUS_FATAL(_logger, "FATAL ERROR! 委托回报[" << orderResponse_ << "]不在order map中！");
        exit(1);//return;
    }
    OrderStatus status;
    int oldRemainVolume, oldOriginalVolume, remainVolume, originalVolume, oldTradedVol, tradedVol;
    Order& order = _ordersMap[key];
    //LOG4CPLUS_INFO(_logger, "找到原委托[" << order << "]！");
    int level = order.level;
    bool isLong = order.longShort == LONG_;
    bool isMM = order.sourceId == SOURCE_MMSYSTEM;
    bool isManual = order.sourceId == SOURCE_MANUAL;
    bool isAT = order.sourceId == SOURCE_AUTO_TRADING;
    int newId = orderResponse_.internalOrderId;
    int oldId = (isMM || isAT)? (isLong? instrument.bidInternalId[level].load() : instrument.askInternalId[level].load()) : newId;

	if (orderResponse_.orderStatus == ERROR_STATUS)
	{
		if (order.orderStatus == PENDING_DELETE)
		{
			orderResponse_.orderStatus = DELETE_FAILED;
		}
		else if (order.orderStatus == PENDING_ADD)
		{
			orderResponse_.orderStatus = INSERT_FAILED;
		}
		else
		{
			return;
		}
	}
	if (orderResponse_.orderId[0] != '\0')
	{
		strcpy(order.orderId, orderResponse_.orderId);
	}
	strcpy(orderResponse_.comments, order.comments);

	if (instrument.platformId == ESUNNY)
	{
		LOG4CPLUS_INFO(_logger, "开始更新委托[" << order << "]的orderId！");
		if (isMM || isAT)
		{
			switch (order.longShort)
			{
			case LONG_:
				if (orderResponse_.internalOrderId != UNINITIALIZED_INT && orderResponse_.internalOrderId == instrument.bidInternalId[order.level])
					strcpy(instrument.bidSideOrderId[order.level], orderResponse_.orderId);
				break;
			case SHORT_:
				if (orderResponse_.internalOrderId != UNINITIALIZED_INT && orderResponse_.internalOrderId == instrument.askInternalId[order.level])
					strcpy(instrument.askSideOrderId[order.level], orderResponse_.orderId);
				break;
			default:
				break;
			}
			LOG4CPLUS_DEBUG(_logger, "Instrument is:" << toString(instrument));
		}
		if (order.orderId[0] != '\0') _orderIdToInternalOrderIdMap[order.orderId] = key;
	}

    // 以下Sanity check
    // order中信息应与orderResponse中信息基本一致；
    // newId=oldId时order中信息应与Instrument中信息完全一致
    if ((isMM || isAT) && (level < 0 || level >= MAX_LEVEL))
    {
        // TODO SEND OUT
        instrument.errorId[level] = ERROR_ID_ORDER_FEED_SANITY_CHECK_FAILED;
		cout << "OrderService: FATAL ERROR!委托[" << orderResponse_ << "]是AT/做市单但level[" << level << "]超出范围[0," << MAX_LEVEL - 1 << "]！" << endl;
        LOG4CPLUS_FATAL(_logger, "FATAL ERROR!委托[" << orderResponse_ << "]是AT/做市单但level[" << level << "]超出范围[0," << MAX_LEVEL - 1 << "]！");
        exit(1);//return;
    }
    if (order.volumeOriginalTotal != orderResponse_.volumeOriginalTotal
        || (strcmp(order.orderId, orderResponse_.orderId) || order.internalOrderId != orderResponse_.internalOrderId)
        || (orderResponse_.orderStatus == FILLED && orderResponse_.volumeTotal != 0)
        || order.longShort != orderResponse_.longShort
        || order.instrumentId != orderResponse_.instrumentId)
    {
        // TODO SEND OUT
        //LOG4CPLUS_ERROR(_logger, "FATAL ERROR!委托回报[" << orderResponse_ << "]的下单量(" << orderResponse_.volumeOriginalTotal
        //    << ")与缓存的值(" << order.volumeOriginalTotal << ")或者orderId(" << orderResponse_.orderId
        //    << ")与缓存的值(" << order.orderId << ")或者BSFlag(" << orderResponse_.longShort
        //    << ")与缓存的值(" << order.longShort << ")或者InstrumentId(" << orderResponse_.instrumentId
        //    << ")与缓存的值(" << order.instrumentId << ")不匹配！或者虽然orderId匹配但internalOrderId不匹配或者已成回报剩余成交>0!");
        //exit(1);//return;
    }
    if (isMM)
    {
        // TODO SEND OUT
        if (newId > oldId)
        {
            // 发单时instrument的internalOrderId会更新到最新，所以不可能出现这样的情况，
            // 若出现就说明什么地方将instrument.internalOrderId又置回了原来的旧的值，所以是严重的错误
            LOG4CPLUS_FATAL(_logger, "FATAL ERROR!回报[" << orderResponse_ << "]中OrderId(" << newId << ")新于合约缓存OrderId(" << oldId << ")！");
            instrument.errorId[level]= ERROR_ID_INTERNAL_ORDER_ID_MISMATCH;
            instrument.retries[level]++;
            exit(1);//return;
        }
     //   else if (newId == oldId)
     //   {
     //       if (isLong)
     //       {
     //           if (order.volumeTotal != instrument.bidVolume[level]
     //               || order.orderPrice != instrument.bidOrderPrice[level]
     //               || strcmp(order.orderId, instrument.bidSideOrderId[level])
     //               || order.volumeOriginalTotal != instrument.bidQuantity[level])
     //           {
					//cout << "OrderService: FATAL ERROR!orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
					//	<< "[" << order.volumeTotal << "] vs [" << instrument.bidVolume[level] << "]"
					//	<< "[" << order.orderPrice << "] vs [" << instrument.bidOrderPrice[level] << "]"
					//	<< "[" << order.orderId << "] vs [" << instrument.bidSideOrderId[level] << "]"
					//	<< "[" << order.volumeOriginalTotal << "] vs [" << instrument.bidQuantity[level] << "]" << endl;
     //               LOG4CPLUS_ERROR(_logger, "FATAL ERROR!orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
     //                   << "[" << order.volumeTotal << "] vs [" << instrument.bidVolume[level] << "]"
     //                   << "[" << order.orderPrice << "] vs [" << instrument.bidOrderPrice[level] << "]"
     //                   << "[" << order.orderId << "] vs [" << instrument.bidSideOrderId[level] << "]"
     //                   << "[" << order.volumeOriginalTotal << "] vs [" << instrument.bidQuantity[level] << "]");
     //               instrument.errorId[level]= ERROR_ID_ORDER_MAP_INCONSISTENT_WITH_INSTRUMENT;
     //               instrument.retries[level] = instrument.retries[level] + 1;
     //               exit(1);//return;
     //           }
     //       }
     //       else
     //       {
     //           if (order.volumeTotal != instrument.askVolume[level]
     //               || order.orderPrice != instrument.askOrderPrice[level]
     //               || strcmp(order.orderId, instrument.askSideOrderId[level])
     //               || order.volumeOriginalTotal != instrument.askQuantity[level])
     //           {
					//cout << "OrderService: FATAL ERROR!orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
					//	<< "[" << order.volumeTotal << "] vs [" << instrument.askVolume[level] << "]"
					//	<< "[" << order.orderPrice << "] vs [" << instrument.askOrderPrice[level] << "]"
					//	<< "[" << order.orderId << "] vs [" << instrument.askSideOrderId[level] << "]"
					//	<< "[" << order.volumeOriginalTotal << "] vs [" << instrument.askQuantity[level] << "]" << endl;
     //               LOG4CPLUS_ERROR(_logger, "FATAL ERROR!orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
     //                   << "[" << order.volumeTotal << "] vs [" << instrument.askVolume[level] << "]"
     //                   << "[" << order.orderPrice << "] vs [" << instrument.askOrderPrice[level] << "]"
     //                   << "[" << order.orderId << "] vs [" << instrument.askSideOrderId[level] << "]"
     //                   << "[" << order.volumeOriginalTotal << "] vs [" << instrument.askQuantity[level] << "]");
     //               instrument.errorId[level]= ERROR_ID_ORDER_MAP_INCONSISTENT_WITH_INSTRUMENT;
     //               instrument.retries[level] = instrument.retries[level] + 1;
     //               exit(1);//return;
     //           }
     //       }
     //   }
    }

	if (order.orderStatus == DELETED || order.orderStatus == FILLED || order.orderStatus == INSERT_FAILED)
	{
		LOG4CPLUS_INFO(_logger, "Order处于已终结状态oldOrder[" << order << "]vs[" << orderResponse_ << "]已忽略");
	}
	else
	{
		// doOrderFeed是在主循环中一次循环执行一次，所以这里的所有状态更新和主循环中的sendOrder和deleteOrder是在一个线程中，
		// 不会出现并行的问题
		switch (orderResponse_.orderStatus)
		{
			// 下单失败
			// 将状态改为Ready，或者原状态即可，这里改为Ready，因为orderResponse中无oldOrderStatus属性
			// 下单价格和数量不用修改，因为原状态肯定是终结状态（否则不会下新单），这些价格和量不会被用到
			// 可能出现的问题是“收到已成-->下单-->下单失败（本状态）-->收到部成（前一笔单）”
			// 若根网下单提交成功，那下单时就已更新了instrument中属性orderId=cnum，故再收到前一笔单的中间状态（如部成）时会忽略那笔中间状态的回报
			// 若根网下单提交不成功，那orderId还是旧的，但再收到前一笔单的中间状态由于成交量已全成，故也会忽略中间状态的回报
		case INSERT_FAILED:
			LOG4CPLUS_INFO(_logger, "开始处理废单回报[" << orderResponse_ << "]……");
			order.orderStatus = INSERT_FAILED;
			strcpy(order.errorMessage, orderResponse_.errorMessage);
			switch (order.longShort)
			{
			case LONG_:
				switch (order.openClose)
				{
				case CLOSE:
					instrument.totalClosableShortPosition += order.volumeOriginalTotal;
					instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal;
					break;
				case CLOSE_TODAY:
					instrument.totalClosableShortPosition += order.volumeOriginalTotal;
					instrument.todayClosableShortPosition += order.volumeOriginalTotal;
					instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal;
					break;
				default:
					break;
				}
				break;
			case SHORT_:
				switch (order.openClose)
				{
				case CLOSE:
					instrument.totalClosableLongPosition += order.volumeOriginalTotal;
					instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal;
					break;
				case CLOSE_TODAY:
					instrument.totalClosableLongPosition += order.volumeOriginalTotal;
					instrument.todayClosableLongPosition += order.volumeOriginalTotal;
					instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal;
					break;
				default:
					break;
				}
				break;
			default:
				break;
			}
			if (isMM || isAT)
			{
				if (isLong)
				{
					instrument.bidSideStatus[level] = READY;
				}
				else
				{
					instrument.askSideStatus[level] = READY;
				}
				++instrument.retries[level];

				LOG4CPLUS_DEBUG(_logger, "newId=" << newId << ",oldId=" << oldId);
				LOG4CPLUS_INFO(_logger, "下单失败(retry=" << instrument.retries[level] << ")！已将状态回退到Ready！" << orderResponse_);
			}
			else if (isManual)
			{
				LOG4CPLUS_INFO(_logger, "手动下单失败！" << orderResponse_);
			}
			else
			{
				LOG4CPLUS_ERROR(_logger, "无法识别的下单失败！");
			}
			break;
			// 撤单失败
			// 撤单只有在中间状态（即部成或已报状态）时才会发出（虽然发出后可能单子就成了终结状态）
			// 故失败后可根据成交情况来修该orderStatus
			// 这里分正常撤废（即单子已终结再撤）与出错撤废（即某地方出错了）
		case DELETE_FAILED:
			LOG4CPLUS_INFO(_logger, "开始处理撤废回报[" << orderResponse_ << "]……");
			oldOriginalVolume = order.volumeOriginalTotal;
			oldRemainVolume = order.volumeTotal;
			originalVolume = orderResponse_.volumeOriginalTotal;
			remainVolume = orderResponse_.volumeTotal;
			strcpy(order.errorMessage, orderResponse_.errorMessage);
			// instrument中volume只主循环线程中更新，故线程安全
			// 只对成交量有递增的情况作更新
			if (oldRemainVolume > remainVolume)
			{
				LOG4CPLUS_INFO(_logger, "撤废回报成交有更新：old[" << oldRemainVolume << "]<new[" << remainVolume << "]!");
				if ((isMM || isAT) && newId == oldId)
				{
					if (isLong) instrument.bidVolume[level] = remainVolume; else instrument.askVolume[level] = remainVolume;
				}
				order.volumeTotal = remainVolume;
			}
			else
			{
				if (isMM || isAT) ++instrument.retries[level];
			}

			// 有可能oldRemainVolume成交得多，所以这里应取remainVolume与oldRemainVolume的最小值与0比较
			if (remainVolume == 0 || oldRemainVolume == 0)
			{

				// 已成
				// 已报 --> deleteOrder(pending delete) --> 已成 --> 正常撤废
				// 已报 --> deleteOrder(pending delete) --> 已成 --> 出错撤废
				// 已报 --> deleteOrder(pending delete) --> 正常撤废 --> 已成
				// 已报 --> deleteOrder(pending delete) --> 出错撤废 --> 已成
				// 故除日志不做任何处理（因为若已成若已收到，则这里可忽略，若还没收到，则下次循环doOrderFeed时会有已成回报）
				LOG4CPLUS_INFO(_logger, "单子已全成或全撤，忽略撤废回报！");
			}
			else if (remainVolume < originalVolume || oldRemainVolume < oldOriginalVolume)
			{
				// 部成
				// 已报/部成 --> deleteOrder(pending delete) --> 已成 --> 出错撤废（这时可能remainVolume < originalVolume）
				// 已报/部成 --> deleteOrder(pending delete) --> 出错撤废 --> 已成
				// 上面终结状态里没有考虑部撤与已撤；事实上这里可能会有已撤或部撤，有已撤或部撤说明在此次撤废之外还有一次撤单：
				//       1. 若这额外的撤单发生在此次撤废前，由于收到中间状态回报不改变PendingDelete而收到终结状态回报又不会继续撤，
				//          另外这里newId=oldId，故不可能；
				//       2. 若这额外的撤单发生在此次撤废后，那么可能的情形只有：
				//          撤废 --> 已报/部成 --> deleteOrder(pending delete) --> 已撤/部撤
				//          已报/部成之后的情形由已报/部成分支处理，在这里不处理，所以统一下来，我们可能会碰到的情景有：
				// 已报/部成 --> deleteOrder(pending delete) --> 部成 --> 出错撤废 --> 已报/部成
				// 已报/部成 --> deleteOrder(pending delete) --> 出错撤废 --> 部成
				// 已报/部成 --> deleteOrder(pending delete) --> 已成 --> 出错撤废（这时可能remainVolume < originalVolume）
				// 已报/部成 --> deleteOrder(pending delete) --> 出错撤废 --> 已成
				// 故我们只要根据成交量的情况更新单子的状态即可
				LOG4CPLUS_INFO(_logger, "撤废，成交状态恢复为部成！");
				order.orderStatus = PARTIAL_FILLED;
				if (newId == oldId)
				{
					if (isMM || isAT)
					{
						if (isLong) instrument.bidSideStatus[level] = PARTIAL_FILLED; else instrument.askSideStatus[level] = PARTIAL_FILLED;
					}
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "撤废回报被忽略！因为newId(" << newId << ")<oldId(" << oldId << ")！");
				}

			}
			else
			{
				// 已报
				LOG4CPLUS_INFO(_logger, "撤废，成交状态恢复为已报！");
				order.orderStatus = EXCHANGE_ORDER;
				if (newId == oldId)
				{
					if (isMM || isAT)
					{
						if (isLong) instrument.bidSideStatus[level] = EXCHANGE_ORDER; else instrument.askSideStatus[level] = EXCHANGE_ORDER;
					}
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "撤废回报被忽略！因为newId(" << newId << ")<oldId(" << oldId << ")！");
				}
			}
			break;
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
			// ***********************************************************************************************
			// 中间状态（已挂、部成）则须要先确认：
			//     1、是否为新的订单，若是则直接更新，因为新的定单不可能在最终状态前发出，故此新定单说明前定单最终状态已处理
			//     2、若否则需看新定单累计成交是否大于已有，若是则更新，若否则要更据状态确定是否忽略
		case PARTIAL_DELETED:
		case DELETED:
		case FILLED:
			if (order.orderStatus == OrderStatus::PENDING_ADD)
			{
				LOG4CPLUS_INFO(_logger, "报单数加1：原order状态=" << order.orderStatus);
				instrument.totalSendCount += 1;
				instrument.selfOrderSentVolume += order.volumeOriginalTotal;
			}
			else// if (order.orderStatus != OrderStatus::PENDING_ADD)
			{
				LOG4CPLUS_INFO(_logger, "撤单数加1：原order状态=" << order.orderStatus);
				instrument.totalCancelCount += 1;
			}
			// 已成/部撤/已撤
			status = orderResponse_.orderStatus;
			LOG4CPLUS_INFO(_logger, (status != DELETED ? (status == FILLED ? "已成" : "部撤") : "已撤") << "，回报：" << orderResponse_);
			order.orderStatus = status;
			order.volumeTotal = orderResponse_.volumeTotal;
			order.volumeTraded = orderResponse_.volumeTraded;
			order.lastTradedTime = orderResponse_.lastTradedTime;
			order.lastUpdateTime = orderResponse_.lastUpdateTime;
			strcpy(order.errorMessage, orderResponse_.errorMessage);
			if (newId == oldId)
			{
				if (isMM || isAT)
				{
					if (isLong)
					{
						instrument.bidSideStatus[level] = order.orderStatus;
						instrument.bidVolume[level] = order.volumeTotal;
						// 如果是部撤/已撤可平数量会加上撤掉的数量，如果是已成可平数量会加0
						if (order.openClose == CLOSE)
						{
							instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
						else if (order.openClose == CLOSE_TODAY)
						{
							instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.todayClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
						//instrument.bidSideOrderId[level] = order.orderId;
					}
					else
					{
						instrument.askSideStatus[level] = order.orderStatus;
						instrument.askVolume[level] = order.volumeTotal;
						// 如果是部撤/已撤可平数量会加上撤掉的数量，如果是已成可平数量会加0
						if (order.openClose == CLOSE)
						{
							instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
						else if (order.openClose == CLOSE_TODAY)
						{
							instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.todayClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
					}
				}
				else
				{
					if (isLong)
					{
						// 如果是部撤/已撤可平数量会加上撤掉的数量，如果是已成可平数量会加0
						if (order.openClose == CLOSE)
						{
							instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
						else if (order.openClose == CLOSE_TODAY)
						{
							instrument.totalClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.todayClosableShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfShortPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
					}
					else
					{
						// 如果是部撤/已撤可平数量会加上撤掉的数量，如果是已成可平数量会加0
						if (order.openClose == CLOSE)
						{
							instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
						else if (order.openClose == CLOSE_TODAY)
						{
							instrument.totalClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.todayClosableLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
							instrument.totalClosableSelfLongPosition += (order.volumeOriginalTotal - order.volumeTraded);
						}
					}
				}
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "回报被忽略！因为newId(" << newId << ")<oldId(" << oldId << ")！");
			}
			break;
			// 在处理PartialFilled与ExchangeOrder的委托回报时，若当前instrument的状态是PendingDelete，那么委托回报处理函数里只会更新成交量，
			// 委托状态仍保持PendingDelete，因为：
			// 1 若Delete成功，将有Deleted或PartialDeleted回报回来，若这Deleted与PartialDeleted回报已经回来了，
			//   那当前状态不可能是PendingDelete，因为Deleted与PartialDeleted都是终结状态，委托回报处理函数对终结状态处理是“以终结状态为准”；
			// 2 若Deleted或PartialDeleted还没回来，那显然这里不必更新状态，因为后面会处理Deleted与PartialDeleted时更新；
			//   另外，这里不更新状态（即维持PendingDelete）也不会有什么问题，主循环对此不做任何处理；
			// 3 若Delete失败，将有DeleteFailed回报回来，若这DeleteFailed回报已经回来了，那当前状态不可能是PendingDelete，
			//   因为委托回报处理函数处理DeleteFailed时会根据成交量情况恢复单子真实状态；
			// 4 若DeleteFailed还没回来，那显然这里也不必更新状态，因为后面处理DeleteFailed时恢复单子原状态；
			//   另外，这里不更新状态（即维持PendingDelete）也不会有什么问题，主循环对此不做任何处理。
			// 5 这里如果将PendingDelete改为中间状态，很可能会一直重复撤单
		case PARTIAL_FILLED:
		case EXCHANGE_ORDER:
			// 已报
			LOG4CPLUS_INFO(_logger, (orderResponse_.orderStatus == EXCHANGE_ORDER ? "已报" : "部成") << "，回报：" << orderResponse_);
			oldTradedVol = order.volumeTraded;//order.volumeOriginalTotal - order.volumeTotal;
			tradedVol = orderResponse_.volumeTraded;//orderResponse_.volumeOriginalTotal - orderResponse_.volumeTotal;
			if (tradedVol > oldTradedVol || (tradedVol == oldTradedVol && order.orderStatus < EXCHANGE_ORDER))
			{
				if (order.orderStatus == OrderStatus::PENDING_ADD)
				{
					LOG4CPLUS_INFO(_logger, "报单数加1：原order状态=" << order.orderStatus);
					instrument.totalSendCount += 1;
					instrument.selfOrderSentVolume += order.volumeOriginalTotal;
				}

				LOG4CPLUS_INFO(_logger, "置状态为" << (orderResponse_.orderStatus == EXCHANGE_ORDER ? "已报" : "部成")
					<< "，因为tradedVol(" << tradedVol << ")>=oldTradedVol(" << oldTradedVol << ")");
				// DONT UPDATE PENDING_DELETE STATUS
				status = order.orderStatus;
				if (status != PENDING_DELETE) order.orderStatus = orderResponse_.orderStatus;
				order.volumeTraded = orderResponse_.volumeTraded;
				order.volumeTotal = orderResponse_.volumeTotal;
				order.lastTradedTime = orderResponse_.lastTradedTime;
				order.lastUpdateTime = orderResponse_.lastUpdateTime;
				if (newId == oldId)
				{
					if (isMM || isAT)
					{
						if (isLong)
						{
							instrument.bidSideStatus[level] = order.orderStatus;
							instrument.bidVolume[level] = order.volumeTotal;
						}
						else
						{
							instrument.askSideStatus[level] = order.orderStatus;
							instrument.askVolume[level] = order.volumeTotal;
						}
					}
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "委托（" << (orderResponse_.orderStatus == EXCHANGE_ORDER ? "已报" : "部成")
						<< "）被忽略！因为newId(" << newId << ")<oldId(" << oldId << ")！");
				}
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "委托（" << (orderResponse_.orderStatus == EXCHANGE_ORDER ? "已报" : "部成")
					<< "）被忽略，因为tradedVol(" << tradedVol << ")<=oldTradedVol(" << oldTradedVol << ");" << orderResponse_);
			}
			break;
		default:
			LOG4CPLUS_ERROR(_logger, "无法识别的委托状态！" << orderResponse_);
			break;
		}
	}
    //if (order.platformId == ROOTNET) RootnetService::getInstance().enqueuePriceTableUpdate(order);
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
}

// 以下函数仅可在主线程调用，否则线程不安全
void OrderService::doTradeFeed(Trade& trade_)
{
    try
    {
        // 1. Sanity check
        // 2. 找到原委托，补portfolio,strategy,source等信息
        // 3. Update long/askSideTraded和totalLong/ShortPosition
        // 4. 通知RiskService更新Risk
        // 5. Persist to DB
        // 6. publish
        // 7. 调用ITradeListener注册的回调

        // 此段代码须与doOrderFeed中保持一致
        if (InstrumentManager::getInstance().isReady() == false)
        {
            // TODO SEND OUT
            LOG4CPLUS_ERROR(_logger, "成交处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
            exit(1);//return;
        }
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        Instrument& instrument = instruments[hashInstrumentId(trade_.instrumentId)];
        // 关于internalOrderId及orderId何时为空：
        // 1. 正常的委托回报，internalOrderId为空，orderId不为空，此时可以根据_orderIdToInternalOrderIdMap找到internalOrderId，进而getMapKey
        // 2. 下单失败回报，internalOrderId不为空，trade_.orderId为-1，此时可以getMapKey，且_ordersMap[key].orderId=-1，故sanity check没问题
        // 3. 撤单失败回报，internalOrderId与orderId都不为空
        // 4. 无论saveOrder在哪做，下单后在根网给orderId之前（或主循环还未processSavingOrder前）交易所回报已回来
        //    此时internalOrderId为空且orderIdToInternalOrderIdMap无此orderId
        if (trade_.internalOrderId == UNINITIALIZED_INT
                && _orderIdToInternalOrderIdMap.find(trade_.orderId) == _orderIdToInternalOrderIdMap.end())
        {
            stringstream ss;
            ss << "OrderId[bid,ask]=";
            for (int level = 0; level < MAX_LEVEL; level++) ss << "成交(" << instrument.bidSideOrderId[level] << "," << instrument.askSideOrderId[level] << "),";
            LOG4CPLUS_DEBUG(_logger, trade_ << "找不到原委托！" << ss.str() << "--->准备加入重试列表待稍后重试！");
            while (_errorTradeQueue.try_enqueue(trade_) == false);
            LOG4CPLUS_DEBUG(_logger, "成交[" << trade_ << "]目前无法处理，已加入重试列表！");
            return;
        }
        else if (trade_.internalOrderId == UNINITIALIZED_INT) 
            trade_.internalOrderId = _orderIdToInternalOrderIdMap[trade_.orderId];
        uint64_t key = getMapKey(trade_);
        // 注意_ordersMap线程安全
        // 下面判断不可能是true
        if (_ordersMap.find(key) == _ordersMap.end())
        {
            // TODO SEND OUT
            LOG4CPLUS_ERROR(_logger, "FATAL ERROR! 成交回报[" << trade_ << "]不在order map中！");
            if (trade_.platformId == FTDC || trade_.platformId == ESUNNY)
                return;
            exit(1);//return;
        }
        Order& order = _ordersMap[key];
        int level = order.level;
        bool isMM = order.sourceId == SOURCE_MMSYSTEM;
        bool isManual = order.sourceId == SOURCE_MANUAL;
        bool isAT = order.sourceId == SOURCE_AUTO_TRADING;
        trade_.portfolioId = order.portfolioId;
        trade_.openClose = order.openClose;
        trade_.strategyId = _ordersMap[key].strategyId;
        trade_.tradedBasePrice = order.basePrice + (trade_.tradedPrice - order.orderPrice) / ((double)instrument.skewCashDelta / DOUBLE_MULTIPLIER);
        trade_.delta = OptionPricingUtility::getDelta(instrument);
		strcpy(trade_.comments, order.comments);
        if (isMM || isAT)
        {
            LOG4CPLUS_INFO(_logger, "AT/自动单[" << trade_ << "]原委托找到！是" << instrument.instrumentId << "的第" << level << "层单！现开始更新持仓！");
            doPostTradeJobs(instrument, trade_, level);
        }
        else if (isManual)
        {
            LOG4CPLUS_INFO(_logger, "手动单[" << trade_ << "]的原委托已找到！是" << order);
            doPostTradeJobs(instrument, trade_);
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "成交[" << trade_ << "]非做市系统下单，忽略！");
            return;
        }
    }
    catch(std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception when processing trade. Reason:" << e.what());
    }
    catch(int e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception when processing trade. Reason:" << e);
    }
}

void OrderService::doPostTradeJobs(Instrument& instrument_, Trade& trade_, int level_)
{
    bool success = false;
    int tries = 0;
    if (trade_.longShort == LONG_)
    {
		if (level_ >= 0 && level_ < MAX_LEVEL)
		{
			instrument_.bidSideTraded[level_] += trade_.volumeTraded;
			instrument_.bidSideTradedToClear[level_] += trade_.volumeTraded;
		}
        if (trade_.openClose == OPEN)
        {
            instrument_.totalLongPosition += trade_.volumeTraded;
            instrument_.todayLongPosition += trade_.volumeTraded;

            instrument_.todayClosableLongPosition += trade_.volumeTraded;
            instrument_.totalClosableLongPosition += trade_.volumeTraded;
            instrument_.totalClosableSelfLongPosition += trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE || trade_.openClose == FORCE_CLOSE)
        {
            instrument_.totalShortPosition -= trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE_TODAY)
        {
            instrument_.todayShortPosition -= trade_.volumeTraded;
            instrument_.totalShortPosition -= trade_.volumeTraded;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "成交没有开平信息. Trade:" << toString(trade_));
        }
        while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
        {
            success = RiskService::getInstance().updatePosition(trade_.volumeTraded, 0,
                trade_.tradedPrice, 0, trade_.portfolioId, hashInstrumentId(trade_.instrumentId),
                trade_.exchangeId);
        }
    }
    else
    {
		if (level_ >= 0 && level_ < MAX_LEVEL)
		{
			instrument_.askSideTraded[level_] += trade_.volumeTraded;
			instrument_.askSideTradedToClear[level_] += trade_.volumeTraded;
		}
        if (trade_.openClose == OPEN)
        {
            instrument_.totalShortPosition += trade_.volumeTraded;
            instrument_.todayShortPosition += trade_.volumeTraded;

            instrument_.todayClosableShortPosition += trade_.volumeTraded;
            instrument_.totalClosableShortPosition += trade_.volumeTraded;
            instrument_.totalClosableSelfShortPosition += trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE || trade_.openClose == FORCE_CLOSE)
        {
            instrument_.totalLongPosition -= trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE_TODAY)
        {
            instrument_.todayLongPosition -= trade_.volumeTraded;
            instrument_.totalLongPosition -= trade_.volumeTraded;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "成交没有开平信息. Trade:" << toString(trade_));
        }
        while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
        {
            success = RiskService::getInstance().updatePosition(0, trade_.volumeTraded, 0,
                trade_.tradedPrice, trade_.portfolioId, hashInstrumentId(trade_.instrumentId),
                trade_.exchangeId);
        }
    }
    if (success)
    {
        LOG4CPLUS_INFO(_logger, "成交" << trade_ << "已enqueue，等Risk Service处理！");
    }
    else
    {
        //TODO: SEND OUT
        LOG4CPLUS_ERROR(_logger, "成交" << trade_ << "enqueue失败！");
    }
    for (size_t i = 0; i < _tradeListenerSize; ++i)
    {
        ITradeListener* pTradeListener = _pTradeListeners[i];
        if (pTradeListener)
            pTradeListener->onTrade(trade_);
    }
}

// 以下函数仅可在主线程调用，否则线程不安全
void OrderService::redoErrorOrdersAndTrades()
{
    static size_t lastTime = 0;
    size_t now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (now - lastTime >= MAX_MESSAGE_ERROR_REDO_DELAY)
    {
        try
        {
           /* LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "-----------现在开始重新处理错误委托！---------------");*/
            Order order;
            bool flag = _errorOrderQueue.try_dequeue(order);
            while (flag == true)
            {
                bool success = _orderResponseQueue.try_enqueue(order);
                if (success == false)
                {
                    // 将错误委托插回错误列表
                    // 由于在主线程执行，故这里错误列表不可能满
                    bool reInsert = false;
                    while (reInsert == false)
                    {
                        reInsert = _errorOrderQueue.try_enqueue(order);
                    }
                    LOG4CPLUS_ERROR(errorOrdersAndTradesLogger, "无法将委托" << order << "重新插入委托列表！可能队列已满，先暂停待下次处理！");
                }
                else
                {
                    LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "已将委托" << order << "重新插入委托列表！");
                }
                flag = _errorOrderQueue.try_dequeue(order);
            }
            /*LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "-----------现在开始重新处理错误成交！---------------");*/
            Trade trade;
            flag =_errorTradeQueue.try_dequeue(trade);
            while (flag == true)
            {
                bool success = _tradeQueue.try_enqueue(trade);
                if (success == false)
                {
                    // 将错误委托插回错误列表
                    // 由于在主线程执行，故这里错误列表不可能满
                    bool reInsert = false;
                    while (reInsert == false)
                    {
                        reInsert = _errorTradeQueue.try_enqueue(trade);
                    }
                    LOG4CPLUS_ERROR(errorOrdersAndTradesLogger, "无法将成交" << trade << "重新插入成交列表！可能队列已满，先暂停待下次处理！");
                }
                else
                {
                    LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "已将成交" << trade << "重新插入成交列表！");
                }
                flag =_errorTradeQueue.try_dequeue(trade);
            }
        }
        catch(...)
        {
            LOG4CPLUS_ERROR(errorOrdersAndTradesLogger, "处理错误委托成交时出错！先暂停待下次处理！");
        }
        lastTime = now;
    }
}
void OrderService::waitForShutdown()
{
    if (_orderThread.joinable()) _orderThread.join();
    while (_isUp == true) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

void OrderService::shutdown()
{
    if (_isUp == false)
    {
        LOG4CPLUS_INFO(_logger, "Order Service已关闭！");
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
    // 10秒钟等撤单回报
    std::this_thread::sleep_for(std::chrono::seconds(10));
    while (true)
    {
        Trade trade;
        bool flag = _tradeQueue.try_dequeue(trade);
        if (flag == true)
        {
            try
            {
                doTradeFeed(trade);
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "处理成交[" << trade << "]时出错！");
            }
        }
        else
        {
            break;
        }
    }
    while (true)
    {
        Order order;
        bool flag = _orderResponseQueue.try_dequeue(order);
        if (flag == true)
        {
            try
            {
                doOrderFeed(order);
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "处理委托[" << order << "]时出错！");
            }
        }
        else
        {
            break;
        }
    }
    dumpErrorOrdersAndTrades();
    _isUp = false;
}

void OrderService::dumpErrorOrdersAndTrades()
{
    LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "-----------以下错误成交仍未被处理！---------------");
    std::cerr << "-----------以下错误成交仍未被处理！---------------" << std::endl;
    while (true)
    {
        Trade trade;
        bool flag = _errorTradeQueue.try_dequeue(trade);
        if (flag == true)
        {
            stringstream ss;
            ss << trade;
            std::cerr << ss.str() << std::endl;
            LOG4CPLUS_INFO(errorOrdersAndTradesLogger, ss.str());
        }
        else
        {
            break;
        }
    }
    LOG4CPLUS_INFO(errorOrdersAndTradesLogger, "-----------以下错误委托仍未被处理！---------------");
    std::cerr << "-----------以下错误委托仍未被处理！---------------" << std::endl;
    while (true)
    {
        Order order;
        bool flag = _errorOrderQueue.try_dequeue(order);
        if (flag == true)
        {
            stringstream ss;
            ss << order;
            std::cerr << ss.str() << std::endl;
            LOG4CPLUS_INFO(errorOrdersAndTradesLogger, ss.str());
        }
        else
        {
            break;
        }
    }
}

bool OrderService::deleteAllOrders()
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
        LOG4CPLUS_INFO(_logger, "开始全撤！");
        //if (stop())
        //{
            if (InstrumentManager::getInstance().isReady())
            {
                Instrument* instruments = InstrumentManager::getInstance().getInstruments();
                for (auto it = _ordersMap.begin(); it != _ordersMap.end(); it++)
                {
                    if (it->second.sourceId != SOURCE_MANUAL) continue;
                    switch(it->second.orderStatus)
                    {
                        case EXCHANGE_ORDER:
                        case PARTIAL_FILLED:
                            break;
                        default:
                            continue;
                    }
                    int i = hashInstrumentId(it->second.instrumentId);
					auto& instrument = instruments[i];
                    IPlatformService* platformService = instrument.platformService;
                    if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM)
                    {
                        // 不返回，继续撤！
                        LOG4CPLUS_ERROR(_logger, "无法对" << instrument.instrumentId << "撤单，因为没有指定柜台！");
                    }
                    else
                    {
                        it->second.orderStatus = PENDING_DELETE;
						platformService->deleteOrder(it->second);
                        //platformService->deleteOrder(i, it->second.orderId, it->second.level, it->second.strategyId, it->second.portfolioId,
                        //    it->second.sourceId);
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
        //}
        //else
        //{
        //    LOG4CPLUS_INFO(_logger, "全部撤单失败！因为无法停止下单主循环！");
        //}
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "全部撤单失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "全部撤单失败！");
    }
    return false;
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
            _messageFuture = async(launch::async, &OrderService::doMessage, this);
            LOG4CPLUS_INFO(_logger, "下单主循环启动成功！");
            return true;
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "下单主循环启动失败！因为无法停止之前的服务！");
        }
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！");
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
        if(_messageFuture.valid()) _messageFuture.get();
        LOG4CPLUS_INFO(_logger, "下单主循环停止成功！");
        return true;
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！");
    }
    return false;
}

void OrderService::sendOrderByInstrument(Instrument & instrument_, int level_, LongShort longShort_)
{
    switch(longShort_)
    {
    case LONG_:
        {
            Order order;

			auto pStrategy = instrument_.pStrategy[level_];
			if (!pStrategy)
			{
				instrument_.errorId[level_] = ERROR_ID_NO_STRATEGY;
				return;
			}

            if (!instrument_.suggestedBidPrice[level_]) 
            {
                instrument_.errorId[level_] = ERROR_ID_INVALID_PRICE;
                return;
            }
            else if (*instrument_.suggestedBidPrice[level_] < instrument_.lowerLimit)
            {
                instrument_.bidSideTradingFlag[level_] = 0;
                return;
            }

			if (isAuction(instrument_))
			{
				order.volumeOriginalTotal = 1;
				PriceType tick = instrument_.minimumTick * instrument_.minTickMultiplier + 0.5;
				order.orderPrice = min<PriceType>(max<PriceType>(order.orderPrice, instrument_.lowerLimit), instrument_.upperLimit - tick);
			}
			else
			{
				order.volumeOriginalTotal = instrument_.lots[level_];
			}

            order.orderPrice = *instrument_.suggestedBidPrice[level_];
            order.longShort = LONG_;
				
			OpenClose oc;
			if (instrument_.exchangeId == SHFE)
			{
				if (order.volumeOriginalTotal > instrument_.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
				{
					oc = OPEN;
				}
				else if (order.volumeOriginalTotal <= instrument_.todayClosableShortPosition)
				{
					oc = CLOSE_TODAY;
				}
				else if (order.volumeOriginalTotal <= instrument_.totalClosableShortPosition - instrument_.todayClosableShortPosition)
				{
					oc = CLOSE;
				}
				else
				{
					oc = OPEN;
				}
			}
			else
			{
				oc = (order.volumeOriginalTotal <= instrument_.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
			}

			if (oc == CLOSE)
			{
				instrument_.totalClosableShortPosition -= instrument_.lots[level_];
				instrument_.totalClosableSelfShortPosition -= instrument_.lots[level_];
			}
			else if (oc == CLOSE_TODAY)
			{
				instrument_.totalClosableShortPosition -= instrument_.lots[level_];
				instrument_.todayClosableShortPosition -= instrument_.lots[level_];
				instrument_.totalClosableSelfShortPosition -= instrument_.lots[level_];
			}
			//LOG4CPLUS_DEBUG(_logger, "InstrumentId=" << instrument_.instrumentId
			//	<< ", todayLongOpen=" << instrument_.todayLongPosition
			//	<< ", todayClosableLongOpen=" << instrument_.todayClosableLongPosition
			//	<< ", todayShortOpen=" << instrument_.todayShortPosition
			//	<< ", todayClosableShortOpen=" << instrument_.todayClosableShortPosition
			//	<< ", totalLongPosition=" << instrument_.totalLongPosition
			//	<< ", totalClosableLongPosition=" << instrument_.totalClosableLongPosition
			//	<< ", totalClosableSelfLongPosition=" << instrument_.totalClosableSelfLongPosition
			//	<< ", totalShortPosition=" << instrument_.totalShortPosition
			//	<< ", totalClosableShortPosition=" << instrument_.totalClosableShortPosition
			//	<< ", totalClosableSelfShortPosition=" << instrument_.totalClosableSelfShortPosition
			//	<< ", lots=" << instrument_.lots[level_]
			//	<< ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD
			//	<< ", ocBid=" << oc);
            order.openClose = oc;
				
            order.volumeTotal = order.volumeOriginalTotal;
            order.volumeTraded = 0;
            order.orderType = LIMIT;
            order.matchCondition = GFD;
            order.orderStatus = PENDING_ADD;
            order.instrumentId = instrument_.instrumentId;
            order.level = level_;
            order.strategyId = pStrategy->getId();
            order.portfolioId = pStrategy->getPortfolioId();
            order.platformId = instrument_.platformService->getPlatformId();
            order.sourceId = SOURCE_MMSYSTEM;
			strcpy(order.comments, "MM");
            int internalOrderId = orderIdGenerator++;
            order.internalOrderId = internalOrderId;
            order.exchangeId = instrument_.exchangeId;
			
            double panicMultiplier = (double)instrument_.pExpiry->panicModeMultiplier / DOUBLE_MULTIPLIER;
			double spreadManualMultiplier = (double)instrument_.pExpiry->spreadManualMultiplier / DOUBLE_MULTIPLIER;
            switch(instrument_.isCall)
            {
                case CALL:
                    order.basePrice = instrument_.pBaseInstrument->bid1PriceOnMarket + (instrument_.baseBidSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier + instrument_.pExpiry->baseOffset) / instrument_.minTickMultiplier * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier + 0.5;
                    break;
                case PUT:
                    order.basePrice = instrument_.pBaseInstrument->ask1PriceOnMarket + (-instrument_.baseBidSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier + instrument_.pExpiry->baseOffset) / instrument_.minTickMultiplier * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier + 0.5;
                    break;
                default:
                    break;
            }
            LOG4CPLUS_DEBUG(_logger, "准备下单[" << order << "]……");
            sendOrder(order, instrument_.platformService);
            _ordersMap[getMapKey(order)] = order;
        }
        break;
    case SHORT_:
        {
            Order order;

			auto pStrategy = instrument_.pStrategy[level_];
			if (!pStrategy)
			{
				instrument_.errorId[level_] = ERROR_ID_NO_STRATEGY;
				return;
			}

            if (!instrument_.suggestedAskPrice[level_])
            {
                instrument_.errorId[level_] = ERROR_ID_INVALID_PRICE;
                return;
            }
            else if (*instrument_.suggestedAskPrice[level_] > instrument_.upperLimit)
            {
                instrument_.askSideTradingFlag[level_] = 0;
                return;
            }

			if (isAuction(instrument_))
			{
				order.volumeOriginalTotal = 1;
				PriceType tick = instrument_.minimumTick * instrument_.minTickMultiplier + 0.5;
				order.orderPrice = max<PriceType>(min<PriceType>(order.orderPrice, instrument_.upperLimit), instrument_.lowerLimit + tick);
			}
			else
			{
				order.volumeOriginalTotal = instrument_.lots[level_];
			}

            order.orderPrice = *instrument_.suggestedAskPrice[level_];
            order.longShort = SHORT_;

			OpenClose oc;
			if (instrument_.exchangeId == SHFE)
			{
				if (order.volumeOriginalTotal > instrument_.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
				{
					oc = OPEN;
				}
				else if (order.volumeOriginalTotal <= instrument_.todayClosableLongPosition)
				{
					oc = CLOSE_TODAY;
				}
				else if (order.volumeOriginalTotal <= instrument_.totalClosableLongPosition - instrument_.todayClosableLongPosition)
				{
					oc = CLOSE;
				}
				else
				{
					oc = OPEN;
				}
			}
			else
			{
				oc = (order.volumeOriginalTotal <= instrument_.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
			}

			if (oc == CLOSE)
			{
				instrument_.totalClosableLongPosition -= instrument_.lots[level_];
				instrument_.totalClosableSelfLongPosition -= instrument_.lots[level_];
			}
			else if (oc == CLOSE_TODAY)
			{
				instrument_.totalClosableLongPosition -= instrument_.lots[level_];
				instrument_.todayClosableLongPosition -= instrument_.lots[level_];
				instrument_.totalClosableSelfLongPosition -= instrument_.lots[level_];
			}
			//LOG4CPLUS_DEBUG(_logger, "InstrumentId=" << instrument_.instrumentId
			//	<< ", todayLongOpen=" << instrument_.todayLongPosition
			//	<< ", todayClosableLongOpen=" << instrument_.todayClosableLongPosition
			//	<< ", todayShortOpen=" << instrument_.todayShortPosition
			//	<< ", todayClosableShortOpen=" << instrument_.todayClosableShortPosition
			//	<< ", totalLongPosition=" << instrument_.totalLongPosition
			//	<< ", totalClosableLongPosition=" << instrument_.totalClosableLongPosition
			//	<< ", totalClosableSelfLongPosition=" << instrument_.totalClosableSelfLongPosition
			//	<< ", totalShortPosition=" << instrument_.totalShortPosition
			//	<< ", totalClosableShortPosition=" << instrument_.totalClosableShortPosition
			//	<< ", totalClosableSelfShortPosition=" << instrument_.totalClosableSelfShortPosition
			//	<< ", lots=" << instrument_.lots[level_]
			//	<< ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD
			//	<< ", ocAsk=" << oc);
            order.openClose = oc;
                
            order.volumeTotal = order.volumeOriginalTotal;
            order.volumeTraded = 0;
            order.orderType = LIMIT;
            order.matchCondition = GFD;
            order.orderStatus = PENDING_ADD;
            order.instrumentId = instrument_.instrumentId;
            order.level = level_;
            order.strategyId = pStrategy->getId();
            order.portfolioId = pStrategy->getPortfolioId();
            order.platformId = instrument_.platformService->getPlatformId();
            order.sourceId = SOURCE_MMSYSTEM;
			strcpy(order.comments, "MM");
            int internalOrderId = orderIdGenerator++;
            order.internalOrderId = internalOrderId;
            order.exchangeId = instrument_.exchangeId;

			double panicMultiplier = (double)instrument_.pExpiry->panicModeMultiplier / DOUBLE_MULTIPLIER;
			double spreadManualMultiplier = (double)instrument_.pExpiry->spreadManualMultiplier / DOUBLE_MULTIPLIER;
            switch(instrument_.isCall)
            {
            case CALL:
				order.basePrice = instrument_.pBaseInstrument->ask1PriceOnMarket + (instrument_.baseAskSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier + instrument_.pExpiry->baseOffset) / instrument_.minTickMultiplier * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier + 0.5;
                break;
            case PUT:
                order.basePrice = instrument_.pBaseInstrument->bid1PriceOnMarket + (-instrument_.baseAskSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier + instrument_.pExpiry->baseOffset) / instrument_.minTickMultiplier * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier + 0.5;
                break;
            default:
                break;
            }
            LOG4CPLUS_DEBUG(_logger, "准备下单[" << order << "]……");
            sendOrder(order, instrument_.platformService);
            _ordersMap[getMapKey(order)] = order;
        }
        break;
    default:
        break;
    }
}

void OrderService::deleteOrderByInstrument(Instrument & instrument_, int level_, LongShort longShort_)
{
    switch(longShort_)
    {
        case LONG_:
            {
                Order& order = _ordersMap[getMapKey(instrument_.bidInternalId[level_])];
                OrderStatus oldStatus = order.orderStatus;
                order.orderStatus = PENDING_DELETE;
                instrument_.bidSideStatus[level_] = order.orderStatus;
                LOG4CPLUS_DEBUG(_logger, "准备撤单[" << order << "]……");
				if (instrument_.platformService->deleteOrder(order) != Success)
				{
					order.orderStatus = oldStatus;
				}
            }
            break;
        case SHORT_:
            {
                Order& order = _ordersMap[getMapKey(instrument_.askInternalId[level_])];
                OrderStatus oldStatus = order.orderStatus;
                order.orderStatus = PENDING_DELETE;
                instrument_.askSideStatus[level_] = order.orderStatus;
                LOG4CPLUS_DEBUG(_logger, "准备撤单[" << order << "]……");
				if (instrument_.platformService->deleteOrder(order) != Success)
				{
					order.orderStatus = oldStatus;
				}
            }
            break;
        default:
            LOG4CPLUS_ERROR(_logger, "Unknown Order Direction");
            break;
    }
}

void OrderService::sendOrder(Order const& order_, IPlatformService *platformService_)
{
    int instrumentIndex_ = hashInstrumentId(order_.instrumentId);
    auto instruments = InstrumentManager::getInstance().getInstruments();
	auto& instrument = instruments[instrumentIndex_];
    int level_ = order_.level;
    switch(order_.sourceId)
    {
        case SOURCE_MMSYSTEM:
        case SOURCE_AUTO_TRADING:
            switch(order_.longShort)
            {
                case LONG_:
					instrument.bidSideStatus[level_] = order_.orderStatus;
					instrument.bidQuantity[level_] = order_.volumeOriginalTotal;
					instrument.bidVolume[level_] = order_.volumeOriginalTotal;
					instrument.bidOrderPrice[level_] = order_.orderPrice;
					instrument.bidInternalId[level_] = order_.internalOrderId;
                    strcpy(instrument.bidSideOrderId[level_], order_.orderId);
                    break;
                case SHORT_:
					instrument.askSideStatus[level_] = order_.orderStatus;
					instrument.askQuantity[level_] = order_.volumeOriginalTotal;
					instrument.askVolume[level_] = order_.volumeOriginalTotal;
					instrument.askOrderPrice[level_] = order_.orderPrice;
					instrument.askInternalId[level_] = order_.internalOrderId;
                    strcpy(instrument.askSideOrderId[level_], order_.orderId);
                    break;
                default:
                    return;
            }
            platformService_->sendOrder(order_);
            break;
        case SOURCE_MANUAL:
            platformService_->sendOrder(order_);
            break;
        default:
            break;
    }
}

bool OrderService::toMapMessage(Order const& order_, unique_ptr<MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成Order消息失败，创建的message为空");
        return false;
    }
    message_->setString("instrumentId", order_.instrumentId);
    message_->setString("orderId", order_.orderId);
    message_->setInt("orderPrice", order_.orderPrice);
    message_->setInt("volumeOriginalTotal", order_.volumeOriginalTotal);
    message_->setInt("volumeTotal", order_.volumeTotal);
    message_->setInt("volumeTraded", order_.volumeTraded);
    message_->setByte("longShort", (unsigned char)order_.longShort);
    message_->setByte("openClose", (unsigned char)order_.openClose);
    message_->setByte("orderType", (unsigned char)order_.orderType);
    message_->setByte("matchCondition", (unsigned char)order_.matchCondition);
    message_->setByte("orderStatus", (unsigned char)order_.orderStatus);
    message_->setByte("sourceId", (unsigned char)order_.sourceId);
    message_->setByte("platformId", (unsigned char)order_.platformId);
    message_->setInt("internalOrderId", order_.internalOrderId);
    message_->setInt("correlatedQuoteId", order_.correlatedQuoteId);
    message_->setInt("portfolioId", order_.portfolioId);
    message_->setString("errorMessage", order_.errorMessage);
	message_->setInt("strategyId", order_.strategyId);
	message_->setInt("level", order_.level);
	message_->setByte("exchangeId", (unsigned char)order_.exchangeId);
	message_->setLong("tradeTime", order_.lastTradedTime);
	message_->setLong("updateTime", order_.lastUpdateTime);
	message_->setString("comments", order_.comments);
    return true;
}

bool OrderService::toMapMessage(Exec const& exec_, unique_ptr<MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Exec消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", exec_.instrumentId);
	message_->setString("execId", exec_.execId);
	message_->setInt("internalExecId", exec_.internalExecId);
	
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

void OrderService::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_ORDERS:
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
        default:
            break;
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
            switch(order.orderStatus)
            {
                case PENDING_ADD:
                case PENDING_DELETE:
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                    {
                        unique_ptr<MapMessage> message(_session->createMapMessage());
                        message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
                        message->setByteProperty("Type", (unsigned char)QUERY_ALL_ORDERS);
                        message->setCMSCorrelationID(message_->getCMSMessageID());
                        message->setBoolean("IsLast", false);
                        toMapMessage(order, message);
                        _producer->send(tmpDest.get(), message.get());
                        LOG4CPLUS_INFO(_logger, "Publish All Orders[" << toString(message.get()) << "]");
                    }
                    break;
                default:
                    break;
            }
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_ORDERS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
    }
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
				LOG4CPLUS_INFO(_logger, "Publish All Execs[" << toString(message.get()) << "]");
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
            message->setInt("deleteCount", _deleteCount510050.load());
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Delete CountS[" << toString(message.get()) << "]");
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
}

void OrderService::handleSendExecRequest(MapMessage const* message_)
{
    try
    {
		Exec exec;
		exec.instrumentId = message_->getString("instrumentId");

		exec.volume = message_->getInt("volume");
		exec.execType = static_cast<ExecAction>(message_->getByte("execType"));
		exec.openClose = static_cast<OpenClose>(message_->getByte("openClose"));
		exec.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
		exec.platformId = static_cast<PlatformId>(message_->getByte("platformId"));

		exec.execStatus = PENDING_ADD;
		exec.internalExecId = orderIdGenerator++;
        sendExec(exec);
    }
    catch (CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, "CMSException when process handleSendOrderRequest: " << e.what());        
    }
}

void OrderService::handleDeleteExecRequest(MapMessage const* message_)
{
	try
	{
		uint64_t internalExecId = message_->getInt("internalExecId");
		if (_execsMap.find(internalExecId) != _execsMap.end())
		{
			Exec exec = _execsMap[internalExecId];
			exec.execStatus = PENDING_DELETE;
			sendExec(exec);
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "No exec with ID(" << internalExecId << ") in ExecMap");
		}
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process handleDeleteExecRequest: " << e.what());
	}
}

void OrderService::handleSendOrderRequest(cms::MapMessage const* message_)
{
	try
	{
		Order order;
		order.instrumentId = message_->getString("instrumentId");
		order.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
		order.orderPrice = message_->getInt("orderPrice");
		order.volumeOriginalTotal = message_->getInt("volumeOriginalTotal");
		order.volumeTotal = order.volumeOriginalTotal;
		order.volumeTraded = 0;
		order.longShort = static_cast<LongShort>(message_->getByte("longShort"));
		order.orderType = static_cast<OrderType>(message_->getByte("orderType"));
		order.matchCondition = static_cast<MatchCondition>(message_->getByte("matchCondition"));
		order.openClose = static_cast<OpenClose>(message_->getByte("openClose"));
		order.orderStatus = PENDING_ADD;
		order.sourceId = SOURCE_MANUAL;
		strcpy(order.comments, "Manual");
		order.internalOrderId = orderIdGenerator++;
		order.portfolioId = message_->getInt("portfolioId");
		sendOrder(order);
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process SendOrderRequest: " << e.what());
	}
}

void OrderService::handleDeleteOrderRequest(MapMessage const* message_)
{
    try
    {
        uint64_t internalOrderId = message_->getInt("internalOrderId");
        if (_ordersMap.find(internalOrderId) != _ordersMap.end())
        {
            Order order = _ordersMap[internalOrderId];
            order.orderStatus = PENDING_DELETE;
            sendOrder(order);
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "No order with ID(" << internalOrderId<< ") in OrderMap");
        }
    }
    catch (CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, "CMSException when process DeleteOrderRequest: " << e.what());        
    }
}

void OrderService::publishOrder(Order const& order_)
{
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_ORDER);
    toMapMessage(order_, message);
    _producer->send(_destinationS2C.get(), message.get());
    LOG4CPLUS_INFO(_logger, "Publish Order Message[" << toString(message.get()) << "]");
}

void OrderService::publishExec(Exec const& exec_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_EXEC);
	toMapMessage(exec_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Exec Message[" << toString(message.get()) << "]");
}

void OrderService::doMessage()
{
    Order order;
	Exec exec;
    while (_messageProcessFlag)
    {
        unique_ptr<Message> message(_consumer->receiveNoWait());
        if (message) onMessage(message.get());
        while (_orderToPublishQueue.try_dequeue(order))
        {
            _ordersMapCache[order.internalOrderId] = order;
            publishOrder(order);
            doDeleteCount(order);
        }
		while (_execToPublishQueue.try_dequeue(exec))
		{
			_execsMapCache[exec.internalExecId] = exec;
			publishExec(exec);
		}
        this_thread::sleep_for(10us);
    }
}

void OrderService::doDeleteCount(Order const& order_)
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (!instruments) return;
    auto const& instrument = instruments[hashInstrumentId(order_.instrumentId)];
    if (strcmp(instrument.underlyingId, "510050") == 0)
    {
        switch(order_.orderStatus)
        {
            case PARTIAL_DELETED:
            case DELETED:
                ++_deleteCount510050;
                _redisClient.incr("DeleteCount:510050");
                _redisClient.commit();
                publishDeleteCount("510050");
                break;
            default:
                break;
        }
    }
}
void OrderService::publishDeleteCount(string const& underlying_)
{
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_DELETE_COUNT);
    message->setString("underlying", "510050");
    message->setInt("deleteCount", _deleteCount510050.load());
    _producer->send(_destinationS2C.get(), message.get());
    LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(message.get()) << "]");
}

inline
bool OrderService::isAuction(Instrument const& instrument_)
{
    return instrument_.tradingStatus == InstrumentTradingStatus::OpenAuction
        ||instrument_.tradingStatus == InstrumentTradingStatus::SupervisedStop
        ||instrument_.tradingStatus == InstrumentTradingStatus::CloseAuction;
}
