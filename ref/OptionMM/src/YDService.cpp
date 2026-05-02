#include "YDService.h"
#include "OrderService.h"
#include "InstrumentManager.h"
#include "ClientService.h"
#include "MarketDataService.h"
#include "ydError.h"
#include <ctime>
#include <chrono>
#include <iomanip>
#include <regex>

using namespace std;
using namespace std::chrono;

static const int IDMULTIPLIER = 10000000;
static const int YDIDMAXINDEX = 3 * 9000000;

YDService& YDService::getInstance()
{
    static YDService instance;
    return instance;
}

YDService::YDService()
{
    if (!log4cplus::Logger::exists("YDService"))
    {
        initializeLogger("YDService", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("YDService");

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

    memset(_pInstruments, 0, sizeof(YDInstrument*) * MAX_INSTRUMENT_NUM);
    _pTraderAPI = makeYDApi("YDConfig.ini");

     //internalId初始值
     auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
     struct tm* ptm = localtime(&tt);
     _orderIdGeneratorStarter = (ptm->tm_hour * 60 + ptm->tm_min) % 214;
     _orderIdGenerator = _orderIdGeneratorStarter * IDMULTIPLIER;
     orderIdGenerator = _orderIdGenerator;
     LOG4CPLUS_WARN(_logger, "_orderIdGenerator is " << _orderIdGenerator << ", _orderIdGeneratorStarter is " << _orderIdGeneratorStarter);
}

YDService::~YDService()
{
    if(!_isStopOnUnexpectedExit)
    {
        stop();
        release();
        cout << "YDService Stopped" << endl;
    }
}

bool YDService::stopOnUnexpectedExit()
{
    stop();
    release();
    cout << "YDService Stopped" << endl;
    _isStopOnUnexpectedExit = true;
    return true;
}

void YDService::stop()
{
    try
    {
        cout << "Stopping YDService..." << endl;
        _running = false;
        LOG4CPLUS_WARN(_logger, "Stopping YDService...");
        // InstrumentManager::getInstance().unregisterTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "YD Stop Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "YD Stop Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "YD Stop Exception: ...");
    }
}

void YDService::start()
{
    // try
    {
        if (_pTraderAPI)
        {
            std::unique_lock<std::mutex> lck(_syncQueryMutex);
            _initFlag = false;            
            _pTraderAPI->start(this);
            if (!_queryConditionVariable.wait_for(lck, std::chrono::seconds(30), [this](){return _initFlag;}))
            {
                LOG4CPLUS_ERROR(_logger, "API start failed!");
                throw InternalErrorCode::YD_INIT_FAILURE;
                // return;
            }

            // 消除终结态quote
            for (auto quoteIter = _queryQuoteMap.begin(); quoteIter != _queryQuoteMap.end();)
            {
                auto bidIter = _queryOrderMap.find(quoteIter->second.bidOrderSysId);
                auto askIter = _queryOrderMap.find(quoteIter->second.askOrderSysId);
                if (bidIter == _queryOrderMap.end() && askIter == _queryOrderMap.end())
                {
                    quoteIter = _queryQuoteMap.erase(quoteIter);
                }
                else
                {
                    if (bidIter != _queryOrderMap.end())
                    {
                        _queryOrderMap.erase(bidIter);
                    }
                    if (askIter != _queryOrderMap.end())
                    {
                        _queryOrderMap.erase(askIter);
                    }
                    quoteIter++;
                }
            }

            // delete left order/quote
            if (!_queryOrderMap.empty() || !_queryQuoteMap.empty())
            {
                deleteOutOfControlOrders();
                LOG4CPLUS_WARN(_logger, "yd有留单. order：" << _queryOrderMap.size() << ", quote: " << _queryQuoteMap.size());
                cout << "yd有留单. order：" << _queryOrderMap.size() << ", quote: " << _queryQuoteMap.size() << endl;
            }
            else
            {
                LOG4CPLUS_WARN(_logger, "yd无留单.");
            }
            // get left order/quote size
            //_leftOrderNum = _queryOrderMap.size();
            //_leftQuoteNum = _queryQuoteMap.size();
            // clear map
            //std::unordered_map<YDSysOrderID, const YDInstrument *>().swap(_queryOrderMap);
            //std::unordered_map<YDSysOrderID, BidAskOrderInfo>().swap(_queryQuoteMap);

            _running = true;
            InstrumentManager::getInstance().registerTradingPlatform(this);

            // 获取ydServer连接的交易所数量
            auto exchangeCount = _pTraderAPI->getExchangeCount();
            for (int i = 0; i < exchangeCount; i++)
            {
                const YDExchange * pExchange = _pTraderAPI->getExchange(i);
                LOG4CPLUS_WARN(_logger, "ExchangeID:" << pExchange->ExchangeID << ", ConnectionCount:" << pExchange->ConnectionCount);
            }
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "交易API创建失败");
            throw InternalErrorCode::YD_INIT_FAILURE;
        }
    }
    // catch (const std::exception &e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "YD Start Exception: " << e.what());
    // }
    // catch (const char *e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "YD Start Exception: " << e);
    // }
    // catch (...)
    // {
    //     LOG4CPLUS_ERROR(_logger, "YD Start Exception: ...");
    // }
}
/*
void YDService::queryDeleteOrders()
{
    YDOrderFilter filter;
    filter.StartTime = -1;
    filter.EndTime = -1;
    filter.YDOrderFlags = 1 << YD_YOF_Normal;
    filter.pCombPositionDef = NULL;
    filter.pInstrument = NULL;
    filter.pProduct = NULL;
    filter.pExchange = NULL;
    filter.pAccount = NULL;

    // 1千万缓冲空间获取留单
    //int count = 10000000;
    int count = 100;
    //YDExtendedOrder* pArr = new YDExtendedOrder[count];
    const YDExtendedOrder* pArr = NULL;

    auto pArrTmp = pArr;
    //memset(pArr, 0, count * sizeof(YDExtendedOrder));
            LOG4CPLUS_WARN(_logger, "1");

    auto findNum = _pTraderAPI->findOrders(&filter, count, &pArr);

    LOG4CPLUS_WARN(_logger, "findNum:" << findNum << " pArr is " << pArr << " pArrTmp is " << pArrTmp);
    pArrTmp = pArr;
    for (int j = 0; j < findNum; j++)
    {
        const auto& order = *pArrTmp;
        //if (0 != order.OrderSysID)
        {
            LOG4CPLUS_WARN(_logger, "j:" << j << " OrderSysID:" << order.OrderSysID
                << " &order is " << &order << " sizeof(YDExtendedOrder) is " << sizeof(YDExtendedOrder));
        }
        pArrTmp++;
    }

    LOG4CPLUS_WARN(_logger, "findNum:" << findNum << " pArr is " << pArr << " pArrTmp is " << pArrTmp);
    //for (int i = 0; i < count; i++)
    for (int i = 0; i < findNum; i++)
    {
        const auto& order = *pArr;
        pArr++;
            LOG4CPLUS_WARN(_logger, "i:" << i << " order.m_pInstrument:" << order.m_pInstrument
                << " &order is " << &order << " sizeof(YDExtendedOrder) is " << sizeof(YDExtendedOrder));
            
        if (NULL == order.m_pInstrument || 0 == order.OrderSysID)
        //if (NULL == order.m_pInstrument || NULL == order.m_pInstrument->m_pExchange ||
        //if (order.InsertTime <= 0 || NULL == order.m_pInstrument || NULL == order.m_pInstrument->m_pExchange)
        {
            LOG4CPLUS_WARN(_logger, "i:" << i << " OrderSysID:" << order.OrderSysID
                        << " yd orderstatus:" << order.OrderStatus
                        //<< " instrumentname:" << order.m_pInstrument->InstrumentID
                        << " InsertTime:" << order.InsertTime);
            continue;
        }
            LOG4CPLUS_WARN(_logger, "i:" << i);

        switch (order.OrderStatus)
        {
            case YD_OS_Canceled: // 2
            case YD_OS_AllTraded: // 3
            case YD_OS_Rejected: // 4
                LOG4CPLUS_WARN(_logger, "OrderSysID:" << order.OrderSysID
                        << " instrumentname:" << order.m_pInstrument->InstrumentID
                        << " yd orderstatus:" << order.OrderStatus << " InsertTime:" << order.InsertTime);
                continue;
            case YD_OS_Accepted: // 0
            case YD_OS_Queuing: // 1
                LOG4CPLUS_WARN(_logger, "OrderSysID:" << order.OrderSysID
                        << " instrumentname:" << order.m_pInstrument->InstrumentID
                        << " yd orderstatus:" << order.OrderStatus << " InsertTime:" << order.InsertTime);
                break;
            default:
                LOG4CPLUS_WARN(_logger, "OrderSysID:" << order.OrderSysID
                        << " instrumentname:" << order.m_pInstrument->InstrumentID
                        << " yd orderstatus:" << order.OrderStatus << " InsertTime:" << order.InsertTime);
                continue;
        }
            LOG4CPLUS_WARN(_logger, "i:" << i);

        _cancelOrderNum++;
            LOG4CPLUS_WARN(_logger, "i:" << i);
        YDCancelOrder cancelOrder;
            LOG4CPLUS_WARN(_logger, "i:" << i);
        memset(&cancelOrder, 0, sizeof(cancelOrder));
            LOG4CPLUS_WARN(_logger, "i:" << i);
        cancelOrder.YDOrderFlag = YD_YOF_Normal;
            LOG4CPLUS_WARN(_logger, "i:" << i);
        cancelOrder.OrderSysID = order.OrderSysID;
            LOG4CPLUS_WARN(_logger, "i:" << i);
        if (_pTraderAPI->cancelOrder(&cancelOrder, order.m_pInstrument->m_pExchange))
        {
            LOG4CPLUS_WARN(_logger, "留单cancel success. OrderSysID：" << order.OrderSysID
                    << " ExchangeID:" << order.m_pInstrument->m_pExchange->ExchangeID
                    << " InsertTime:" << order.InsertTime
                    << " instrumentname:" << order.m_pInstrument->InstrumentID
                    << " yd orderstatus:" << order.OrderStatus);
            continue;
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "留单cancel failed. OrderSysID：" << order.OrderSysID
                    << " ExchangeID:" << order.m_pInstrument->m_pExchange->ExchangeID
                    << " InsertTime:" << order.InsertTime
                    << " instrumentname:" << order.m_pInstrument->InstrumentID
                    << " yd orderstatus:" << order.OrderStatus);
        }

    }

    LOG4CPLUS_WARN(_logger, "yd有留单. order num:" << _cancelOrderNum);
    cout << "yd有留单. order num:" << _cancelOrderNum << endl;

    //delete [] pArr;
}

void YDService::queryDeleteQuotes()
{
    YDQuoteFilter filter;
    filter.pInstrument = NULL;
    filter.pProduct = NULL;
    filter.pExchange = NULL;
    filter.pAccount = NULL;

    // 1千万缓冲空间获取留单
    int count = 10000000;
    //auto pArr = new YDExtendedQuote[count](); 
    const YDExtendedQuote* pArr = NULL;
    auto pArrTmp = pArr;
    //memset(pArr, 0, count * sizeof(YDExtendedQuote));
    auto findNum = _pTraderAPI->findQuotes(&filter, count, &pArr);
            LOG4CPLUS_WARN(_logger, "findNum:" << findNum << " pArr is " << pArr << " pArrTmp is " << pArrTmp);

    for (int i = 0; i < findNum; i++)
    {
        auto& quote = pArr[i];
        if (NULL == quote.m_pInstrument || NULL == quote.m_pInstrument->m_pExchange)
        {
            LOG4CPLUS_WARN(_logger, "i:" << i << " OrderSysID:" << quote.QuoteSysID
                        << " instrumentname:" << quote.m_pInstrument->InstrumentID);
            break;
        }

        if (quote.BidOrderFinished && quote.AskOrderFinished)
        {
            LOG4CPLUS_WARN(_logger, "finished quote, QuoteSysID：" << quote.QuoteSysID);
            continue;
        }

        _cancelQuoteNum++;
        YDCancelQuote cancelQuote;
        memset(&cancelQuote, 0, sizeof(cancelQuote));
        cancelQuote.QuoteSysID = quote.QuoteSysID;
        if (_pTraderAPI->cancelQuote(&cancelQuote, quote.m_pInstrument->m_pExchange))
        {
            LOG4CPLUS_WARN(_logger, "留单cancel success. QuoteSysID：" << quote.QuoteSysID);
            continue;
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "留单cancel failed. QuoteSysID：" << quote.QuoteSysID);
        }
    }

    LOG4CPLUS_WARN(_logger, "yd有留单. quote num:" << _cancelQuoteNum);
    cout << "yd有留单. quote num:" << _cancelQuoteNum << endl;

    //delete [] pArr;
}
*/

bool YDService::canHandle(Instrument const& instrument_)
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

void YDService::release()
{
    try
    {
        // 释放交易接口
        if (_pTraderAPI)
        {
            _pTraderAPI->startDestroy();
            _pTraderAPI = NULL;
        }
        LOG4CPLUS_ERROR(_logger, "YD服务已释放！");
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "YD Release Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "YD Release Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "YD Release Exception: ...");
    }
}

