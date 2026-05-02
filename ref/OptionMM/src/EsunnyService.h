#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <future>
#include <condition_variable>
#include <string>
#include <unordered_map>
#include <variant>
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "IPlatformService.h"
#include "TapTradeAPI.h"
#include "TapTradeAPIDataType.h"
#include "TapAPIError.h"

using namespace std;

struct QueryOrder : public Order
{
    // 报单编号(用于易盛撤历史挂单)
    OrderIdType orderId{};
};

struct QueryQuote : public Quote
{
    // 报单编号(用于易盛撤历史挂单)
    QuoteIdType quoteId{};
};

class EsunnyService : public ITapTradeAPINotify, public IPlatformService
{
private:
	struct Commodity
	{
		ExchangeId exchangeId;
		InstrumentType instrumentType;
		double minimumTick;
		std::string commodityNo;
		std::string commodityName;
		int instrumentMultiplier;

		TapAPICommodityInfo rawCommodityInfo;
	};

	struct Contract
	{
		Commodity* commodityInfo;
		TapAPITradeContractInfo rawContractInfo;
	};

	struct PositionInfo
	{
		std::string instrumentId = "";
		int longPosition = 0;
		int shortPosition = 0;
		int todayLongPosition = 0;
		int todayShortPosition = 0;
		int longExerciseFrozen = 0;
		int shortExerciseFrozen = 0;
		PriceType preSettlePrice{NAN};
	};

public:
	static EsunnyService& getInstance();

	//IPlatformService的实现
	virtual void start() override;
	virtual void stop() override;

	// 资源释放
	void release();

	// 权益迁移
    void pushMessage(GatewayCreateOrderRequest const& req);
    void pushMessage(GatewayCancelOrderRequest const& req);
    void pushMessage(GatewayCreateQuoteRequest const& req);
    void pushMessage(GatewayCancelQuoteRequest const& req);

	virtual PlatformId getPlatformId() override;
	// 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
	virtual std::vector<Instrument> queryInstruments() override;
	virtual bool canHandle(Instrument const& instrument_) override;
	virtual bool isLive() override { return _liveThreads > 0; }
	void queryExchangState();

	ReturnType pushMessage(Exec& exec) { return SendingOrderFailure; };

	OrderQuoteNum getOutOfControlOrdersNum();
	void deleteOutOfControlOrders();

	// 单例实现规范
	void operator=(EsunnyService const&) = delete;
	EsunnyService(EsunnyService const&) = delete;

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	EsunnyService();
	~EsunnyService();

	void pushOrder(const TapAPIOrderInfo* OrderInfo);
	void pushQuote(const TapAPIOrderInfo* OrderInfo);
	void pushTrade(const TapAPIFillInfo* TradeInfo);

	//接口初始化
	void connectTraderFront();
	bool loginTraderAccount();
	void queryAccountInformation();
	bool queryOrders();
	void queryTrades();
	void queryDeepQuotes();

private:
	//登陆返回信息
	TAPIUINT32 _sessionID = 0;

	//ESunny接口
	ITapTradeAPI* _pTraderAPI = NULL;

	//接口状态标志
	bool _isTradeConnected = false;
	bool _isTradeLoggedIn = false;
	bool _isTradeReady = false;
	bool _isCommodityQueried = false;
	bool _isPositionQueried = false;
	bool _isExchangeStateQueried = false;
	bool _isAccountQueried = false;
	bool _isContractQueried = false;
	bool _isDeepQuoteQueried = false;
	bool _activeDisconnect = false;

	// 计数
	std::atomic<unsigned int> _currentTradeRetries;
	std::atomic<unsigned int> _liveThreads;
	std::atomic<unsigned int> _requestId;
	int _orderIdGeneratorStarter = 0;
    uint64_t _orderIdGenerator = 0;

	// 委托请求处理队列
	std::atomic<bool> _runningFlags[MAX_SENDORDER_THREAD_FOR_ESUNNY];
	std::thread _threads[MAX_SENDORDER_THREAD_FOR_ESUNNY];

