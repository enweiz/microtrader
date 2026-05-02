#include "DstarService.h"
#include "OrderService.h"
#include "error.h"
#include "InstrumentManager.h"
#include "ClientService.h"
#include "MarketDataService.h"
#include "TradingTimeManager.h"
#include "RiskService.h"

static const int IDMULTIPLIER = 10000000;
static const int IDMAXINDEX =    9000000;

using namespace std;

DstarService& DstarService::getInstance()
{
    static DstarService instance;
    return instance;
}

DstarService::DstarService()
:   _apiReady(false),_udpReady(false),_currentTradeRetries(0),_clientReqId(0),_orderSocket(-1)
{
    _newOrderClReqId = 1;
    _cancelOrderClReqId = 1000000001;
    _newQuoteclReqId = 2000000001;
    _cancelQuoteclReqId = 3000000001;
    _lastNewOrderClReqId = 0;
    _lastCancelOrderClReqId = 1000000000;
    _lastNewQuoteclReqId = 2000000000;
    _lastCancelQuoteclReqId = 3000000000;//撤quote序号从10亿开始，用于从OnRspOrderDelete接口中区分撤的是Order还是Quote
    _head = (DstarApiHead *)_sendBuf;
    //_head->FrameFlag = DSTAR_API_HEAD_FLAG;
    _head->ProtocolCode = 0;
    //_head->Version = DSTAR_API_PROTOCOL_VERSION;
    //_head->FieldCount = 0;
    //_head->FieldSize = 0;
    _head->DataLen = 0;
    _body = _sendBuf + sizeof(DstarApiHead);
    _logger = log4cplus::Logger::getInstance("DstarService");
    _pTraderAPI = CreateDstarTradeApi();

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

	//internalId初始值
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	_orderIdGeneratorStarter = (ptm->tm_hour * 60 + ptm->tm_min) % 214;
	_orderIdGenerator = _orderIdGeneratorStarter * IDMULTIPLIER;
	orderIdGenerator = _orderIdGenerator;
	LOG4CPLUS_WARN(_logger, "_orderIdGenerator is " << _orderIdGenerator << ", _orderIdGeneratorStarter is " << _orderIdGeneratorStarter);
}

DstarService::~DstarService()
{
    if(!_isStopOnUnexpectedExit)
    {
        // stop();
        release();
        cout << "DstarService Stopped" << endl;
    }
}

bool DstarService::stopOnUnexpectedExit()
{
    // stop();
    release();
    cout << "DstarService Stopped" << endl;
    _isStopOnUnexpectedExit = true;
    return true;
}

void DstarService::stop()
{
    try
    {
        cout << "Stopping DstarService..." << endl;
        // InstrumentManager::getInstance().unregisterTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Stop Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Stop Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Stop Exception: ...");
    }
}

void DstarService::start()
{
    // try
    {
        if(_pTraderAPI)
        {
            LOG4CPLUS_WARN(_logger, "启动DstarService.");
            _pTraderAPI->RegisterSpi(this);

            // 设置api信息
            char addr[64];
            STRCPY(addr, DSTAR_ADDR.c_str());
            _pTraderAPI->RegisterFrontAddress(addr, DSTAR_PORT);
            char path[128];
            STRCPY(path, DSTAR_LOGPATH.c_str());
            _pTraderAPI->SetApiLogPath(path);

            // set user
            DstarApiReqLoginField login;
            STRNCPY(login.AccountNo, DSTAR_ACCOUNTNO.c_str(), sizeof(DstarApiAccountNoType));
            STRNCPY(login.Password, DSTAR_PASSWORD.c_str(), sizeof(DstarApiPasswdType));
            STRNCPY(login.AppId, DSTAR_APPID.c_str(), sizeof(DstarApiAppIdType));
            STRNCPY(login.LicenseNo, DSTAR_LICENSENO.c_str(), sizeof(DstarApiLicenseNoType));
            _pTraderAPI->SetLoginInfo(&login);

            // 设置Api线程绑定的CPU Id, 第一个参数接收通知数据线程Cpu Id,必须绑定
            _pTraderAPI->SetCpuId(RECV_DATA_CPU_ID, -1);

            // 设置通知流订阅起始位置:-1:从最新开始订阅 0:从头订阅，>0:从指定位置订阅
            _pTraderAPI->SetSubscribeStartId(-1);

            // get system info
            char systeminfo[1024] = {0};
            int nLen = 1024;
            unsigned int nVersion = 0;
            int ret = _pTraderAPI->GetSystemInfo(systeminfo, &nLen, &nVersion);
            if (ret != 0)
            {
                LOG4CPLUS_ERROR(_logger, "GetSystemInfo failed, ret: " << ret << ", len: " << ret << ", version:" << nVersion);
                cout << "GetSystemInfo failed, ret: " << ret << ", len: " << ret << ", version:" << nVersion << endl;
                return;
            }

            // submit system info
            DstarApiSubmitInfoField pSubmitInfo = {0};
            STRNCPY(pSubmitInfo.AccountNo, DSTAR_ACCOUNTNO.c_str(), sizeof(DstarApiAccountNoType));
            pSubmitInfo.AuthType = DSTAR_API_AUTHTYPE_DIRECT;
            pSubmitInfo.AuthKeyVersion = nVersion;
            memcpy(pSubmitInfo.SystemInfo, systeminfo, nLen);
            STRNCPY(pSubmitInfo.LicenseNo, DSTAR_LICENSENO.c_str(), sizeof(DstarApiLicenseNoType));
            STRNCPY(pSubmitInfo.ClientAppId, DSTAR_APPID.c_str(), sizeof(DstarApiAppIdType));
            _pTraderAPI->SetSubmitInfo(&pSubmitInfo);
            {
                unique_lock<mutex> lck(_syncQueryMutex);
                ret = _pTraderAPI->Init(DSTAR_API_INIT_QUERY);
                if(!_queryConditionVariable.wait_for(lck, chrono::seconds(30), [this]{return _apiReady;}))
                {
                    LOG4CPLUS_ERROR(_logger, "易盛submit info初始化失败.");
                    cout << "易盛submit info初始化失败." << endl;
                    throw InternalErrorCode::DSTAR_INIT_FAILURE;
                }
            }
            
            // 初始化udp报单socket
            _orderSocket = ::socket(AF_INET, SOCK_DGRAM,0);
            if (-1 == _orderSocket)
            {
                LOG4CPLUS_ERROR(_logger, "易盛init socket初始化失败.");
                cout << "易盛init socket初始化失败." << endl;
                return;
            }
            unsigned value = 1;
            setsockopt(_orderSocket, SOL_SOCKET, SO_REUSEADDR, &value, sizeof(value));

            // UDP auth
            memset(&_orderAddr, 0, sizeof(sockaddr_in));
            _orderAddr.sin_family = AF_INET;
            _orderAddr.sin_addr.s_addr = inet_addr(DSTAR_ORDER_ADDR.c_str());
            _orderAddr.sin_port = htons(DSTAR_ORDER_PORT);
            {
                unique_lock<mutex> lck(_syncQueryMutex);
                _udpReady = false;
                _head->DataLen = sizeof(DstarApiReqUdpAuthField);
                _head->ProtocolCode = CMD_API_Req_UdpAuth;
                DstarApiReqUdpAuthField *req = (DstarApiReqUdpAuthField *) _body;
                req->AccountIndex = _accountIndex; //登录应答信息中的用户索引
                req->UdpAuthCode = _authCode;   //登录应答信息中的认证码
                req->ReqIdMode = DSTAR_API_REQIDMODE_NOCHECK;   //0:不检测 1:增大 2:强制连续自增
                Send(); //UDP发送
                if(!_queryConditionVariable.wait_for(lck, chrono::seconds(30), [this]{return _udpReady;}))
                {
                    LOG4CPLUS_ERROR(_logger, "易盛UDP auth初始化失败.");
                    cout << "易盛UDP auth初始化失败." << endl;
                    throw InternalErrorCode::DSTAR_INIT_FAILURE;
                }
            }

            // 需要手动撤留单，防止omm无法正常启动造成撤单数统计异常
            // 撤留单
            deleteOutOfControlOrders();
            if (!_queryOrderVector.empty() || !_queryQuoteVector.empty())
            {
	            LOG4CPLUS_WARN(_logger, "有留单, order size:" << _queryOrderVector.size() << ", quote size:" << _queryQuoteVector.size());
	            cout << "dstar有留单, order:" << _queryOrderVector.size() << ", quote:" << _queryQuoteVector.size() << endl;
            }

		    InstrumentManager::getInstance().registerTradingPlatform(this);
		    LOG4CPLUS_WARN(_logger, "易盛V10服务启动成功.");
		    cout << "易盛V10服务启动成功." << endl;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "易盛V10交易API创建失败");
            cout << "易盛V10交易API创建失败" << endl;
            throw InternalErrorCode::DSTAR_INIT_FAILURE;
        }
    }
    // catch (const std::exception &e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR Start Exception: " << e.what());
    //     return;
    // }
    // catch (const char *e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR Start Exception: " << e);
    //     return;
    // }
    // catch (...)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR Start Exception: ...");
    //     return;
    // }
    return;
}

bool DstarService::canHandle(Instrument const& instrument_)
{
    if (instrument_.exchangeId == CZCE)
    {
        return true;
    }
    return false;
}

void DstarService::release()
{
    try
    {
        // 释放交易接口
        if (_pTraderAPI)
        {
            _activeDisconnect = true;
            FreeDstarTradeApi(_pTraderAPI);
            _pTraderAPI = NULL;
        }
        LOG4CPLUS_ERROR(_logger, "DSTAR服务已释放！");
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Release Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Release Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR Release Exception: ...");
    }
}

int DstarService::Send()
{
    int len = sizeof(DstarApiHead) + _head->DataLen;
    int ret = ::sendto(_orderSocket, _sendBuf, len, 0, (struct sockaddr*)&_orderAddr, sizeof(_orderAddr));
    if (len != ret)
    {
        return -1;
    }
    return 0;
}

