#include "unistd.h"
#include "ommglobals.h"
#include "functions.h"
#include "TcpShmService.h"
#include "InstrumentManager.h"
#include "MarketDataService.h"
#include "TradingTimeManager.h"

#include <ctime>
#include <limits>
#include <chrono>
#include <set>

using namespace std;

static const int IDMULTIPLIER = 1000000;

TcpShmService& TcpShmService::getInstance()
{
    static TcpShmService instance(TRADE_CLIENT_NAME + getLocalTimeSec(),TRADE_CLIENT_NAME + getLocalTimeSec());
    return instance;
}

TcpShmService::TcpShmService(const std::string& ptcp_dir, const std::string& name) : TSClient(ptcp_dir, name),conn(GetConnection())
{
    _logger = log4cplus::Logger::getInstance( stringToTString("TcpShmService"));
    poll_shm_thr = nullptr;
    poll_tcp_thr = nullptr;

	//internalId初始值
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	_orderIdGeneratorStarter = (ptm->tm_hour * 60 + ptm->tm_min) % 2130;
	orderIdGenerator = _orderIdGeneratorStarter * IDMULTIPLIER;
}

TcpShmService::~TcpShmService()
{
    if(!_isStopOnUnexpectedExit)
    {
        stop();
    }
}

bool TcpShmService::stopOnUnexpectedExit()
{
    stop();
    _isStopOnUnexpectedExit = true;
    return true;
}

bool TcpShmService::initialize()
{
    return true;
}

void TcpShmService::start()
{
    try
    {
        runTcpshmClient(USE_SHM,TRADE_SERVER_IP.c_str(),TRADE_SERVER_PORT);
        if(GATEWAY == "CTP")
            _platformId = FTDC;
        else if(GATEWAY == "HUNDSUN")
            _platformId = HUNDSUN;
        else if(GATEWAY == "ESUNNY")
            _platformId = ESUNNY;
        else if(GATEWAY == "ROOTNET")
            _platformId = ROOTNET;
        else if(GATEWAY == "YD")
            _platformId = YD;
        else{
            LOG4CPLUS_ERROR(_logger, "TcpShm Start Error: GateWay not set!" );
        }
        InstrumentManager::getInstance().registerTradingPlatform(this);
        _isTradeConnected = true;
        _isTcpshm = true;
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Start Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Start Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Start Exception: ...");
    }
}

bool TcpShmService::queryInstrumentsStatus() {
    MsgHeader* header = conn.Alloc(sizeof(QueryInstrumentsStatusRequest));
    if(!header) return false;
    QueryInstrumentsStatusRequest req;
    memset(&req, 0, sizeof(req));
    header->msg_type = INSTRUMENTSTATUSREQ;
    memcpy(header + 1, &req, sizeof(QueryInstrumentsStatusRequest));
    conn.Push();
    return true;
}

void TcpShmService::stop()
{
    try
    {
        if(poll_shm_thr && poll_shm_thr->joinable()) poll_shm_thr->join();
        if(poll_tcp_thr && poll_tcp_thr->joinable()) poll_tcp_thr->join();
        InstrumentManager::getInstance().unregisterTradingPlatform(this);
        _isTradeConnected = false;
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Stop Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Stop Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "TcpShm Stop Exception: ...");
    }
}

ReturnType TcpShmService::sendOrder(GatewayCreateOrderRequest const& order)
{
    LOG4CPLUS_INFO(_logger, "TcpShm Send Order: " << order);
    TDGWCreateOrderRequest createOrder;
    memcpy(&(createOrder), &order, sizeof(GatewayCreateOrderRequest));
    
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

    if (!order.pInstrument) return SendingOrderFailure;
    STRNCPY(createOrder.instrumentId, order.pInstrument->instrumentId, sizeof(order.pInstrument->instrumentId));
    createOrder.exchangeId = order.pInstrument->exchangeId;
    auto index = hashInstrumentId(order.pInstrument->instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        return SendingOrderFailure;
    }
    bool ret = sendCreateOrderRequest(createOrder);
    if(ret == true)
        return Success;
    else
        return  SendingOrderFailure;
}

