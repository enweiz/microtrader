#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include "InstrumentManager.h"
#include "IPlatformService.h"
#include "t2sdk_interface.h"
#include <atomic>
#include <mutex>
#include <regex>
#include <queue>
#include <future>
#include <thread>
#include <condition_variable>
#include <log4cplus/logger.h>
#include <log4cplus/loggingmacros.h>

class OrderService;

class HundsunService : public CSubCallbackInterface, public IPlatformService
{
private:
    struct PositionInfo
    {
        std::string instrumentId;
        int longPosition;
        int shortPosition;
    };
    struct AccountInfo
    {
        int accountId;
        int departmentId;
        std::string password;
        int branchId;
        std::string permitStockTypes;

        std::string toString()
        {
            std::stringstream ss;
            ss << "accountId=" << accountId << '|' << "departmentId=" << departmentId << '|'
                << "password=" << password << '|' << "branchId=" << branchId << '|' << "permitStockTypes=" << permitStockTypes;
            return ss.str();
        }
    };

public:
    static HundsunService& getInstance()
    {
        static HundsunService instance;
        return instance;
    }
    virtual ~HundsunService();

    // 行情与交易接口的连接、登录事件处理
    bool initialize();
    void start();
    void stop();

    // 资源释放
    void release();

    // 报撤单请求
    void sendSettleConfirm();
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType sendOrder(Order const& order);
    ReturnType sendQuote(Quote const& order) {return Success;}
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType deleteOrder(Order const& order);
    ReturnType deleteQuote(Quote const& quote) {return Success;}
    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId() {return HUNDSUN;}
    // 此函数允许抛异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments();
    bool canHandle(Instrument const& instrument_) {return true;};
    bool isLive() { return _liveThreads > 0; }
    void updateSelfTradeCheck(Order const& order_);

	ReturnType sendExec(Exec const& exec) { return SendingOrderFailure; };
	ReturnType deleteExec(Exec const& exec) { return DeletingOrderFailure; };

    // Singleton Implementation
    void operator=(HundsunService const& ) = delete;
    HundsunService( HundsunService const& ) = delete;

private:
    HundsunService();

    void pushOrder(IF2UnPacker* reply_);
    void pushTrade(IF2UnPacker* reply_);

    ///接口初始化
    bool operatorLogin();
    bool clientLogin();
    bool subscribeTopics();

private:
    // 登陆返回信息
    int _frontID = 0;
    int _sessionID = 0;

    ///Hundsun接口
    CConnectionInterface* _pConnection = nullptr;
    CConfigInterface* _pConfig = nullptr;
    CSubscribeInterface* _pSubscribe = nullptr;

    int _orderSubscribeIndex = -1;
    int _tradeSubscribeIndex = -1;

    char _businessName[CHAR_SMALL_SIZE] = "OptionMM";

    // 计数
    std::atomic<unsigned int> _liveThreads;
    // 委托请求处理队列
    LockFreeMPMCQueue<Order> _orderQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Quote> _quoteQueue{MAX_QUEUE_LENGTH};

    LockFreeMPMCQueue<Order> _orderSelfTradeCheckWaitQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Quote> _quoteSelfTradeCheckWaitQueue{MAX_QUEUE_LENGTH};
    using PriceTable = std::map<int, std::set<int>>; //map<价格, set<internalOrderId>>
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _bidOrderPriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _askOrderPriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _bidQuotePriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _askQuotePriceTableByInstrument;
    std::future<void> _selfTradeCheckFuture;
    std::atomic<bool> _selfTradeCheckRunningFlag;

    std::atomic<bool> _runningFlags[MAX_SENDORDER_THREAD_FOR_FTDC];
    std::thread _threads[MAX_SENDORDER_THREAD_FOR_FTDC];

    // 异步查询存储变量
    std::regex _underlyingAssetRegex{"([a-zA-Z]*)([0-9]*)"};

    //logger
    log4cplus::Logger _logger;
    std::string _loggerName = "Hundsun";
    bool _isInitialized = false;

    std::map<int, AccountInfo> _operatorAccountInfo;

private:
    ReturnType deleteFuturesOrder(Order& order_);
    ReturnType sendFuturesOrder(Order& order_);
    void processSendingOrders(int k);
    void selfTradeCheck() noexcept;
    void fillAccountInfo(IF2UnPacker* lpUnPack);

    static std::string translateExchangeId(ExchangeId exchangeId_);
    static ExchangeId translateHundsunExchangeId(std::string exchangeId_);

public:
	unsigned long  FUNCTION_CALL_MODE QueryInterface(const char *iid, IKnown **ppv)
	{
		return 0;
	}
	unsigned long  FUNCTION_CALL_MODE AddRef()
	{
		return 0;
	}
	unsigned long  FUNCTION_CALL_MODE Release()
	{
		return 0;
	}
    void FUNCTION_CALL_MODE OnReceived(CSubscribeInterface *lpSub,int subscribeIndex, const void *lpData, int nLength,LPSUBSCRIBE_RECVDATA lpRecvData) override;
    void FUNCTION_CALL_MODE OnRecvTickMsg(CSubscribeInterface *lpSub,int subscribeIndex,const char* TickMsgInfo) override;
};

std::string toString(IF2UnPacker* lpUnPack);