void DstarService::pushMessage(GatewayCreateOrderRequest const& req_)
{
    if (rawSendOrder(req_) != Success) {
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API send fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void DstarService::pushMessage(GatewayCancelOrderRequest const& req_)
{
    if (rawDeleteOrder(req_) != Success) {
        GatewayCancelOrderResponse rsp;
        rsp.rejectReason = RejectReason::Error;
        rsp.internalId = req_.internalId;
        strcpy(rsp.errorMessage, "API cancel fail");
        OrderService::getInstance().pushMessage(rsp);
    }
}

void DstarService::pushMessage(GatewayCreateQuoteRequest const& req_)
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

void DstarService::pushMessage(GatewayCancelQuoteRequest const& req_)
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

int DstarService::getSeatIndex(const Instrument& instrument)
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

ReturnType DstarService::rawDeleteOrder(GatewayCancelOrderRequest const& req_) noexcept {
    auto& instrument = *req_.pInstrument;
    _head->ProtocolCode = CMD_API_Req_OrderDelete;
    _head->DataLen = sizeof(DstarApiReqOrderDeleteField);

    DstarApiReqOrderDeleteField *req = (DstarApiReqOrderDeleteField *) _body;
    req->AccountIndex = _accountIndex;
    req->ClientReqId = _cancelOrderClReqId;
    req->UdpAuthCode = _authCode;
    req->SeatIndex = getSeatIndex(instrument);
    req->Reference = req_.internalId + _orderIdGenerator;
    req->OrderId = req_.userFieldInt;

    if(Send() == 0)
    {
        _cancelOrderClReqId++;
        return Success;
    }
    else
    {
		LOG4CPLUS_ERROR(_logger, "失败rawDeleteOrderQuote: instrumentId=" << req_.pInstrument->instrumentId << ", userFieldInt=" << req_.userFieldInt
			<< ", internalId=" << req_.internalId
            << ", _orderIdGenerator=" << _orderIdGenerator);
        // STRCPY(order_.errorMessage, "udp send error");
        return SendingOrderFailure;
    }
}


ReturnType DstarService::rawSendOrder(GatewayCreateOrderRequest const& order_) noexcept {
    auto& instrument = *order_.pInstrument;
    _head->ProtocolCode = CMD_API_Req_OrderInsert;
    _head->DataLen = sizeof(DstarApiReqOrderInsertField);

    DstarApiReqOrderInsertField *req = (DstarApiReqOrderInsertField *) _body;
    switch(order_.longShort)
    {
        case LONG_:
            req->Direct = DSTAR_API_DIRECT_BUY;
            break;
        case SHORT_:
            req->Direct = DSTAR_API_DIRECT_SELL;
            break;
        default:
            // STRCPY(order_.errorMessage, "Unknown LongShort");
            return SendingOrderFailure;
    }
    switch(order_.openClose)
    {
        case OPEN:
            req->Offset = DSTAR_API_OFFSET_OPEN;
            break;
        case CLOSE:
            req->Offset = DSTAR_API_OFFSET_CLOSE;
            break;
        case FORCE_CLOSE:
            req->Offset = DSTAR_API_OFFSET_CLOSE;
            break;
        case CLOSE_TODAY:
            req->Offset = DSTAR_API_OFFSET_CLOSE;
            break;
        default:
            // strcpy(order_.errorMessage, "Unknown OpenClose");
            return SendingOrderFailure;
    }
    switch (order_.orderType)
    {
        case LIMIT:
            req->OrderType = DSTAR_API_ORDERTYPE_LIMIT;
            break;
        case ANY:
            LOG4CPLUS_ERROR(_logger, "向易盛请求的委托类型是市价单,不允许发出: " << order_);
            // STRCPY(order_.errorMessage, "向易盛请求的委托类型是市价单,不允许发出");
            return SendingOrderFailure;
            /*
            req->OrderType = DSTAR_API_ORDERTYPE_MARKET;
            break;
            */
        default:
            // strcpy(order_.errorMessage, "Unknown OrderType");
            return SendingOrderFailure;
    }
    switch (order_.matchCondition)
    {
        case GFD:
            req->ValidType = DSTAR_API_VALID_GFD;
            req->MinQty = 0;
            break;
        case FOK:
            req->ValidType = DSTAR_API_VALID_FOK;
            req->MinQty = order_.volume;
            break;
        case FAK:
            req->ValidType = DSTAR_API_VALID_IOC;
            req->MinQty = 0;
            break;
        default:
            // strcpy(order_.errorMessage, "Unknown MatchCondition");
            return SendingOrderFailure;
    }    
    
    req->Hedge = DSTAR_API_HEDGE_SPECULATE;
    req->Reference = order_.internalId + _orderIdGenerator;

	if (req->Reference % IDMULTIPLIER >= IDMAXINDEX)
	{
		ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
	}

    req->SeatIndex = getSeatIndex(instrument);
    req->AccountIndex = _accountIndex;
    req->UdpAuthCode = _authCode;
    req->ClientReqId = _newOrderClReqId;
    req->ContractIndex = instrument.exchangeInstrumentIndex;
    STRNCPY(req->ContractNo, instrument.instrumentId, sizeof(DstarApiContractNoType));
    req->OrderQty = order_.volume;
    req->OrderPrice = order_.price;
    if(Send() == 0)
    {
        _newOrderClReqId++;
        return Success;
    }
    else
    {
		LOG4CPLUS_ERROR(_logger, "失败rawSendOrder: instrumentId=" << instrument.instrumentId
			<< ", " << order_);
        // STRCPY(order_.errorMessage, "udp send error");
        return SendingOrderFailure;
    }
}

ReturnType DstarService::rawDeleteQuote(GatewayCancelQuoteRequest const& quote_) noexcept {
    auto& instrument = *quote_.pInstrument;
    _head->ProtocolCode = CMD_API_Req_OrderDelete;
    _head->DataLen = sizeof(DstarApiReqOrderDeleteField);
    DstarApiReqOrderDeleteField *req = (DstarApiReqOrderDeleteField *) _body;

    req->AccountIndex = _accountIndex;
    req->UdpAuthCode = _authCode;
    req->ClientReqId = _cancelQuoteclReqId;
    req->Reference = quote_.internalId + _orderIdGenerator;
    req->SeatIndex = getSeatIndex(instrument);
    req->OrderId = quote_.userFieldInt;
    if(Send() == 0)
    {
        _cancelQuoteclReqId++;
        return Success;
    }
    else
    {
		LOG4CPLUS_ERROR(_logger, "失败rawDeleteOrderQuote: instrumentId=" << quote_.pInstrument->instrumentId << ", userFieldInt=" << quote_.userFieldInt<< ", quote:" << quote_);
        // STRCPY(quote_.errorMessage, "udp send error");
        return SendingOrderFailure;
    }
}


ReturnType DstarService::rawSendQuote(GatewayCreateQuoteRequest const& quote_) noexcept {
    auto& instrument = *quote_.pInstrument;
    _head->ProtocolCode = CMD_API_Req_OfferInsert;
    _head->DataLen = sizeof(DstarApiReqOfferInsertField);

    DstarApiReqOfferInsertField *req = (DstarApiReqOfferInsertField *) _body;
    switch(quote_.bidSide.openClose)
    {
        case OPEN:
            req->BuyOffset = DSTAR_API_OFFSET_OPEN;
            break;
        case CLOSE:
            req->BuyOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        case FORCE_CLOSE:
            req->BuyOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        case CLOSE_TODAY:
            req->BuyOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        default:
            // STRCPY(quote_.errorMessage, "Unknown Bid OpenClose");
            return SendingOrderFailure;
    }
    switch(quote_.askSide.openClose)
    {
        case OPEN:
            req->SellOffset = DSTAR_API_OFFSET_OPEN;
            break;
        case CLOSE:
            req->SellOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        case FORCE_CLOSE:
            req->SellOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        case CLOSE_TODAY:
            req->SellOffset = DSTAR_API_OFFSET_CLOSE;
            break;
        default:
            // STRCPY(quote_.errorMessage, "Unknown Ask OpenClose");
            return SendingOrderFailure;
    }  
    req->Reference = quote_.internalId + _orderIdGenerator;
	if (req->Reference % IDMULTIPLIER >= IDMAXINDEX)
	{
		ClientService::getInstance().Mayday(ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED);
	}

    req->SeatIndex = getSeatIndex(instrument);
    req->AccountIndex = _accountIndex;
    req->UdpAuthCode = _authCode;
    req->ClientReqId = _newQuoteclReqId;
    req->ContractIndex = instrument.exchangeInstrumentIndex;
    STRNCPY(req->ContractNo, instrument.instrumentId, sizeof(DstarApiContractNoType));
    // quoteRequestId 
    STRNCPY(req->EnquiryNo, quote_.rfqId, sizeof(DstarApiSystemNoType));
    if(quote_.bidSide.volume != quote_.askSide.volume)
    {
        // strcpy(quote_.errorMessage, "BidVolume must equal to AskVolume");
        return SendingOrderFailure;
    }
    else
    {
        req->OrderQty = quote_.bidSide.volume;
    }
    req->BuyPrice = quote_.bidSide.price;
    req->SellPrice = quote_.askSide.price;
    if(Send() == 0)
    {
        _newQuoteclReqId++;
        return Success;
    }
    else
    {
		LOG4CPLUS_ERROR(_logger, "失败rawSendQuote: instrumentId=" << instrument.instrumentId
            << ", quote=" << quote_);
        // STRCPY(quote_.errorMessage, "udp send error");
        return SendingOrderFailure;
    }
}

PlatformId DstarService::getPlatformId()
{
    return ESUNNY;
}

std::vector<Instrument> DstarService::queryInstruments()
{
    std::vector<Instrument> result;
    try
    {
        if (!_apiReady)
        {
            LOG4CPLUS_ERROR(_logger, "下载合约失败,API未初始化");
            throw InternalErrorCode::DSTAR_INIT_FAILURE;
        }
        int count = 0;
        for(auto& instrument: _queryInstrumentsVector)
        {
            auto it = _queryPositionsMap.find(instrument.instrumentId);
            if (it != _queryPositionsMap.end())
            {
                instrument.totalLongPosition = it->second.longPosition;
                //instrument.totalLongPosition = it->second.longPosition - it->second.longExerciseFrozen;
                instrument.totalShortPosition = it->second.shortPosition;
                //instrument.totalShortPosition = it->second.shortPosition - it->second.shortExerciseFrozen;
                instrument.todayLongPosition = it->second.todayLongPosition;
                //instrument.todayLongPosition = it->second.todayLongPosition - it->second.longExerciseFrozen;
                instrument.todayShortPosition = it->second.todayShortPosition;
                //instrument.todayShortPosition = it->second.todayShortPosition - it->second.shortExerciseFrozen;
                instrument.presettlePrice = it->second.preSettlePrice;
            }
            else
            {
                instrument.totalLongPosition = 0;
                instrument.totalShortPosition = 0;
                instrument.todayLongPosition = 0;
                instrument.todayShortPosition = 0;
            }
            LOG4CPLUS_WARN(_logger, "易盛dstar查询获得合约(" << ++count << "/" << _queryInstrumentsVector.size() << ")[" << toString(instrument) << "]");
            result.push_back(instrument);
        }
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger,  "下载DSTAR合约时出错.");
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
        throw InternalErrorCode::DSTAR_INIT_FAILURE;
        result.clear();
    }

    return result;
}

///客户端与接口通信连接断开
void DstarService::OnFrontDisconnected()
{
	if (!_activeDisconnect)
    {
        LOG4CPLUS_ERROR(_logger,  "DSTAR Front Disconnected.");
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }
}

///错误应答
void DstarService::OnRspError(DstarApiErrorCodeType nErrorCode)
{
    LOG4CPLUS_ERROR(_logger,  "OnRspError, nErrorCode=" << nErrorCode
            << ", error_message:" << getInnerErrorMessage(nErrorCode).c_str());
}

void DstarService::OnRspUserLogin(const DstarApiRspLoginField *pRspUserLogin)
{
    try
    {
        if (pRspUserLogin->ErrorCode != 0)
        {
            LOG4CPLUS_ERROR(_logger, "交易登录错误" 
                    << LEVEL_2_DELIMINATOR  << "ErrorCode=" << LEVEL_3_DELIMINATOR << pRspUserLogin->ErrorCode
                    << LEVEL_2_DELIMINATOR << ", ErrorReason:" << getInnerErrorMessage(pRspUserLogin->ErrorCode).c_str());
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "交易登录成功[" 
                    << LEVEL_2_DELIMINATOR << "AccountIndex" << LEVEL_3_DELIMINATOR << pRspUserLogin->AccountIndex 
                    << LEVEL_2_DELIMINATOR << "AccountNo" << LEVEL_3_DELIMINATOR << pRspUserLogin->AccountNo
                    << LEVEL_2_DELIMINATOR << "TradeDate" << LEVEL_3_DELIMINATOR << pRspUserLogin->TradeDate
                    << LEVEL_2_DELIMINATOR << "UdpAuthCode" << LEVEL_3_DELIMINATOR << pRspUserLogin->UdpAuthCode
                    << LEVEL_2_DELIMINATOR << "StartTime" << LEVEL_3_DELIMINATOR << pRspUserLogin->StartTime
                    << LEVEL_2_DELIMINATOR << "StartMode" << LEVEL_3_DELIMINATOR << pRspUserLogin->StartMode
                    << "]");
            _accountIndex = pRspUserLogin->AccountIndex;
            _authCode = pRspUserLogin->UdpAuthCode;
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "OnRspSubmitInfo OnRspUserLogin Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "OnRspSubmitInfo OnRspUserLogin Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "OnRspSubmitInfo OnRspUserLogin Exception: ...");
    }
}
    
