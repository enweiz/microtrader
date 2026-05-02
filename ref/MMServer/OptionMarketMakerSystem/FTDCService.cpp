#include "FTDCService.h"
#include "MarketDataService.h"
#include "OrderService.h"
#include "QuoteService.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "RiskControllerManager.h"
#include "TradingTimeManager.h"


#include <atomic>
#include <chrono>
#include <sstream>

using namespace std;

FTDCService& FTDCService::getInstance()
{
    static FTDCService instance;
    return instance;
}

FTDCService::FTDCService()
:   _currentTradeRetries(0), _requestId(0), _queryFinishFlag(false)
{
    _logger = log4cplus::Logger::getInstance(stringToTString("FTDCService"));
    _requestId = 0;

    _pTraderAPI = CThostFtdcTraderApi::CreateFtdcTraderApi(PATH_OF_LOCAL_FILES);
    _pTraderAPI->RegisterSpi(this);
    char address[CHAR_MEDIAN_SIZE];
    strcpy(address, IP_ADDRESS_OF_TRADEFRONT);
    _pTraderAPI->RegisterFront(address);
    _pTraderAPI->SubscribePublicTopic(THOST_TERT_RESTART);
    _pTraderAPI->SubscribePrivateTopic(THOST_TERT_QUICK);
}

FTDCService::~FTDCService()
{
    stop();
    release();
}

void FTDCService::stop()
{
    try
    {
        for (int i = 0; i < MAX_SENDORDER_THREAD_FOR_FTDC; ++i)
        {
            _runningFlags[i] = false;
            if (_threads[i].joinable()) _threads[i].join();
        }
        InstrumentManager::getInstance().unregisterTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Stop Exception: " << e.what());
    }
    catch (const char *e)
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
        sendSettleConfirm();
        queryAccountInformation();
        //querySettlementInformation();
        //queryTrades();
        for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_FTDC; j++)
        {
            _runningFlags[j] = true;
            _threads[j] = thread(&FTDCService::processSendingOrders, this, j);
        }
        InstrumentManager::getInstance().registerTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Start Exception: ...");
    }
}

void FTDCService::connectTraderFront()
{
    try
    {
        unique_lock<mutex> lck(_syncQueryMutex);
        _pTraderAPI->Init();
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isTradeConnected;}))
        {
			cout << "ctp连接交易前置失败, 请求超时." << endl;
            LOG4CPLUS_ERROR(_logger, "连接交易前置失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
		else
		{
			LOG4CPLUS_INFO(_logger, "CTP连接成功, 版本号: " << _pTraderAPI->GetApiVersion());
		}
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "交易前置连接失败-"<<e.what());
    }
}

void FTDCService::auth()
{
    try
    {
        CThostFtdcReqAuthenticateField req{};
        strcpy(req.BrokerID, COMPANY_ID);
        strcpy(req.UserID, INVESTOR_ID);
        strcpy(req.UserProductInfo, PRODUCT_INFO.c_str());
        strcpy(req.AuthCode, AUTH_CODE.c_str());
        strcpy(req.AppID, APP_ID.c_str());
        int ret = _pTraderAPI->ReqAuthenticate(&req, _requestId++);
        unique_lock<mutex> lck(_syncQueryMutex);
        if (ret != 0)
        {
            LOG4CPLUS_ERROR(_logger, "登陆验证失败:" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
            return;
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "登录验证请求已发送。");
        }
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isTradeAuthenticated;}))
        {
            LOG4CPLUS_ERROR(_logger, "登录验证请求失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "交易验证失败-"<<e.what());
    }
}

void FTDCService::loginTraderAccount()
{
    try{
        if (++_currentTradeRetries > MAX_LOGGING_RETRIES)
        {
            LOG4CPLUS_ERROR(_logger, "交易登录超最大尝试次数。");
            return;
        }
        CThostFtdcReqUserLoginField requ;
        memset(&requ, 0, sizeof(requ));
        strcpy(requ.BrokerID , COMPANY_ID);
        strcpy(requ.UserID, INVESTOR_ID);
        strcpy(requ.Password, CTP_PASSWORD);
        int ret = _pTraderAPI->ReqUserLogin(&requ, _requestId++);
        unique_lock<mutex> lck(_syncQueryMutex);
        if (ret != 0)
        {
            LOG4CPLUS_ERROR(_logger, "交易登录失败-发送登录请求失败。" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
            return;
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "交易登录请求已发送。");
        }
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isTradeLoggedIn;}))
        {
            LOG4CPLUS_ERROR(_logger, "登录请求失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "交易登录失败-"<<e.what());
    }
}

void FTDCService::sendSettleConfirm()
{
    try
    {
        CThostFtdcSettlementInfoConfirmField confirmSettle;
        memset(&confirmSettle, 0, sizeof(confirmSettle));
        strcpy(confirmSettle.BrokerID , COMPANY_ID);
        strcpy(confirmSettle.InvestorID, INVESTOR_ID);
        unique_lock<mutex> lck(_syncQueryMutex);
        _pTraderAPI->ReqSettlementInfoConfirm(&confirmSettle, _requestId++);
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isSettlementConfirmed;}))
        {
            LOG4CPLUS_ERROR(_logger, "确认结算单失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Confirm Settlement Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Confirm Settlement Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Confirm Settlement Exception: ...");
    }
}
void FTDCService::queryAccountInformation()
{
    try
    {
        CThostFtdcQryTradingAccountField queryAccount;
        memset(&queryAccount, 0, sizeof(queryAccount));
        strcpy(queryAccount.BrokerID , COMPANY_ID);
        strcpy(queryAccount.InvestorID, INVESTOR_ID);
        unique_lock<mutex> lck(_syncQueryMutex);
        _pTraderAPI->ReqQryTradingAccount(&queryAccount, _requestId++);
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isAccountQueried;}))
        {
            LOG4CPLUS_ERROR(_logger, "查询账户资金失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
        this_thread::sleep_for(1s);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Account Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Account Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Account Exception: ...");
    }
}

void FTDCService::querySettlementInformation()
{
    try
    {
        CThostFtdcQrySettlementInfoField querySettlement;
        memset(&querySettlement, 0, sizeof(querySettlement));
        strcpy(querySettlement.BrokerID , COMPANY_ID);
        strcpy(querySettlement.InvestorID, INVESTOR_ID);
        //strcpy(querySettlement.TradingDay, "20180528");
        unique_lock<mutex> lck(_syncQueryMutex);
        _pTraderAPI->ReqQrySettlementInfo(&querySettlement, _requestId++);
        if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _isSettlementQueried;}))
        {
            LOG4CPLUS_ERROR(_logger, "查询账户结算单失败, 请求超时.");
            throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
        }
        this_thread::sleep_for(1s);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Settlement Exception: ...");
    }
}

void FTDCService::queryTrades()
{
    try
    {
        CThostFtdcQryTradeField queryTrade;
        memset(&queryTrade, 0, sizeof(queryTrade));
        strcpy(queryTrade.BrokerID , COMPANY_ID);
        strcpy(queryTrade.InvestorID, INVESTOR_ID);
        strcpy(queryTrade.ExchangeID, "SHFE");
        //strcpy(queryTrade.InstrumentID, "cu1807C47000");
        strcpy(queryTrade.TradeTimeStart, "20180604");
        strcpy(queryTrade.TradeTimeEnd, "20180605");

        _pTraderAPI->ReqQryTrade(&queryTrade, _requestId++);
        this_thread::sleep_for(100s);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Query Trade Exception: " << e.what());
    }
    catch (const char *e)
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
            strcpy(requ.BrokerID , COMPANY_ID);
            strcpy(requ.UserID, INVESTOR_ID);
            if (int ret = _pTraderAPI->ReqUserLogout(&requ, _requestId++))
            {
                LOG4CPLUS_ERROR(_logger, "交易登出失败-发送连接请求失败" << LEVEL_2_DELIMINATOR << "ErrorID" << LEVEL_3_DELIMINATOR << ret);
            }
            else
            {
                LOG4CPLUS_INFO(_logger, "交易登出请求已发送。");
            }
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "不用登出交易-未连接交易前置。");
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Trade Login Exception: " << e.what());
    }
    catch (const char *e)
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
            || instrument_.exchangeId == CZCE)
    {
        return true;
    }
    return false;
}

