#pragma once

#include "LockFreeQueue.h"
#include "ITradeListener.h"
#include "IOrderListener.h"
#include "IQuoteListener.h"
#include "IQuoteRequestListener.h"
#include "IPlatformService.h"
#include "MessagingService.h"
#include "datatypes.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <set>
#include <future>
#include <variant>
#include <unordered_map>
#include <unordered_set>
#include <condition_variable>
#include "InstrumentManager.h"

#ifdef _LESS_LOG
#define OMM_LOG_DEBUG(a, b)   
#define OMM_LOG_INFO(a, b)   
#else
#define OMM_LOG_DEBUG(a, b) LOG4CPLUS_DEBUG(a, b)
#define OMM_LOG_INFO(a, b) LOG4CPLUS_INFO(a, b)
#endif


class MessagingService;
struct OrderMessage;

struct QueryActiveOrdersReq
{
    Strategy* pStrategy = nullptr;
};
struct QueryActiveQuotesReq
{
    Strategy* pStrategy = nullptr;
};
struct SubscribeRfqReq
{
    char instrumentId[32]{};
    IQuoteRequestListener* pSubscriber = nullptr;
};
struct UnsubscribeRfqReq
{
    char instrumentId[32]{};
    IQuoteRequestListener* pSubscriber = nullptr;
};

// 迁移权益的修改 应用是用于统计quote延迟的
struct CreateQuoteLatencyInfo
{
    InternalOrderIdType internalId = -1;
    InstrumentIdType instrumentId{};
    std::chrono::steady_clock::time_point triggerTime;
    std::chrono::steady_clock::time_point sendTime;
    std::chrono::steady_clock::time_point gatewayResponseTime;
    std::chrono::steady_clock::time_point counterResponseTime;
    std::chrono::steady_clock::time_point exchangeResponseTime;
    char seatNo[8]{};
};

struct CancelQuoteLatencyInfo
{
    InternalOrderIdType internalId = -1;
    InstrumentIdType instrumentId{};
    std::chrono::steady_clock::time_point triggerTime;
    std::chrono::steady_clock::time_point sendTime;
    std::chrono::steady_clock::time_point gatewayResponseTime;
    std::chrono::steady_clock::time_point exchangeResponseTime;
    char seatNo[8]{};
};

// 保持和权益的一致 继承IOrderListener
class OrderService : public IOrderListener
{
    using OrderServiceMessage = std::variant<
        // send or delete order
        CreateOrderRequest,
        CancelOrderRequest,
        OrderFeed,
        OverdueFeed, 
        // send or delete quote
        CreateQuoteRequest,
        CancelQuoteRequest,
        GatewayCreateOrderResponse,
        GatewayCancelOrderResponse,
        GatewayCreateQuoteResponse,
        GatewayCancelQuoteResponse,
        QuoteFeed,
        TradeFeed,
        QueryActiveOrdersReq,
        QueryActiveQuotesReq,
        QuoteRequest,
        SubscribeRfqReq,
        UnsubscribeRfqReq,
        Exec,   // send and delete exec shared
        ExecFeed
            >;
public:
	static OrderService& getInstance();
	// 行情与交易接口的连接、登录事件处理
	void initialize();
	// 资源释放
	bool start(bool);
	bool stop();

    ///主逻辑循环
    void run();

	void shutdown();
	void deleteAllOrders();

    bool pushAbnormalInfo(const Instrument* pInstrument, string errorMessage)
    {
        AbnormalInfo abnormalMessage;
        if (pInstrument != NULL)
        {
            abnormalMessage.instrumentId = pInstrument->instrumentId;
        }
        abnormalMessage.time = getNowTimeNs();
        abnormalMessage.abnormalInfo = string("abnormal:") + errorMessage;
        InstrumentManager::getInstance().sendAbnormalInfo(abnormalMessage);
        return true; 
    }