// 权益新增接口
// 使用processMessage中的逻辑进行了替换 原因是商品这边不再对报单进行缓存，所以在pushMessage的时候就直接发单了
void YDService::pushMessage(GatewayCreateOrderRequest const& req_)
{
    if (rawSendOrder(req_) != Success) {
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        STRCPY(rsp.errorMessage, "API send fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void YDService::pushMessage(GatewayCancelOrderRequest const& req_)
{
    if (-1 == req_.userFieldInt)
    {
        GatewayCancelOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        STRCPY(rsp.errorMessage, "No userFieldInt错误");
        OrderService::getInstance().pushMessage(rsp);
    }
    else if (rawDeleteOrder(req_) != Success)
    {
        GatewayCancelOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        STRCPY(rsp.errorMessage, "API cancel fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void YDService::pushMessage(GatewayCreateQuoteRequest const& req_)
{
    ReturnType returnType = rawSendQuote(req_);
    if (returnType != Success)
    {
        GatewayCreateQuoteResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        STRCPY(rsp.errorMessage, "CTP:API failure");

        OrderService::getInstance().pushMessage(rsp);
    }
}

void YDService::pushMessage(GatewayCancelQuoteRequest const& req_)
{
    if (-1 == req_.userFieldInt)
    {
        GatewayCancelQuoteResponse rsp;
        rsp.internalId = req_.internalId;
		if (req_.pInstrument)
        {
        	STRCPY(rsp.instrumentId, req_.pInstrument->instrumentId);
        }
        rsp.side = req_.side;
        rsp.rejectReason = RejectReason::Error;
        STRCPY(rsp.errorMessage, "No userFieldInt错误");

        OrderService::getInstance().pushMessage(rsp);
    }
    else if (rawDeleteQuote(req_) != Success)
    {
        GatewayCancelQuoteResponse rsp;
        rsp.internalId = req_.internalId;
		if (req_.pInstrument)
        {
        	STRCPY(rsp.instrumentId, req_.pInstrument->instrumentId);
        }
        rsp.side = req_.side;
        rsp.rejectReason = RejectReason::Error;
        STRCPY(rsp.errorMessage, "CTP:API failure");

        OrderService::getInstance().pushMessage(rsp);
    }
}

ReturnType YDService::rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept {
    YDCancelOrder cancelOrder;
    auto const& instrument = *req_.pInstrument;
    int index = instrument.instrumentIndex;
    if (_pInstruments[index] == nullptr)
    {
        _pInstruments[index] = _pTraderAPI->getInstrumentByID(instrument.instrumentId);
        if (_pInstruments[index] == nullptr)
        {
            LOG4CPLUS_WARN(_logger, "cannot get instrument info, internalId:" << req_.internalId << " " << instrument.instrumentId);
            return SendingOrderFailure;
        }
    }
    const YDInstrument* pYDInstrument = _pInstruments[index];
    memset(&cancelOrder, 0, sizeof(cancelOrder));
    cancelOrder.YDOrderFlag = YD_YOF_Normal;
    cancelOrder.OrderSysID = req_.userFieldInt;
    cancelOrder.ConnectionSelectionType = YD_CS_Prefered;
    cancelOrder.ConnectionID = getSeatIndex(instrument);
    if (_pTraderAPI->cancelOrder(&cancelOrder, pYDInstrument->m_pExchange))
    {
        return Success;
    }
    else
    {
        return SendingOrderFailure;
    }
}

int YDService::getSeatIndex(const Instrument& instrument)
{
    auto resIndex = instrument.exchangeSeatIndex;
    if (0 == resIndex && SEAT_VEC.size() > 0)
    {
        resIndex = SEAT_VEC[_seatIndex];
        _seatIndex++;
        if (_seatIndex >= SEAT_VEC.size())
        {
            _seatIndex = 0;
        }
    }
    return resIndex;
}

ReturnType YDService::rawSendOrder(GatewayCreateOrderRequest const& order_) noexcept {
    YDInputOrder inputOrder;
    auto const& instrument = *order_.pInstrument;
    int index = instrument.instrumentIndex;
    if (_pInstruments[index] == nullptr)
    {
        _pInstruments[index] = _pTraderAPI->getInstrumentByID(instrument.instrumentId);
        if (_pInstruments[index] == nullptr)
        {
            LOG4CPLUS_WARN(_logger, "cannot get instrument info, internalId:" << order_.internalId << " " << instrument.instrumentId);
            return SendingOrderFailure;
        }
    }
    const YDInstrument* pYDInstrument = _pInstruments[index];
    // inputOrder中的所有不用的字段，应当统一清0
    memset(&inputOrder, 0, sizeof(inputOrder));
    switch (order_.longShort)
    {
        case LONG_:
            inputOrder.Direction = YD_D_Buy;
            break;
        case SHORT_:
            inputOrder.Direction = YD_D_Sell;
            break;
        default:
            LOG4CPLUS_WARN(_logger, "Order No LongShort");
            assert(false);
		    //STRCPY(order_.errorMessage, "Unknown LongShort");
            return SendingOrderFailure;
    }
    switch (order_.openClose)
    {
        case OPEN:
            inputOrder.OffsetFlag = YD_OF_Open;
            break;
        case CLOSE:
            inputOrder.OffsetFlag = YD_OF_Close;
            break;
        case CLOSE_TODAY:
            inputOrder.OffsetFlag = YD_OF_CloseToday;
            break;            
        default:
            LOG4CPLUS_WARN(_logger, "Order No OpenClose");
            assert(false);
		    //STRCPY(order_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    } 
    inputOrder.OrderRef = order_.internalId + _orderIdGenerator;

    if (order_.internalId >= YDIDMAXINDEX)
    {
        ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
    }

    inputOrder.HedgeFlag = YD_HF_Speculation;
    inputOrder.OrderVolume = order_.volume;
    inputOrder.YDOrderFlag = YD_YOF_Normal;
    inputOrder.Price = order_.price;
    if (order_.orderType == LIMIT)
    {
        switch (order_.matchCondition)
        {
            case GFD:
                inputOrder.OrderType=YD_ODT_Limit;
                break;
            case FOK:
                inputOrder.OrderType=YD_ODT_FOK;
                break;
            case FAK:
                inputOrder.OrderType=YD_ODT_FAK;
                break;                    
            default:
                //STRCPY(order_.errorMessage, "Unknown MatchCondition");
                assert(false);
                break;
        }
    }
    else
    {
        inputOrder.OrderType = YD_ODT_Market;
    }
    // 说明如何选择连接
    inputOrder.ConnectionSelectionType = YD_CS_Prefered;
    // 如果ConnectionSelectionType不是YD_CS_Any，需要指定ConnectionID，范围是0到对应的YDExchange中的ConnectionCount-1
    inputOrder.ConnectionID = getSeatIndex(instrument);
    // inputOrder中的RealConnectionID和ErrorNo是在返回时由服务器填写的
    if (_pTraderAPI->insertOrder(&inputOrder, pYDInstrument))
    {
        return Success;
    }
    else
    {
        return SendingOrderFailure;
    }
}

ReturnType YDService::rawDeleteQuote(GatewayCancelQuoteRequest const& quote_) noexcept {
    if (-1 != quote_.userFieldInt)
    {
        auto const& instrument = *quote_.pInstrument;
        int index = instrument.instrumentIndex;
        if (_pInstruments[index] == nullptr)
        {
            _pInstruments[index] = _pTraderAPI->getInstrumentByID(instrument.instrumentId);
            if (_pInstruments[index] == nullptr)
            {
                LOG4CPLUS_WARN(_logger, "cannot get instrument info, internalId:" << quote_.internalId << " " << instrument.instrumentId);
                return SendingOrderFailure;
            }
        }
        YDCancelQuote cancelQuote;
        const YDInstrument* pYDInstrument = _pInstruments[index];
        memset(&cancelQuote, 0, sizeof(cancelQuote));
        cancelQuote.QuoteSysID = quote_.userFieldInt;
        cancelQuote.ConnectionSelectionType = YD_CS_Prefered;
        cancelQuote.ConnectionID = getSeatIndex(instrument);
        if (_pTraderAPI->cancelQuote(&cancelQuote, pYDInstrument->m_pExchange))
        {
            return Success;
        }
        else
        {
            return SendingOrderFailure;
        }
    }
    else
    {
        return SendingOrderFailure;
    }
}

ReturnType YDService::rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept {
    // auto& instrument = *quote_.pInstrument;
    YDInputQuote inputQuote;
    auto const& instrument = *quote_.pInstrument;
    int index = instrument.instrumentIndex;
    if (_pInstruments[index] == nullptr)
    {
        _pInstruments[index] = _pTraderAPI->getInstrumentByID(instrument.instrumentId);
        if (_pInstruments[index] == nullptr)
        {
            LOG4CPLUS_WARN(_logger, "cannot get instrument info, internalId:" << quote_.internalId << " " << instrument.instrumentId);
            return SendingOrderFailure;
        }
    }
    const YDInstrument* pYDInstrument = _pInstruments[index];
    // inputQuote中的所有不用的字段，应当统一清0
    memset(&inputQuote, 0, sizeof(inputQuote));
    switch (quote_.bidSide.openClose)
    {
        case OPEN:
            inputQuote.BidOffsetFlag = YD_OF_Open;
            break;
        case CLOSE:
            inputQuote.BidOffsetFlag = YD_OF_Close;
            break;
        case CLOSE_TODAY:
            inputQuote.BidOffsetFlag = YD_OF_CloseToday;
            break;            
        default:
            LOG4CPLUS_WARN(_logger, "Quote bid no OpenClose");
            assert(false);
		    //STRCPY(quote_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    }
    inputQuote.BidHedgeFlag = YD_HF_Speculation;
    switch (quote_.askSide.openClose)
    {
        case OPEN:
            inputQuote.AskOffsetFlag = YD_OF_Open;
            break;
        case CLOSE:
            inputQuote.AskOffsetFlag = YD_OF_Close;
            break;
        case CLOSE_TODAY:
            inputQuote.AskOffsetFlag = YD_OF_CloseToday;
            break;            
        default:
            LOG4CPLUS_WARN(_logger, "Quote ask no OpenClose");
            assert(false);
            return SendingOrderFailure;
    }
    inputQuote.AskHedgeFlag = YD_HF_Speculation;
    inputQuote.BidPrice = quote_.bidSide.price;
    inputQuote.AskPrice = quote_.askSide.price;
    inputQuote.BidVolume = quote_.bidSide.volume;
    inputQuote.AskVolume = quote_.askSide.volume;
    inputQuote.OrderRef = quote_.internalId + _orderIdGenerator;

    if (quote_.internalId >= YDIDMAXINDEX)
    {
        ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
    }

    if (quote_.rfqId[0] != 0)
    {
        // 柜台会将询价号发送给交易所, 不用填写询价号
        inputQuote.YDQuoteFlag = YD_YQF_ResponseOfRFQ;
    }
    else
    {
        inputQuote.YDQuoteFlag = 0;
    }

    // 说明如何选择连接
    inputQuote.ConnectionSelectionType = YD_CS_Prefered;
    // 如果ConnectionSelectionType不是YD_CS_Any，需要指定ConnectionID，范围是0到对应的YDExchange中的ConnectionCount-1
    inputQuote.ConnectionID = getSeatIndex(instrument);
    // inputQuote中的RealConnectionID和ErrorNo是在返回时由服务器填写的
    if (_pTraderAPI->insertQuote(&inputQuote, pYDInstrument))
    {
        return Success;
    }
    else
    {
        return SendingOrderFailure;
    }
}

PlatformId YDService::getPlatformId()
{
    return YD;
}

std::vector<Instrument> YDService::queryInstruments()
{
    LOG4CPLUS_WARN(_logger, "queryInstruments");
    std::vector<Instrument> result;
    try
    {
        if (!_initFlag)
        {
            LOG4CPLUS_ERROR(_logger, "下载合约失败,API未初始化");
            return result;
        }

        int count = _pTraderAPI->getPrePositionCount();
        LOG4CPLUS_WARN(_logger, "getPrePositionCount: " << count);
        for (int pos = 0; pos < count; pos++)
        {
            const YDPrePosition* pYDPreposition = _pTraderAPI->getPrePosition(pos);
            LOG4CPLUS_WARN(_logger, "getPrePosition： " << pYDPreposition->m_pInstrument->InstrumentID << " PositionDirection:" << pYDPreposition->PositionDirection
                    << " PrePosition:" << pYDPreposition->PrePosition);
            if (pYDPreposition->PositionDirection == YD_PD_Long)
            {
                _prePosition[pYDPreposition->m_pInstrument->InstrumentRef].longPosition = pYDPreposition->PrePosition;
            }
            else
            {
                _prePosition[pYDPreposition->m_pInstrument->InstrumentRef].shortPosition = pYDPreposition->PrePosition;
            }
        }

        count = _pTraderAPI->getInstrumentCount();
        for (int pos = 0; pos < count; pos++)
        {
            Instrument ins;
            const YDInstrument* pYDInstrument = _pTraderAPI->getInstrument(pos);
            // OMM_LOG_DEBUG(_logger, "InstrumentID=" << pYDInstrument->InstrumentID << ", ProductRef=" << pYDInstrument->ProductRef);

            STRCPY(ins.instrumentId, pYDInstrument->InstrumentID);
            STRCPY(ins.instrumentName, pYDInstrument->InstrumentID);

            ins.instrumentMultiplier = pYDInstrument->Multiple;
            ins.minimumTick = pYDInstrument->Tick;
			//ins.minTickMultiplier = ins.minimumTick >= 1 ? 1 : (int)(1 / ins.minimumTick + 0.5);

            if (pYDInstrument->ProductClass == YD_PC_Options)
            {
                ins.instrumentType = InstrumentType::Options;
                ins.isCall = pYDInstrument->OptionsType == YD_OT_CallOption ? CALL : PUT;
                ins.strike = pYDInstrument->StrikePrice;
            }
            else if (pYDInstrument->ProductClass == YD_PC_Futures)
            {
                ins.instrumentType = InstrumentType::Futures;
            }
            else 
            {
                continue;
            }

            string underlyingId = ins.instrumentId;
            std::regex _underlyingAssetRegex{ "([a-zA-Z]*)([0-9]*)" };
            smatch m;
            regex_search(underlyingId, m, _underlyingAssetRegex);
            if (m[1].length() != 0)
            {
                STRCPY(ins.underlyingId, m[1].str().c_str());
            }
            else
            {
                STRCPY(ins.underlyingId, m[0].str().c_str());
            }

            if (strcmp(pYDInstrument->m_pExchange->ExchangeID, "SHFE") == 0)
            {
                ins.exchangeId = SHFE;
            }
            else if (strcmp(pYDInstrument->m_pExchange->ExchangeID, "INE") == 0)
            {
                ins.exchangeId = INE;
            }
            else if (strcmp(pYDInstrument->m_pExchange->ExchangeID, "CFFEX") == 0)
            {
                ins.exchangeId = CFFEX;
            }
            else if (strcmp(pYDInstrument->m_pExchange->ExchangeID, "DCE") == 0)
            {
                ins.exchangeId = DCE;
            }
            else if (strcmp(pYDInstrument->m_pExchange->ExchangeID, "CZCE") == 0)
            {
                ins.exchangeId = CZCE;    
            }
            ins.expDate = intDateToExpiryDate(pYDInstrument->ExpireDate);
            if (pYDInstrument->m_pMarketData)
            {
                ins.lowerLimit = pYDInstrument->m_pMarketData->LowerLimitPrice;
                ins.upperLimit = pYDInstrument->m_pMarketData->UpperLimitPrice;
            }
            /*
            string_view instrumentId{pYDInstrument->InstrumentID};
            if (pYDInstrument->m_pUnderlyingInstrument)
            {
                strcpy(ins.underlyingId, pYDInstrument->m_pUnderlyingInstrument->InstrumentID);
                //strcpy(ins.instrumentGroup, ins.underlyingId);
            }          
            */

            /*
            if (instrumentId.substr(0, 2) == "IF")             {
                strcpy(ins.underlyingId, "000300");
                strcpy(ins.instrumentGroup, "IF");
            }
            else if (instrumentId.substr(0, 2) == "IO")
            {
                strcpy(ins.underlyingId, "000300");
                strcpy(ins.instrumentGroup, "IO");
            }
            */

            if (auto it = _prePosition.find(pYDInstrument->InstrumentRef); it!= _prePosition.end())
            {
                ins.totalLongPosition = it->second.longPosition;
                ins.totalShortPosition = it->second.shortPosition;
            }
            if (auto it = _todayTradedPosition.find(pYDInstrument->InstrumentRef); it!= _todayTradedPosition.end())
            {
                ins.todayLongPosition = it->second.todayLongPosition;
                ins.totalLongPosition += it->second.longPosition + it->second.todayLongPosition;
                ins.todayShortPosition = it->second.todayShortPosition;
                ins.totalShortPosition += it->second.shortPosition + it->second.todayShortPosition;
            }
            ins.totalClosableLongPosition = ins.totalLongPosition;
            ins.totalClosableShortPosition = ins.totalShortPosition;
            ins.todayClosableLongPosition = ins.todayLongPosition;
            ins.todayClosableShortPosition = ins.todayShortPosition;
            ins.platformId = YD;
            result.push_back(ins);

            PositionInfo& position = _queryPositionsMap[ins.instrumentId];
            position.longPosition = ins.totalLongPosition;
            position.todayLongPosition = ins.todayLongPosition;
            position.shortPosition = ins.totalShortPosition;
            position.todayShortPosition = ins.todayShortPosition;
        }

        count = 0;
        for (auto& ins: result)
        {
            LOG4CPLUS_WARN(_logger, "易达查询获得合约(" << ++count << "/" << result.size() << ")[" << toString(ins) << "]");
        }
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger,  "下载YD合约时出错.");
        result.clear();
    }
    return result;
}

void YDService::notifyReadyForLogin(bool hasLoginFailed)
{
    // 当API准备登录时，发出此消息，用户需要在此时发出登录指令
    // 如果发生了断线重连，也会发出此消息，让用户重新发出登录指令，但是此时不允许换成另外的用户登录
    if (_pTraderAPI)
    {
        LOG4CPLUS_WARN(_logger, "notifyReadyForLogin");
        _pTraderAPI->login(YD_USERNAME.c_str(), YD_PASSWORD.c_str(), YD_APPID.c_str(), YD_AUTHCODE.c_str());
    }
}

void YDService::notifyLogin(int errorNo, int maxOrderRef, bool isMonitor)
{
    LOG4CPLUS_WARN(_logger, "notifyLogin, errorNo: " << errorNo 
            << " errorInfo:" << getInnerErrorMessage(errorNo)
            << " maxOrderRef: " << maxOrderRef);
    if (errorNo != 0)
    {
        std::unique_lock<std::mutex> lck(_syncQueryMutex);
        _initFlag = false; 
        _queryConditionVariable.notify_all();          
    }
    _orderRefOffset = maxOrderRef + 1;
    LOG4CPLUS_INFO(_logger, "orderRefOffset=" << _orderRefOffset);
}

void YDService::notifyFinishInit(void)
{
    LOG4CPLUS_WARN(_logger, "notifyFinishInit");
}

void YDService::notifyCaughtUp()
{
    LOG4CPLUS_WARN(_logger, "notifyCaughtUp");
    std::unique_lock<std::mutex> lck(_syncQueryMutex);
    _initFlag = true; 
    _queryConditionVariable.notify_all();  
}

void YDService::notifyOrder(const YDOrder *pOrder, const YDInstrument *pInstrument, const YDAccount *pAccount)
{
    if (_initFlag)
    {   // 初始化成功后，处理order回报
        OMM_LOG_INFO(_logger, "notifyOrder[OrderStatus=" << pOrder->OrderStatus
                << " tradedVolume:" << pOrder->TradeVolume
                << " OrderSysID:" << pOrder->OrderSysID
                << " ErrorNo:" << pOrder->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pOrder->ErrorNo)
                << " OrderRef:" << pOrder->OrderRef << "]");

        OrderFeed feed;
        switch (pOrder->OrderStatus)
        {
            case YD_OS_Accepted:
            {
                //feed.orderStatus = PENDING_ADD;
                GatewayCreateOrderResponse rsp;
                rsp.rejectReason = RejectReason::CounterSuccess;
                rsp.internalId = pOrder->OrderRef - _orderIdGenerator;
                OrderService::getInstance().pushMessage(rsp);
                return;
            }
            case YD_OS_Queuing:
                if (pOrder->TradeVolume == 0)
                {
                    _sysIdToInternalIdHash[pOrder->OrderSysID] = pOrder->OrderRef;
                }
                feed.orderStatus = EXCHANGE_ORDER;
                break;
            case YD_OS_Canceled:
                feed.orderStatus = DELETED;
                break;
            case YD_OS_AllTraded:
                feed.orderStatus = FILLED;
                break;
            case YD_OS_Rejected:
                feed.orderStatus = INSERT_FAILED;
                STRCPY(feed.errorMessage, getInnerErrorMessage(pOrder->ErrorNo).c_str());
                break;
            default:
                break;
        }
        //STRCPY(feed.instrumentId, pInstrument->InstrumentID);

        feed.internalId = pOrder->OrderRef - _orderIdGenerator;
        switch(pOrder->Direction)
        {
            case YD_D_Buy:
                feed.longShort = LONG_;
                break;
            case YD_D_Sell:
                feed.longShort = SHORT_;
                break;
            default:
                break;
        }
        /*
        switch(pOrder->OffsetFlag)
        {
            case YD_OF_Open:
                feed.openClose = OPEN;
                break;
            case YD_OF_Close:
                feed.openClose = CLOSE;
                break;
            case YD_OF_CloseToday:
                feed.openClose = CLOSE_TODAY;
                break;
            case YD_OF_CloseYesterday:
                feed.openClose = CLOSE;
                break;
            default:
                break;
        }
        */
        feed.volumeTraded = pOrder->TradeVolume;
        switch(feed.orderStatus)
        {
            case DELETED:
                feed.volumeTotal = 0;
                break;
            default:
                feed.volumeTotal = pOrder->OrderVolume - pOrder->TradeVolume;
                break;
        }
        feed.price = pOrder->Price;
        feed.userFieldInt = pOrder->OrderSysID;
        //feed.recvTime = std::chrono::steady_clock::now();
        if (feed.internalId >= 0)
        {
            OrderService::getInstance().pushMessage(feed);
        }
        else
        {
            if (DELETED == feed.orderStatus)
            {
                OverdueFeed deleteFeed;
                STRCPY(deleteFeed.instrumentId, pInstrument->InstrumentID);
                deleteFeed.internalId = feed.internalId;
                OrderService::getInstance().pushMessage(deleteFeed);
                LOG4CPLUS_WARN(_logger, "DELETED out control order internalId:" << feed.internalId <<
                        " OrderRef: " << pOrder->OrderRef);
            }
        }
    }
    else
    {
        OMM_LOG_DEBUG(_logger, "notifyOrder[OrderStatus=" << pOrder->OrderStatus
                << " tradedVolume:" << pOrder->TradeVolume
                << " instrumentId:" << pInstrument->InstrumentID
                << " OrderSysID:" << pOrder->OrderSysID
                << " OrderRef:" << pOrder->OrderRef << "]");
        
        switch (pOrder->OrderStatus)
        {
            // TODO
            case YD_OS_Canceled: // 2
            case YD_OS_AllTraded: // 3
            case YD_OS_Rejected: // 4
            {
                // 删除终结态的order单
                auto iter = _queryOrderMap.find(pOrder->OrderSysID);
                if (iter != _queryOrderMap.end())
                {
                    _queryOrderMap.erase(iter);
                }
            }
                break;
            case YD_OS_Accepted: // 0
            case YD_OS_Queuing: // 1
                // 历史未终结单，用于撤留单
                _queryOrderMap.emplace(pOrder->OrderSysID, pInstrument);
                break;
            default:
                return;
        }
    }
}

void YDService::notifyTrade(const YDTrade *pTrade, const YDInstrument *pInstrument, const YDAccount *pAccount)
{
    if (_initFlag)
    {
        OMM_LOG_INFO(_logger, "notifyTrade, Volume:" << pTrade->Volume << " TradeID:" << pTrade->TradeID << " OrderRef:" << pTrade->OrderRef);
        TradeFeed feed;
        //STRCPY(feed.instrumentId, pInstrument->InstrumentID);
        feed.tradeTime = pTrade->TradeTime;
        feed.tradeId = pTrade->TradeID;
        feed.internalId = pTrade->OrderRef - _orderIdGenerator;
        switch (pTrade->Direction)
        {
            case YD_D_Buy:
                feed.longShort = LONG_;
                break;
            case YD_D_Sell:
                feed.longShort = SHORT_;
                break;
            default:
                break;
        }
        /*
        switch (pTrade->OffsetFlag)
        {
            case YD_OF_Open:
                feed.openClose = OPEN;
                break;
            case YD_OF_Close:
                feed.openClose = CLOSE;
                break;
            case YD_OF_CloseToday:
                feed.openClose = CLOSE_TODAY;
                break;
            case YD_OF_CloseYesterday:
                feed.openClose = CLOSE;
                break;
            default:
                break;
        }
        */
        feed.volume = pTrade->Volume;
        feed.price = pTrade->Price;
        //feed.recvTime = std::chrono::system_clock::now();
        OrderService::getInstance().pushMessage(feed);
    }
    else
    {
        OMM_LOG_INFO(_logger, "notifyTrade, Volume:" << pTrade->Volume << " TradeID:" << pTrade->TradeID << " OrderRef:" << pTrade->OrderRef);
        switch (pTrade->OffsetFlag)
        {
            case YD_OF_Open:
                switch (pTrade->Direction)
                {
                    case YD_D_Buy:
                        _todayTradedPosition[pInstrument->InstrumentRef].todayLongPosition += pTrade->Volume;
                        break;
                    case YD_D_Sell:
                        _todayTradedPosition[pInstrument->InstrumentRef].todayShortPosition += pTrade->Volume;
                        break;
                    default:
                        break;
                }
                break;
            case YD_OF_Close:
            case YD_OF_CloseYesterday:
                switch (pTrade->Direction)
                {
                    case YD_D_Buy:
                        _todayTradedPosition[pInstrument->InstrumentRef].shortPosition -= pTrade->Volume;
                        break;
                    case YD_D_Sell:
                        _todayTradedPosition[pInstrument->InstrumentRef].longPosition -= pTrade->Volume;
                        break;
                    default:
                        break;
                }
                break;
            case YD_OF_CloseToday:
                switch (pTrade->Direction)
                {
                    case YD_D_Buy:
                        _todayTradedPosition[pInstrument->InstrumentRef].todayShortPosition -= pTrade->Volume;
                        break;
                    case YD_D_Sell:
                        _todayTradedPosition[pInstrument->InstrumentRef].todayLongPosition -= pTrade->Volume;
                        break;
                    default:
                        break;
                }
                break;
            default:
                break;
        }
    }
}

void YDService::notifyFailedOrder(const YDInputOrder *pFailedOrder, const YDInstrument *pInstrument, const YDAccount *pAccount)
{
    if (_initFlag)
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedOrder, ErrorNo:" << pFailedOrder->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pFailedOrder->ErrorNo)
                << " OrderRef:" << pFailedOrder->OrderRef);
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = pFailedOrder->OrderRef - _orderIdGenerator;
        STRCPY(rsp.errorMessage, getInnerErrorMessage(pFailedOrder->ErrorNo).c_str());
        //rsp.timestamp = steady_clock::now();
        OrderService::getInstance().pushMessage(rsp);
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedOrder, ErrorNo:" << pFailedOrder->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pFailedOrder->ErrorNo)
                << " OrderRef:" << pFailedOrder->OrderRef);
    }
}

void YDService::notifyFailedCancelOrder(const YDFailedCancelOrder *pFailedCancelOrder, const YDExchange *pExchange, const YDAccount *pAccount)
{
    if (_initFlag)
    {
        GatewayCancelOrderResponse rsp;
        if (auto it = _sysIdToInternalIdHash.find(pFailedCancelOrder->OrderSysID); it != _sysIdToInternalIdHash.end())
        {
            rsp.rejectReason = RejectReason::Error;
            rsp.internalId = it->second - _orderIdGenerator;
            STRCPY(rsp.errorMessage, getInnerErrorMessage(pFailedCancelOrder->ErrorNo).c_str());
            //rsp.timestamp = steady_clock::now();
            OrderService::getInstance().pushMessage(rsp);
            LOG4CPLUS_WARN(_logger, "notifyFailedCancelOrder, ErrorNo:" << pFailedCancelOrder->ErrorNo
                    << " errorInfo:" << getInnerErrorMessage(pFailedCancelOrder->ErrorNo)
                    << " internalId:" << rsp.internalId);
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "discard notifyFailedCancelOrder, ErrorNo:" << pFailedCancelOrder->ErrorNo
                    << " errorInfo:" << getInnerErrorMessage(pFailedCancelOrder->ErrorNo));
        }
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedCancelOrder, ErrorNo:" << pFailedCancelOrder->ErrorNo
                    << " errorInfo:" << getInnerErrorMessage(pFailedCancelOrder->ErrorNo));
    }
}

void YDService::notifyQuote(const YDQuote *pQuote, const YDInstrument *pInstrument, const YDAccount *pAccount)
{
    if (_initFlag)
    {
        OMM_LOG_INFO(_logger, "notifyQuote, orderRef:" << pQuote->OrderRef << " QuoteSysID: " << pQuote->QuoteSysID << " BidOrderSysID: " << pQuote->BidOrderSysID
                << " AskOrderSysID: " << pQuote->AskOrderSysID << " ErrorNo:" << pQuote->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pQuote->ErrorNo));
        GatewayCreateQuoteResponse rsp;
        rsp.internalId = pQuote->OrderRef - _orderIdGenerator;
        //rsp.timestamp = chrono::steady_clock::now();
        switch (pQuote->ErrorNo)
        {
            case YD_ERROR_NoError:
                _sysIdToInternalIdHash[pQuote->QuoteSysID] = pQuote->OrderRef;
                rsp.rejectReason = RejectReason::ExchangeSuccess;
                rsp.userFieldInt = pQuote->QuoteSysID;
                break;
            default:
                rsp.rejectReason = RejectReason::Error;
                STRCPY(rsp.errorMessage, getInnerErrorMessage(pQuote->ErrorNo).c_str());
                break;
        }
        OrderService::getInstance().pushMessage(rsp);
    }
    else
    {
        OMM_LOG_DEBUG(_logger, "notifyQuote, orderRef:" << pQuote->OrderRef << " QuoteSysID: " << pQuote->QuoteSysID << " BidOrderSysID: " << pQuote->BidOrderSysID
                << " instrumentid:" << pInstrument->InstrumentID
                << " errorInfo:" << getInnerErrorMessage(pQuote->ErrorNo)
                << " AskOrderSysID: " << pQuote->AskOrderSysID << " ErrorNo:" << pQuote->ErrorNo);
        switch (pQuote->ErrorNo)
        {
            case YD_ERROR_NoError:
                _queryQuoteMap.emplace(pQuote->QuoteSysID, BidAskOrderInfo{pQuote->BidOrderSysID, pQuote->AskOrderSysID, pInstrument});
                break;
            default:
                break;
        }
    }
}

