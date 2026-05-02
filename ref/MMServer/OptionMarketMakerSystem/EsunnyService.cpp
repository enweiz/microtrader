#include "EsunnyService.h"
#include "InstrumentManager.h"
#include "OrderService.h"
#include "QuoteService.h"
#include "RiskControllerManager.h"
#include "MarketDataService.h"
#include "TradingTimeManager.h"
#include "ClientService.h"
//#include <unistd.h>

EsunnyService& EsunnyService::getInstance()
{
	static EsunnyService instance;
	return instance;
}

EsunnyService::EsunnyService()
	: _liveThreads(0)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("EsunnyService"));

	TapAPIApplicationInfo appInfo;
	STRCPY(appInfo.AuthCode, ESUNNY_APIAUTHCODE);
	STRCPY(appInfo.KeyOperationLogPath, ESUNNY_KEY_OPERATION_LOG_PATH);
	TAPIINT32 createResult = TAPIERROR_SUCCEED;
	_pTraderAPI = CreateTapTradeAPI(&appInfo, createResult);
	if (_pTraderAPI)
	{
		LOG4CPLUS_INFO(_logger, "易盛服务交易接口已创建,版本信息: " << GetTapTradeAPIVersion());
		SetTapTradeAPIDataPath(ESUNNY_LOG_PATH);
		SetTapTradeAPILogLevel(APILOGLEVEL_DEBUG);//此处可根据需要修改日志记录等级
		auto iErr = _pTraderAPI->SetHostAddress(ESUNNY_SERVER_IP, ESUNNY_SERVER_PORT);
		if (iErr)
		{
			cout << "易盛服务 SetHostAddress Error!: errorCode:" << iErr << "errorMessage:" << getInnerErrorMessage(iErr) << endl;
			LOG4CPLUS_ERROR(_logger, "易盛服务 SetHostAddress Error!: errorCode:" << iErr << "errorMessage:" << getInnerErrorMessage(iErr));
		}
		_pTraderAPI->SetAPINotify(this);
	}
	else
	{
		cout << "创建易盛服务交易接口时出错: ErrorCode=" << createResult << ", ErrorMessage=" << getInnerErrorMessage(createResult) << endl;
		LOG4CPLUS_ERROR(_logger, "创建易盛服务交易接口时出错: ErrorCode=" << createResult << ", ErrorMessage=" << getInnerErrorMessage(createResult));
	}

	//internalId初始值
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	_orderIdGeneratorStarter = (ptm->tm_hour * 60 + ptm->tm_min) % 214;
	orderIdGenerator = _orderIdGeneratorStarter * 10000000;
}

EsunnyService::~EsunnyService()
{
	LOG4CPLUS_INFO(_logger, "易盛服务将退出……");
	stop();
	release();
}

void EsunnyService::start()
{
	try
	{
		//connectTraderFront();
		if (!loginTraderAccount())
		{
			LOG4CPLUS_ERROR(_logger, "易盛服务启动失败.");
			cout << "易盛服务启动失败." << endl;
			return;
		}
		queryAccountInformation();
		//queryOrders();
		//queryTrades();
		//queryDeepQuotes();
		for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_ESUNNY; j++)
		{
			_runningFlags[j] = true;
			_threads[j] = thread(&EsunnyService::processSendingOrders, this, j);
		}
		InstrumentManager::getInstance().registerTradingPlatform(this);
		LOG4CPLUS_INFO(_logger, "易盛服务启动成功.");
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Start Exception: " << e.what());
	}
	catch (const char *e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Start Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Start Exception: ...");
	}
}

void EsunnyService::connectTraderFront()
{
	//这个函数运行与预期不符，实际上只是白等了30s
	//unique_lock<mutex> lck(_syncQueryMutex);
	//if (!_queryConditionVariable.wait_for(lck, chrono::seconds(30), [this] {return _isTradeConnected; }))
	//{
	//	LOG4CPLUS_ERROR(_logger, "连接交易前置失败, 请求超时.");
	//}
	//else
	//{
	//	LOG4CPLUS_ERROR(_logger, "连接交易前置成功.");
	//}
}

bool EsunnyService::loginTraderAccount()
{
	int currentRetries = 0;
	auto loginAuth = getLoginAuth();
	while(currentRetries++ < MAX_LOGGING_RETRIES)
	{
		auto loginResult = _pTraderAPI->Login(&loginAuth);
		if (loginResult)
		{
			cout << "登录易盛服务交易接口时出错: ErrorCode=" << loginResult << ", ErrorMessage=" << getInnerErrorMessage(loginResult) << endl;
			LOG4CPLUS_ERROR(_logger, "登录易盛服务交易接口时出错: ErrorCode=" << loginResult << ", ErrorMessage=" << getInnerErrorMessage(loginResult));
			continue;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "易盛交易端口登录请求已发送。");
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isTradeLoggedIn; }))
			{
				LOG4CPLUS_ERROR(_logger, "易盛交易端口登录请求失败, 请求超时.");
				continue;
			}
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isTradeReady; }))
			{
				LOG4CPLUS_ERROR(_logger, "易盛交易端口未就绪, 请求超时.");
				continue;
			}
			else
			{
				_liveThreads++;
				LOG4CPLUS_INFO(_logger, "易盛交易端口登录成功。");
				return true;
			}
		}
	}
	return false;
}

void EsunnyService::queryAccountInformation()
{
	_isAccountQueried = false;
	TapAPIFundReq qryReq;
	STRCPY(qryReq.AccountNo, ESUNNY_USERNAME);
	auto qryAccountResult = _pTraderAPI->QryFund(&++_sessionID, &qryReq);
	if (qryAccountResult)
	{
		LOG4CPLUS_ERROR(_logger, "下载账户信息失败,易盛交易接口请求账户信息信息出错: ErrorCode=" << qryAccountResult << ", ErrorMessage=" << getInnerErrorMessage(qryAccountResult));
		return;
	}
	else
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isAccountQueried; }))
		{
			LOG4CPLUS_ERROR(_logger, "下载账户信息失败, 请求账户信息超时.");
			return;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "下载账户信息成功.");
		}
	}
}

void EsunnyService::queryOrders()
{
	_queryFinishFlag = false;
	_queryOrderVector.clear();
	TapAPIOrderQryReq qryReq;
	qryReq.OrderQryType = TAPI_ORDER_QRY_TYPE_ALL;//或者只返回未结束的委托TAPI_ORDER_QRY_TYPE_UNENDED 
	auto qryOrderResult = _pTraderAPI->QryOrder(&++_sessionID, &qryReq);
	if (qryOrderResult)
	{
		LOG4CPLUS_ERROR(_logger, "下载委托失败,易盛交易接口请求委托信息出错: ErrorCode=" << qryOrderResult << ", ErrorMessage=" << getInnerErrorMessage(qryOrderResult));
		return;
	}
	else
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
		{
			LOG4CPLUS_ERROR(_logger, "下载委托失败, 请求委托信息超时.");
			return;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "下载委托信息成功.");
		}
	}
}

void EsunnyService::queryTrades()
{
	_queryFinishFlag = false;
	_queryTradeVector.clear();
	TapAPIFillQryReq qryReq2;
	qryReq2.StreamID = 0;//streamID流水号是啥
	auto qryTradeResult = _pTraderAPI->QryFill(&++_sessionID, &qryReq2);
	if (qryTradeResult)
	{
		LOG4CPLUS_ERROR(_logger, "下载交易失败,易盛交易接口请求交易信息出错: ErrorCode=" << qryTradeResult << ", ErrorMessage=" << getInnerErrorMessage(qryTradeResult));
		return;
	}
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
		{
			LOG4CPLUS_ERROR(_logger, "下载交易失败, 请求交易信息超时.");
			return;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "下载交易信息成功.");
		}
	}
}

void EsunnyService::queryDeepQuotes()
{
	_isDeepQuoteQueried = false;
	for (auto& contractInfo : _queryContractVector)
	{
		_queryFinishFlag = false;
		TapAPIContract qryReq;
		auto& commodity = contractInfo.commodityInfo->rawCommodityInfo;
		auto& contract = contractInfo.rawContractInfo;
		STRCPY(qryReq.Commodity.ExchangeNo, commodity.ExchangeNo);
		qryReq.Commodity.CommodityType = commodity.CommodityType;
		STRCPY(qryReq.Commodity.CommodityNo, commodity.CommodityNo);
		STRCPY(qryReq.ContractNo1, contract.ContractNo1);
		STRCPY(qryReq.StrikePrice1, contract.StrikePrice1);
		qryReq.CallOrPutFlag1 = contract.CallOrPutFlag1;
		STRCPY(qryReq.ContractNo2, contract.ContractNo2);
		STRCPY(qryReq.StrikePrice2, contract.StrikePrice2);
		qryReq.CallOrPutFlag2 = contract.CallOrPutFlag2;
		auto qryDeepQuoteResult = _pTraderAPI->QryDeepQuote(&++_sessionID, &qryReq);
		if (qryDeepQuoteResult)
		{
			LOG4CPLUS_ERROR(_logger, "下载深度行情失败,请求出错: ErrorCode=" << qryDeepQuoteResult << ", ErrorMessage=" << getInnerErrorMessage(qryDeepQuoteResult));
			return;
		}
		{
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
			{
				LOG4CPLUS_ERROR(_logger, "下载深度行情失败, 请求超时.");
				return;
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "下载深度行情成功.");
			}
		}
	}
}

void EsunnyService::stop()
{
	try
	{
		for (int i = 0; i < MAX_SENDORDER_THREAD_FOR_ESUNNY; ++i)
		{
			_runningFlags[i] = false;
			if (_threads[i].joinable()) _threads[i].join();
		}
		InstrumentManager::getInstance().unregisterTradingPlatform(this);
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Stop Exception: " << e.what());
	}
	catch (const char *e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Stop Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny Stop Exception: ...");
	}
}

void EsunnyService::release()
{
	if (_isTradeConnected)
	{
		_activeDisconnect = true;
		_pTraderAPI->Disconnect();
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return !_isTradeConnected; }))
		{
			LOG4CPLUS_ERROR(_logger, "易盛交易登出请求失败, 请求超时.");
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "登出成功.");
		}
	}
	if (_pTraderAPI)
	{
		FreeTapTradeAPI(_pTraderAPI);
	}
}

PlatformId EsunnyService::getPlatformId()
{
	return ESUNNY;
}

