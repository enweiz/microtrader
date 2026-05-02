#include "FTDCService.h"
#include "MarketDataService.h"
#include "OrderService.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "RiskControllerManager.h"
#include "TradingTimeManager.h"
#include "error.h"
#include "ClientService.h"

#include <atomic>
#include <chrono>
#include <sstream>

using namespace std;

static const int IDMULTIPLIER = 1000000;

// 交易所每秒发送请求数超过许可数
static string EXCHANGE_OVER_REQUEST_PER_SECOND_STR = "41:";

FTDCService& FTDCService::getInstance()
{
	static FTDCService instance;
	return instance;
}

FTDCService::FTDCService()
	: _currentTradeRetries(0), _requestId(0), _queryFinishFlag(false)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("FTDCService"));

    if (OMM_INFO_LOG_LEVEL == COUNTER_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    }
    else if (OMM_WARN_LOG_LEVEL == COUNTER_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    }
    else if (OMM_ERROR_LOG_LEVEL == COUNTER_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    }
    else if (OMM_FATAL_LOG_LEVEL == COUNTER_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    }
    else
    {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }

	_requestId = 0;

	_pTraderAPI = CThostFtdcTraderApi::CreateFtdcTraderApi(PATH_OF_LOCAL_FILES);
	_pTraderAPI->RegisterSpi(this);
	char address[CHAR_MEDIAN_SIZE];
	STRCPY(address, IP_ADDRESS_OF_TRADEFRONT);
	_pTraderAPI->RegisterFront(address);
	_pTraderAPI->SubscribePublicTopic(THOST_TERT_RESTART);
	_pTraderAPI->SubscribePrivateTopic(THOST_TERT_QUICK);

	//internalId初始值
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	_orderIdGeneratorStarter = ((ptm->tm_hour * 60 + ptm->tm_min) % 2130) * IDMULTIPLIER;
	orderIdGenerator = _orderIdGeneratorStarter;
    _ftdcOrderIdGenerator = _orderIdGeneratorStarter;
	LOG4CPLUS_WARN(_logger, "_ftdcOrderIdGenerator is " << _ftdcOrderIdGenerator << ", _orderIdGeneratorStarter is " << _orderIdGeneratorStarter);

}

FTDCService::~FTDCService()
{
	if(!_isStopOnUnexpectedExit)
	{
		// stop();
		release();
		cout << "FTDCService Stopped" << endl;
	}
}

bool FTDCService::stopOnUnexpectedExit()
{
	// stop();
	release();
    cout << "FTDCService Stopped" << endl;
	_isStopOnUnexpectedExit = true;
	return true;
}

void FTDCService::stop()
{
	try
	{
/*
#ifdef _USE_CTP_MINI2
		_runningFlags = false;
		if (_threads.joinable()) _threads.join();
#else
		for (int i = 0; i < MAX_SENDORDER_THREAD_FOR_FTDC; ++i)
		{
			_runningFlags[i] = false;
			if (_threads[i].joinable()) _threads[i].join();
		}
#endif
*/
		// InstrumentManager::getInstance().unregisterTradingPlatform(this);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Stop Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Stop Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Stop Exception: ...");
	}
}

void FTDCService::start()
{
	try
	{
		connectTraderFront();
		auth();
		loginTraderAccount();
#ifndef _USE_CTP_MINI2
		sendSettleConfirm();
#endif
		queryOrders();
		queryQuotes();
		if (!_queryOrderMap.empty() || !_queryQuoteVector.empty())
		{
			LOG4CPLUS_WARN(_logger, "ctp有留单. order：" << _queryOrderMap.size() << ", quote: " << _queryQuoteVector.size());
			cout << "ctp有留单. order：" << _queryOrderMap.size() << ", quote: " << _queryQuoteVector.size() << endl;

            // 需要手动撤留单，防止omm无法正常启动造成撤单数统计异常
			deleteOutOfControlOrders();
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "ctp无留单.");
		}
		queryAccountInformation();

		//querySettlementInformation();
		//queryTrades();
/*
#ifdef _USE_CTP_MINI2
		_runningFlags = true;
		_threads = thread(&FTDCService::processSendingOrders, this);
#else
		for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_FTDC; j++)
		{
			_runningFlags[j] = true;
			_threads[j] = thread(&FTDCService::processSendingOrders, this, j);
		}
#endif
*/
		InstrumentManager::getInstance().registerTradingPlatform(this);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: " << e.what());
		throw InternalErrorCode::FTDC_INIT_FAILURE;
	}
	catch (InternalErrorCode e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: " << e);
		throw InternalErrorCode::FTDC_INIT_FAILURE;
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: " << e);
		throw InternalErrorCode::FTDC_INIT_FAILURE;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: ...");
		throw InternalErrorCode::FTDC_INIT_FAILURE;
	}
}

void FTDCService::connectTraderFront()
{
	try
	{
		unique_lock<mutex> lck(_syncQueryMutex);
#ifdef _USE_CTP_MINI2
		_pTraderAPI->Init(1);
#else
		_pTraderAPI->Init();
#endif
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isTradeConnected; }))
		{
			cout << "ctp连接交易前置失败, 请求超时." << endl;
			LOG4CPLUS_ERROR(_logger, "连接交易前置失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "CTP连接成功, 版本号: " << _pTraderAPI->GetApiVersion());
		}
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "交易前置连接失败-" << e.what());
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
	catch (InternalErrorCode e)
	{
		LOG4CPLUS_ERROR(_logger, "交易前置连接失败-" << e);
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "交易前置连接失败");
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

void FTDCService::auth()
{
	try
	{
		CThostFtdcReqAuthenticateField req{};
		STRCPY(req.BrokerID, COMPANY_ID);
		STRCPY(req.UserID, INVESTOR_ID);
		STRCPY(req.UserProductInfo, PRODUCT_INFO.c_str());
		STRCPY(req.AuthCode, AUTH_CODE.c_str());
		STRCPY(req.AppID, APP_ID.c_str());
		int ret = _pTraderAPI->ReqAuthenticate(&req, _requestId++);
		unique_lock<mutex> lck(_syncQueryMutex);
		if (ret != 0)
		{
			LOG4CPLUS_ERROR(_logger, "登陆验证失败:" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
			return;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "登录验证请求已发送。");
		}
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isTradeAuthenticated; }))
		{
			LOG4CPLUS_ERROR(_logger, "登录验证请求失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "交易验证失败-" << e.what());
		throw e;
	}
	catch (...)
	{
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

void FTDCService::loginTraderAccount()
{
	try
	{
		if (++_currentTradeRetries > MAX_LOGGING_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger, "交易登录超最大尝试次数。");
			return;
		}
		CThostFtdcReqUserLoginField requ;
		memset(&requ, 0, sizeof(requ));
		STRCPY(requ.BrokerID, COMPANY_ID);
		STRCPY(requ.UserID, INVESTOR_ID);
		STRCPY(requ.Password, CTP_PASSWORD);
		int ret = _pTraderAPI->ReqUserLogin(&requ, _requestId++);
		unique_lock<mutex> lck(_syncQueryMutex);
		if (ret != 0)
		{
			LOG4CPLUS_ERROR(_logger, "交易登录失败-发送登录请求失败。" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
			return;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "交易登录请求已发送。");
		}
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isTradeLoggedIn; }))
		{
			LOG4CPLUS_ERROR(_logger, "登录请求失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "交易登录失败-" << e.what());
		throw e;
	}
	catch (...)
	{
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

void FTDCService::sendSettleConfirm()
{
#ifndef _USE_CTP_MINI2
	try
	{
		CThostFtdcSettlementInfoConfirmField confirmSettle;
		memset(&confirmSettle, 0, sizeof(confirmSettle));
		STRCPY(confirmSettle.BrokerID, COMPANY_ID);
		STRCPY(confirmSettle.InvestorID, INVESTOR_ID);
		unique_lock<mutex> lck(_syncQueryMutex);
		_pTraderAPI->ReqSettlementInfoConfirm(&confirmSettle, _requestId++);
        // TODO
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(30), [this] {return _isSettlementConfirmed; }))
		{
			LOG4CPLUS_ERROR(_logger, "确认结算单失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Confirm Settlement Exception: " << e.what());
		throw e;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Confirm Settlement Exception: ...");
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
#endif
}

void FTDCService::queryAccountInformation()
{
	try
	{
		CThostFtdcQryTradingAccountField queryAccount;
		memset(&queryAccount, 0, sizeof(queryAccount));
		STRCPY(queryAccount.BrokerID, COMPANY_ID);
		STRCPY(queryAccount.InvestorID, INVESTOR_ID);
		unique_lock<mutex> lck(_syncQueryMutex);
		int ret = _pTraderAPI->ReqQryTradingAccount(&queryAccount, _requestId++);
		if(ret != 0)
        {
            LOG4CPLUS_ERROR(_logger, "查询账户资金失败, ret=" << ret);
        }
        //if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isAccountQueried; }))
		//{
		//	LOG4CPLUS_ERROR(_logger, "查询账户资金失败, 请求超时.");
		//	throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		//}
		//this_thread::sleep_for(1s);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Account Exception: " << e.what());
		throw e;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Account Exception: ...");
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

void FTDCService::queryOrders()
{
	try
	{
		_isOrderQueried = false;
		_orderQueryCount = 0;
		_queryOrderMap.clear();

		LOG4CPLUS_WARN(_logger, "ctp开始查询order订单...");
		cout << "ctp开始查询order订单..." << endl;

		CThostFtdcQryOrderField queryOrder = { 0 };
		STRCPY(queryOrder.BrokerID, COMPANY_ID);
		STRCPY(queryOrder.InvestorID, INVESTOR_ID);
		_pTraderAPI->ReqQryOrder(&queryOrder, _requestId++);
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(20), [this] {return _isOrderQueried; }))
		{
			LOG4CPLUS_ERROR(_logger, "查询order订单失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "查询order订单成功, 查到订单：" << _orderQueryCount);
		}
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "order订单请求失败: " << e.what());
		throw e;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "order订单请求失败: ...");
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

void FTDCService::queryQuotes()
{
	try
	{
		_isQuoteQueried = false;
		_quoteQueryCount = 0;
		_queryQuoteVector.clear();

		LOG4CPLUS_WARN(_logger, "ctp开始查询quote订单...");
		cout << "ctp开始查询quote订单..." << endl;

		CThostFtdcQryQuoteField queryQuote = { 0 };
		STRCPY(queryQuote.BrokerID, COMPANY_ID);
		STRCPY(queryQuote.InvestorID, INVESTOR_ID);
		_pTraderAPI->ReqQryQuote(&queryQuote, _requestId++);
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(20), [this] {return _isQuoteQueried; }))
		{
			LOG4CPLUS_ERROR(_logger, "查询quote订单失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "查询quote订单成功, 查到订单：" << _quoteQueryCount);
		}
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "quote订单请求失败: " << e.what());
		throw e;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "quote订单请求失败: ...");
		throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
	}
}