///提交信息响应
void DstarService::OnRspSubmitInfo(const DstarApiRspSubmitInfoField *pRspSubmitInfo)
{
    try
    {
        if(pRspSubmitInfo->ErrorCode != 0)
        {
            LOG4CPLUS_ERROR(_logger, "提交信息错误" 
                    << LEVEL_2_DELIMINATOR  << "ErrorCode" << LEVEL_3_DELIMINATOR << pRspSubmitInfo->ErrorCode
                    << LEVEL_2_DELIMINATOR << ", ErrorReason:" << getInnerErrorMessage(pRspSubmitInfo->ErrorCode).c_str());
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "提交信息成功[" 
                    << LEVEL_2_DELIMINATOR << "AccountNo" << LEVEL_3_DELIMINATOR << pRspSubmitInfo->AccountNo 
                    << "]");
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSubmitInfo Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSubmitInfo Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSubmitInfo Exception: ...");
    }
}

///合约信息响应
void DstarService::OnRspContract(const DstarApiContractField *pContract)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "合约信息响应[" 
                << LEVEL_2_DELIMINATOR << "ContractNo" << LEVEL_3_DELIMINATOR << pContract->ContractNo 
                << LEVEL_2_DELIMINATOR << "CommodityType" << LEVEL_3_DELIMINATOR << pContract->CommodityType 
                << LEVEL_2_DELIMINATOR << "ContractIndex" << LEVEL_3_DELIMINATOR << pContract->ContractIndex 
                << LEVEL_2_DELIMINATOR << "ContractSize" << LEVEL_3_DELIMINATOR << pContract->ContractSize 
                << LEVEL_2_DELIMINATOR << "ContractTickSize" << LEVEL_3_DELIMINATOR << pContract->ContractTickSize 
                << "]");
        Instrument instrument;
        instrument.platformId = ESUNNY;
        //合约名称
        STRCPY(instrument.instrumentName, pContract->ContractNo);
        // 合约代码
        STRCPY(instrument.instrumentId, pContract->ContractNo);       

        //最小Tick
        instrument.minimumTick = pContract->ContractTickSize;
        instrument.instrumentMultiplier = pContract->ContractSize;

        string initIns = string(pContract->ContractNo);

        if(pContract->CommodityType == DSTAR_API_COMMTYPE_FUTURES)
        {
            smatch m;
            std::regex _underlyingAssetRegex{"([a-zA-Z]*)([0-9]*)"};
            regex_search(initIns, m, _underlyingAssetRegex);

            STRCPY(instrument.underlyingId, m[1].str().c_str());
            instrument.instrumentType = InstrumentType::Futures;
            instrument.isCall = NOT_APPLICABLE;
            instrument.strike = 0;
        }
        else if(pContract->CommodityType == DSTAR_API_COMMTYPE_OPTION)
        {
            smatch m;
            std::regex _underlyingAssetRegex{"([a-zA-Z]*)([0-9]*)([CcPp])([0-9]*)"};
            regex_search(initIns, m, _underlyingAssetRegex);

            string finalInsName = m[1].str() + m[2].str();
            STRCPY(instrument.underlyingId, m[1].str().c_str());

            // option info
            instrument.instrumentType = InstrumentType::Options;
            instrument.isCall = m[3].str().c_str()[0] == 'C'? CALL:PUT;
            instrument.strike = stod(m[4].str().c_str());
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "not future or option, discard");
            return;
        }

        if (pContract->ExpDate[0] != '\0')
        {
            instrument.expDate = intDateToExpiryDate(getDateFromInfo(pContract->ExpDate));
        }

        //交易所
        instrument.exchangeId = getExchangeId(pContract->ExchangeId);

        auto it = _contractIndexMap.find(pContract->ContractNo);
        if(it == _contractIndexMap.end())
        {
            _contractIndexMap.emplace(pContract->ContractNo, pContract->ContractIndex);
            instrument.exchangeInstrumentIndex = pContract->ContractIndex;
            _queryInstrumentsVector.push_back(instrument);
        }

    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspContract Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspContract Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspContract Exception: ...");
    }
}

ExchangeId DstarService::getExchangeId(const DstarApiExchangeType& exchangeId)
{   //交易所
    switch (exchangeId)
    {
        case DSTAR_API_EXCHANGE_ZCE:
            return CZCE;
        case DSTAR_API_EXCHANGE_SHFE:
            return SHFE;
        case DSTAR_API_EXCHANGE_INE:
            return INE;
        case DSTAR_API_EXCHANGE_CFFEX:
            return CFFEX;
        case DSTAR_API_EXCHANGE_DCE:
            return DCE;
        default:
            break;
    }
    return UNKNOWN_EXCHANGE;
}

///市场状态通知
void DstarService::OnRtnTrdExchangeState(const DstarApiTrdExchangeStateField *pTrdExchangeState)
{
	OnRtnInstrumentStatus(*pTrdExchangeState);
}

///市场状态信息响应
void DstarService::OnRspTrdExchangeState(const DstarApiTrdExchangeStateField *pTrdExchangeState)
{
	OnRtnInstrumentStatus(*pTrdExchangeState);
}

InstrumentTradingStatus DstarService::getTradingStatus(char market_, char status_)
{
	try
	{
		if (market_ == DSTAR_API_EXCHANGE_ZCE ||
            market_ == DSTAR_API_EXCHANGE_SHFE ||
            market_ == DSTAR_API_EXCHANGE_INE ||
            market_ == DSTAR_API_EXCHANGE_CFFEX ||
            market_ == DSTAR_API_EXCHANGE_DCE) // esunny v10
		{
			switch (status_)
			{
                case DSTAR_API_TRADE_STATE_CLOSE: // 闭市
                case DSTAR_API_TRADE_STATE_DEALLAST: // 闭市处理时间
                    return InstrumentTradingStatus::Close;
                case DSTAR_API_TRADE_STATE_BID: // 集合竞价
                    return InstrumentTradingStatus::Auction;
                case DSTAR_API_TRADE_STATE_MATCH: // 集合竞价撮合
                    return InstrumentTradingStatus::MidBreak;
                case DSTAR_API_TRADE_STATE_CONTINUOUS: // 连续交易
                    return InstrumentTradingStatus::Trading;
                case DSTAR_API_TRADE_STATE_PAUSED: // 交易暂停
                    return InstrumentTradingStatus::MidBreak;
                case DSTAR_API_TRADE_STATE_INITIALIZE:  // 正初始化
                case DSTAR_API_TRADE_STATE_READY:   // 准备就绪
                    return InstrumentTradingStatus::PreStart;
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

void DstarService::OnRtnInstrumentStatus(const DstarApiTrdExchangeStateField& pInstrumentStatus)
{
	try
	{
		LOG4CPLUS_WARN(_logger, "InstrumentStatus[InstrumentID=" << pInstrumentStatus.CommodityNo <<
                "|Status=" << pInstrumentStatus.TradingState <<
                "|ExchangeTime=" << pInstrumentStatus.ExchangeTime <<
                "|ExchangeId=" << pInstrumentStatus.ExchangeId <<
                "]");
	    auto exchangeId = getExchangeId(pInstrumentStatus.ExchangeId);

		if (!TradingTimeManager::getInstance().setExchangeTimeOffset(exchangeId, pInstrumentStatus.ExchangeTime, "%Y-%m-%d %H:%M:%S"))
		{
			LOG4CPLUS_ERROR(_logger, "exchange:" << exchangeId << ". time synchronization failed...");
		}

        InstrumentTradingStatus status = getTradingStatus(pInstrumentStatus.ExchangeId, pInstrumentStatus.TradingState);
		MarketDataService::getInstance().setTradingStatus("", getExchangeId(pInstrumentStatus.ExchangeId), status);
		if (InstrumentManager::getInstance().isReady())
		{
			Instrument* instruments = InstrumentManager::getInstance().getInstruments();
			int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
			for (int i = 0; i < instrumentsSize; ++i)
			{
				Instrument& instrument = instruments[i];
				if (exchangeId == instrument.exchangeId)
				{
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

///席位信息响应
void DstarService::OnRspSeat(const DstarApiSeatField* pSeat)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "席位信息响应[" 
                << LEVEL_2_DELIMINATOR << "SeatIndex" << LEVEL_3_DELIMINATOR << pSeat->SeatIndex 
                << LEVEL_2_DELIMINATOR << "SeatNo" << LEVEL_3_DELIMINATOR << pSeat->SeatNo 
                << LEVEL_2_DELIMINATOR << "Exchange" << LEVEL_3_DELIMINATOR << pSeat->Exchange
                << LEVEL_2_DELIMINATOR << "SeatState" << LEVEL_3_DELIMINATOR << pSeat->SeatState
                << "]");
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSeat Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSeat Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspSeat Exception: ...");
    }
}
    
///资金快照响应
void DstarService::OnRspFund(const DstarApiFundField *pFund)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "资金快照响应["
                << LEVEL_2_DELIMINATOR << "PreEquity" << LEVEL_3_DELIMINATOR << pFund->PreEquity
                << LEVEL_2_DELIMINATOR << "Equity" << LEVEL_3_DELIMINATOR << pFund->Equity
                << LEVEL_2_DELIMINATOR << "Avail" << LEVEL_3_DELIMINATOR << pFund->Avail
                << LEVEL_2_DELIMINATOR << "FrozenMargin" << LEVEL_3_DELIMINATOR << pFund->FrozenMargin
                << LEVEL_2_DELIMINATOR << "Premium" << LEVEL_3_DELIMINATOR << pFund->Premium
                << LEVEL_2_DELIMINATOR << "Margin" << LEVEL_3_DELIMINATOR << pFund->Margin
                << LEVEL_2_DELIMINATOR << "Fee" << LEVEL_3_DELIMINATOR << pFund->Fee
                << LEVEL_2_DELIMINATOR << "CashIn" << LEVEL_3_DELIMINATOR << pFund->CashIn
                << LEVEL_2_DELIMINATOR << "CashOut" << LEVEL_3_DELIMINATOR << pFund->CashOut
                << LEVEL_2_DELIMINATOR << "CloseProfit" << LEVEL_3_DELIMINATOR << pFund->CloseProfit
                << LEVEL_2_DELIMINATOR << "PositionProfit" << LEVEL_3_DELIMINATOR << pFund->PositionProfit
                << "]");
        // 交易所保证金
        _accountField.exchangeMargin = pFund->Margin;
        // 手续费
        _accountField.commission = pFund->Fee;
        // 可用资金
        _accountField.available = pFund->Avail;
        // 平仓盈亏
        _accountField.closeProfit = pFund->CloseProfit;
        // 持仓盈亏
        _accountField.positionProfit = pFund->PositionProfit;
        _accountField.frozenMargin = pFund->FrozenMargin;
        _accountField.updateTime = getNowTimeNs();
        _accountField.exchangeId = ExchangeId::CZCE;
        _accountField.preEquity = pFund->PreEquity + pFund->CashIn - pFund->CashOut;
        InstrumentManager::getInstance().setAccountAsset(_accountField);
        RiskService::getInstance().setCalcFloatingPnL(true);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspFund Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspFund Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspFund Exception: ...");
    }
}

///昨持仓快照响应
void DstarService::OnRspPrePosition(const DstarApiPrePositionField *pPrePosition)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "昨持仓快照响应[" 
                << LEVEL_2_DELIMINATOR << "ContractNo" << LEVEL_3_DELIMINATOR << pPrePosition->ContractNo 
                << LEVEL_2_DELIMINATOR << "昨买持仓量" << LEVEL_3_DELIMINATOR << pPrePosition->PreBuyQty
                << LEVEL_2_DELIMINATOR << "昨买持仓均价" << LEVEL_3_DELIMINATOR << pPrePosition->PreBuyAvgPrice
                << LEVEL_2_DELIMINATOR << "昨卖持仓量" << LEVEL_3_DELIMINATOR << pPrePosition->PreSellQty
                << LEVEL_2_DELIMINATOR << "昨卖持仓均价" << LEVEL_3_DELIMINATOR << pPrePosition->PreSellAvgPrice
                << "]");
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPrePosition Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPrePosition Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPrePosition Exception: ...");
    }
}
    