void YDService::notifyFailedQuote(const YDInputQuote *pFailedQuote, const YDInstrument *pInstrument, const YDAccount *pAccount) 
{
    if (_initFlag)
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedQuote, ErrorNo:" << pFailedQuote->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pFailedQuote->ErrorNo)
                << " OrderRef:" << pFailedQuote->OrderRef);
        GatewayCreateQuoteResponse rsp;
        rsp.internalId = pFailedQuote->OrderRef - _orderIdGenerator;
        STRCPY(rsp.errorMessage, getInnerErrorMessage(pFailedQuote->ErrorNo).c_str());
        rsp.rejectReason = RejectReason::Error;
        //rsp.timestamp = steady_clock::now();
        OrderService::getInstance().pushMessage(rsp);
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedQuote, ErrorNo:" << pFailedQuote->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pFailedQuote->ErrorNo)
                << " internalId:" << pFailedQuote->OrderRef);
    }
}

void YDService::notifyFailedCancelQuote(const YDFailedCancelQuote *pFailedCancelQuote, const YDExchange *pExchange, const YDAccount *pAccount)
{
    if (_initFlag)
    {
        GatewayCancelQuoteResponse rsp;
        if (auto it = _sysIdToInternalIdHash.find(pFailedCancelQuote->QuoteSysID); it != _sysIdToInternalIdHash.end())
        {
            rsp.internalId = it->second - _orderIdGenerator;
            rsp.rejectReason = RejectReason::Error;
            STRCPY(rsp.errorMessage, getInnerErrorMessage(pFailedCancelQuote->ErrorNo).c_str());
            OrderService::getInstance().pushMessage(rsp);
            LOG4CPLUS_WARN(_logger, "notifyFailedCancelQuote, ErrorNo:" << pFailedCancelQuote->ErrorNo
                    << " errorInfo:" << getInnerErrorMessage(pFailedCancelQuote->ErrorNo)
                    << " internalId:" << rsp.internalId);
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "discard notifyFailedCancelQuote, ErrorNo:" << pFailedCancelQuote->ErrorNo
                    << " errorInfo:" << getInnerErrorMessage(pFailedCancelQuote->ErrorNo));
        }
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "notifyFailedCancelQuote, ErrorNo:" << pFailedCancelQuote->ErrorNo
                << " errorInfo:" << getInnerErrorMessage(pFailedCancelQuote->ErrorNo));
    }
}