	// 异步查询存储变量
	std::string _accountNo;
	std::vector<Instrument> _queryInstrumentsVector;
	std::vector<Contract> _queryContractVector;
	std::unordered_map<std::string, Commodity> _queryCommodityMap;
	std::unordered_map<std::string, PositionInfo> _queryPositionsMap;
	std::vector<TradeFeed> _queryTradeVector;
	std::vector<QueryOrder> _queryOrderVector;
	std::vector<QueryQuote> _queryQuoteVector;
	std::vector<Order> _queryCloseVector;
	std::mutex _syncQueryMutex;
	std::condition_variable _queryConditionVariable;
	bool _queryFinishFlag;

	//logger
	log4cplus::Logger _logger;

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;

public:
	//辅助函数
	TapAPITradeLoginAuth getLoginAuth();
	static std::string getInnerErrorMessage(TAPIINT32 errorCode);
	static int getDateFromInfo(const TAPIDATE date);
	static uint64_t getDateTimeFromInfo(const TAPIDATETIME datetime);
	static uint64_t getDateTimeFromInfo2(const TAPIDATETIME datetime);
	OrderFeed getOrderFromOrderInfo(const TapAPIOrderInfo* OrderInfo, int& result);
	QuoteFeed getQuoteFromOrderInfo(const TapAPIOrderInfo* OrderInfo, int& result);
	TradeFeed getTradeFromTradeInfo(const TapAPIFillInfo* TradeInfo, int& result);
	bool queryContracts();
	bool isContractReady() { return _isContractQueried; }
	bool isExchangeStateReady() { return _isExchangeStateQueried; }
	std::vector<Contract> getContractVector() { return _queryContractVector; }
	std::unordered_map<std::string, Commodity> getCommodityMap() { return _queryCommodityMap; }

	InstrumentTradingStatus getTradingStatusEsunny(TAPITradingStateType status_);
	void OnRtnExchangeStateInfoEsunny(const TapAPIExchangeStateInfo& info);

private:
	ReturnType rawDeleteOrderHistory(QueryOrder& order_) noexcept;
	ReturnType rawDeleteQuoteHistory(QueryQuote& quote_) noexcept;
	QueryOrder getUnendedOrderFromOrderInfo(const TapAPIOrderInfo* OrderInfo, int& result);
	QueryQuote getUnendedQuoteFromOrderInfo(const TapAPIOrderInfo* OrderInfo, int& result);