    bool pushMessage(CreateOrderRequest const& message_)
    {
        OMM_LOG_DEBUG(_logger, "收到委托order请求：" << message_.order);
        int retries = 0;
        while (!_messageQueueStrategy.try_enqueue(message_))
        {
            if (retries++ > MAX_PUSHORDERTRADE_TRIALS)
            {
                LOG4CPLUS_ERROR(_logger, "Create order request discarded:" << message_.order);
                return false;
            }
        }
        return true;
    }

    bool pushMessage(CancelOrderRequest const& message_)
    {
        OMM_LOG_DEBUG(_logger, "收到撤销order请求, internalId：" << message_.internalId);
        int retries = 0;
        while (!_messageQueueStrategy.try_enqueue(message_))
        {
            if (retries++ > MAX_PUSHORDERTRADE_TRIALS)
            {
                LOG4CPLUS_ERROR(_logger, "Failed push delete order to queue, internalId:" << message_.internalId);
                return false;
            }
        }
        return true;
    }

    void pushMessage(OrderFeed& message_)
    {
        message_.recvTime = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "Order feed discarded:" << message_);
                break;
            }
        }

        // 只记录日志，不入库
        pushMsgForPersist(_logger, message_, "OS收到Order回报", __FILE__, __LINE__, false);
    }

    bool pushMessage(CreateQuoteRequest const& message_)
    {
        OMM_LOG_DEBUG(_logger, "收到委托Quote请求：" << message_.quote);
        int retries = 0;
        while (!_messageQueueStrategy.try_enqueue(message_))
        {
            if (retries++ > MAX_PUSHORDERTRADE_TRIALS)
            {
                LOG4CPLUS_ERROR(_logger, "Failed push send quote to queue:" << message_.quote);
                return false;
            }
        }
        return true;
    }

    bool pushMessage(CancelQuoteRequest const& message_)
    {
        OMM_LOG_DEBUG(_logger, "收到撤销Quote请求, internalId：" << message_.internalId);
        int retries = 0;
        while (!_messageQueueStrategy.try_enqueue(message_))
        {
            if (retries++ > MAX_PUSHORDERTRADE_TRIALS)
            {
                LOG4CPLUS_ERROR(_logger, "Failed push delete quote to queue, internalId:" << message_.internalId);
                return false;
            }
        }
        return true;
    }

    void pushMessage(QuoteFeed& message_)
    {
        message_.recvTime = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "Quote feed discarded:" << message_);
                break;
            }
        }

        // 只记录日志，不入库
        pushMsgForPersist(_logger, message_, "OS收到Quote回报", __FILE__, __LINE__, false);
    }
    void pushMessage(GatewayCreateQuoteResponse& message_)
    {
        message_.timeFeed = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "push GatewayCreateQuoteResponse error:" << message_);
                break;
            }
        }
        pushMsgForPersist(_logger, message_, "OS收到GatewayCreateQuoteResponse回报", __FILE__, __LINE__, false);
    }

    void pushMessage(GatewayCancelQuoteResponse& message_)
    {
        message_.timeFeed = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "push GatewayCancelQuoteResponse error:" << message_);
                break;
            }
        }
        pushMsgForPersist(_logger, message_, "OS收到GatewayCancelQuoteResponse回报", __FILE__, __LINE__, false);
    }

    void pushMessage(TradeFeed& message_)
    {
        // 不直接记录tradeFeed信息到influxdb，但是记录相应返回时间。后期记录trade信息
        message_.recvTime = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "Order feed discarded:" << message_);
                break;
            }
        }
    }

    void pushMessage(QueryActiveOrdersReq const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "QueryActiveOrdersReq discarded.");
                break;
            }
        }
    }
    void pushMessage(QueryActiveQuotesReq const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "QueryActiveQuotesReq discarded.");
                break;
            }
        }
    }
    void pushMessage(QuoteRequest const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "QuoteRequest discarded.");
                break;
            }
        }
    }

    void pushMessage(OrderServiceMessage const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "Message discarded. Index=" << message_.index());
                break;
            }
        }
    }

    // 商品新增 行权相关
    void pushMessage(ExecFeed const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "Exec feed discarded:" << message_);
                break;
            }
        }
    }

    void pushMessage(GatewayCreateOrderResponse& message_)
    {
        message_.timeFeed = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "push GatewayCreateOrderResponse error:" << message_);
                break;
            }
        }
        pushMsgForPersist(_logger, message_, "OS收到GatewayCreateOrderResponse回报", __FILE__, __LINE__, false);
    }

    void pushMessage(GatewayCancelOrderResponse& message_)
    {
        message_.timeFeed = getNowTimeNs();
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "push GatewayCancelOrderResponse error:" << message_);
                break;
            }
        }
        pushMsgForPersist(_logger, message_, "OS收到GatewayCancelOrderResponse回报", __FILE__, __LINE__, false);
    }

    template<class T>
    void pushMessage(T const& message_)
    {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_))
        {
            if (retries++ > 100)
            {
                LOG4CPLUS_ERROR(_logger, "push Message error");
                break;
            }
        }
    }

	bool pushMessage(Exec const& exec_);

    // 迁移权益修改 为对齐
    // 不用非得继承 也可以使用这个接口 保持一致
    void onOrder(Order const& order_)
    {
        int retries = 0;
        while (!_orderToPublishQueue.try_enqueue(order_))
        {
            if (++retries > 10)
            {
                LOG4CPLUS_WARN(_logger, "Order publish failed:" << order_ << "]");
                break;
            }
        }
    }

	bool registerTradeListener(ITradeListener* pTradeListener_);
	bool unregisterTradeListener(ITradeListener* pTradeListener_);
	bool registerOrderListener(IOrderListener* pOrderListener_);
	bool unregisterOrderListener(IOrderListener* pOrderListener_);
	bool registerQuoteListener(IQuoteListener* pQuoteListener_);
	bool unregisterQuoteListener(IQuoteListener* pQuoteListener_);

	// Singleton Implementation
	void operator=(OrderService const&) = delete;
	OrderService(OrderService const&) = delete;

    // 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	OrderService();
	virtual ~OrderService();
    void processMessage(CreateOrderRequest& message_);
    void processMessage(CancelOrderRequest& message_);
    void processMessage(OrderFeed& orderFeed_);
    void processMessage(OverdueFeed& orderFeed_);
    void processMessage(CreateQuoteRequest& message_);
    void processMessage(CancelQuoteRequest& message_);
    void processMessage(GatewayCreateOrderResponse& message_);
    void processMessage(GatewayCancelOrderResponse& message_);
    void processMessage(GatewayCreateQuoteResponse& message_);
    void processMessage(GatewayCancelQuoteResponse& message_);
    void processMessage(QuoteFeed& quoteFeed_);
    void processMessage(TradeFeed& tradeFeed_);
    void processMessage(QueryActiveOrdersReq const& req_);
    void processMessage(QueryActiveQuotesReq const& req_);
    void processMessage(QuoteRequest const& req_);
    void processMessage(SubscribeRfqReq const& req_);
    void processMessage(UnsubscribeRfqReq const& req_);
	void doPostTradeJobs(Instrument& instrument_, Trade& trade_, int level_ = 0);
    void processMessage(Exec& exec);
    void processMessage(ExecFeed& execResponse_);

    bool selfTradeCheck(Order & order_) const noexcept;
    bool riskControlCheck(Order& order_) const noexcept;
    void updatePriceTable(Order const& order_) noexcept;

    bool selfTradeCheck(Quote & quote_) const noexcept;
    bool riskControlCheck(Quote& quote_) const noexcept;
    void updatePriceTable(Quote const& quote_) noexcept;

    // 迁移权益针对protobuf的处理
    OrderMessage toMessage(Order const& order_);

    bool checkCanSendToExchange(Instrument* pInstrument, int level, OrderMotive orderMotive, char* errorMessage, int msgLength, bool isDelete, MatchCondition matchCondition = MatchCondition::GFD) const;
	void handleQueryAllOrdersRequest(cms::MapMessage const* message_);
	void handleQueryAllDeleteCountsRequest(cms::MapMessage const* message_);
	void handleSendOrderRequest(cms::MapMessage const* message_);
	void handleDeleteOrderRequest(cms::MapMessage const* message_);
	void onMessage(cms::Message const* message_);
	void setupMessageProcessor();
	void publishOrder(Order const& order_);
	void publishExec(Exec const& exec_);

	void doMessage();

    inline void upateLogLevel()
    {
        if (_log_level != ORDERSERVICE_LOG_LEVEL)
        {
            if (OMM_INFO_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
            }
            else if (OMM_WARN_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
            }
            else if (OMM_ERROR_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
            }
            else if (OMM_FATAL_LOG_LEVEL == ORDERSERVICE_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
            }
            else
            {
                _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
            }
            _log_level = ORDERSERVICE_LOG_LEVEL; 
        }
    }

    // 和权益的实现不同 updateInstrumentInfo这两个接口
    // void updateInstrumentInfo(Order const& order_, bool isFeed = false, TradingError errId = TradingError::NONE);
    // void updateInstrumentInfo(Quote const& quote_, bool isFeed = false, TradingError errId = TradingError::NONE);
    
    void updateInstrumentInfo(Order const& order_);
    void updateInstrumentInfo(Quote const& quote_, bool isFeed = false);
	log4cplus::Logger _logger;
    int _log_level = OMM_INFO_LOG_LEVEL;

    LockFreeMPMCQueue<OrderServiceMessage> _messageQueue{1 << 20};
    LockFreeMPMCQueue<OrderServiceMessage> _messageQueueStrategy{1 << 20};

	IPlatformService* _pExchangeService;

    std::unordered_set<uint64_t> _tradeId;
    std::unordered_set<std::string> _tradeIdString;

	std::atomic<bool> _isUp;
	std::atomic<bool> _isRunning;
	std::array<ITradeListener*, MAX_MESSAGE_LISTENER_NUM> _pTradeListeners{};
	std::array<IOrderListener*, MAX_MESSAGE_LISTENER_NUM> _pOrderListeners{};
	std::array<IQuoteListener*, MAX_MESSAGE_LISTENER_NUM> _pQuoteListeners{};
	uint32_t _tradeListenerSize{ 0 };
	uint32_t _orderListenerSize{ 0 };
    uint32_t _quoteListenerSize{ 0 };

    std::unique_ptr<std::variant<Order, Quote, Exec>[]> _orderQuoteHash;
    std::unordered_map<std::string, QuoteRequest> _quoteRequestsHash;
    std::unordered_map<std::string, std::unordered_set<IQuoteRequestListener*>> _rfqSubscriberHash;

	std::thread _orderThread;
	std::thread _doMessageThread;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	//委托通讯线程
	LockFreeMPMCQueue<Order> _orderToPublishQueue{ 1 << 20 };
	std::unordered_map<int, Order> _ordersMapCache;
	// std::future<void> _messageFuture;
	std::atomic<bool> _messageProcessFlag = false;

	bool toMapMessage(Exec const& exec_, std::unique_ptr<cms::MapMessage>& message_);
	void handleQueryAllExecsRequest(cms::MapMessage const* message_);
	void handleSendExecRequest(cms::MapMessage const* message_);
	void handleDeleteExecRequest(cms::MapMessage const* message_);

	bool isFinalStatus(OrderStatus status_);

    void handleManualDeleteQuote(MapMessage const* mapMessage_);
    void handleQueryAllManualQuotes(MapMessage const* mapMessage_);
    void handleManualSendQuote(MapMessage const* message_);
    void handleQueryAllQuoteRequestsRequest(MapMessage const* message_);
    void publishQuoteRequest(QuoteRequest const& quoteRequest_);
    void publishQuote(Quote const& quote_);
    bool toMapMessage(Quote const& quote_, std::unique_ptr<MapMessage>& message_);
    bool toMapMessage(QuoteRequest const& quoteRequest_, std::unique_ptr<MapMessage>& message_);
    void getPostQuoteRequest();

	std::unordered_map<int, Exec> _execsMap;

	LockFreeMPMCQueue<Exec> _execToPublishQueue{ 1 << 20 };
	std::unordered_map<int, Exec> _execsMapCache;

    // 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;

	//紧急撤单标志
	std::atomic<bool> _urgencyDeleteFlag = false;
	bool doDeleteAllOrders();

	std::unique_ptr<cms::Session> _quoteSession;
	std::unique_ptr<cms::Destination> _quoteDestinationS2C;
	std::unique_ptr<cms::Destination> _quoteDestinationC2S;
	std::unique_ptr<cms::MessageProducer> _quoteProducer;
	std::unique_ptr<cms::MessageConsumer> _quoteConsumer;

	// quote询价请求通讯线程
	LockFreeMPMCQueue<QuoteRequest> _quoteRequestsToPublishQueue{ MAX_QUEUE_LENGTH };
	std::unordered_map<std::string, QuoteRequest> _quoteRequestCache;

	LockFreeMPMCQueue<Quote> _quoteToPublishQueue{ MAX_QUEUE_LENGTH };
	std::unordered_map<int, Quote> _quoteCache;
    
    LockFreeMPMCQueue<std::variant<ITradeListener*, IOrderListener*, IQuoteListener*>> _registerMessageQueue{ 10000 };
    LockFreeMPMCQueue<std::variant<ITradeListener*, IOrderListener*, IQuoteListener*>> _unregisterMessageQueue{ 10000 };
    uint32_t _recentPeriodSendOrderCount = 0; // 全局本次计数周期发单（不计撤单）总量计数
    bool _speedLimitFlag = false; // 流控标识符
    void updateQuoteStatus(Quote& quote, Instrument& instrument, bool isDeleteFailed = false);

    std::map<std::string, std::set<InternalOrderIdType>> _outControlDeletedMap; // key:instrumentid

    // data进vector，获取下标
    template <class T>
    inline T* const insertDataToVecCache(T& value)
    {
        /*
         * ordervec同时存放order、quoto、exec info.
         * 因quote信息会包含两个order信息，他们同时存储在一个下标地址中，故下标以3的倍数递增。
         */
        value.internalId = _maxInternalId;
        _maxInternalId += 3;
        _orderQuoteHash[value.internalId / 3] = value;
        return &std::get<T>(_orderQuoteHash[value.internalId / 3]);
    }

    inline Order* const insertDataToVecCache(Order& value)
    {
        _orderQuoteHash[value.internalId / 3] = value;
        return &std::get<Order>(_orderQuoteHash[value.internalId / 3]);
    }

    inline Quote* const insertDataToVecCache(Quote& value)
    {
        _orderQuoteHash[value.internalId / 3] = value;
        return &std::get<Quote>(_orderQuoteHash[value.internalId / 3]);
    }

    void speedAlarmCount();
    bool isValidInternalId(const int& internalId)
    {
        return internalId >= 0 && (uint64_t)internalId < _maxInternalId;
    }

    void setOpenClose(Order& order, Instrument& instrument);
    void setOpenClose(Quote& quote_, Instrument& instrument, OpenClose& ocBid, OpenClose& ocAsk);

	/// 处理回报
    void processRegisterEvent();

    int _maxInternalId = 0;
    static constexpr int _maxInternalIdAllowed = 30000000;
};
