#include "MarketDataSourceDceLevel2.h"
#include "../functions.h"
#include "../datatypes.h"
#include "../ClientService.h"
#include <sstream>

using namespace std;

MarketDataSourceDceLevel2::MarketDataSourceDceLevel2() :
	_pDCELevel2API(nullptr), _isLevel2LoggedIN(false), _isLevel2Connected(false)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	_marketDataLogger = log4cplus::Logger::getInstance(stringToTString("MarketDataRecords"));
}

void MarketDataSourceDceLevel2::initLevel2()
{
    LOG4CPLUS_INFO(_logger, "开始初始化大商所Level2行情...");
    
    if(_pDCELevel2API != nullptr) releaseLevel2();
    
    _pDCELevel2API = NEW_CONNECTOR();
    
	//1 TCP方式
    if(0 != _pDCELevel2API->Connect((char*)_config.addr.c_str(), (DFITC_L2::DFITCL2Spi*)this, 1))
    {
        LOG4CPLUS_ERROR(_logger, "连接大商所Level2服务行情接口时出错");
    }
}

void MarketDataSourceDceLevel2::releaseLevel2()
{
    try
    {
        if(_isLevel2LoggedIN)
        {
            struct DFITC_L2::DFITCUserLogoutField data;
            STRCPY(data.AccountID, _config.username.c_str());
            int ret = _pDCELevel2API->ReqUserLogout(&data);
            if(0 != ret)
            {
                LOG4CPLUS_ERROR(_logger, "大商所Level2行情登出失败-发送登出请求失败。");
            }
            else
            {
                LOG4CPLUS_INFO(_logger, "大商所Level2行情登出请求已发送。");
            }
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "不用登出大商所Level2行情-未登录行情。");
        }
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "无法注销行情服务（内存可能会有所泄漏）！原因：" << e.what());
        _pDCELevel2API = nullptr;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "无法注销行情服务（内存可能会有所泄漏）！原因未知！");
        _pDCELevel2API = nullptr;
    }
}

int MarketDataSourceDceLevel2::startHQ(const MarketDataConfig& config)
{
	_config = config;
	initLevel2();
	return 0;
}

int MarketDataSourceDceLevel2::stopHQ()
{
	releaseLevel2();
	return 0;
}

int MarketDataSourceDceLevel2::subsMarketData(char *ppInstrumentID[], int nCount)
{
	int succ = 0;
	if(nullptr != _pDCELevel2API && _isLevel2LoggedIN)
	{
		succ = _pDCELevel2API->SubscribeMarketData(ppInstrumentID, nCount);
		if(0 != succ)
		{
			LOG4CPLUS_ERROR(_logger, "subsMarketData 大商所Level2行情订阅失败-发送连接请求失败");
		}
	}
	return succ;
}

int MarketDataSourceDceLevel2::unsubsMarketData(char *ppInstrumentID[], int nCount)
{
	int succ = 0;
	if(nullptr != _pDCELevel2API && _isLevel2LoggedIN)
	{
		succ = _pDCELevel2API->UnSubscribeMarketData(ppInstrumentID, nCount);
		if(0 != succ)
		{
			LOG4CPLUS_ERROR(_logger, "unsubsMarketData 大商所Level2行情取消订阅失败-发送连接请求失败");
		}
	}
	return succ;
}

int MarketDataSourceDceLevel2::subsRequestForQuote(char *ppInstrumentID[], int nCount)
{
	return 0;
}

int MarketDataSourceDceLevel2::unsubsRequestForQuote(char *ppInstrumentID[], int nCount)
{
	return 0;
}

//以下是大商所Level2行情的接口实现
void MarketDataSourceDceLevel2::OnConnected()
{
    try
    {
		LOG4CPLUS_INFO(_logger, "大商所Level2行情连接成功,开始用户登录:" << _config.username);
        _isLevel2Connected = true;
        struct DFITC_L2::DFITCUserLoginField data;
        STRCPY(data.accountID, _config.username.c_str());
        STRCPY(data.passwd,    _config.passwd.c_str());
        _pDCELevel2API->ReqUserLogin(&data);
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "大商所Level2行情登录出错！原因未知！");
    }
}

void MarketDataSourceDceLevel2::OnDisconnected(int pReason)
{
	string errorMsg = "";
    switch(pReason)
    {
    case 1:
		errorMsg = "心跳超时";
        break;
    case 2:
		errorMsg = "网络断开";
        break;
    case 3:
		errorMsg = "收到错误报文";
        break;
    case 4:
		errorMsg = "实例销毁";
        break;
    case 5:
		errorMsg = "发送报文过长";
        break;
    case 6:
		errorMsg = "内部错误";
        break;
    default:
        break;
    }

    _isLevel2Connected = false;

	LOG4CPLUS_ERROR(_logger, "大商所Level2行情连接断开: errorCode=" << pReason << ", errorMessage=" << errorMsg);
	cout << "大商所Level2行情连接断开: errorCode=" << pReason << ", errorMessage=" << errorMsg << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void MarketDataSourceDceLevel2::OnRspUserLogin(DFITC_L2::ErrorRtnField* pErrorField)
{
    if(pErrorField->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "大商所Level2行情用户登录错误-" << pErrorField->ErrorMsg);
    }
    else
    {
        _isLevel2LoggedIN = true;
        LOG4CPLUS_INFO(_logger, "大商所Level2行情用户登录成功");
    }
}