// 在委托回报线程调用
void FTDCService::pushOrder(CThostFtdcOrderField *pOrder)
{
    LOG4CPLUS_INFO(_logger, *pOrder);
    try
    {
        Order orderResponse;
        switch (pOrder->OrderStatus)
        {
            case THOST_FTDC_OST_AllTraded:
                orderResponse.orderStatus = FILLED;
                break;
            case THOST_FTDC_OST_PartTradedQueueing:
                orderResponse.orderStatus = PARTIAL_FILLED;
                break;
            case THOST_FTDC_OST_PartTradedNotQueueing:
                orderResponse.orderStatus = PARTIAL_DELETED;
                break;
            case THOST_FTDC_OST_NoTradeQueueing:
                orderResponse.orderStatus = EXCHANGE_ORDER;
                break;
            case THOST_FTDC_OST_Canceled:
				if (pOrder->OrderSubmitStatus == THOST_FTDC_OSS_InsertRejected)
				{
					orderResponse.orderStatus = INSERT_FAILED;
				}
				else
				{
					orderResponse.orderStatus = DELETED;
				}
                break;
            default:
                //LOG4CPLUS_ERROR(_logger, "未知的委托状态" << LEVEL_2_DELIMINATOR << "Order" << LEVEL_3_DELIMINATOR << orderResponse);
                /*
                switch(pOrder->OrderSubmitStatus)
                {
                    case THOST_FTDC_OSS_InsertSubmitted:
                        orderResponse.orderStatus = PENDING_ADD;
                        break;
                    case THOST_FTDC_OSS_CancelSubmitted:
                        orderResponse.orderStatus = PENDING_DELETE;
                        break;
                    case THOST_FTDC_OSS_InsertRejected:
                        orderResponse.orderStatus = INSERT_FAILED;
                        break;
                    case THOST_FTDC_OSS_CancelRejected:
                        orderResponse.orderStatus = DELETE_FAILED;
                        break;
                    default:
                        LOG4CPLUS_ERROR(_logger, "未处理的报单提交状态" << LEVEL_2_DELIMINATOR << "Order" << LEVEL_3_DELIMINATOR << orderResponse);
                        break;
                }
                */
                return;
        }
        orderResponse.instrumentId = pOrder->InstrumentID;
        orderResponse.exchangeId = translateCtpExchangeId(pOrder->ExchangeID); 
        auto instruments = InstrumentManager::getInstance().getInstruments();
        if (!instruments) return;
        int multiplier = instruments[hashInstrumentId(orderResponse.instrumentId)].minTickMultiplier;
        if (pOrder->TimeCondition == THOST_FTDC_TC_IOC &&  pOrder->VolumeCondition == THOST_FTDC_VC_CV)
        {
            orderResponse.matchCondition = FOK;
        }
        else if (pOrder->TimeCondition == THOST_FTDC_TC_IOC &&  pOrder->VolumeCondition == THOST_FTDC_VC_AV)
        {
            orderResponse.matchCondition = FAK;
        }
        else if (pOrder->TimeCondition == THOST_FTDC_TC_GFD &&  pOrder->VolumeCondition == THOST_FTDC_VC_AV)
        {
            orderResponse.matchCondition = GFD;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "未知的成交条件" << LEVEL_2_DELIMINATOR << "TimeCondition" << LEVEL_3_DELIMINATOR << pOrder->TimeCondition
                    << LEVEL_2_DELIMINATOR << "VolumeCondition" << LEVEL_3_DELIMINATOR << pOrder->VolumeCondition);
        }
        if (pOrder->OrderPriceType == THOST_FTDC_OPT_AnyPrice)
        {
            orderResponse.orderType = ANY;
        }
        else if (pOrder->OrderPriceType == THOST_FTDC_OPT_LimitPrice)
        {
            orderResponse.orderType = LIMIT;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "未知的委托类型" << LEVEL_2_DELIMINATOR << "PriceType" << LEVEL_3_DELIMINATOR << pOrder->OrderPriceType);
        }

        strcpy(orderResponse.orderId, pOrder-> OrderSysID);
        orderResponse.internalOrderId = atoi(pOrder-> OrderRef);
        orderResponse.longShort = pOrder->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;
        orderResponse.openClose =  pOrder->CombOffsetFlag[0] == THOST_FTDC_OF_Open ? OPEN : CLOSE;
        orderResponse.volumeOriginalTotal = pOrder->VolumeTotalOriginal;
        switch(orderResponse.orderStatus)
        {
        case DELETED:
        case PARTIAL_DELETED:
            orderResponse.volumeTotal = 0;
            break;
        default:
            orderResponse.volumeTotal = pOrder->VolumeTotal;
            break;
        }
        orderResponse.volumeTraded = pOrder->VolumeTraded;
        orderResponse.orderPrice = (int)(pOrder->LimitPrice * multiplier + 0.5);
        strcpy(orderResponse.errorMessage, gb2312ToUtf8(pOrder->StatusMsg).c_str());
        if (pOrder->UpdateTime[0] != '\0')
        {
            char timeString[CHAR_SMALL_SIZE];
            timeString[6] = '\0';
            timeString[0] = pOrder->UpdateTime[0];
            timeString[1] = pOrder->UpdateTime[1];
            timeString[2] = pOrder->UpdateTime[3];
            timeString[3] = pOrder->UpdateTime[4];
            timeString[4] = pOrder->UpdateTime[6];
            timeString[5] = pOrder->UpdateTime[7];
            auto updateTime = atoll(timeString);
            auto updateDate = atoll(pOrder->TradingDay);
            orderResponse.lastTradedTime = updateDate * 1000000 + updateTime;
        }
        else
            orderResponse.lastUpdateTime = -1;

        if (strcmp(pOrder->ExchangeID, "CZCE") == 0)
            LOG4CPLUS_ERROR(_logger, "郑商所委托回报" << LEVEL_2_DELIMINATOR << "Order" << LEVEL_3_DELIMINATOR << orderResponse
                    << LEVEL_2_DELIMINATOR << "ZCETotalTradedVolume" << LEVEL_3_DELIMINATOR << pOrder->ZCETotalTradedVolume);
        switch(pOrder->OrderType)
        {
            case THOST_FTDC_ORDT_Normal:
                OrderService::getInstance().updateOrderId(orderResponse);
                OrderService::getInstance().pushOrder(orderResponse);
                if (orderResponse.exchangeId == DCE)
                {
                    QuoteService::getInstance().pushOrder(orderResponse);
                    orderResponse.isDerived = true;
                    break;
                }
                orderResponse.isDerived = false;
                break;
            case THOST_FTDC_ORDT_DeriveFromQuote:
                //QuoteService::getInstance().updateOrderId(orderResponse);
                QuoteService::getInstance().pushOrder(orderResponse);
                orderResponse.isDerived = true;
                break;
            default:
                orderResponse.isDerived = false;
                LOG4CPLUS_WARN(_logger, "未知的委托来源: OrderType=" << pOrder->OrderType);
                break;
        }
        _riskControlModule.enqueue(orderResponse);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析委托回报失败" << LEVEL_2_DELIMINATOR << "CThostFtdcOrderField" << LEVEL_3_DELIMINATOR << *pOrder);
    }
}