// 此函数由OrderService主逻辑循环调用
ReturnType EsunnyService::sendOrder(Order const& order_)
{
	if (!_riskControlModule.enqueue(order_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}
	LOG4CPLUS_INFO(_logger, "SendOrder插入自成交检查队列成功：" << order_);
	return Success;
}

ReturnType EsunnyService::deleteOrder(Order const& order_)
{
	if (!_riskControlModule.enqueue(order_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}
	LOG4CPLUS_INFO(_logger, "DeleteOrder插入撤单队列成功：" << order_);
	return Success;
}

bool EsunnyService::canHandle(Instrument const& instrument_)
{
	if (instrument_.exchangeId == CZCE) return true;
	return false;
}

ReturnType EsunnyService::sendQuote(Quote const& quote_)
{
	if (!_riskControlModule.enqueue(quote_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}

	LOG4CPLUS_INFO(_logger, "SendQuote插入自成交检查队列成功：" << quote_);
	return Success;
}

ReturnType EsunnyService::deleteQuote(Quote const& quote_)
{
	if (!_riskControlModule.enqueue(quote_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}
	LOG4CPLUS_INFO(_logger, "DeleteQuote插入撤单队列成功：" << quote_);
	return Success;
}

bool EsunnyService::queryContracts()
{
	_isContractQueried = false;
	if (!_isTradeReady)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败,易盛交易接口还未就绪");
		return false;
	}

	{
		_isCommodityQueried = false;
		_queryCommodityMap.clear();
		auto qryCommodityResult = _pTraderAPI->QryCommodity(&++_sessionID);
		if (qryCommodityResult)
		{
			LOG4CPLUS_ERROR(_logger, "下载合约失败,易盛交易接口请求品种信息出错: ErrorCode=" << qryCommodityResult << ", ErrorMessage=" << getInnerErrorMessage(qryCommodityResult));
			return false;
		}
		{
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isCommodityQueried; }))
			{
				LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求品种信息超时.");
				return false;
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "下载合约过程中请求品种信息成功.");
			}
		}
	}

	{
		_queryInstrumentsVector.clear();
		_queryContractVector.clear();
		for (auto& commodityKeyInfoPair : _queryCommodityMap)
		{
			_queryFinishFlag = false;
			auto& commodityInfo = commodityKeyInfoPair.second.rawCommodityInfo;
			TapAPICommodity qryReq;
			STRCPY(qryReq.ExchangeNo, commodityInfo.ExchangeNo);
			qryReq.CommodityType = commodityInfo.CommodityType;
			STRCPY(qryReq.CommodityNo, commodityInfo.CommodityNo);
			auto qryContractResult = _pTraderAPI->QryContract(&++_sessionID, &qryReq);
			if (qryContractResult)
			{
				LOG4CPLUS_ERROR(_logger, "下载合约失败,易盛交易接口请求合约信息出错: ErrorCode=" << qryContractResult << ", ErrorMessage=" << getInnerErrorMessage(qryContractResult));
				return false;
			}
			{
				unique_lock<mutex> lck(_syncQueryMutex);
				if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
				{
					LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求合约信息超时.");
					return false;
				}
			}
		}
		LOG4CPLUS_INFO(_logger, "下载合约过程中请求合约信息成功.");
	}
	_isContractQueried = true;
	return true;
}

void EsunnyService::queryExchangState()
{
	_isExchangeStateQueried = false;
	TapAPIExchangeStateInfoQryReq qryReq;
	auto qryExchangeStateResult = _pTraderAPI->QryExchangeStateInfo(&++_sessionID, &qryReq);
	if (qryExchangeStateResult)
	{
		LOG4CPLUS_ERROR(_logger, "下载交易所时间状态信息失败,请求出错: ErrorCode=" << qryExchangeStateResult << ", ErrorMessage=" << getInnerErrorMessage(qryExchangeStateResult));
		return;
	}
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isExchangeStateQueried; }))
		{
			LOG4CPLUS_ERROR(_logger, "下载交易所时间状态信息失败, 请求超时.");
			return;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "下载交易所时间状态信息成功.");
		}
	}
}

// 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
vector<Instrument> EsunnyService::queryInstruments()
{
	//默认的空vector
	vector<Instrument> result;
	try
	{
		if (!queryContracts())
		{
			return result;
		}

		//在2019.1.19的实际测试中，请求持仓信息时会报出请求过于频繁的提示，故在此处加上等待语句
		//this_thread::sleep_for(3s);
		{
			_isPositionQueried = false;
			_queryPositionsMap.clear();
			TapAPIPositionQryReq qryReq;
			auto qryPositionResult = _pTraderAPI->QryPosition(&++_sessionID, &qryReq);
			if (qryPositionResult)
			{
				LOG4CPLUS_ERROR(_logger, "下载合约失败,易盛交易接口请求持仓信息出错: ErrorCode=" << qryPositionResult << ", ErrorMessage=" << getInnerErrorMessage(qryPositionResult));
				return result;
			}
			{
				unique_lock<mutex> lck(_syncQueryMutex);
				if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isPositionQueried; }))
				{
					LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求持仓信息超时.");
					return result;
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "下载合约过程中请求持仓信息成功.");
				}
			}
		}

		int count = 0;
		for (auto& instrument : _queryInstrumentsVector)
		{
			auto& key = instrument.instrumentId;
			if (_queryPositionsMap.find(key) != _queryPositionsMap.end())
			{
				auto& position = _queryPositionsMap[key];
				instrument.totalLongPosition = position.longPosition;
				instrument.totalShortPosition = position.shortPosition;
				instrument.todayLongPosition = 0;
				instrument.todayShortPosition = 0;
				instrument.presettlePrice = position.preSettlePrice;
			}
			else
			{
				instrument.totalLongPosition = 0;
				instrument.totalShortPosition = 0;
				instrument.todayLongPosition = 0;
				instrument.todayShortPosition = 0;
			}
			LOG4CPLUS_INFO(_logger, "易盛查询获得合约(" << ++count << "/" << _queryInstrumentsVector.size() << ")[" << toString(instrument) << "]");
		}
		return _queryInstrumentsVector;
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny queryInstruments Exception: " << e.what());
	}
	catch (const char *e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny queryInstruments Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny queryInstruments Exception: ...");
	}
	return result;
}

void EsunnyService::pushOrder(const TapAPIOrderInfo *OrderInfo)
{
	int result;
	auto orderResponse = getOrderFromOrderInfo(OrderInfo, result);
	if (result)
	{
		LOG4CPLUS_INFO(_logger, "pushOrder: " << orderResponse);
		OrderService::getInstance().pushOrder(orderResponse);

		_riskControlModule.enqueue(orderResponse);
	}
}

void EsunnyService::pushQuote(const TapAPIOrderInfo *OrderInfo)
{
	int result;
	auto quoteResponse = getQuoteFromOrderInfo(OrderInfo, result);
	if (result)
	{
		LOG4CPLUS_INFO(_logger, "pushQuote: " << quoteResponse);
		QuoteService::getInstance().pushQuote(quoteResponse);

		_riskControlModule.enqueue(quoteResponse);
	}
}

void EsunnyService::pushTrade(const TapAPIFillInfo *TradeInfo)
{
	int result;
	auto tradeResponse = getTradeFromTradeInfo(TradeInfo, result);
	if (result)
	{
		LOG4CPLUS_INFO(_logger, "pushTrade: " << tradeResponse);
		if (TradeInfo->OrderType == TAPI_ORDER_TYPE_RSPQUOT)
		{
			QuoteService::getInstance().pushTrade(tradeResponse);
		}
		else
		{
			OrderService::getInstance().pushTrade(tradeResponse);
		}
	}
}

TapAPITradeLoginAuth EsunnyService::getLoginAuth()
{
	TapAPITradeLoginAuth loginAuth;
	memset(&loginAuth, 0, sizeof(loginAuth));
	STRCPY(loginAuth.UserNo, ESUNNY_USERNAME);
	STRCPY(loginAuth.Password, ESUNNY_PASSWORD);
	STRCPY(loginAuth.AuthCode, ESUNNY_AUTHCODE);
	STRCPY(loginAuth.AppID, ESUNNY_APPID);
	loginAuth.ISModifyPassword = APIYNFLAG_NO;
	loginAuth.ISDDA = APIYNFLAG_NO;
	loginAuth.NoticeIgnoreFlag = TAPI_NOTICE_IGNORE_FUND | TAPI_NOTICE_IGNORE_POSITION | TAPI_NOTICE_IGNORE_CLOSE | TAPI_NOTICE_IGNORE_POSITIONPROFIT;
	return loginAuth;
}

