#pragma once

//#include "MarketDataService.h"
//#include "FTDCService.h"
//#include "JNIManager.h"
//#include "RootnetService.h"
#include "LockFreeMPMCQueue.h"
#include "ITradeListener.h"
#include "IOrderListener.h"
#include "IQuoteListener.h"
#include "IQuoteRequestListener.h"
#include "IPlatformService.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <set>
#include <unordered_map>
#include <condition_variable>
#include <future>

class MessagingService;

class QuoteService
{
public:
    static QuoteService& getInstance();
    // 行情与交易接口的连接、登录事件处理
    void initialize();
    // 资源释放
    bool start(bool);
    bool stop();
    ///主逻辑循环
    void run();
    void shutdown();
    bool deleteAll();
    void deleteAllManualQuotes();
    void waitForShutdown();
    // 下单接口
    bool sendOrder(Order const& order_);
	bool sendQuote(Quote & quote_);
	bool deleteQuote(Quote const& quote_);
	bool pushSendQuote(Quote const& quote_);
	bool pushDeleteQuote(Quote const& quote_);
    // 由委托回报线程将回报插入到QuoteService的委托回报队列中，待后续主逻辑循环处理
    void pushOrder(Order const& order_);
    // 由Quote回报线程将回报插入到QuoteService的委托回报队列中，待后续主逻辑循环处理
    void pushQuote(Quote const& quote_);
    void pushTrade(Trade const& trade_);
    void pushQuoteRequest(QuoteRequest const& quoteRequest_);

    void updateQuoteId(Quote const& order_);
    /// 处理成交回报的原因（而不是通过委托回报来推出成交信息）是因为若通过委托回报，则成交价格需要精确计算，比较复杂，容易错
    /// 但是成交回报里的成交价就是指的是对应的成交量的成交价，无需计算，而且是准确的
    bool registerTradeListener(ITradeListener* pTradeListener_);
    bool unregisterTradeListener(ITradeListener* pTradeListener_);
    bool registerOrderListener(IOrderListener* pOrderListener_);
    bool unregisterOrderListener(IOrderListener* pOrderListener_);
    bool registerQuoteListener(IQuoteListener* pQuoteListener_);
    bool unregisterQuoteListener(IQuoteListener* pQuoteListener_);
	bool registerQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);
	bool unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);

    // Singleton Implementation
    void operator=(QuoteService const& ) = delete;
    QuoteService( QuoteService const& ) = delete;

private:
    QuoteService();
    virtual ~QuoteService();

    /// 处理回报
    void processOrderFeeds();
    void processTradeFeeds();
    void processQuoteFeeds();
    void processUpdatingQuotes();
    void processQuoteRequests();
	void processSendQuotes();
	void processDeleteQuotes();

    void doOrderFeed(Order & order_, bool isInternalFeed_ = false);
    void doTradeFeed(Trade & trade_, bool isInternalFeed_ = false);
    void doQuoteFeed(Quote & Quote_, bool isInternalFeed_ = false);
    void doQuoteRequest(QuoteRequest const& quoteRequest_);

    void runQuoting(Instrument& instrument, int level, bool quoteDeleteRequired_);
    void runResponding(Instrument& instrument, int level, bool quoteDeleteRequired_);

    void doPostTradeJobs(Instrument& instrument_, Trade& trade_, int level_ = 0);
	void getPostQuoteRequest();

    // 这里orderMap的key可以有两种选择：
    // 第一种是直接使用internalOrderId，这个方法的好处是计算简单，同时对于所有单子包括废单可以统一处理，坏处是可能会浪费许多空间，
    // 因为任何order request包括insert failed的废单也会保存在map中，另外，处理回报时需要orderIdToInternalOrderIdMap；
    // 第二种是使用orderId+platformId组合，这个方法好处是只会保存有orderId的单子，同时对于委托回报，可以根据orderId直接处理，
    // 坏处是对于废单需要特别处理（例如orderId=-2）
    // 综合考虑，为了避免对废单的特殊处理，使代码简单，容易维护，使用前者。
    int getMapKey(Order const& order_)  { return order_.internalOrderId; }
    int getMapKey(Trade const& trade_)  { return trade_.internalOrderId; }
    int getMapKey(Quote const& quote_)  { return quote_.internalQuoteId; }
    int getMapKey(int internalOrderId_) { return internalOrderId_; }

    // Helper function
    void deleteQuote(Quote & quote_, IPlatformService *platformService_);
    void sendQuoteByInstrument(Instrument & instrument, int level_);
    void deleteQuoteByInstrument(Instrument & instrument, int level_);

    bool isFinalStatus(OrderStatus status_);
    bool isAuction(Instrument const& instrument_);
    bool isConsistentWithCurrentOrder(Order const& orderResponse);
    bool isConsistentWithCurrentOrder(Trade const& trade_);

    void handleQueryAllQuoteRequestsRequest(cms::MapMessage const* message_);
    void handleManualSendQuoteRequest(cms::MapMessage const* message_);
    void handleManualDeleteQuoteRequest(cms::MapMessage const* message_);
    void handleQueryAllManualQuotesRequest(cms::MapMessage const* message_);
    bool toMapMessage(QuoteRequest const& quoteRequest_, std::unique_ptr<cms::MapMessage> &message_);
    void onMessage(cms::Message const* message_);
    void setupMessageProcessor();
    void publishQuoteRequest(QuoteRequest const& quoteRequest_);

    void doMessage();
	bool toMapMessage(Order const& order_, std::unique_ptr<cms::MapMessage> &message_);
	void publishOrder(Order const& order_);
	bool toMapMessage(Quote const& quote_, std::unique_ptr<cms::MapMessage> &message_);
	void publishQuote(Quote const& quote_);

