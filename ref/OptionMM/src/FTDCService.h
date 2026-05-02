#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include "InstrumentManager.h"
#include "IPlatformService.h"
#include "ThostFtdcTraderApi.h"
#include "ThostFtdcUserApiStruct.h"

#include <atomic>
#include <mutex>
#include <regex>
#include <queue>
#include <future>
#include <thread>
#include <condition_variable>
#include <log4cplus/logger.h>
#include <log4cplus/loggingmacros.h>
#include <variant>

using namespace std;

class OrderService;

class FTDCService : public CThostFtdcTraderSpi, public IPlatformService
{
private:
	// 权益迁移
    using Request = std::variant<
        GatewayCreateQuoteRequest,
        GatewayCreateOrderRequest,
        GatewayCancelQuoteRequest,
        GatewayCancelOrderRequest
            >;
	struct PositionInfo
	{
		std::string instrumentId;
		int longPosition{0};
		int shortPosition{0};
		int todayLongPosition{0};
		int todayShortPosition{0};
		int longExerciseFrozen{0};
		int shortExerciseFrozen{0};
		PriceType preSettlePrice{NAN};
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

	// 权益迁移
    void pushMessage(GatewayCreateOrderRequest const& req);
    void pushMessage(GatewayCancelOrderRequest const& req);
    void pushMessage(GatewayCreateQuoteRequest const& req);
    void pushMessage(GatewayCancelQuoteRequest const& req);

	ReturnType pushMessage(Exec& quote);
	// 此函数不抛异常，异常由PlatformId返回
	PlatformId getPlatformId();
	// 此函数允许抛异常，异常由调用者处理
	// 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
	std::vector<Instrument> queryInstruments();
	bool canHandle(Instrument const& instrument_);
	bool isLive() { return _liveThreads > 0; }

	OrderQuoteNum getOutOfControlOrdersNum();
	void deleteOutOfControlOrders();

	// Singleton Implementation
	void operator=(FTDCService const&) = delete;
	FTDCService(FTDCService const&) = delete;

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

    const std::map<std::string, int>& getTotalCancelCount()
    {
        return _totalCancelCountMap;
    }

private:
	FTDCService();
	virtual ~FTDCService();

	void pushOrder(CThostFtdcOrderField* pOrder);
	void pushOrder(CThostFtdcInputOrderActionField* pOrder, CThostFtdcRspInfoField* pRspInf);
	void pushOrder(CThostFtdcOrderActionField* pOrder, CThostFtdcRspInfoField* pRspInf);
	void pushOrder(CThostFtdcInputOrderField* pOrder, CThostFtdcRspInfoField* pRspInf);

	void pushQuote(CThostFtdcQuoteField* pQuote);
	void pushQuote(CThostFtdcInputQuoteActionField* pQuote, CThostFtdcRspInfoField* pRspInf);
	void pushQuote(CThostFtdcQuoteActionField* pQuote, CThostFtdcRspInfoField* pRspInf);
	void pushQuote(CThostFtdcInputQuoteField* pQuote, CThostFtdcRspInfoField* pRspInf);

	void pushTrade(CThostFtdcTradeField* pTrade);

	void pushExec(CThostFtdcExecOrderField* pExecOrder);
	void pushExec(CThostFtdcInputExecOrderField* pExec, CThostFtdcRspInfoField* pRspInf);
	/*void pushExec(CThostFtdcInputExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf);
	void pushExec(CThostFtdcExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf);*/

	///接口初始化
	void connectTraderFront();
	void auth();
	void loginTraderAccount();
	void queryAccountInformation();
	//void querySettlementInformation();
	void queryTrades();
	void logoutTradeFront();
	void queryOrders();
	void queryQuotes();

private:
	// 登陆返回信息
	int _frontID = 0;
	int _sessionID = 0;

    std::map<std::string, int> _totalCancelCountMap; // key instrumentid, value: totalCancelCount

	///CTP接口
	CThostFtdcTraderApi* _pTraderAPI;

