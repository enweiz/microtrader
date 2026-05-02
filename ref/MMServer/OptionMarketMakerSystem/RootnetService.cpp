/*************************************************************************
    > File Name: /home/zhuliang/d/SVN/RootNetTest/RootNetTest/test.cpp
    > Author: Zhu Liang
    > Mail: Anonymous
    > Created Time: 2017年08月22日 16:06:13
 ************************************************************************/
#ifndef USE_LINUX
#include "stdafx.h"
#endif
#include "RootnetService.h"
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include <atomic>
#include <thread>
#include <set>
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "JNIManager.h"
#include "InstrumentManager.h"
#include "DatabaseManager.h"
#include "OrderService.h"
#include "QuoteService.h"
#include "RiskControllerManager.h"

using namespace std;
using namespace GWDPApi;

RootnetService& RootnetService::getInstance()
{
    static RootnetService instance;
    return instance;
}

RootnetService::RootnetService()
    : _liveThreads(0)
{
    _logger = log4cplus::Logger::getInstance( stringToTString("RootnetService"));
}

// 析构函数允许抛异常，异常由Main函数负责处理
RootnetService::~RootnetService()
{
    LOG4CPLUS_INFO(_logger, "根网服务将退出……");
    try
    {
        stop();
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "退出根网服务时出错！可能有订单未处理！请核对持仓！");
    }
}
/*
 * TODO: 1. 记日志
 *       2. 用configuration
 *       3. 异常处理
 */

// 允许抛异常，异常由调用者负责处理
void RootnetService::start()
{
    // 起下撤单线程
    LOG4CPLUS_INFO(_logger, "开始为根网服务起" << MAX_SENDORDER_THREAD_FOR_ROOTNET << "个下单线程……");
    for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_ROOTNET; j++)
    {
        _runningFlags[j] = true;
        _threads[j] = thread(&RootnetService::processSendingOrders, this, j);
    }
    LOG4CPLUS_INFO(_logger, "根网服务" << MAX_SENDORDER_THREAD_FOR_ROOTNET << "个下单线程启动完成！");
    LOG4CPLUS_INFO(_logger, "开始向InstrumentManager注册……");
    InstrumentManager::getInstance().registerTradingPlatform(this);
    LOG4CPLUS_INFO(_logger, "根网服务启动完成！");
}

// 允许抛异常，异常由调用者负责处理
void RootnetService::astop()
{
    LOG4CPLUS_INFO(_logger, "开始异步停止根网服务下单线程……");
    for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_ROOTNET; j++) _runningFlags[j] = false;
    LOG4CPLUS_INFO(_logger, "异步停止根网下单线程完成！");
}

// 允许抛异常，异常由调用者负责处理
void RootnetService::stop()
{
    LOG4CPLUS_INFO(_logger, "开始同步停止根网服务下单线程……");
    for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_ROOTNET; j++) _runningFlags[j] = false;
    for (int j = 0; j < MAX_SENDORDER_THREAD_FOR_ROOTNET; j++)
    {
        if (_threads[j].joinable()) _threads[j].join();
    }
    LOG4CPLUS_INFO(_logger, MAX_SENDORDER_THREAD_FOR_ROOTNET << "个根网下单线程已全部停止！");
    LOG4CPLUS_INFO(_logger, "开始向InstrumentManager反注册……");
    InstrumentManager::getInstance().unregisterTradingPlatform(this);
    LOG4CPLUS_INFO(_logger, "同步停止根网下单线程完成！");
}

// 此函数不抛异常
PlatformId RootnetService::getPlatformId()
{
    return ROOTNET;
}

ReturnType RootnetService::sendOrder(Order const& order_)
{
    if (!_riskControlModule.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "SendOrder插入自成交检查队列成功：" << order_);
    return Success;
}

ReturnType RootnetService::deleteOrder(Order const& order_)
{
    if (!_riskControlModule.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "DeleteOrder插入自成交检查队列成功：" << order_);
    return Success;
}


bool RootnetService::canHandle(Instrument const& instrument_)
{
    // TODO: 以下逻辑可能不对
    if (instrument_.exchangeId == SSE || instrument_.exchangeId == SZSE) return true;
    return false;
}

// 此函数不抛异常，异常由ReturnType返回
ReturnType RootnetService::login(char* result_, CPackage *pPkg_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置包头flag
            pPkg_->SetFlags(0);
            //设置请求功能号（登录柜员）
            pPkg_->SetFunctionCode("00000000");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");
            //设置券商分配给每种接入方式的委托方式
            //pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                string strErrCode = pPkg_->GetValue(0, "errorCode");
                string strErrMsg  = pPkg_->GetValue(0, "failinfo");
                LOG4CPLUS_ERROR(_logger, "登陆交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
                sprintf(result_, "%s\n%s", strErrCode.c_str(), strErrMsg.c_str());
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                //后台返回业务处理失败, 获取错误代码,错误信息
                string strErrCode = pPkg_->GetValue(0,"errorCode");
                string strErrMsg  = pPkg_->GetValue(0,"failinfo");
                LOG4CPLUS_ERROR(_logger, "登陆处理失败！Error Code: " << strErrCode << "\tError Message: " << gb2312ToUtf8(strErrMsg));
                sprintf(result_,  "%s\n%s", strErrCode.c_str(), strErrMsg.c_str());
                return OperationFailure;
            }

            LOG4CPLUS_INFO(_logger, "登陆成功！");
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网登陆发生异常！");
        return RootnetLoginFailure;
    }
}