void YDService::notifyRequestForQuote(const YDRequestForQuote *pRequestForQuote, const YDInstrument *pInstrument)
{
    LOG4CPLUS_WARN(_logger, "询价通知, ins:" << pInstrument->InstrumentID << " quoteRequestId:" << pRequestForQuote->RequestForQuoteID <<
            " exchangeTime:" << pRequestForQuote->RequestTime);
    QuoteRequest quoteRequest;
    STRCPY(quoteRequest.instrumentId, pInstrument->InstrumentID);
    //quoteRequest.receiveTime = std::chrono::steady_clock::now();

    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto index = hashInstrumentId(quoteRequest.instrumentId);
    if (index != -1)
    {
        auto& instrument = instruments[index];
        quoteRequest.exchangeId = instrument.exchangeId;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "discard quote request, can't get exchangeid, instrumentid:" << quoteRequest.instrumentId);
        return;
    }

    snprintf(quoteRequest.quoteRequestId, sizeof(quoteRequest.quoteRequestId), "%d", pRequestForQuote->RequestForQuoteID);
    STRCPY(quoteRequest.internalQuoteRequestId, quoteRequest.quoteRequestId);

    //sprintf(quoteRequest.exchangeTime, "%d", pRequestForQuote->RequestTime);
    stringstream ss;
    auto exchangeTime = chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    ss << put_time(localtime(&exchangeTime), "%F %T");
    STRCPY(quoteRequest.exchangeTime, ss.str().c_str());

    OMM_LOG_INFO(_logger, "QuoteRequest[" << quoteRequest << "]");
    quoteRequest.receiveTime = getNowTimeNs();
    //OrderService::getInstance().pushMessage(quoteRequest);
    MarketDataService::getInstance().onRtnForQuoteData(quoteRequest);
}