void FTDCService::pushOrder(CThostFtdcInputOrderActionField *pOrder, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Order orderResponse;
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        if (!instruments) return;
        orderResponse.instrumentId = pOrder->InstrumentID;
        auto multiplier = instruments[hashInstrumentId(orderResponse.instrumentId)].minTickMultiplier;
        orderResponse.orderStatus = DELETE_FAILED;
        orderResponse.exchangeId = translateCtpExchangeId(pOrder->ExchangeID);
        orderResponse.internalOrderId = atoi(pOrder->OrderRef);
        strcpy(orderResponse.orderId, pOrder->OrderSysID);
        orderResponse.orderPrice = (int)(pOrder->LimitPrice * multiplier + 0.5);
        strcpy(orderResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        _riskControlModule.enqueue(orderResponse);
        OrderService::getInstance().pushOrder(orderResponse);
    }
    catch (const std::exception &e)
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

void FTDCService::pushOrder(CThostFtdcOrderActionField *pOrder, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Order orderResponse;
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        if (!instruments) return;
        orderResponse.instrumentId = pOrder->InstrumentID;
        auto multiplier = instruments[hashInstrumentId(orderResponse.instrumentId)].minTickMultiplier;
        orderResponse.orderStatus = DELETE_FAILED;
        orderResponse.exchangeId = translateCtpExchangeId(pOrder->ExchangeID);
        orderResponse.internalOrderId = atoi(pOrder->OrderRef);
        strcpy(orderResponse.orderId, pOrder->OrderSysID);
        orderResponse.orderPrice = (int)(pOrder->LimitPrice * multiplier + 0.5);
        strcpy(orderResponse.errorMessage, gb2312ToUtf8(pOrder->StatusMsg).c_str());
        _riskControlModule.enqueue(orderResponse);
        OrderService::getInstance().pushOrder(orderResponse);
    }
    catch (const std::exception &e)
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

void FTDCService::pushOrder(CThostFtdcInputOrderField *pOrder, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Order orderResponse;
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        orderResponse.instrumentId = pOrder->InstrumentID;
        auto multiplier = instruments[hashInstrumentId(orderResponse.instrumentId)].minTickMultiplier;
        orderResponse.orderStatus = INSERT_FAILED;
        orderResponse.exchangeId = translateCtpExchangeId(pOrder->ExchangeID);
        orderResponse.internalOrderId = atoi(pOrder->OrderRef);
        orderResponse.longShort = pOrder->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;
        orderResponse.openClose =  pOrder->CombOffsetFlag[0] == THOST_FTDC_OF_Open ? OPEN : CLOSE;
        if (pOrder->OrderPriceType == THOST_FTDC_OPT_AnyPrice)
        {
            orderResponse.orderType = ANY;
        }
        else if (pOrder->OrderPriceType == THOST_FTDC_OPT_LimitPrice)
        {
            orderResponse.orderType = LIMIT;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "未知的委托类型" << LEVEL_2_DELIMINATOR << "PriceType" << LEVEL_3_DELIMINATOR << pOrder->OrderPriceType);
        }
        if (pOrder->TimeCondition == THOST_FTDC_TC_IOC &&  pOrder->VolumeCondition == THOST_FTDC_VC_CV)
        {
            orderResponse.matchCondition = FOK;
        }
        else if (pOrder->TimeCondition == THOST_FTDC_TC_IOC &&  pOrder->VolumeCondition == THOST_FTDC_VC_AV)
        {
            orderResponse.matchCondition = FAK;
        }
        else if (pOrder->TimeCondition == THOST_FTDC_TC_GFD &&  pOrder->VolumeCondition == THOST_FTDC_VC_AV)
        {
            orderResponse.matchCondition = GFD;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "未知的成交条件" << LEVEL_2_DELIMINATOR << "TimeCondition" << LEVEL_3_DELIMINATOR << pOrder->TimeCondition
                    << LEVEL_2_DELIMINATOR << "VolumeCondition" << LEVEL_3_DELIMINATOR << pOrder->VolumeCondition);
        }
        orderResponse.volumeOriginalTotal = pOrder->VolumeTotalOriginal;
        orderResponse.orderPrice = (int)(pOrder->LimitPrice * multiplier + 0.5);

        strcpy(orderResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        OrderService::getInstance().updateOrderId(orderResponse);
        _riskControlModule.enqueue(orderResponse);
        OrderService::getInstance().pushOrder(orderResponse);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析InputOrder失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputOrderField" << LEVEL_3_DELIMINATOR << *pOrder
                <<LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析InputOrder失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputOrderField" << LEVEL_3_DELIMINATOR << *pOrder
                <<LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
    }
}

void FTDCService::pushExec(CThostFtdcExecOrderField *pExec)
{
	try
	{
		Exec execResponse;
		execResponse.instrumentId = pExec->InstrumentID;
		execResponse.exchangeId = translateCtpExchangeId(pExec->ExchangeID);
		execResponse.internalExecId = atoi(pExec->ExecOrderRef);
		execResponse.volume = pExec->Volume;
		execResponse.platformId = FTDC;
		strcpy(execResponse.errorMessage, gb2312ToUtf8(pExec->StatusMsg).c_str());
		strcpy(execResponse.execId, pExec->ExecOrderSysID);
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
		switch (pExec->OffsetFlag)
		{
		case THOST_FTDC_OF_Open:
			execResponse.openClose = OPEN;
			break;
		case THOST_FTDC_OF_Close:
			execResponse.openClose = CLOSE;
			break;
		case THOST_FTDC_OF_ForceClose:
			execResponse.openClose = FORCE_CLOSE;
			break;
		case THOST_FTDC_OF_CloseToday:
			execResponse.openClose = CLOSE_TODAY;
			break;
		default:
			execResponse.openClose = OPEN_CLOSE_UNINITIALIZED;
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
		OrderService::getInstance().pushExec(execResponse);
	}
	catch (const std::exception &e)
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

void FTDCService::pushExec(CThostFtdcInputExecOrderField *pExec, CThostFtdcRspInfoField *pRspInf)
{
	try
	{
		Exec execResponse;
		execResponse.instrumentId = pExec->InstrumentID;
		execResponse.exchangeId = translateCtpExchangeId(pExec->ExchangeID);
		execResponse.internalExecId = atoi(pExec->ExecOrderRef);
		execResponse.volume = pExec->Volume;
		execResponse.platformId = FTDC;
		strcpy(execResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());

		execResponse.execStatus = ExecStatus::ERROR_STATUS;

		switch (pExec->OffsetFlag)
		{
		case THOST_FTDC_OF_Open:
			execResponse.openClose = OPEN;
			break;
		case THOST_FTDC_OF_Close:
			execResponse.openClose = CLOSE;
			break;
		case THOST_FTDC_OF_ForceClose:
			execResponse.openClose = FORCE_CLOSE;
			break;
		case THOST_FTDC_OF_CloseToday:
			execResponse.openClose = CLOSE_TODAY;
			break;
		default:
			execResponse.openClose = OPEN_CLOSE_UNINITIALIZED;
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
		OrderService::getInstance().pushExec(execResponse);
	}
	catch (const std::exception &e)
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

//void FTDCService::pushExec(CThostFtdcInputExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf)
//{
//}
//
//void FTDCService::pushExec(CThostFtdcExecOrderActionField *pExec, CThostFtdcRspInfoField *pRspInf)
//{
//}

void FTDCService::pushTrade(CThostFtdcTradeField *pTrade)
{
    static std::atomic<uint64_t> uniqueTradeIdForToday(0);
    try
    {
        Trade tradeResponse;
        tradeResponse.instrumentId = pTrade->InstrumentID;
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        char timeString[CHAR_SMALL_SIZE];
        timeString[6] = '\0';
        timeString[0] = pTrade->TradeTime[0];
        timeString[1] = pTrade->TradeTime[1];
        timeString[2] = pTrade->TradeTime[3];
        timeString[3] = pTrade->TradeTime[4];
        timeString[4] = pTrade->TradeTime[6];
        timeString[5] = pTrade->TradeTime[7];
        auto updateTime = atoll(timeString);
        auto updateDate = atoll(pTrade->TradingDay);
        tradeResponse.tradeTime = updateDate * 1000000 + updateTime;
        tradeResponse.tradeId = tradeResponse.tradeTime * 1000 + ((uniqueTradeIdForToday++) % 1000);
        strcpy(tradeResponse.orderId, pTrade->OrderSysID);
        tradeResponse.internalOrderId = atoi(pTrade->OrderRef);
        tradeResponse.longShort = pTrade->Direction == THOST_FTDC_D_Buy ? LongShort::LONG_ : LongShort::SHORT_;
        switch(pTrade->OffsetFlag)
        {
            case THOST_FTDC_OF_Open:
                tradeResponse.openClose = OPEN;
                break;
            case THOST_FTDC_OF_Close:
            case THOST_FTDC_OF_CloseYesterday:
                tradeResponse.openClose = CLOSE;
                break;
            case THOST_FTDC_OF_ForceClose:
                tradeResponse.openClose = FORCE_CLOSE;
                break;
            case THOST_FTDC_OF_CloseToday:
                tradeResponse.openClose = CLOSE_TODAY;
                break;
            default:
                tradeResponse.openClose = OPEN_CLOSE_UNINITIALIZED; 
                break;
        }
        tradeResponse.volumeTraded = pTrade->Volume;
        auto index = hashInstrumentId(tradeResponse.instrumentId);
        if (index < 0 || index >= instrumentsSize) return;
        int multiplier = instruments[index].minTickMultiplier;
        tradeResponse.tradedPrice = (int)(pTrade->Price * multiplier + 0.5);
        tradeResponse.platformId = FTDC;
        tradeResponse.exchangeId = translateCtpExchangeId(pTrade->ExchangeID);
        OrderService::getInstance().pushTrade(tradeResponse);
        QuoteService::getInstance().pushTrade(tradeResponse);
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
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC Release Exception: " << e.what());
    }
    catch (const char *e)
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
        LOG4CPLUS_INFO(_logger, "交易前置连接成功。");
        unique_lock<mutex> lck(_syncQueryMutex);
        _isTradeConnected = true;
        _queryConditionVariable.notify_all();

        // 此处不释放lock因为登录失败会导致前置断开再重连从而再次登录直到成功，只要标志位是false即可
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC OnFrontConnected Exception: " << e.what());
    }
    catch (const char *e)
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
            break;
    }
    _isTradeConnected = false;
}

void FTDCService::OnHeartBeatWarning(int nTimeLapse)
{
    // 此函数已禁
}

void FTDCService::OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    try
    {
        if (pRspInfo->ErrorID)
        {
			cout << "交易验证失败:"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << endl;
            LOG4CPLUS_ERROR(_logger, "交易验证失败:" 
                    << LEVEL_2_DELIMINATOR  << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "交易认证成功.");
            unique_lock<mutex> lck(_syncQueryMutex);
            _isTradeAuthenticated = true;
            _queryConditionVariable.notify_all();
        }
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC OnRspAuthenticate Exception: " << e.what());
    }
}

void FTDCService::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    try
    {
        if (pRspInfo->ErrorID)
        {
			cout << "交易登录错误"
				<< LEVEL_2_DELIMINATOR << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << endl;
            LOG4CPLUS_ERROR(_logger, "交易登录错误" 
                    << LEVEL_2_DELIMINATOR  << "ErrorMessage" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg));
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "交易登录成功["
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
                    << "]");
            //orderIdGenerator = std::stoi(pRspUserLogin->MaxOrderRef);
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
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "FTDC OnRspUserLogin Exception: ...");
    }
}