///实时持仓快照响应
void DstarService::OnRspPosition(const DstarApiPositionField *pPosition)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "实时持仓快照响应[" 
                << LEVEL_2_DELIMINATOR << "ContractNo" << LEVEL_3_DELIMINATOR << pPosition->ContractNo 
                << LEVEL_2_DELIMINATOR << "PreBuyQty" << LEVEL_3_DELIMINATOR << pPosition->PreBuyQty 
                << LEVEL_2_DELIMINATOR << "TodayBuyQty" << LEVEL_3_DELIMINATOR << pPosition->TodayBuyQty 
                << LEVEL_2_DELIMINATOR << "PreSellQty" << LEVEL_3_DELIMINATOR << pPosition->PreSellQty 
                << LEVEL_2_DELIMINATOR << "TodaySellQty" << LEVEL_3_DELIMINATOR << pPosition->TodaySellQty                                                                 
                << "]");
        auto& pos = _queryPositionsMap[pPosition->ContractNo];
        pos.instrumentId = pPosition->ContractNo;  
        pos.longPosition = pPosition->PreBuyQty + pPosition->TodayBuyQty; 
        pos.todayLongPosition = pPosition->TodayBuyQty;   
        pos.shortPosition = pPosition->PreSellQty + pPosition->TodaySellQty; 
        pos.todayShortPosition = pPosition->TodaySellQty;                
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPosition Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPosition Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspPosition Exception: ...");
    }
}

///委托响应
void DstarService::OnRspOrder(const DstarApiOrderField *pOrder)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "委托响应[" 
                << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pOrder->Reference 
                << "]");

        switch (pOrder->OrderState)
        {
            // TODO
            //case DSTAR_API_STATUS_RECEIVE:
            case DSTAR_API_STATUS_ACCEPT:
            case DSTAR_API_STATUS_QUEUE:   
            case DSTAR_API_STATUS_APPLY:
            case DSTAR_API_STATUS_SUSPENDED:
            case DSTAR_API_STATUS_TRIGGERED:
            case DSTAR_API_STATUS_PARTFILL:          
            //case DSTAR_API_STATUS_DELETESUCCESS:  
            //case DSTAR_API_STATUS_DELETEFAIL:
                _queryOrderVector.push_back(*pOrder);
                break;                             
            default:
                break;
        }                
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOrder Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOrder Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOrder Exception: ...");
    }   
}
    
///报价响应
void DstarService::OnRspOffer(const DstarApiOfferField *pOffer)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "报价响应[" 
                << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pOffer->Reference 
                << "]");
        switch (pOffer->OrderState)
        {
            //case DSTAR_API_STATUS_RECEIVE:
            case DSTAR_API_STATUS_ACCEPT:
            case DSTAR_API_STATUS_QUEUE:
            case DSTAR_API_STATUS_APPLY:
            case DSTAR_API_STATUS_SUSPENDED:
            case DSTAR_API_STATUS_TRIGGERED:
            case DSTAR_API_STATUS_PARTFILL:
            //case DSTAR_API_STATUS_DELETESUCCESS:
            //case DSTAR_API_STATUS_DELETEFAIL:
                _queryQuoteVector.push_back(*pOffer);
                break;
            default:
                break;
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOffer Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOffer Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspOffer Exception: ...");
    }
}

///成交响应
void DstarService::OnRspMatch(const DstarApiMatchField *pMatch)
{
    try
    {
        OMM_LOG_INFO(_logger, "成交响应["
                << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pMatch->Reference
                << "]");
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspMatch Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspMatch Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspMatch Exception: ...");
    }
}

///出入金响应
void DstarService::OnRspCashInOut(const DstarApiCashInOutField *pCashInOut)
{

}

///API准备就绪,用户只有收到此就绪通知时才能进行后续的操作
///@param nSerialId 数据快照对应的流号,如果依据快照数据计算,使用该流号之后的数据
void DstarService::OnApiReady(const DstarApiSerialIdType nSerialId)
{
    try
    {
        LOG4CPLUS_WARN(_logger, "OnApiReady, nSerialId："<<nSerialId);
        unique_lock<mutex> lck(_syncQueryMutex);
        _apiReady = true;
        _lastSerialId = nSerialId;
        _queryConditionVariable.notify_all();
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnApiReady Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnApiReady Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnApiReady Exception: ...");
    }
}

///UDP认证请求响应,错误码为0说明认证成功。
void DstarService::OnRspUdpAuth(const DstarApiRspUdpAuthField *pRspUdpAuth)
{
    try
    {
        if (pRspUdpAuth->ErrorCode != 0)
        {
            LOG4CPLUS_WARN(_logger, "UDP认证错误,ErrorCode:"<<pRspUdpAuth->ErrorCode
                    << LEVEL_2_DELIMINATOR << ", ErrorReason:" << getInnerErrorMessage(pRspUdpAuth->ErrorCode).c_str());
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "UDP认证成功");
            unique_lock<mutex> lck(_syncQueryMutex);
            _udpReady = true;
            _queryConditionVariable.notify_all();
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspUdpAuth Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspUdpAuth Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "DSTAR OnRspUdpAuth Exception: ...");
    }
}

///报单应答
void DstarService::OnRspOrderInsert(const DstarApiRspOrderInsertField *pOrderInsert)
{
    OMM_LOG_INFO(_logger, "OnRspOrderInsert, Refference: " << pOrderInsert->Reference
            << " ErrCode: " << pOrderInsert->ErrCode
            << " ErrMsg: " << getInnerErrorMessage(pOrderInsert->ErrCode)
            << " ClientReqId: " << pOrderInsert->ClientReqId);

    // 消除留单回报和撤留单回报 
    /*
    // TODO if order回报有乱序; then error
    if(_lastNewOrderClReqId < pOrderInsert->ClientReqId - 1)
    {
        LOG4CPLUS_WARN(_logger, "ClientReqId not continue, ClientReqId=" << pOrderInsert->ClientReqId
                << ", _lastNewOrderClReqId=" << _lastNewOrderClReqId);
        return OrderFeed();
    }
    */
    if (pOrderInsert->Reference / IDMULTIPLIER != _orderIdGeneratorStarter)
    {
        LOG4CPLUS_ERROR(_logger, "收到的委托回报不是本次运行期间的"
            << LEVEL_2_DELIMINATOR << "本次标识符" << LEVEL_3_DELIMINATOR << _orderIdGeneratorStarter
            << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pOrderInsert->Reference);
        return;
    }

    _lastNewOrderClReqId = pOrderInsert->ClientReqId;
    if (pOrderInsert->ErrCode == DSTAR_API_ERR_SUCCESS)
    {
        // 记录柜台应答时间
        GatewayCreateOrderResponse rsp;
        rsp.rejectReason = RejectReason::CounterSuccess;
        rsp.internalId = pOrderInsert->Reference - _orderIdGenerator;
        OrderService::getInstance().pushMessage(rsp);
    }
    else
    {
        OrderFeed orderResponse;
        orderResponse.internalId = pOrderInsert->Reference - _orderIdGenerator;
        // orderResponse.volumeTraded = 0;
        orderResponse.orderStatus = INSERT_FAILED;
        STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrderInsert->ErrCode).c_str());
        OrderService::getInstance().pushMessage(orderResponse);
    }
    return;
}

///报价应答
void DstarService::OnRspOfferInsert(const DstarApiRspOfferInsertField *pOfferInsert)
{
    OMM_LOG_INFO(_logger, "OnRspOfferInsert, Refference: " << pOfferInsert->Reference
            << " internalId:" << pOfferInsert->Reference - _orderIdGenerator
            << " ErrCode: " << pOfferInsert->ErrCode
            << " ErrMsg: " << getInnerErrorMessage(pOfferInsert->ErrCode)
            << " ClientReqId: "
            << pOfferInsert->ClientReqId);
    /*
    if(_lastNewQuoteclReqId < pOfferInsert->ClientReqId - 1)
    {
        LOG4CPLUS_WARN(_logger, "ClientReqId 不连续！");
        for(DstarApiClientReqId k = _lastNewQuoteclReqId; k < pOfferInsert->ClientReqId; k++)
        _lostClReqIdQueue.enqueue(k);        
    }
    */
    if (pOfferInsert->Reference / IDMULTIPLIER != _orderIdGeneratorStarter)
    {
        LOG4CPLUS_ERROR(_logger, "收到的委托回报不是本次运行期间的"
            << LEVEL_2_DELIMINATOR << "本次标识符" << LEVEL_3_DELIMINATOR << _orderIdGeneratorStarter
            << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pOfferInsert->Reference);
        return;
    }

    _lastNewQuoteclReqId = pOfferInsert->ClientReqId;
    if (pOfferInsert->ErrCode == DSTAR_API_ERR_SUCCESS)
    {
        // 记录柜台应答时间
        GatewayCreateQuoteResponse rsp;
        rsp.internalId = pOfferInsert->Reference - _orderIdGenerator;
        rsp.rejectReason = RejectReason::CounterSuccess;
        OrderService::getInstance().pushMessage(rsp);
    }
    else
    {
        QuoteFeed quoteResponse;
        quoteResponse.internalId = pOfferInsert->Reference - _orderIdGenerator;
        // quoteResponse.quoteStatus = INSERT_FAILED;
        quoteResponse.bidSide.orderStatus = INSERT_FAILED;
        quoteResponse.askSide.orderStatus = INSERT_FAILED;
        STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOfferInsert->ErrCode).c_str());
        OrderService::getInstance().pushMessage(quoteResponse);
    }
    return;
}

///撤单应答
void DstarService::OnRspOrderDelete(const DstarApiRspOrderDeleteField *pOrderDelete)
{
    if (pOrderDelete->Reference / IDMULTIPLIER != _orderIdGeneratorStarter)
    {
        LOG4CPLUS_ERROR(_logger, "收到的委托回报不是本次运行期间的"
            << LEVEL_2_DELIMINATOR << "本次标识符" << LEVEL_3_DELIMINATOR << _orderIdGeneratorStarter
            << LEVEL_2_DELIMINATOR << "Reference" << LEVEL_3_DELIMINATOR << pOrderDelete->Reference);
        return;
    }

    if (pOrderDelete->ClientReqId < _newQuoteclReqId - 1)
    {   // process return of delete order action
        OMM_LOG_INFO(_logger, "OnRspOrderDelete, Refference: " << pOrderDelete->Reference
                << " ErrCode: " << pOrderDelete->ErrCode
                << " ErrMsg: " << getInnerErrorMessage(pOrderDelete->ErrCode)
                << " ClientReqId: " << pOrderDelete->ClientReqId);
        /*
        if (_lastCancelOrderClReqId < pOrderDelete->ClientReqId - 1)
        {
            LOG4CPLUS_WARN(_logger, "ClientReqId 不连续！");
            for (DstarApiClientReqId k = _lastCancelOrderClReqId; k < pOrderDelete->ClientReqId; k++)
            _lostClReqIdQueue.enqueue(k);
        }
        */
        _lastCancelOrderClReqId = pOrderDelete->ClientReqId;
        if (pOrderDelete->ErrCode != DSTAR_API_ERR_SUCCESS)
        {
            OrderFeed orderResponse;
            orderResponse.internalId = pOrderDelete->Reference - _orderIdGenerator;
            orderResponse.orderStatus = DELETE_FAILED;
            STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrderDelete->ErrCode).c_str());
            OrderService::getInstance().pushMessage(orderResponse);
        }
        else
        {
            // 记录柜台应答时间
            GatewayCancelOrderResponse rsp;
            rsp.rejectReason = RejectReason::CounterSuccess;
            rsp.internalId = pOrderDelete->Reference - _orderIdGenerator;
            OrderService::getInstance().pushMessage(rsp);
        }
    }
    else
    {   // process return of delete quote action
        OMM_LOG_INFO(_logger, "OnRspQuoteDelete, Refference: " << pOrderDelete->Reference
                << " ErrCode: " << pOrderDelete->ErrCode
                << " ErrMsg: " << getInnerErrorMessage(pOrderDelete->ErrCode)
                << " ClientReqId: " << pOrderDelete->ClientReqId);
        /*
        if(_lastCancelQuoteclReqId < pOrderDelete->ClientReqId - 1)
        {
            LOG4CPLUS_WARN(_logger, "ClientReqId 不连续！");
            for(DstarApiClientReqId k = _lastCancelQuoteclReqId; k < pOrderDelete->ClientReqId; k++)
            _lostClReqIdQueue.enqueue(k);
        }
        */
        _lastCancelQuoteclReqId = pOrderDelete->ClientReqId;
        if (pOrderDelete->ErrCode != DSTAR_API_ERR_SUCCESS)
        {
            QuoteFeed quoteResponse;
            quoteResponse.internalId = pOrderDelete->Reference - _orderIdGenerator;
            // quoteResponse.quoteStatus = DELETE_FAILED;
            quoteResponse.bidSide.orderStatus = DELETE_FAILED;
            quoteResponse.askSide.orderStatus = DELETE_FAILED;
            STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOrderDelete->ErrCode).c_str());
            OrderService::getInstance().pushMessage(quoteResponse);
        }
        else
        {
            // 记录柜台应答时间
            GatewayCancelQuoteResponse rsp;
            rsp.rejectReason = RejectReason::CounterSuccess;
            rsp.internalId = pOrderDelete->Reference - _orderIdGenerator;
            OrderService::getInstance().pushMessage(rsp);
        }
    }
}
    