ExchangeId YDService::getExchangeId(const char* exchangeId)
{
    if (strcmp(exchangeId, "SHFE") == 0)
    {
        return SHFE;
    }
    else if (strcmp(exchangeId, "CZCE") == 0)
    {
        return CZCE;
    }
    else if (strcmp(exchangeId, "DCE") == 0)
    {
        return DCE;
    }
    else if (strcmp(exchangeId, "INE") == 0)
    {
        return INE;
    }
    else if (strcmp(exchangeId, "CFFEX") == 0)
    {
        return CFFEX;
    }
    return UNKNOWN_EXCHANGE;
}

void YDService::notifyTradingSegment(const YDExchange* pExchange, int segmentTime)
{
    LOG4CPLUS_WARN(_logger, "Exchange:" << pExchange->ExchangeID << " Segment:" << segmentTime);
	auto exchangeId = getExchangeId(pExchange->ExchangeID);
    _currentSegmentTime = segmentTime;
    if (InstrumentManager::getInstance().isReady())
    {
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i = 0; i < instrumentsSize; ++i)
        {
            Instrument& instrument = instruments[i];
            instrument.tradingStatus = getTradingStatus(instrument, exchangeId);
            // 更新期限的状态
            if (instrument.pExpiry) instrument.pExpiry->tradingStatus = instrument.tradingStatus;
            MarketDataService::getInstance().setTradingStatus(instrument.underlyingId, exchangeId, instrument.tradingStatus);
        }
    }
}