void FTDCService::OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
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

void FTDCService::OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	cout << "交易请求错误"
		<< LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID
		<< LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << '}' << endl;
    LOG4CPLUS_ERROR(_logger, "交易请求错误" 
            << LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID 
            << LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg) << '}');
}

///报单被交易核心拒绝
void FTDCService::OnRspOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pInputOrder != nullptr && pRspInfo != nullptr)
    {
        LOG4CPLUS_ERROR(_logger, "报单被交易核心拒绝" 
                << LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR <<pRspInfo->ErrorID 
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
void FTDCService::OnErrRtnOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo)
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
void FTDCService::OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pInputOrderAction != nullptr && pRspInfo != nullptr)
    {
        if (pInputOrderAction->FrontID != _frontID || pInputOrderAction->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "回报非本Session所有[" << *pInputOrderAction << "]");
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
void FTDCService::OnErrRtnOrderAction(CThostFtdcOrderActionField *pOrderAction, CThostFtdcRspInfoField *pRspInfo)
{
    if (pOrderAction != nullptr && pRspInfo != nullptr)
    {
        LOG4CPLUS_ERROR(_logger, "撤单被交易所拒绝"
                << LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID 
                << LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
                << LEVEL_2_DELIMINATOR << "ResponseInfo" << LEVEL_3_DELIMINATOR << *pOrderAction);
        if (pOrderAction->FrontID != _frontID || pOrderAction->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "回报非本Session所有[" << *pOrderAction << "]");
            return;
        }
        pushOrder(pOrderAction, pRspInfo);
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "OnRspOrderAction Error: pOrderAction or pRspInfo is nullptr.");
    }
}

void FTDCService::OnRtnOrder(CThostFtdcOrderField *pOrder)
{
    if (pOrder != nullptr)
    {
        if (pOrder->FrontID != _frontID || pOrder->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "回报非本Session所有[" << *pOrder << "]");
            return;
        }
        pushOrder(pOrder);
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "OnRtnOrder Error: pOrder is nullptr.");
    }
}

void FTDCService::OnRtnTrade(CThostFtdcTradeField *pTrade)
{
    if (pTrade != nullptr)
    {
        pushTrade(pTrade);
        LOG4CPLUS_INFO(_logger, *pTrade);
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "OnRtnTrade Error: pTrade is nullptr.");
    }
}

void FTDCService::OnRspQryInstrument(CThostFtdcInstrumentField *pInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pInstrument != nullptr)
    {
        if (pInstrument->IsTrading)
        {
            Instrument instrument;
            instrument.platformId = FTDC;
            //合约名称
            strcpy(instrument.instrumentName, gb2312ToUtf8(pInstrument->InstrumentName).c_str());
            //合约代码
            strcpy(instrument.instrumentId, pInstrument->InstrumentID);
            //最小Tick
            instrument.minimumTick = pInstrument->PriceTick;
            //Tick乘数
            instrument.minTickMultiplier = pInstrument->PriceTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);
            //交易所
            instrument.exchangeId = translateCtpExchangeId(pInstrument->ExchangeID);
            //合约乘数
            instrument.instrumentMultiplier = pInstrument->VolumeMultiple;
            switch (pInstrument->ProductClass)
            {
                case THOST_FTDC_PC_Futures:
                    instrument.instrumentType = InstrumentType::Futures;
                    strcpy(instrument.baseInstrumentId, pInstrument->InstrumentID);
                    instrument.strike = 0;
                    instrument.isCall = NOT_APPLICABLE;
                    break;
                case THOST_FTDC_PC_Options:
                    instrument.instrumentType = InstrumentType::Options;
                    strcpy(instrument.baseInstrumentId, pInstrument->UnderlyingInstrID);
                    instrument.strike = pInstrument->StrikePrice * instrument.minTickMultiplier;
                    instrument.isCall = pInstrument->OptionsType == THOST_FTDC_CP_CallOptions ? CALL : PUT;
                    break;
                case THOST_FTDC_PC_Combination:
                    instrument.instrumentType = InstrumentType::Combinations;
                    instrument.strike = 0;
                    instrument.isCall = NOT_APPLICABLE;
                    break;
                case THOST_FTDC_PC_Spot:
                    instrument.instrumentType = InstrumentType::Stock;
                    strcpy(instrument.baseInstrumentId, pInstrument->InstrumentID);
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
                    strcpy(instrument.baseInstrumentId, pInstrument->UnderlyingInstrID);
                    instrument.strike = pInstrument->StrikePrice * instrument.minTickMultiplier;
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
            string underlyingId = instrument.baseInstrumentId;
            smatch m;
            regex_search(underlyingId, m, _underlyingAssetRegex);
            if (m[1].length() != 0)
                strcpy(instrument.underlyingId, m[1].str().c_str());
            else
                strcpy(instrument.underlyingId, m[0].str().c_str());
            //strcpy(instrument.underlyingId, pInstrument->UnderlyingInstrID);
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

void FTDCService::OnRspQryInvestorPosition(CThostFtdcInvestorPositionField *pPosition, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pRspInfo && pRspInfo->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "查询持仓回调错误[ErrorId=" << pRspInfo->ErrorID << LEVEL_2_DELIMINATOR << "ErrorMsg="  << gb2312ToUtf8(pRspInfo->ErrorMsg));
        return;
    }
    if (pPosition)
    {
		LOG4CPLUS_DEBUG(_logger, "查询持仓回调OnRspQryInvestorPosition：" << *pPosition);

        PositionInfo &position = _queryPositionsMap[pPosition->InstrumentID];
        position.instrumentId = pPosition->InstrumentID;
        switch(pPosition->PosiDirection)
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

void FTDCService::OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo,
        int nRequestID, bool bIsLast)
{
    if (pRspInfo->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "投资者结算确认错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
    }
    else
    {
        LOG4CPLUS_INFO(_logger, "投资者结算确认成功[" << "AccountId=" << pSettlementInfoConfirm->AccountID << "]");
        unique_lock<mutex> lck(_syncQueryMutex);
        _isSettlementConfirmed = true;
        _queryConditionVariable.notify_all();
    }
}

void FTDCService::OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField *pInstrumentStatus)
{
	OnRtnInstrumentStatusCtp(*pInstrumentStatus);
}