	///接口状态标志
	bool _isTradeConnected = false;
	bool _isTradeAuthenticated = false;
	bool _isTradeLoggedIn = false;
	bool _isSettlementConfirmed = false;
	bool _isAccountQueried = false;
	bool _isSettlementQueried = false;
	bool _isOrderQueried = false;
	bool _isQuoteQueried = false;
	int _orderQueryCount = 0;
	int _quoteQueryCount = 0;

	// 计数
	std::atomic<unsigned int> _currentTradeRetries;
	std::atomic<unsigned int> _liveThreads;
	std::atomic<unsigned int> _requestId;
	// 委托请求处理队列

#ifdef _USE_CTP_MINI2
	std::atomic<bool> _runningFlags;
	std::thread _threads;
#else
	std::atomic<bool> _runningFlags[MAX_SENDORDER_THREAD_FOR_FTDC];
	std::thread _threads[MAX_SENDORDER_THREAD_FOR_FTDC];
#endif

	// 异步查询存储变量
	std::vector<Instrument> _queryInstrumentsVector;
	std::map<std::string, PositionInfo> _queryPositionsMap;
	std::mutex _syncQueryMutex;
	std::condition_variable _queryConditionVariable;
	bool _queryFinishFlag;
	std::regex _underlyingAssetRegex{ "([a-zA-Z]*)([0-9]*)" };
	//logger
	log4cplus::Logger _logger;

	// 权益迁移
	int _cpuId = -1;

	// 用于标记起始计数id
	int _orderIdGeneratorStarter;
    int _ftdcOrderIdGenerator = 0;

	std::mutex _idMutex;
	struct CTPQueryKey
	{
		CTPQueryKey(const CThostFtdcInputOrderActionField& query_)
		{
			frontID = query_.FrontID;
			sessionID = query_.SessionID;
			orderRef = query_.OrderRef;
		};
		CTPQueryKey(const TThostFtdcFrontIDType frontID_, const TThostFtdcSessionIDType sessionID_, const TThostFtdcOrderRefType& orderRef_)
		{
			frontID = frontID_;
			sessionID = sessionID_;
			orderRef = orderRef_;
		};
		int frontID;
		int sessionID;
		std::string orderRef;

		bool operator==(const CTPQueryKey& other) const
		{
			return (frontID == other.frontID
				&& sessionID == other.sessionID
				&& orderRef == other.orderRef);
		}
	};
	struct CTPQueryKeyHasher
	{
		std::size_t operator()(const CTPQueryKey& k) const
		{
			return ((hash<int>()(k.frontID)
				^ (hash<int>()(k.sessionID) << 1)) >> 1)
				^ (hash<std::string>()(k.orderRef) << 1);
		}
	};
	std::unordered_map<CTPQueryKey, CThostFtdcInputOrderActionField, CTPQueryKeyHasher> _queryOrderMap;
	std::vector<CThostFtdcInputQuoteActionField> _queryQuoteVector;
	bool getUnendedOrderFromOrderInfo(const CThostFtdcOrderField* pOrder);
	bool getUnendedQuoteFromQuoteInfo(const CThostFtdcQuoteField* pQuote);

private:
	// 权益迁移
    ReturnType rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept;
    ReturnType rawDeleteQuote(GatewayCancelQuoteRequest const& req_) noexcept;
    ReturnType rawSendOrder(GatewayCreateOrderRequest const&req_) noexcept;
    ReturnType rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept;

	ReturnType rawDeleteExec(Exec& exec_) noexcept;
	ReturnType rawSendExec(Exec& exec_) noexcept;

#ifdef _USE_CTP_MINI2
	void processSendingOrders();
#else
	void processSendingOrders(int k);
#endif

	InstrumentTradingStatus getTradingStatusCTP(std::string const& market_, char status_);
	void OnRtnInstrumentStatusCtp(CThostFtdcInstrumentStatusField& pInstrumentStatus);

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;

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