string EsunnyService::getInnerErrorMessage(TAPIINT32 errorCode)
{
	switch (errorCode)
	{
	case TAPIERROR_SUCCEED:
		return "成功";
	case TAPIERROR_ConnectFail:
		return "连接服务失败";
	case TAPIERROR_LinkAuthFail:
		return "链路认证失败";
	case TAPIERROR_HostUnavailable:
		return "主机地址不可用";
	case TAPIERROR_SendDataError:
		return "发送数据错误";
	case TAPIERROR_TestIDError:
		return "测试编号不合法";
	case TAPIERROR_NotReadyTestNetwork:
		return "没准备好测试网络";
	case TAPIERROR_CurTestNotOver:
		return "当前网络测试还没结束";
	case TAPIERROR_NOFrontAvailable:
		return "没用可用的接入前置";
	case TAPIERROR_DataPathAvaiable:
		return "数据路径不可用";
	case TAPIERROR_RepeatLogin:
		return "重复登录";
	case TAPIERROR_InnerError:
		return "内部错误";
	case TAPIERROR_LastReqNotFinish:
		return "上一次请求还没有结束";
	case TAPIERROR_InputValueError:
		return "输入参数非法";
	case TAPIERROR_AuthCode_Invalid:
		return "授权码不合法";
	case TAPIERROR_AuthCode_Expired:
		return "授权码超期";
	case TAPIERROR_AuthCode_TypeNotMatch:
		return "授权码类型不匹配";
	case TAPIERROR_API_NotReady:
		return "API还没有准备好";
	case TAPIERROR_UDP_LISTEN_FAILED:
		return "UDP端口监听失败";
	case TAPIERROR_UDP_LISTENING:
		return "UDP正在监听";
	case TAPIERROR_NotImplemented:
		return "接口未实现";
	case TAPIERROR_CallOneTimeOnly:
		return "每次登陆只允许调用一次";
	case TAPIERROR_Frequently:
		return "操作频率太高";
	case TAPIERROR_DataCollect:
		return "信息采集错误";
	case TAPIERROR_DataLoad:
		return "信息采集库加载失败";
	case TAPIERROR_NoRelay:
		return "非中继模式禁止调用该接口";

	case TAPIERROR_INPUTERROR_NULL:
		return "输入数据为NULL";
	case TAPIERROR_INPUTERROR_TAPIYNFLAG:
		return "输入错误的:TAPIYNFLAG";
	case TAPIERROR_INPUTERROR_TAPILOGLEVEL:
		return "输入错误的:TAPILOGLEVEL";
	case TAPIERROR_INPUTERROR_TAPICommodityType:
		return "输入错误的:TAPICommodityType";
	case TAPIERROR_INPUTERROR_TAPICallOrPutFlagType:
		return "输入错误的:TAPICallOrPutFlagType";
	case TAPIERROR_INPUTERROR_TAPIAccountType:
		return "输入错误的:TAPIAccountType";
	case TAPIERROR_INPUTERROR_TAPIAccountState:
		return "输入错误的:TAPIAccountState";
	case TAPIERROR_INPUTERROR_TAPIAccountFamilyType:
		return "输入错误的:TAPIAccountFamilyType";
	case TAPIERROR_INPUTERROR_TAPIOrderTypeType:
		return "输入错误的:TAPIOrderTypeType";
	case TAPIERROR_INPUTERROR_TAPIOrderSourceType:
		return "输入错误的:TAPIOrderSourceType";
	case TAPIERROR_INPUTERROR_TAPITimeInForceType:
		return "输入错误的:TAPITimeInForceType";
	case TAPIERROR_INPUTERROR_TAPISideType:
		return "输入错误的:TAPISideType";
	case TAPIERROR_INPUTERROR_TAPIPositionEffectType:
		return "输入错误的:TAPIPositionEffectType";
	case TAPIERROR_INPUTERROR_TAPIHedgeFlagType:
		return "输入错误的:TAPIHedgeFlagType";
	case TAPIERROR_INPUTERROR_TAPIOrderStateType:
		return "输入错误的:TAPIOrderStateType";
	case TAPIERROR_INPUTERROR_TAPICalculateModeType:
		return "输入错误的:TAPICalculateModeType";
	case TAPIERROR_INPUTERROR_TAPIMatchSourceType:
		return "输入错误的:TAPIMatchSourceType";
	case TAPIERROR_INPUTERROR_TAPIOpenCloseModeType:
		return "输入错误的:TAPIOpenCloseModeType";
	case TAPIERROR_INPUTERROR_TAPIFutureAlgType:
		return "输入错误的:TAPIFutureAlgType";
	case TAPIERROR_INPUTERROR_TAPIOptionAlgType:
		return "输入错误的:TAPIOptionAlgType";
	case TAPIERROR_INPUTERROR_TAPIBankAccountLWFlagType:
		return "输入错误的:TAPIBankAccountLWFlagType";
	case TAPIERROR_INPUTERROR_TAPIMarginCalculateModeType:
		return "输入错误的:TAPIMarginCalculateModeType";
	case TAPIERROR_INPUTERROR_TAPIOptionMarginCalculateModeType:
		return "输入错误的:TAPIOptionMarginCalculateModeType";
	case TAPIERROR_INPUTERROR_TAPICmbDirectType:
		return "输入错误的:TAPICmbDirectType";
	case TAPIERROR_INPUTERROR_TAPIDeliveryModeType:
		return "输入错误的:TAPIDeliveryModeType";
	case TAPIERROR_INPUTERROR_TAPIContractTypeType:
		return "输入错误的:TAPIContractTypeType";
	case TAPIERROR_INPUTERROR_TAPITacticsTypeType:
		return "输入错误的:TAPITacticsTypeType";
	case TAPIERROR_INPUTERROR_TAPIORDERACT:
		return "输入错误的:TAPIORDERACT";
	case TAPIERROR_INPUTERROR_TAPITriggerConditionType:
		return "输入错误的:TAPITriggerConditionType";
	case TAPIERROR_INPUTERROR_TAPITriggerPriceTypeType:
		return "输入错误的:TAPITriggerPriceTypeType";
	case TAPIERROR_INPUTERROR_TAPITradingStateType:
		return "输入错误的:TAPITradingStateType";
	case TAPIERROR_INPUTERROR_TAPIMarketLevelType:
		return "输入错误的:TAPIMarketLevelType";
	case TAPIERROR_INPUTERROR_TAPIOrderQryTypeType:
		return "输入错误的:TAPIOrderQryTypeType";

	case TAPIERROR_DISCONNECT_CLOSE_INIT:
		return "主动断开";
	case TAPIERROR_DISCONNECT_CLOSE_PASS:
		return "被动断开";
	case TAPIERROR_DISCONNECT_READ_ERROR:
		return "读错误";
	case TAPIERROR_DISCONNECT_WRITE_ERROR:
		return "写错误";
	case TAPIERROR_DISCONNECT_BUF_FULL:
		return "缓冲区满";
	case TAPIERROR_DISCONNECT_IOCP_ERROR:
		return "异步操作错误";
	case TAPIERROR_DISCONNECT_PARSE_ERROR:
		return "解析数据错误";
	case TAPIERROR_DISCONNECT_CONNECT_TIMEOUT:
		return "连接超时";
	case TAPIERROR_DISCONNECT_INIT_ERROR:
		return "初始化失败";
	case TAPIERROR_DISCONNECT_HAS_CONNECTED:
		return "已经连接";
	case TAPIERROR_DISCONNECT_HAS_EXIT:
		return "工作线程已结束";
	case TAPIERROR_DISCONNECT_TRY_LATER:
		return "操作正在进行，请稍后重试";
	case TAPIERROR_DISCONNECT_HEARTBEAT_FAILED:
		return "心跳检测失败";

	case TAPIERROR_LOGIN:
		return "登录过程执行错误";
	case TAPIERROR_LOGIN_USER:
		return "登录用户不存在";
	case TAPIERROR_LOGIN_DDA:
		return "需要进行动态认证";
	case TAPIERROR_LOGIN_LICENSE:
		return "登录用户未授权";
	case TAPIERROR_LOGIN_MODULE:
		return "登录模块不正确";
	case TAPIERROR_LOGIN_FORCE:
		return "需要强制修改密码";
	case TAPIERROR_LOGIN_STATE:
		return "登录状态禁止登陆";
	case TAPIERROR_LOGIN_PASS:
		return "登录密码不正确";
	case TAPIERROR_LOGIN_RIGHT:
		return "没有该模块登录权限";
	case TAPIERROR_LOGIN_COUNT:
		return "登录数量超限";
	case TAPIERROR_LOGIN_NOTIN_SERVERFLAGUSRES:
		return "登录用户不在服务器标识下可登录用户列表中";
	case TAPIERROR_LOGIN_USER_EXPIRED:
		return "登陆用户不在有效期";
	case TAPIERROR_LOGIN_NO_ACCOUNT:
		return "登陆用户无下属客户";
	case TAPIERROR_LOGIN_NO_JGT:
		return "登录用户是子帐号且授权中未包含机构通标记";
	case TAPIERROR_LOGIN_ERROR_TIMES:
		return "登录用户密码错误次数超限，禁止登陆";
	case TAPIERROR_LOGIN_ERROR_AUTHTYPE:
		return "登录用户授权类型错误";
	case TAPIERROR_LOGIN_ERROR_AUTHEXPIRED:
		return "登录用户授权到期或到期日错误";
	case TAPIERROR_LOGIN_ERROR_PASSWDEXPIRED:
		return "登录用户密码超过有效天数";
	case TAPIERROR_LOGIN_ERROR_USERTRUST:
		return "登录用户未授权的登录IP和MAC";
	case TAPIERROR_LOGIN_ERROR_CLIENTVERSION:
		return "8.2客户端禁止登录请升级8.3";
	case TAPIERROR_LOGIN_ERROR_AUTHCODEINFO:
		return "用户授权信息错误";

	case TAPIERROR_USERINFO_QRY:
		return "登录用户信息查询失败";
	case TAPIERROR_USERALLRIGHT_QRY:
		return "登录用户下属所有权限查询失败";
	case TAPIERROR_USERALLACCOUNT_QRY:
		return "登录用户下属所有资金账号查询失败";
	case TAPIERROR_USERPASSWORD_MOD:
		return "登录用户密码修改失败";
	case TAPIERROR_USERPASSWORD_MOD_SOURCE:
		return "登录用户密码修改失败——原始密码错误";
	case TAPIERROR_USERPASSWORD_MOD_SAME:
		return "登录用户密码修改失败——不能与前n次密码相同";
	case TAPIERROR_USERPASSWORD_MOD_COMPLEXITY:
		return "新密码不符合密码复杂度要求";
	case TAPIERROR_ACCOUNTINFO_QRY:
		return "资金账号信息查询失败";
	case TAPIERROR_TRADENO_QRY:
		return "客户交易编码查询失败";
	case TAPIERROR_CONTRACTINFO_QRY:
		return "合约信息查询失败";
	case TAPIERROR_SPECIALOPTIONFUTURE_QRY:
		return "特殊期权标的查询失败";
	case TAPIERROR_COMMODITYORDERTYPE_QRY:
		return "品种委托类型查询失败";
	case TAPIERROR_ORDERTIMEINFORCE_QRY:
		return "品种委托时间有效性查询失败";
	case TAPIERROR_USER_ORDER_FREQUENCE_QRY:
		return "用户下单频率查询失败";
	case TAPIERROR_USERSUBMITAUTHTYPE_ERROR:
		return "提交信息用户授权类型错误";
	case TAPIERROR_USERSUBMITINFO_EMPTY:
		return "用户采集终端数据为空";
	case TAPIERROR_USERAUTHKEYVERSION_ERROR:
		return "用户密钥版本错误";
	case TAPIERROR_USERSUBMITINFO_PARTY:
		return "用户采集信息不全，权限不够";

	case TAPIERROR_ORDERINSERT_ACCOUNT:
		return "资金账号不存在";
	case TAPIERROR_ORDERINSERT_ACCOUNT_STATE:
		return "资金账号状态不正确";
	case TAPIERROR_ORDERINSERT_SIDE_TRADE:
		return "资金账号无委托方向交易权限";
	case TAPIERROR_ORDERINSERT_OPTIONS_TRADE:
		return "资金账号无期权交易权限";
	case TAPIERROR_ORDERINSERT_COMMODITY_TRADE:
		return "资金账号无品种交易权限";
	case TAPIERROR_ORDERINSERT_OPEN_RIGHT:
		return "资金账号无开仓权限";
	case TAPIERROR_ORDERINSERT_RISK_CHECK:
		return "资金账号风控项检查失败";
	case TAPIERROR_ORDERINSERT_CONTRACT:
		return "下单无效的合约";
	case TAPIERROR_ORDERINSERT_TRADEROUTE:
		return "下单合约无交易路由";
	case TAPIERROR_ORDERINSERT_POSITIONMAX:
		return "持仓量超过最大限制";
	case TAPIERROR_ORDER_NOTRADE:
		return "禁止交易";
	case TAPIERROR_ORDER_CLOSE:
		return "只可平仓";
	case TAPIERROR_ORDERINSERT_NOTENOUGHFUND:
		return "下单资金不足";
	case TAPIERROR_ORDERINSERT_ORDERTYPE:
		return "不支持的订单类型";
	case TAPIERROR_ORDERINSERT_TIMEINFORCE:
		return "不支持的时间有效类型";
	case TAPIERROR_ORDERINSERT_NO_TACTICS:
		return "不支持的策略单类型";
	case TAPIERROR_ORDERINSERT_POSITION_CANNOT_CLOSE:
		return "平仓数量超过已有持仓量";
	case TAPIERROR_ORDERINSERT_AUTOCHECK_FAIL:
		return "下单自动审核失败";
	case TAPIERROR_ORDERINSERT_LME_NOTREADY:
		return "LME未准备就绪";
	case TAPIERROR_ORDERINSERT_CLOSEMODE:
		return "平仓方式错误";
	case TAPIERROR_ORDERINSERT_PARENTNOTENOUGHFUND:
		return "下单对应的父账号资金不足";
	case TAPIERROR_SWAP_CONTRACT:
		return "互换单的合约格式错误";
	case TAPIERROR_USERNO_NOTHAS_ACCOUNT:
		return "当前客户不能使用此账号交易";
	case TAPIERROR_UPPERCHANNEL_BROKEN:
		return "上手通道状态不正常";
	case TAPIERROR_UPPERCHANNEL_NOT_EXIST:
		return "上手通道未开通EXIST";
	case TAPIERROR_ORDERDELETE_NOT_SYSNO:
		return "撤单无此系统号";
	case TAPIERROR_ORDERDELETE_NOT_STATE:
		return "此状态不允许撤单";
	case TAPIERROR_ORDERACTIVE_NOT_STATE:
		return "此状态不允许激活";
	case TAPIERROR_ORDERDELETE_NOT_LAST:
		return "只允许撤销本合约最新一次委托";
	case TAPIERROR_ORDERCHECK_NOT_STATE:
		return "此状态禁止审核";
	case TAPIERROR_ORDERCHECK_FAIL:
		return "订单审核失败";
	case TAPIERROR_ORDERMODIFY_NOT_STATE:
		return "此状态不允许改单";
	case TAPIERROR_ORDERMODIFY_BACK_INPUT:
		return "人工单不允许改单";
	case TAPIERROR_ORDERINSERT_FEE:
		return "手续费参数错误";
	case TAPIERROR_ORDERINSERT_MARGIN:
		return "保证金参数错误";
	case TAPIERROR_ORDER_NO_PERMIT:
		return "操作账号只可查询";
	case TAPIERROR_RSPQUOTE_NO_PERMIT:
		return "非做市商不能应价";
	case TAPIERROR_RSPQUOTE_CHILD_NO_PERMIT:
		return "即使子帐号又是做市商不能应价";
	case TAPIERROR_TRADENO_NOT_FIND:
		return "下单找不到交易编码";
	case TAPIERROR_ORDER_NO_CLOSE:
		return "操作账号只可开仓";
	case TAPIERROR_QRY_QUOTE_NO_PERMIT:
		return "操作账号没有上期挂单查询权限";
	case TAPIERROR_EXPIREDATE_NO_PERMIT:
		return "限期有效单不能小于当前交易日";
	case TAPIERROR_CMB_NO_PERMIT:
		return "该编码不允许申请或拆分组合";
	case TAPIERROR_ORDERSERVER_NO_PERMIT:
		return "非本服务器标记下的账号不允许操作";
	case TAPIERROR_POSITION_CANNOT_EXEC_OR_ABANDON:
		return "行权或弃权量超过可用量";
	case TAPIERROR_ORDERCHECK_NO_PERMIT:
		return "没有订单审核权限";
	case TAPIERROR_ORDERMAXOPENVOL_NO_PERMIT:
		return "超过当日最大开仓量";
	case TAPIERROR_ORDERLIMIT_OPEN_NO_PERMIT:
		return "涨跌停附近禁止反向开仓";
	case TAPIERROR_ORDER_SINGLEVOL_NO_PERMIT:
		return "超过单笔最大下单量";
	case TAPIERROR_ORDER_POSITIONVOL_NO_PERMIT:
		return "超过最大持仓量";
	case TAPIERROR_ORDER_QTY_NO_PERMIT:
		return "非大连应价单不允许两笔委托量不一致";
	case TAPIERROR_ORDER_APPLY_NO_PERMIT:
		return "申请不允许重复提交";
	case TAPIERROR_ORDER_FREQ_OVERRUN:
		return "超过账号下单频率限制";
	case TAPIERROR_COMB_NO_SIDEORHEDGE:
		return "组合表不存在的组合方向或投保标志";
	case TAPIERROR_REQQUOTE_EXITREASONABLPRICE:
		return "当前期权存在合理价差不需要询价";
	case TAPIERROR_ORDER_FREQUENCY:
		return "订单操作频率过高";
	case TAPIERROR_ORDER_QUERYING:
		return "委托查询返回前不能进行下次查询";

	case TAPIERROR_SUBSCRIBEQUOTE_MAX:
		return "超过行情最大总订阅数";
	case TAPIERROR_SUBSCRIBEQUOTE_EXCHANGE_MAX:
		return "超过该交易所行情最大订阅数";
	case TAPIERROR_SUBSCRIBEQUOTE_NO_RIGHT:
		return "没有该行情的订阅权限";
	case TAPIERROR_SUBSCRIBEQUOTE_NO_EXCHANGE_RIGHT:
		return "没有该交易所下行情的订阅权限";
	case TAPIERROR_SUBSCRIBEQUOTE_COMMODITY_NOT_EXIST:
		return "品种不存在";
	case TAPIERROR_SUBSCRIBEQUOTE_CONTRACT_MAY_NOT_EXIST:
		return "合约可能不存在";
	case TAPIERROR_QUOTEFRONT_UNKNOWN_PROTOCOL:
		return "不支持的行情协议";
	case TAPIERROR_QUOTEFRONT_LOGIN_TOTALCOUNT:
		return "行情前置总登录数超限";
	case TAPIERROR_QUOTEFRONT_SUB_COUNT:
		return "订阅超过订阅数量限制";
	
	default:
		return "";
	}
}