ReturnType TcpShmService::deleteOrder(GatewayCancelOrderRequest const& order)
{
    TDGWCancelOrderRequest cancelOrder;
    memcpy(&(cancelOrder), &order, sizeof(GatewayCancelOrderRequest));
    bool ret = sendCancelOrderRequest(cancelOrder);
    if(ret == true)
        return Success;
    else
        return  DeletingOrderFailure;
}

ReturnType TcpShmService::sendQuote(GatewayCreateQuoteRequest const& quote)
{
    TDGWCreateQuoteRequest createQuote;
    memcpy(&(createQuote), &quote, sizeof(GatewayCreateQuoteRequest));
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    if (!quote.pInstrument) return SendingOrderFailure;
    STRNCPY(createQuote.instrumentId, quote.pInstrument->instrumentId, sizeof(quote.pInstrument->instrumentId));
    createQuote.exchangeId = quote.pInstrument->exchangeId;
    auto index = hashInstrumentId(quote.pInstrument->instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        return SendingOrderFailure;
    }
    bool ret = sendCreateQuoteRequest(createQuote);
    if(ret == true)
        return Success;
    else
        return  SendingOrderFailure;
}

ReturnType TcpShmService::deleteQuote(GatewayCancelQuoteRequest const& quote)
{
    TDGWCancelQuoteRequest cancelQuote;
    memcpy(&(cancelQuote), &quote, sizeof(GatewayCancelQuoteRequest));
    bool ret = sendCancelQuoteRequest(cancelQuote);
    if(ret == true)
        return Success;
    else
        return  DeletingOrderFailure;
}