InstrumentTradingStatus YDService::getTradingStatus(const Instrument& instrument, ExchangeId exchangeId) 
{
    if ((instrument.exchangeId == SHFE && exchangeId == SHFE) ||
        (instrument.exchangeId == INE && exchangeId == INE) ||
        (instrument.exchangeId == SHFE && exchangeId == EXCHANGE_UNINITIALIZED) ||
        (instrument.exchangeId == INE && exchangeId == EXCHANGE_UNINITIALIZED))
    {
        // _currentSegmentTime表示从该交易日开始到此时间的秒数
        switch (_currentSegmentTime)
        {
            case 57300://08:55
                return InstrumentTradingStatus::Auction;
            case 57540://08:59
                return InstrumentTradingStatus::MidBreak;
            case 57600://09:00
                return InstrumentTradingStatus::Trading;
            case 62100://10:15
                return InstrumentTradingStatus::MidBreak;
            case 63000://10:30
                return InstrumentTradingStatus::Trading;
            case 66600://11:30
                return InstrumentTradingStatus::MidBreak;
            case 73800://13:30
                return InstrumentTradingStatus::Trading;
            case 79200://15:00
                return InstrumentTradingStatus::Close;
            case 14100://20:55
                return InstrumentTradingStatus::Auction;
            case 14340://20:59
                return InstrumentTradingStatus::MidBreak;
            case 14400://21:00
                return InstrumentTradingStatus::Trading;
            case 21600://23:00
                if (strcmp(instrument.underlyingId, "rb") == 0 ||
                    strcmp(instrument.underlyingId, "hc") == 0 ||
                    strcmp(instrument.underlyingId, "bu") == 0 ||
                    strcmp(instrument.underlyingId, "nr") == 0 ||
                    strcmp(instrument.underlyingId, "lu") == 0 ||
                    strcmp(instrument.underlyingId, "ru") == 0)
                {
                    // 21：00－23：00（螺纹钢、热轧卷板、石油沥青、天然橡胶, 20号胶,低硫燃油）
                    return InstrumentTradingStatus::Close;
                }
                else if (strcmp(instrument.underlyingId, "cu") == 0 ||
                         strcmp(instrument.underlyingId, "al") == 0 ||
                         strcmp(instrument.underlyingId, "pb") == 0 ||
                         strcmp(instrument.underlyingId, "zn") == 0 ||
                         strcmp(instrument.underlyingId, "ni") == 0 ||
                         strcmp(instrument.underlyingId, "bc") == 0 ||
                         strcmp(instrument.underlyingId, "sn") == 0)
                {
                    // 21：00－01：00 （铜、铝、铅、锌、镍、锡, 国际铜）
                    return InstrumentTradingStatus::Trading;
                }
                else if (strcmp(instrument.underlyingId, "au") == 0 ||
                         strcmp(instrument.underlyingId, "sc") == 0 ||
                         strcmp(instrument.underlyingId, "ag") == 0)
                {
                    // 21：00－02：30 （黄金、白银、原油）
                    return InstrumentTradingStatus::Trading;
                }
                else
                {
                    return InstrumentTradingStatus::Close;
                }
            case 28800://01:00
                if (strcmp(instrument.underlyingId, "rb") == 0 ||
                    strcmp(instrument.underlyingId, "hc") == 0 ||
                    strcmp(instrument.underlyingId, "bu") == 0 ||
                    strcmp(instrument.underlyingId, "nr") == 0 ||
                    strcmp(instrument.underlyingId, "lu") == 0 ||
                    strcmp(instrument.underlyingId, "ru") == 0)
                {
                    // 21：00－23：00（螺纹钢、热轧卷板、石油沥青、天然橡胶, 20号胶,低硫燃油）
                    return InstrumentTradingStatus::Close;
                }
                else if (strcmp(instrument.underlyingId, "cu") == 0 ||
                         strcmp(instrument.underlyingId, "al") == 0 ||
                         strcmp(instrument.underlyingId, "pb") == 0 ||
                         strcmp(instrument.underlyingId, "zn") == 0 ||
                         strcmp(instrument.underlyingId, "ni") == 0 ||
                         strcmp(instrument.underlyingId, "bc") == 0 ||
                         strcmp(instrument.underlyingId, "sn") == 0)
                {
                    // 21：00－01：00 （铜、铝、铅、锌、镍、锡, 国际铜）
                    return InstrumentTradingStatus::Close;
                }
                else if (strcmp(instrument.underlyingId, "au") == 0 ||
                         strcmp(instrument.underlyingId, "sc") == 0 ||
                         strcmp(instrument.underlyingId, "ag") == 0)
                {
                    // 21：00－02：30 （黄金、白银、原油）
                    return InstrumentTradingStatus::Trading;
                }
                else
                {
                    return InstrumentTradingStatus::Close;
                }
            case 34200://02:30
                return InstrumentTradingStatus::Close;
            default:
                break;
        }
    }
    else if ((instrument.exchangeId == DCE && exchangeId == DCE) ||
             (instrument.exchangeId == CZCE && exchangeId == CZCE) ||
             (instrument.exchangeId == DCE && exchangeId == EXCHANGE_UNINITIALIZED) ||
             (instrument.exchangeId == CZCE && exchangeId == EXCHANGE_UNINITIALIZED))
    {
        switch (_currentSegmentTime)
        {
            case 57300://08:55
                return InstrumentTradingStatus::Auction;
            case 57540://08:59
                return InstrumentTradingStatus::MidBreak;
            case 57600://09:00
            case 62090://10:14:50
                return InstrumentTradingStatus::Trading;
            case 62100://10:15
                return InstrumentTradingStatus::MidBreak;
            case 63000://10:30
            case 66590://11:29:50
                return InstrumentTradingStatus::Trading;
            case 66600://11:30
                return InstrumentTradingStatus::MidBreak;
            case 73800://13:30
            case 79190://14:59:50
                return InstrumentTradingStatus::Trading;
            case 79200://15:00
                return InstrumentTradingStatus::Close;
            case 14100://20:55
                return InstrumentTradingStatus::Auction;
            case 14340://20:59
                return InstrumentTradingStatus::MidBreak;
            case 14400://21:00
            case 21590://22:59:50
                return InstrumentTradingStatus::Trading;
            case 21600://23:00
                return InstrumentTradingStatus::Close;
            default:
                break;
        }
    }
    LOG4CPLUS_WARN(_logger, "cannot get instrumentid:" << instrument.instrumentId << " trading status, set close");
    return InstrumentTradingStatus::Close;
}

