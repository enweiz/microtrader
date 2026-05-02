#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include "IPlatformService.h"
#include "DstarTradeApi.h"
#include <configuru.hpp>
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
#include <ctime>
#include <iomanip>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <string.h>

using namespace std;

class DstarService : public IDstarTradeSpi, public IPlatformService
{
    using OrderQuote = std::variant<Order, Quote>;
    enum RequestType
    {
        NEWORDER,
        NEWQUOTE,
        CANCELORDER,
        CANCELQUOTE,
    };
    struct RequestInfo
    {
        RequestType type;
        int internalId;
    };

	struct PositionInfo
	{
		std::string instrumentId;
		int longPosition;
		int shortPosition;
		int todayLongPosition;
		int todayShortPosition;
		int longExerciseFrozen;
		int shortExerciseFrozen;
		PriceType preSettlePrice{NAN};
	};
public:
    static DstarService& getInstance();

    // 行情与交易接口的连接、登录事件处理
    void start() override;
    void stop() override;

    // 资源释放
    void release();

    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId() override;
    // 此函数允许抛异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments() override;
    bool canHandle(Instrument const& instrument_) override;
    bool isLive() override { return _runningFlag; }

    // Singleton Implementation
    void operator=(DstarService const& ) = delete;
    DstarService( DstarService const& ) = delete;

	const std::unordered_map<std::string, PositionInfo>& getPosition() {
	    return _queryPositionsMap;
    }

    int getExchangeInstrumentIndex(std::string instrumentId) override;
	OrderQuoteNum getOutOfControlOrdersNum();

    // 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

protected:
    DstarService();
    virtual ~DstarService();
protected:
    // 登陆返回信息
    DstarApiAuthCodeType _authCode;
    DstarApiAccountIndexType _accountIndex;
    //DstarApiSeatNoType
    ///CTP接口
    IDstarTradeApi* _pTraderAPI = nullptr;

    ///接口状态标志
    bool _apiReady;
    bool _udpReady;
    configuru::Config _expDate;
    // 计数
    std::atomic<unsigned int> _currentTradeRetries;
    DstarApiClientReqId _clientReqId;
    DstarApiClientReqId _newOrderClReqId;
    DstarApiClientReqId _cancelOrderClReqId;
    DstarApiClientReqId _newQuoteclReqId;
    DstarApiClientReqId _cancelQuoteclReqId;
    DstarApiClientReqId _lastNewOrderClReqId;
    DstarApiClientReqId _lastCancelOrderClReqId;
    DstarApiClientReqId _lastNewQuoteclReqId;
    DstarApiClientReqId _lastCancelQuoteclReqId;
    // 委托请求处理队列
    int _orderSocket;
    sockaddr_in _orderAddr;
    char _sendBuf[1024];
    DstarApiHead *_head;
    char* _body;

    std::atomic<bool> _runningFlag;
    std::thread _thread;

    AccountField _accountField;
    unsigned long long _lastSerialId = 0;

    // 异步查询存储变量
    std::vector<Instrument> _queryInstrumentsVector;
    std::unordered_map<std::string,  PositionInfo> _queryPositionsMap;
    std::unordered_map<std::string, DstarApiContractIndexType> _contractIndexMap;
    std::unordered_map<DstarApiClientReqId, RequestInfo> _requestInfoMap;
    std::mutex _syncQueryMutex;
    std::condition_variable _queryConditionVariable;
    bool _queryFinishFlag;

    LockFreeMPMCQueue<OrderQuote> _deleteOrderQuoteQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<OrderQuote> _newOrderQuoteQueue{MAX_QUEUE_LENGTH};

    //logger
    log4cplus::Logger _logger;
    //int _size;
    std::vector<DstarApiOrderField> _queryOrderVector;
    std::vector<DstarApiOfferField> _queryQuoteVector;

private:
    bool _activeDisconnect = false;
	int _orderIdGeneratorStarter = 0;
    uint64_t _orderIdGenerator = 0;
    int _seatIndex = 0;

    // 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
    
protected:
    //UDP发送接口
    int Send();
    int getExpDate(const char* instrumentId_, InstrumentType type_);


	// 权益迁移
    void pushMessage(GatewayCreateOrderRequest const& req);
    void pushMessage(GatewayCancelOrderRequest const& req);
    void pushMessage(GatewayCreateQuoteRequest const& req);
    void pushMessage(GatewayCancelQuoteRequest const& req);

	ReturnType pushMessage(Exec& exec) { return SendingOrderFailure; };
    void deleteOutOfControlOrders();

    void processSendingOrders();

    void processOrderQuote(Order & order_);
    void processOrderQuote(Quote & quote_);
    void processLostReqId(DstarApiClientReqId reqId_);

// 以下TraderSPI定义重载
public:

    ///客户端与接口通信连接断开
    virtual void OnFrontDisconnected();