///最新请求号应答
void DstarService::OnRspLastReqId(const DstaApiRspLastReqIdField *pLastReqId)
{
    // try
    // {
    //     OMM_LOG_INFO(_logger, "OnRspLastReqId: "<<pLastReqId->LastClientReqId);
    //     unique_lock<mutex> lck(_syncQueryMutex);
    //     _clientReqId = pLastReqId->LastClientReqId + 1;
    //     _queryFinishFlag = true;
    //     _queryConditionVariable.notify_all();
    // }
    // catch (const std::exception &e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR OnRspLastReqId Exception: " << e.what());
    // }
    // catch (const char *e)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR OnRspLastReqId Exception: " << e);
    // }
    // catch (...)
    // {
    //     LOG4CPLUS_ERROR(_logger, "DSTAR OnRspLastReqId Exception: ...");
    // }
}

///委托通知 (撤单失败时返回委托通知,委托状态不变,包含撤单失败的错误码)
void DstarService::OnRtnOrder(const DstarApiOrderField *pOrder)
{
    try
    {
        OMM_LOG_INFO(_logger, "OnRtnOrder Reference: " << pOrder->Reference << " orderstate: " << pOrder->OrderState << " OrderId: " << pOrder->OrderId
                << " ErrCode: " << pOrder->ErrCode
                << " ErrMsg: " << getInnerErrorMessage(pOrder->ErrCode)
                << " SeatIndex: " << pOrder->SeatIndex
                << " UpSeatNo: " << pOrder->UpSeatNo
                << " Margin: " << pOrder->Margin
                << " Fee: " << pOrder->Fee
                << " FrozenMargin: " << pOrder->FrozenMargin
                << " MatchQty: " << pOrder->MatchQty);
        OrderFeed orderResponse;
        orderResponse.internalId = pOrder->Reference - _orderIdGenerator;
        //orderResponse.openClose = pOrder->Offset == DSTAR_API_OFFSET_OPEN ? OPEN:CLOSE;
        orderResponse.longShort = pOrder->Direct == DSTAR_API_DIRECT_BUY ? LONG_:SHORT_;
        //orderResponse.volumeOriginalTotal = pOrder->OrderQty;
        orderResponse.volumeTraded = pOrder->MatchQty;
        orderResponse.userFieldInt = pOrder->OrderId;

        switch (pOrder->OrderState)
        {
            //case DSTAR_API_STATUS_RECEIVE:
            case DSTAR_API_STATUS_ACCEPT:
                if (DSTAR_API_ERR_SUCCESS != pOrder->ErrCode)
                {   // (撤单失败时返回委托通知,委托状态不变,包含撤单失败的错误码)
                    orderResponse.orderStatus = DELETE_FAILED;
                    orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                    STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrder->ErrCode).c_str());
                    break;
                }
                return;
            case DSTAR_API_STATUS_QUEUE:
                switch (pOrder->ErrCode)
                {
                    case DSTAR_API_ERR_SUCCESS:
                        orderResponse.orderStatus = EXCHANGE_ORDER;
                        orderResponse.volumeTotal = pOrder->OrderQty;
                        break;
                    default:
                        // (撤单失败时返回委托通知,委托状态不变,包含撤单失败的错误码)
                        orderResponse.orderStatus = DELETE_FAILED;
                        orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                        STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrder->ErrCode).c_str());
                        break;
                }
                break;
            case DSTAR_API_STATUS_PARTFILL:
                switch (pOrder->ErrCode)
                {
                    case DSTAR_API_ERR_SUCCESS:
                        orderResponse.orderStatus = EXCHANGE_ORDER;
                        orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                        break;
                    default:
                        // (撤单失败时返回委托通知,委托状态不变,包含撤单失败的错误码)
                        orderResponse.orderStatus = DELETE_FAILED;
                        orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                        STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrder->ErrCode).c_str());
                        break;
                }
                break;
            case DSTAR_API_STATUS_FILL:
                orderResponse.orderStatus = FILLED;
                orderResponse.volumeTotal = 0;
                break;
            case DSTAR_API_STATUS_FAIL:    
                orderResponse.orderStatus = INSERT_FAILED;
                orderResponse.volumeTotal = 0;
                STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrder->ErrCode).c_str());
                break;
                /*
            case DSTAR_API_STATUS_DELETESUCCESS:    
                return;
                */
                /*
                orderResponse.orderStatus = PENDING_DELETE;
                orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                break;  
                */
            case DSTAR_API_STATUS_DELETE:    
            case DSTAR_API_STATUS_LEFTDELETE:  
            case DSTAR_API_STATUS_SYSDELETE:
                orderResponse.orderStatus = DELETED;
                orderResponse.volumeTotal = 0;
                break;          
            /*
            case DSTAR_API_STATUS_DELETEFAIL:    
                orderResponse.orderStatus = DELETE_FAILED;
                orderResponse.volumeTotal = pOrder->OrderQty - pOrder->MatchQty;
                STRCPY(orderResponse.errorMessage, getInnerErrorMessage(pOrder->ErrCode).c_str());
                break;                              
            */
            default:
                break;
        }
        if (orderResponse.internalId >= 0)
        {
            OrderService::getInstance().pushMessage(orderResponse);
        }
        else
        {
            if (DELETED == orderResponse.orderStatus)     
            {
                OverdueFeed feed;
                STRCPY(feed.instrumentId, pOrder->ContractNo1);
                feed.internalId = orderResponse.internalId;
                OrderService::getInstance().pushMessage(feed);
                LOG4CPLUS_WARN(_logger, "DELETED out control order internalId:" << orderResponse.internalId <<
                        " Reference: " << pOrder->Reference <<
                        " insid: " << pOrder->ContractNo1);
            }
        }

        if (pOrder->SerialId > _lastSerialId)
        {
            // 交易所保证金
            _accountField.exchangeMargin = pOrder->Margin;
            // 手续费
            _accountField.commission = pOrder->Fee;
            _accountField.frozenMargin = pOrder->FrozenMargin;
            _accountField.updateTime = getNowTimeNs();
            InstrumentManager::getInstance().setAccountAsset(_accountField);
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析pOrder失败" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析pOrder失败" << "...");
    }
}

///成交通知
void DstarService::OnRtnMatch(const DstarApiMatchField *pMatch)
{
    try
    {
        OMM_LOG_INFO(_logger, "OnRtnMatch Reference: " << pMatch->Reference 
            << " Margin: " << pMatch->Margin
            << " Fee: " << pMatch->Fee
            << " CloseProfit: " << pMatch->CloseProfit
            << " FrozenMargin: " << pMatch->FrozenMargin
            << " MatchQty: " << pMatch->MatchQty);
        TradeFeed tradeResponse;
        tradeResponse.internalId = pMatch->Reference - _orderIdGenerator;
        tradeResponse.longShort = pMatch->Direct == DSTAR_API_DIRECT_BUY ? LONG_:SHORT_;
        tradeResponse.tradeTime = stol(pMatch->MatchTime);
        tradeResponse.tradeId = pMatch->MatchId;
        tradeResponse.volume = pMatch->MatchQty;
        tradeResponse.price = pMatch->MatchPrice;
        //tradeResponse.exchangeId = _exchangeId;
        OrderService::getInstance().pushMessage(tradeResponse);

        if (pMatch->SerialId > _lastSerialId)
        {
            // 交易所保证金
            _accountField.exchangeMargin = pMatch->Margin;
            _accountField.frozenMargin = pMatch->FrozenMargin;
            // 手续费
            _accountField.commission = pMatch->Fee;
            // 平仓盈亏
            _accountField.closeProfit = pMatch->CloseProfit;
            _accountField.updateTime = getNowTimeNs();
            InstrumentManager::getInstance().setAccountAsset(_accountField);
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析pMatch失败" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析pMatch失败" << "...");
    }
}

///出入金通知
void DstarService::OnRtnCashInOut(const DstarApiCashInOutField *pCashInOut)
{
    OMM_LOG_INFO(_logger, "OnRtnCashInOut CashInOutType: " << pCashInOut->CashInOutType
        << " CashInOutValue:" << pCashInOut->CashInOutValue);
    if (pCashInOut->SerialId <= _lastSerialId)
    {
        return;
    }
    
    switch (pCashInOut->CashInOutType)
    {
        // 入金
        case DSTAR_API_CASH_IN:
            _accountField.preEquity += pCashInOut->CashInOutValue;
            break;
        // 出金
        case DSTAR_API_CASH_OUT:
            _accountField.preEquity -= pCashInOut->CashInOutValue;
            break;
    }
    _accountField.updateTime = getNowTimeNs();
    InstrumentManager::getInstance().setAccountAsset(_accountField);
}