void MarketDataSourceDceLevel2::OnRspUserLogout(DFITC_L2::ErrorRtnField* pErrorField)
{
    if(pErrorField->ErrorID)
    {
        LOG4CPLUS_ERROR(_logger, "大商所Level2行情用户登出错误-" << pErrorField->ErrorMsg);
    }
    else
    {
        _isLevel2LoggedIN = false;
        LOG4CPLUS_INFO(_logger, "大商所Level2行情用户登出成功");

        try
        {
            if (_pDCELevel2API != nullptr)
            {
                DELETE_CONNECTOR(_pDCELevel2API);
                _pDCELevel2API = nullptr;
            }
        }
        catch (exception const& e)
        {
            LOG4CPLUS_ERROR(_logger, "无法注销大商所Level2行情服务（内存可能会有所泄漏）！原因：" << e.what());
            _pDCELevel2API = nullptr;
        }
        catch (...)
        {
            LOG4CPLUS_ERROR(_logger, "无法注销大商所Level2行情服务（内存可能会有所泄漏）！原因未知！");
            _pDCELevel2API = nullptr;
        }
    }
}

void MarketDataSourceDceLevel2::OnRspSubscribeMarketData(DFITC_L2::ErrorRtnField* pErrorField)
{
    if (pErrorField->ErrorID)
    {
		LOG4CPLUS_ERROR(_logger, "无法订阅大商所Level2行情,具体错误：" << pErrorField->ErrorMsg);
    }
    else
    {
		LOG4CPLUS_INFO(_logger, "订阅大商所Level2行情成功！");
    }
}

void MarketDataSourceDceLevel2::OnRspUnSubscribeMarketData(DFITC_L2::ErrorRtnField* pErrorField)
{
    if (pErrorField->ErrorID)
    {
		LOG4CPLUS_ERROR(_logger, "无法取消订阅大商所Level2行情，具体错误：" << pErrorField->ErrorMsg);
    }
    else
    {
		LOG4CPLUS_INFO(_logger, "取消订阅大商所Level2行情成功！");
    }
}

void MarketDataSourceDceLevel2::OnHeartBeatLost()
{
    LOG4CPLUS_ERROR(_logger, "大商所二档行情心跳丢失或网络出现问题!");
	cout << "大商所二档行情心跳丢失或网络出现问题!" << endl;
}

