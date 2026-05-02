#pragma once

//#include "MarketDataService.h"
//#include "FTDCService.h"
//#include "JNIManager.h"
//#include "RootnetService.h"
#include "LockFreeMPMCQueue.h"
#include "ITradeListener.h"
#include "IOrderListener.h"
#include "IPlatformService.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <set>
#include <future>
#include <unordered_map>
#include <condition_variable>
#include <cpp_redis/cpp_redis>

class MessagingService;

// 1. 关于ORC中 spd -> price的计算逻辑
//    1.1. th.bid/th.ask
//         计算公式为BlackScholes(Base Price + bobid/boask, model vol + v.o.bid/v.o.ask)
//         其中 Base Price = Underlying 理论价(中间价) + baseoffset
//              model vol 为 wingmodel计算出的volatility
//    1.2. th.q.bid/th.q.ask
//         计算公式为BlackScholes(Base Price + boqbid/boqask, model vol + oqvbid/oqvask)
//         其中 Base Price = Underlying 理论价(中间价) + baseoffset
//              model vol 为 wingmodel计算出的volatility
//    1.3. Theoretical Quote Suggestor会取th.q与th中spread宽的那组报价
//         即 若 th.q.ask - th.q.bid >= th.ask - th.bid 则选 th.q.bid/th.q.ask，否则选th.bid/th.ask
//    1.4. 最终报单价取决于suggestor stack上的次序，但若只有Theoretical Quote Suggestor，那么很有可能按以下方式决定：
//             （假设th.bid/th.ask 的spread更宽）
//              bid = th.bid + delta * (BasePrice + b)
//              ask = th.ask + delta * (BasePrice + s)
//              其中b/s为 Underlying 的理论价与其市场bid/ask的距离
// 2. 关于OptionMarketMakerSystem中 spd -> price的计算逻辑
//    2.1. 基本按照ORC的计算逻辑，但舍去步骤1.2（故1.3中Theoretical Quote Suggestor将直接取为th.bid/th.ask
class OrderService
{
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
    void waitForShutdown();
    // 下单接口
    bool sendOrder(Order const& order_);
    // 由委托回报线程将回报插入到OrderService的委托回报队列中，待后续主逻辑循环处理
    void pushOrder(Order const& order_);
    // SendOrder时即将Order存入orderMap中，同时更新Instrument中的状态
    // 关于何时save order这里有两个选择：sendOrder函数中（主线程）与下单线程中，这里放到sendOrder中，
    // 因为Instrument中的状态必须在sendOrder中更新（否则可能导致重复下单），若在下单线程中更新，则可能instrument中的状态已更新但
    // orderMap还没有相关的order
    void updateOrderId(Order const& order_);
    // 由下单线程调用（主要给根网这样的下单时不知道orderId的柜台），负责给orderMap中的order_.internalOrderId对应的order的orderId赋值
    // 考虑到线程安全，下单此函数仅将order_插入队列，由主线程负责update
    void updateOrder(Order const& order_);
    /// 处理成交回报的原因（而不是通过委托回报来推出成交信息）是因为若通过委托回报，则成交价格需要精确计算，比较复杂，容易错
    /// 但是成交回报里的成交价就是指的是对应的成交量的成交价，无需计算，而且是准确的
    void pushTrade(Trade const& trade_);
    bool registerTradeListener(ITradeListener* pTradeListener_);
    bool unregisterTradeListener(ITradeListener* pTradeListener_);
    bool registerOrderListener(IOrderListener* pOrderListener_);
    bool unregisterOrderListener(IOrderListener* pOrderListener_);

	bool sendExec(Exec const& exec_);
	void pushExec(Exec const& exec_);

    // Singleton Implementation
    void operator=(OrderService const& ) = delete;
    OrderService( OrderService const& ) = delete;

private:
    OrderService();
    virtual ~OrderService();

    /// 处理回报
    void processOrderFeeds();
    void processExecFeeds();
    virtual void doOrderFeed(Order& order_);
    virtual void doExecFeed(Exec& exec_);
    void processOrderRequests();
    void processUpdatingOrders();
	void processExecRequests();
    void processTradeFeeds();
    virtual void doTradeFeed(Trade& trade_);
    void doPostTradeJobs(Instrument& instrument_, Trade& trade_, int level_ = 0);
    void redoErrorOrdersAndTrades();
    void dumpErrorOrdersAndTrades();
    void setLatestBestPrice(std::set<int> const& internalOrderIds_, Order const& order_, Instrument& instrument_);

    // 这里orderMap的key可以有两种选择：
    // 第一种是直接使用internalOrderId，这个方法的好处是计算简单，同时对于所有单子包括废单可以统一处理，坏处是可能会浪费许多空间，
    // 因为任何order request包括insert failed的废单也会保存在map中，另外，处理回报时需要orderIdToInternalOrderIdMap；
    // 第二种是使用orderId+platformId组合，这个方法好处是只会保存有orderId的单子，同时对于委托回报，可以根据orderId直接处理，
    // 坏处是对于废单需要特别处理（例如orderId=-2）
    // 综合考虑，为了避免对废单的特殊处理，使代码简单，容易维护，使用前者。
    int getMapKey(Order const& order_)  { return order_.internalOrderId; }
    int getMapKey(Trade const& trade_)  { return trade_.internalOrderId; }
    int getMapKey(Exec const& exec_)  { return exec_.internalExecId; }
    int getMapKey(int internalOrderId_) { return internalOrderId_; }