    ///错误应答
    virtual void OnRspError(DstarApiErrorCodeType nErrorCode);

    ///登录请求响应,错误码为0说明用户登录成功。
    virtual void OnRspUserLogin(const DstarApiRspLoginField *pRspUserLogin);
    
    ///提交信息响应
    virtual void OnRspSubmitInfo(const DstarApiRspSubmitInfoField *pRspSubmitInfo);
    
    ///合约信息响应
    virtual void OnRspContract(const DstarApiContractField *pContract);

    ///席位信息响应
    virtual void OnRspSeat(const DstarApiSeatField* pSeat);
    
    ///资金快照响应
    virtual void OnRspFund(const DstarApiFundField *pFund);

    ///昨持仓快照响应
    virtual void OnRspPrePosition(const DstarApiPrePositionField *pPrePosition);
    
    ///实时持仓快照响应
    virtual void OnRspPosition(const DstarApiPositionField *pPosition);

    ///委托响应
    virtual void OnRspOrder(const DstarApiOrderField *pOrder);
    
    ///报价响应
    virtual void OnRspOffer(const DstarApiOfferField *pOffer);
    
    ///成交响应
    virtual void OnRspMatch(const DstarApiMatchField *pMatch);

    ///出入金响应
    virtual void OnRspCashInOut(const DstarApiCashInOutField *pCashInOut);
    
    ///API准备就绪,用户只有收到此就绪通知时才能进行后续的操作
    ///@param nSerialId 数据快照对应的流号,如果依据快照数据计算,使用该流号之后的数据
    virtual void OnApiReady(const DstarApiSerialIdType nSerialId);
    
    ///UDP认证请求响应,错误码为0说明认证成功。
    virtual void OnRspUdpAuth(const DstarApiRspUdpAuthField *pRspUdpAuth);
    
    ///报单应答
    virtual void OnRspOrderInsert(const DstarApiRspOrderInsertField *pOrderInsert);
    
    ///报价应答
    virtual void OnRspOfferInsert(const DstarApiRspOfferInsertField *pOfferInsert);
    
    ///撤单应答
    virtual void OnRspOrderDelete(const DstarApiRspOrderDeleteField *pOrderDelete);
    
    ///最新请求号应答
    virtual void OnRspLastReqId(const DstaApiRspLastReqIdField *pLastReqId);
    
    ///委托通知 (撤单失败时返回委托通知,委托状态不变,包含撤单失败的错误码)
    virtual void OnRtnOrder(const DstarApiOrderField *pOrder);

    ///成交通知
    virtual void OnRtnMatch(const DstarApiMatchField *pMatch);
    
    ///出入金通知
    virtual void OnRtnCashInOut(const DstarApiCashInOutField *pCashInOut);
    
    ///报价通知 (撤单失败时返回报价通知,报价状态不变,包含撤单失败的错误码)
    virtual void OnRtnOffer(const DstarApiOfferField *pOffer);
    
    ///询价通知
    virtual void OnRtnEnquiry(const DstarApiEnquiryField *pEnquiry);

    ///市场状态信息响应
    virtual void OnRspTrdExchangeState(const DstarApiTrdExchangeStateField *pTrdExchangeState);

    ///市场状态通知
    virtual void OnRtnTrdExchangeState(const DstarApiTrdExchangeStateField *pTrdExchangeState);

    ///席位信息通知
    virtual void OnRtnSeat(const DstarApiSeatField* pSeat);

    // 密码修改应答
    virtual void OnRspPwdMod(const DstarApiRspPwdModField *pRspPwdModField);

    // 密码修改通知（收到此通知后API会主动断开连接）
    virtual void OnRtnPwdMod(const DstarApiPwdModField *pPwdModField);

    ///保证金参数响应
    virtual void OnRspTrdFeeParam(const DstarApiTrdFeeParamField* pFeeParam)
    {
    }

    //保证金参数响应
    virtual void OnRspTrdMarParam(const DstarApiTrdMarParamField* pMarParam)
    {
    }

    ///浮盈通知
    virtual void OnRtnPosiProfit(const DstarApiPosiProfitField *pPosiProfit)
    {
    }

private:

	// 权益迁移
    ReturnType rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept;
    ReturnType rawDeleteQuote(GatewayCancelQuoteRequest const& req_) noexcept;
    ReturnType rawSendOrder(GatewayCreateOrderRequest const&req_) noexcept;
    ReturnType rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept;

    ExchangeId getExchangeId(const DstarApiExchangeType& exchangeId);
    InstrumentTradingStatus getTradingStatus(char market_, char status_);
    void OnRtnInstrumentStatus(const DstarApiTrdExchangeStateField& pInstrumentStatus);
    
    string getInnerErrorMessage(DstarApiErrorCodeType errorCode);
    int getDateFromInfo(const DstarApiDateType date);

    int getSeatIndex(const Instrument& instrument);
};

