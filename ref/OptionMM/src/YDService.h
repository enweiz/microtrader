#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include "IPlatformService.h"
#include <configuru.hpp>
#include <atomic>
#include <mutex>
#include <regex>
#include <queue>
#include <future>
#include <thread>
#include <condition_variable>
#include <variant>
#include <log4cplus/logger.h>
#include <log4cplus/loggingmacros.h>
#include "ydApi.h"

class YDService : public YDListener, public IPlatformService
//class YDService : public YDExtendedListener, public IPlatformService
{
    struct PositionInfo
    {
        int longPosition = 0;
        int todayLongPosition = 0;
        int shortPosition = 0;
        int todayShortPosition = 0;
    };
public:
    static YDService& getInstance();

    // 行情与交易接口的连接、登录事件处理
    void start() override;
    void stop() override;

    // 资源释放
    void release();

    // 权益迁移
    void pushMessage(GatewayCreateOrderRequest const& req);
    void pushMessage(GatewayCancelOrderRequest const& req);
    void pushMessage(GatewayCreateQuoteRequest const& req);
    void pushMessage(GatewayCancelQuoteRequest const& req);

    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId() override;
    // 此函数允许抛异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments() override;
    bool canHandle(Instrument const& instrument_) override;
    bool isLive() override
    {
        return _running;
    }

    // Singleton Implementation
    void operator=(YDService const& ) = delete;
    YDService( YDService const& ) = delete;

	const std::unordered_map<std::string, PositionInfo>& getPosition() {
	    return _queryPositionsMap;
    }

    InstrumentTradingStatus getTradingStatus(const Instrument& instrument, ExchangeId exchangeId = EXCHANGE_UNINITIALIZED) override;

    // 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

protected:
    YDService();
    virtual ~YDService();

   // 权益迁移
   ReturnType rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept;
   ReturnType rawDeleteQuote(GatewayCancelQuoteRequest const& req_) noexcept;
   ReturnType rawSendOrder(GatewayCreateOrderRequest const&req_) noexcept;
   ReturnType rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept;

    // for delete order and quote
    struct BidAskOrderInfo
    {
        YDSysOrderID bidOrderSysId = -1;
        YDSysOrderID askOrderSysId = -1;
        const YDInstrument *pInstrument = NULL;
    };
    std::unordered_map<YDSysOrderID, const YDInstrument *> _queryOrderMap; // key:yd OrderSysID, value:yd pInstrument
    //int _leftOrderNum = 0;
    std::unordered_map<YDSysOrderID, BidAskOrderInfo> _queryQuoteMap; // key:yd QuoteSysID, value:yd order status info
    //int _leftQuoteNum = 0;

    int _cancelOrderNum = 0;
    int _cancelQuoteNum = 0;

    log4cplus::Logger _logger;
    YDApi* _pTraderAPI = NULL;
    std::mutex _syncQueryMutex;
    std::condition_variable _queryConditionVariable;
    bool _initFlag;
    std::atomic<bool> _running;
    int _orderRefOffset;
    const YDInstrument* _pInstruments[MAX_INSTRUMENT_NUM];
    std::unordered_map<int, PositionInfo> _todayTradedPosition;
    std::unordered_map<int, PositionInfo> _prePosition;
    std::unordered_map<std::string, PositionInfo> _queryPositionsMap;
    std::unordered_map<int, int> _sysIdToInternalIdHash;

	void notifyReadyForLogin(bool hasLoginFailed) override;
	void notifyLogin(int errorNo, int maxOrderRef, bool isMonitor) override;
	void notifyFinishInit(void) override;
	void notifyOrder(const YDOrder *pOrder,const YDInstrument *pInstrument,const YDAccount *pAccount) override;
	void notifyTrade(const YDTrade *pTrade,const YDInstrument *pInstrument,const YDAccount *pAccount) override;
	void notifyFailedOrder(const YDInputOrder *pFailedOrder,const YDInstrument *pInstrument,const YDAccount *pAccount) override;
	void notifyFailedCancelOrder(const YDFailedCancelOrder *pFailedCancelOrder,const YDExchange *pExchange,const YDAccount *pAccount) override;
	void notifyQuote(const YDQuote *pQuote,const YDInstrument *pInstrument,const YDAccount *pAccount) override;
	void notifyFailedQuote(const YDInputQuote *pFailedQuote,const YDInstrument *pInstrument,const YDAccount *pAccount) override;
	void notifyFailedCancelQuote(const YDFailedCancelQuote *pFailedCancelQuote,const YDExchange *pExchange,const YDAccount *pAccount) override;
	void notifyRequestForQuote(const YDRequestForQuote *pRequestForQuote,const YDInstrument *pInstrument) override;
	void notifyCaughtUp(void) override;
    void notifyTradingSegment(const YDExchange* pExchange, int segementTime) override;

    OrderQuoteNum getOutOfControlOrdersNum();
    void deleteOutOfControlOrders();

    int _currentSegmentTime = 0;

private:
    ExchangeId getExchangeId(const char* exchangeId);
    std::string getInnerErrorMessage(int errorCode);
    int getSeatIndex(const Instrument& instrument);

    int _orderIdGenerator = 0;
    int _orderIdGeneratorStarter = 0;
    int _seatIndex = 0;

    // 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