/*
void FTDCService::querySettlementInformation()
{
	try
	{
		CThostFtdcQrySettlementInfoField querySettlement;
		memset(&querySettlement, 0, sizeof(querySettlement));
		STRCPY(querySettlement.BrokerID, COMPANY_ID);
		STRCPY(querySettlement.InvestorID, INVESTOR_ID);
		//STRCPY(querySettlement.TradingDay, "20180528");
		unique_lock<mutex> lck(_syncQueryMutex);
		_pTraderAPI->ReqQrySettlementInfo(&querySettlement, _requestId++);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isSettlementQueried; }))
		{
			LOG4CPLUS_ERROR(_logger, "查询账户结算单失败, 请求超时.");
			throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
		}
		this_thread::sleep_for(1s);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: ...");
	}
}
*/

void FTDCService::queryTrades()
{
	try
	{
		CThostFtdcQryTradeField queryTrade;
		memset(&queryTrade, 0, sizeof(queryTrade));
		STRCPY(queryTrade.BrokerID, COMPANY_ID);
		STRCPY(queryTrade.InvestorID, INVESTOR_ID);
		STRCPY(queryTrade.ExchangeID, "SHFE");
		//STRCPY(queryTrade.InstrumentID, "cu1807C47000");
		STRCPY(queryTrade.TradeTimeStart, "20180604");
		STRCPY(queryTrade.TradeTimeEnd, "20180605");

		_pTraderAPI->ReqQryTrade(&queryTrade, _requestId++);
		this_thread::sleep_for(100s);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Trade Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Trade Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Query Trade Exception: ...");
	}
}

void FTDCService::logoutTradeFront()
{
	try
	{
		if (_isTradeLoggedIn)
		{
			CThostFtdcUserLogoutField requ;
			memset(&requ, 0, sizeof(requ));
			STRCPY(requ.BrokerID, COMPANY_ID);
			STRCPY(requ.UserID, INVESTOR_ID);
			if (int ret = _pTraderAPI->ReqUserLogout(&requ, _requestId++))
			{
				LOG4CPLUS_ERROR(_logger, "交易登出失败-发送连接请求失败" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
			}
			else
			{
				LOG4CPLUS_WARN(_logger, "交易登出请求已发送。");
			}
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "不用登出交易-未连接交易前置。");
		}
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Trade Login Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Trade Login Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Trade Login Exception: ...");
	}
}

bool FTDCService::canHandle(Instrument const& instrument_)
{
	//TODO:以下逻辑可能不对
	if (instrument_.exchangeId == CFFEX
		|| instrument_.exchangeId == SHFE
		|| instrument_.exchangeId == DCE
		|| instrument_.exchangeId == INE
		|| instrument_.exchangeId == CZCE
		|| instrument_.exchangeId == GFEX)
	{
		return true;
	}
	return false;
}

// 在委托回报线程调用
void FTDCService::pushOrder(CThostFtdcOrderField* pOrder)
{
	OMM_LOG_INFO(_logger, *pOrder);
	try
	{
		OrderFeed orderResponse;
		switch (pOrder->OrderSubmitStatus)
		{
            case THOST_FTDC_OSS_InsertRejected:
                orderResponse.orderStatus = INSERT_FAILED;
                break;
            case THOST_FTDC_OSS_CancelRejected:
                orderResponse.orderStatus = DELETE_FAILED;
                break;
            default:
                switch (pOrder->OrderStatus)
                {
                    case THOST_FTDC_OST_AllTraded:
                        orderResponse.orderStatus = FILLED;
                        break;
                    case THOST_FTDC_OST_NoTradeQueueing:
                    case THOST_FTDC_OST_PartTradedQueueing:
                        orderResponse.orderStatus = EXCHANGE_ORDER;
                        break;
                    case THOST_FTDC_OST_Canceled:
                    case THOST_FTDC_OST_PartTradedNotQueueing:
                        orderResponse.orderStatus = DELETED;
                        break;
                    case THOST_FTDC_OST_Unknown:
                    {
                        // 记录柜台应答时间，直接return
                        GatewayCreateOrderResponse rsp;
                        rsp.rejectReason = RejectReason::CounterSuccess;
                        rsp.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
                        OrderService::getInstance().pushMessage(rsp);
                    }
                    default:
                        return;
                }
                break;
		}
        // strcpy(orderResponse.instrumentId, pOrder->InstrumentID);
		orderResponse.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
        orderResponse.longShort = pOrder->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;
		switch (orderResponse.orderStatus)
		{
            case DELETED:
                orderResponse.volumeTotal = 0;
                break;
            default:
                orderResponse.volumeTotal = pOrder->VolumeTotal;
                break;
		}
		orderResponse.volumeTraded = pOrder->VolumeTraded;
		orderResponse.price = pOrder->LimitPrice;
		STRCPY(orderResponse.errorMessage, gb2312ToUtf8(pOrder->StatusMsg).c_str());

        if (orderResponse.errorMessage[0] != '\0') {
            if (strncmp(EXCHANGE_OVER_REQUEST_PER_SECOND_STR.c_str(), orderResponse.errorMessage, EXCHANGE_OVER_REQUEST_PER_SECOND_STR.size()) == 0) {
		        orderResponse.errId = TradingError::EXCHANGE_OVER_REQUEST_PER_SECOND;
			    LOG4CPLUS_ERROR(_logger, "errorMessage异常, set errid: " << orderResponse.errId);
            }
        }

		OrderService::getInstance().pushMessage(orderResponse);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析委托回报失败" << LEVEL_2_DELIMINATOR << "CThostFtdcOrderField" << LEVEL_3_DELIMINATOR << *pOrder);
	}
}

