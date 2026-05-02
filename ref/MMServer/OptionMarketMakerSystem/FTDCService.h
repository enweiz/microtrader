#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include "InstrumentManager.h"
#include "IPlatformService.h"
#include "ThostFtdcTraderApi.h"
#include "ThostFtdcUserApiStruct.h"
#include "RiskControlModule.h"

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

class FTDCService : public CThostFtdcTraderSpi, public IPlatformService
{
private:
    struct PositionInfo
    {
        std::string instrumentId;
        int longPosition;
        int shortPosition;
        int todayLongPosition;
        int todayShortPosition;
        int longExerciseFrozen;
        int shortExerciseFrozen;
        int preSettlePrice;
    };

public:
    static FTDCService& getInstance();

    // 行情与交易接口的连接、登录事件处理
    void start();
    void stop();

    // 资源释放
    void release();

    // 报撤单请求
    void sendSettleConfirm();
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType sendOrder(Order const& order);
    ReturnType sendQuote(Quote const& quote);
    ReturnType sendExec(Exec const& exec);
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType deleteOrder(Order const& order);
    ReturnType deleteQuote(Quote const& quote);
    ReturnType deleteExec(Exec const& exec);
    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId();
    // 此函数允许抛异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments();
    bool canHandle(Instrument const& instrument_);
    bool isLive() { return _liveThreads > 0; }

    // Singleton Implementation
    void operator=(FTDCService const& ) = delete;
    FTDCService( FTDCService const& ) = delete;

private:
    FTDCService();
    virtual ~FTDCService();

    void pushOrder(CThostFtdcOrderField *pOrder);
    void pushOrder(CThostFtdcInputOrderActionField *pOrder, CThostFtdcRspInfoField *pRspInf);
    void pushOrder(CThostFtdcOrderActionField *pOrder, CThostFtdcRspInfoField *pRspInf);
    void pushOrder(CThostFtdcInputOrderField *pOrder, CThostFtdcRspInfoField *pRspInf);

    void pushQuote(CThostFtdcQuoteField *pQuote);
    void pushQuote(CThostFtdcInputQuoteActionField *pQuote, CThostFtdcRspInfoField *pRspInf);
    void pushQuote(CThostFtdcQuoteActionField *pQuote, CThostFtdcRspInfoField *pRspInf);
    void pushQuote(CThostFtdcInputQuoteField *pQuote, CThostFtdcRspInfoField *pRspInf);

    void pushTrade(CThostFtdcTradeField *pTrade);

	void pushExec(CThostFtdcExecOrderField *pExecOrder);
	void pushExec(CThostFtdcInputExecOrderField *pExec, CThostFtdcRspInfoField *pRspInf);
	/*void pushExec(CThostFtdcInputExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf);
	void pushExec(CThostFtdcExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf);*/

    ///接口初始化
    void connectTraderFront();
    void auth();
    void loginTraderAccount();
    void queryAccountInformation();
    void querySettlementInformation();
    void queryTrades();
    void logoutTradeFront();

private:
    // 登陆返回信息
    int _frontID = 0;
    int _sessionID = 0;

    ///CTP接口
    CThostFtdcTraderApi* _pTraderAPI;

    ///接口状态标志
    bool _isTradeConnected = false;
    bool _isTradeAuthenticated = false;
    bool _isTradeLoggedIn = false;
    bool _isSettlementConfirmed = false;
    bool _isAccountQueried = false;
    bool _isSettlementQueried = false;

    // 计数
    std::atomic<unsigned int> _currentTradeRetries;
    std::atomic<unsigned int> _liveThreads;
    std::atomic<unsigned int> _requestId;
    // 委托请求处理队列

    std::atomic<bool> _runningFlags[MAX_SENDORDER_THREAD_FOR_FTDC];
    std::thread _threads[MAX_SENDORDER_THREAD_FOR_FTDC];

    // 异步查询存储变量
    std::vector<Instrument> _queryInstrumentsVector;
    std::map<std::string,  PositionInfo> _queryPositionsMap;
    std::mutex _syncQueryMutex;
    std::condition_variable _queryConditionVariable;
    bool _queryFinishFlag;
    std::regex _underlyingAssetRegex{"([a-zA-Z]*)([0-9]*)"};

    //logger
    log4cplus::Logger _logger;
    