int EsunnyService::getDateFromInfo(const TAPIDATE date)
{
	string dateStr(date);
	if (dateStr == "")
	{
		return -1;
	}
	int year = atoi(dateStr.substr(0, 4).c_str());
	int month = atoi(dateStr.substr(5, 2).c_str());
	int day = atoi(dateStr.substr(8, 2).c_str());
	return day + 100 * month + 10000 * year;
}

//输入形式：YYMMDDHHmmss.xxxxxx
//返回形式：YYYYMMDDHHmmss
uint64_t EsunnyService::getDateTimeFromInfo(const TAPIDATETIME datetime)
{
	string datetimeStr(datetime);
	if (datetimeStr == "")
	{
		return -1;
	}
	int year = atoi(datetimeStr.substr(0, 2).c_str()) + 2000;
	int month = atoi(datetimeStr.substr(2, 2).c_str());
	int day = atoi(datetimeStr.substr(4, 2).c_str());
	int hour = atoi(datetimeStr.substr(6, 2).c_str());
	int min = atoi(datetimeStr.substr(8, 2).c_str());
	int second = atoi(datetimeStr.substr(10, 2).c_str());
	uint64_t result = second;
	result += min * 100 + hour * 10000 + day * 1000000 + month * 100000000 + year * 10000000000;
	return result;
}

//输入形式：YYYY-MM-DD HH:mm:ss
//返回形式：YYYYMMDDHHmmss
uint64_t EsunnyService::getDateTimeFromInfo2(const TAPIDATETIME datetime)
{
	string datetimeStr(datetime);
	if (datetimeStr == "")
	{
		return -1;
	}
	int year = atoi(datetimeStr.substr(0, 4).c_str());
	int month = atoi(datetimeStr.substr(5, 2).c_str());
	int day = atoi(datetimeStr.substr(8, 2).c_str());
	int hour = atoi(datetimeStr.substr(11, 2).c_str());
	int min = atoi(datetimeStr.substr(14, 2).c_str());
	int second = atoi(datetimeStr.substr(17, 2).c_str());
	uint64_t result = second;
	result += min * 100 + hour * 10000 + day * 1000000 + month * 100000000 + year * 10000000000;
	return result;
}