	void OnRspAuthenticate(CThostFtdcRspAuthenticateField* pRspAuthenticateField, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///登录请求响应
	virtual void OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///登出请求响应
	virtual void OnRspUserLogout(CThostFtdcUserLogoutField* pUserLogout, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///错误应答
	virtual void OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///报单通知
	virtual void OnRtnOrder(CThostFtdcOrderField* pOrder) override;

	///报单录入请求响应
	virtual void OnRspOrderInsert(CThostFtdcInputOrderField* pInputOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///报单录入错误回报
	virtual void OnErrRtnOrderInsert(CThostFtdcInputOrderField* pInputOrder, CThostFtdcRspInfoField* pRspInfo) override;

	///报单操作请求响应
	virtual void OnRspOrderAction(CThostFtdcInputOrderActionField* pInputOrderAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///报单操作错误回报
	virtual void OnErrRtnOrderAction(CThostFtdcOrderActionField* pOrderAction, CThostFtdcRspInfoField* pRspInfo) override;

	///成交通知
	virtual void OnRtnTrade(CThostFtdcTradeField* pTrade) override;

	///Quote通知
	virtual void OnRtnQuote(CThostFtdcQuoteField* pQuote) override;

	///Quote录入请求响应
	virtual void OnRspQuoteInsert(CThostFtdcInputQuoteField* pInputQuote, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///Quote录入错误回报
	virtual void OnErrRtnQuoteInsert(CThostFtdcInputQuoteField* pInputQuote, CThostFtdcRspInfoField* pRspInfo) override;

	///Quote操作请求响应
	virtual void OnRspQuoteAction(CThostFtdcInputQuoteActionField* pInputQuoteAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///Quote操作错误回报
	virtual void OnErrRtnQuoteAction(CThostFtdcQuoteActionField* pQuoteAction, CThostFtdcRspInfoField* pRspInfo) override;

	virtual void OnRspQryInstrument(CThostFtdcInstrumentField* pInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	virtual void OnRspQryInvestorPosition(CThostFtdcInvestorPositionField* pPosition, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///投资者结算结果确认响应
#ifndef _USE_CTP_MINI2
	virtual void OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField* pSettlementInfoConfirm, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;
#endif
	///合约交易状态通知
	virtual void OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField* pInstrumentStatus) override;

	//请求查询账户资金响应
	void OnRspQryTradingAccount(CThostFtdcTradingAccountField* pTradingAccount, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///请求查询投资者结算结果响应
	//void OnRspQrySettlementInfo(CThostFtdcSettlementInfoField* pSettlementInfo, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	void OnRtnForQuoteRsp(CThostFtdcForQuoteRspField* pForQuoteRsp) override;

	void OnRspQryTrade(CThostFtdcTradeField* pTrade, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告录入请求响应
	void OnRspExecOrderInsert(CThostFtdcInputExecOrderField* pInputExecOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告操作请求响应
	void OnRspExecOrderAction(CThostFtdcInputExecOrderActionField* pInputExecOrderAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///执行宣告通知
	void OnRtnExecOrder(CThostFtdcExecOrderField* pExecOrder) override;

	///执行宣告录入错误回报
	void OnErrRtnExecOrderInsert(CThostFtdcInputExecOrderField* pInputExecOrder, CThostFtdcRspInfoField* pRspInfo) override;

	///执行宣告操作错误回报
	void OnErrRtnExecOrderAction(CThostFtdcExecOrderActionField* pExecOrderAction, CThostFtdcRspInfoField* pRspInfo) override;

	///请求查询报单响应
	void OnRspQryOrder(CThostFtdcOrderField* pOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

	///请求查询报价响应
	void OnRspQryQuote(CThostFtdcQuoteField* pQuote, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;
	
    ///询价录入请求响应
	void OnRspForQuoteInsert(CThostFtdcInputForQuoteField *pInputForQuote, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) 
    {    
        //OMM_LOG_INFO(_logger, "OnRspForQuoteInsert:" << pInputForQuote->InstrumentID << " ErrorId:" << pRspInfo->ErrorID << " " << pRspInfo->ErrorMsg);
    };
};