private:

	log4cplus::Logger _logger;

    // 委托回报的Buffer Ring
    LockFreeMPMCQueue<Order> _orderResponseQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Quote> _quoteResponseQueue{MAX_QUEUE_LENGTH};
    // 成交回报的Buffer Ring
    LockFreeMPMCQueue<Trade> _tradeQueue{MAX_QUEUE_LENGTH};
    // 回应询价的Buffer Ring
    LockFreeMPMCQueue<QuoteRequest> _quoteRequestQueue{MAX_QUEUE_LENGTH};
    // 报单
    LockFreeMPMCQueue<Order> _orderIdsToUpdate{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Quote> _quoteIdsToUpdate{MAX_QUEUE_LENGTH};
	// 策略发单的Buffer Ring
	LockFreeMPMCQueue<Quote> _sendQuoteQueue{ MAX_QUEUE_LENGTH };
	LockFreeMPMCQueue<Quote> _deleteQuoteQueue{ MAX_QUEUE_LENGTH };

    std::unordered_map<std::string_view, int> _bidOrderIdToInternalOrderIdMap;
    std::unordered_map<std::string_view, int> _askOrderIdToInternalOrderIdMap;
    std::unordered_map<std::string_view, int> _quoteIdToInternalQuoteIdMap;

    IPlatformService* _pExchangeService;
    uint64_t _todayTradeId;

    std::atomic<bool> _isUp;
    std::atomic<bool> _isRunning;
    std::atomic<bool> _isRequestingOrders;
    std::map<PlatformId, IPlatformService*> _platformServices;
    std::array<ITradeListener*, MAX_MESSAGE_LISTENER_NUM> _pTradeListeners{};
    std::array<IOrderListener*, MAX_MESSAGE_LISTENER_NUM> _pOrderListeners{};
    std::array<IQuoteListener*, MAX_MESSAGE_LISTENER_NUM> _pQuoteListeners{};
    std::array<IQuoteRequestListener*, MAX_MESSAGE_LISTENER_NUM> _pQuoteRequestListeners{};
    std::atomic<size_t> _tradeListenerSize{0};
    std::atomic<size_t> _orderListenerSize{0};
    std::atomic<size_t> _quoteListenerSize{0};
    std::atomic<size_t> _quoteRequestListenerSize{0};
    // ordersMap用于
    // * 记录下单时的信息
    // * 插入下单队列，实现多线程下单
    // * 记录每笔委托单的状态
    // * 仅在主循环线程使用，故线程安全
    std::unordered_map<int, Order> _bidOrdersMap;
    std::unordered_map<int, Order> _askOrdersMap;
    std::unordered_map<int, Quote> _quotesMap;
    std::unordered_map<int, Order> _ordersMapCache;
	std::unordered_map<std::string, int> _quoteRequestMap;
    // 更新只在下单和doOrderFeed中做，读取只在下单时做，这两个都是在主循环线程，故线程安全
    std::thread _quoteThread;

    std::vector<Order> _danglingOrders;
    std::vector<Trade> _danglingTrades;

    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;

    //询价请求通讯线程
    LockFreeMPMCQueue<QuoteRequest> _quoteRequestsToPublishQueue{MAX_QUEUE_LENGTH};
    std::vector<QuoteRequest> _quoteRequestsCache;
    std::future<void> _messageFuture;
    std::atomic<bool> _messageProcessFlag = false;

	//紧急撤单标志
	std::atomic<bool> _urgencyDeleteFlag = false;
	bool doDeleteAllManualQuotes();
};