Order EsunnyService::getOrderFromOrderInfo(const TapAPIOrderInfo *OrderInfo, int& result)
{
	result = 0;
	Order orderResponse;

	switch (OrderInfo->CommodityType)
	{
	case TAPI_COMMODITY_TYPE_OPTION:
		orderResponse.instrumentId = string(OrderInfo->CommodityNo) + OrderInfo->ContractNo + "-" + OrderInfo->CallOrPutFlag + "-" + OrderInfo->StrikePrice;
		break;
	case TAPI_COMMODITY_TYPE_FUTURES:
		orderResponse.instrumentId = string(OrderInfo->CommodityNo) + OrderInfo->ContractNo;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的order品种类型"
			<< LEVEL_2_DELIMINATOR << "CommodityType" << LEVEL_3_DELIMINATOR << OrderInfo->CommodityType
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}

	LOG4CPLUS_INFO(_logger, "解析OrderInfo: instrumentId=" << orderResponse.instrumentId << ", " << *OrderInfo);

	if (OrderInfo->RefInt / 10000000 != _orderIdGeneratorStarter)
	{
		LOG4CPLUS_ERROR(_logger, "收到的委托回报不是本次运行期间的"
			<< LEVEL_2_DELIMINATOR << "本次标识符" << LEVEL_3_DELIMINATOR << _orderIdGeneratorStarter
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}
	if (OrderInfo->ErrorCode == 602)//现在不是交易时间
	{
		if (OrderInfo->OrderState == TAPI_ORDER_STATE_QUEUED)
		{
			orderResponse.orderStatus = EXCHANGE_ORDER;
		}
		else
		{
			orderResponse.orderStatus = ERROR_STATUS;
		}
	}
	else
	{
		switch (OrderInfo->OrderState)
		{
		case TAPI_ORDER_STATE_QUEUED:
			orderResponse.orderStatus = EXCHANGE_ORDER;
			break;
		case TAPI_ORDER_STATE_PARTFINISHED:
			orderResponse.orderStatus = PARTIAL_FILLED;
			orderResponse.lastTradedTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
			break;
		case TAPI_ORDER_STATE_FINISHED:
			orderResponse.orderStatus = FILLED;
			orderResponse.lastTradedTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
			break;
		case TAPI_ORDER_STATE_LEFTDELETED:
		case TAPI_ORDER_STATE_CANCELED:
			orderResponse.orderStatus = DELETED;
			break;
		case TAPI_ORDER_STATE_FAIL:
			orderResponse.orderStatus = INSERT_FAILED;
			break;
		case TAPI_ORDER_STATE_ACCEPT:
		case TAPI_ORDER_STATE_CANCELING:
			LOG4CPLUS_INFO(_logger, "不必处理的order状态类型"
				<< LEVEL_2_DELIMINATOR << "OrderState" << LEVEL_3_DELIMINATOR << OrderInfo->OrderState
				<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
				<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
				<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
			return Order();
		default:
			LOG4CPLUS_ERROR(_logger, "未知的order状态类型"
				<< LEVEL_2_DELIMINATOR << "OrderState" << LEVEL_3_DELIMINATOR << OrderInfo->OrderState
				<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
				<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
				<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
			return Order();
		}
	}
	switch (OrderInfo->TimeInForce)
	{
	case TAPI_ORDER_TIMEINFORCE_FOK:
		orderResponse.matchCondition = FOK;
		break;
	case TAPI_ORDER_TIMEINFORCE_FAK:
		orderResponse.matchCondition = FAK;
		break;
	case TAPI_ORDER_TIMEINFORCE_GFD:
		orderResponse.matchCondition = GFD;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的成交条件"
			<< LEVEL_2_DELIMINATOR << "TimeInForce" << LEVEL_3_DELIMINATOR << OrderInfo->TimeInForce
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}
	switch (OrderInfo->OrderType)
	{
	case TAPI_ORDER_TYPE_MARKET:
		orderResponse.orderType = ANY;
		break;
	case TAPI_ORDER_TYPE_LIMIT:
		orderResponse.orderType = LIMIT;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的委托类型"
			<< LEVEL_2_DELIMINATOR << "OrderType" << LEVEL_3_DELIMINATOR << OrderInfo->OrderType
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}
	switch (OrderInfo->OrderSide)
	{
	case TAPI_SIDE_BUY:
		orderResponse.longShort = LongShort::LONG_;
		break;
	case TAPI_SIDE_SELL:
		orderResponse.longShort = LongShort::SHORT_;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的交易方向"
			<< LEVEL_2_DELIMINATOR << "OrderSide" << LEVEL_3_DELIMINATOR << OrderInfo->OrderSide
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}
	switch (OrderInfo->PositionEffect)
	{
	case TAPI_PositionEffect_OPEN:
		orderResponse.openClose = OPEN;
		break;
	case TAPI_PositionEffect_COVER:
	case TAPI_PositionEffect_COVER_TODAY:
		orderResponse.openClose = CLOSE;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的开平种类"
			<< LEVEL_2_DELIMINATOR << "PositionEffect" << LEVEL_3_DELIMINATOR << OrderInfo->PositionEffect
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Order();
	}
	STRCPY(orderResponse.orderId, OrderInfo->OrderNo);
	orderResponse.internalOrderId = OrderInfo->RefInt;
	orderResponse.volumeOriginalTotal = OrderInfo->OrderQty;
	orderResponse.volumeTraded = OrderInfo->OrderMatchQty;
	if (OrderInfo->OrderState == TAPI_ORDER_STATE_CANCELED || OrderInfo->OrderState == TAPI_ORDER_STATE_LEFTDELETED)
	{
		orderResponse.volumeTotal = 0;
	}
	else
	{
		orderResponse.volumeTotal = orderResponse.volumeOriginalTotal - orderResponse.volumeTraded;
	}
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	auto index = hashInstrumentId(orderResponse.instrumentId);
	if (index < 0 || index >= instrumentsSize) return Order();
	int multiplier = instruments[index].minTickMultiplier;
	orderResponse.orderPrice = (int)(OrderInfo->OrderPrice * multiplier + 0.5);
	std::string errorStr = "";
	if (OrderInfo->ErrorCode)
	{
		auto innerErrorStr = getInnerErrorMessage(OrderInfo->ErrorCode);
		if (innerErrorStr != "")
		{
			errorStr = innerErrorStr + ";";
		}
	}
	errorStr += gb2312ToUtf8(OrderInfo->ErrorText);
	STRCPY(orderResponse.errorMessage, errorStr.c_str());
	orderResponse.lastUpdateTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
	orderResponse.platformId = ESUNNY;
	orderResponse.exchangeId = translateEsunnyExchangeId(OrderInfo->ExchangeNo);
	switch (OrderInfo->OrderType)
	{
	case TAPI_ORDER_TYPE_RSPQUOT:
		orderResponse.isDerived = true;
		QuoteService::getInstance().pushOrder(orderResponse);
		break;
	case TAPI_ORDER_TYPE_MARKET:
	case TAPI_ORDER_TYPE_LIMIT:
		//OrderService::getInstance().updateOrderId(orderResponse);
		orderResponse.isDerived = false;
		OrderService::getInstance().pushOrder(orderResponse);
		break;
	default:
		orderResponse.isDerived = false;
		LOG4CPLUS_WARN(_logger, "未知的委托来源"
			<< LEVEL_2_DELIMINATOR << "OrderType" << LEVEL_3_DELIMINATOR << OrderInfo->OrderType
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << orderResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		break;
	}
	result = 1;
	return orderResponse;
}

Quote EsunnyService::getQuoteFromOrderInfo(const TapAPIOrderInfo *OrderInfo, int& result)
{
	result = 0;
	Quote quoteResponse;

	switch (OrderInfo->CommodityType)
	{
	case TAPI_COMMODITY_TYPE_OPTION:
		quoteResponse.instrumentId = string(OrderInfo->CommodityNo) + OrderInfo->ContractNo + "-" + OrderInfo->CallOrPutFlag + "-" + OrderInfo->StrikePrice;
		break;
	case TAPI_COMMODITY_TYPE_FUTURES:
		quoteResponse.instrumentId = string(OrderInfo->CommodityNo) + OrderInfo->ContractNo;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的quote品种类型"
			<< LEVEL_2_DELIMINATOR << "CommodityType" << LEVEL_3_DELIMINATOR << OrderInfo->CommodityType
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Quote();
	}

	LOG4CPLUS_INFO(_logger, "解析QuoteInfo: instrumentId=" << quoteResponse.instrumentId << ", " << *OrderInfo);

	if (OrderInfo->RefInt / 10000000 != _orderIdGeneratorStarter)
	{
		LOG4CPLUS_ERROR(_logger, "收到的委托回报不是本次运行期间的"
			<< LEVEL_2_DELIMINATOR << "本次标识符" << LEVEL_3_DELIMINATOR << _orderIdGeneratorStarter
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Quote();
	}

	if (OrderInfo->ErrorCode == 602)//现在不是交易时间
	{
		if (OrderInfo->OrderState == TAPI_ORDER_STATE_QUEUED)
		{
			quoteResponse.quoteStatus = EXCHANGE_ORDER;
		}
		else
		{
			quoteResponse.quoteStatus = ERROR_STATUS;
		}
	}
	else
	{
		switch (OrderInfo->OrderState)
		{
		case TAPI_ORDER_STATE_QUEUED:
			quoteResponse.quoteStatus = EXCHANGE_ORDER;
			quoteResponse.insertTime = getDateTimeFromInfo(OrderInfo->OrderInsertTime);
			break;
		case TAPI_ORDER_STATE_PARTFINISHED:
			quoteResponse.quoteStatus = PARTIAL_FILLED;
			quoteResponse.lastTradedTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
			break;
		case TAPI_ORDER_STATE_FINISHED:
			quoteResponse.quoteStatus = FILLED;
			quoteResponse.lastTradedTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
			break;
		case TAPI_ORDER_STATE_LEFTDELETED:
		case TAPI_ORDER_STATE_CANCELED:
			quoteResponse.quoteStatus = DELETED;
			quoteResponse.cancelTime = getDateTimeFromInfo(OrderInfo->OrderUpdateTime);
			break;
		case TAPI_ORDER_STATE_FAIL:
			quoteResponse.quoteStatus = INSERT_FAILED;
			break;
		case TAPI_ORDER_STATE_ACCEPT:
		case TAPI_ORDER_STATE_CANCELING:
			LOG4CPLUS_INFO(_logger, "不必处理的quote状态类型"
				<< LEVEL_2_DELIMINATOR << "OrderState" << LEVEL_3_DELIMINATOR << OrderInfo->OrderState
				<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteResponse.instrumentId
				<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
				<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
			return Quote();
		default:
			LOG4CPLUS_ERROR(_logger, "未知的quote状态类型"
				<< LEVEL_2_DELIMINATOR << "OrderState" << LEVEL_3_DELIMINATOR << OrderInfo->OrderState
				<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteResponse.instrumentId
				<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
				<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
			return Quote();
		}
	}
	switch (OrderInfo->PositionEffect)
	{
	case TAPI_PositionEffect_OPEN:
		quoteResponse.bidOpenClose = OPEN;
		break;
	case TAPI_PositionEffect_COVER:
	case TAPI_PositionEffect_COVER_TODAY:
		quoteResponse.bidOpenClose = CLOSE;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的bid开平种类"
			<< LEVEL_2_DELIMINATOR << "PositionEffect" << LEVEL_3_DELIMINATOR << OrderInfo->PositionEffect
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Quote();
	}
	switch (OrderInfo->PositionEffect2)
	{
	case TAPI_PositionEffect_OPEN:
		quoteResponse.askOpenClose = OPEN;
		break;
	case TAPI_PositionEffect_COVER:
	case TAPI_PositionEffect_COVER_TODAY:
		quoteResponse.askOpenClose = CLOSE;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的ask开平种类"
			<< LEVEL_2_DELIMINATOR << "PositionEffect" << LEVEL_3_DELIMINATOR << OrderInfo->PositionEffect2
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo->RefInt
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo->OrderNo);
		return Quote();
	}
	STRCPY(quoteResponse.quoteId, OrderInfo->OrderNo);
	STRCPY(quoteResponse.bidOrderId, OrderInfo->OrderNo);
	STRCPY(quoteResponse.askOrderId, OrderInfo->OrderNo);
	quoteResponse.internalQuoteId = OrderInfo->RefInt;
	quoteResponse.askInternalOrderId = quoteResponse.internalQuoteId + 1;
	quoteResponse.bidInternalOrderId = quoteResponse.internalQuoteId + 2;
	quoteResponse.bidVolumeOriginalTotal = OrderInfo->OrderQty;
	quoteResponse.askVolumeOriginalTotal = OrderInfo->OrderQty2;
	quoteResponse.bidVolumeTraded = OrderInfo->OrderMatchQty;
	quoteResponse.askVolumeTraded = OrderInfo->OrderMatchQty2;
	if (OrderInfo->OrderState == TAPI_ORDER_STATE_CANCELED || OrderInfo->OrderState == TAPI_ORDER_STATE_LEFTDELETED)
	{
		quoteResponse.bidVolumeTotal = 0;
		quoteResponse.askVolumeTotal = 0;
	}
	else
	{
		quoteResponse.bidVolumeTotal = quoteResponse.bidVolumeOriginalTotal - quoteResponse.bidVolumeTraded;
		quoteResponse.askVolumeTotal = quoteResponse.askVolumeOriginalTotal - quoteResponse.askVolumeTraded;
	}
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	auto index = hashInstrumentId(quoteResponse.instrumentId);
	if (index < 0 || index >= instrumentsSize) return Quote();
	int multiplier = instruments[index].minTickMultiplier;
	quoteResponse.bidOrderPrice = (int)(OrderInfo->OrderPrice*multiplier + 0.5);
	quoteResponse.askOrderPrice = (int)(OrderInfo->OrderPrice2*multiplier + 0.5);
	std::string errorStr = "";
	if (OrderInfo->ErrorCode)
	{
		auto innerErrorStr = getInnerErrorMessage(OrderInfo->ErrorCode);
		if (innerErrorStr != "")
		{
			errorStr = innerErrorStr + ";";
		}
	}
	errorStr += gb2312ToUtf8(OrderInfo->ErrorText);
	STRCPY(quoteResponse.errorMessage, errorStr.c_str());
	STRCPY(quoteResponse.quoteRequestId, OrderInfo->InquiryNo);
	quoteResponse.platformId = ESUNNY;
	quoteResponse.exchangeId = translateEsunnyExchangeId(OrderInfo->ExchangeNo);

	result = 1;

	return quoteResponse;
}

Trade EsunnyService::getTradeFromTradeInfo(const TapAPIFillInfo *TradeInfo, int& result)
{
	result = 0;
	Trade tradeResponse;
	switch (TradeInfo->CommodityType)
	{
	case TAPI_COMMODITY_TYPE_OPTION:
		tradeResponse.instrumentId = string(TradeInfo->CommodityNo) + TradeInfo->ContractNo + "-" + TradeInfo->CallOrPutFlag + "-" + TradeInfo->StrikePrice;
		break;
	case TAPI_COMMODITY_TYPE_FUTURES:
		tradeResponse.instrumentId = string(TradeInfo->CommodityNo) + TradeInfo->ContractNo;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的成交品种类型"
			<< LEVEL_2_DELIMINATOR << "CommodityType" << LEVEL_3_DELIMINATOR << TradeInfo->CommodityType
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << TradeInfo->OrderNo);
		return Trade();
	}

	LOG4CPLUS_INFO(_logger, "解析TradeInfo: instrumentId=" << tradeResponse.instrumentId << ", " << *TradeInfo);

	tradeResponse.tradeTime = getDateTimeFromInfo2(TradeInfo->MatchDateTime);
	tradeResponse.tradeId = strtoll(TradeInfo->ExchangeMatchNo, NULL, 10);
	STRCPY(tradeResponse.orderId, TradeInfo->OrderNo);
	switch (TradeInfo->MatchSide)
	{
	case TAPI_SIDE_SELL:
		tradeResponse.longShort = LongShort::SHORT_;
		break;
	case TAPI_SIDE_BUY:
		tradeResponse.longShort = LongShort::LONG_;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "未知的交易方向"
			<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << tradeResponse.instrumentId
			<< LEVEL_2_DELIMINATOR << "MatchSide" << LEVEL_3_DELIMINATOR << TradeInfo->MatchSide
			<< LEVEL_2_DELIMINATOR << "OrderNo" << LEVEL_3_DELIMINATOR << TradeInfo->OrderNo);
		return Trade();
	}
	switch (TradeInfo->PositionEffect)
	{
	case TAPI_PositionEffect_OPEN:
		tradeResponse.openClose = OPEN;
		break;
	case TAPI_PositionEffect_COVER:
		tradeResponse.openClose = CLOSE;
		break;
	case TAPI_PositionEffect_COVER_TODAY:
		tradeResponse.openClose = CLOSE_TODAY;
		break;
	default:
		tradeResponse.openClose = OPEN_CLOSE_UNINITIALIZED;
		break;
	}
	tradeResponse.volumeTraded = TradeInfo->MatchQty;
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	auto index = hashInstrumentId(tradeResponse.instrumentId);
	if (index < 0 || index >= instrumentsSize) return Trade();
	int multiplier = instruments[index].minTickMultiplier;
	tradeResponse.tradedPrice = (int)(TradeInfo->MatchPrice * multiplier + 0.5);
	tradeResponse.platformId = ESUNNY;
	tradeResponse.exchangeId = translateEsunnyExchangeId(TradeInfo->ExchangeNo);

	result = 1;
	return tradeResponse;
}

/****************************************************
  以下ITapTradeAPINotify实现
 ***************************************************/
void TAP_CDECL EsunnyService::OnConnect()
{
	_isTradeConnected = true;
	LOG4CPLUS_INFO(_logger, "易盛服务交易接口连接成功");
}

void TAP_CDECL EsunnyService::OnRspLogin(TAPIINT32 errorCode, const TapAPITradeLoginRspInfo *loginRspInfo)
{
	if (errorCode)
	{
		cout << "易盛服务交易接口登录发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode) << endl;
		LOG4CPLUS_ERROR(_logger, "易盛服务交易接口登录发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (loginRspInfo)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isTradeLoggedIn = true;
		_queryConditionVariable.notify_all();
		LOG4CPLUS_INFO(_logger, "易盛服务交易接口登录成功: " << *loginRspInfo);
	}
}

void TAP_CDECL EsunnyService::OnAPIReady()
{
	unique_lock<mutex> lck(_syncQueryMutex);
	_isTradeReady = true;
	_queryConditionVariable.notify_all();
	LOG4CPLUS_INFO(_logger, "易盛服务交易接口连接成功");
}

void TAP_CDECL EsunnyService::OnDisconnect(TAPIINT32 reasonCode)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务交易接口断开: errorCode=" << reasonCode << ", errorMessage=" << getInnerErrorMessage(reasonCode));
	unique_lock<mutex> lck(_syncQueryMutex);
	_isTradeConnected = false;
	_isTradeReady = false;
	if (!_activeDisconnect)
	{
		cout << "易盛服务交易接口断开: errorCode=" << reasonCode << ", errorMessage=" << getInnerErrorMessage(reasonCode) << endl;
		ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
	}
	else
	{
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRspChangePassword(TAPIUINT32 sessionID, TAPIINT32 errorCode)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspSetReservedInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, const TAPISTR_50 info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryAccount(TAPIUINT32 sessionID, TAPIUINT32 errorCode, TAPIYNFLAG isLast, const TapAPIAccountInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询账户信息发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		LOG4CPLUS_INFO(_logger, "查询账户信息成功: " << *info);
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRspQryFund(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIFundData *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询账户资金发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		LOG4CPLUS_INFO(_logger, "查询账户资金成功: " << *info);
		unique_lock<mutex> lck(_syncQueryMutex);
		_isAccountQueried = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRtnFund(const TapAPIFundData *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryExchange(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIExchangeInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryCommodity(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPICommodityInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询Commodity发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID==_sessionID)
	{
		//LOG4CPLUS_DEBUG(_logger, "接收到info: " << info << ", isLast:" << isLast << ", sessionId:" << sessionID << ", " << *info);
		Commodity commodity;
		switch (info->CommodityType)
		{
		case TAPI_COMMODITY_TYPE_FUTURES:
			commodity.instrumentType = InstrumentType::Futures;
			break;
		case TAPI_COMMODITY_TYPE_OPTION:
			commodity.instrumentType = InstrumentType::Options;
			break;
		default://目前只处理期货、期权
			if (isLast == APIYNFLAG_YES)
			{
				unique_lock<mutex> lck(_syncQueryMutex);
				_isCommodityQueried = true;
				_queryConditionVariable.notify_all();
			}
			return;
		}
		commodity.rawCommodityInfo = *info;
		commodity.exchangeId = translateEsunnyExchangeId(info->ExchangeNo);
		commodity.commodityNo = info->CommodityNo;
		commodity.commodityName = info->CommodityName;
		commodity.instrumentMultiplier = info->ContractSize;
		commodity.minimumTick = info->CommodityTickSize;
		commodity.minTickMultiplier = info->CommodityTickSize >= 1 ? 1 : (int)(1 / commodity.minimumTick + 0.5);
		
		string key = string(1, info->CommodityType) + commodity.commodityNo;
		_queryCommodityMap[key] = commodity;
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isCommodityQueried = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRspQryContract(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPITradeContractInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询合约信息发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID==_sessionID)
	{
		string commodityKey = string(1, info->CommodityType) + info->CommodityNo;
		if (_queryCommodityMap.find(commodityKey) != _queryCommodityMap.end())
		{
			auto& commodity = _queryCommodityMap[commodityKey];
			Contract contract;
			contract.commodityInfo = &commodity;
			contract.rawContractInfo = *info;
			_queryContractVector.push_back(contract);

			string instrumentID;
			Instrument instrument;
			instrument.minimumTick = commodity.minimumTick;
			instrument.minTickMultiplier = commodity.minTickMultiplier;
			instrument.exchangeId = commodity.exchangeId;
			instrument.instrumentMultiplier = commodity.instrumentMultiplier;
			switch (info->CommodityType)
			{
			case TAPI_COMMODITY_TYPE_OPTION:
			{
				//通过以下方式组合出每个合约的唯一标识字符串
				instrumentID = string(info->CommodityNo) + info->ContractNo1 + "-" + info->CallOrPutFlag1 + "-" + info->StrikePrice1;
				STRCPY(instrument.instrumentId, instrumentID.c_str());
				instrument.instrumentType = InstrumentType::Options;
				string baseInstrumentId = string(info->CommodityNo) + info->FutureContractNo;
				STRCPY(instrument.baseInstrumentId, baseInstrumentId.c_str());
				instrument.strike = atof(info->StrikePrice1) * instrument.minTickMultiplier;
				instrument.isCall = info->CallOrPutFlag1 == TAPI_CALLPUT_FLAG_CALL ? CALL : PUT;
				break;
			}
			case TAPI_COMMODITY_TYPE_FUTURES:
				instrumentID = string(info->CommodityNo) + info->ContractNo1;
				STRCPY(instrument.instrumentId, instrumentID.c_str());
				instrument.instrumentType = InstrumentType::Futures;
				STRCPY(instrument.baseInstrumentId, instrument.instrumentId);
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			default:
				instrument.instrumentType = InstrumentType::Unknown;
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			}
			STRCPY(instrument.instrumentName, instrument.instrumentId);//此处姑且使合约名和合约ID相同
			if (info->ContractExpDate[0] != '\0')
			{
				instrument.expDate = intDateToExpiryDate(getDateFromInfo(info->ContractExpDate));
			}
			STRCPY(instrument.underlyingId, info->CommodityNo);
			instrument.platformId = ESUNNY;
			_queryInstrumentsVector.push_back(instrument);
		}
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRtnContract(const TapAPITradeContractInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryPosition(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIPositionInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询持仓信息发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID==_sessionID)
	{
		//LOG4CPLUS_DEBUG(_logger, "查询持仓信息: " << *info);

		string instrumentID = "";
		switch (info->CommodityType)
		{
		case TAPI_COMMODITY_TYPE_OPTION:
			instrumentID = string(info->CommodityNo) + info->ContractNo + "-" + info->CallOrPutFlag + "-" + info->StrikePrice;
			break;
		case TAPI_COMMODITY_TYPE_FUTURES:
			instrumentID = string(info->CommodityNo) + info->ContractNo;
			break;
		default:
			break;
		}
		if (instrumentID != "")
		{
			if (_queryPositionsMap.find(instrumentID) == _queryPositionsMap.end())
			{
				PositionInfo position;
				position.instrumentId = instrumentID;
				_queryPositionsMap[instrumentID] = position;
			}
			PositionInfo& position = _queryPositionsMap[instrumentID];
			switch (info->MatchSide)
			{
			case TAPI_SIDE_BUY:
				position.longPosition += info->PositionQty;
				break;
			case TAPI_SIDE_SELL:
				position.shortPosition += info->PositionQty;
				break;
			default:
				break;
			}
			position.preSettlePrice = info->PreSettlePrice;
		}
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isPositionQueried = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRtnPosition(const TapAPIPositionInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRtnOrder(const TapAPIOrderInfoNotice *info)
{
	if (info)// && info->SessionID == _sessionID)
	{
		if (info->ErrorCode)
		{
			LOG4CPLUS_ERROR(_logger, "OnRtnOrder收到附带错误信息的委托回报: ErrorCode=" << info->ErrorCode << ", ErrorMessage=" << getInnerErrorMessage(info->ErrorCode) << ", RefInt=" << info->OrderInfo->RefInt);
		}
		if (info->OrderInfo->OrderType == TAPI_ORDER_TYPE_RSPQUOT)
		{
			pushQuote(info->OrderInfo);
		}
		else
		{
			pushOrder(info->OrderInfo);
		}
	}
}

void TAP_CDECL EsunnyService::OnRspQryOrder(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIOrderInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询委托信息发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		int result;
		auto order = getOrderFromOrderInfo(info, result);
		if (result)
		{
			_queryOrderVector.push_back(order);
		}
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRspOrderAction(TAPIUINT32 sessionID, TAPIUINT32 errorCode, const TapAPIOrderActionRsp *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "报单主动操作结果返回发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		if (info->OrderInfo->OrderType == TAPI_ORDER_TYPE_RSPQUOT)
		{
			pushQuote(info->OrderInfo);
		}
		else
		{
			pushOrder(info->OrderInfo);
		}
	}
}

void TAP_CDECL EsunnyService::OnRspQryOrderProcess(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIOrderInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryFill(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIFillInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询成交信息发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		int result;
		auto trade = getTradeFromTradeInfo(info, result);
		if (result)
		{
			_queryTradeVector.push_back(trade);
		}
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRtnFill(const TapAPIFillInfo *info)
{
	if (info)
	{
		pushTrade(info);
	}
}

void TAP_CDECL EsunnyService::OnRspQryClose(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPICloseInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRtnClose(const TapAPICloseInfo *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRtnPositionProfit(const TapAPIPositionProfitNotice *info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspQryDeepQuote(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIDeepQuoteQryRsp *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询深度行情信息返回值发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		//LOG4CPLUS_DEBUG(_logger, "查询深度行情信息：" << *info);
		//MarketDataService::getInstance().OnRspQryDeepQuote(*info);
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRspQryExchangeStateInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIExchangeStateInfo *info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "查询交易所时间状态信息返回值发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)// && sessionID == _sessionID)
	{
		LOG4CPLUS_DEBUG(_logger, "查询交易所时间状态信息: " << *info);
		//这里依照其他服务写法，将交易所状态交由MarketDataService处理，交易所时间在此处处理
		if (!TradingTimeManager::getInstance().setExchangeTimeOffset(translateEsunnyExchangeId(info->ExchangeNo), info->ExchangeTime, "%Y-%m-%d %H:%M:%S"))
		{
			LOG4CPLUS_ERROR(_logger, info->ExchangeNo << " time synchronization failed...");
		}
		OnRtnExchangeStateInfoEsunny(*info);
	}
	if (isLast == APIYNFLAG_YES)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isExchangeStateQueried = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL EsunnyService::OnRtnExchangeStateInfo(const TapAPIExchangeStateInfoNotice * info)
{
	OnRtnExchangeStateInfoEsunny(info->ExchangeStateInfo);
}

void TAP_CDECL EsunnyService::OnRtnReqQuoteNotice(const TapAPIReqQuoteNotice *info)
{
	//MarketDataService::getInstance().OnRtnReqQuoteNotice(info);

	LOG4CPLUS_DEBUG(_logger, "OnRtnReqQuoteNotice：" << *info);

	try
	{
		QuoteRequest quoteRequest;
		quoteRequest.exchangeId = translateEsunnyExchangeId(info->ExchangeNo);
		std::string instrumentId;
		switch (info->CommodityType)
		{
		case TAPI_COMMODITY_TYPE_OPTION:
			instrumentId = std::string(info->CommodityNo) + info->ContractNo + "-" + info->CallOrPutFlag + "-" + info->StrikePrice;
			break;
		case TAPI_COMMODITY_TYPE_FUTURES:
			instrumentId = std::string(info->CommodityNo) + info->ContractNo;
			break;
		default:
			return;
		}
		STRCPY(quoteRequest.instrumentId, instrumentId.c_str());
		STRCPY(quoteRequest.quoteRequestId, info->InquiryNo);
		STRCPY(quoteRequest.internalQuoteRequestId, quoteRequest.quoteRequestId);

		stringstream ss;
		if (info->UpdateTime[0] != 0)
		{
			time_t rawtime;
			time(&rawtime);
			ss << put_time(localtime(&rawtime), "%F ") << string(info->UpdateTime).substr(11);
		}
		else
		{
			auto exchangeTime = chrono::system_clock::to_time_t(TradingTimeManager::getInstance().getExchangeTime(quoteRequest.exchangeId));
			ss << put_time(localtime(&exchangeTime), "%F %T");
		}
		STRCPY(quoteRequest.exchangeTime, ss.str().c_str());

		MarketDataService::getInstance().onRtnForQuoteData(quoteRequest);
		
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因未知！");
	}
}

void TAP_CDECL EsunnyService::OnRspUpperChannelInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIUpperChannelInfo * info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspAccountRentInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIAccountRentInfo * info)
{
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL EsunnyService::OnRspSubmitUserLoginInfo(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPISubmitUserLoginRspInfo * info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "中继用户提交用户登录信息应答返回值发生异常: ErrorCode=" << errorCode << ", ErrorMessage=" << getInnerErrorMessage(errorCode));
	}
	if (info)
	{
		LOG4CPLUS_INFO(_logger, "中继用户提交用户登录信息应答返回信息: UserNo=" << info->UserNo);
	}
}

ReturnType EsunnyService::rawDeleteOrder(Order & order_) noexcept
{
	TapAPIOrderCancelReq order;
	STRCPY(order.OrderNo, order_.orderId);
	order.RefInt = order_.internalOrderId;
	STRCPY(order.RefString, to_string(order.RefInt).c_str());
	order.ServerFlag = order.OrderNo[0];
	auto result = _pTraderAPI->CancelOrder(&++_sessionID, &order);
	if (!result)
	{
		LOG4CPLUS_DEBUG(_logger, "创建rawDeleteOrderQuote: instrumentId=" << order_.instrumentId << ", OrderNo=" << order.OrderNo
			<< ", RefInt:" << order.RefString);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "失败rawDeleteOrderQuote: instrumentId=" << order_.instrumentId << ", OrderNo=" << order.OrderNo
			<< ", RefInt=" << order.RefInt << ", ErrorCode=" << result << ", ErrorMessage=" << getInnerErrorMessage(result));
		return DeletingOrderFailure;
	}
}

ReturnType EsunnyService::rawDeleteQuote(Quote & quote_) noexcept
{
	TapAPIOrderCancelReq order;
	STRCPY(order.OrderNo, quote_.quoteId);
	order.RefInt = quote_.internalQuoteId;
	STRCPY(order.RefString, to_string(order.RefInt).c_str());
	order.ServerFlag = order.OrderNo[0];
	auto result = _pTraderAPI->CancelOrder(&++_sessionID, &order);
	if (!result)
	{
		LOG4CPLUS_DEBUG(_logger, "创建rawDeleteOrderQuote: instrumentId=" << quote_.instrumentId << ", OrderNo=" << order.OrderNo
			<< ", RefInt:" << order.RefString);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "失败rawDeleteOrderQuote: instrumentId=" << quote_.instrumentId << ", OrderNo=" << order.OrderNo
			<< ", RefInt=" << order.RefString << ", ErrorCode=" << result << ", ErrorMessage=" << getInnerErrorMessage(result));
		return DeletingOrderFailure;
	}
}

ReturnType EsunnyService::rawSendOrder(Order & order_) noexcept
{
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	auto index = hashInstrumentId(order_.instrumentId);
	if (index < 0 || index >= instrumentsSize)
	{
		LOG4CPLUS_ERROR(_logger, "Unknown Instrument: " << order_);
		strcpy(order_.errorMessage, "Unknown Instrument");
		return SendingOrderFailure;
	}
	auto& instrument = instruments[index];
	TapAPINewOrder order;
	memset(&order, 0, sizeof(order));
	STRCPY(order.AccountNo, ESUNNY_USERNAME);
	if (instrument.exchangeId != ExchangeId::CZCE)
	{
		LOG4CPLUS_ERROR(_logger, "向易盛请求的并非郑商所单子: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的并非郑商所单子");
		return SendingOrderFailure;
	}
	else
	{
		STRCPY(order.ExchangeNo, "ZCE");
	}
	//此处默认instrumentId型如 SR909-P-4900
	auto& instrumentIdStr = order_.instrumentId;
	STRCPY(order.CommodityNo, instrumentIdStr.substr(0, 2).c_str());
	switch (instrument.instrumentType)
	{
	case InstrumentType::Futures:
		order.CommodityType = TAPI_COMMODITY_TYPE_FUTURES;
		order.CallOrPutFlag = TAPI_CALLPUT_FLAG_NONE;
		break;
	case InstrumentType::Options:
		order.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
		STRCPY(order.StrikePrice, instrumentIdStr.substr(8).c_str());
		switch (instrument.isCall)
		{
		case CallPutType::CALL:
			order.CallOrPutFlag = TAPI_CALLPUT_FLAG_CALL;
			break;
		case CallPutType::PUT:
			order.CallOrPutFlag = TAPI_CALLPUT_FLAG_PUT;
			break;
		default:
			LOG4CPLUS_ERROR(_logger, "向易盛请求的putcall种类超出预期: " << order_);
			strcpy(order_.errorMessage, "向易盛请求的putcall种类超出预期");
			return SendingOrderFailure;
		}
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的品种类型超出预期: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的品种类型超出预期");
		return SendingOrderFailure;
	}
	order.CallOrPutFlag2 = TAPI_CALLPUT_FLAG_NONE;
	STRCPY(order.ContractNo, instrumentIdStr.substr(2, 3).c_str());
	switch (order_.longShort)
	{
	case LongShort::LONG_:
		order.OrderSide = TAPI_SIDE_BUY;
		break;
	case LongShort::SHORT_:
		order.OrderSide = TAPI_SIDE_SELL;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的交易方向超出预期: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的交易方向超出预期");
		return SendingOrderFailure;
	}
	switch (order_.openClose)
	{
	case OPEN:
		order.PositionEffect = TAPI_PositionEffect_OPEN;
		break;
	case CLOSE:
	case FORCE_CLOSE:
		order.PositionEffect = TAPI_PositionEffect_COVER;
		break;
	case CLOSE_TODAY:
		order.PositionEffect = TAPI_PositionEffect_COVER_TODAY;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的开平种类超出预期: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的开平种类超出预期");
		return SendingOrderFailure;
	}
	order.PositionEffect2 = TAPI_PositionEffect_NONE;
	order.HedgeFlag = TAPI_HEDGEFLAG_T;
	order.HedgeFlag2 = TAPI_HEDGEFLAG_NONE;
	order.OrderQty = order_.volumeOriginalTotal;
	order.OrderSource = TAPI_ORDER_SOURCE_ESUNNY_API;
	switch (order_.orderType)
	{
	case LIMIT:
		order.OrderType = TAPI_ORDER_TYPE_LIMIT;
		break;
	case ANY:
		/*order.OrderType = TAPI_ORDER_TYPE_MARKET;
		break;*/
		LOG4CPLUS_ERROR(_logger, "向易盛请求的委托类型是市价单,不允许发出: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的委托类型是市价单,不允许发出");
		return SendingOrderFailure;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的委托类型超出预期: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的委托类型超出预期");
		return SendingOrderFailure;
	}
	order.OrderPrice = (double)order_.orderPrice / instrument.minTickMultiplier;
	switch (order_.matchCondition)
	{
	case GFD:
		order.TimeInForce = TAPI_ORDER_TIMEINFORCE_GFD;
		break;
	case FOK:
		order.TimeInForce = TAPI_ORDER_TIMEINFORCE_FOK;
		break;
	case FAK:
		order.TimeInForce = TAPI_ORDER_TIMEINFORCE_FAK;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的时间限定类型超出预期: " << order_);
		strcpy(order_.errorMessage, "向易盛请求的时间限定类型超出预期");
		return SendingOrderFailure;
	}
	order.OrderMinQty = 1;
	order.RefInt = order_.internalOrderId;

	if (order_.internalOrderId % 10000000 >= 9000000)
	{
		ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
	}

	STRCPY(order.RefString, to_string(order.RefInt).c_str());
	order.MarketLevel = TAPI_MARKET_LEVEL_1;
	order.TacticsType = TAPI_TACTICS_TYPE_NONE;
	order.TriggerCondition = TAPI_TRIGGER_CONDITION_NONE;
	order.TriggerPriceType = TAPI_TRIGGER_PRICE_NONE;
	order.IsRiskOrder = APIYNFLAG_NO;
	order.AddOneIsValid = APIYNFLAG_NO;
	order.FutureAutoCloseFlag = APIYNFLAG_NO;
	auto result = _pTraderAPI->InsertOrder(&++_sessionID, &order);
	if (!result)
	{
		LOG4CPLUS_DEBUG(_logger, "创建rawSendOrder: instrumentId=" << order_.instrumentId << ", " << order);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "失败rawSendOrder: instrumentId=" << order_.instrumentId
			<< ", ErrorCode=" << result << ", ErrorMessage=" << getInnerErrorMessage(result) << ", " << order);
		strcpy(order_.errorMessage, getInnerErrorMessage(result).c_str());
		return SendingOrderFailure;
	}
}

ReturnType EsunnyService::rawSendQuote(Quote & quote_) noexcept
{
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	auto index = hashInstrumentId(quote_.instrumentId);
	if (index < 0 || index >= instrumentsSize)
	{
		LOG4CPLUS_ERROR(_logger, "Unknown Instrument: " << quote_);
		strcpy(quote_.errorMessage, "Unknown Instrument");
		return SendingOrderFailure;
	}
	auto& instrument = instruments[index];
	TapAPINewOrder order;
	memset(&order, 0, sizeof(order));
	STRCPY(order.AccountNo, ESUNNY_USERNAME);
	if (instrument.exchangeId != ExchangeId::CZCE)
	{
		LOG4CPLUS_ERROR(_logger, "向易盛请求的并非郑商所单子: " << quote_);
		strcpy(quote_.errorMessage, "向易盛请求的并非郑商所单子");
		return SendingOrderFailure;
	}
	else
	{
		STRCPY(order.ExchangeNo, "ZCE");
	}
	//此处默认instrumentId型如 SR909-P-4900
	auto& instrumentIdStr = quote_.instrumentId;
	STRCPY(order.CommodityNo, instrumentIdStr.substr(0, 2).c_str());
	switch (instrument.instrumentType)
	{
	case InstrumentType::Futures:
		order.CommodityType = TAPI_COMMODITY_TYPE_FUTURES;
		order.CallOrPutFlag = TAPI_CALLPUT_FLAG_NONE;
		break;
	case InstrumentType::Options:
		order.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
		STRCPY(order.StrikePrice, instrumentIdStr.substr(8).c_str());
		switch (instrument.isCall)
		{
		case CallPutType::CALL:
			order.CallOrPutFlag = TAPI_CALLPUT_FLAG_CALL;
			break;
		case CallPutType::PUT:
			order.CallOrPutFlag = TAPI_CALLPUT_FLAG_PUT;
			break;
		default:
			LOG4CPLUS_ERROR(_logger, "向易盛请求的putcall种类超出预期: " << quote_);
			strcpy(quote_.errorMessage, "向易盛请求的putcall种类超出预期");
			return SendingOrderFailure;
		}
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的品种类型超出预期: " << quote_);
		strcpy(quote_.errorMessage, "向易盛请求的品种类型超出预期");
		return SendingOrderFailure;
	}
	order.CallOrPutFlag2 = TAPI_CALLPUT_FLAG_NONE;
	STRCPY(order.ContractNo, instrumentIdStr.substr(2, 3).c_str());
	order.OrderSide = TAPI_SIDE_NONE;
	order.OrderSource = TAPI_ORDER_SOURCE_ESUNNY_API;
	order.OrderType = TAPI_ORDER_TYPE_RSPQUOT;
	switch (quote_.bidOpenClose)
	{
	case OPEN:
		order.PositionEffect = TAPI_PositionEffect_OPEN;
		break;
	case CLOSE:
	case FORCE_CLOSE:
		order.PositionEffect = TAPI_PositionEffect_COVER;
		break;
	case CLOSE_TODAY:
		order.PositionEffect = TAPI_PositionEffect_COVER_TODAY;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的bid边开平种类超出预期: " << quote_);
		strcpy(quote_.errorMessage, "向易盛请求的bid边开平种类超出预期");
		return SendingOrderFailure;
	}
	order.OrderQty = quote_.bidVolumeOriginalTotal;
	order.OrderPrice = (double)quote_.bidOrderPrice / instrument.minTickMultiplier;
	order.HedgeFlag = TAPI_HEDGEFLAG_T;
	switch (quote_.askOpenClose)
	{
	case OPEN:
		order.PositionEffect2 = TAPI_PositionEffect_OPEN;
		break;
	case CLOSE:
	case FORCE_CLOSE:
		order.PositionEffect2 = TAPI_PositionEffect_COVER;
		break;
	case CLOSE_TODAY:
		order.PositionEffect2 = TAPI_PositionEffect_COVER_TODAY;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "向易盛请求的ask边开平种类超出预期: " << quote_);
		strcpy(quote_.errorMessage, "向易盛请求的ask边开平种类超出预期");
		return SendingOrderFailure;
	}
	order.OrderQty2 = quote_.askVolumeOriginalTotal;
	order.OrderPrice2 = (double)quote_.askOrderPrice / instrument.minTickMultiplier;
	order.HedgeFlag2 = TAPI_HEDGEFLAG_NONE;
	order.TimeInForce = TAPI_ORDER_TIMEINFORCE_GFD;
	order.OrderMinQty = 1;
	order.RefInt = quote_.internalQuoteId;

	if (quote_.internalQuoteId % 10000000 >= 9000000)
	{
		ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
	}

	STRCPY(order.RefString, to_string(order.RefInt).c_str());
	order.MarketLevel = TAPI_MARKET_LEVEL_1;
	order.TacticsType = TAPI_TACTICS_TYPE_NONE;
	order.TriggerCondition = TAPI_TRIGGER_CONDITION_NONE;
	order.TriggerPriceType = TAPI_TRIGGER_PRICE_NONE;
	STRCPY(order.InquiryNo, quote_.quoteRequestId);
	order.IsRiskOrder = APIYNFLAG_NO;
	order.AddOneIsValid = APIYNFLAG_NO;
	order.FutureAutoCloseFlag = APIYNFLAG_NO;
	auto result = _pTraderAPI->InsertOrder(&++_sessionID, &order);
	if (!result)
	{
		LOG4CPLUS_DEBUG(_logger, "创建rawSendQuote: instrumentId=" << quote_.instrumentId << ", " << order);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "失败rawSendQuote: instrumentId=" << quote_.instrumentId
			<< ", ErrorCode=" << result << ", ErrorMessage=" << getInnerErrorMessage(result) << ", " << order);
		strcpy(quote_.errorMessage, getInnerErrorMessage(result).c_str());
		return SendingOrderFailure;
	}
}

void EsunnyService::processSendingOrders(int k)
{
	try
	{
		while (_runningFlags[k] == true)
		{
			OrderQuoteExec orderQuoteExec;
			if (_riskControlModule.dequeue(orderQuoteExec))
			{
				visit([this](auto&& arg) {processOrderQuoteExec(arg); }, orderQuoteExec);
			}
			this_thread::sleep_for(1us);
		}
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny processSendingOrders Exception: " << e.what());
	}
	catch (const char *e)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny processSendingOrders Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Esunny processSendingOrders Exception: ...");
	}
}

void EsunnyService::processOrderQuoteExec(Order& order_)
{
	switch (order_.orderStatus)
	{
	case PENDING_DELETE:
		{
			ReturnType returnType = rawDeleteOrder(order_);
			if (returnType != Success)
			{
				order_.orderStatus = DELETE_FAILED;
				OrderService::getInstance().pushOrder(order_);
				_riskControlModule.enqueue(order_);
			}
		}
		break;
	case PENDING_ADD:
		{
			ReturnType returnType = rawSendOrder(order_);
			if (returnType != Success)
			{
				order_.orderStatus = INSERT_FAILED;
				OrderService::getInstance().pushOrder(order_);
				_riskControlModule.enqueue(order_);
			}
		}
		break;
	case INSERT_FAILED:
		OrderService::getInstance().pushOrder(order_);
		RiskControllerManager::getInstance().pushOrderQuote(order_);
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "Wrong status for sending to exchange....");
		break;
	}
}

void EsunnyService::processOrderQuoteExec(Quote& quote_)
{
	switch (quote_.quoteStatus)
	{
	case PENDING_DELETE:
		{
			ReturnType returnType = rawDeleteQuote(quote_);
			if (returnType != Success)
			{
				quote_.quoteStatus = DELETE_FAILED;
				quote_.bidOrderStatus = DELETE_FAILED;
				quote_.askOrderStatus = DELETE_FAILED;

				QuoteService::getInstance().pushQuote(quote_);
				_riskControlModule.enqueue(quote_);
			}
		}
		break;
	case PENDING_ADD:
		{
			ReturnType returnType = rawSendQuote(quote_);
			if (returnType != Success)
			{
				quote_.quoteStatus = INSERT_FAILED;
				quote_.bidOrderStatus = INSERT_FAILED;
				quote_.askOrderStatus = INSERT_FAILED;

				QuoteService::getInstance().pushQuote(quote_);
				_riskControlModule.enqueue(quote_);
			}
		}
		break;
	case INSERT_FAILED:
		QuoteService::getInstance().pushQuote(quote_);
		RiskControllerManager::getInstance().pushOrderQuote(quote_);
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "Wrong status for sending to exchange...");
		break;
	}
}

void EsunnyService::OnRtnExchangeStateInfoEsunny(const TapAPIExchangeStateInfo &ExchangeStateInfo)
{
	try
	{
		LOG4CPLUS_INFO(_logger, "OnRtnExchangeStateInfo: " << ExchangeStateInfo);
		ExchangeId exchangeId = translateEsunnyExchangeId(ExchangeStateInfo.ExchangeNo);
		InstrumentTradingStatus status = getTradingStatusEsunny(ExchangeStateInfo.TradingState);
		if (ExchangeStateInfo.CommodityNo[0] != 0)
		{
			MarketDataService::getInstance().setTradingStatus(ExchangeStateInfo.CommodityNo, exchangeId, status);
		}
		else
		{
			MarketDataService::getInstance().setTradingStatus(ExchangeStateInfo.CommodityNo, exchangeId, status);
		}
		if (InstrumentManager::getInstance().isReady())
		{
			Instrument* instruments = InstrumentManager::getInstance().getInstruments();
			int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

			if (ExchangeStateInfo.CommodityNo[0] != 0)
			{
				for (int i = 0; i < instrumentsSize; ++i)
				{
					Instrument& instrument = instruments[i];
					if (strcmp(instrument.underlyingId, ExchangeStateInfo.CommodityNo) == 0)
					{
						instrument.tradingStatus = status;
						LOG4CPLUS_INFO(_logger, "OnRtnExchangeStateInfo改变合约状态[InstrumentID=" << instrument.instrumentId << "|NewStatus=" << static_cast<int>(status) << "]");
					}
				}
			}
			else
			{
				for (int i = 0; i < instrumentsSize; ++i)
				{
					Instrument& instrument = instruments[i];
					if (instrument.exchangeId == exchangeId)
					{
						instrument.tradingStatus = status;
						LOG4CPLUS_INFO(_logger, "OnRtnExchangeStateInfo改变合约状态[InstrumentID=" << instrument.instrumentId << "|NewStatus=" << static_cast<int>(status) << "]");
					}
				}
			}
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnExchangeStateInfo合约状态处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnExchangeStateInfo合约状态处理出错！原因未知！");
	}
}

InstrumentTradingStatus EsunnyService::getTradingStatusEsunny(TAPITradingStateType status_)
{
	switch (status_)
	{
	case TAPI_TRADE_STATE_BID:
	case TAPI_TRADE_STATE_MATCH:
		return InstrumentTradingStatus::Auction;
	case TAPI_TRADE_STATE_CONTINUOUS:
		return InstrumentTradingStatus::Trading;
	case TAPI_TRADE_STATE_PAUSED:
		return InstrumentTradingStatus::MidBreak;
	case TAPI_TRADE_STATE_CLOSE:
	case TAPI_TRADE_STATE_DEALLAST:
		return InstrumentTradingStatus::Close;
	case TAPI_TRADE_STATE_READY:
		return InstrumentTradingStatus::MidBreak;
	default:
		return InstrumentTradingStatus::Unknown;
	}
}