void MarketDataSourceDceLevel2::OnBestAndDeep(DFITC_L2::MDBestAndDeep* const pQuote, UINT4 SequenceNo)
{
	if (((SequenceNo + 1) == _bdSequenceNo || _bdSequenceNo == (SequenceNo - 1)) && _bdSequenceNo.has_value())
	{
		LOG4CPLUS_ERROR(_logger, "大商所Level2行情 Sequence break");
	}

	if (!pQuote) return;

	stringstream ss;
	ss << "MDBestAndDeep={"
		<< "Contract" << LEVEL_3_DELIMINATOR << pQuote->Contract << LEVEL_1_DELIMINATOR
		<< "LastPrice" << LEVEL_3_DELIMINATOR << pQuote->LastPrice << LEVEL_1_DELIMINATOR
		<< "MatchTotQty" << LEVEL_3_DELIMINATOR << pQuote->MatchTotQty << LEVEL_1_DELIMINATOR
		<< "Turnover" << LEVEL_3_DELIMINATOR << pQuote->Turnover << LEVEL_1_DELIMINATOR

		<< "BuyQty1" << LEVEL_3_DELIMINATOR << pQuote->BuyQtyOne << LEVEL_1_DELIMINATOR
		<< "BuyPrice1" << LEVEL_3_DELIMINATOR << pQuote->BuyPriceOne << LEVEL_1_DELIMINATOR
		<< "BuyQty2" << LEVEL_3_DELIMINATOR << pQuote->BuyQtyTwo << LEVEL_1_DELIMINATOR
		<< "BuyPrice2" << LEVEL_3_DELIMINATOR << pQuote->BuyPriceTwo << LEVEL_1_DELIMINATOR
		<< "BuyQty3" << LEVEL_3_DELIMINATOR << pQuote->BuyQtyThree << LEVEL_1_DELIMINATOR
		<< "BuyPrice3" << LEVEL_3_DELIMINATOR << pQuote->BuyPriceThree << LEVEL_1_DELIMINATOR
		<< "BuyQty4" << LEVEL_3_DELIMINATOR << pQuote->BuyQtyFour << LEVEL_1_DELIMINATOR
		<< "BuyPrice4" << LEVEL_3_DELIMINATOR << pQuote->BuyPriceFour << LEVEL_1_DELIMINATOR
		<< "BuyQty5" << LEVEL_3_DELIMINATOR << pQuote->BuyQtyFive << LEVEL_1_DELIMINATOR
		<< "BuyPrice5" << LEVEL_3_DELIMINATOR << pQuote->BuyPriceFive << LEVEL_1_DELIMINATOR

		<< "SellQty1" << LEVEL_3_DELIMINATOR << pQuote->SellQtyOne << LEVEL_1_DELIMINATOR
		<< "SellPrice1" << LEVEL_3_DELIMINATOR << pQuote->SellPriceOne << LEVEL_1_DELIMINATOR
		<< "SellQty2" << LEVEL_3_DELIMINATOR << pQuote->SellQtyTwo << LEVEL_1_DELIMINATOR
		<< "SellPrice2" << LEVEL_3_DELIMINATOR << pQuote->SellPriceTwo << LEVEL_1_DELIMINATOR
		<< "SellQty3" << LEVEL_3_DELIMINATOR << pQuote->SellQtyThree << LEVEL_1_DELIMINATOR
		<< "SellPrice3" << LEVEL_3_DELIMINATOR << pQuote->SellPriceThree << LEVEL_1_DELIMINATOR
		<< "SellQty4" << LEVEL_3_DELIMINATOR << pQuote->SellQtyFour << LEVEL_1_DELIMINATOR
		<< "SellPrice4" << LEVEL_3_DELIMINATOR << pQuote->SellPriceFour << LEVEL_1_DELIMINATOR
		<< "SellQty5" << LEVEL_3_DELIMINATOR << pQuote->SellQtyFive << LEVEL_1_DELIMINATOR
		<< "SellPrice5" << LEVEL_3_DELIMINATOR << pQuote->SellPriceFive << LEVEL_1_DELIMINATOR

		<< "FallLimit" << LEVEL_3_DELIMINATOR << pQuote->FallLimit << LEVEL_1_DELIMINATOR
		<< "RiseLimit" << LEVEL_3_DELIMINATOR << pQuote->RiseLimit << LEVEL_1_DELIMINATOR
		<< "GenTime" << LEVEL_3_DELIMINATOR << pQuote->GenTime << LEVEL_1_DELIMINATOR
		<< "OpenInterest" << LEVEL_3_DELIMINATOR << pQuote->OpenInterest
		<< "}";
	LOG4CPLUS_INFO(_marketDataLogger, "OnBestAndDeep: " << ss.str());

	try
	{
		SourceMarketDataDef mktData;

		mktData.instrumentId = pQuote->Contract;

		mktData.bidvolumes[0] = pQuote->BuyQtyOne;
		mktData.bidvolumes[1] = pQuote->BuyQtyTwo;
		mktData.bidvolumes[2] = pQuote->BuyQtyThree;
		mktData.bidvolumes[3] = pQuote->BuyQtyFour;
		mktData.bidvolumes[4] = pQuote->BuyQtyFive;

		mktData.bidprices[0] = pQuote->BuyPriceOne;
		mktData.bidprices[1] = pQuote->BuyPriceTwo;
		mktData.bidprices[2] = pQuote->BuyPriceThree;
		mktData.bidprices[3] = pQuote->BuyPriceFour;
		mktData.bidprices[4] = pQuote->BuyPriceFive;

		mktData.askvolumes[0] = pQuote->SellQtyOne;
		mktData.askvolumes[1] = pQuote->SellQtyTwo;
		mktData.askvolumes[2] = pQuote->SellQtyThree;
		mktData.askvolumes[3] = pQuote->SellQtyFour;
		mktData.askvolumes[4] = pQuote->SellQtyFive;

		mktData.askprices[0] = pQuote->SellPriceOne;
		mktData.askprices[1] = pQuote->SellPriceTwo;
		mktData.askprices[2] = pQuote->SellPriceThree;
		mktData.askprices[3] = pQuote->SellPriceFour;
		mktData.askprices[4] = pQuote->SellPriceFive;

		mktData.lowerLimit = pQuote->FallLimit;
		mktData.upperLimit = pQuote->RiseLimit;

		mktData.preclosePrice = pQuote->LastClose;
		mktData.presettlePrice = pQuote->LastClearPrice;

		mktData.lastprice = pQuote->LastPrice;
		mktData.tradedVolume = pQuote->MatchTotQty;
		mktData.turnover = pQuote->Turnover;

		mktData.lastupdateTime = pQuote->GenTime;

		if (strcmp(pQuote->GenTime, "15:00:01.000") > 0 && strcmp(pQuote->GenTime, "18:00:01.000") < 0 && pQuote->BuyQtyOne == 0 && pQuote->SellQtyOne == 0)
		{
			return;
		}

		if (pMdSourceListener)
		{
			pMdSourceListener->onRtnMarketData(mktData);
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因未知！");
	}
}