void FTDCService::pushOrder(CThostFtdcInputOrderActionField* pOrder, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
		OrderFeed orderResponse;
		orderResponse.orderStatus = DELETE_FAILED;
		orderResponse.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
		orderResponse.price = pOrder->LimitPrice;
		STRCPY(orderResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
		orderResponse.errId = static_cast<TradingError>(pRspInf->ErrorID);
		OrderService::getInstance().pushMessage(orderResponse);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrderAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputOrderActionField" << LEVEL_3_DELIMINATOR << *pOrder << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrderAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputOrderActionField" << LEVEL_3_DELIMINATOR << *pOrder << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushOrder(CThostFtdcOrderActionField* pOrder, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
		OrderFeed orderResponse;
		orderResponse.orderStatus = DELETE_FAILED;
		orderResponse.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
		orderResponse.price = pOrder->LimitPrice;
		STRCPY(orderResponse.errorMessage, gb2312ToUtf8(pOrder->StatusMsg).c_str());
		orderResponse.errId = static_cast<TradingError>(pRspInf->ErrorID);
		OrderService::getInstance().pushMessage(orderResponse);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrderAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputOrderActionField" << LEVEL_3_DELIMINATOR << *pOrder << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrderAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputOrderActionField" << LEVEL_3_DELIMINATOR << *pOrder << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushOrder(CThostFtdcInputOrderField* pOrder, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
		OrderFeed orderResponse;
        // strcpy(orderResponse.instrumentId, pOrder->InstrumentID);
		orderResponse.orderStatus = INSERT_FAILED;
		orderResponse.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
		// instrumentId和openClose是可以注释掉的
        orderResponse.longShort = pOrder->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;
		orderResponse.price = pOrder->LimitPrice;
		STRCPY(orderResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
		orderResponse.errId = static_cast<TradingError>(pRspInf->ErrorID);
		OrderService::getInstance().pushMessage(orderResponse);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrder失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputOrderField" << LEVEL_3_DELIMINATOR << *pOrder
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputOrder失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputOrderField" << LEVEL_3_DELIMINATOR << *pOrder
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushTrade(CThostFtdcTradeField* pTrade)
{
	static std::atomic<uint64_t> uniqueTradeIdForToday(0);
	try
	{
		TradeFeed tradeResponse;

		char timeString[CHAR_SMALL_SIZE];
		timeString[6] = '\0';
		timeString[0] = pTrade->TradeTime[0];
		timeString[1] = pTrade->TradeTime[1];
		timeString[2] = pTrade->TradeTime[3];
		timeString[3] = pTrade->TradeTime[4];
		timeString[4] = pTrade->TradeTime[6];
		timeString[5] = pTrade->TradeTime[7];
		auto updateTime = atoll(timeString);
#ifdef _USE_CTP_MINI2
		auto updateDate = atoll(pTrade->TradeDate);
#else
		auto updateDate = atoll(pTrade->TradingDay);
#endif
		tradeResponse.tradeTime = updateDate * 1000000 + updateTime;
		tradeResponse.tradeId = tradeResponse.tradeTime * 1000 + ((uniqueTradeIdForToday++) % 1000);
		// 从权益迁移过来的逻辑 对instrumentId进行赋值
		strcpy(tradeResponse.instrumentId, pTrade->InstrumentID);
        STRCPY(tradeResponse.exchangeTradeId, pTrade->TradeID);

		tradeResponse.internalId = atoi(pTrade->OrderRef) - _ftdcOrderIdGenerator;
        tradeResponse.longShort = pTrade->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;

		// 从权益迁移过来的逻辑 用于计算openClose
        // switch(pTrade->OffsetFlag)
        // {
        //    case THOST_FTDC_OF_Open:
        //        tradeResponse.openClose = OPEN;
        //        break;
        //    case THOST_FTDC_OF_Close:
        //    case THOST_FTDC_OF_CloseYesterday:
        //        tradeResponse.openClose = CLOSE;
        //        break;
        //    case THOST_FTDC_OF_ForceClose:
        //        tradeResponse.openClose = FORCE_CLOSE;
        //        break;
        //    case THOST_FTDC_OF_CloseToday:
        //        tradeResponse.openClose = CLOSE_TODAY;
        //        break;
        //    default:
        //       tradeResponse.openClose = OPEN_CLOSE_UNINITIALIZED; 
        //        break;
        // }
		tradeResponse.volume = pTrade->Volume;
		tradeResponse.price = pTrade->Price;
        tradeResponse.exchangeId = translateCtpExchangeId(pTrade->ExchangeID);
		OrderService::getInstance().pushMessage(tradeResponse);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析成交回报失败" << LEVEL_2_DELIMINATOR << "CThostFtdcTradeField" << LEVEL_3_DELIMINATOR << *pTrade);
	}
}

void FTDCService::release()
{
	try
	{
		logoutTradeFront();

		// 释放交易接口
		if (_pTraderAPI)
		{
			_pTraderAPI->RegisterSpi(NULL);
			_pTraderAPI->Release();
			_pTraderAPI = NULL;
		}
		LOG4CPLUS_ERROR(_logger, "FTDC服务已释放！");
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Release Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Release Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC Release Exception: ...");
	}
}

/****************************************************
  以下TraderSPI实现
 ***************************************************/
void FTDCService::OnFrontConnected()
{
	try
	{
		LOG4CPLUS_WARN(_logger, "交易前置连接成功。");
		unique_lock<mutex> lck(_syncQueryMutex);
		_isTradeConnected = true;
		_queryConditionVariable.notify_all();

		// 此处不释放lock因为登录失败会导致前置断开再重连从而再次登录直到成功，只要标志位是false即可
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnFrontConnected Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnFrontConnected Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnFrontConnected Exception: ...");
	}
}

void FTDCService::OnFrontDisconnected(int nReason)
{
	switch (nReason)
	{
        case 0x1001:
            cout << "交易前置断开-网络读失败." << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-网络读失败.");
            break;
        case 0x1002:
            cout << "交易前置断开-网络写失败." << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-网络写失败.");
            break;
        case 0x2001:
            cout << "交易前置断开-接收心跳超时." << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-接收心跳超时.");
            break;
        case 0x2002:
            cout << "交易前置断开-发送心跳失败." << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-发送心跳失败.");
            break;
        case 0x2003:
            cout << "交易前置断开-收到错误报文." << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-收到错误报文.");
            break;
        default:
            cout << "交易前置断开-" << nReason << endl;
            LOG4CPLUS_ERROR(_logger, "交易前置断开-" << nReason);
            break;
	}
	_isTradeConnected = false;
    ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
}

void FTDCService::OnHeartBeatWarning(int nTimeLapse)
{
	// 此函数已禁
}

void FTDCService::OnRspAuthenticate(CThostFtdcRspAuthenticateField* pRspAuthenticateField, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	try
	{
		if (pRspInfo->ErrorID)
		{
			cout << "交易验证失败:"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << endl;
			LOG4CPLUS_ERROR(_logger, "交易验证失败:"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "交易认证成功.");
			unique_lock<mutex> lck(_syncQueryMutex);
			_isTradeAuthenticated = true;
			_queryConditionVariable.notify_all();
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnRspAuthenticate Exception: " << e.what());
	}
}

void FTDCService::OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	try
	{
		if (pRspInfo->ErrorID)
		{
			cout << "交易登录错误"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << endl;
			LOG4CPLUS_ERROR(_logger, "交易登录错误"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "交易登录成功["
				<< LEVEL_2_DELIMINATOR << "日期" << LEVEL_3_DELIMINATOR << pRspUserLogin->TradingDay
				<< LEVEL_2_DELIMINATOR << "时间" << LEVEL_3_DELIMINATOR << pRspUserLogin->LoginTime
				<< LEVEL_2_DELIMINATOR << "资金账号" << LEVEL_3_DELIMINATOR << pRspUserLogin->UserID
				<< LEVEL_2_DELIMINATOR << "FrontID" << LEVEL_3_DELIMINATOR << pRspUserLogin->FrontID
				<< LEVEL_2_DELIMINATOR << "SessionID" << LEVEL_3_DELIMINATOR << pRspUserLogin->SessionID
				<< LEVEL_2_DELIMINATOR << "MaxOrderRef" << LEVEL_3_DELIMINATOR << pRspUserLogin->MaxOrderRef
				<< LEVEL_2_DELIMINATOR << "CFEX Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->FFEXTime
				<< LEVEL_2_DELIMINATOR << "DCE Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->DCETime
				<< LEVEL_2_DELIMINATOR << "CZCE Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->CZCETime
				<< LEVEL_2_DELIMINATOR << "SHFE Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->SHFETime
				<< LEVEL_2_DELIMINATOR << "INE Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->INETime
#ifdef _USE_CTP
                << LEVEL_2_DELIMINATOR << "GFEX Time" << LEVEL_3_DELIMINATOR << pRspUserLogin->GFEXTime
#endif
				<< "]");
			if (pRspUserLogin->MaxOrderRef[0] == '\0')
			{
				//orderIdGenerator = 0;
                //_orderIdGeneratorStarter = 0;
			    LOG4CPLUS_WARN(_logger, "MaxOrderRef is NULL");
			}
			else
			{
                uint64_t maxOrderRef = std::stoi(pRspUserLogin->MaxOrderRef);
                if (maxOrderRef > orderIdGenerator)
                {
				    orderIdGenerator = maxOrderRef;
                    _orderIdGeneratorStarter = orderIdGenerator;
                }
			    LOG4CPLUS_WARN(_logger, "orderIdGenerator=" << orderIdGenerator);
			}
			//quoteIdGenerator = std::stoi(pRspUserLogin->MaxOrderRef) + 1000000;
			_frontID = pRspUserLogin->FrontID;
			_sessionID = pRspUserLogin->SessionID;
			_liveThreads++;

			//这里注意在零点左右，有可能出现查询得到的时间是本交易日零点后时间，而本地日期是前一日的情形，此时会导致得到时间修正多一天，但此情形仅发生在本地时间相比交易所时间极慢的时候，特别是对期权而言最晚十一点半收盘意味着半个小时的保护
			time_t rawtime;
			time(&rawtime);
			auto utcInfo = localtime(&rawtime);
			char todayString[CHAR_SMALL_SIZE];
			strftime(todayString, CHAR_SMALL_SIZE, "%Y%m%d", utcInfo);

			unique_lock<mutex> lck(_syncQueryMutex);
			_isTradeLoggedIn = true;
			_queryConditionVariable.notify_all();
			stringstream ss;
			ss << todayString << " " << pRspUserLogin->FFEXTime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(CFFEX, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "CFFEX time synchronization failed...");
			}
			ss.str("");
			ss << todayString << " " << pRspUserLogin->DCETime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(DCE, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "DCE time synchronization failed...");
			}
			ss.str("");
			ss << todayString << " " << pRspUserLogin->CZCETime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(CZCE, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "CZCE time synchronization failed...");
			}
			ss.str("");
			ss << todayString << " " << pRspUserLogin->SHFETime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(SHFE, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "SHFE time synchronization failed...");
			}
			ss.str("");
			ss << todayString << " " << pRspUserLogin->INETime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(INE, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "INE time synchronization failed...");
			}
#ifdef _USE_CTP
			ss.str("");
			ss << todayString << " " << pRspUserLogin->GFEXTime;
			if (!TradingTimeManager::getInstance().setExchangeTimeOffset(GFEX, ss.str(), "%Y%m%d %H:%M:%S"))
			{
				LOG4CPLUS_ERROR(_logger, "GFEX time synchronization failed...");
			}
#endif
		}
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: " << e.what());
	}
	catch (const char* e)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: " << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: ...");
	}
}

void FTDCService::OnRspUserLogout(CThostFtdcUserLogoutField* pUserLogout, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "交易登出错误"
			<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "交易登出"
			<< LEVEL_2_DELIMINATOR << "资金账号" << LEVEL_3_DELIMINATOR << pUserLogout->UserID);
		_isTradeLoggedIn = false;
	}
	_liveThreads--;
}

void FTDCService::OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	cout << "交易请求错误"
		<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
		<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << '}' << endl;
	LOG4CPLUS_ERROR(_logger, "交易请求错误"
		<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
		<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << '}');
    if (TradingError::NEED_RETRY == static_cast<TradingError>(pRspInfo->ErrorID))
    {   // 查询未就绪 error
		ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }
}

///报单被交易核心拒绝
void FTDCService::OnRspOrderInsert(CThostFtdcInputOrderField* pInputOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "报单被交易核心拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputOrder
		);
		pushOrder(pInputOrder, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspOrderInsert Error: pInputOrder or pRspInfo is nullptr.");
	}
}

///报单被交易所拒绝
void FTDCService::OnErrRtnOrderInsert(CThostFtdcInputOrderField* pInputOrder, CThostFtdcRspInfoField* pRspInfo)
{
	if (pInputOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "报单被交易所拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputOrder
		);
		pushOrder(pInputOrder, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnErrRtnOrderInsert Error: pInputOrder or pRspInfo is nullptr.");
	}
}

///撤单被交易核心拒绝
void FTDCService::OnRspOrderAction(CThostFtdcInputOrderActionField* pInputOrderAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputOrderAction != nullptr && pRspInfo != nullptr)
	{
		if (pInputOrderAction->FrontID != _frontID || pInputOrderAction->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "回报非本Session所有[" << *pInputOrderAction << "]");
			return;
		}
		LOG4CPLUS_ERROR(_logger, "撤单被交易核心拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputOrderAction);
		pushOrder(pInputOrderAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspOrderAction Error: pInputOrderAction or pRspInfo is nullptr.");
	}
}

///撤单被交易所拒绝
void FTDCService::OnErrRtnOrderAction(CThostFtdcOrderActionField* pOrderAction, CThostFtdcRspInfoField* pRspInfo)
{
	if (pOrderAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "撤单被交易所拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << "ResponseInfo" << LEVEL_3_DELIMINATOR << *pOrderAction);
		if (pOrderAction->FrontID != _frontID || pOrderAction->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "回报非本Session所有[" << *pOrderAction << "]");
			return;
		}
		pushOrder(pOrderAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspOrderAction Error: pOrderAction or pRspInfo is nullptr.");
	}
}

void FTDCService::OnRtnOrder(CThostFtdcOrderField* pOrder)
{
	if (pOrder != nullptr)
	{
		if (pOrder->FrontID != _frontID || pOrder->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "回报非本Session所有[" << *pOrder << "]");

            OrderFeed orderResponse;
            switch (pOrder->OrderSubmitStatus)
            {
                case THOST_FTDC_OSS_InsertRejected:
                    break;
                case THOST_FTDC_OSS_CancelRejected:
                    break;
                default:
                    switch (pOrder->OrderStatus)
                    {
                        case THOST_FTDC_OST_Canceled:
                        case THOST_FTDC_OST_PartTradedNotQueueing:
                        {
                            // quote的2个order回报也会进来
                            OverdueFeed feed;
                            STRCPY(feed.instrumentId, pOrder->InstrumentID);
                            feed.internalId = atoi(pOrder->OrderRef) - _ftdcOrderIdGenerator;
                            OrderService::getInstance().pushMessage(feed);
                            LOG4CPLUS_WARN(_logger, "DELETED out control order internalId:" << feed.internalId <<
                                    " Reference: " << pOrder->OrderRef <<
                                    " insid: " << pOrder->InstrumentID);
                        }
                            break;
                        default:
                            break;
                    }
                    break;
            }
			return;
		}
		pushOrder(pOrder);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnOrder Error: pOrder is nullptr.");
	}
}

void FTDCService::OnRtnTrade(CThostFtdcTradeField* pTrade)
{
	if (pTrade != nullptr)
	{
		pushTrade(pTrade);
		OMM_LOG_INFO(_logger, *pTrade);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnTrade Error: pTrade is nullptr.");
	}
}