void TcpShmService::pushMessage(GatewayCreateOrderRequest const& req_)
{
    if (sendOrder(req_) != Success) {
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API send fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void TcpShmService::pushMessage(GatewayCancelOrderRequest const& req_)
{
    if (deleteOrder(req_) != Success) {
        GatewayCancelOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API cancel fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void TcpShmService::pushMessage(GatewayCreateQuoteRequest const& req_)
{
    ReturnType returnType = sendQuote(req_);
    if (returnType != Success)
    {
        GatewayCreateQuoteResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "CTP:API failure");

        OrderService::getInstance().pushMessage(rsp);
    }
}

void TcpShmService::pushMessage(GatewayCancelQuoteRequest const& req_)
{
    ReturnType returnType = deleteQuote(req_);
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

void TcpShmService::onOrderResponse(OrderFeed& orderfeed)
{
    OrderService::getInstance().pushMessage(orderfeed);
}

void TcpShmService::onTradeResponse(TradeFeed& tradefeed)
{
    OrderService::getInstance().pushMessage(tradefeed);
}

void TcpShmService::onQuoteResponse(QuoteFeed& quotefeed)
{
    OrderService::getInstance().pushMessage(quotefeed);
}

std::vector<Instrument> TcpShmService::queryInstruments()
{
    std::vector<Instrument> result;
    try
    {
        if (!_isTradeConnected)
        {
            LOG4CPLUS_ERROR(_logger, "下载合约失败,交易还未初始化");
            throw InternalErrorCode::FTDC_NOT_LOGIN;
        }

        _queryFinishFlag = false;
        QueryInstrumentsRequest reqQryInstrument;
        memset(&reqQryInstrument, 0, sizeof(reqQryInstrument));
        bool ret = false;
        ret = sendQueryInstrumentsReq(reqQryInstrument);
        if(ret == false)
        {
            LOG4CPLUS_ERROR(_logger, "TCPSHM查询所有合约请求出错" << LEVEL_2_DELIMINATOR << "ErrorId" << LEVEL_3_DELIMINATOR << ret);
            throw InternalErrorCode::FTDC_BAD_QUERY;
        }
        {
            unique_lock<mutex> lck(_syncQueryMutex);
            if(!_queryConditionVariable.wait_for(lck, chrono::seconds(60), [this]{return _queryFinishFlag;}))
            {
                LOG4CPLUS_ERROR(_logger, "下载合约失败, 请求超时.");
                throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
            }
        }

        _queryFinishFlag = false;
        QueryPositionsRequest request;
        memset(&request, 0, sizeof(request));

        _queryPositionsMap.clear();
        ret = sendQueryPositonsReq(request);
        if (ret == false)
        {
            LOG4CPLUS_ERROR(_logger, "TCPSHM查询所有持仓请求出错" << LEVEL_2_DELIMINATOR << "ErrorId" << LEVEL_3_DELIMINATOR << ret);
            throw InternalErrorCode::FTDC_BAD_QUERY;
        }
        {
            unique_lock<mutex> lck(_syncQueryMutex);
            if(!_queryConditionVariable.wait_for(lck, chrono::seconds(30), [this]{return _queryFinishFlag;}))
            {
                LOG4CPLUS_ERROR(_logger, "查询持仓失败, 请求超时.");
                throw InternalErrorCode::FTDC_QUERY_TIMEOUT;
            }
        }
        vector<string> instrumentIds;
        for (auto instrument : _queryInstrumentsVector)
            instrumentIds.push_back(instrument.instrumentId);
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
            LOG4CPLUS_INFO(_logger, "TCPSHM查询获得合约(" << ++count << "/" << _queryInstrumentsVector.size() << ")[" << toString(instrument) << "]");
        }
        return _queryInstrumentsVector;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger,  "下载TCPSHM合约时出错.");
        exit(1);
    }

    return result;
}

PlatformId TcpShmService::getPlatformId()
{
    return _platformId;
}

bool TcpShmService::canHandle(Instrument const& instrument_)
{
    if (instrument_.exchangeId == CFFEX
            || instrument_.exchangeId == SHFE
            || instrument_.exchangeId == INE
            || instrument_.exchangeId == DCE
            || instrument_.exchangeId == GFEX
            || instrument_.exchangeId == CZCE)
    {
        return true;
    }
    return false;
}

bool TcpShmService::isLive()
{
    return true;
}

void TcpShmService::onQueryInstruments(orderservice::OrderInstrumentResMessage const& instruments)
{
    LOG4CPLUS_INFO(_logger, "TCPSHM查询获得合约(" << instruments.instrument_size() << ")[" << instruments.DebugString() << "]");
    for(int i = 0;i<instruments.instrument_size();i++){
        orderservice::Instrument ins = instruments.instrument(i);
        Instrument instrument;
        instrument.platformId = (PlatformId)ins.platformid();
        //合约名称
        STRNCPY(instrument.instrumentName, ins.instrumentname().c_str(), sizeof(instrument.instrumentName));
        //合约代码
        STRNCPY(instrument.instrumentId, ins.instrumentid().c_str(), sizeof(instrument.instrumentId));
        //最小Tick
        instrument.minimumTick = ins.minimumtick();
        //交易所
        instrument.exchangeId = (ExchangeId)ins.exchangeid();
        //合约乘数
        instrument.instrumentMultiplier = ins.instrumentmultiplier();
        // 涨停价
        instrument.upperLimit = ins.upperlimit();
        // 跌停价
        instrument.lowerLimit = ins.lowerlimit();
        switch (ins.instrumenttype())
        {
        case orderservice::Instrument_InstrumentType::Instrument_InstrumentType_Futures:
            instrument.instrumentType = InstrumentType::Futures;
            instrument.strike = 0;
            instrument.isCall = NOT_APPLICABLE;
            break;
        case orderservice::Instrument_InstrumentType::Instrument_InstrumentType_Options:
            instrument.instrumentType = InstrumentType::Options;
            instrument.strike = ins.strike();
            instrument.isCall = (CallPutType)ins.iscall();
            break;
        case orderservice::Instrument_InstrumentType::Instrument_InstrumentType_Combinations:
            instrument.instrumentType = InstrumentType::Combinations;
            instrument.strike = 0;
            instrument.isCall = NOT_APPLICABLE;
            break;
        case orderservice::Instrument_InstrumentType::Instrument_InstrumentType_Stock:
            instrument.instrumentType = InstrumentType::Stock;
            instrument.strike = 0;
            instrument.isCall = NOT_APPLICABLE;
            break;
        case orderservice::Instrument_InstrumentType::Instrument_InstrumentType_EFP:
            instrument.instrumentType = InstrumentType::EFP;
            instrument.strike = 0;
            instrument.isCall = NOT_APPLICABLE;
            break;
        default:
            instrument.instrumentType = InstrumentType::Unknown;
            instrument.strike = 0;
            instrument.isCall = NOT_APPLICABLE;
            break;
        }
        //到期日
        if (ins.expdate() != 0)
            instrument.expDate = intDateToExpiryDate(ins.expdate());
        //标的代码
        string underlyingId = instrument.instrumentId;
        smatch m;
        regex_search(underlyingId, m, _underlyingAssetRegex);
        if (m[1].length() != 0)
            STRNCPY(instrument.underlyingId, m[1].str().c_str(), sizeof(instrument.underlyingId));
        else
            STRNCPY(instrument.underlyingId, m[0].str().c_str(), sizeof(instrument.underlyingId));
        _queryInstrumentsVector.push_back(instrument);
    }
}

void TcpShmService::onQueryInstrumentsEnd() {
    LOG4CPLUS_INFO(_logger, "TCPSHM查询获得合约总数(" << _queryInstrumentsVector.size() << ")");
    unique_lock<mutex> lck(_syncQueryMutex);
    _queryFinishFlag = true;
    _queryConditionVariable.notify_all();
}

void TcpShmService::onQueryPositions(orderservice::OrderPositionResMessage const& positions)
{
    for(int i = 0;i < positions.position_size();i++){
        orderservice::Position pos = positions.position(i);
        PositionInfo &position = _queryPositionsMap[pos.instrumentid()];
        STRNCPY(position.instrumentId, pos.instrumentid().c_str(), sizeof(position.instrumentId));
        position.longPosition = pos.totallongposition();
        position.todayLongPosition = pos.todaylongposition();
        position.longExerciseFrozen = pos.longexercisefrozen();
        position.shortPosition = pos.totalshortposition();
        position.todayShortPosition = pos.todayshortposition();
        position.shortExerciseFrozen = pos.shortexercisefrozen();
        position.preSettlePrice = pos.presettleprice();
        LOG4CPLUS_INFO(_logger, "TCPSHM查询获得持仓:ins:" << pos.instrumentid() << " long:"  << pos.totallongposition() << " short:"  << pos.totalshortposition() );
    }
}

void TcpShmService::onQueryPositionsEnd() {
    unique_lock<mutex> lck(_syncQueryMutex);
    _queryFinishFlag = true;
    _queryConditionVariable.notify_all();
}

void TcpShmService::onQueryPositions(PositionInfo const& pPosition)
{
    PositionInfo &position = _queryPositionsMap[pPosition.instrumentId];
    STRNCPY(position.instrumentId, pPosition.instrumentId, sizeof(position.instrumentId));
    position.longPosition = pPosition.longPosition;
    position.todayLongPosition = pPosition.todayLongPosition;
    position.longExerciseFrozen = pPosition.longExerciseFrozen;
    position.shortPosition = pPosition.shortPosition;
    position.todayShortPosition = pPosition.todayShortPosition;
    position.shortExerciseFrozen = pPosition.shortExerciseFrozen;
    position.preSettlePrice = pPosition.preSettlePrice;

    if (pPosition.isLast)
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

void TcpShmService::onQueryInstruments(InstrumentInfo const& pInstrument)
{

    Instrument instrument;
    instrument.platformId = pInstrument.platformId;
    //合约名称
    STRNCPY(instrument.instrumentName, gb2312ToUtf8(pInstrument.instrumentName).c_str(), sizeof(instrument.instrumentName));
    //合约代码
    STRNCPY(instrument.instrumentId, pInstrument.instrumentId, sizeof(instrument.instrumentId));
    //最小Tick
    instrument.minimumTick = pInstrument.minimumTick;
    //交易所
    instrument.exchangeId = pInstrument.exchangeId;
    //合约乘数
    instrument.instrumentMultiplier = pInstrument.instrumentMultiplier;
    switch (pInstrument.instrumentType)
    {
    case InstrumentType::Futures:
        instrument.instrumentType = InstrumentType::Futures;
        instrument.strike = 0;
        instrument.isCall = NOT_APPLICABLE;
        break;
    case InstrumentType::Options:
        instrument.instrumentType = InstrumentType::Options;
        instrument.strike = pInstrument.strike;
        instrument.isCall = pInstrument.isCall;
        break;
    case InstrumentType::Combinations:
        instrument.instrumentType = InstrumentType::Combinations;
        instrument.strike = 0;
        instrument.isCall = NOT_APPLICABLE;
        break;
    case InstrumentType::Stock:
        instrument.instrumentType = InstrumentType::Stock;
        instrument.strike = 0;
        instrument.isCall = NOT_APPLICABLE;
        break;
    case InstrumentType::EFP:
        instrument.instrumentType = InstrumentType::EFP;
        instrument.strike = 0;
        instrument.isCall = NOT_APPLICABLE;
        break;
    default:
        instrument.instrumentType = InstrumentType::Unknown;
        instrument.strike = 0;
        instrument.isCall = NOT_APPLICABLE;
        break;
    }
    //到期日
    if (pInstrument.expDate != 0)
        instrument.expDate = intDateToExpiryDate(pInstrument.expDate);
    //标的代码
    string underlyingId = instrument.instrumentId;
    smatch m;
    regex_search(underlyingId, m, _underlyingAssetRegex);
    if (m[1].length() != 0)
        STRNCPY(instrument.underlyingId, m[1].str().c_str(), sizeof(instrument.underlyingId));
    else
        STRNCPY(instrument.underlyingId, m[0].str().c_str(), sizeof(instrument.underlyingId));
    _queryInstrumentsVector.push_back(instrument);

    if (pInstrument.isLast)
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

// 处理交易所与本地时间差 
void TcpShmService::onRtnExchangeTimeOffset(ExchangeTimeOffsetRes const& res) {
    TradingTimeManager::getInstance().setExchangeTimeOffset(res); 
}

void TcpShmService::onRtnInstrumentStatus(InstrumentStatusRes const& statusRes) {
    LOG4CPLUS_INFO(_logger, "发送初始合约状态[underlyingId=" << statusRes.underlyingId << "|NewStatus=" << static_cast<int>(statusRes.tradingStatus) << "]");

    MarketDataService::getInstance().setTradingStatus(statusRes.underlyingId, ExchangeId::EXCHANGE_UNINITIALIZED, statusRes.tradingStatus);

    if (InstrumentManager::getInstance().isReady()) {
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i = 0; i < instrumentsSize; ++i) {
            Instrument& instrument = instruments[i];
            if (strcmp(instrument.underlyingId, statusRes.underlyingId) == 0) {
                instrument.tradingStatus = statusRes.tradingStatus;
                LOG4CPLUS_INFO(_logger, "改变合约状态[InstrumentID=" << instrument.instrumentId << "|NewStatus=" << static_cast<int>(statusRes.tradingStatus) << "]");
            }
        }
    }
}