///报价通知 (撤单失败时返回报价通知,报价状态不变,包含撤单失败的错误码)
void DstarService::OnRtnOffer(const DstarApiOfferField *pOffer)
{
    try
    {
        OMM_LOG_INFO(_logger, "OnRtnOffer Reference: " << pOffer->Reference
                << " internalId: " << pOffer->Reference - _orderIdGenerator
                << " quotestate: " << pOffer->OrderState
                << " ErrCode: " << pOffer->ErrCode
                << " ErrMsg: " << getInnerErrorMessage(pOffer->ErrCode)
                << " SeatIndex: " << pOffer->SeatIndex
                << " UpSeatNo: " << pOffer->UpSeatNo
                << " Margin: " << pOffer->Margin
                << " FrozenMargin: " << pOffer->FrozenMargin
                << " BuyMatchQty:" << pOffer->BuyMatchQty << " SellMatchQty:" << pOffer->SellMatchQty);
        QuoteFeed quoteResponse;
        quoteResponse.bidSide.price = pOffer->BuyPrice;
        quoteResponse.askSide.price = pOffer->SellPrice;
        //quoteResponse.bidVolumeOriginalTotal = pOffer->OrderQty;
        //quoteResponse.askVolumeOriginalTotal = pOffer->OrderQty;
        quoteResponse.bidSide.volumeTraded = pOffer->BuyMatchQty;
        quoteResponse.askSide.volumeTraded = pOffer->SellMatchQty;
        quoteResponse.userFieldInt = pOffer->OrderId;

        switch (pOffer->OrderState)
        {
            //case DSTAR_API_STATUS_RECEIVE:
            case DSTAR_API_STATUS_ACCEPT:
                if (DSTAR_API_ERR_SUCCESS != pOffer->ErrCode)
                {   // (撤单失败时返回报价通知,报价状态不变,包含撤单失败的错误码)
                    // quoteResponse.quoteStatus = DELETE_FAILED;
                    quoteResponse.bidSide.orderStatus = DELETE_FAILED;
                    quoteResponse.askSide.orderStatus = DELETE_FAILED;
                    quoteResponse.bidSide.volumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                    quoteResponse.askSide.volumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;
                    STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOffer->ErrCode).c_str());
                    break;
                }
                return;
            case DSTAR_API_STATUS_QUEUE:
                switch (pOffer->ErrCode)
                {
                    case DSTAR_API_ERR_SUCCESS:
                        //strcpy(quoteResponse.quoteId, pOffer->OrderNo);
                        // quoteResponse.quoteStatus = EXCHANGE_ORDER;
                        quoteResponse.bidSide.orderStatus = EXCHANGE_ORDER;
                        quoteResponse.askSide.orderStatus = EXCHANGE_ORDER;
                        quoteResponse.bidSide.volumeTotal = pOffer->OrderQty;
                        quoteResponse.askSide.volumeTotal = pOffer->OrderQty;
                        break;
                    default:
                        // quoteResponse.quoteStatus = DELETE_FAILED;
                        quoteResponse.bidSide.orderStatus = DELETE_FAILED;
                        quoteResponse.askSide.orderStatus = DELETE_FAILED;
                        quoteResponse.bidSide.volumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                        quoteResponse.askSide.volumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;
                        STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOffer->ErrCode).c_str());
                        break;
                }
                break;
            case DSTAR_API_STATUS_PARTFILL:
                switch (pOffer->ErrCode)
                {
                    case DSTAR_API_ERR_SUCCESS:
                        // quoteResponse.quoteStatus = EXCHANGE_ORDER;
                        quoteResponse.bidSide.volumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                        if (pOffer->BuyMatchQty == pOffer->OrderQty)
                        {
                            quoteResponse.bidSide.orderStatus = FILLED;
                        }
                        else if (pOffer->BuyMatchQty < pOffer->OrderQty)
                        {
                            quoteResponse.bidSide.orderStatus = EXCHANGE_ORDER;
                        }

                        quoteResponse.askSide.volumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;
                        if (pOffer->SellMatchQty == pOffer->OrderQty)
                        {
                            quoteResponse.askSide.orderStatus = FILLED;
                        }
                        else if (pOffer->SellMatchQty < pOffer->OrderQty)
                        {
                            quoteResponse.askSide.orderStatus = EXCHANGE_ORDER;
                        }
                        break;
                    default:
                        // quoteResponse.quoteStatus = DELETE_FAILED;
                        quoteResponse.bidSide.orderStatus = DELETE_FAILED;
                        quoteResponse.askSide.orderStatus = DELETE_FAILED;
                        quoteResponse.bidSide.volumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                        quoteResponse.askSide.volumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;
                        STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOffer->ErrCode).c_str());
                        break;
                }
                break;
            case DSTAR_API_STATUS_FILL:
                // quoteResponse.quoteStatus = FILLED;
                quoteResponse.bidSide.orderStatus = FILLED;
                quoteResponse.askSide.orderStatus = FILLED;
                quoteResponse.bidSide.volumeTotal = 0;
                quoteResponse.askSide.volumeTotal = 0;
                break;
            case DSTAR_API_STATUS_FAIL:
                // quoteResponse.quoteStatus = INSERT_FAILED;
                quoteResponse.bidSide.orderStatus = INSERT_FAILED;
                quoteResponse.askSide.orderStatus = INSERT_FAILED;
                STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOffer->ErrCode).c_str());
                break;
                /*
            case DSTAR_API_STATUS_DELETESUCCESS:    
                return;
                */
                /*
                quoteResponse.quoteStatus = PENDING_DELETE;
                quoteResponse.bidOrderStatus = PENDING_DELETE;
                quoteResponse.askOrderStatus = PENDING_DELETE;             
                quoteResponse.bidVolumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                quoteResponse.askVolumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;            
                break;  
                */
            case DSTAR_API_STATUS_DELETE:
            case DSTAR_API_STATUS_LEFTDELETE:
            case DSTAR_API_STATUS_SYSDELETE:
                // quoteResponse.quoteStatus = DELETED;
                if(pOffer->BuyMatchQty == pOffer->OrderQty)
                {
                    quoteResponse.bidSide.orderStatus = FILLED;
                }
                else
                {
                    quoteResponse.bidSide.orderStatus = DELETED;
                }
                quoteResponse.bidSide.volumeTotal = 0;
                if(pOffer->SellMatchQty == pOffer->OrderQty)
                {
                    quoteResponse.askSide.orderStatus = FILLED;
                }
                else
                {
                    quoteResponse.askSide.orderStatus = DELETED;
                }
                quoteResponse.askSide.volumeTotal = 0;
                break;
                /*
            case DSTAR_API_STATUS_DELETEFAIL:
                quoteResponse.quoteStatus = DELETE_FAILED;
                quoteResponse.bidSide.orderStatus = DELETE_FAILED;
                quoteResponse.askSide.orderStatus = DELETE_FAILED;
                quoteResponse.bidSide.volumeTotal = pOffer->OrderQty - pOffer->BuyMatchQty;
                quoteResponse.askSide.volumeTotal = pOffer->OrderQty - pOffer->SellMatchQty;
                STRCPY(quoteResponse.errorMessage, getInnerErrorMessage(pOffer->ErrCode).c_str());
                break;
                */
            default:
                break;
        }
        quoteResponse.internalId = pOffer->Reference - _orderIdGenerator;
        /*
        switch(pOffer->BuyOffset)
        {
            case DSTAR_API_OFFSET_OPEN:
                quoteResponse.bidOpenClose =  OPEN;
                break;
            case DSTAR_API_OFFSET_CLOSE:
                quoteResponse.bidOpenClose =  CLOSE;
                break;
            default:
                quoteResponse.bidOpenClose =  OPEN_CLOSE_UNINITIALIZED;
                break;
        }
        switch(pOffer->SellOffset)
        {
            case DSTAR_API_OFFSET_OPEN:
                quoteResponse.askOpenClose =  OPEN;
                break;
            case DSTAR_API_OFFSET_CLOSE:
                quoteResponse.askOpenClose =  CLOSE;
                break;
            default:
                quoteResponse.askOpenClose =  OPEN_CLOSE_UNINITIALIZED;
                break;
        }
        */

        //strcpy(quoteResponse.quoteRequestId, pOffer->ForQuoteSysID);
        OrderService::getInstance().pushMessage(quoteResponse);

        if (pOffer->SerialId > _lastSerialId)
        {
            // 交易所保证金
            _accountField.exchangeMargin = pOffer->Margin;
            _accountField.frozenMargin = pOffer->FrozenMargin;
            _accountField.updateTime = getNowTimeNs();
            InstrumentManager::getInstance().setAccountAsset(_accountField);
        }
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析pOffer失败" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析pOffer失败" << "...");
    }    
}
    
    ///询价通知
void DstarService::OnRtnEnquiry(const DstarApiEnquiryField *pEnquiry)
{
    try
    {
        stringstream ss;
        ss << "询价通知[" 
           << LEVEL_2_DELIMINATOR << "ContractNo" << LEVEL_3_DELIMINATOR << pEnquiry->ContractNo 
           << LEVEL_2_DELIMINATOR << "Direct" << LEVEL_3_DELIMINATOR << pEnquiry->Direct      
           << LEVEL_2_DELIMINATOR << "EnquiryNo" << LEVEL_3_DELIMINATOR << pEnquiry->EnquiryNo                            
           << "]";
        QuoteRequest req;
        STRCPY(req.instrumentId, pEnquiry->ContractNo);
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto index = hashInstrumentId(req.instrumentId);
        if (index != -1)
        {
            auto& instrument = instruments[index];
            req.exchangeId = instrument.exchangeId;
            ss << " instrumentid:" << instrument.instrumentId;
            
            LOG4CPLUS_ERROR(_logger, ss.str());
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, ss.str() << " discard quote request, can't get exchangeid");
            return;
        }

        STRCPY(req.quoteRequestId, pEnquiry->EnquiryNo);
        STRCPY(req.internalQuoteRequestId, req.quoteRequestId);

		ss.str("");
        auto exchangeTime = chrono::system_clock::to_time_t(TradingTimeManager::getInstance().getExchangeTime(req.exchangeId));
		ss << put_time(localtime(&exchangeTime), "%F %T");
        STRCPY(req.exchangeTime, ss.str().c_str());

        req.receiveTime = getNowTimeNs();
        MarketDataService::getInstance().onRtnForQuoteData(req);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "解析pEnquiry失败" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "解析pEnquiry失败" << "...");
    }
}

// 密码修改应答
void DstarService::OnRspPwdMod(const DstarApiRspPwdModField *pRspPwdModField)
{
	LOG4CPLUS_WARN(_logger, "密码修改应答, 账号:" << pRspPwdModField->AccountNo << " 错误码:" << pRspPwdModField->ErrorCode);
}

// 密码修改通知（收到此通知后API会主动断开连接）
void DstarService::OnRtnPwdMod(const DstarApiPwdModField *pPwdModField)
{
	LOG4CPLUS_WARN(_logger, "密码修改通知, 账号:" << pPwdModField->AccountNo);
}

///席位信息通知
void DstarService::OnRtnSeat(const DstarApiSeatField* pSeat)
{
	LOG4CPLUS_WARN(_logger, "席位信息通知, 席位索引:" << pSeat->SeatIndex << " 席位号:" << pSeat->SeatNo
            << " 交易所编号:" << pSeat->Exchange << " 席位状态:" << pSeat->SeatState);
}

void DstarService::deleteOutOfControlOrders()
{
	LOG4CPLUS_WARN(_logger, "开始撤留单, order size:" << _queryOrderVector.size() << ", quote size:" << _queryQuoteVector.size());
	for (auto& order : _queryOrderVector)
	{
        _head->ProtocolCode = CMD_API_Req_OrderDelete;
        _head->DataLen = sizeof(DstarApiReqOrderDeleteField);
        DstarApiReqOrderDeleteField *req = (DstarApiReqOrderDeleteField *) _body;

        req->AccountIndex = _accountIndex;
        req->UdpAuthCode = _authCode;
        req->ClientReqId = _cancelOrderClReqId;
        req->Reference = order.Reference;
        req->SeatIndex = 0;
        //strncpy(req->OrderNo, order.OrderNo, sizeof(DstarApiOrderNoType) - 1);
        req->OrderId = order.OrderId;
        if(Send() == 0)
        {
            _cancelOrderClReqId++;
        }
        else
        {
		    LOG4CPLUS_ERROR(_logger, "撤留单fail: instrumentId1=" << order.ContractNo1 << " instrumentId2=" << order.ContractNo2 << ", OrderId=" << order.OrderId << ", Reference=" << order.Reference);
            return;
        }
	}
	for (auto& quote : _queryQuoteVector)
	{
        _head->ProtocolCode = CMD_API_Req_OrderDelete;
        _head->DataLen = sizeof(DstarApiReqOrderDeleteField);
        DstarApiReqOrderDeleteField *req = (DstarApiReqOrderDeleteField *) _body;

        req->AccountIndex = _accountIndex;
        req->UdpAuthCode = _authCode;
        req->ClientReqId = _cancelQuoteclReqId;
        req->Reference = quote.Reference;
        req->SeatIndex = 0;
        //strncpy(req->OrderNo, quote.OrderNo, sizeof(DstarApiOrderNoType) - 1);
        req->OrderId = quote.OrderId;
        if(Send() == 0)
        {
            _cancelQuoteclReqId++;
        }
        else
        {
		    LOG4CPLUS_ERROR(_logger, "撤留单fail: instrumentId=" << quote.ContractNo << ", OrderId=" << quote.OrderId << ", Reference=" << quote.Reference);
            return;
        }
	}
	LOG4CPLUS_WARN(_logger, "撤留单完成.");
    return;
}

int DstarService::getDateFromInfo(const DstarApiDateType date)
{
	string dateStr(date);
	if (dateStr == "")
	{
		return -1;
	}
	int year = atoi(dateStr.substr(0, 4).c_str());
	int month = atoi(dateStr.substr(4, 2).c_str());
	int day = atoi(dateStr.substr(6, 2).c_str());
	return day + 100 * month + 10000 * year;
}