    //helper function
    inline void deleteOrderByInstrument(Instrument & instrument, int level_, LongShort longShort_);
    inline void sendOrderByInstrument(Instrument & instrument, int level_, LongShort longShort_);
    inline void sendOrder(Order const& order_, IPlatformService *platformService_);
    inline void deleteQuote(Order & order_, IPlatformService *platformService_);

    bool toMapMessage(Order const& order_, std::unique_ptr<cms::MapMessage> &message_);
    bool toMapMessage(Exec const& exec_, std::unique_ptr<cms::MapMessage> &message_);
    void handleQueryAllOrdersRequest(cms::MapMessage const* message_);
    void handleQueryAllDeleteCountsRequest(cms::MapMessage const* message_);
    void handleSendOrderRequest(cms::MapMessage const* message_);
    void handleDeleteOrderRequest(cms::MapMessage const* message_);
    void handleQueryAllExecsRequest(cms::MapMessage const* message_);
	void handleSendExecRequest(cms::MapMessage const* message_);
	void handleDeleteExecRequest(cms::MapMessage const* message_);

    void onMessage(cms::Message const* message_);
    void setupMessageProcessor();
    void publishOrder(Order const& order_);
    void publishExec(Exec const& exec_);

    void doMessage();
    void doDeleteCount(Order const& order_);
    void publishDeleteCount(std::string const& underlying_);

    bool isAuction(Instrument const& instrument_);

    void runBidQuoting(Instrument& instrument, int level);
    void runAskQuoting(Instrument& instrument, int level);
    void runQuoting(Instrument& instrument, int level);

    enum class SimpleOrderStatus
    {
        PendingAdd,
        PendingDelete,
        ExchangeOrder,
        Terminated,
        Bad,
    };
    static constexpr SimpleOrderStatus translateOrderStatus(OrderStatus orderStatus_)
    {
        switch(orderStatus_)
        {
            case PENDING_ADD:
                return SimpleOrderStatus::PendingAdd;
            case PENDING_DELETE:
                return SimpleOrderStatus::PendingDelete;
            case EXCHANGE_ORDER:
            case PARTIAL_FILLED:
                return SimpleOrderStatus::ExchangeOrder;
            case FILLED:
            case DELETED:
            case PARTIAL_DELETED:
            case READY:
            case INSERT_FAILED:
                return SimpleOrderStatus::Terminated;
            case DELETE_FAILED:
            case ERROR_STATUS:
            case STATUS_UNINITIALIZED:
                return SimpleOrderStatus::Bad;
        }
        return SimpleOrderStatus::Bad;
    }
    static constexpr unsigned int quoteStatusSwitch(SimpleOrderStatus bidStatus_, SimpleOrderStatus askStatus_)
    {
        return (static_cast<unsigned>(bidStatus_) << 16) + static_cast<unsigned>(askStatus_);
    }

    log4cplus::Logger _logger;
    log4cplus::Logger _testingLogger;
    unsigned int _testingSnapshotCount = 0;

    // 委托回报的Buffer Ring
    LockFreeMPMCQueue<Order> _orderResponseQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Order> _errorOrderQueue{MAX_QUEUE_LENGTH};
    // 成交回报的Buffer Ring
    LockFreeMPMCQueue<Trade> _tradeQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Trade> _errorTradeQueue{MAX_QUEUE_LENGTH};
    // 报单
    LockFreeMPMCQueue<Order> _orderIdsToUpdate{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Order> _orderRequests{MAX_QUEUE_LENGTH};
	//行权
	LockFreeMPMCQueue<Exec> _execRequests{ MAX_QUEUE_LENGTH };
	LockFreeMPMCQueue<Exec> _execResponseQueue{ MAX_QUEUE_LENGTH };

    IPlatformService* _pExchangeService;
    MessagingService* _pMessagingService;
    uint64_t _todayTradeId;

    std::atomic<bool> _isUp;
    std::atomic<bool> _isRunning;
    std::atomic<bool> _isRequestingOrders;
    std::map<PlatformId, IPlatformService*> _platformServices;
    std::array<ITradeListener*, MAX_MESSAGE_LISTENER_NUM> _pTradeListeners{};
    std::array<IOrderListener*, MAX_MESSAGE_LISTENER_NUM> _pOrderListeners{};
    std::atomic<size_t> _tradeListenerSize{0};
    std::atomic<size_t> _orderListenerSize{0};
    // ordersMap用于
    // * 记录下单时的信息
    // * 插入下单队列，实现多线程下单
    // * 记录每笔委托单的状态
    // * 仅在主循环线程使用，故线程安全
    std::unordered_map<int, Order> _ordersMap;
    std::unordered_map<std::string_view, int> _orderIdToInternalOrderIdMap;
    // 更新只在下单和doOrderFeed中做，读取只在下单时做，这两个都是在主循环线程，故线程安全
    std::set<int>* _internalOrderIdsOfInstruments;
    std::thread _orderThread;

	std::unordered_map<int, Exec> _execsMap;

    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;

    //委托通讯线程
    LockFreeMPMCQueue<Order> _orderToPublishQueue{1 << 20};
    LockFreeMPMCQueue<Exec> _execToPublishQueue{1 << 20};
    std::unordered_map<int, Order> _ordersMapCache;
    std::unordered_map<int, Exec> _execsMapCache;
    std::future<void> _messageFuture;
    std::atomic<bool> _messageProcessFlag = false;

    std::atomic<int> _deleteCount510050 = 0;

    cpp_redis::client _redisClient;

	//紧急撤单标志
	std::atomic<bool> _urgencyDeleteFlag = false;
	bool doDeleteAllOrders();
};