void FTDCService::OnRspQryInstrument(CThostFtdcInstrumentField* pInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInstrument != nullptr)
	{
        LOG4CPLUS_WARN(_logger, "InstrumentID=" << pInstrument->InstrumentID
                << "|ProductID=" << pInstrument->ProductID
                << "|ProductClass=" << pInstrument->ProductClass
                << "|UnderlyingInstrID" << pInstrument->UnderlyingInstrID);
        if (pInstrument->IsTrading)
		{
			Instrument instrument;
			instrument.platformId = FTDC;
			//合约名称
			STRCPY(instrument.instrumentName, gb2312ToUtf8(pInstrument->InstrumentName).c_str());
			//合约代码
			STRCPY(instrument.instrumentId, pInstrument->InstrumentID);
			//最小Tick
			instrument.minimumTick = pInstrument->PriceTick;
			//交易所
			instrument.exchangeId = translateCtpExchangeId(pInstrument->ExchangeID);
			//合约乘数
			instrument.instrumentMultiplier = pInstrument->VolumeMultiple;
            switch (pInstrument->ProductClass)
			{
			case THOST_FTDC_PC_Futures:
				instrument.instrumentType = InstrumentType::Futures;
				instrument.strike = NAN;
				instrument.isCall = NOT_APPLICABLE;
				break;
			case THOST_FTDC_PC_Options:
				instrument.instrumentType = InstrumentType::Options;
				instrument.strike = pInstrument->StrikePrice;
				instrument.isCall = pInstrument->OptionsType == THOST_FTDC_CP_CallOptions ? CALL : PUT;
				break;
			case THOST_FTDC_PC_Combination:
				instrument.instrumentType = InstrumentType::Combinations;
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			case THOST_FTDC_PC_Spot:
				instrument.instrumentType = InstrumentType::Stock;
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			case THOST_FTDC_PC_EFP:
				instrument.instrumentType = InstrumentType::EFP;
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			case THOST_FTDC_PC_SpotOption:
				instrument.instrumentType = InstrumentType::Options;
				instrument.strike = pInstrument->StrikePrice;
				instrument.isCall = pInstrument->OptionsType == THOST_FTDC_CP_CallOptions ? CALL : PUT;
				break;
			default:
				instrument.instrumentType = InstrumentType::Unknown;
				instrument.strike = 0;
				instrument.isCall = NOT_APPLICABLE;
				break;
			}
			//到期日
			if (pInstrument->ExpireDate[0] != '\0')
				instrument.expDate = intDateToExpiryDate(stoi(pInstrument->ExpireDate));

			//标的代码
			string underlyingId = instrument.instrumentId;
			smatch m;
			regex_search(underlyingId, m, _underlyingAssetRegex);
			if (m[1].length() != 0)
				STRCPY(instrument.underlyingId, m[1].str().c_str());
			else
				STRCPY(instrument.underlyingId, m[0].str().c_str());
			_queryInstrumentsVector.push_back(instrument);
		}
	}
	if (bIsLast)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
	else
	{
		_queryFinishFlag = false;
	}
}

void FTDCService::OnRspQryInvestorPosition(CThostFtdcInvestorPositionField* pPosition, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "查询持仓回调错误[ErrorId=" << pRspInfo->ErrorID << LEVEL_2_DELIMINATOR << "ErrorMsg=" << gb2312ToUtf8(pRspInfo->ErrorMsg));
		return;
	}
	if (pPosition)
	{
		// OMM_LOG_INFO(_logger, "查询持仓回调OnRspQryInvestorPosition：" << *pPosition);

		PositionInfo& position = _queryPositionsMap[pPosition->InstrumentID];
		position.instrumentId = string(pPosition->InstrumentID);
		switch (pPosition->PosiDirection)
		{
		case THOST_FTDC_PD_Long:
			position.longPosition += pPosition->Position;
			//position.longPosition = pPosition->OpenVolume - pPosition->CloseVolume;
			position.todayLongPosition += pPosition->TodayPosition;
			position.longExerciseFrozen += pPosition->StrikeFrozen;
			break;
		case THOST_FTDC_PD_Short:
			position.shortPosition += pPosition->Position;
			//position.shortPosition = pPosition->OpenVolume - pPosition->CloseVolume;
			position.todayShortPosition += pPosition->TodayPosition;
			position.shortExerciseFrozen += pPosition->StrikeFrozen;
			break;
		default:
			break;
		}
		position.preSettlePrice = pPosition->PreSettlementPrice;
	}
	if (bIsLast)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_queryFinishFlag = true;
		_queryConditionVariable.notify_all();
	}
	else
	{
		_queryFinishFlag = false;
	}
}

#ifndef _USE_CTP_MINI2
void FTDCService::OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField* pSettlementInfoConfirm, CThostFtdcRspInfoField* pRspInfo,
	int nRequestID, bool bIsLast)
{
	if (pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "投资者结算确认错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
	}
	else
	{
		OMM_LOG_INFO(_logger, "投资者结算确认成功[" << "AccountId=" << pSettlementInfoConfirm->AccountID << "]");
		unique_lock<mutex> lck(_syncQueryMutex);
		_isSettlementConfirmed = true;
		_queryConditionVariable.notify_all();
	}
}
#endif


void FTDCService::OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField* pInstrumentStatus)
{
	OnRtnInstrumentStatusCtp(*pInstrumentStatus);
}

void FTDCService::OnRspQryTradingAccount(CThostFtdcTradingAccountField* pTradingAccount, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
#ifdef _USE_CTP_MINI2
	if (bIsLast) return;
#endif
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "查询账户资金错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
        return;
	}
    else
	{
		//LOG4CPLUS_INFO(_logger, "查询账户资金成功-");
		LOG4CPLUS_WARN(_logger, "查询账户资金成功[" << setiosflags(ios::fixed) << setprecision(2)
			<< "AccountID=" << pTradingAccount->AccountID
			<< ", 前账户权益" << pTradingAccount->PreBalance << ", 账户权益" << pTradingAccount->Balance
			<< ", 当前保证金=" << pTradingAccount->CurrMargin << ", 手续费=" << pTradingAccount->Commission
			<< ", 当前交易所保证金=" << pTradingAccount->ExchangeMargin << ", 手续费=" << pTradingAccount->Commission
			<< ", 可用资金=" << pTradingAccount->Available << ", 可取资金=" << pTradingAccount->WithdrawQuota
			<< ", 资金差额=" << pTradingAccount->CashIn
			<< ", 持仓盈亏=" << pTradingAccount->PositionProfit << ", 平仓盈亏=" << pTradingAccount->CloseProfit);
		//unique_lock<mutex> lck(_syncQueryMutex);
		_isAccountQueried = true;
		//_queryConditionVariable.notify_all();
        AccountField accountField;
        accountField.exchangeMargin = pTradingAccount->CurrMargin;
        accountField.commission = pTradingAccount->Commission;
        accountField.available = pTradingAccount->Available;
        accountField.closeProfit = pTradingAccount->CloseProfit;
        accountField.positionProfit = pTradingAccount->PositionProfit;
        accountField.updateTime = getNowTimeNs();
        InstrumentManager::getInstance().setAccountAsset(accountField);
    }
}

/*
void FTDCService::OnRspQrySettlementInfo(CThostFtdcSettlementInfoField* pSettlementInfo, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	static int count = 0;
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "查询账户结算错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
	}
	else if (pSettlementInfo)
	{
#ifdef _USE_CTP_MINI2
		LOG4CPLUS_INFO(_logger, "查询账户结算成功[" << fixed << "AccountID=" << pSettlementInfo->InvestorID
			<< "|TradingDay=" << pSettlementInfo->TradingDay << "|Content=" << pSettlementInfo->Content);
#else
		LOG4CPLUS_INFO(_logger, "查询账户结算成功[" << fixed << "AccountID=" << pSettlementInfo->AccountID
			<< "|TradingDay=" << pSettlementInfo->TradingDay << "|Content=" << pSettlementInfo->Content);
#endif
		++count;
	}
	if (bIsLast)
	{
		LOG4CPLUS_ERROR(_logger, "查询账户结算完成, 共查到" << count << "条结果.");
		unique_lock<mutex> lck(_syncQueryMutex);
		_isSettlementQueried = true;
		_queryConditionVariable.notify_all();
	}
}
*/

ReturnType FTDCService::rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept
{
	CThostFtdcInputOrderActionField order;
	memset(&order, 0, sizeof(order));
	STRCPY(order.BrokerID, COMPANY_ID);
	STRCPY(order.InvestorID, INVESTOR_ID);
	if (!req_.pInstrument) return DeletingOrderFailure;
    strcpy(order.InstrumentID, req_.pInstrument->instrumentId);
    sprintf(order.OrderRef, "%d", req_.internalId + _ftdcOrderIdGenerator);
	order.SessionID = _sessionID;
	order.FrontID = _frontID;
	order.ActionFlag = THOST_FTDC_AF_Delete;
	order.RequestID = _requestId;
	int ret = _pTraderAPI->ReqOrderAction(&order, _requestId++);
	if (ret < 0)
	{
		return DeletingOrderFailure;
	}
	else
	{
		return Success;
	}
}

