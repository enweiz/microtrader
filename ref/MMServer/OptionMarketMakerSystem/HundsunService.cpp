/*************************************************************************
	> File Name: OptionMarketMakerSystem/HundsunService.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Mon 10 Sep 2018 05:33:32 PM CST
 ************************************************************************/
#include "HundsunService.h" 
#include "OrderService.h"
#include "QuoteService.h"

using namespace std;

std::string toString(IF2UnPacker* lpUnPack)
{
    stringstream ss;
	while (!lpUnPack->IsEOF())
	{
		for (int i=0;i<lpUnPack->GetColCount();i++)
		{
			char* colName = (char*)lpUnPack->GetColName(i);
			char colType = lpUnPack->GetColType(i);
			if (colType!='R')
			{
				char* colValue = (char*)lpUnPack->GetStrByIndex(i);
                ss << gb2312ToUtf8(colName) << LEVEL_3_DELIMINATOR << gb2312ToUtf8(colValue) << LEVEL_2_DELIMINATOR;
			}
			else
			{
				int colLength = 0;
				char* colValue = (char*)lpUnPack->GetRawByIndex(i,&colLength);
                ss << gb2312ToUtf8(colName) << LEVEL_3_DELIMINATOR << gb2312ToUtf8(colValue) << LEVEL_2_DELIMINATOR;
			}
		}
		lpUnPack->Next();
	}
    return ss.str();
}

void HundsunService::fillAccountInfo(IF2UnPacker* lpUnPack)
{
    while(!lpUnPack->IsEOF())
    {
        AccountInfo accountInfo;
        accountInfo.accountId = lpUnPack->GetInt("l_workgroup_id");
        accountInfo.departmentId = lpUnPack->GetInt("l_department_no");
        accountInfo.password = lpUnPack->GetStr("vc_password");
        accountInfo.branchId = lpUnPack->GetInt("l_branch_id");
        accountInfo.permitStockTypes = lpUnPack->GetStr("vc_permit_stock_types");
        _operatorAccountInfo[accountInfo.accountId] = accountInfo;
        LOG4CPLUS_INFO(_logger, "Get Account Info: " << accountInfo.toString());
        lpUnPack->Next();
    }
}

HundsunService::HundsunService()
{
    using namespace log4cplus;
    if (!Logger::exists(_loggerName))
    {
        initializeLogger(_loggerName, 20 * (1 << 20), 20);
    }
    _logger = Logger::getInstance(_loggerName);
}

HundsunService::~HundsunService()
{
    if(_pConnection) _pConnection->Release();
    if(_pConfig) _pConfig->Release();
    if(_pSubscribe) _pSubscribe->Release();
}