YDService::OrderQuoteNum YDService::getOutOfControlOrdersNum()
{
	OrderQuoteNum result;
	result.orderNum = _queryOrderMap.size();
	result.quoteNum = _queryQuoteMap.size();
	return result;
}

void YDService::deleteOutOfControlOrders()
{
    for (auto quoteIter = _queryQuoteMap.begin(); quoteIter != _queryQuoteMap.end(); quoteIter++)
    {
        YDCancelQuote cancelQuote;
        memset(&cancelQuote, 0, sizeof(cancelQuote));
        cancelQuote.QuoteSysID = quoteIter->first;
        if (!_pTraderAPI->cancelQuote(&cancelQuote, quoteIter->second.pInstrument->m_pExchange))
        {
            LOG4CPLUS_ERROR(_logger, "Delete quote error, QuoteSysID:" << quoteIter->first
                    << " instrumentid:" << quoteIter->second.pInstrument->InstrumentID);
            cout << "Delete quote error, QuoteSysID:" << quoteIter->first
                    << " instrumentid:" << quoteIter->second.pInstrument->InstrumentID << endl;
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "Delete quote success, QuoteSysID:" << quoteIter->first
                    << " instrumentid:" << quoteIter->second.pInstrument->InstrumentID);
        }
    }
    
    for (auto& order : _queryOrderMap)
    {
        YDCancelOrder cancelOrder;
        memset(&cancelOrder, 0, sizeof(cancelOrder));
        cancelOrder.YDOrderFlag = YD_YOF_Normal;
        cancelOrder.OrderSysID = order.first;
        if (!_pTraderAPI->cancelOrder(&cancelOrder, order.second->m_pExchange))
        {
            LOG4CPLUS_ERROR(_logger, "Delete order error, OrderSysID:" << order.first
                    << " instrumentid:" << order.second->InstrumentID);
            cout << "Delete order error, OrderSysID:" << order.first
                    << " instrumentid:" << order.second->InstrumentID << endl;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "Delete order success, OrderSysID:" << order.first
                    << " instrumentid:" << order.second->InstrumentID);
        }
    }
}