ReturnType FTDCService::rawSendOrder(GatewayCreateOrderRequest const& req_) noexcept
{
    /* TEST CODE
    CThostFtdcInputForQuoteField quoteReq;
    memset(&quoteReq, 0, sizeof(quoteReq));
	STRCPY(quoteReq.BrokerID, COMPANY_ID);
	STRCPY(quoteReq.InvestorID, INVESTOR_ID);
    strcpy(quoteReq.InstrumentID, req_.pInstrument->instrumentId);
    sprintf(quoteReq.ForQuoteRef, "%d", req_.internalId + _ftdcOrderIdGenerator);
	int relt = _pTraderAPI->ReqForQuoteInsert(&quoteReq, _requestId++);
	if (relt < 0)
	{
        LOG4CPLUS_ERROR(_logger, "ReqForQuoteInsert Error:" << req_.pInstrument->instrumentId);
	}
	else
	{
        LOG4CPLUS_ERROR(_logger, "ReqForQuoteInsert Success:" << req_.pInstrument->instrumentId);
	}
    */

	CThostFtdcInputOrderField order;
	memset(&order, 0, sizeof(order));
	STRCPY(order.BrokerID, COMPANY_ID);
	STRCPY(order.InvestorID, INVESTOR_ID);
	if (!req_.pInstrument) return SendingOrderFailure;
    strcpy(order.InstrumentID, req_.pInstrument->instrumentId);
    sprintf(order.OrderRef, "%d", req_.internalId + _ftdcOrderIdGenerator);
    order.VolumeTotalOriginal = req_.volume;
    switch (req_.orderType)
	{
	case LIMIT:
		order.OrderPriceType = THOST_FTDC_OPT_LimitPrice;
		break;
	case ANY:
		order.OrderPriceType = THOST_FTDC_OPT_AnyPrice;
		break;
	default:
		// STRCPY(order_.errorMessage, "Unknown OrderType");
		return SendingOrderFailure;
	}
    switch(req_.longShort)
	{
	case LONG_:
		order.Direction = THOST_FTDC_D_Buy;
		break;
	case SHORT_:
		order.Direction = THOST_FTDC_D_Sell;
		break;
	default:
		// STRCPY(order_.errorMessage, "Unknown LongShort");
		return SendingOrderFailure;
	}
    switch(req_.openClose)
	{
	case OPEN:
		order.CombOffsetFlag[0] = THOST_FTDC_OF_Open;
		break;
	case CLOSE:
		order.CombOffsetFlag[0] = THOST_FTDC_OF_Close;
		break;
	case FORCE_CLOSE:
		order.CombOffsetFlag[0] = THOST_FTDC_OF_ForceClose;
		break;
	case CLOSE_TODAY:
		order.CombOffsetFlag[0] = THOST_FTDC_OF_CloseToday;
		break;
	default:
		// STRCPY(order_.errorMessage, "Unknown OpenClose");
		return SendingOrderFailure;
	}

	order.CombHedgeFlag[0] = THOST_FTDC_HF_Speculation;

    switch(req_.matchCondition)
	{
	case GFD:
		order.TimeCondition = THOST_FTDC_TC_GFD;
		order.VolumeCondition = THOST_FTDC_VC_AV;
		break;
	case FOK:
		order.TimeCondition = THOST_FTDC_TC_IOC;
		order.VolumeCondition = THOST_FTDC_VC_CV;
		break;
	case FAK:
		order.TimeCondition = THOST_FTDC_TC_IOC;
		order.VolumeCondition = THOST_FTDC_VC_AV;
		break;
	default:
		// STRCPY(order_.errorMessage, "Unknown MatchCondition");
		return SendingOrderFailure;
	}

	order.MinVolume = 1;
	order.ContingentCondition = THOST_FTDC_CC_Immediately;
	order.ForceCloseReason = THOST_FTDC_FCC_NotForceClose;
	order.IsAutoSuspend = 0;
	order.RequestID = _requestId;
	order.UserForceClose = 0;
    order.LimitPrice = req_.price;
	int ret = _pTraderAPI->ReqOrderInsert(&order, _requestId++);
	if (ret < 0)
	{
		// STRCPY(order_.errorMessage, "SendOrderFailed");
		return SendingOrderFailure;
	}
	else
	{
		return Success;
	}
}

ReturnType FTDCService::rawDeleteQuote(GatewayCancelQuoteRequest const& req_) noexcept
{
	CThostFtdcInputQuoteActionField quote;
	memset(&quote, 0, sizeof(quote));
	STRCPY(quote.BrokerID, COMPANY_ID);
	STRCPY(quote.InvestorID, INVESTOR_ID);
	if (!req_.pInstrument) return DeletingOrderFailure;
    strcpy(quote.InstrumentID, req_.pInstrument->instrumentId);
    sprintf(quote.QuoteRef, "% 12d", req_.internalId + _ftdcOrderIdGenerator);
	quote.SessionID = _sessionID;
	quote.FrontID = _frontID;
	quote.ActionFlag = THOST_FTDC_AF_Delete;
	quote.RequestID = _requestId++;
	int ret = _pTraderAPI->ReqQuoteAction(&quote, quote.RequestID++);
	if (ret == 0)
	{
		return Success;
	}
	else
	{
		return DeletingOrderFailure;
	}
}

ReturnType FTDCService::rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept
{
	CThostFtdcInputQuoteField ftdcQuote;
	memset(&ftdcQuote, 0, sizeof(ftdcQuote));
	STRCPY(ftdcQuote.BrokerID, COMPANY_ID);
	STRCPY(ftdcQuote.InvestorID, INVESTOR_ID);
	if (!quote_.pInstrument) return SendingOrderFailure;
    strcpy(ftdcQuote.InstrumentID, quote_.pInstrument->instrumentId);
	sprintf(ftdcQuote.QuoteRef, "% 12d", quote_.internalId + _ftdcOrderIdGenerator);
	sprintf(ftdcQuote.BidOrderRef, "% 12d", quote_.bidSide.internalId + _ftdcOrderIdGenerator);
	sprintf(ftdcQuote.AskOrderRef, "% 12d", quote_.askSide.internalId + _ftdcOrderIdGenerator);
    strcpy(ftdcQuote.ForQuoteSysID, quote_.rfqId);
    ftdcQuote.BidVolume = quote_.bidSide.volume;
    ftdcQuote.AskVolume = quote_.askSide.volume;
	switch (quote_.bidSide.openClose)
	{
	case OPEN:
		ftdcQuote.BidOffsetFlag = THOST_FTDC_OF_Open;
		break;
	case CLOSE:
		ftdcQuote.BidOffsetFlag = THOST_FTDC_OF_Close;
		break;
	case FORCE_CLOSE:
		ftdcQuote.BidOffsetFlag = THOST_FTDC_OF_ForceClose;
		break;
	case CLOSE_TODAY:
		ftdcQuote.BidOffsetFlag = THOST_FTDC_OF_CloseToday;
		break;
	default:
		// STRCPY(quote_.errorMessage, "Unknown OpenClose");
		return SendingOrderFailure;
	}
	switch (quote_.askSide.openClose)
	{
	case OPEN:
		ftdcQuote.AskOffsetFlag = THOST_FTDC_OF_Open;
		break;
	case CLOSE:
		ftdcQuote.AskOffsetFlag = THOST_FTDC_OF_Close;
		break;
	case FORCE_CLOSE:
		ftdcQuote.AskOffsetFlag = THOST_FTDC_OF_ForceClose;
		break;
	case CLOSE_TODAY:
		ftdcQuote.AskOffsetFlag = THOST_FTDC_OF_CloseToday;
		break;
	default:
		// STRCPY(quote_.errorMessage, "Unknown OpenClose");
		return SendingOrderFailure;
	}
	ftdcQuote.BidHedgeFlag = THOST_FTDC_HF_Speculation;
	ftdcQuote.AskHedgeFlag = THOST_FTDC_HF_Speculation;
	ftdcQuote.RequestID = _requestId++;
	ftdcQuote.BidPrice = quote_.bidSide.price;
	ftdcQuote.AskPrice = quote_.askSide.price;
	int ret = _pTraderAPI->ReqQuoteInsert(&ftdcQuote, ftdcQuote.RequestID);
	if (ret == 0)
	{
		return Success;
	}
	else
	{
		return SendingOrderFailure;
	}
}


PlatformId FTDCService::getPlatformId()
{
	return FTDC;
}

std::vector<Instrument> FTDCService::queryInstruments()
{
	std::vector<Instrument> result;
	try
	{
		if (!_isTradeLoggedIn)
		{
			LOG4CPLUS_ERROR(_logger, "下载合约失败,交易还未初始化");
			throw InternalErrorCode::FTDC_NOT_LOGIN;
		}

		_queryFinishFlag = false;
		CThostFtdcQryInstrumentField reqQryInstrument;
		memset(&reqQryInstrument, 0, sizeof(reqQryInstrument));
		if (int ret = _pTraderAPI->ReqQryInstrument(&reqQryInstrument, _requestId++))
		{
			LOG4CPLUS_ERROR(_logger, "CTP查询所有合约请求出错" << LEVEL_2_DELIMINATOR << "ErrorId" << LEVEL_3_DELIMINATOR << ret);
			throw InternalErrorCode::FTDC_BAD_QUERY;
		}
		{
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
			{
				LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求超时.");
				throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
			}
		}

		_queryFinishFlag = false;
		CThostFtdcQryInvestorPositionField request;
		memset(&request, 0, sizeof(request));
		STRCPY(request.BrokerID, COMPANY_ID);
		STRCPY(request.InvestorID, INVESTOR_ID);
		//STRCPY(request.InstrumentID, instrument.instrumentId);
		//STRCPY(request.ExchangeID, instrument.exchangeId);

		_queryPositionsMap.clear();
		int ret;
		while ((ret = _pTraderAPI->ReqQryInvestorPosition(&request, _requestId++)) == -3)
		{
			this_thread::sleep_for(chrono::seconds(1));
		}
		if (ret != 0 && ret != -3)
		{
			LOG4CPLUS_ERROR(_logger, "CTP查询所有持仓请求出错" << LEVEL_2_DELIMINATOR << "ErrorId" << LEVEL_3_DELIMINATOR << ret);
			throw InternalErrorCode::FTDC_BAD_QUERY;
		}
		{
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _queryFinishFlag; }))
			{
				LOG4CPLUS_ERROR(_logger, "查询持仓失败, 请求超时.");
				throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
			}
		}
		vector<string> instrumentIds;
		for (auto instrument : _queryInstrumentsVector)
			instrumentIds.push_back(instrument.instrumentId);
		//InstrumentIdHash hashFn;
		std::hash<std::string> hashFn;
		int rounds = 10000;
		long totalTime = 0;
		long maxTime = numeric_limits<int>::min();
		long minTime = numeric_limits<int>::max();
		for (int i = 0; i < rounds; ++i)
		{
			auto start = chrono::high_resolution_clock::now();
			for (auto const& s : instrumentIds)
			{
				hashFn(s);
			}
			auto end = chrono::high_resolution_clock::now();
			auto oneTime = chrono::duration_cast<chrono::nanoseconds>(end - start).count();
			totalTime += oneTime;
			maxTime = max(maxTime, oneTime);
			minTime = min(minTime, oneTime);
		}
		cout << "Average Hash Time is: " << totalTime / rounds / instrumentIds.size()
			<< ", Max Hash Time is: " << maxTime / instrumentIds.size()
			<< ", Min Hash Time is: " << minTime / instrumentIds.size() << endl;

		int count = 0;
		for (auto& instrument : _queryInstrumentsVector)
		{
			map<string, PositionInfo>::iterator position;
			if ((position = _queryPositionsMap.find(instrument.instrumentId)) != _queryPositionsMap.end())
			{
				instrument.totalLongPosition = position->second.longPosition - position->second.longExerciseFrozen;
				instrument.totalShortPosition = position->second.shortPosition - position->second.shortExerciseFrozen;
				instrument.todayLongPosition = position->second.todayLongPosition - position->second.longExerciseFrozen;
				instrument.todayShortPosition = position->second.todayShortPosition - position->second.shortExerciseFrozen;
				instrument.presettlePrice = position->second.preSettlePrice;
			    LOG4CPLUS_WARN(_logger, "insid:" << instrument.instrumentId << ", positioninfo:["
                    << "longPosition:" << position->second.longPosition
                    << ", longExerciseFrozen:" << position->second.longExerciseFrozen
                    << ", shortPosition:" << position->second.shortPosition
                    << ", shortExerciseFrozen:" << position->second.shortExerciseFrozen
                    << ", todayLongPosition:" << position->second.todayLongPosition
                    << ", todayShortPosition:" << position->second.todayShortPosition
                    << "]");
			}
			else
			{
				instrument.totalLongPosition = 0;
				instrument.totalShortPosition = 0;
				instrument.todayLongPosition = 0;
				instrument.todayShortPosition = 0;
			}
			LOG4CPLUS_WARN(_logger, "CTP查询获得合约(" << ++count << "/" << _queryInstrumentsVector.size() << ")[" << toString(instrument) << "]");
		}
		return _queryInstrumentsVector;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "下载CTP合约时出错.");
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
        throw InternalErrorCode::FTDC_QUERY_ERROR;
	}

	return result;
}