void FTDCService::OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pRspInfo && pRspInfo->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "查询账户资金错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
    }
    else
    {
        //LOG4CPLUS_INFO(_logger, "查询账户资金成功-");
        LOG4CPLUS_INFO(_logger,  "查询账户资金成功[" << setiosflags(ios::fixed) << setprecision(2)
			<< "AccountID=" << pTradingAccount->AccountID
            << ", 前账户权益" << pTradingAccount->PreBalance << ", 账户权益" << pTradingAccount->Balance 
            << ", 当前保证金=" << pTradingAccount->CurrMargin << ", 手续费=" << pTradingAccount->Commission
            << ", 当前交易所保证金=" << pTradingAccount->ExchangeMargin << ", 手续费=" << pTradingAccount->Commission
            << ", 可用资金=" << pTradingAccount->Available << ", 可取资金=" << pTradingAccount->WithdrawQuota 
            << ", 资金差额=" << pTradingAccount->CashIn 
            << ", 持仓盈亏=" << pTradingAccount->PositionProfit << ", 平仓盈亏=" << pTradingAccount->CloseProfit); 
        unique_lock<mutex> lck(_syncQueryMutex);
        _isAccountQueried = true;
        _queryConditionVariable.notify_all();
    }
}

void FTDCService::OnRspQrySettlementInfo(CThostFtdcSettlementInfoField *pSettlementInfo, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    static int count = 0;
    if (pRspInfo && pRspInfo->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "查询账户结算错误！" << gb2312ToUtf8(pRspInfo->ErrorMsg));
    }
    else if(pSettlementInfo)
    {
        LOG4CPLUS_INFO(_logger,  "查询账户结算成功["  << fixed << "AccountID=" << pSettlementInfo->AccountID
                << "|TradingDay=" << pSettlementInfo->TradingDay << "|Content=" << pSettlementInfo->Content);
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

///执行宣告录入请求响应
void FTDCService::OnRspExecOrderInsert(CThostFtdcInputExecOrderField *pInputExecOrder, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputExecOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权特别测试：OnRspExecOrderInsert"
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
void FTDCService::OnRspExecOrderAction(CThostFtdcInputExecOrderActionField *pInputExecOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (pInputExecOrderAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权特别测试：OnRspExecOrderAction"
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
void FTDCService::OnRtnExecOrder(CThostFtdcExecOrderField *pExecOrder)
{
	if (pExecOrder)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权特别测试：OnRtnExecOrder" << LEVEL_2_DELIMINATOR << *pExecOrder);
		if (pExecOrder->FrontID != _frontID || pExecOrder->SessionID != _sessionID)
		{
			LOG4CPLUS_DEBUG(_logger, "行弃权回报非本Session所有[" << *pExecOrder << "]");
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
void FTDCService::OnErrRtnExecOrderInsert(CThostFtdcInputExecOrderField *pInputExecOrder, CThostFtdcRspInfoField *pRspInfo)
{
	if (pInputExecOrder != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权特别测试：OnErrRtnExecOrderInsert"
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
void FTDCService::OnErrRtnExecOrderAction(CThostFtdcExecOrderActionField *pExecOrderAction, CThostFtdcRspInfoField *pRspInfo)
{
	if (pExecOrderAction != nullptr && pRspInfo != nullptr)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权特别测试：OnErrRtnExecOrderAction"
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

ReturnType FTDCService::sendOrder(Order const& order_)
{
    if (!_riskControlModule.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "SendOrder插入下单队列成功：" << order_);
    return Success;
}

ReturnType FTDCService::sendExec(Exec const& exec_)
{
	if (!_riskControlModule.enqueue(exec_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}
	LOG4CPLUS_INFO(_logger, "sendExec插入下单队列成功：" << exec_);
	return Success;
}

ReturnType FTDCService::deleteOrder(Order const& order_)
{
    if (!_riskControlModule.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "DeleteOrder插入撤单队列成功：" << order_);
    return Success;
}

ReturnType FTDCService::deleteExec(Exec const& exec_)
{
	if (!_riskControlModule.enqueue(exec_))
	{
		LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
		exit(1);
	}
	LOG4CPLUS_INFO(_logger, "deleteExec插入撤单队列成功：" << exec_);
	return Success;
}

// 为保证偶尔的出错不影响后续撤单，此函数不抛异常，异常由ReturnType返回
ReturnType FTDCService::rawDeleteOrder(Order & order_) noexcept
{
    CThostFtdcInputOrderActionField order;
    memset(&order, 0, sizeof(order));
    strcpy(order.BrokerID , COMPANY_ID);
    strcpy(order.InvestorID, INVESTOR_ID);
    strcpy(order.InstrumentID, order_.instrumentId.c_str());
    sprintf(order.OrderRef, "%d", order_.internalOrderId);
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

// 为保证偶尔的出错不影响后续下单，此函数不抛异常
ReturnType FTDCService::rawSendOrder(Order & order_) noexcept
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto index = hashInstrumentId(order_.instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        strcpy(order_.errorMessage, "Unknown Instrument");
        return SendingOrderFailure;
    }
    CThostFtdcInputOrderField order;
    memset(&order, 0, sizeof(order));
    strcpy(order.BrokerID , COMPANY_ID);
    strcpy(order.InvestorID, INVESTOR_ID);
    strcpy(order.InstrumentID, order_.instrumentId.c_str());
    sprintf(order.OrderRef, "%d", order_.internalOrderId);
    order.VolumeTotalOriginal = order_.volumeOriginalTotal;
    switch (order_.orderType)
    {
        case LIMIT: 
            order.OrderPriceType = THOST_FTDC_OPT_LimitPrice; 
            break;
        case ANY:
            order.OrderPriceType = THOST_FTDC_OPT_AnyPrice;
            break;
        default:
            strcpy(order_.errorMessage, "Unknown OrderType");
            return SendingOrderFailure;
    }
    switch(order_.longShort)
    {
        case LONG_:
            order.Direction = THOST_FTDC_D_Buy;
            break;
        case SHORT_:
            order.Direction = THOST_FTDC_D_Sell;
            break;
        default:
            strcpy(order_.errorMessage, "Unknown LongShort");
            return SendingOrderFailure;
    }
    switch(order_.openClose)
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
            strcpy(order_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    }
            
    order.CombHedgeFlag[0] = THOST_FTDC_HF_Speculation;

    switch(order_.matchCondition)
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
            strcpy(order_.errorMessage, "Unknown MatchCondition");
            return SendingOrderFailure;
    }

    order.MinVolume = 1;
    order.ContingentCondition = THOST_FTDC_CC_Immediately;
    order.ForceCloseReason = THOST_FTDC_FCC_NotForceClose;
    order.IsAutoSuspend = 0;
    order.RequestID = _requestId;
    order.UserForceClose = 0;
    order.LimitPrice = static_cast<double>(order_.orderPrice) / instruments[index].minTickMultiplier; 
    int ret = _pTraderAPI->ReqOrderInsert(&order, _requestId++);
    if (ret < 0)
    {
        strcpy(order_.errorMessage, "SendOrderFailed");
        return SendingOrderFailure;
    }
    else
    {
        return Success;
    }
}

ReturnType FTDCService::rawDeleteQuote(Quote & quote_) noexcept
{
    CThostFtdcInputQuoteActionField quote;
    memset(&quote, 0, sizeof(quote));
    strcpy(quote.BrokerID , COMPANY_ID);
    strcpy(quote.InvestorID, INVESTOR_ID);
    strcpy(quote.InstrumentID, quote_.instrumentId.c_str());
    sprintf(quote.QuoteRef, "% 12d", quote_.internalQuoteId);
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

ReturnType FTDCService::rawSendQuote(Quote & quote_) noexcept
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto index = hashInstrumentId(quote_.instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        strcpy(quote_.errorMessage, "Unknown Instrument");
        return SendingOrderFailure;
    }
    CThostFtdcInputQuoteField ftdcQuote;
    memset(&ftdcQuote, 0, sizeof(ftdcQuote));
    strcpy(ftdcQuote.BrokerID , COMPANY_ID);
    strcpy(ftdcQuote.InvestorID, INVESTOR_ID);
    strcpy(ftdcQuote.InstrumentID, quote_.instrumentId.c_str());
    sprintf(ftdcQuote.QuoteRef, "% 12d", quote_.internalQuoteId);
    sprintf(ftdcQuote.BidOrderRef, "% 12d", quote_.bidInternalOrderId);
    sprintf(ftdcQuote.AskOrderRef, "% 12d", quote_.askInternalOrderId);
    sprintf(ftdcQuote.BusinessUnit, "% 12d", 1001);
    strcpy(ftdcQuote.ForQuoteSysID, quote_.quoteRequestId);
    //sprintf(ftdcQuote.QuoteRef, "% 12d", 1);
    //sprintf(ftdcQuote.BidOrderRef, "% 12d", 4);
    //sprintf(ftdcQuote.AskOrderRef, "% 12d", 3);
    ftdcQuote.BidVolume = quote_.bidVolumeOriginalTotal;
    ftdcQuote.AskVolume = quote_.askVolumeOriginalTotal;
    switch(quote_.bidOpenClose)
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
            strcpy(quote_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    }
    switch(quote_.askOpenClose)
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
            strcpy(quote_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    }
    ftdcQuote.BidHedgeFlag = THOST_FTDC_HF_Speculation;
    ftdcQuote.AskHedgeFlag = THOST_FTDC_HF_Speculation;
    ftdcQuote.RequestID = _requestId++;
    ftdcQuote.BidPrice = static_cast<double>(quote_.bidOrderPrice) / instruments[index].minTickMultiplier;
    ftdcQuote.AskPrice = static_cast<double>(quote_.askOrderPrice) / instruments[index].minTickMultiplier; 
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

// 允许抛异常，可能是
//     1. 根网初始化或登录不成功
//     2. 根网销毁不成功
//     3. _riskControlModule操作异常，此情况应很少发生，若发生则比较严重，程序不应再继续
//  只被start函数调用，异常处理由start函数负责
void FTDCService::processSendingOrders(int k)
{
    try
    {
        while (_runningFlags[k] == true)
        {
			OrderQuoteExec orderQuoteExec;
            if (_riskControlModule.dequeue(orderQuoteExec))
            {
                visit([this](auto&& arg){processOrderQuoteExec(arg);}, orderQuoteExec);
            }
            std::this_thread::sleep_for(1us);
        }
    }
    catch(...)
    {
        throw InternalErrorCode::FTDC_SENDORDER_FAILURE;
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
        if (int ret =_pTraderAPI->ReqQryInstrument(&reqQryInstrument, _requestId++))
        {
            LOG4CPLUS_ERROR(_logger, "CTP查询所有合约请求出错" << LEVEL_2_DELIMINATOR << "ErrorId" << LEVEL_3_DELIMINATOR << ret);
            throw InternalErrorCode::FTDC_BAD_QUERY;
        }
        {
            unique_lock<mutex> lck(_syncQueryMutex);
            if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _queryFinishFlag;}))
            {
                LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求超时.");
                throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
            }
        }

        _queryFinishFlag = false;
        CThostFtdcQryInvestorPositionField request;
        memset(&request, 0, sizeof(request));
        strcpy(request.BrokerID, COMPANY_ID);
        strcpy(request.InvestorID, INVESTOR_ID);
        //strcpy(request.InstrumentID, instrument.instrumentId);
        //strcpy(request.ExchangeID, instrument.exchangeId);

		_queryPositionsMap.clear();
        int ret;
        while ((ret =_pTraderAPI->ReqQryInvestorPosition(&request, _requestId++)) == -3)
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
            if(!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this]{return _queryFinishFlag;}))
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
        cout << "Average Hash Time is: "<< totalTime / rounds / instrumentIds.size() 
            << ", Max Hash Time is: " << maxTime / instrumentIds.size() 
            << ", Min Hash Time is: " << minTime / instrumentIds.size() << endl;

        int count = 0;
        for (auto &instrument : _queryInstrumentsVector)
        {
            map<string, PositionInfo>::iterator position;
            if ((position = _queryPositionsMap.find(instrument.instrumentId)) != _queryPositionsMap.end())
            {
                instrument.totalLongPosition = position->second.longPosition - position->second.longExerciseFrozen;
                instrument.totalShortPosition = position->second.shortPosition - position->second.shortExerciseFrozen;
                instrument.todayLongPosition = position->second.todayLongPosition - position->second.longExerciseFrozen;
                instrument.todayShortPosition = position->second.todayShortPosition - position->second.shortExerciseFrozen;
                instrument.presettlePrice = position->second.preSettlePrice;
            }
            else
            {
                instrument.totalLongPosition = 0;
                instrument.totalShortPosition = 0;
                instrument.todayLongPosition = 0;
                instrument.todayShortPosition = 0;
            }
            LOG4CPLUS_INFO(_logger, "CTP查询获得合约(" << ++count << "/" << _queryInstrumentsVector.size() << ")[" << toString(instrument) << "]");
        }
        return _queryInstrumentsVector;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger,  "下载CTP合约时出错.");
        //throw InternalErrorCode::FTDC_QUERY_ERROR;
    }

    return result;
}

///Quote通知
void FTDCService::OnRtnQuote(CThostFtdcQuoteField *pQuote) 
{
    if (pQuote != nullptr)
    {
        if (pQuote->FrontID != _frontID || pQuote->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "回报非本Session所有[" << *pQuote << "]");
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
void FTDCService::OnRspQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    if (pInputQuote != nullptr && pRspInfo != nullptr)
    {
        LOG4CPLUS_ERROR(_logger, "Quote录入请求响应" 
                << LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR <<pRspInfo->ErrorID 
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
void FTDCService::OnErrRtnQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo) 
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
void FTDCService::OnRspQuoteAction(CThostFtdcInputQuoteActionField *pInputQuoteAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast) 
{
    if (pInputQuoteAction != nullptr && pRspInfo != nullptr)
    {
        if (pInputQuoteAction->FrontID != _frontID || pInputQuoteAction->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "Quote非本Session所有[" << *pInputQuoteAction << "]");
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
void FTDCService::OnErrRtnQuoteAction(CThostFtdcQuoteActionField *pQuoteAction, CThostFtdcRspInfoField *pRspInfo)
{
    if (pQuoteAction != nullptr && pRspInfo != nullptr)
    {
        LOG4CPLUS_ERROR(_logger, "撤Quote被交易所拒绝"
                << LEVEL_2_DELIMINATOR << "错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID 
                << LEVEL_2_DELIMINATOR << "错误信息" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(pRspInfo->ErrorMsg)
                << LEVEL_2_DELIMINATOR << "ResponseInfo" << LEVEL_3_DELIMINATOR << *pQuoteAction);
        if (pQuoteAction->FrontID != _frontID || pQuoteAction->SessionID != _sessionID)
        {
            LOG4CPLUS_DEBUG(_logger, "回报非本Session所有[" << *pQuoteAction << "]");
            return;
        }
        pushQuote(pQuoteAction, pRspInfo);
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "OnRspQuoteAction Error: pQuoteAction or pRspInfo is nullptr.");
    }
}

void FTDCService::pushQuote(CThostFtdcQuoteField *pQuote)
{
    LOG4CPLUS_INFO(_logger, *pQuote);
    try
    {
        Quote quoteResponse;
        switch (pQuote->QuoteStatus)
        {
        case THOST_FTDC_OST_AllTraded:
            quoteResponse.quoteStatus = FILLED;
            break;
        case THOST_FTDC_OST_PartTradedQueueing:
            quoteResponse.quoteStatus = PARTIAL_FILLED;
            break;
        case THOST_FTDC_OST_PartTradedNotQueueing:
            quoteResponse.quoteStatus = PARTIAL_DELETED;
            break;
        case THOST_FTDC_OST_NoTradeQueueing:
            quoteResponse.quoteStatus = EXCHANGE_ORDER;
            break;
        case THOST_FTDC_OST_Canceled:
			if (pQuote->OrderSubmitStatus == THOST_FTDC_OSS_InsertRejected)
			{
				quoteResponse.quoteStatus = INSERT_FAILED;
			}
			else
			{
				quoteResponse.quoteStatus = DELETED;
			}
            break;
        default:
            //LOG4CPLUS_ERROR(_logger, "未知的Quote状态" << LEVEL_2_DELIMINATOR << "Quote" << LEVEL_3_DELIMINATOR << quoteResponse);
            return;
            /*switch(pQuote->OrderSubmitStatus)
            {
                case THOST_FTDC_OSS_InsertSubmitted:
                    quoteResponse.quoteStatus = PENDING_ADD;
                    break;
                case THOST_FTDC_OSS_CancelSubmitted:
                    quoteResponse.quoteStatus = PENDING_DELETE;
                    break;
                case THOST_FTDC_OSS_InsertRejected:
                    quoteResponse.quoteStatus = INSERT_FAILED;
                    break;
                case THOST_FTDC_OSS_CancelRejected:
                    quoteResponse.quoteStatus = DELETE_FAILED;
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "未处理的报单提交状态" << LEVEL_2_DELIMINATOR << "Quote" << LEVEL_3_DELIMINATOR << quoteResponse);
                    break;
            }
            */
            break;
        }
        quoteResponse.instrumentId = pQuote->InstrumentID;
        auto instruments = InstrumentManager::getInstance().getInstruments();
        int multiplier = instruments[hashInstrumentId(quoteResponse.instrumentId)].minTickMultiplier;

        quoteResponse.exchangeId = translateCtpExchangeId(pQuote->ExchangeID);
        strcpy(quoteResponse.quoteId, pQuote-> QuoteSysID);
        strcpy(quoteResponse.bidOrderId, pQuote-> BidOrderSysID);
        strcpy(quoteResponse.askOrderId, pQuote-> AskOrderSysID);
        quoteResponse.internalQuoteId = atoi(pQuote-> QuoteRef);
        quoteResponse.bidInternalOrderId = atoi(pQuote-> BidOrderRef);
        quoteResponse.askInternalOrderId = atoi(pQuote-> AskOrderRef);
        quoteResponse.bidOpenClose =  pQuote->BidOffsetFlag == THOST_FTDC_OF_Open ? OPEN : CLOSE;
        quoteResponse.askOpenClose =  pQuote->AskOffsetFlag == THOST_FTDC_OF_Open ? OPEN : CLOSE;
        switch(quoteResponse.quoteStatus)
        {
        case DELETED:
        case PARTIAL_DELETED:
            quoteResponse.bidVolumeTotal = 0;
            quoteResponse.askVolumeTotal = 0;
            break;
        default:
            quoteResponse.bidVolumeTotal = pQuote->BidVolume;
            quoteResponse.askVolumeTotal = pQuote->AskVolume;
            break;
        }
        quoteResponse.bidOrderPrice = (int)(pQuote->BidPrice * multiplier + 0.5);
        quoteResponse.askOrderPrice = (int)(pQuote->AskPrice * multiplier + 0.5);
        strcpy(quoteResponse.errorMessage, gb2312ToUtf8(pQuote->StatusMsg).c_str());
        if (pQuote->InsertTime[0] != '\0')
        {
            char timeString[CHAR_SMALL_SIZE];
            timeString[6] = '\0';
            timeString[0] = pQuote->InsertTime[0];
            timeString[1] = pQuote->InsertTime[1];
            timeString[2] = pQuote->InsertTime[3];
            timeString[3] = pQuote->InsertTime[4];
            timeString[4] = pQuote->InsertTime[6];
            timeString[5] = pQuote->InsertTime[7];
            auto updateTime = atoll(timeString);
            auto updateDate = atoll(pQuote->TradingDay);
            quoteResponse.insertTime = updateDate * 1000000 + updateTime;
        }
        else
            quoteResponse.insertTime = -1;
        if (pQuote->CancelTime[0] != '\0')
        {
            char timeString[CHAR_SMALL_SIZE];
            timeString[6] = '\0';
            timeString[0] = pQuote->CancelTime[0];
            timeString[1] = pQuote->CancelTime[1];
            timeString[2] = pQuote->CancelTime[3];
            timeString[3] = pQuote->CancelTime[4];
            timeString[4] = pQuote->CancelTime[6];
            timeString[5] = pQuote->CancelTime[7];
            auto updateTime = atoll(timeString);
            auto updateDate = atoll(pQuote->TradingDay);
            quoteResponse.cancelTime = updateDate * 1000000 + updateTime;
        }
        else
            quoteResponse.cancelTime = -1;
        strcpy(quoteResponse.quoteRequestId, pQuote->ForQuoteSysID);

        _riskControlModule.enqueue(quoteResponse);
        QuoteService::getInstance().pushQuote(quoteResponse);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析Quote回报失败" << LEVEL_2_DELIMINATOR << "CThostFtdcQuoteField" << LEVEL_3_DELIMINATOR << *pQuote);
    }
}

void FTDCService::pushQuote(CThostFtdcInputQuoteActionField *pQuote, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Quote quoteResponse;
        quoteResponse.instrumentId = pQuote->InstrumentID;
        quoteResponse.quoteStatus = DELETE_FAILED;
        quoteResponse.bidOrderStatus = DELETE_FAILED;
        quoteResponse.askOrderStatus = DELETE_FAILED;
        quoteResponse.exchangeId = translateCtpExchangeId(pQuote->ExchangeID);
        quoteResponse.internalQuoteId = atoi(pQuote->QuoteRef);
        strcpy(quoteResponse.quoteId, pQuote->QuoteSysID);
        strcpy(quoteResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        _riskControlModule.enqueue(quoteResponse);
        QuoteService::getInstance().pushQuote(quoteResponse);
    }
    catch (const std::exception &e)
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

void FTDCService::pushQuote(CThostFtdcQuoteActionField *pQuote, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Quote quoteResponse;
        quoteResponse.instrumentId = pQuote->InstrumentID;
        quoteResponse.quoteStatus = DELETE_FAILED;
        quoteResponse.exchangeId = translateCtpExchangeId(pQuote->ExchangeID);
        quoteResponse.internalQuoteId = atoi(pQuote->QuoteRef);
        strcpy(quoteResponse.quoteId, pQuote->QuoteSysID);
        strcpy(quoteResponse.errorMessage, gb2312ToUtf8(pQuote->StatusMsg).c_str());
        _riskControlModule.enqueue(quoteResponse);
        QuoteService::getInstance().pushQuote(quoteResponse);
    }
    catch (const std::exception &e)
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

void FTDCService::pushQuote(CThostFtdcInputQuoteField *pQuote, CThostFtdcRspInfoField *pRspInf)
{
    try
    {
        Quote quoteResponse;
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        quoteResponse.instrumentId = pQuote->InstrumentID;
        quoteResponse.exchangeId = translateCtpExchangeId(pQuote->ExchangeID);
        auto multiplier = instruments[hashInstrumentId(quoteResponse.instrumentId)].minTickMultiplier;
        quoteResponse.quoteStatus = INSERT_FAILED;
        quoteResponse.exchangeId = translateCtpExchangeId(pQuote->ExchangeID);
        quoteResponse.internalQuoteId = atoi(pQuote->QuoteRef);
        quoteResponse.bidInternalOrderId = atoi(pQuote->BidOrderRef);
        quoteResponse.askInternalOrderId = atoi(pQuote->AskOrderRef);
        switch(pQuote->BidOffsetFlag)
        {
            case THOST_FTDC_OF_Open:
                quoteResponse.bidOpenClose =  OPEN;
                break;
            case THOST_FTDC_OF_Close:
                quoteResponse.bidOpenClose =  CLOSE;
                break;
            case THOST_FTDC_OF_ForceClose:
                quoteResponse.bidOpenClose =  FORCE_CLOSE;
                break;
            case THOST_FTDC_OF_CloseToday:
                quoteResponse.bidOpenClose =  CLOSE_TODAY;
                break;
            default:
                quoteResponse.bidOpenClose =  OPEN_CLOSE_UNINITIALIZED;
                break;
        }
        switch(pQuote->AskOffsetFlag)
        {
            case THOST_FTDC_OF_Open:
                quoteResponse.askOpenClose =  OPEN;
                break;
            case THOST_FTDC_OF_Close:
                quoteResponse.askOpenClose =  CLOSE;
                break;
            case THOST_FTDC_OF_ForceClose:
                quoteResponse.askOpenClose =  FORCE_CLOSE;
                break;
            case THOST_FTDC_OF_CloseToday:
                quoteResponse.askOpenClose =  CLOSE_TODAY;
                break;
            default:
                quoteResponse.askOpenClose =  OPEN_CLOSE_UNINITIALIZED;
                break;
        }
        quoteResponse.bidVolumeTotal = pQuote->BidVolume;
        quoteResponse.askVolumeTotal = pQuote->AskVolume;
        quoteResponse.bidOrderPrice = (int)(pQuote->BidPrice * multiplier + 0.5);
        quoteResponse.askOrderPrice = (int)(pQuote->AskPrice * multiplier + 0.5);
        strcpy(quoteResponse.quoteRequestId, pQuote->ForQuoteSysID);

        strcpy(quoteResponse.errorMessage, gb2312ToUtf8(pRspInf->ErrorMsg).c_str());
        //QuoteService::getInstance().updateQuoteId(quoteResponse);
        _riskControlModule.enqueue(quoteResponse);
        QuoteService::getInstance().pushQuote(quoteResponse);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析InputQuote失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputQuoteField" << LEVEL_3_DELIMINATOR << *pQuote
                <<LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析InputQuote失败" << LEVEL_2_DELIMINATOR << "CThostFtdcInputQuoteField" << LEVEL_3_DELIMINATOR << *pQuote
                <<LEVEL_2_DELIMINATOR << "Exception Info" << LEVEL_3_DELIMINATOR << "...");
    }
}

ReturnType FTDCService::sendQuote(Quote const& quote_)
{
    if (!_riskControlModule.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }

    LOG4CPLUS_INFO(_logger, "SendQuote插入自成交检查队列成功：" << quote_);
    return Success;
}

ReturnType FTDCService::deleteQuote(Quote const& quote_)
{
    if (!_riskControlModule.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "DeleteQuote插入撤单队列成功：" << quote_);
    return Success;
}

void FTDCService::OnRtnForQuoteRsp(CThostFtdcForQuoteRspField *pForQuoteRsp)
{
    //MarketDataServiceNew::getInstance().OnRtnForQuoteRsp(pForQuoteRsp);
	LOG4CPLUS_INFO(_logger, "OnRtnForQuoteRsp: " << *pForQuoteRsp);
}

void FTDCService::OnRspQryTrade(CThostFtdcTradeField *pTrade, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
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

void FTDCService::processOrderQuoteExec(Order & order_)
{
    switch(order_.orderStatus)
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
            LOG4CPLUS_ERROR(_logger, "Wrong status for sending to exchange...");
            break;
    }
}

void FTDCService::processOrderQuoteExec(Quote & quote_)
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

void FTDCService::processOrderQuoteExec(Exec & exec_)
{
	switch (exec_.execStatus)
	{
	case PENDING_DELETE:
	{
		ReturnType returnType = rawDeleteExec(exec_);
		if (returnType != Success)
		{
			exec_.execStatus = DELETE_FAILED;

			OrderService::getInstance().pushExec(exec_);
		}
	}
	break;
	case PENDING_ADD:
	{
		ReturnType returnType = rawSendExec(exec_);
		if (returnType != Success)
		{
			exec_.execStatus = INSERT_FAILED;

			OrderService::getInstance().pushExec(exec_);
		}
	}
	break;
	case INSERT_FAILED:
		OrderService::getInstance().pushExec(exec_);
		break;
	default:
		LOG4CPLUS_ERROR(_logger, "Wrong status for sending to exchange...");
		break;
	}
}

ReturnType FTDCService::rawSendExec(Exec & exec_) noexcept
{
	CThostFtdcInputExecOrderField order = { 0 };
	strcpy(order.BrokerID, COMPANY_ID);
	strcpy(order.InvestorID, INVESTOR_ID);
	strcpy(order.InstrumentID, exec_.instrumentId.c_str());
	strcpy(order.ExchangeID, EXCHANGE_IDS[exec_.exchangeId]);
	sprintf(order.ExecOrderRef, "% 12d", exec_.internalExecId);
	strcpy(order.UserID, INVESTOR_ID);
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
		strcpy(exec_.errorMessage, "Unknown OpenClose");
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
		strcpy(exec_.errorMessage, "Unknown ExecType");
		return SendingOrderFailure;
	}
	order.PosiDirection = THOST_FTDC_PD_Long;
	order.ReservePositionFlag = THOST_FTDC_EOPF_Reserve;
	order.CloseFlag = THOST_FTDC_EOCF_NotToClose;

	int ret = _pTraderAPI->ReqExecOrderInsert(&order, order.RequestID);
	if (ret == 0)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权： Success. Exec=" << exec_ << ", CThostFtdcInputExecOrderField=" << order);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "行弃权error： DeletingOrderFailure. Exec=" << exec_ << ", CThostFtdcInputExecOrderField=" << order);
		return DeletingOrderFailure;
	}
}

//为保证偶尔的出错不影响后续撤单，此函数不抛异常，异常由ReturnType返回
ReturnType FTDCService::rawDeleteExec(Exec & exec_) noexcept
{
	CThostFtdcInputExecOrderActionField order = { 0 };
	strcpy(order.BrokerID, COMPANY_ID);
	strcpy(order.InvestorID, INVESTOR_ID);
	order.ExecOrderActionRef = orderIdGenerator++;
	sprintf(order.ExecOrderRef, "% 12d", exec_.internalExecId);
	order.FrontID = _frontID;
	order.SessionID = _sessionID;
	strcpy(order.ExchangeID, EXCHANGE_IDS[exec_.exchangeId]);
	strcpy(order.ExecOrderSysID, exec_.execId);
	order.ActionFlag = THOST_FTDC_AF_Delete;//删除
	strcpy(order.UserID, INVESTOR_ID);
	strcpy(order.InstrumentID, exec_.instrumentId.c_str());
	order.RequestID = _requestId++;

	int ret = _pTraderAPI->ReqExecOrderAction(&order, order.RequestID);
	if (ret == 0)
	{
		LOG4CPLUS_DEBUG(_logger, "行弃权撤单： Success." << exec_);
		return Success;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "行弃权撤单error： DeletingOrderFailure." << exec_);
		return DeletingOrderFailure;
	}
}

InstrumentTradingStatus FTDCService::getTradingStatusCTP(std::string const& market_, char status_)
{
	if (market_.empty()) return InstrumentTradingStatus::Unknown;
	try
	{
		if (market_ == "CFFEX" || market_ == "SHFE" || market_ == "CZCE" || market_ == "DCE") // FTDC行情中的中金所行情
		{
			switch (status_)
			{
			case THOST_FTDC_IS_Closed:
				return InstrumentTradingStatus::Close;
			case THOST_FTDC_IS_AuctionMatch:
			case THOST_FTDC_IS_AuctionBalance:
			case THOST_FTDC_IS_AuctionOrdering:
				return InstrumentTradingStatus::Auction;
			case THOST_FTDC_IS_Continous:
				return InstrumentTradingStatus::Trading;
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
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "无法获得行情中[market=" << market_ << ",status=" << status_ << "]的交易状态！异常信息:" << e.what());
	}

	return InstrumentTradingStatus::Unknown;
}

void FTDCService::OnRtnInstrumentStatusCtp(CThostFtdcInstrumentStatusField & pInstrumentStatus)
{
	try
	{
		LOG4CPLUS_INFO(_logger, "InstrumentStatus[InstrumentID=" << pInstrumentStatus.InstrumentID << "|Status=" << pInstrumentStatus.InstrumentStatus << "]");
		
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
					LOG4CPLUS_INFO(_logger, "改变合约状态[InstrumentID=" << instrument.instrumentId << "|NewStatus=" << static_cast<int>(status) << "]");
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