// 此函数允许抛异常，异常由调用者处理
std::vector<std::pair<std::string, std::string>> RootnetService::queryAllStockCodes(CPackage* pPkg_)
{
    // 现货
    int packNum = 1;
    int numRet = 300;
    bool isLastPage = false;
    std::vector<std::pair<std::string, std::string>> codes;
    static map<string, string> typeMap = { { "A0", "股票" }, { "A7", "指数" }, { "A8", "ETF基金" }, { "C8", "股票" } };
    while (!isLastPage)
    {
        pPkg_->ClearSendPackage();
        pPkg_->SetFunctionCode("00000150");
        pPkg_->SetFlags(0);
        pPkg_->SetSerialno("00000000");
        pPkg_->SetValue(1, "records", "300");
        pPkg_->SetValue(1, "page", to_string(packNum++).c_str());
        pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
        pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
        pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);

        //和网关交互
        if (!pPkg_->ExchangeMessage())
        {
            //交互失败, 获取错误代码, 错误信息
            string strErrCode = pPkg_->GetValue(0, "errorCode");
            string strErrMsg = pPkg_->GetValue(0, "failinfo");
            LOG4CPLUS_ERROR(_logger, "获取现货代码列表交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
            throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
        }
        //获取成功失败标志
        string strSucc = pPkg_->GetValue(0, "successFlg");
        if (strSucc.compare("0") != 0)
        {
            string strErrCode = pPkg_->GetValue(0, "errorCode");
            string strErrMsg = pPkg_->GetValue(0, "failinfo");
            LOG4CPLUS_ERROR(_logger, "获取现货代码列表交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
            throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
        }

        numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
        isLastPage = atoi(pPkg_->GetValue(0, "EndFlag")) == 1;
        for (int i = 1; i <= numRet; i++)
        {
            string type = pPkg_->GetValue(i, "stkType");
            if (type == "A0" || type == "A7" || type == "A8" || type == "C8")
            {
                pair<string, string> instrumentPair;
                string exchangeId = pPkg_->GetValue(i, "exchId");
                string instrumentId = pPkg_->GetValue(i, "stkId");
                instrumentPair.first = exchangeId;
                instrumentPair.second = instrumentId;
                codes.push_back(instrumentPair);
            }
        }
    }
    return codes;
}

// 此函数允许抛异常，异常由调用者处理
Instrument RootnetService::getStockInfo(CPackage* pPkg_, string const& code, string const& exchange)
{
    Instrument instrument;

    // 1. 基本信息查询
    pPkg_->ClearSendPackage();
    pPkg_->SetFunctionCode("00100012");
    pPkg_->SetFlags(0);
    pPkg_->SetSerialno("00000000");
    pPkg_->SetValue(1, "stkId", code.c_str());
    pPkg_->SetValue(1, "exchId", exchange.c_str());
    pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
    pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
    pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
    //和网关交互
    if (!pPkg_->ExchangeMessage())
    {
        //交互失败, 获取错误代码, 错误信息
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = pPkg_->GetValue(0, "failinfo");
        LOG4CPLUS_ERROR(_logger, "获取现货合约[" << code << "]交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
        throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
    }
    string strSucc = pPkg_->GetValue(0, "successFlg");
    if (strSucc.compare("0") != 0)
    {
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = gb2312ToUtf8(pPkg_->GetValue(0, "failinfo"));
        LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
        return Instrument();
        //throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    int numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
    if (numRet > 1)
    {
        LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！返回记录[" << numRet << ">1]太多！ ");
        throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    for (int i = 1; i <= numRet; i++)
    {
        STRCPY(instrument.instrumentId, pPkg_->GetValue(i, "stkId"));
        STRCPY(instrument.underlyingId, instrument.instrumentId);
        string underlyingId = instrument.instrumentId;
        instrument.minimumTick = atof(pPkg_->GetValue(i, "orderPriceUnit"));
        instrument.minTickMultiplier = instrument.minimumTick >= 1? 1 : (int)(1 / instrument.minimumTick + 0.5);
        instrument.exchangeId = translateRootnetExchangeId(exchange);
        auto instrumentName = gb2312ToUtf8(pPkg_->GetValue(i, "stkName"));
        STRCPY(instrument.instrumentName, instrumentName.c_str());
        instrument.isCall = NOT_APPLICABLE;
        instrument.instrumentMultiplier = 1;
        instrument.strike = 0;
        instrument.upperLimit = (int)(atof(pPkg_->GetValue(i, "maxOrderPrice")) * instrument.minTickMultiplier + 0.5);
        instrument.lowerLimit = (int)(atof(pPkg_->GetValue(i, "minOrderPrice")) * instrument.minTickMultiplier + 0.5);
        string instrumentType = pPkg_->GetValue(i, "stkType");
        if (instrumentType == "A0")
        {
            instrument.instrumentType = InstrumentType::Stock;
        }
        else if (instrumentType == "A8")
        {
            instrument.instrumentType = InstrumentType::ETF;
        }
        else if (instrumentType == "A7")
        {
            instrument.instrumentType = InstrumentType::Index;
        }
        else
        {
            instrument.instrumentType = InstrumentType::Unknown;
            LOG4CPLUS_DEBUG(_logger, "Unknown instrument type:" << instrumentType << " for instrument:" << instrument.instrumentName);
        }
    }

    // 2. 持仓查询
    pPkg_->ClearSendPackage();
    pPkg_->SetFunctionCode("00800220");
    pPkg_->SetFlags(0);
    pPkg_->SetSerialno("00000000");
    pPkg_->SetValue(1, "stkId", code.c_str());
    pPkg_->SetValue(1, "tradePwd",ROOTNET_STOCK_ACCOUNT_PASSWORD);
    pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
    pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
    pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
    pPkg_->SetValue(1,"acctId", ROOTNET_STOCK_ACCOUNT_ID);
    //和网关交互
    if (!pPkg_->ExchangeMessage())
    {
        //交互失败, 获取错误代码, 错误信息
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = pPkg_->GetValue(0, "failinfo");
        LOG4CPLUS_ERROR(_logger, "获取现货合约[" << code << "]交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
        throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
    }
    strSucc = pPkg_->GetValue(0, "successFlg");
    if (strSucc.compare("0") != 0)
    {
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = pPkg_->GetValue(0, "failinfo");
        if (stoi(strErrCode) == 6010005)
        {
            LOG4CPLUS_INFO(_logger, "合约[" << code << "] has no position!");
            instrument.totalLongPosition = 0;
            instrument.totalShortPosition = 0;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
            throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
        }
    }
    else
    {
        numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
        if (numRet > 1)
        {
            LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！返回记录[" << numRet << ">1]太多！ ");
            throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
        }
        for (int i = 1; i <= numRet; i++)
        {
            int prevLongPosition = atoi(pPkg_->GetValue(i, "currentQty"));
            int todayLongPosition = atoi(pPkg_->GetValue(i, "buyFrozenQty"));
            instrument.totalLongPosition = prevLongPosition + todayLongPosition;
            instrument.todayLongPosition = todayLongPosition;
            // TODO: 考虑现货做空？
            instrument.totalShortPosition = 0;
        }
    }
    // 3. 价格查询
    pPkg_->ClearSendPackage();
    pPkg_->SetFunctionCode("00100010");
    pPkg_->SetFlags(0);
    pPkg_->SetSerialno("00000000");
    pPkg_->SetValue(1, "stkId", code.c_str());
    pPkg_->SetValue(1, "exchId", exchange.c_str());
    pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
    pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
    pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
    //和网关交互
    if (!pPkg_->ExchangeMessage())
    {
        //交互失败, 获取错误代码, 错误信息
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = pPkg_->GetValue(0, "failinfo");
        LOG4CPLUS_ERROR(_logger, "获取现货合约[" << code << "]交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
        throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
    }
    strSucc = pPkg_->GetValue(0, "successFlg");
    if (strSucc.compare("0") != 0)
    {
        string strErrCode = pPkg_->GetValue(0, "errorCode");
        string strErrMsg = pPkg_->GetValue(0, "failinfo");
        LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
        throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
    if (numRet > 1)
    {
        LOG4CPLUS_ERROR(_logger, "下载合约[" << code << "]信息失败！返回记录[" << numRet << ">1]太多！ ");
        throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    for (int i = 1; i <= numRet; i++)
    {
        instrument.preclosePrice = (int)(atof(pPkg_->GetValue(i, "closePrice")) * instrument.minTickMultiplier + 0.5);
        instrument.presettlePrice = instrument.preclosePrice;
    }
    return instrument;
}

// 此函数允许抛异常，异常由调用者处理
std::vector<Instrument> RootnetService::getAllOptionsInfo(CPackage* pPkg_)
{
    std::vector<Instrument> result;
    // 一次最多返回500条，循环查询全部
    int packNum = 1;
    int numRet = MAX_QRY_ROW_NUM;
    //std::map<string, string> exchangeMap;
    std::set<string> exchanges;
    while (MAX_QRY_ROW_NUM == numRet)
    {
        pPkg_->ClearSendPackage();
        pPkg_->SetFunctionCode("20800001");
        pPkg_->SetFlags(0);
        pPkg_->SetSerialno("00000000");
        pPkg_->SetValue(1, "maxRowNum", to_string(MAX_QRY_ROW_NUM).c_str());
        pPkg_->SetValue(1, "packNum", to_string(packNum++).c_str());
        pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
        pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
        pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
        //和网关交互
        if (!pPkg_->ExchangeMessage())
        {
            string strErrCode = pPkg_->GetValue(0, "errorCode");
            string strErrMsg = pPkg_->GetValue(0, "failinfo");
            LOG4CPLUS_ERROR(_logger, "获取期货期权合约交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
            throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
        }
        //获取成功失败标志
        string strSucc = pPkg_->GetValue(0, "successFlg");
        if (strSucc.compare("0") != 0)
        {
            string strErrCode = pPkg_->GetValue(0, "errorCode");
            string strErrMsg = pPkg_->GetValue(0, "failinfo");
            if (stoi(strErrCode) == 6010005)
            {
                LOG4CPLUS_INFO(_logger, "已取不到合约！");
                break;
            }
            LOG4CPLUS_ERROR(_logger, "下载合约信息失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
            throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
        }

        //处理成功, 获取返回参数
        //获取返回的记录数
        numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
        for (int i = 1; i <= numRet; i++)
        {
            string instrumentStatus = pPkg_->GetValue(i, "stkStatus");
            if (instrumentStatus == "PAUSE") 
            {
                auto instrumentName = gb2312ToUtf8(pPkg_->GetValue(i, "stkName"));
                LOG4CPLUS_WARN(_logger, "Pause instrument:" << instrumentName);
                continue;
            }
            Instrument instrument;
            STRCPY(instrument.instrumentId, pPkg_->GetValue(i, "stkId"));
            STRCPY(instrument.underlyingId, pPkg_->GetValue(i, "basicStkId"));
            string expDate = pPkg_->GetValue(i, "matureDate");
            if (!expDate.empty())
            {
                expDate.erase(4, 1);
                expDate.erase(6, 1);
                instrument.expDate = intDateToExpiryDate(stoi(expDate));
            }
            string underlyingId = instrument.underlyingId;
            instrument.minimumTick = atof(pPkg_->GetValue(i, "orderPriceUnit"));
            instrument.minTickMultiplier = instrument.minimumTick >= 1? 1 : (int)(1 / instrument.minimumTick + 0.5);
            string exchange = pPkg_->GetValue(i, "exchId");
            //exchangeMap[string(instrument.instrumentId)] = exchange;
            exchanges.insert(exchange);
            instrument.exchangeId = translateRootnetExchangeId(exchange);
            auto instrumentName = gb2312ToUtf8(pPkg_->GetValue(i, "stkName"));
            STRCPY(instrument.instrumentName, instrumentName.c_str());
            string callPutString = pPkg_->GetValue(i, "optionType"); 
            instrument.isCall = callPutString == "C" ? CALL : (callPutString == "P" ? PUT : NOT_APPLICABLE);
            instrument.instrumentMultiplier = atoi(pPkg_->GetValue(i, "contractTimes"));
            instrument.strike = (int)(atof(pPkg_->GetValue(i, "strikePrice")) * instrument.minTickMultiplier + 0.5);
            instrument.preclosePrice = (int)(atof(pPkg_->GetValue(i, "preClosePrice")) * instrument.minTickMultiplier + 0.5);
            instrument.presettlePrice = (int)(atof(pPkg_->GetValue(i, "preSettlementPrice")) * instrument.minTickMultiplier + 0.5);
            instrument.upperLimit = (int)(atof(pPkg_->GetValue(i, "maxOrderPrice")) * instrument.minTickMultiplier + 0.5);
            instrument.lowerLimit = (int)(atof(pPkg_->GetValue(i, "minOrderPrice")) * instrument.minTickMultiplier + 0.5);
            if (underlyingId.empty())
            {
                STRCPY(instrument.underlyingId, instrument.instrumentId);
                instrument.strike = 0;
            }
            string stkType = pPkg_->GetValue(i, "stkType");
            if (stkType == "0")
            {
                instrument.instrumentType = InstrumentType::Futures;
            }
            else if (stkType == "3" || stkType == "4")
            {
                instrument.instrumentType = InstrumentType::Options;
            }
            else if (stkType == "5")
            {
                instrument.instrumentType = InstrumentType::Combinations;
            }
            else
            {
                instrument.instrumentType = InstrumentType::Unknown;
                LOG4CPLUS_DEBUG(_logger, "Unknown instrument type:" << stkType << " for instrument:" << instrument.instrumentName);
            }
            result.push_back(instrument);
        }
    }
    for (auto& exchange : exchanges)
    {
        LOG4CPLUS_DEBUG(_logger, "开始更新" << EXCHANGE_IDS[(int)translateRootnetExchangeId(exchange.c_str())] << "中的持仓");
        numRet = MAX_QRY_ROW_NUM;
        packNum = 1;
        while (MAX_QRY_ROW_NUM == numRet)
        {
            pPkg_->ClearSendPackage();
            pPkg_->SetFunctionCode("20800100");
            pPkg_->SetFlags(0);
            pPkg_->SetSerialno("00000000");
            pPkg_->SetValue(1, "maxRowNum", to_string(MAX_QRY_ROW_NUM).c_str());
            pPkg_->SetValue(1, "packNum", to_string(packNum++).c_str());
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            pPkg_->SetValue(1, "exchId", exchange.c_str());
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            //和网关交互
            if (!pPkg_->ExchangeMessage())
            {
                string strErrCode = pPkg_->GetValue(0, "errorCode");
                string strErrMsg = pPkg_->GetValue(0, "failinfo");
                LOG4CPLUS_ERROR(_logger, "获取期货期权合约交互失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
                throw InternalErrorCode::ROOTNET_EXCHANGE_MESSAGE_FAILURE;
            }
            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if (strSucc.compare("0") != 0)
            {
                string strErrCode = pPkg_->GetValue(0, "errorCode");
                string strErrMsg = pPkg_->GetValue(0, "failinfo");
                if (stoi(strErrCode) == 6010005)
                {
                    LOG4CPLUS_INFO(_logger, "已取不到合约！");
                    break;
                }
                LOG4CPLUS_ERROR(_logger, "下载合约信息失败！Error Code: " << strErrCode << "\tError Message: " << strErrMsg);
                throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
            }
            numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
            LOG4CPLUS_DEBUG(_logger, "得到" << numRet << "条记录！");
            for (int i = 1; i <= numRet; i++)
            {
                string instrumentId = pPkg_->GetValue(i, "stkId");
                for (Instrument& instrument : result)
                {
                    if (string(instrument.instrumentId) == instrumentId)
                    {
                        string bs = pPkg_->GetValue(i, "bsFlag");
                        string positionString = pPkg_->GetValue(i, "currentPositionQty");
                        string realTimePosition = pPkg_->GetValue(i, "realTimePositionQty");
                        long position = stol(realTimePosition);
                        LOG4CPLUS_DEBUG(_logger, "#" << i << ":\t" << instrumentId << "\t方向：" << bs << "\t持仓："
                            << positionString << "/" << realTimePosition);
                        if (bs == "B") instrument.totalLongPosition = position; else instrument.totalShortPosition = position;
                    }
                }
            }
        }
    }
    size_t i = 1;
    numRet = result.size();
    for (Instrument& instrument : result)
    {
        if (instrument.totalLongPosition == UNINITIALIZED_INT)
            instrument.totalLongPosition = 0;
        if (instrument.totalShortPosition == UNINITIALIZED_INT)
            instrument.totalShortPosition = 0;
        LOG4CPLUS_INFO(_logger, "Instrument Queried(" << i++ << "/" << numRet << "): " << toString(instrument));
    }
    return result;
}

// 此函数允许抛异常，异常由调用者处理
// 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
std::vector<Instrument> RootnetService::queryInstruments()
{
    std::vector<Instrument> result;
    CPackage *pPkg_ = nullptr;
    try
    {
        pPkg_ = CPackage::CreateInstance();
        if (pPkg_ == nullptr || !pPkg_->Init())
        {
            LOG4CPLUS_ERROR(_logger, ((pPkg_ == nullptr)? "CPackage == nullptr!" : "根网接口初始化失败!"));
            throw InternalErrorCode::ROOTNET_CPACKAGEOBJ_INITIALIZATION_FAILURE;
        }
        else
        {
            char strRet[CHAR_MEDIAN_SIZE];
            if (login(strRet, pPkg_) != Success)
            {
                throw InternalErrorCode::ROOTNET_LOGIN_FAILURE;
            }
        }

        auto ids = queryAllStockCodes(pPkg_);
        string seperator;
        stringstream ss;
        for (auto& id : ids)
        {
            if (id.second != "510050" && id.second != "159901" && id.second != "159919") continue;
            Instrument instrument = getStockInfo(pPkg_, id.second, id.first);
            if (instrument.instrumentId[0] == '\0')
                continue;
            LOG4CPLUS_DEBUG(_logger, "Get stock instrument:" << toString(instrument));
            result.push_back(instrument);
        }
        auto options = getAllOptionsInfo(pPkg_);
        for (Instrument& instrument : options)
        {
            result.push_back(instrument);
        }
        for_each(result.begin(), result.end(), [](Instrument& ins){ins.platformId = ROOTNET;});
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "根网下载合约信息发生异常,异常信息i:" << e.what());
        if (pPkg_ != nullptr)
        {
            pPkg_->UnInit();
            pPkg_->ReleaseInstance();
        }
        throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "根网下载合约信息发生异常！");
        if (pPkg_ != nullptr)
        {
            pPkg_->UnInit();
            pPkg_->ReleaseInstance();
        }
        throw InternalErrorCode::ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE;
    }
    return result;
}

// 允许抛异常，由外层start函数处理
// 只被start函数调用
void RootnetService::startListeningTradesOrders()
{
    jint ret = JNIManager::getInstance().initialize();
    if (ret != JNI_OK)
    {
        LOG4CPLUS_ERROR(_logger, "委托回报监听线程无法启动！无法初始化JVM!");
        throw InternalErrorCode::JVM_INITIALIZATION_FAILURE;
    }
    LOG4CPLUS_INFO(_logger, "JVM启动成功！");
    ret = JNIManager::getInstance().registerCallback();
    if (ret != JNI_OK)
    {
        LOG4CPLUS_ERROR(_logger, "委托回报监听线程无法启动！无法注册回调函数!");
        throw InternalErrorCode::JAVA_CALLBACK_REGISTRATION_FAILURE;
    }
    LOG4CPLUS_INFO(_logger, "回调函数注册成功！");
    ret = JNIManager::getInstance().startJava();
    if (ret != JNI_OK)
    {
        LOG4CPLUS_ERROR(_logger, "委托回报监听线程无法启动！无法启动Java程序StartListener!");
        throw InternalErrorCode::JAVA_GENERAL_ERROR;
    }
    LOG4CPLUS_INFO(_logger, "Java程序StartListener启动成功！");
    LOG4CPLUS_INFO(_logger, "监听线程启动成功！");
}

// 不允许抛异常，异常可能是
//     1. 根网初始化或登录不成功
//     2. 根网销毁不成功
//     3. _orderQueue操作异常，此情况应很少发生，若发生则比较严重，程序不应再继续
//  只被start函数调用
void RootnetService::processSendingOrders(int k)
{
    char retStr[CHAR_MEDIAN_SIZE];
    CPackage *pPkg_ = nullptr;
    try
    {
        int retry = 0;
        while (retry++ <= MAX_LOGGING_RETRIES && pPkg_ == nullptr) pPkg_ = CPackage::CreateInstance();
        if(pPkg_ == nullptr)
        {
            LOG4CPLUS_ERROR(_logger, "根网服务第" << k << "个下单线程无法启动根网！CPackage对象初始化失败！本线程已终止！");
            return;
        }
        retry = 0;
        bool flag = pPkg_->Init();
        while (retry++ <= MAX_LOGGING_RETRIES && flag == false) flag = pPkg_->Init();
        if (flag == false)
        {
            LOG4CPLUS_ERROR(_logger, "根网服务第" << k << "个下单线程无法启动！Init失败！本线程已终止！");
            pPkg_->ReleaseInstance();
            return;
        }
        retry = 0;
        ReturnType result = login(retStr, pPkg_);
        while (retry++ <= MAX_LOGGING_RETRIES && result != Success) flag = login(retStr, pPkg_);
        if (result != Success)
        {
            LOG4CPLUS_ERROR(_logger, "根网服务第" << k << "个下单线程无法启动根网！根网登陆失败！本线程终止！");
            pPkg_->UnInit();
            pPkg_->ReleaseInstance();
            return;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网服务第" << k << "个下单线程无法启动根网！原因未知！");
        try
        {
            pPkg_->UnInit();
            pPkg_->ReleaseInstance();
        }
        catch(...)
        {
        }
        return;
    }
    LOG4CPLUS_ERROR(_logger, "根网服务第" << k << "个下单线程根网启动成功！");
    _liveThreads++;
    try
    {
        while (_runningFlags[k] == true)
        {
            OrderQuote orderQuote;
            if (_riskControlModule.dequeue(orderQuote))
            {
                visit([this, pPkg_](auto&& arg1){processOrderQuote(arg1, pPkg_);}, orderQuote);
            }
            this_thread::sleep_for(chrono::microseconds(10));
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网服务第#" << k << "个下单线程出错！本线程将终止！");
    }
    _liveThreads--;
    try
    {
        LOG4CPLUS_INFO(_logger, "根网服务第" << k << "线程开始释放资源……");
        if (pPkg_ != nullptr)
        {
            pPkg_->UnInit();
            pPkg_->ReleaseInstance();
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "#" << k << " 释放资源时出错！本线程终止！");
    }
    LOG4CPLUS_INFO(_logger, "根网服务第" << k << "个下单线程已终止！");
}

ReturnType RootnetService::sendQuote(Quote const& quote_)
{
    if (!_riskControlModule.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "SendQuote插入自成交检查队列成功：" << quote_);
    return Success;
}

ReturnType RootnetService::deleteQuote(Quote const& quote_)
{
    if (!_riskControlModule.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
    LOG4CPLUS_INFO(_logger, "DeleteQuote插入撤单队列成功：" << quote_);
    return Success;
}
ReturnType RootnetService::deleteFuturesOrder(Order &order_, CPackage *pPkg_, Instrument const& instrument_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("20100031");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //设置券商分配给每种接入方式的委托方式
            //pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            //pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            //pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置报单操作类型
            pPkg_->SetValue(1, "actionFlag", "DELETE");

            pPkg_->SetValue(1, "contractNum", order_.orderId);
            //设置市场代码和合同序号
            switch(order_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "Y");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown Exchange:" << order_.exchangeId);
                    break;
            }
            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "撤单交互失败:" << order_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                //后台返回业务处理失败, 获取错误代码,错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "撤单交互失败[" << order_.orderId << "]:" << order_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0,"recordCnt"));
            for (int I = 1; I <= numRet; I++)
            {
                //获取返回的合同号
                int contractNo = atoi(pPkg_->GetValue(I, "contractNum")); //合同序号
                LOG4CPLUS_INFO(_logger, "撤单成功, 撤单合同号:" << contractNo << ", 对应报单合同号: " << order_.orderId);
            }
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网撤单发生异常！");
        return DeletingOrderFailure;
    }
}
ReturnType RootnetService::deleteFuturesQuote(Quote &quote_, CPackage *pPkg_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("20100031");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //设置券商分配给每种接入方式的委托方式
            //pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            //pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            //pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置报单操作类型
            pPkg_->SetValue(1, "actionFlag", "DELETE");

            QuoteIdType validQuoteId;
            if (quote_.bidVolumeTotal == 0)
            {
                strcpy(validQuoteId, quote_.askOrderId);
            }
            else
            {
                strcpy(validQuoteId, quote_.bidOrderId);
            }
            pPkg_->SetValue(1, "contractNum", validQuoteId);
            //设置市场代码
            switch(quote_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "Y");
                    break;
                default:
                    break;
            }

            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(quote_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "撤单交互失败:" << quote_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                //后台返回业务处理失败, 获取错误代码,错误信息
                auto errorCode = atoi(pPkg_->GetValue(0, "errorCode"));
                switch(errorCode)
                {
                    case 2060440:
                    case 2060450:
                        sprintf(quote_.errorMessage, "[%d]%s", errorCode, "Already CanceledOrFilled");
                        break;
                    default:
                        sprintf(quote_.errorMessage, "[%d]%s", errorCode, pPkg_->GetValue(0, "failinfo"));
                        break;
                }
                LOG4CPLUS_ERROR(_logger, "撤单交互失败[" << validQuoteId << "]:" << quote_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0,"recordCnt"));
            for (int I = 1; I <= numRet; I++)
            {
                //获取返回的合同号
                int contractNo = atoi(pPkg_->GetValue(I, "contractNum")); //合同序号
                LOG4CPLUS_INFO(_logger, "撤单成功, 撤单合同号:" << contractNo << ", 对应报单合同号: " << quote_.quoteId);
            }
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网撤单发生异常！");
        return DeletingOrderFailure;
    }
}
ReturnType RootnetService::sendFuturesOrder(Order& order_, CPackage *pPkg_, Instrument const& instrument_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            int minTickMultiplier = instrument_.minTickMultiplier;
            char qtyStr[CHAR_SMALL_SIZE];
            char prStr[CHAR_SMALL_SIZE];

            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("20100030");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //第一腿
            //设置券商分配给每种接入方式的委托方式
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置证券货币
            pPkg_->SetValue(1, "currencyId", "00");
            //设置期权业务标识
            pPkg_->SetValue(1, "businessMark", "OTO");
            //设置证券代码
            pPkg_->SetValue(1, "stkId", order_.instrumentId.c_str());
            //设置委托类型固定为限价单
            pPkg_->SetValue(1, "F_orderPriceType", ORDER_TYPE_NAMES[order_.orderType]);
            //设置成交时效
            pPkg_->SetValue(1, "F_MatchCondtion", MATCH_CONDITION_NAMES[order_.matchCondition]);
            //设置备兑标签
            pPkg_->SetValue(1, "coveredFlag", "0");
            //设置买卖方向
            switch(order_.longShort)
            {
                case LONG_:
                    pPkg_->SetValue(1, "bsFlag", "B");
                    break;
                case SHORT_:
                    pPkg_->SetValue(1, "bsFlag", "S");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown long/short for order[" << order_.orderId << "]");
                    return SendingOrderFailure;
                    break;
            }

            //设置市场代码
            switch(order_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "Y");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Exchange not supported for order order");
                    return SendingOrderFailure;
                    break;
            }
            //设置开平标志 TODO: Use pos to determin open or close
            switch(order_.openClose)
            {
                case OPEN:
                    pPkg_->SetValue(1, "F_offsetFlag", "OPEN");
                    break;
                case CLOSE:
                    pPkg_->SetValue(1, "F_offsetFlag", "CLOSE");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "OpenClose Type not supported:" << OPEN_CLOSE_NAMES[order_.openClose]);
                    break;
            }
            //设置委托数量
            SPRINTF(qtyStr, "%d", order_.volumeOriginalTotal);
            pPkg_->SetValue(1 ,"orderQty", qtyStr);
            //设置委托价格
            SPRINTF(prStr, "%0.4f", static_cast<double>(order_.orderPrice) / minTickMultiplier);
            pPkg_->SetValue(1, "futureOrderPrice", prStr);


            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单交互失败:" << order_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单处理失败:" << order_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
            if (numRet != 1)
            {
                // TODO: SEND OUT
                LOG4CPLUS_FATAL(_logger, "下单成功但返回记录数(" << numRet << ")不为1...");
                return TooManyRecords;
            }
            strcpy(order_.orderId, pPkg_->GetValue(1, "contractNum")); //合同序号
            LOG4CPLUS_INFO(_logger, "下单成功！合同号: " << order_.orderId);
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网下单发生异常！");
        return SendingOrderFailure;
    }
}
ReturnType RootnetService::sendFuturesQuote(Quote& quote_, CPackage *pPkg_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            char qtyStr[CHAR_SMALL_SIZE];
            char prStr[CHAR_SMALL_SIZE];
            auto instruments = InstrumentManager::getInstance().getInstruments();
            int minTickMultiplier = instruments[hashInstrumentId(quote_.instrumentId)].minTickMultiplier;

            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("20100030");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","2");

            //第一腿
            //设置券商分配给每种接入方式的委托方式
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置证券货币
            pPkg_->SetValue(1, "currencyId", "00");
            //设置期权业务标识
            pPkg_->SetValue(1, "businessMark", "OTO");
            //设置订单来源
            pPkg_->SetValue(1, "orderSource", "502"); //期权做市连续报价双边
            //设置委托类型固定为限价单
            pPkg_->SetValue(1, "F_orderPriceType", "LIMIT");
            //设置成交时效
            pPkg_->SetValue(1, "F_MatchCondtion", "GFD");
            //设置备兑标签
            pPkg_->SetValue(1, "coveredFlag", "0");
            //设置买卖方向
            pPkg_->SetValue(1, "bsFlag", "B");

            //设置证券代码
            pPkg_->SetValue(1, "stkId", quote_.instrumentId.c_str());
            //设置市场代码
            switch(quote_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "Y");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Exchange not supported for quote order");
                    return SendingOrderFailure;
                    break;
            }
            //设置开平标志 TODO: Use pos to determin open or close
            switch(quote_.bidOpenClose)
            {
                case OPEN:
                    pPkg_->SetValue(1, "F_offsetFlag", "OPEN");
                    break;
                case CLOSE:
                    pPkg_->SetValue(1, "F_offsetFlag", "CLOSE");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "OpenClose Type not supported:" << OPEN_CLOSE_NAMES[quote_.bidOpenClose]);
                    break;
            }
            //设置委托数量
            SPRINTF(qtyStr, "%d", quote_.bidVolumeOriginalTotal);
            pPkg_->SetValue(1 ,"orderQty", qtyStr);
            //设置委托价格
            SPRINTF(prStr, "%0.4f", static_cast<double>(quote_.bidOrderPrice) / minTickMultiplier);
            pPkg_->SetValue(1, "futureOrderPrice", prStr);

            //第二腿
            //设置券商分配给每种接入方式的委托方式
            pPkg_->SetValue(2, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(2, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(2, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            pPkg_->SetValue(2,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            pPkg_->SetValue(2, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(2, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(2, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置证券货币
            pPkg_->SetValue(2, "currencyId", "00");
            //设置期权业务标识
            pPkg_->SetValue(2, "businessMark", "OTO");
            //设置订单来源
            pPkg_->SetValue(2, "orderSource", "502"); //期权做市连续报价双边
            //设置委托类型固定为限价单
            pPkg_->SetValue(2, "F_orderPriceType", "LIMIT");
            //设置成交时效
            pPkg_->SetValue(2, "F_MatchCondtion", "GFD");
            //设置备兑标签
            pPkg_->SetValue(2, "coveredFlag", "0");
            //设置买卖方向
            pPkg_->SetValue(2, "bsFlag", "S");

            //设置证券代码
            pPkg_->SetValue(2, "stkId", quote_.instrumentId.c_str());
            //设置市场代码
            switch(quote_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(2, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(2, "exchId", "Y");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Exchange not supported for quote order");
                    return SendingOrderFailure;
                    break;
            }

            switch(quote_.askOpenClose)
            {
                case OPEN:
                    pPkg_->SetValue(2, "F_offsetFlag", "OPEN");
                    break;
                case CLOSE:
                    pPkg_->SetValue(2, "F_offsetFlag", "CLOSE");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "OpenClose Type not supported:" << OPEN_CLOSE_NAMES[quote_.askOpenClose]);
                    break;
            }
            //设置委托数量
            SPRINTF(qtyStr, "%d", quote_.askVolumeOriginalTotal);
            pPkg_->SetValue(2 ,"orderQty", qtyStr);
            //设置委托价格
            SPRINTF(prStr, "%0.4f", static_cast<double>(quote_.askOrderPrice) / minTickMultiplier);
            pPkg_->SetValue(2, "futureOrderPrice", prStr);


            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(quote_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单交互失败:" << quote_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                sprintf(quote_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单处理失败:" << quote_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
            if (numRet != 2)
            {
                // TODO: SEND OUT
                LOG4CPLUS_ERROR(_logger, "FATAL ERROR!下单成功但返回记录数(" << numRet << ")不为2！");
                return TooManyRecords;
            }
            strcpy(quote_.bidOrderId, pPkg_->GetValue(1, "contractNum")); //合同序号
            LOG4CPLUS_INFO(_logger, "Bid下单成功！合同号: " << quote_.bidOrderId);

            strcpy(quote_.askOrderId, pPkg_->GetValue(2, "contractNum")); //合同序号
            LOG4CPLUS_INFO(_logger, "Ask下单成功！合同号: " << quote_.askOrderId);

            strcpy(quote_.quoteId, quote_.bidOrderId);
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网下单发生异常！");
        return SendingOrderFailure;
    }
}

ReturnType RootnetService::sendSingleSideFuturesQuote(Quote& quote_, LongShort longShort_, CPackage *pPkg_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            char qtyStr[CHAR_SMALL_SIZE];
            char prStr[CHAR_SMALL_SIZE];
            auto instruments = InstrumentManager::getInstance().getInstruments();
            int minTickMultiplier = instruments[hashInstrumentId(quote_.instrumentId)].minTickMultiplier;

            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("20100030");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //第一腿
            //设置券商分配给每种接入方式的委托方式
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            //设置股东代码
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_OPTION_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置证券货币
            pPkg_->SetValue(1, "currencyId", "00");
            //设置期权业务标识
            pPkg_->SetValue(1, "businessMark", "OTO");
            //设置订单来源
            pPkg_->SetValue(1, "orderSource", "503"); //期权做市连续报价双边
            //设置委托类型固定为限价单
            pPkg_->SetValue(1, "F_orderPriceType", "LIMIT");
            //设置成交时效
            pPkg_->SetValue(1, "F_MatchCondtion", "GFD");
            //设置备兑标签
            pPkg_->SetValue(1, "coveredFlag", "0");
            
            //设置证券代码
            pPkg_->SetValue(1, "stkId", quote_.instrumentId.c_str());
            //设置市场代码
            switch(quote_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "X");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "Y");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Exchange not supported for quote order");
                    return SendingOrderFailure;
                    break;
            }
            switch(longShort_)
            {
                case LONG_:
                    pPkg_->SetValue(1, "bsFlag", "B");
                    //设置开平标志 TODO: Use pos to determin open or close
                    switch(quote_.bidOpenClose)
                    {
                        case OPEN:
                            pPkg_->SetValue(1, "F_offsetFlag", "OPEN");
                            break;
                        case CLOSE:
                            pPkg_->SetValue(1, "F_offsetFlag", "CLOSE");
                            break;
                        default:
                            LOG4CPLUS_ERROR(_logger, "OpenClose Type not supported:" << OPEN_CLOSE_NAMES[quote_.bidOpenClose]);
                            break;
                    }
                    //设置委托数量
                    SPRINTF(qtyStr, "%d", quote_.bidVolumeOriginalTotal);
                    pPkg_->SetValue(1 ,"orderQty", qtyStr);
                    //设置委托价格
                    SPRINTF(prStr, "%0.4f", static_cast<double>(quote_.bidOrderPrice) / minTickMultiplier);
                    pPkg_->SetValue(1, "futureOrderPrice", prStr);
                    break;
                case SHORT_:
                    pPkg_->SetValue(1, "bsFlag", "S");
                    switch(quote_.askOpenClose)
                    {
                        case OPEN:
                            pPkg_->SetValue(1, "F_offsetFlag", "OPEN");
                            break;
                        case CLOSE:
                            pPkg_->SetValue(1, "F_offsetFlag", "CLOSE");
                            break;
                        default:
                            LOG4CPLUS_ERROR(_logger, "OpenClose Type not supported:" << OPEN_CLOSE_NAMES[quote_.askOpenClose]);
                            break;
                    }
                    //设置委托数量
                    SPRINTF(qtyStr, "%d", quote_.askVolumeOriginalTotal);
                    pPkg_->SetValue(1 ,"orderQty", qtyStr);
                    //设置委托价格
                    SPRINTF(prStr, "%0.4f", static_cast<double>(quote_.askOrderPrice) / minTickMultiplier);
                    pPkg_->SetValue(1, "futureOrderPrice", prStr);
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown LongShort...");
                    return SendingOrderFailure;
            }


            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(quote_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单交互失败:" << quote_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                sprintf(quote_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单处理失败:" << quote_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
            if (numRet != 1)
            {
                // TODO: SEND OUT
                LOG4CPLUS_ERROR(_logger, "FATAL ERROR!下单成功但返回记录数(" << numRet << ")不为1！");
                return TooManyRecords;
            }
            switch(longShort_)
            {
                case LONG_:
                    strcpy(quote_.bidOrderId, pPkg_->GetValue(1, "contractNum")); //合同序号
                    LOG4CPLUS_INFO(_logger, "Bid下单成功！合同号: " << quote_.bidOrderId);
                    strcpy(quote_.quoteId, quote_.bidOrderId);
                    break;
                case SHORT_:
                    strcpy(quote_.askOrderId, pPkg_->GetValue(1, "contractNum")); //合同序号
                    LOG4CPLUS_INFO(_logger, "Ask下单成功！合同号: " << quote_.askOrderId);
                    strcpy(quote_.quoteId, quote_.askOrderId);
                    break;
                default:
                    return SendingOrderFailure;
            }
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网下单发生异常！");
        return SendingOrderFailure;
    }
}


void RootnetService::enqueuePriceTableUpdate(Order const& order_)
{
    _riskControlModule.enqueue(order_);
}

void RootnetService::enqueuePriceTableUpdate(Quote const& quote_)
{
    _riskControlModule.enqueue(quote_);
}

void RootnetService::processOrderQuote(Order & order_, CPackage* pPkg_)
{
    switch (order_.orderStatus)
    {
        case PENDING_DELETE:
            {
                ReturnType returnType = deleteOrder(order_, pPkg_);
                if (returnType != Success)
                {
                    order_.orderStatus = DELETE_FAILED;
                    LOG4CPLUS_ERROR(_logger, "根网撤单失败！准备插入Delete Failed回报！" << order_);
                    OrderService::getInstance().pushOrder(order_);
                    _riskControlModule.enqueue(order_);
                }
                else
                {
                    LOG4CPLUS_INFO(_logger, "根网撤单成功！" << order_);
                }
            }
            break;
        case PENDING_ADD:
            {
                ReturnType returnType = sendOrder(order_, pPkg_);
                if (returnType == Success)
                {
                    // 成功后须将根网的合同号填入instrument中
                    LOG4CPLUS_INFO(_logger, "根网下单成功！" << order_);
                    OrderService::getInstance().updateOrderId(order_);
                }
                else
                {
                    order_.orderStatus = INSERT_FAILED;
                    LOG4CPLUS_ERROR(_logger, "根网下单失败！准备插入Insert Failed回报！" << order_);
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
            LOG4CPLUS_ERROR(_logger, "Wrong order status for sending to exchange....");
            break;
    }
}
void RootnetService::processOrderQuote(Quote & quote_, CPackage* pPkg_)
{
    switch (quote_.quoteStatus)
    {
        case PENDING_DELETE:
            {
                // 根网的合同号虽是数字，但根网内部作字符串处理，故前置的0不可以省略
                ReturnType returnType = deleteFuturesQuote(quote_, pPkg_);
                if (returnType != Success)
                {
                    quote_.quoteStatus = DELETE_FAILED;
                    quote_.bidOrderStatus = DELETE_FAILED;
                    quote_.askOrderStatus = DELETE_FAILED;
                    LOG4CPLUS_ERROR(_logger, "根网撤单失败！准备插入Delete Failed回报！" << quote_);
                    QuoteService::getInstance().pushQuote(quote_);
                    _riskControlModule.enqueue(quote_);
                }
                else
                {
                    LOG4CPLUS_INFO(_logger, "根网撤单成功！" << quote_);
                }
            }
            break;
        case PENDING_ADD:
            {
                ReturnType returnType = SendingOrderFailure;
                if (quote_.bidVolumeOriginalTotal != 0 && quote_.askVolumeOriginalTotal != 0)
                {
                    returnType = sendFuturesQuote(quote_, pPkg_);
                }
                else if (quote_.bidVolumeOriginalTotal != 0)
                {
                    returnType = sendSingleSideFuturesQuote(quote_, LONG_, pPkg_);
                }
                else if (quote_.askVolumeOriginalTotal != 0)
                {
                    returnType = sendSingleSideFuturesQuote(quote_, SHORT_, pPkg_);
                }
                else
                {
                    LOG4CPLUS_ERROR(_logger, "Both sides of quote invalid...Quote=[" << quote_ << "]");
                    strcpy(quote_.errorMessage, "Zero Volume on both sides.");
                    returnType = SendingOrderFailure;
                }
                if (returnType == Success)
                {
                    LOG4CPLUS_INFO(_logger, "根网下单成功！" << quote_);
                    QuoteService::getInstance().updateQuoteId(quote_);
                }
                else
                {
                    quote_.quoteStatus = INSERT_FAILED;
                    quote_.bidOrderStatus = INSERT_FAILED;
                    quote_.askOrderStatus = INSERT_FAILED;
                    LOG4CPLUS_ERROR(_logger, "根网Quote下单失败！准备插入Insert Failed回报！" << quote_);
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
ReturnType RootnetService::deleteStockOrder(Order &order_, CPackage *pPkg_, Instrument const& instrument_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("00100110");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //设置券商分配给每种接入方式的委托方式
            //pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            //pPkg_->SetValue(1,"acctId", ROOTNET_OPTION_ACCOUNT_ID);
            pPkg_->SetValue(1,"acctId", ROOTNET_STOCK_ACCOUNT_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_STOCK_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置报单操作类型
            pPkg_->SetValue(1, "actionFlag", "DELETE");

            pPkg_->SetValue(1, "contractNum", order_.orderId);
            //设置市场代码和合同序号
            switch(order_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "0");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "1");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown Exchange:" << order_.exchangeId);
                    break;
            }
            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "撤单交互失败:" << order_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                //后台返回业务处理失败, 获取错误代码,错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "撤单交互失败[" << order_.orderId << "]:" << order_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0,"recordCnt"));
            for (int I = 1; I <= numRet; I++)
            {
                //获取返回的合同号
                int completeNum = atoi(pPkg_->GetValue(I, "completeNum")); //合同序号
                if (completeNum > 0)
                    LOG4CPLUS_INFO(_logger, "现货撤单成功, 笔数:" << completeNum << ", 对应报单合同号: " << order_.orderId);
                else
                    return DeletingOrderFailure;
            }
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网撤单发生异常！");
        return DeletingOrderFailure;
    }
}
ReturnType RootnetService::sendStockOrder(Order& order_, CPackage *pPkg_, Instrument const& instrument_)
{
    try
    {
        if (pPkg_ != nullptr)
        {
            int minTickMultiplier = instrument_.minTickMultiplier;
            char qtyStr[CHAR_SMALL_SIZE];
            char prStr[CHAR_SMALL_SIZE];

            //清空发送请求包
            pPkg_->ClearSendPackage();
            //设置请求功能号(普通买卖委托)
            pPkg_->SetFunctionCode("00100030");
            //设置包头flag
            pPkg_->SetFlags(0);
            //设定SerialNo
            pPkg_->SetSerialno("00000000");
            //设置请求记录数
            pPkg_->SetValue(0,"recordCnt","1");

            //第一腿
            //设置券商分配给每种接入方式的委托方式
            pPkg_->SetValue(1, "optMode", ROOTNET_OPT_MODE);
            //设置柜员代码
            pPkg_->SetValue(1, "optId", ROOTNET_OPT_ID);
            //设置柜员密码
            pPkg_->SetValue(1, "optPwd", ROOTNET_PASSWORD);
            //设置资金帐号
            pPkg_->SetValue(1,"acctId", ROOTNET_STOCK_ACCOUNT_ID);
            //设置股东代码
            pPkg_->SetValue(1, "regId", ROOTNET_REG_ID);
            //设置登录Mac地址
            pPkg_->SetValue(1, "permitMac", "0A0027000011");
            //设置交易密码
            pPkg_->SetValue(1, "tradePwd",ROOTNET_STOCK_ACCOUNT_PASSWORD);
            /****************************************************/

            //设置证券代码
            pPkg_->SetValue(1, "stkId", order_.instrumentId.c_str());
            //设置买卖方向
            switch(order_.longShort)
            {
                case LONG_:
                    pPkg_->SetValue(1, "orderType", "B");
                    break;
                case SHORT_:
                    pPkg_->SetValue(1, "orderType", "S");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Unknown long/short for order[" << order_.orderId << "]");
                    return SendingOrderFailure;
                    break;
            }

            //设置市场代码
            switch(order_.exchangeId)
            {
                case SSE:
                    pPkg_->SetValue(1, "exchId", "0");
                    break;
                case SZSE:
                    pPkg_->SetValue(1, "exchId", "1");
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger, "Exchange not supported for order order");
                    return SendingOrderFailure;
                    break;
            }
            //设置开平标志 TODO: Use pos to determin open or close
            //设置委托数量
            sprintf(qtyStr, "%d", order_.volumeOriginalTotal);
            pPkg_->SetValue(1 ,"orderQty", qtyStr);
            //设置委托价格
            sprintf(prStr, "%0.4f", static_cast<double>(order_.orderPrice) / minTickMultiplier);
            pPkg_->SetValue(1, "orderPrice", prStr);


            //和网关交互
            if(!pPkg_->ExchangeMessage())
            {
                //交互失败, 获取错误代码, 错误信息
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单交互失败:" << order_.errorMessage);
                return ExchangeMessageFailure;
            }

            //获取成功失败标志
            string strSucc = pPkg_->GetValue(0, "successFlg");
            if(strSucc.compare("0") != 0)
            {
                sprintf(order_.errorMessage, "[%s]%s", pPkg_->GetValue(0, "errorCode"), pPkg_->GetValue(0, "failinfo"));
                LOG4CPLUS_ERROR(_logger, "下单处理失败:" << order_.errorMessage);
                return OperationFailure;
            }

            //处理成功, 获取返回参数
            //获取返回的记录数
            int numRet = atoi(pPkg_->GetValue(0, "recordCnt"));
            if (numRet != 1)
            {
                // TODO: SEND OUT
                LOG4CPLUS_FATAL(_logger, "下单成功但返回记录数(" << numRet << ")不为1...");
                return TooManyRecords;
            }
            strcpy(order_.orderId, pPkg_->GetValue(1, "contractNum")); //合同序号
            LOG4CPLUS_INFO(_logger, "下单成功！合同号: " << order_.orderId);
            return Success;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "登陆调用失败！CPackage == nullptr!");
            return NoCPackageObj;
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "根网下单发生异常！");
        return SendingOrderFailure;
    }
}
ReturnType RootnetService::sendOrder(Order& order_, CPackage *pPkg_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto instrumentIndex = hashInstrumentId(order_.instrumentId);
    if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
    {
        strcpy(order_.errorMessage, "Unknown instrument");
        return SendingOrderFailure;
    }
    auto &instrument = instruments[instrumentIndex];
    switch(instrument.instrumentType)
    {
        case InstrumentType::Options:
        case InstrumentType::Futures:
            return sendFuturesOrder(order_, pPkg_, instrument);
        case InstrumentType::Stock:
        case InstrumentType::ETF:
            return sendStockOrder(order_, pPkg_, instrument);
        default:
            strcpy(order_.errorMessage, "InstrumentType not supported");
            return SendingOrderFailure;
    }
}
ReturnType RootnetService::deleteOrder(Order& order_, CPackage *pPkg_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto instrumentIndex = hashInstrumentId(order_.instrumentId);
    if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
    {
        strcpy(order_.errorMessage, "Unknown instrument");
        return DeletingOrderFailure;
    }
    auto &instrument = instruments[instrumentIndex];
    switch(instrument.instrumentType)
    {
        case InstrumentType::Options:
        case InstrumentType::Futures:
            return deleteFuturesOrder(order_, pPkg_, instrument);
        case InstrumentType::Stock:
        case InstrumentType::ETF:
            return deleteStockOrder(order_, pPkg_, instrument);
        default:
            strcpy(order_.errorMessage, "InstrumentType not supported");
            return DeletingOrderFailure;
    }
}