string DstarService::getInnerErrorMessage(DstarApiErrorCodeType errorCode)
{
	switch (errorCode)
	{
        case DSTAR_API_ERR_SUCCESS:
            return "正确";
        case DSTAR_API_ERR_NOCONNECTION:
            return "未连接";
        case DSTAR_API_ERR_NOTLOGIN:
            return "未登录";
        case DSTAR_API_ERR_NOTREADY:
            return "API未就绪";
        case DSTAR_API_ERR_SUBSERIALID:
            return "订阅流号错误";
        case DSTAR_API_ERR_AUTHSTRING:
            return "认证串错误";
        case DSTAR_API_ERR_NOACCOUNTNO:
            return "不存在的账号";
        case DSTAR_API_ERR_PASSWORD:
            return "密码错误";
        case DSTAR_API_ERR_LOGINCOUNT:
            return "登录数超限";
        case DSTAR_API_ERR_GWNOTCONN:
            return "网关未连";
        case DSTAR_API_ERR_CONTRACTINDEX:
            return "非法索引值";
        case DSTAR_API_ERR_TCPLOGIN:
            return "未进行TCP认证";
        case DSTAR_API_ERR_ACCOUNTINDEX:
            return "客户索引值非法";
        case DSTAR_API_ERR_UDPAUTHCODE:
            return "UDP认证码错误";
        case DSTAR_API_ERR_NOAUTH:
            return "未进行UDP认证";
        case DSTAR_API_ERR_ACCINDEX:
            return "非认证账号下单";
        case DSTAR_API_ERR_CONTRACTNO:
            return "合约索引和合约号不一致";
        case DSTAR_API_ERR_REQDATA:
            return "报单字段有误";
        case DSTAR_API_ERR_CLIENTREQID:
            return "客户请求号不合法";
        case DSTAR_API_ERR_ADDRESS:
            return "报撤单地址异常";
        case DSTAR_API_ERR_AUTHCODE:
            return "报撤单认证码异常";
        case DSTAR_API_ERR_TRADERIGHT:
            return "没有交易权限";
        case DSTAR_API_ERR_FUND:
            return "资金不足";
        case DSTAR_API_ERR_PARENTFUND:
            return "父账号资金不足";
        case DSTAR_API_ERR_ORDERFREQUENCY:
            return "客户下单频率超限";
        case DSTAR_API_ERR_AUTHVERSION:
            return "密钥版本错误";
        case DSTAR_API_ERR_SUBMITEMPTY:
            return "信息采集数据为空";
        case DSTAR_API_ERR_NOLICENSE:
            return "不存在的授权";
        case DSTAR_API_ERR_NOORDER:
            return "撤单未找到原始委托";
        case DSTAR_API_ERR_SEATINDEX:
            return "非法席位索引";
        case DSTAR_API_ERR_MAXCNT:
            return "批量数量超过单笔最大量";
        case DSTAR_API_ERR_LICENSENO:
            return "授权码异常";
        case DSTAR_API_ERR_VERSION:
            return "协议版本不一致";
        case DSTAR_API_ERR_STATE:
            return "指定委托状态无法撤单";
        case DSTAR_API_ERR_ENOUGH:
            return "委托容量不足";
        case DSTAR_API_ERR_POSITION:
            return "持仓不足平";
        case DSTAR_API_ERR_SEATFREQUENCY:
            return "席位下单频率超限";
        case DSTAR_API_ERR_SENDFAILED:
            return "发送失败";

        //郑商所错误码
        case 100:
            return "100-指定商品状态已成功改变";
        case 101:
            return "101-指定商品权限已成功改变";
        case 102:
            return "102-指定会员公司状态已成功改变";
        case 103:
            return "103-拖定客户状态已成功改变";
        case 104:
            return "104-指定交易另状本已成功改变";
        case 105:
            return "105-指定交易员已成功释放";
        case 106:
            return "106-指定交易员权限已成功改变";
        case 107:	
            return "107-指定交易员口令已成功改变";
        case 108:
            return "108-交易员网络地址已成功改变";
        case 109:
            return "109-交易员已成功从交易系统中退出";
        case 110:
            return "110-开盘时间已成功改变";
        case 111:
            return "111-开市时间已成功改变";
        case 112:
            return "112-闭市时间已成功改变";
        case 113:
            return "113-结算价计算时间已成功改变";
        case 114:
            return "114-交易中断结束时间已成功改变";
        case 115:
            return "115-交易中断起始时间已成功改变";
        case 116:
            return "116-交易已成功挂起";
        case 117:
            return "117-交易已成功释放";
        case 118:
            return "118-交易已成功关闭";
        case 119:
            return "119-交易已成功开放";
        case 120:
            return "120-OK copy interval quotations";
        case 121:
            return "121-指定商品停板额已成功改变";
        case 122:
            return "122-标题新闻已被成功接受";
        case 123:
            return "123-图表查询已成功挂起";
        case 124:
            return "124-图表查询已成功开放";
        case 125:
            return "125-斩仓单在队列中等待";
        case 126:
            return "126-交割申请已被接受";
        case 127:
            return "127-Test System";
        case 129:
            return "129-交易员口令已成功改变";
        case 130:
            return "130-撒销所有委托单成功";
        case 131:
            return "131-撒销指定委托单成功";
        case 132:
            return "132-交割申请单撤消成功";
        case 133:
            return "133-交割申请已成功匹配";
        case 134:
            return "134-最大下单量已成功改变";
        case 135:
            return "135-最好N个价位值已成功改变";
        case 136:
            return "136-交易节已成功改变";
        case 137:
            return "137-交易节已成功改变";
        case 138:
            return "138-指定会员头寸已成功改变";
        case 139:
            return "139-指定商品结算参数已经成功改变";
        case 140:
            return "140-操作员指令已经接受";
        case 141:
            return "141-最小下单量已经成功改变";
        case 142:
            return "142-商品价格波动幅度已经成功改变";
        case 143:
            return "143-商品交易节已经成功改变";
        case 144:
            return "144-会员最大持仓头寸已经成功改变";
        case 145:
            return "145-会员持仓放大因子已经成功改变";
        case 146:
            return "146-收会员追加额外保证金成功";
        case 147:
            return "147-会员存取结算准备金成功";
        case 148:
            return "148-指定会员对该商品的交易权限已成功改变";
        case 149:
            return "149-指定管理员命令已经成功撤销";
        case 150:
            return "150-指定会员委托单撤销成功";
        case 151:
            return "151-交易系统已成功进入协议平仓阶段";
        case 152:
            return "152-交易系统已成功退出协议平仓阶段";
        case 153:
            return "153-没有找到指定会员委托单";
        case 154:
            return "154-内存结算已经成功执行完毕";
        case 155:
            return "155-指定商品交割结算价已成功改变";
        case 156:
            return "156-会员移仓已经成功执行";
        case 157:
            return "157-两个买卖持仓单已经成功对冲完毕";
        case 158:
            return "158-指定商品未成交委托单撒销成功";
        case 159:
            return "159-商品保证金率已经成功改变";
        case 160:
            return "160-指定会员对该商品的参数已成功改变";
        case 161:
            return "161-会员减仓单成功";
        case 204:
            return "204-交易员权限不够";
        case 215:
            return "215-不可以参与指定品种的交易";
        case 236:
            return "236-贵公司持仓已经超过交易所规定最大持仓限制";
        case 237:
            return "237-贵公司持仓已经超过交易所规定最大持仓限制";
        case 251:
            return "251-现在是协议平仓时间,您的公司不在协议平仓之列";
        case 252:
            return "252-目前没有可以响应的做市商";
        case 254:
            return "254-没有查询到相应的记录";
        case 255:
            return "255-套期保值额度不够";
        case 256:
            return "256-目前不支持这样的组合确认方式";
        case 258:
            return "258-期权放弃必须在期权最后交易日";
        case 259:
            return "259-没有指定的报价请求";
        case 261:
            return "261-没有该合约的做市商";
        case 263:
            return "263-不是指定合约的做市商";
        case 264:
            return "264-报价响应价格中买卖价格错误";
        case 265:
            return "265-请求数量超过实际允许数量";
        case 266:
            return "266-已经存在指定合约的市场报价（对报价请求）";
        case 301:
            return "301-组合定单方式不正确";
        case 302:
            return "302-组合定单限制方式不正确";
        case 303:
            return "303-没有这样的组合方式";
        case 304:
            return "304-SPD组合定单错误";
        case 305:
			return "305-IPS组合定单错误";
        case 306:
			return "306-BUL组合定单错误";
        case 307:
			return "307-BER组合定单错误";
        case 308:
			return "308-BLT组合定单错误";
        case 309:
			return "309-BRT组合定单错误";
        case 310:
			return "310-STD组合定单错误";
        case 311:
			return "311-STG组合订单错误";
        case 312:
			return "312-限价单价格不能为0或负数";
        case 313:
			return "313-止损定单价格不能是可成交的价格";
        case 314:
			return "314-市价单价格必须是0";
        case 315:
			return "315-系统内存表已满";
        case 316:
			return "316-该客户没有在你公司处登记";
        case 317:
			return "317-该客户目前不可以进行交易";
        case 318:
			return "318-指定的交易品种不进行开盘竞价";
        case 319:
			return "319-委托定单限制域不正确";
        case 320:
			return "320-定单类型不正确";
        case 321:
			return "321-定单有效日期不正确";
        case 322:
			return "322-套期保值标志不正确";
        case 323:
			return "323-会员没有相应的买卖权限";
        case 324:
			return "324-该客户没有相应的买卖权限";
        case 325:
			return "325-FOK定单不能立即完全成交";
        case 326:
			return "326-该委托单已经完全触发";
        case 327:
			return "327-委托单修改定义错误";
        case 328:
			return "328-组合定单价格错误";
        case 329:
			return "329-委托定单价格超过停板";
        case 330:
			return "330-报单请求数超过最大值";
        case 331:
			return "331-没有查询到相应的记录";
        case 332:
			return "332-止损价与保护价产生矛盾";
        case 340:
			return "340-没有该合约的做市商";
        case 341:
			return "341-集合竟价期间不允许组合定单";
        case 342:
			return "342-不支持期货FOK定单";
        case 343:
			return "343-集合意价期间不允许市价单";
        case 344:
			return "344-集合竞价期间不允许期货止损单";
        case 345:
			return "345-不支持有限制的期货止损单";
        case 346:
			return "346-集合竞价期间不允许有限制期权定单";
        case 347:
			return "347-集合竞价期间不允许期权市价单";
        case 348:
			return "348-不支持期权止损单";
        case 349:
			return "349-集合竞价期间不允许期货组合定单";
        case 350:
			return "350-不支持期货FOK组合定单";
        case 351:
			return "351-不支持期货组合市价单";
        case 352:
			return "352-不支持期货组合止损单";
        case 353:
			return "353-集合竞价期间不允许期权组合定单";
        case 354:
			return "354-不支持无限制期权组合定单";
        case 355:
			return "355-不支持期权组合市价单";
        case 356:
			return "356-不支持期权组合止损单";
        case 360:
			return "360-期权操作类型不正确";
        case 361:
			return "361-目前暂不允许IOC定单";
        case 362:
			return "362-目前暂不允许FOK市价定单";
        case 363:
			return "363-目前暂不允许止损定单";
        case 364:
			return "364-目前暂不允许长期有效定单";
        case 410:
			return "410-单方无报价时不接受期货组合定单";
        case 601:
			return "601-非法系统操作员";
        case 602:
			return "602-不是交易时间";
        case 603:
			return "603-非法操作员指令";
        case 604:
			return "604-非法交易商品代码";
        case 605:
			return "605-交易商品状态已处于被改变状态";
        case 606:
			return "606-非法交易商品状态";
        case 607:
			return "607-会员公司状态已处于被改变状态";
        case 608:
			return "608-非法会员公司代码";
        case 609:
			return "609-非法会员公司状态";
        case 610:
			return "610-非法交易员代码";
        case 611:
			return "611-交易员状态已处于被改变状态";
        case 612:
			return "612-非法交易员状态";
        case 613:
			return "613-非法网络地址";
        case 614:
			return "614-交易员已经退出登录";
        case 615:
			return "615-非法时间";
        case 616:
			return "616-指定时间比开市时间晚";
        case 617:
			return "617-指定时间比开市时间早";
        case 618:
			return "618-指定时间比闭市时间晚";
        case 619:
			return "619-非法中断开始时间";
        case 620:
			return "620-结算价计算时间比开市时间早";
        case 621:
			return "621-结算价计算时间比闭市时间晚";
        case 622:
			return "622-非法中断结束时间";
        case 623:
			return "623-中断结束时间必须在中断开始时间之后";
        case 624:
			return "624-中断结束时间比开市时间早";
        case 625:
			return "625-非法中断开始时间";
        case 626:
			return "626-中断开始时间必须在中断结束时间之后";
        case 627:
			return "627-中断开始时间比闭市时间晚";
        case 628:
			return "628-交易系统已经被暂停";
        case 629:
			return "629-交易系统未被暂停";
        case 630:
			return "630-交易系统已经被关闭";
        case 631:
			return "631-交易系统未被关闭";
        case 632:
			return "632-行情表已满(内部错误)";
        case 633:
			return "633-统计图表查询已经被暂停";
        case 634:
			return "634-统计图表查询已经打开";
        case 635:
			return "635-现在不能输入市价委托单";
        case 636:
			return "636-委托单价格超过上停板额";
        case 637:
			return "637-委托单价格低干下停板额";
        case 638:
			return "638-委托单价格不是最小变动价位整数倍";
        case 639:
			return "639-委托单表已满(内部错误)";
        case 640:
			return "640-非法买卖标志";
        case 641:
			return "641-指定商品现在不能进行交易";
        case 642:
			return "642-买卖数量不能为零或负数";
        case 643:
			return "643-非法开平仓标志";
        case 644:
			return "644-请求数量不是整数倍";
        case 645:
			return "645-请求合约不是期权";
        case 646:
			return "646-平仓数量超过持仓量";
        case 647:
			return "647-闭市期权申请只能在最后交易日";
        case 648:
			return "648-没有指定查询范围，检查发送协议";
        case 649:
			return "649-没有委托定单类型";
        case 650:
			return "650-没有新成交单";
        case 651:
			return "651-没有新持仓单";
        case 652:
			return "652-没有持仓信息";
        case 653:
			return "653-没有新行情";
        case 654:
			return "654-没有商品行情信息";
        case 655:
			return "655-没有新商品信息";
        case 656:
			return "656-非法权限";
        case 657:
			return "657-非法价格类型(A/B/C)";
        case 658:
			return "658-非法日期类型(W/M)";
        case 659:
			return "659-非法请求时间";
        case 660:
			return "660-没有昨日行情信息";
        case 661:
			return "661-没有套期保值额度";
        case 662:
			return "662-申清交制品种还没有进入交割";
        case 663:
			return "663-非法交割数量";
        case 665:
			return "665-持仓表己满(内部错误)";
        case 666:
			return "666-现在不是交易时间";
        case 667:
			return "667-交易系统已被挂起";
        case 668:
			return "668-交易系统协议类型不支持";
        case 669:
			return "669-交易系统不能服务所发请求";
        case 670:
			return "670-没有访问权限";
        case 671:
			return "671-交易员已被挂起";
        case 672:
			return "672-你所属会员公司已被挂起";
        case 673:
			return "673-非法登录请求";
        case 674:
			return "674-非法口令";
        case 675:
			return "675-你不能从该工作站登录系统";
        case 676:
			return "676-此交易员已经登录";
        case 677:
			return "677-旧口令不对";
        case 678:
			return "678-该委托单已经成交或已经撒销";
        case 679:
			return "679-所撤委托单没有找到";
        case 680:
			return "680-指定撤销类型不对";
        case 681:
			return "681-非法客户代码";
        case 682:
			return "682-所查询的单子没找到";
        case 683:
			return "683-成交表已满(内部错误)";
        case 684:
			return "684-交割申请表已满(内部错误)";
        case 685:
			return "685-不是交割时间";
        case 687:
			return "687-交割单没找到";
        case 688:
			return "688-没有交割申请单";
        case 689:
			return "689-交割单表已满";
        case 690:
			return "690-该会员公司持仓超限";
        case 691:
			return "691-该会员公司保证金不足";
        case 692:
			return "692-该会员公司持仓超限且保证金不足";
        case 693:
			return "693-该会员公司不能被斩仓";
        case 694:
			return "694-没有图形信息";
        case 695:
			return "695-未成交单太多，不能一次传完，请用详细查找范围";
        case 696:
			return "696-你不是主所操作员，不能执行该操作";
        case 697:
			return "697-该会员不属于你所在的分交易中心，不能执行该操作";
        case 698:
			return "698-该交易员不属于你所在的分交易中心，不能执行该操作";
        case 699:
			return "699-市价委托单价格错误";
        case 700:
			return "700-委托单买卖数量不符合最小变动数量规定";
        case 701:
			return "701-用户数量已经超过系统最大限制";
        case 702:
			return "702-你不在指定分交易中心且不是主所操作员，不能执行该操作";
        case 703:
			return "703-你已经在当前交易节";
        case 704:
			return "704-指定交易节已经结束";
        case 705:
			return "705-非法交易节号";
        case 706:
			return "706-非法最好价位N值";
        case 707:
			return "707-指定商品不在本交易节交易";
        case 708:
			return "708-买卖数量超过交易所最大下单量限制";
        case 709:
			return "709-没有持仓信息";
        case 710:
			return "710-该委托单已经撒销";
        case 711:
			return "711-该委托单已经成交";
        case 712:
			return "712-该委托单为强行平仓单，不可撤销";
        case 713:
			return "713-该委托单不是您所下的委托单，不可撒销";
        case 714:
			return "714-该商品已转人交割，不能进行交易";
        case 715:
			return "715-现在尚未开始交易，不能进行锁单对冲";
        case 716:
			return "716-现在已经过了对冲时间，不能进行锁单对冲";
        case 750:
			return "750-指定价格超过商品价幅波动上限";
        case 751:
			return "751-指定价格超过商品价幅波动下限";
        case 752:
			return "752-指定商品现在只可平仓，不可开仓";
        case 753:
			return "753-指定商品买方现在只可平仓，不可开仓";
        case 754:
			return "754-指定商品卖方现在只可平仓，不可开仓";
        case 755:
			return "755-你对指定商品没有交易权限";
        case 756:
			return "756-你对指定商品买方现在只可平仓，不可开仓";
        case 757:
			return "757-你对指定商品卖方现在只可平仓，不可开仓";
        case 758:
			return "758-Cannot Find Clearing Record";
        case 759:
			return "759-贵公司缺乏足够资金";
        case 760:
			return "760-非法登录版本";
        case 761:
			return "761-命令执行时间非法";
        case 762:
			return "762-指定管理员命令没找到";
        case 763:
			return "763-非法客户代码";
        case 764:
			return "764-客户状态已处于被改变状态";
        case 765:
			return "765-非法客户状态";
        case 766:
			return "766-贵公司持仓己经超过交易所规定最大持仑限制";
        case 767:
			return "767-没有交割匹配单";
        case 768:
			return "768-没有客户信息";
        case 769:
			return "769-没有输人交割仓库";
        case 770:
			return "770-非法交割仓库代码";
        case 771:
			return "771-没有客户结算信息";
        case 772:
			return "772-现在是协议平仓时间，您的公司不在协议平仓之列";
        case 773:
			return "773-您在指定品种上买单不能开仓";
        case 774:
			return "774-您在指定品种上买单不能平仓";
        case 775:
			return "775-您在指定品种上卖单不能开仓";
        case 776:
			return "776-您在指定品种上卖单不能平仓";
        case 777:
			return "777-指定品种买单不能开仓";
        case 778:
			return "778-指定品种买单不能平仓";
        case 779:
			return "779-指定品种卖单不能开仓";
        case 780:
			return "780-指定品种卖单不能平仓";
        case 781:
			return "781-非法连接类型";
        case 782:
			return "782-没有交割仓库信息";
        case 783:
			return "783-非法交割品种信息";
        case 784:
			return "784-现在是协议平仓时间，不能输入交割申请单";
        case 785:
			return "785-还没有执行数据装入，不能执行内存结算";
        case 786:
			return "786-内存结算已经执行，不能再次执行";
        case 787:
			return "787-内存结算出错，查明原因后重新执行或采用数据库结算";
        case 788:
			return "788-移仓会员没有足够的持仓量";
        case 789:
			return "789-移仓价不在涨跌停板范围内";
        case 790:
			return "790-没有相应的保值申请，不能输入保值单";
        case 791:
			return "791-委托数量大于相应的保值申请数量";
        case 792:
			return "792-非法交易所代码";
        case 793:
			return "793-没有查询范围内的信息";
        case 794:
			return "794-套期保值平仓数量超过相应持仓量";
        case 795:
			return "795-持仓单大多，不能一次传完，请用详细查找范围";
        case 796:
			return "796-需对冲的买仓单没有找到";
        case 797:
			return "797-需对冲的卖仓单设有找到";
        case 798:
			return "798-对冲数量不能为零或负数";
        case 799:
			return "799-对冲数量不能大于买卖仓单的最小可平仓量";
        case 800:
			return "800-指定两个持仓单不能进行对冲(不符合对冲规定)";
        case 801:
			return "801-管理员命令协议错误";
        case 802:
			return "802-您不能开仓";
        case 803:
			return "803-没有相应的特仓单可供交割";
        case 804:
			return "804-只有卖方才可以提交割申请";
        case 805:
			return "805-交割数量超过持合单可交割量";
        case 806:
			return "806-申请交割数量超过交易所规定最大交割量";
        case 807:
			return "807-非法交割品种";
        case 808:
			return "808-没有相应交割品种产期";
        case 809:
			return "809-仓单中没有相应数量";
        case 810:
			return "810-指针表已满(内部错误)";
        case 811:
			return "811-所撤交割申请单没有找到";
        case 812:
			return "812-您在指定品种上买单不能开仓或平仓";
        case 813:
			return "813-您在指定品种上卖单不能开仓或平仓";
        case 814:
			return "814-指定品种买单不能开仓或平仓";
        case 815:
			return "815-指定品种卖单不能开仓或平仓";
        case 816:
			return "816-重试登录次数过多，用户被挂起";
        case 817:
			return "817-没有平仓成交单";
        case 818:
			return "818-该品种现在还没有闭市，不能修改该参数";
        case 819:
			return "819-非法交割品种等级";
        case 820:
			return "820-非法交割品种产地";
        case 821:
			return "821-没有仓单信息";
        case 822:
			return "822-买实数量超过市价单最大下单量限制";
        case 823:
			return "823-没有相应委托单";
        case 824:
			return "824-该委托单不是您的委托单";
        case 825:
			return "825-非法增减标志";
        case 826:
			return "826-非法品种类别";
        case 827:
			return "827-非法仓单数量";
        case 828:
			return "828-该交割单已经撤销";
        case 829:
			return "829-你没有相应品种交易权限";
        case 830:
			return "830-该品种本月没有交割";
        case 831:
			return "831-抵押数量超过空仓持有量";
        case 832:
			return "832-今日定单大多，不能一次传完，请用详细查找范围";
        case 834:
			return "834-期转现协议平仓合约号有错";
        case 835:
			return "835-非法会员公司代码1";
        case 836:
			return "836-非法会员公司代码2";
        case 837:
			return "837-非法会员公司代码3";
        case 838:
			return "838-非法会员公司代码4";
        case 839:
			return "839-请检查会员持仓方向";
        case 840:
			return "840-集合竞价期间不允许下市价单";
        case 841:
			return "841-投资者持仓已经超过交易所规定最大持仓限制";
        case 900:
			return "900-会员持仓超限";
        case 901:
			return "901-客户持仓超限";
        case 990:
			return "990-本功能暂不提供";
        default:
            return "";
	}
    return "";
}

int DstarService::getExchangeInstrumentIndex(std::string instrumentId)
{
    auto it = _contractIndexMap.find(instrumentId);
    if(it != _contractIndexMap.end())
    {
        return it->second;
    }
    else
    {
        return -1;
    }
}

DstarService::OrderQuoteNum DstarService::getOutOfControlOrdersNum()
{
	OrderQuoteNum result;
	result.orderNum = _queryOrderVector.size();
	result.quoteNum = _queryQuoteVector.size();
	return result;
}