string YDService::getInnerErrorMessage(int errorCode)
{
	switch (errorCode)
	{
        case YD_ERROR_NoError:
            return "YD_ERROR_NoError";
        case YD_ERROR_NoPositionToClose:
            return "YD_ERROR_NoPositionToClose";
        case YD_ERROR_NoMoneyToOpen:
            return "YD_ERROR_NoMoneyToOpen";
        case YD_ERROR_SystemNotReady:
            return "YD_ERROR_SystemNotReady";
        case YD_ERROR_InvalidInstrument:
            return "YD_ERROR_InvalidInstrument";
        case YD_ERROR_InvalidAccount:
            return "YD_ERROR_InvalidAccount";
        case YD_ERROR_OrderFieldError:
            return "YD_ERROR_OrderFieldError";
        case YD_ERROR_MemoryExceed:
            return "YD_ERROR_MemoryExceed";
        case YD_ERROR_NoTradingCodeInExchange:
            return "YD_ERROR_NoTradingCodeInExchange";
        case YD_ERROR_CanNotSendToExchange:
            return "YD_ERROR_CanNotSendToExchange";
        case YD_ERROR_NoTradingRight:
            return "YD_ERROR_NoTradingRight";
        case YD_ERROR_InvalidOrderVolume:
            return "YD_ERROR_InvalidOrderVolume";
        case YD_ERROR_InvalidClientAPP:
            return "YD_ERROR_InvalidClientAPP";
        case YD_ERROR_PositionLimitExceed:
            return "YD_ERROR_PositionLimitExceed";
        case YD_ERROR_TradeVolumeExceed:
            return "YD_ERROR_TradeVolumeExceed";
        case YD_ERROR_OrderCancelLimitExceed:
            return "YD_ERROR_OrderCancelLimitExceed";
        case YD_ERROR_OrderOpenLimitExceed:
            return "YD_ERROR_OrderOpenLimitExceed";
        case YD_ERROR_InvalidConnectionID:
            return "YD_ERROR_InvalidConnectionID";
        case YD_ERROR_AlreadyLogined:
            return "YD_ERROR_AlreadyLogined";
        case YD_ERROR_PasswordError:
            return "YD_ERROR_PasswordError";
        case YD_ERROR_TooManyRequests:
            return "YD_ERROR_TooManyRequests";
        case YD_ERROR_InvalidUsername:
            return "YD_ERROR_InvalidUsername";
        case YD_ERROR_UsernameMismatch:
            return "YD_ERROR_UsernameMismatch";
        case YD_ERROR_OldPasswordMismatch:
            return "YD_ERROR_OldPasswordMismatch";
        case YD_ERROR_InsertOrderTooFast:
            return "YD_ERROR_InsertOrderTooFast";
        case YD_ERROR_PossibleSelfTrade:
            return "YD_ERROR_PossibleSelfTrade";
        case YD_ERROR_NoAdminRight:
            return "YD_ERROR_NoAdminRight";
        case YD_ERROR_InvalidAddress:
            return "YD_ERROR_InvalidAddress";
        case YD_ERROR_OrderTypeNotSupported:
            return "YD_ERROR_OrderTypeNotSupported";
        case YD_ERROR_CancelOrderFieldError:
            return "YD_ERROR_CancelOrderFieldError";
        case YD_ERROR_InvalidExchange:
            return "YD_ERROR_InvalidExchange";
        case YD_ERROR_OrderNotFound:
            return "YD_ERROR_OrderNotFound";
        case YD_ERROR_OrderNotBelongToAccount:
            return "YD_ERROR_OrderNotBelongToAccount";
        case YD_ERROR_OrderFinished:
            return "YD_ERROR_OrderFinished";
        case YD_ERROR_OnlyLimitOrderCanBeCanceled:
            return "YD_ERROR_OnlyLimitOrderCanBeCanceled";
        case YD_ERROR_ClientReportError:
            return "YD_ERROR_ClientReportError";
        case YD_ERROR_TooManyOrders:
            return "YD_ERROR_TooManyOrders";
        case YD_ERROR_InstrumentCanNotTrade:
            return "YD_ERROR_InstrumentCanNotTrade";
        case YD_ERROR_YDOrderFlagNotSupported:
            return "YD_ERROR_YDOrderFlagNotSupported";
        case YD_ERROR_NotOptionInstrument:
            return "YD_ERROR_NotOptionInstrument";
        case YD_ERROR_PriceOutOfLimit:
            return "YD_ERROR_PriceOutOfLimit";
        case YD_ERROR_CrossPriceInQuote:
            return "YD_ERROR_CrossPriceInQuote";
        case YD_ERROR_QuoteFieldError:
            return "YD_ERROR_QuoteFieldError";
        case YD_ERROR_QuoteVolumeError:
            return "YD_ERROR_QuoteVolumeError";
        case YD_ERROR_QuoteNotFound:
            return "YD_ERROR_QuoteNotFound";
        case YD_ERROR_CancelQuoteFieldError:
            return "YD_ERROR_CancelQuoteFieldError";
        case YD_ERROR_QuoteNotBelongToAccount:
            return "YD_ERROR_QuoteNotBelongToAccount";
        case YD_ERROR_QuoteFinished:
            return "YD_ERROR_QuoteFinished";
        case YD_ERROR_QuoteNotSupported:
            return "YD_ERROR_QuoteNotSupported";
        case YD_ERROR_CannotCancelQuoteDerivedOrder:
            return "YD_ERROR_CannotCancelQuoteDerivedOrder";
        case YD_ERROR_TooManyLogines:
            return "YD_ERROR_TooManyLogines";
        case YD_ERROR_NoEnoughPositiontoMakeCombPosition:
            return "YD_ERROR_NoEnoughPositiontoMakeCombPosition";
        case YD_ERROR_NoEnoughCombPosition:
            return "YD_ERROR_NoEnoughCombPosition";
        case YD_ERROR_NoMoneyForSplitCombPosition:
            return "YD_ERROR_NoMoneyForSplitCombPosition";
        case YD_ERROR_InvalidCombPosition:
            return "YD_ERROR_InvalidCombPosition";
        case YD_ERROR_CannotSelectConnection:
            return "YD_ERROR_CannotSelectConnection";
        case YD_ERROR_SelectConnectionTooFrequently:
            return "YD_ERROR_SelectConnectionTooFrequently";
        case YD_ERROR_InvalidSelectConnection:
            return "YD_ERROR_InvalidSelectConnection";
        case YD_ERROR_TooLowApiVersion:
            return "YD_ERROR_TooLowApiVersion";
        case YD_ERROR_InvalidTradingRight:
            return "YD_ERROR_InvalidTradingRight";
        case YD_ERROR_InvalidProduct:
            return "YD_ERROR_InvalidProduct";
        case YD_ERROR_InvalidAlterMoneyField:
            return "YD_ERROR_InvalidAlterMoneyField";
        case YD_ERROR_TooHighApiVersion:
            return "YD_ERROR_TooHighApiVersion";
        case YD_ERROR_MoneyUsageTooLow:
            return "YD_ERROR_MoneyUsageTooLow";
        case YD_ERROR_InvalidInstrumentPairToExecuteTogether:
            return "YD_ERROR_InvalidInstrumentPairToExecuteTogether";
        case YD_ERROR_NotOnExpireDay:
            return "YD_ERROR_NotOnExpireDay";
        case YD_ERROR_NotProperTime:
            return "YD_ERROR_NotProperTime";
        case YD_ERROR_OptonLongPositionCostLimitExceed:
            return "YD_ERROR_OptonLongPositionCostLimitExceed";
        case YD_ERROR_PriceToTriggerFuse:
            return "YD_ERROR_PriceToTriggerFuse";
        case YD_ERROR_ExchangeDoesNotSupport:
            return "YD_ERROR_ExchangeDoesNotSupport";
        case YD_ERROR_InvalidOrderRef:
            return "YD_ERROR_InvalidOrderRef";

        /// error numbers generated by ydAPI
        case YD_ERROR_CannotSend:
            return "YD_ERROR_CannotSend";
        case YD_ERROR_TooManyInMultiOrders:
            return "YD_ERROR_TooManyInMultiOrders";

        /// error numbers generated by exchanges
        case YD_ERROR_ExchangeReportError:
            return "YD_ERROR_ExchangeReportError";
        case 71006: // 大商所 71006 开仓数量超过客户限制
            return "大商所 71006 开仓数量超过客户限制";
        default:
            return std::to_string(errorCode);
	}
    return "";
}