	// 权益迁移
    ReturnType rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept;
    ReturnType rawDeleteQuote(GatewayCancelQuoteRequest const& req_) noexcept;
    ReturnType rawSendOrder(GatewayCreateOrderRequest const&req_) noexcept;
    ReturnType rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept;

public:
	//ITapTradeAPINotify的实现
	/**
	* @brief 连接成功回调通知
	* @ingroup G_T_Login
	*/
	virtual void TAP_CDECL OnConnect() override;
	/**
	* @brief	系统登录过程回调。
	* @details	此函数为Login()登录函数的回调，调用Login()成功后建立了链路连接，然后API将向服务器发送登录认证信息，
	*			登录期间的数据发送情况和登录的回馈信息传递到此回调函数中。
	* @param[in] errorCode 返回错误码,0表示成功。
	* @param[in] loginRspInfo 登陆应答信息，如果errorCode!=0，则loginRspInfo=NULL。
	* @attention	该回调返回成功，说明用户登录成功。但是不代表API准备完毕。
	* @ingroup G_T_Login
	*/
	virtual void TAP_CDECL OnRspLogin(TAPIINT32 errorCode, const TapAPITradeLoginRspInfo* loginRspInfo) override;
	/**
	* @brief	通知用户API准备就绪。
	* @details	只有用户回调收到此就绪通知时才能进行后续的各种行情数据查询操作。\n
	*			此回调函数是API能否正常工作的标志。
	* @attention 就绪后才可以进行后续正常操作
	* @ingroup G_T_Login
	*/
	virtual void TAP_CDECL OnAPIReady() override;
	/**
	* @brief	API和服务失去连接的回调
	* @details	在API使用过程中主动或者被动与服务器服务失去连接后都会触发此回调通知用户与服务器的连接已经断开。
	* @param[in] reasonCode 断开原因代码。
	* @ingroup G_T_Disconnect
	*/
	virtual void TAP_CDECL OnDisconnect(TAPIINT32 reasonCode) override;
	/**
	* @brief 通知用户密码修改结果
	* @param[in] sessionID 修改密码的会话ID,和ChangePassword返回的会话ID对应。
	* @param[in] errorCode 返回错误码，0表示成功。
	* @ingroup G_T_UserInfo
	*/
	virtual void TAP_CDECL OnRspChangePassword(TAPIUINT32 sessionID, TAPIINT32 errorCode) override;
	/**
	* @brief 设置用户预留信息反馈
	* @param[in] sessionID 设置用户预留信息的会话ID
	* @param[in] errorCode 返回错误码，0表示成功。
	* @param[in] info 指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @note 该接口暂未实现
	* @ingroup G_T_UserInfo
	*/
	virtual void TAP_CDECL OnRspSetReservedInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, const TAPISTR_50 info) override;
	/**
	* @brief	返回用户信息
	* @details	此回调接口向用户返回查询的资金账号的详细信息。用户有必要将得到的账号编号保存起来，然后在后续的函数调用中使用。
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 标示是否是最后一批数据；
	* @param[in] info 指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_AccountInfo
	*/
	virtual void TAP_CDECL OnRspQryAccount(TAPIUINT32 sessionID, TAPIUINT32 errorCode, TAPIYNFLAG isLast, const TapAPIAccountInfo* info) override;
	/**
	* @brief 返回资金账户的资金信息
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_AccountDetails
	*/
	virtual void TAP_CDECL OnRspQryFund(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIFundData* info) override;
	/**
	* @brief	用户资金变化通知
	* @details	用户的委托成交后会引起资金数据的变化，因此需要向用户实时反馈。
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_AccountDetails
	*/
	virtual void TAP_CDECL OnRtnFund(const TapAPIFundData* info) override;
	/**
	* @brief 返回系统中的交易所信息
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeSystem
	*/
	virtual void TAP_CDECL OnRspQryExchange(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIExchangeInfo* info) override;
	/**
	* @brief	返回系统中品种信息
	* @details	此回调接口用于向用户返回得到的所有品种信息。
	* @param[in] sessionID 请求的会话ID，和GetAllCommodities()函数返回对应；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_Commodity
	*/
	virtual void TAP_CDECL OnRspQryCommodity(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPICommodityInfo* info) override;
	/**
	* @brief 返回系统中合约信息
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_Contract
	*/
	virtual void TAP_CDECL OnRspQryContract(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPITradeContractInfo* info) override;
	/**
	* @brief	返回新增合约信息
	* @details	向用户推送新的合约。主要用来处理在交易时间段中服务器添加了新合约时，向用户发送这个合约的信息。
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_Contract
	*/
	virtual void TAP_CDECL OnRtnContract(const TapAPITradeContractInfo* info) override;
	/**
	* @brief 返回新委托。新下的或者其他地方下的推送过来的。
	* @details	服务器接收到客户下的委托内容后就会保存起来等待触发，同时向用户回馈一个
	*			新委托信息说明服务器正确处理了用户的请求，返回的信息中包含了全部的委托信息，
	*			同时有一个用来标示此委托的委托号。
	* @param[in] info 指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnOrder(const TapAPIOrderInfoNotice* info) override;
	/**
	* @brief	返回对报单的主动操作结果
	* @details	如下单，撤单等操作的结果。
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] info 报单的具体信息。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @note 该接口目前没有用到，所有操作结果通过OnRtnOrder返回
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRspOrderAction(TAPIUINT32 sessionID, TAPIUINT32 errorCode, const TapAPIOrderActionRsp* info) override;
	/**
	* @brief	返回查询的委托信息
	* @details	返回用户查询的委托的具体信息。
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 标示是否是最后一批数据；
	* @param[in] info 指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeInfo
	*/
	virtual void TAP_CDECL OnRspQryOrder(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIOrderInfo* info) override;
	/**
	* @brief 返回查询的委托变化流程信息
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码，当errorCode==0时，info指向返回的委托变化流程结构体，不然为NULL；
	* @param[in] isLast 标示是否是最后一批数据；
	* @param[in] info 返回的委托变化流程指针。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeInfo
	*/
	virtual void TAP_CDECL OnRspQryOrderProcess(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIOrderInfo* info) override;
	/**
	* @brief 返回查询的成交信息
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeInfo
	*/
	virtual void TAP_CDECL OnRspQryFill(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIFillInfo* info) override;
	/**
	* @brief	推送来的成交信息
	* @details	用户的委托成交后将向用户推送成交信息。
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnFill(const TapAPIFillInfo* info) override;
	/**
	* @brief 返回查询的持仓
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeInfo
	*/
	virtual void TAP_CDECL OnRspQryPosition(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIPositionInfo* info) override;
	/**
	* @brief 持仓变化推送通知
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnPosition(const TapAPIPositionInfo* info) override;
	/**
	* @brief 返回查询的平仓
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeInfo
	*/
	virtual void TAP_CDECL OnRspQryClose(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPICloseInfo* info) override;
	/**
	* @brief 平仓数据变化推送
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnClose(const TapAPICloseInfo* info) override;
	/**
	* @brief 持仓盈亏通知
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @note 如果不关注此项内容，可以设定Login时的NoticeIgnoreFlag以屏蔽。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnPositionProfit(const TapAPIPositionProfitNotice* info) override;
	/**
	* @brief 深度行情查询应答
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据；
	* @param[in] info	  指向返回的深度行情信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_DeepQuote
	*/
	virtual void TAP_CDECL OnRspQryDeepQuote(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIDeepQuoteQryRsp* info) override;
	/**
	* @brief 交易所时间状态信息查询应答
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention  不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeSystem
	*/
	virtual void TAP_CDECL OnRspQryExchangeStateInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIExchangeStateInfo* info) override;
	/**
	* @brief 交易所时间状态信息通知
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention  不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeSystem
	*/
	virtual void TAP_CDECL OnRtnExchangeStateInfo(const TapAPIExchangeStateInfoNotice* info) override;
	/**
	* @brief 询价通知
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention 不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_TradeActions
	*/
	virtual void TAP_CDECL OnRtnReqQuoteNotice(const TapAPIReqQuoteNotice* info) override;

	/**
	* @brief 上手信息查询应答
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention  不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_UpperChannelInfo
	*/
	virtual void TAP_CDECL OnRspUpperChannelInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIUpperChannelInfo* info) override;
	/**
	* @brief 客户最终费率应答
	* @details   保证金比例计算方式：手数*每手乘数*计算参数*价格\n
	*             保证金定额计算方式：手数*计算参数\n
	*             手续费绝对方式计算方式：手数*按手数计算参数+手数*每手乘数*价格*按金额计算参数
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention  不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_AccountRentInfo
	*/
	virtual void TAP_CDECL OnRspAccountRentInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIAccountRentInfo* info) override;
	/**
	* @brief 中继用户提交用户登录信息应答。
	* @param[in] sessionID 请求的会话ID；
	* @param[in] errorCode 错误码。0 表示成功。
	* @param[in] isLast 	标示是否是最后一批数据
	* @param[in] info		指向返回的信息结构体。当errorCode不为0时，info为空。
	* @attention  不要修改和删除info所指示的数据；函数调用结束，参数不再有效。
	* @ingroup G_T_UserInfo
	*/
	virtual void TAP_CDECL OnRspSubmitUserLoginInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPISubmitUserLoginRspInfo* info) override;
};