///Quote通知
void FTDCService::OnRtnQuote(CThostFtdcQuoteField* pQuote)
{
	if (pQuote != nullptr)
	{
		if (pQuote->FrontID != _frontID || pQuote->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "回报非本Session所有[" << *pQuote << "]");
			return;
		}
		pushQuote(pQuote);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnQuote Error: pQuote is nullptr.");
	}
}

///Quote录入请求响应
void FTDCService::OnRspQuoteInsert(CThostFtdcInputQuoteField* pInputQuote, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputQuote != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "Quote录入请求响应"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputQuote
		);
		pushQuote(pInputQuote, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspQuoteInsert Error: pInputQuote or pRspInfo is nullptr.");
	}
}

///Quote录入错误回报
void FTDCService::OnErrRtnQuoteInsert(CThostFtdcInputQuoteField* pInputQuote, CThostFtdcRspInfoField* pRspInfo)
{
	if (pInputQuote != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "Quote录入错误回报"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputQuote
		);
		pushQuote(pInputQuote, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnErrRtnQuoteInsert Error: pInputQuote or pRspInfo is nullptr.");
	}
}

///Quote操作请求响应
void FTDCService::OnRspQuoteAction(CThostFtdcInputQuoteActionField* pInputQuoteAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputQuoteAction != nullptr && pRspInfo != nullptr)
	{
		if (pInputQuoteAction->FrontID != _frontID || pInputQuoteAction->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "Quote非本Session所有[" << *pInputQuoteAction << "]");
			return;
		}
		LOG4CPLUS_ERROR(_logger, "撤Quote被交易核心拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputQuoteAction);
		pushQuote(pInputQuoteAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspQuoteAction Error: pInputQuoteAction or pRspInfo is nullptr.");
	}
}

///Quote操作错误回报
void FTDCService::OnErrRtnQuoteAction(CThostFtdcQuoteActionField* pQuoteAction, CThostFtdcRspInfoField* pRspInfo)
{
	if (pQuoteAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "撤Quote被交易所拒绝"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << "ResponseInfo" << LEVEL_3_DELIMINATOR << *pQuoteAction);
		if (pQuoteAction->FrontID != _frontID || pQuoteAction->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "回报非本Session所有[" << *pQuoteAction << "]");
			return;
		}
		pushQuote(pQuoteAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspQuoteAction Error: pQuoteAction or pRspInfo is nullptr.");
	}
}

void FTDCService::pushQuote(CThostFtdcQuoteField* pQuote)
{
	OMM_LOG_INFO(_logger, *pQuote);
	try
	{
		QuoteFeed quoteResponse;
		switch (pQuote->OrderSubmitStatus)
		{
            case THOST_FTDC_OSS_InsertRejected:
				// quoteResponse.quoteStatus = INSERT_FAILED;
                quoteResponse.bidSide.orderStatus = INSERT_FAILED;
                quoteResponse.askSide.orderStatus = INSERT_FAILED;
                break;
            case THOST_FTDC_OSS_CancelRejected:
				// quoteResponse.quoteStatus = DELETE_FAILED;
                quoteResponse.bidSide.orderStatus = DELETE_FAILED;
                quoteResponse.askSide.orderStatus = DELETE_FAILED;
                break;
            default:
                switch (pQuote->QuoteStatus)
                {
                    case THOST_FTDC_OST_NoTradeQueueing:
                    {
						// quoteResponse.quoteStatus = EXCHANGE_ORDER;
                        quoteResponse.bidSide.orderStatus = EXCHANGE_ORDER;
                        quoteResponse.askSide.orderStatus = EXCHANGE_ORDER;
                        quoteResponse.bidSide.volumeTotal = pQuote->BidVolume;
                        quoteResponse.askSide.volumeTotal = pQuote->AskVolume;
                    }
                        break;
                    case THOST_FTDC_OST_Canceled:
                    {
						// quoteResponse.quoteStatus = DELETED;
                        quoteResponse.bidSide.orderStatus = DELETED;
                        quoteResponse.askSide.orderStatus = DELETED;
                        quoteResponse.bidSide.volumeTotal = 0;
                        quoteResponse.askSide.volumeTotal = 0;
                    }
                        break;
                    case THOST_FTDC_OST_Unknown: // 'a'
                    {
                        // 记录柜台应答时间，直接return
                        GatewayCreateQuoteResponse rsp;
                        rsp.internalId = atoi(pQuote->QuoteRef) - _ftdcOrderIdGenerator;
                        rsp.rejectReason = RejectReason::CounterSuccess;
                        OrderService::getInstance().pushMessage(rsp);
                    }
                    default:
                        return;
                }
                break;
		}
		quoteResponse.internalId = atoi(pQuote->QuoteRef) - _ftdcOrderIdGenerator;
		quoteResponse.bidSide.internalId = atoi(pQuote->BidOrderRef) - _ftdcOrderIdGenerator;
		quoteResponse.askSide.internalId = atoi(pQuote->AskOrderRef) - _ftdcOrderIdGenerator;
		quoteResponse.bidSide.price = pQuote->BidPrice;
		quoteResponse.askSide.price = pQuote->AskPrice;
		STRCPY(quoteResponse.errorMessage, gb2312ToUtf8(pQuote->StatusMsg).c_str());
		// STRCPY(quoteResponse.quoteRequestId, pQuote->ForQuoteSysID);

		OrderService::getInstance().pushMessage(quoteResponse);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析Quote回报失败" << LEVEL_2_DELIMINATOR << "CThostFtdcQuoteField" << LEVEL_3_DELIMINATOR << *pQuote);
	}
}