    RiskControlModule _riskControlModule;

private:
    // 为保证偶尔的出错不影响后续撤单，此函数不抛异常，异常由ReturnType返回
    ReturnType rawDeleteOrder(Order & order_) noexcept;
    ReturnType rawDeleteQuote(Quote & quote_) noexcept;
    ReturnType rawDeleteExec(Exec & exec_) noexcept;
    ReturnType rawSendOrder(Order & order_) noexcept;
    ReturnType rawSendQuote(Quote & quote_) noexcept;
    ReturnType rawSendExec(Exec & exec_) noexcept;

    void processSendingOrders(int k);

    void processOrderQuoteExec(Order & order_);
    void processOrderQuoteExec(Quote & quote_);
	void processOrderQuoteExec(Exec & exec_);

	InstrumentTradingStatus getTradingStatusCTP(std::string const& market_, char status_);
	void OnRtnInstrumentStatusCtp(CThostFtdcInstrumentStatusField &pInstrumentStatus);
// 以下TraderSPI定义重载
public:
    ///当客户端与交易后台建立起通信连接时（还未登录前），该方法被调用。
    virtual void OnFrontConnected() override;

    ///当客户端与交易后台通信连接断开时，该方法被调用。当发生这个情况后，API会自动重新连接，客户端可不做处理。
    ///@param nReason 错误原因
    ///        0x1001 网络读失败
    ///        0x1002 网络写失败
    ///        0x2001 接收心跳超时
    ///        0x2002 发送心跳失败
    ///        0x2003 收到错误报文
    virtual void OnFrontDisconnected(int nReason) override;

    ///心跳超时警告。当长时间未收到报文时，该方法被调用。
    ///@param nTimeLapse 距离上次接收报文的时间
    virtual void OnHeartBeatWarning(int nTimeLapse) override;

    void OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///登录请求响应
    virtual void OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///登出请求响应
    virtual void OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///错误应答
    virtual void OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///报单通知
    virtual void OnRtnOrder(CThostFtdcOrderField *pOrder) override;

    ///报单录入请求响应
    virtual void OnRspOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///报单录入错误回报
    virtual void OnErrRtnOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo) override;
    
    ///报单操作请求响应
    virtual void OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///报单操作错误回报
    virtual void OnErrRtnOrderAction(CThostFtdcOrderActionField *pOrderAction, CThostFtdcRspInfoField *pRspInfo) override;

    ///成交通知
    virtual void OnRtnTrade(CThostFtdcTradeField *pTrade) override;
    
    ///Quote通知
    virtual void OnRtnQuote(CThostFtdcQuoteField *pQuote) override;

    ///Quote录入请求响应
    virtual void OnRspQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///Quote录入错误回报
    virtual void OnErrRtnQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo) override;
    
    ///Quote操作请求响应
    virtual void OnRspQuoteAction(CThostFtdcInputQuoteActionField *pInputQuoteAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///Quote操作错误回报
    virtual void OnErrRtnQuoteAction(CThostFtdcQuoteActionField *pQuoteAction, CThostFtdcRspInfoField *pRspInfo) override;

    virtual void OnRspQryInstrument(CThostFtdcInstrumentField *pInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    virtual void OnRspQryInvestorPosition(CThostFtdcInvestorPositionField *pPosition, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///投资者结算结果确认响应
    virtual void OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///合约交易状态通知
    virtual void OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField *pInstrumentStatus) override;

    //请求查询账户资金响应
    void OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    ///请求查询投资者结算结果响应
    void OnRspQrySettlementInfo(CThostFtdcSettlementInfoField *pSettlementInfo, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

    void OnRtnForQuoteRsp(CThostFtdcForQuoteRspField *pForQuoteRsp) override;

    void OnRspQryTrade(CThostFtdcTradeField *pTrade, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告录入请求响应
	void OnRspExecOrderInsert(CThostFtdcInputExecOrderField *pInputExecOrder, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告操作请求响应
	void OnRspExecOrderAction(CThostFtdcInputExecOrderActionField *pInputExecOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告通知
	void OnRtnExecOrder(CThostFtdcExecOrderField *pExecOrder) override;

	///执行宣告录入错误回报
	void OnErrRtnExecOrderInsert(CThostFtdcInputExecOrderField *pInputExecOrder, CThostFtdcRspInfoField *pRspInfo) override;

	///执行宣告操作错误回报
	void OnErrRtnExecOrderAction(CThostFtdcExecOrderActionField *pExecOrderAction, CThostFtdcRspInfoField *pRspInfo) override;
};