bool HundsunService::initialize()
{
    _pConfig = NewConfig();
    _pConfig->Load(HUNDSUN_CONFIG_FILE_PATH.c_str());
    _pConfig->AddRef();
    _pConnection = NewConnection(_pConfig);
    _pConnection->AddRef();
    int returnValue = 0;
    returnValue = _pConnection->Create2BizMsg(nullptr);
    if (returnValue != 0)
    {
        LOG4CPLUS_ERROR(_logger, "Fail initialize connection:" << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        return false;
    }
    LOG4CPLUS_INFO(_logger, "Connection initialized...");
    returnValue = _pConnection->Connect(1000);
    if (returnValue != 0)
    {
        LOG4CPLUS_ERROR(_logger, "Fail connect to server: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        return false;
    }
    LOG4CPLUS_INFO(_logger, "Connected to server...");

    if (!operatorLogin()) return false;
    //if (!clientLogin()) return false;
    if (!subscribeTopics()) return false;

    _isInitialized = true;
    return true;
}
    
bool HundsunService::operatorLogin()
{
    IF2Packer* pack = NewPacker(2);
    pack->AddRef();
    pack->BeginPack();
    pack->AddField("l_op_code", 'I');
    pack->AddField("vc_op_password");
    pack->AddField("vc_station_address");
    pack->AddField("l_action_in", 'I');
    pack->AddInt(20001);
    pack->AddStr("123123");
    pack->AddStr("10.101.237.150");
    pack->AddInt(0);
    pack->EndPack();
    
    int returnValue = 0;
    returnValue = _pConnection->SendBiz(6200, pack);
    if (returnValue < 0)
    {
        LOG4CPLUS_ERROR(_logger, "Fail Sending Operator Auth: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        return false;
    }
    void *replyVoid = nullptr;
    returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
    IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
    switch(returnValue)
    {
    case 0:
        LOG4CPLUS_ERROR(_logger, "Login Success: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        fillAccountInfo(reply);
        pack->Release();
        return true;
    case 1:
        LOG4CPLUS_ERROR(_logger, "Login Failed:" << "error_no=" << reply->GetInt("error_no") << "|error_info=" << reply->GetStr("error_info"));
        break;
    case 2:
        LOG4CPLUS_ERROR(_logger, "Login Fail. ErrorNo[2]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    case 3:
        LOG4CPLUS_ERROR(_logger, "Login Fail. ErrorNo[3]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Login Fail default. ErrorNo[Unknown]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    }
    pack->Release();
    return false;
}
bool HundsunService::clientLogin()
{
    IF2Packer* pack = NewPacker(2);
    pack->AddRef();
    pack->BeginPack();
    pack->AddField("l_op_code", 'I');
    pack->AddField("vc_op_password");
    pack->AddField("vc_station_address");
    pack->AddField("account_content");
    pack->AddInt(20001);
    pack->AddStr("123123");
    pack->AddStr("10.101.237.150");
    pack->AddInt(10979089);
    pack->EndPack();
    
    int returnValue = 0;
    returnValue = _pConnection->SendBiz(200, pack);
    if (returnValue < 0)
    {
        LOG4CPLUS_ERROR(_logger, "Fail Sending Client Auth: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        return false;
    }
    void *replyVoid = nullptr;
    returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
    IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
    switch(returnValue)
    {
    case 0:
        LOG4CPLUS_ERROR(_logger, "Login Success: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        pack->Release();
        return true;
    case 1:
        LOG4CPLUS_ERROR(_logger, "Login Failed:" << "error_no=" << reply->GetInt("error_no") << "|error_info=" << reply->GetStr("error_info"));
        break;
    case 2:
        LOG4CPLUS_ERROR(_logger, "Login Fail. ErrorNo[2]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    case 3:
        LOG4CPLUS_ERROR(_logger, "Login Fail. ErrorNo[3]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Login Fail default. ErrorNo[Unknown]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
        break;
    }
    pack->Release();
    return false;

}
bool HundsunService::subscribeTopics()
{
    _pSubscribe = _pConnection->NewSubscriber(this, _businessName, 5000);
    if (!_pSubscribe)
    {
        LOG4CPLUS_ERROR(_logger, "Create subscriber failed:" << gb2312ToUtf8(_pConnection->GetMCLastError()));
        return false;
    }
    _pSubscribe->AddRef();
    char orderTopicName[] = "am.jy.entrust";
    char tradeTopicName[] = "am.jy.realdeal";
    char filterName[] = "workgroup_id";
    char accountId[] = "10979089";

    // Order Subscribe
    CSubscribeParamInterface* pOrderSubParam = NewSubscribeParam();
    pOrderSubParam->AddRef();
    pOrderSubParam->SetTopicName(orderTopicName);
    pOrderSubParam->SetFromNow(true);
    pOrderSubParam->SetReplace(false);
    pOrderSubParam->SetFilter(filterName, accountId);
    pOrderSubParam->SetSendInterval(0);
    pOrderSubParam->SetAppData(_businessName, CHAR_SMALL_SIZE);

    IF2Packer* orderAuthPack = NewPacker(2);
    orderAuthPack->AddRef();
    orderAuthPack->BeginPack();
    orderAuthPack->AddField("workgroup_id", 'I');
    orderAuthPack->AddField("vc_password", 'S');
    orderAuthPack->AddField("c_external_flag");
    orderAuthPack->AddInt(10979089);
    orderAuthPack->AddStr("123456");
    orderAuthPack->AddChar('1');
    orderAuthPack->EndPack();

    IF2UnPacker* reply;
    _orderSubscribeIndex = _pSubscribe->SubscribeTopic(pOrderSubParam, 5000, &reply, orderAuthPack);
    pOrderSubParam->Release();
    orderAuthPack->Release();
    if (_orderSubscribeIndex < 0)
    {
        LOG4CPLUS_ERROR(_logger, "Subscribe Topic[am.jy.entrust] Failed: " << "error_no=" << reply->GetInt("error_no") << ", error_info=" << gb2312ToUtf8(reply->GetStr("error_info"))); 
        return false;
    }
    LOG4CPLUS_INFO(_logger, "Subscribe Topic[am.jy.entrust] Success. SubscribeIndex=" << _orderSubscribeIndex); 

    // Trade Subscribe
    CSubscribeParamInterface* pTradeSubParam = NewSubscribeParam();
    pTradeSubParam->AddRef();
    pTradeSubParam->SetTopicName(tradeTopicName);
    pTradeSubParam->SetFromNow(true);
    pTradeSubParam->SetReplace(false);
    pTradeSubParam->SetFilter(filterName, accountId);
    pTradeSubParam->SetSendInterval(0);
    pOrderSubParam->SetAppData(_businessName, CHAR_SMALL_SIZE);

    IF2Packer* tradeAuthPack = NewPacker(2);
    tradeAuthPack->AddRef();
    tradeAuthPack->BeginPack();
    tradeAuthPack->AddField("workgroup_id", 'I');
    tradeAuthPack->AddField("vc_password", 'S');
    tradeAuthPack->AddField("c_external_flag");
    tradeAuthPack->AddInt(10979089);
    tradeAuthPack->AddStr("123456");
    tradeAuthPack->AddChar('1');
    tradeAuthPack->EndPack();

    _tradeSubscribeIndex = _pSubscribe->SubscribeTopic(pTradeSubParam, 5000, &reply, tradeAuthPack);
    pTradeSubParam->Release();
    tradeAuthPack->Release();
    if (_tradeSubscribeIndex < 0)
    {
        LOG4CPLUS_ERROR(_logger, "Subscribe Topic[am.jy.realdeal] Failed: " << "error_no=" << reply->GetInt("error_no") << ", error_info=" << gb2312ToUtf8(reply->GetStr("error_info"))); 
        return false;
    }
    LOG4CPLUS_INFO(_logger, "Subscribe Topic[am.jy.realdeal] Success. SubscribeIndex=" << _tradeSubscribeIndex); 
    return true;
}

void HundsunService::start()
{
    try
    {
        _selfTradeCheckRunningFlag = true;
        _selfTradeCheckFuture = async(launch::async, &HundsunService::selfTradeCheck, this);
        for (int j = 0; j < 20; j++)
        {
            _runningFlags[j] = true;
            _threads[j] = thread(&HundsunService::processSendingOrders, this, j);
        }

        InstrumentManager::getInstance().registerTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Start Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Start Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Start Exception: ...");
    }
}

void HundsunService::stop()
{
    try
    {
        for (int i = 0; i < 20; ++i)
        {
            _runningFlags[i] = false;
            if (_threads[i].joinable()) _threads[i].join();
        }
        _selfTradeCheckRunningFlag = true;
        _selfTradeCheckFuture.get();
        InstrumentManager::getInstance().unregisterTradingPlatform(this);
    }
    catch (const std::exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Stop Exception: " << e.what());
    }
    catch (const char *e)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Stop Exception: " << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "Hundsun Stop Exception: ...");
    }
}

void FUNCTION_CALL_MODE HundsunService::OnReceived(CSubscribeInterface *lpSub,int subscribeIndex, const void *lpData, int nLength, LPSUBSCRIBE_RECVDATA lpRecvData)
{
    IF2UnPacker* reply = NewUnPacker((void *)lpData, nLength);
    if(strcmp(lpRecvData->lpAppData, _businessName) != 0) return;
    LOG4CPLUS_INFO(_logger, "Hundsun Raw Message:" << toString(reply));
    if (subscribeIndex == _orderSubscribeIndex)
    {
        pushOrder(reply);
    }
    else if (subscribeIndex == _tradeSubscribeIndex)
    {
        pushTrade(reply);
    }    

}
void FUNCTION_CALL_MODE HundsunService::OnRecvTickMsg(CSubscribeInterface *lpSub,int subscribeIndex, const char* TickMsgInfo)
{
}
ReturnType HundsunService::deleteFuturesOrder(Order& order_)
{
    IF2Packer* pack = NewPacker(2);
    pack->AddRef();
    pack->BeginPack();
    pack->AddField("l_op_code", 'I');
    pack->AddField("vc_op_password", 'S');
    pack->AddField("branch_no", 'I');
    pack->AddField("fund_account", 'I');
    pack->AddField("password", 'S');
    pack->AddField("entrust_no", 'S');

    //l_op_code
    pack->AddInt(20001);
    //vc_op_password
    pack->AddStr("123123");
    //branch_no
    pack->AddInt(_operatorAccountInfo[10979089].branchId);
    //fund_account
    pack->AddInt(10979089);
    //password
    pack->AddStr("123456");
    //entrust_no
    pack->AddStr(order_.orderId);
    pack->EndPack();

    int returnValue = 0;
    returnValue = _pConnection->SendBiz(1005, pack);
    pack->Release();
    if (returnValue < 0)
    {
        strcpy(order_.errorMessage, gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)).c_str());
        LOG4CPLUS_ERROR(_logger, "Delete Order Failed. ErrorNo[" << returnValue << "], Order[ " << order_ << "]");
        return ExchangeMessageFailure;
    }

    void *replyVoid = nullptr;
    returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
    IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
    switch(returnValue)
    {
    case 0:
        return Success;
    case 1:
        strcpy(order_.errorMessage, gb2312ToUtf8(reply->GetStr("error_info")).c_str());
        LOG4CPLUS_ERROR(_logger, "Delete Order Failed. ErrorNo[" << returnValue << "], Order[" << order_ << "]");
        return ExchangeMessageFailure;
    default:
        strcpy(order_.errorMessage, gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)).c_str());
        LOG4CPLUS_ERROR(_logger, "Delete Order Failed. ErrorNo[" << returnValue << "], Order[ " << order_ << "]");
        return ExchangeMessageFailure;
    }
}
ReturnType HundsunService::sendFuturesOrder(Order& order_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto& instrument = instruments[hashInstrumentId(order_.instrumentId)];
    IF2Packer* pack = NewPacker(2);
    pack->AddRef();
    pack->BeginPack();
    pack->AddField("l_op_code", 'I');
    pack->AddField("vc_op_password", 'S');
    pack->AddField("branch_no", 'I');
    pack->AddField("fund_account", 'I');
    pack->AddField("password", 'S');
    pack->AddField("futu_exch_type", 'S');
    pack->AddField("price_mode", 'C');
    pack->AddField("contract_code", 'S');
    pack->AddField("entrust_bs", 'C');
    pack->AddField("futures_direction", 'C');
    pack->AddField("hedge_type", 'C');
    pack->AddField("entrust_amount", 'F');
    pack->AddField("futu_entrust_price", 'F');
    pack->AddField("external_no", 'I');

    //l_op_code
    pack->AddInt(20001);
    //vc_op_password
    pack->AddStr("123123");
    //branch_no
    pack->AddInt(_operatorAccountInfo[10979089].branchId);
    //fund_account
    pack->AddInt(10979089);
    //password
    pack->AddStr(_operatorAccountInfo[10979089].password.c_str());
    //futu_exch_type
    pack->AddStr(translateExchangeId(order_.exchangeId).c_str());
    //price_mode
    switch(order_.matchCondition)
    {
    case GFD:
        pack->AddChar('0');
        break;
    case FAK:
        pack->AddChar('6');
        break;
    case FOK:
        pack->AddChar('7');
        break;
    default:
        strcpy(order_.errorMessage, "Unknown Match Condition");
        LOG4CPLUS_ERROR(_logger,  order_.errorMessage);
        return ExchangeMessageFailure;
    }
    //contract_code
    pack->AddStr(order_.instrumentId.c_str());
    //entrust_bs
    switch(order_.longShort)
    {
    case LONG_:
        pack->AddChar('1');
        break;
    case SHORT_:
        pack->AddChar('2');
        break;
    default:
        strcpy(order_.errorMessage, "Unknown Long Short");
        LOG4CPLUS_ERROR(_logger,  order_.errorMessage);
        return ExchangeMessageFailure;
    }
    //futures_direction
    switch(order_.openClose)
    {
    case OPEN:
        pack->AddChar('1');
        break;
    case CLOSE:
        pack->AddChar('2');
        break;
    default:
        strcpy(order_.errorMessage, "Unknown Open Close");
        LOG4CPLUS_ERROR(_logger,  order_.errorMessage);
        return ExchangeMessageFailure;
    }
    //hedge_type
    pack->AddStr("");
    //entrust_amount
    pack->AddDouble(order_.volumeOriginalTotal);
    //futu_entrust_price
    pack->AddDouble(order_.orderPrice / (double)instrument.minTickMultiplier);
    //external_no
    pack->AddInt(order_.internalOrderId);
    pack->EndPack();


	int returnValue = 0;
    returnValue = _pConnection->SendBiz(1004, pack);
    pack->Release();
    if (returnValue < 0)
    {
        strcpy(order_.errorMessage, gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)).c_str());
        LOG4CPLUS_ERROR(_logger, "Send Order Failed. ErrorNo[" << returnValue << "]: " << order_.errorMessage);
        return ExchangeMessageFailure;
    }

    void *replyVoid = nullptr;
    returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
    IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
    switch(returnValue)
    {
    case 0:
        strcpy(order_.orderId, reply->GetStr("entrust_no"));
        return Success;
    default:
        strcpy(order_.errorMessage, gb2312ToUtf8(reply->GetStr("error_info")).c_str());
        LOG4CPLUS_ERROR(_logger, "Send Order Failed. ErrorNo[" << returnValue << "]: " << order_.errorMessage);
        return ExchangeMessageFailure;
    }

}

std::vector<Instrument> HundsunService::queryInstruments()
{
    std::vector<Instrument> result;
    string positionStr;
    do
    {
        IF2Packer* pack = NewPacker(2);
        pack->AddRef();
        pack->BeginPack();
        pack->AddField("branch_no", 'I');
        pack->AddField("fund_account", 'I');
        pack->AddField("password", 'S');
        pack->AddField("futu_exch_type", 'S');
        pack->AddField("request_num", 'I');
        pack->AddField("futu_position_str", 'S');

        //branch_no
        pack->AddInt(_operatorAccountInfo[10979089].branchId);
        //fund_account
        pack->AddInt(10979089);
        //password
        //pack->AddStr(_operatorAccountInfo[10979089].password.c_str());
        pack->AddStr("123456");
        //futu_exch_type
        pack->AddStr(translateExchangeId(CZCE).c_str());
        //request_num
        pack->AddInt(200);
        //futu_position_str
        pack->AddStr(positionStr.c_str());
        pack->EndPack();

        int returnValue = 0;
        returnValue = _pConnection->SendBiz(1509, pack);
        pack->Release();
        if (returnValue < 0)
        {
            LOG4CPLUS_ERROR(_logger, "Query Instrument Failed. ErrorNo[" << returnValue << "]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
            return result;
        }

        void *replyVoid = nullptr;
        returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
        IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
        //LOG4CPLUS_DEBUG(_logger, toString(reply));
        switch(returnValue)
        {
        case 0:
            while (!reply->IsEOF())
            {
                Instrument instrument;
                //合约名称
                STRCPY(instrument.instrumentName, gb2312ToUtf8(reply->GetStr("contract_name")).c_str());
                //合约代码
                STRCPY(instrument.instrumentId, reply->GetStr("contract_code"));
                //最小Tick
                instrument.minimumTick = reply->GetDouble("futu_price_step");
                //Tick乘数
                instrument.minTickMultiplier = instrument.minimumTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);
                //交易所
                instrument.exchangeId = translateHundsunExchangeId(reply->GetStr("futu_exch_type"));
                //合约乘数
                instrument.instrumentMultiplier = reply->GetInt("unit_value");
                string instrumentName = instrument.instrumentName;
                //合约类型
                instrument.instrumentType = InstrumentType::Futures;
                //标的合约
                STRCPY(instrument.baseInstrumentId, instrument.instrumentId);
                //执行价
                instrument.strike = 0;
                //期权类型
                instrument.isCall = NOT_APPLICABLE;
                string instrumentId = instrument.instrumentId;
                smatch m;
                regex_search(instrumentId, m, _underlyingAssetRegex);
                assert(m[1].length() != 0);
                //标的代码
                STRCPY(instrument.underlyingId, m[1].str().c_str());
                //涨停价
                instrument.upperLimit = reply->GetDouble("uplimited_price") * instrument.minTickMultiplier;
                //跌停价
                instrument.lowerLimit = reply->GetDouble("downlimited_price") * instrument.minTickMultiplier;
                //前结算价
                instrument.presettlePrice = reply->GetDouble("pre_square_price") * instrument.minTickMultiplier;
                //合约乘数
                switch(instrument.exchangeId)
                {
                case CZCE:
                    //到期日
                    instrument.expDate = intDateToExpiryDate(20100000 + stoi(m[2].str()) * 100 + 15);
                    result.push_back(instrument);
                    break;
                case DCE:
                    //到期日
                    instrument.expDate = intDateToExpiryDate(20000000 + stoi(m[2].str()) * 100 + 15);
                    result.push_back(instrument);
                    break;
                default:
                    break;
                }
                reply->Next();
            }
            positionStr = reply->GetStr("futu_position_str");
            break;
        case 1:
            LOG4CPLUS_ERROR(_logger, "Query Instrument Failed. ErrorNo[" << reply->GetInt("error_no") << "]: " << gb2312ToUtf8(reply->GetStr("error_info")));
            return result;
        default:
            LOG4CPLUS_ERROR(_logger, "Query Instrument Failed. ErrorNo[" << returnValue << "]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
            return result;
        }
    } while (!positionStr.empty());

    std::map<std::string, PositionInfo> positionInfo;
    do
    {
        IF2Packer* pack = NewPacker(2);
        pack->AddRef();
        pack->BeginPack();
        pack->AddField("branch_no", 'I');
        pack->AddField("fund_account", 'I');
        pack->AddField("password", 'S');
        pack->AddField("futu_exch_type", 'S');
        pack->AddField("query_direction", 'C');
        pack->AddField("query_mode", 'C');
        pack->AddField("request_num", 'I');
        pack->AddField("futu_position_str", 'S');

        //branch_no
        pack->AddInt(_operatorAccountInfo[10979089].branchId);
        //fund_account
        pack->AddInt(10979089);
        //password
        pack->AddStr("123456");
        //futu_exch_type
        pack->AddStr(translateExchangeId(CZCE).c_str());
        //query_direction
        pack->AddChar('0');
        //query_mode
        pack->AddChar('0');
        //request_num
        pack->AddInt(200);
        //futu_position_str
        pack->AddStr(positionStr.c_str());
        pack->EndPack();

        int returnValue = 0;
        returnValue = _pConnection->SendBiz(1503, pack);
        pack->Release();
        if (returnValue < 0)
        {
            LOG4CPLUS_ERROR(_logger, "Query Position Failed. ErrorNo[" << returnValue << "]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
            return result;
        }

        void *replyVoid = nullptr;
        returnValue = _pConnection->RecvBiz(returnValue, &replyVoid);
        IF2UnPacker* reply = static_cast<IF2UnPacker*>(replyVoid);
        switch(returnValue)
        {
        case 0:
            while (!reply->IsEOF())
            {
                string instrumentId = reply->GetStr("contract_code");
                PositionInfo &position = positionInfo[instrumentId];
                //合约代码
                position.instrumentId = instrumentId;
                if (strcmp(reply->GetStr("entrust_bs"), "1") == 0)
                {
                    //多头持仓
                    position.longPosition = reply->GetDouble("current_amount");
                }
                else
                {
                    //空头持仓
                    position.shortPosition = reply->GetDouble("current_amount");
                }
                reply->Next();
            }
            positionStr = reply->GetStr("futu_position_str");
            break;
        case 1:
            LOG4CPLUS_ERROR(_logger, "Query Position Failed. ErrorNo[" << reply->GetInt("error_no") << "]: " << gb2312ToUtf8(reply->GetStr("error_info")));
            return result;
        default:
            LOG4CPLUS_ERROR(_logger, "Query Position Failed. ErrorNo[" << returnValue << "]: " << gb2312ToUtf8(_pConnection->GetErrorMsg(returnValue)));
            return result;
        }
    } while (!positionStr.empty());
    for (auto& instrument : result)
    {
        instrument.totalLongPosition = positionInfo[instrument.instrumentId].longPosition;
        instrument.totalShortPosition = positionInfo[instrument.instrumentId].shortPosition;
        LOG4CPLUS_INFO(_logger, "Instrument Queried[" << toString(instrument) << "]");
    }

    return result;
}
std::string HundsunService::translateExchangeId(ExchangeId exchangeId_)
{
    switch(exchangeId_)
    {
    case SSE:
        return "1";
    case SZSE:
        return "2";
    case CFFEX:
        return "5";
    case CZCE:
        return "a";
    case DCE:
        return "b";
    case SHFE:
        return "c";
    default:
        return "";
    }
}
ExchangeId HundsunService::translateHundsunExchangeId(std::string exchangeId_)
{
    if (exchangeId_ == "1")
        return SSE;
    else if (exchangeId_ == "2")
        return SZSE;
    else if (exchangeId_ == "5")
        return CFFEX;
    else if (exchangeId_ == "a")
        return CZCE;
    else if (exchangeId_ == "b")
        return DCE;
    else if (exchangeId_ == "c")
        return SHFE;
    else
        return UNKNOWN_EXCHANGE;
}
void HundsunService::processSendingOrders(int k)
{
    ++_liveThreads;
    try
    {
        while (_runningFlags[k] == true)
        {
            Order order;
            ReturnType returnType;
            if (_orderQueue.try_dequeue(order))
            {
                switch (order.orderStatus)
                {
                case PENDING_DELETE:
                    returnType = deleteFuturesOrder(order);
                    if (returnType != Success)
                    {
                        order.orderStatus = DELETE_FAILED;
                        OrderService::getInstance().pushOrder(order);
                        _orderSelfTradeCheckWaitQueue.enqueue(order);
                    }
                    break;
                case PENDING_ADD:
                    returnType = sendFuturesOrder(order);
                    if (returnType != Success)
                    {
                        order.orderStatus = INSERT_FAILED;
                        OrderService::getInstance().pushOrder(order);
                        _orderSelfTradeCheckWaitQueue.enqueue(order);
                    }
                    else
                    {
                        OrderService::getInstance().updateOrderId(order);
                    }
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Process Order request failed, unknown order status: " << order.orderStatus);
                    break;
                }
            }
            std::this_thread::sleep_for(1us);
        }
    }
    catch(...)
    {
        --_liveThreads;
        throw InternalErrorCode::FTDC_SENDORDER_FAILURE;
    }
    --_liveThreads;
}

void HundsunService::selfTradeCheck() noexcept
{
    Order order;
    while (_selfTradeCheckRunningFlag)
    {
        if (_orderSelfTradeCheckWaitQueue.try_dequeue(order))
        {
            int instrumentIndex = hashInstrumentId(order.instrumentId);
            auto &bidOrderPriceTable = _bidOrderPriceTableByInstrument[instrumentIndex];
            auto &askOrderPriceTable = _askOrderPriceTableByInstrument[instrumentIndex];
            switch(order.longShort)
            {
            case LONG_:
                {
                    switch(order.orderStatus)
                    {
                    case PENDING_ADD:
                        if (!askOrderPriceTable.empty() && order.orderPrice >= askOrderPriceTable.begin()->first) // Order与Order自成交
                        {
                            LOG4CPLUS_WARN(_logger, "BidOrderPrice@" << order.orderPrice 
                                    << " crossed own OrderAsk@" << askOrderPriceTable.begin()->first 
                                    << " for instrument=" << order.instrumentId);
                            order.orderStatus = INSERT_FAILED;
                            STRCPY(order.errorMessage, "SelfTrade");
                            OrderService::getInstance().pushOrder(order);
                        }
                        else
                        {
                            bidOrderPriceTable[order.orderPrice].insert(order.internalOrderId);
                            if (!_orderQueue.enqueue(order))
                            {
                                LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
                                exit(1);
                            }
                            LOG4CPLUS_INFO(_logger, "插入下单队列成功：" << order);
                        }

                        break;
                    case INSERT_FAILED:
                    case DELETED:
                    case PARTIAL_DELETED:
                    case FILLED:
                        {
                            PriceTable::iterator it = bidOrderPriceTable.find(order.orderPrice);
                            if (it != bidOrderPriceTable.end())
                            {
                                it->second.erase(order.internalOrderId);
                                if (it->second.empty()) bidOrderPriceTable.erase(it);
                            }
                            LOG4CPLUS_INFO(_logger, "Order Terminated:" << order);
                        }
                        break;
                    default:
                        break;
                    }
                }
                break;
            case SHORT_:
                {
                    switch(order.orderStatus)
                    {
                    case PENDING_ADD:
                        if (!bidOrderPriceTable.empty() && order.orderPrice <= bidOrderPriceTable.rbegin()->first)
                        {
                            LOG4CPLUS_WARN(_logger, "AskOrderPrice@" << order.orderPrice 
                                    << " crossed own OrderBid@" << bidOrderPriceTable.rbegin()->first 
                                    << " for instrument=" << order.instrumentId);
                            order.orderStatus = INSERT_FAILED;
                            STRCPY(order.errorMessage, "SelfTrade");
                            OrderService::getInstance().pushOrder(order);
                        }
                        else
                        {
                            askOrderPriceTable[order.orderPrice].insert(order.internalOrderId);
                            if (!_orderQueue.enqueue(order))
                            {
                                LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
                                exit(1);
                            }
                            LOG4CPLUS_INFO(_logger, "插入下单队列成功：" << order);
                        }
                        break;
                    case INSERT_FAILED:
                    case DELETED:
                    case PARTIAL_DELETED:
                    case FILLED:
                        {
                            PriceTable::iterator it = askOrderPriceTable.find(order.orderPrice);
                            if (it != askOrderPriceTable.end())
                            {
                                it->second.erase(order.internalOrderId);
                                if (it->second.empty()) askOrderPriceTable.erase(it);
                            }
                        }
                        break;
                    default:
                        break;
                    }
                }
                break;
            default:
                LOG4CPLUS_FATAL(_logger, "委托没有指定多空方向.");
                continue;
            }
        }
        Quote quote;
        if (_quoteSelfTradeCheckWaitQueue.try_dequeue(quote))
        {
            int instrumentIndex = hashInstrumentId(quote.instrumentId);
            auto &bidOrderPriceTable = _bidOrderPriceTableByInstrument[instrumentIndex];
            auto &askOrderPriceTable = _askOrderPriceTableByInstrument[instrumentIndex];
            switch(quote.quoteStatus)
            {
            case PENDING_ADD:
                if (quote.bidOrderPrice >= quote.askOrderPrice)
                {
                    LOG4CPLUS_WARN(_logger, "BidOrderPrice@" << quote.bidOrderPrice 
                            << " crossed own AskOrderPrice@" << quote.askOrderPrice
                            << " for instrument=" << quote.instrumentId);
                    quote.quoteStatus = INSERT_FAILED;
                    quote.bidOrderStatus = INSERT_FAILED;
                    quote.askOrderStatus = INSERT_FAILED;
                    STRCPY(quote.errorMessage, "SelfTrade");
                    QuoteService::getInstance().pushQuote(quote);

                }
                else if (!askOrderPriceTable.empty() && quote.bidOrderPrice >= askOrderPriceTable.begin()->first)
                {
                    LOG4CPLUS_WARN(_logger, "BidOrderPrice@" << quote.bidOrderPrice 
                            << " crossed own OrderAsk@" << askOrderPriceTable.begin()->first 
                            << " for instrument=" << quote.instrumentId);
                    quote.quoteStatus = INSERT_FAILED;
                    quote.bidOrderStatus = INSERT_FAILED;
                    quote.askOrderStatus = INSERT_FAILED;
                    STRCPY(quote.errorMessage, "SelfTrade");
                    QuoteService::getInstance().pushQuote(quote);
                }
                else if (!bidOrderPriceTable.empty() && quote.askOrderPrice <= bidOrderPriceTable.rbegin()->first)
                {
                    LOG4CPLUS_WARN(_logger, "AskOrderPrice@" << quote.askOrderPrice 
                            << " crossed own OrderBid@" << bidOrderPriceTable.rbegin()->first 
                            << " for instrument=" << quote.instrumentId);
                    quote.quoteStatus = INSERT_FAILED;
                    quote.bidOrderStatus = INSERT_FAILED;
                    quote.askOrderStatus = INSERT_FAILED;
                    STRCPY(quote.errorMessage, "SelfTrade");
                    QuoteService::getInstance().pushQuote(quote);
                }
                else
                {
                    bidOrderPriceTable[quote.bidOrderPrice].insert(quote.bidInternalOrderId);
                    askOrderPriceTable[quote.askOrderPrice].insert(quote.askInternalOrderId);

                    if (!_quoteQueue.enqueue(quote))
                    {
                        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
                        exit(1);
                    }
                }
                break;
            case INSERT_FAILED:
            case DELETED:
            case PARTIAL_DELETED:
            case FILLED:
                {
                    PriceTable::iterator bidIt = bidOrderPriceTable.find(quote.bidOrderPrice);
                    if (bidIt != bidOrderPriceTable.end())
                    {
                        bidIt->second.erase(quote.bidInternalOrderId);
                        if (bidIt->second.empty()) bidOrderPriceTable.erase(bidIt);
                    }
                    PriceTable::iterator askIt = askOrderPriceTable.find(quote.askOrderPrice);
                    if (askIt != askOrderPriceTable.end())
                    {
                        askIt->second.erase(quote.askInternalOrderId);
                        if (askIt->second.empty()) askOrderPriceTable.erase(askIt);
                    }
                }
                break;
            default:
                break;
            }
        }
    }
}
ReturnType HundsunService::sendOrder(Order const& order)
{
    if (order.orderStatus != PENDING_ADD) return SendingOrderFailure; 
    if(!_orderSelfTradeCheckWaitQueue.enqueue(order))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "下单插入自成交检查队列成功：" << order.instrumentId << LEVEL_2_DELIMINATOR << order);
    return Success;
}


ReturnType HundsunService::deleteOrder(Order const& order)
{
    if (order.orderStatus != PENDING_DELETE) return DeletingOrderFailure; 
    if (!_orderQueue.enqueue(order))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "撤单插入自成交检查队列成功：" << order.instrumentId << LEVEL_2_DELIMINATOR << order);
    return Success;
}

void HundsunService::pushOrder(IF2UnPacker* reply_)
{
    Order orderResponse;
    auto orderStatus = reply_->GetChar("entrust_status_standard");
    switch (orderStatus)
    {
    case '8':
        orderResponse.orderStatus = FILLED;
        break;
    case '7':
        orderResponse.orderStatus = PARTIAL_FILLED;
        break;
    case '5':
        orderResponse.orderStatus = PARTIAL_DELETED;
        break;
    case '2':
        orderResponse.orderStatus = EXCHANGE_ORDER;
        break;
    case '6':
        orderResponse.orderStatus = DELETED;
        break;
    case '9':
        orderResponse.orderStatus = INSERT_FAILED;
        break;
    case 'A':
        orderResponse.orderStatus = DELETE_FAILED;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "未知的委托状态:" << orderStatus);
        return;
    }
    orderResponse.instrumentId = reply_->GetStr("stock_code");
    orderResponse.exchangeId = translateHundsunExchangeId(reply_->GetStr("exchange_type")); 
    auto instruments = InstrumentManager::getInstance().getInstruments();
    int multiplier = instruments[hashInstrumentId(orderResponse.instrumentId)].minTickMultiplier;
    char matchCondition = reply_->GetChar("entrust_prop");
    switch(matchCondition)
    {
    case '0':
        orderResponse.matchCondition = GFD;
        break;
    case '6':
        orderResponse.matchCondition = FAK;
        break;
    case '7':
        orderResponse.matchCondition = FOK;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Unknown MatchCondition: " << matchCondition);
        break;
    }
    orderResponse.orderType = LIMIT;
    /*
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
    */

    strcpy(orderResponse.orderId, reply_->GetStr("entrust_no"));
    orderResponse.internalOrderId = UNINITIALIZED_INT;
    switch(reply_->GetChar("c_bs"))
    {
    case '1':
        orderResponse.longShort = LONG_;
        break;
    case '2':
        orderResponse.longShort = SHORT_;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Unknown Direction: " << reply_->GetChar("entrust_direction"));
        break;
    }
    switch(reply_->GetChar("futures_direction"))
    {
    case '1':
        orderResponse.openClose = OPEN;
        break;
    case '2':
        orderResponse.openClose = CLOSE;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Unknown OpenClose: " << reply_->GetChar("entrust_bs"));
        break;
    }
    orderResponse.volumeOriginalTotal = reply_->GetInt("entrust_amount");
    int volumeDeleted = reply_->GetInt("withdraw_amount");
    orderResponse.volumeTraded = reply_->GetInt("business_amount");
    orderResponse.volumeTotal = orderResponse.volumeOriginalTotal - orderResponse.volumeTraded - volumeDeleted;
    orderResponse.orderPrice = (int)(reply_->GetDouble("entrust_price") * multiplier + 0.5);
    STRCPY(orderResponse.errorMessage, reply_->GetStr("cancel_info"));
    orderResponse.lastUpdateTime = (static_cast<uint64_t>(reply_->GetDouble("update_time"))) % 1000000000;
    orderResponse.isDerived = false;
    OrderService::getInstance().pushOrder(orderResponse);
}
void HundsunService::pushTrade(IF2UnPacker* reply_)
{
    static std::atomic<uint64_t> uniqueTradeIdForToday(0);
    Trade tradeResponse;
    tradeResponse.instrumentId = reply_->GetStr("stock_name");
    auto instruments = InstrumentManager::getInstance().getInstruments();
    uint64_t updateTime = reply_->GetInt("business_time");
    uint64_t updateDate = reply_->GetInt("date");
    tradeResponse.tradeTime = updateDate * 1000000 + updateTime;
    tradeResponse.tradeId = tradeResponse.tradeTime * 100 + ((uniqueTradeIdForToday++) % 100);
    strcpy(tradeResponse.orderId, reply_->GetStr("entrust_no"));
    tradeResponse.internalOrderId = UNINITIALIZED_INT;
    switch(reply_->GetChar("c_bs"))
    {
    case '1':
        tradeResponse.longShort = LONG_;
        break;
    case '2':
        tradeResponse.longShort = SHORT_;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Unknown Direction: " << reply_->GetChar("entrust_direction"));
        break;
    }
    switch(reply_->GetChar("futures_direction"))
    {
    case '1':
        tradeResponse.openClose = OPEN;
        break;
    case '2':
        tradeResponse.openClose = CLOSE;
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Unknown OpenClose: " << reply_->GetChar("entrust_bs"));
        break;
    }
    tradeResponse.volumeTraded = reply_->GetInt("business_amount");
    int multiplier = instruments[hashInstrumentId(tradeResponse.instrumentId)].minTickMultiplier;
    tradeResponse.tradedPrice = (int)(reply_->GetInt("business_price") * multiplier + 0.5);
    tradeResponse.platformId = HUNDSUN;
    tradeResponse.exchangeId = translateHundsunExchangeId(reply_->GetStr("exchange_type"));
    OrderService::getInstance().pushTrade(tradeResponse);

}
void HundsunService::updateSelfTradeCheck(Order const& order_)
{
    _orderSelfTradeCheckWaitQueue.enqueue(order_);
}