void FTDCService::pushQuote(CThostFtdcInputQuoteActionField* pQuote, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
        GatewayCancelQuoteResponse response;
		// 权益迁移
		strcpy(response.instrumentId, pQuote->InstrumentID);
        response.internalId = atoi(pQuote->QuoteRef) - _ftdcOrderIdGenerator;
        response.errId = static_cast<TradingError>(pRspInf->ErrorID);
        response.rejectReason = RejectReason::Error;
        STRCPY(response.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        OrderService::getInstance().pushMessage(response);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuoteAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputQuoteActionField" << LEVEL_3_DELIMINATOR << *pQuote << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuoteAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputQuoteActionField" << LEVEL_3_DELIMINATOR << *pQuote << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushQuote(CThostFtdcQuoteActionField* pQuote, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
        GatewayCancelQuoteResponse response;
		strcpy(response.instrumentId, pQuote->InstrumentID);
        response.internalId = atoi(pQuote->QuoteRef) - _ftdcOrderIdGenerator;
        response.errId = static_cast<TradingError>(pRspInf->ErrorID);
        response.rejectReason = RejectReason::Error;
        STRCPY(response.errorMessage, gb2312ToUtf8(pQuote->StatusMsg).c_str());
        OrderService::getInstance().pushMessage(response);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuoteAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputQuoteActionField" << LEVEL_3_DELIMINATOR << *pQuote << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuoteAction失败" << LEVEL_2_DELIMINATOR
			<< "CThostFtdcInputQuoteActionField" << LEVEL_3_DELIMINATOR << *pQuote << LEVEL_2_DELIMINATOR
			<< "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushQuote(CThostFtdcInputQuoteField* pQuote, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
        GatewayCreateQuoteResponse response;
        response.internalId = atoi(pQuote->QuoteRef) - _ftdcOrderIdGenerator;
        STRCPY(response.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        response.rejectReason = RejectReason::Error;
        OrderService::getInstance().pushMessage(response);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuote失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputQuoteField" << LEVEL_3_DELIMINATOR << *pQuote
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputQuote失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputQuoteField" << LEVEL_3_DELIMINATOR << *pQuote
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::OnRtnForQuoteRsp(CThostFtdcForQuoteRspField* pForQuoteRsp)
{
	//MarketDataServiceNew::getInstance().OnRtnForQuoteRsp(pForQuoteRsp);
	OMM_LOG_INFO(_logger, "OnRtnForQuoteRsp: " << *pForQuoteRsp);
}

void FTDCService::OnRspQryTrade(CThostFtdcTradeField* pTrade, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	static int count = 0;
	if (bIsLast)
	{
		LOG4CPLUS_INFO(_logger, "查询成交完成，共查到" << count << "条成交");
		return;
	}
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "查询成交出错[" << gb2312ToUtf8(pRspInfo->ErrorMsg) << "]");
		return;
	}
	else if (pTrade)
	{
		LOG4CPLUS_ERROR(_logger, "查询到成交[" << *pTrade << "]");
	}
}

// 权益新增接口
// 使用processMessage中的逻辑进行了替换 原因是商品这边不再对报单进行缓存，所以在pushMessage的时候就直接发单了
void FTDCService::pushMessage(GatewayCreateOrderRequest const& req_)
{
    if (rawSendOrder(req_) != Success) {
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API send fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void FTDCService::pushMessage(GatewayCancelOrderRequest const& req_)
{
    if (rawDeleteOrder(req_) != Success) {
        GatewayCancelOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API cancel fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void FTDCService::pushMessage(GatewayCreateQuoteRequest const& req_)
{
    ReturnType returnType = rawSendQuote(req_);
    if (returnType != Success)
    {
        GatewayCreateQuoteResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "CTP:API failure");

        OrderService::getInstance().pushMessage(rsp);
    }
}

void FTDCService::pushMessage(GatewayCancelQuoteRequest const& req_)
{
    ReturnType returnType = rawDeleteQuote(req_);
    if (returnType != Success)
    {
        GatewayCancelQuoteResponse rsp;
        rsp.internalId = req_.internalId;
		if (req_.pInstrument)
	        strcpy(rsp.instrumentId, req_.pInstrument->instrumentId);
        rsp.side = req_.side;
        rsp.rejectReason = RejectReason::Error;
        strcpy(rsp.errorMessage, "CTP:API failure");

        OrderService::getInstance().pushMessage(rsp);
    }
}

InstrumentTradingStatus FTDCService::getTradingStatusCTP(std::string const& market_, char status_)
{
	if (market_.empty()) return InstrumentTradingStatus::Unknown;
	try
	{
		if (market_ == "CFFEX" || market_ == "SHFE" || market_ == "CZCE" || market_ == "DCE" || market_ == "INE" || market_ == "GFEX" ) // FTDC行情中的中金所行情
		{
			switch (status_)
			{
			case THOST_FTDC_IS_Closed:
				return InstrumentTradingStatus::Close;
			case THOST_FTDC_IS_AuctionOrdering:
				return InstrumentTradingStatus::Auction;
			case THOST_FTDC_IS_Continous:
				return InstrumentTradingStatus::Trading;
			case THOST_FTDC_IS_AuctionMatch:
			case THOST_FTDC_IS_AuctionBalance:
			case THOST_FTDC_IS_NoTrading:
				return InstrumentTradingStatus::MidBreak;
			case THOST_FTDC_IS_BeforeTrading:
				return InstrumentTradingStatus::PreStart;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else if (market_ == "sh")
		{
			switch (status_)
			{
			case 'P':
				return InstrumentTradingStatus::Halt;
			case 'V':
				return InstrumentTradingStatus::SupervisedStop;
			case 'E':
				return InstrumentTradingStatus::Close;
			case 'B':
				return InstrumentTradingStatus::MidBreak;
			case 'T':
			case 'F':
				return InstrumentTradingStatus::Trading;
			case 'C':
				return InstrumentTradingStatus::OpenAuction;
			case 'U':
				return InstrumentTradingStatus::CloseAuction;
			case 'S':
				return InstrumentTradingStatus::PreStart;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else if (market_ == "sz")
		{
			switch (status_)
			{
			case 'S':
				return InstrumentTradingStatus::PreStart;
			case 'O':
				return InstrumentTradingStatus::OpenAuction;
			case 'T':
				return InstrumentTradingStatus::Trading;
			case 'B':
				return InstrumentTradingStatus::MidBreak;
			case 'C':
				return InstrumentTradingStatus::CloseAuction;
			case 'E':
				return InstrumentTradingStatus::Close;
			case 'V':
				return InstrumentTradingStatus::SupervisedStop;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else if (market_ == "CCFX") // MQ行情中的中金所行情
		{
			switch (status_)
			{
			case 'F':
				return InstrumentTradingStatus::Trading;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else
		{
			return InstrumentTradingStatus::Unknown;
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "无法获得行情中[market=" << market_ << ",status=" << status_ << "]的交易状态！异常信息:" << e.what());
	}

	return InstrumentTradingStatus::Unknown;
}

void FTDCService::OnRtnInstrumentStatusCtp(CThostFtdcInstrumentStatusField& pInstrumentStatus)
{
	try
	{
		OMM_LOG_DEBUG(_logger, "InstrumentStatus[InstrumentID=" << pInstrumentStatus.InstrumentID << "|Status=" << pInstrumentStatus.InstrumentStatus << "]");

		MarketDataService::getInstance().setTradingStatus(pInstrumentStatus.InstrumentID, ExchangeId::EXCHANGE_UNINITIALIZED, getTradingStatusCTP(pInstrumentStatus.ExchangeID, pInstrumentStatus.InstrumentStatus));
		if (InstrumentManager::getInstance().isReady())
		{
			Instrument* instruments = InstrumentManager::getInstance().getInstruments();
			int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
			for (int i = 0; i < instrumentsSize; ++i)
			{
				Instrument& instrument = instruments[i];
				if (strcmp(instrument.underlyingId, pInstrumentStatus.InstrumentID) == 0)
				{
					int exchange = instrument.exchangeId;
					string market = EXCHANGE_IDS[exchange];
					InstrumentTradingStatus status = getTradingStatusCTP(market, pInstrumentStatus.InstrumentStatus);
					instrument.tradingStatus = status;
					// 更新期限的状态
					if (instrument.pExpiry) instrument.pExpiry->tradingStatus = status;
					LOG4CPLUS_WARN(_logger, "改变合约状态[InstrumentID=" << instrument.instrumentId << "|NewStatus=" << static_cast<int>(status) << "]");
				}
			}
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "合约状态处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "合约状态处理出错！原因未知！");
	}
}

void FTDCService::OnRspQryOrder(CThostFtdcOrderField* pOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID != 0)
	{
		LOG4CPLUS_ERROR(_logger, "order订单查询请求错误"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
	}
	if (pOrder)
	{
		++_orderQueryCount;
		getUnendedOrderFromOrderInfo(pOrder);
	}
	if (bIsLast)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isOrderQueried = true;
		_queryConditionVariable.notify_all();
	}
}

void FTDCService::OnRspQryQuote(CThostFtdcQuoteField* pQuote, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID != 0)
	{
		LOG4CPLUS_ERROR(_logger, "quote订单查询请求错误"
			<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
	}
	if (pQuote)
	{
		++_quoteQueryCount;
		getUnendedQuoteFromQuoteInfo(pQuote);
	}
	if (bIsLast)
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		_isQuoteQueried = true;
		_queryConditionVariable.notify_all();
	}
}

ReturnType FTDCService::rawSendExec(Exec& exec_) noexcept
{
	CThostFtdcInputExecOrderField order = { 0 };
	STRCPY(order.BrokerID, COMPANY_ID);
	STRCPY(order.InvestorID, INVESTOR_ID);
	STRCPY(order.InstrumentID, exec_.instrumentId);
	STRCPY(order.ExchangeID, EXCHANGE_IDS[exec_.exchangeId]);
	sprintf(order.ExecOrderRef, "% 12d", exec_.internalId + _ftdcOrderIdGenerator);
	STRCPY(order.UserID, INVESTOR_ID);
	order.Volume = exec_.volume;
	order.RequestID = _requestId++;

	switch (exec_.openClose)
	{
	case OPEN:
		order.OffsetFlag = THOST_FTDC_OF_Open;
		break;
	case CLOSE:
		order.OffsetFlag = THOST_FTDC_OF_Close;
		break;
	case CLOSE_TODAY:
		order.OffsetFlag = THOST_FTDC_OF_CloseToday;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "行弃权error： Unknown OpenClose." << exec_);
		STRCPY(exec_.errorMessage, "Unknown OpenClose");
		return SendingOrderFailure;
	}
	order.OffsetFlag = THOST_FTDC_OF_Close;
	order.HedgeFlag = THOST_FTDC_HF_Speculation;
	switch (exec_.execType)
	{
	case EXEC:
		order.ActionType = THOST_FTDC_ACTP_Exec;
		break;
	case ABANDON:
		order.ActionType = THOST_FTDC_ACTP_Abandon;
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "行弃权error： Unknown ExecType." << exec_);
		STRCPY(exec_.errorMessage, "Unknown ExecType");
		return SendingOrderFailure;
	}
	order.PosiDirection = THOST_FTDC_PD_Long;
	order.ReservePositionFlag = THOST_FTDC_EOPF_Reserve;
	order.CloseFlag = THOST_FTDC_EOCF_NotToClose;

	int ret = _pTraderAPI->ReqExecOrderInsert(&order, order.RequestID);
	if (ret == 0)
	{
		OMM_LOG_DEBUG(_logger, "行弃权： Success. Exec=" << exec_ << ", CThostFtdcInputExecOrderField=" << order);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "行弃权error： DeletingOrderFailure. Exec=" << exec_ << ", CThostFtdcInputExecOrderField=" << order);
		return DeletingOrderFailure;
	}
}

//为保证偶尔的出错不影响后续撤单，此函数不抛异常，异常由ReturnType返回
ReturnType FTDCService::rawDeleteExec(Exec& exec_) noexcept
{
	CThostFtdcInputExecOrderActionField order = { 0 };
	STRCPY(order.BrokerID, COMPANY_ID);
	STRCPY(order.InvestorID, INVESTOR_ID);
	order.ExecOrderActionRef = orderIdGenerator++;
	sprintf(order.ExecOrderRef, "% 12d", exec_.internalId + _ftdcOrderIdGenerator);
	order.FrontID = _frontID;
	order.SessionID = _sessionID;
	STRCPY(order.ExchangeID, EXCHANGE_IDS[exec_.exchangeId]);
	STRCPY(order.ExecOrderSysID, exec_.execId);
	order.ActionFlag = THOST_FTDC_AF_Delete;//删除
	STRCPY(order.UserID, INVESTOR_ID);
	STRCPY(order.InstrumentID, exec_.instrumentId);
	order.RequestID = _requestId++;

	int ret = _pTraderAPI->ReqExecOrderAction(&order, order.RequestID);
	if (ret == 0)
	{
		OMM_LOG_DEBUG(_logger, "行弃权撤单： Success." << exec_);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "行弃权撤单error： DeletingOrderFailure." << exec_);
		return DeletingOrderFailure;
	}
}

bool FTDCService::getUnendedOrderFromOrderInfo(const CThostFtdcOrderField* pOrder)
{
	switch (pOrder->OrderSubmitStatus)
	{
	case THOST_FTDC_OSS_InsertRejected:
	case THOST_FTDC_OSS_CancelRejected:
		return false;
	default:
		switch (pOrder->OrderStatus)
		{
        // exchange_order
		case THOST_FTDC_OST_PartTradedQueueing:
		case THOST_FTDC_OST_NoTradeQueueing:
			break;
        case THOST_FTDC_OST_Canceled:
        case THOST_FTDC_OST_PartTradedNotQueueing:
            // not FAK,FOK
            if (pOrder->TimeCondition != THOST_FTDC_TC_IOC)
            {
	            LOG4CPLUS_INFO(_logger, "获取历史cancel流, TimeCondition:" << pOrder->TimeCondition
                        << " InstrumentID:" << pOrder->InstrumentID);
                auto iter = _totalCancelCountMap.find(pOrder->InstrumentID);
                if (iter == _totalCancelCountMap.end())
                {
                    _totalCancelCountMap.emplace(pOrder->InstrumentID, 1);
                }
                else
                {
                    iter->second += 1;
                }
            }
            return false;
		default:
			return false;
		}
		break;
	}
	if (pOrder->TimeCondition != THOST_FTDC_TC_GFD || pOrder->VolumeCondition != THOST_FTDC_VC_AV)
	{
		return false;
	}
	
	LOG4CPLUS_WARN(_logger, "getUnendedOrderFromOrderInfo:" << *pOrder);

	CThostFtdcInputOrderActionField order = { 0 };
	STRCPY(order.BrokerID, COMPANY_ID);
	STRCPY(order.InvestorID, INVESTOR_ID);
	STRCPY(order.InstrumentID, pOrder->InstrumentID);
	STRCPY(order.OrderRef, pOrder->OrderRef);
	order.SessionID = pOrder->SessionID;
	order.FrontID = pOrder->FrontID;
	order.ActionFlag = THOST_FTDC_AF_Delete;
	_queryOrderMap[order] = order;
	return true;
}

bool FTDCService::getUnendedQuoteFromQuoteInfo(const CThostFtdcQuoteField* pQuote)
{
	bool foundFlag = false;
	if (auto bit = _queryOrderMap.find(CTPQueryKey(pQuote->FrontID, pQuote->SessionID, pQuote->BidOrderRef));
		bit != _queryOrderMap.end())
	{
		foundFlag = true;
		_queryOrderMap.erase(bit);
	}
	if (auto ait = _queryOrderMap.find(CTPQueryKey(pQuote->FrontID, pQuote->SessionID, pQuote->AskOrderRef));
		ait != _queryOrderMap.end())
	{
		foundFlag = true;
		_queryOrderMap.erase(ait);
	}
	if (!foundFlag)
	{
		return false;
	}

	LOG4CPLUS_WARN(_logger, "getUnendedQuoteFromQuoteInfo:" << *pQuote);

	CThostFtdcInputQuoteActionField quote = { 0 };
	STRCPY(quote.BrokerID, COMPANY_ID);
	STRCPY(quote.InvestorID, INVESTOR_ID);
	STRCPY(quote.InstrumentID, pQuote->InstrumentID);
	STRCPY(quote.QuoteRef, pQuote->QuoteRef);
	quote.SessionID = pQuote->SessionID;
	quote.FrontID = pQuote->FrontID;
	quote.ActionFlag = THOST_FTDC_AF_Delete;
	_queryQuoteVector.push_back(quote);
	return true;
}

FTDCService::OrderQuoteNum FTDCService::getOutOfControlOrdersNum()
{
	OrderQuoteNum result;
	result.orderNum = _queryOrderMap.size();
	result.quoteNum = _queryQuoteVector.size();
	return result;
}

void FTDCService::deleteOutOfControlOrders()
{
	LOG4CPLUS_WARN(_logger, "ctp开始撤留单...");
	for (auto& orderPair : _queryOrderMap)
	{
		auto& order = orderPair.second;
		order.RequestID = _requestId++;
		_pTraderAPI->ReqOrderAction(&order, order.RequestID);
	}
	for (auto& quote : _queryQuoteVector)
	{
		quote.RequestID = _requestId++;
		_pTraderAPI->ReqQuoteAction(&quote, quote.RequestID);
	}
	LOG4CPLUS_WARN(_logger, "ctp撤留单完成.");
}

void FTDCService::pushExec(CThostFtdcExecOrderField* pExec)
{
	try
	{
		ExecFeed execResponse;
		execResponse.internalId = atoi(pExec->ExecOrderRef) - _ftdcOrderIdGenerator;
		execResponse.volume = pExec->Volume;
		STRCPY(execResponse.errorMessage, gb2312ToUtf8(pExec->StatusMsg).c_str());
		STRCPY(execResponse.execId, pExec->ExecOrderSysID);
		if (pExec->InsertTime[0])
		{
			char timeString[CHAR_SMALL_SIZE] = { 0 };
			timeString[0] = pExec->InsertTime[0];
			timeString[1] = pExec->InsertTime[1];
			timeString[2] = pExec->InsertTime[3];
			timeString[3] = pExec->InsertTime[4];
			timeString[4] = pExec->InsertTime[6];
			timeString[5] = pExec->InsertTime[7];
			auto updateTime = atoll(timeString);
			auto updateDate = atoll(pExec->InsertDate);//or TradingDay to test
			execResponse.lastUpdateTime = updateDate * 1000000 + updateTime;
		}
		else
		{
			execResponse.lastUpdateTime = -1;
		}
		switch (pExec->ExecResult)
		{
		case THOST_FTDC_OER_NoExec:
			execResponse.execResult = NO_EXEC;
			break;
		case THOST_FTDC_OER_Canceled:
			execResponse.execResult = EXEC_CANCELED;
			break;
		case THOST_FTDC_OER_OK:
			execResponse.execResult = EXEC_OK;
			break;
		case THOST_FTDC_OER_NoPosition:
		case THOST_FTDC_OER_NoDeposit:
		case THOST_FTDC_OER_NoParticipant:
		case THOST_FTDC_OER_NoClient:
		case THOST_FTDC_OER_NoInstrument:
		case THOST_FTDC_OER_NoRight:
		case THOST_FTDC_OER_InvalidVolume:
		case THOST_FTDC_OER_NoEnoughHistoryTrade:
			execResponse.execResult = EXEC_ERROR;
			break;
		default:
			execResponse.execResult = EXEC_UNKNOWN;
			break;
		}
		switch (pExec->OrderSubmitStatus)
		{
		case THOST_FTDC_OSS_InsertSubmitted:
			execResponse.execStatus = ExecStatus::PENDING_ADD;
			break;
		case THOST_FTDC_OSS_CancelSubmitted:
			execResponse.execStatus = ExecStatus::PENDING_DELETE;
			break;
		case THOST_FTDC_OSS_Accepted:
			if (execResponse.execResult == NO_EXEC)
			{
				execResponse.execStatus = ExecStatus::EXCHANGE_ORDER;
			}
			else if (execResponse.execResult == EXEC_CANCELED)
			{
				execResponse.execStatus = ExecStatus::DELETED;
			}
			else
			{
				execResponse.execStatus = ExecStatus::STATUS_UNINITIALIZED;//遇到再补充
			}
			break;
		case THOST_FTDC_OSS_InsertRejected:
			execResponse.execStatus = ExecStatus::INSERT_FAILED;
			break;
		case THOST_FTDC_OSS_CancelRejected:
			execResponse.execStatus = ExecStatus::DELETE_FAILED;
			break;
		default:
			execResponse.execStatus = ExecStatus::STATUS_UNINITIALIZED;
			break;
		}
		switch (pExec->ActionType)
		{
		case THOST_FTDC_ACTP_Exec:
			execResponse.execType = EXEC;
			break;
		case THOST_FTDC_ACTP_Abandon:
			execResponse.execType = ABANDON;
			break;
		default:
			execResponse.execType = EXEC_ACTION_UNINITIALIZED;
			break;
		}
		OrderService::getInstance().pushMessage(execResponse);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputExec失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputExecOrderField" << LEVEL_3_DELIMINATOR << *pExec
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputExec失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputExecOrderField" << LEVEL_3_DELIMINATOR << *pExec
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

void FTDCService::pushExec(CThostFtdcInputExecOrderField* pExec, CThostFtdcRspInfoField* pRspInf)
{
	try
	{
		ExecFeed execResponse;
		execResponse.internalId = atoi(pExec->ExecOrderRef) - _ftdcOrderIdGenerator;
		execResponse.volume = pExec->Volume;
		STRCPY(execResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());

		execResponse.execStatus = ExecStatus::ERROR_STATUS;

		switch (pExec->ActionType)
		{
		case THOST_FTDC_ACTP_Exec:
			execResponse.execType = EXEC;
			break;
		case THOST_FTDC_ACTP_Abandon:
			execResponse.execType = ABANDON;
			break;
		default:
			execResponse.execType = EXEC_ACTION_UNINITIALIZED;
			break;
		}
		OrderService::getInstance().pushMessage(execResponse);
	}
	catch (const std::exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputExec失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputExecOrderField" << LEVEL_3_DELIMINATOR << *pExec
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析InputExec失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputExecOrderField" << LEVEL_3_DELIMINATOR << *pExec
			<< LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
	}
}

///执行宣告录入请求响应
void FTDCService::OnRspExecOrderInsert(CThostFtdcInputExecOrderField* pInputExecOrder, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputExecOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_WARN(_logger, "行弃权特别测试：OnRspExecOrderInsert"
			<< LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "ErrorMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputExecOrder
		);
		//pushExec(pInputExecOrder, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspExecOrderInsert Error: pInputExecOrder or pRspInfo is nullptr.");
	}
}

///执行宣告操作请求响应
void FTDCService::OnRspExecOrderAction(CThostFtdcInputExecOrderActionField* pInputExecOrderAction, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputExecOrderAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_WARN(_logger, "行弃权特别测试：OnRspExecOrderAction"
			<< LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "ErrorMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputExecOrderAction
		);
		//pushExec(pInputExecOrderAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRspExecOrderAction Error: pInputExecOrderAction or pRspInfo is nullptr.");
	}
}

///执行宣告通知
void FTDCService::OnRtnExecOrder(CThostFtdcExecOrderField* pExecOrder)
{
	if (pExecOrder)
	{
		OMM_LOG_DEBUG(_logger, "行弃权特别测试：OnRtnExecOrder" << LEVEL_2_DELIMINATOR << *pExecOrder);
		if (pExecOrder->FrontID != _frontID || pExecOrder->SessionID != _sessionID)
		{
			OMM_LOG_DEBUG(_logger, "行弃权回报非本Session所有[" << *pExecOrder << "]");
			return;
		}
		pushExec(pExecOrder);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnRtnExecOrder Error: pExecOrder is nullptr.");
	}
}

///执行宣告录入错误回报
void FTDCService::OnErrRtnExecOrderInsert(CThostFtdcInputExecOrderField* pInputExecOrder, CThostFtdcRspInfoField* pRspInfo)
{
	if (pInputExecOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_WARN(_logger, "行弃权特别测试：OnErrRtnExecOrderInsert"
			<< LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "ErrorMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pInputExecOrder
		);
		pushExec(pInputExecOrder, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnErrRtnExecOrderInsert Error: pInputExecOrder or pRspInfo is nullptr.");
	}
}

///执行宣告操作错误回报
void FTDCService::OnErrRtnExecOrderAction(CThostFtdcExecOrderActionField* pExecOrderAction, CThostFtdcRspInfoField* pRspInfo)
{
	if (pExecOrderAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_WARN(_logger, "行弃权特别测试：OnErrRtnExecOrderAction"
			<< LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
			<< LEVEL_2_DELIMINATOR << "ErrorMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
			<< LEVEL_2_DELIMINATOR << *pExecOrderAction
		);
		//pushExec(pExecOrderAction, pRspInfo);
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "OnErrRtnExecOrderAction Error: pExecOrderAction or pRspInfo is nullptr.");
	}
}

ReturnType FTDCService::pushMessage(Exec& exec_)
{
	switch (exec_.execStatus)
	{
        case PENDING_DELETE:
            {
                ReturnType returnType = rawDeleteExec(exec_);
                if (returnType != Success)
                {
                    ExecFeed execResponse;
                    execResponse.internalId = exec_.internalId;
                    execResponse.execStatus = DELETE_FAILED;
                    OrderService::getInstance().pushMessage(execResponse);
                }
            }
            break;
        case PENDING_ADD:
            {
                ReturnType returnType = rawSendExec(exec_);
                if (returnType != Success)
                {
                    ExecFeed execResponse;
                    execResponse.internalId = exec_.internalId;
                    execResponse.execStatus = INSERT_FAILED;
                    OrderService::getInstance().pushMessage(execResponse);
                }
            }
            break;
        default:
            LOG4CPLUS_ERROR(_logger, "Wrong status for sending to exchange...");
            break;
	}
	return Success;
}
