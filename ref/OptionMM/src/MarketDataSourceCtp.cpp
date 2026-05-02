#include "MarketDataSourceCtp.h"
#include "../ClientService.h"
#include <sstream>
#include <ctime>
#include <iomanip>
#include <chrono>
#include <string>

using namespace std;

static const int TIMESIZE = strlen("15:05:06");

MarketDataSourceCtp::MarketDataSourceCtp() :
	_pMarketDataAPI(nullptr), _isMdConnected(false), _isMdLoggedIn(false), _requestID(0)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	_marketDataLogger = log4cplus::Logger::getInstance(stringToTString("MarketDataRecords"));
}

#ifdef _USE_CTP_MINI2
void MarketDataSourceCtp::connectMdFront()
#else
void MarketDataSourceCtp::initCTP()
#endif
{
	LOG4CPLUS_INFO(_logger, "开始初始化CTP行情...");

#ifndef _USE_CTP_MINI2
	if (_pMarketDataAPI != nullptr) releaseCTP();
#endif
	_pMarketDataAPI = CThostFtdcMdApi::CreateFtdcMdApi(PATH_OF_LOCAL_FILES, true);
	_pMarketDataAPI->RegisterSpi(this);
	char address[CHAR_MEDIAN_SIZE];
	STRCPY(address, _config.addr.c_str());
	_pMarketDataAPI->RegisterFront(address);
	_pMarketDataAPI->Init();
#ifdef _USE_CTP_MINI2
	while (!_isMdConnected);
#endif
}

#ifdef _USE_CTP_MINI2
void MarketDataSourceCtp::loginMdFront()
{
	CThostFtdcReqUserLoginField requ;
	memset(&requ, 0, sizeof(requ));
	strcpy(requ.BrokerID, COMPANY_ID);
	strcpy(requ.UserID, INVESTOR_ID);
	strcpy(requ.Password, CTP_PASSWORD);
	int ret = _pMarketDataAPI->ReqUserLogin(&requ, _requestID++);
	if (ret != 0)
	{
		LOG4CPLUS_ERROR(_logger, "行情登录失败-发送连接请求失败。");
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "行情登录请求已发送。");
	}
	while (!_isMdLoggedIn);
}
#endif

void MarketDataSourceCtp::releaseCTP()
{
	try
	{
		LOG4CPLUS_INFO(_logger, "releaseCTP开始释放CTP连接");

		if (!_pMarketDataAPI)
		{
			return;
		}

		if (_isMdLoggedIn)
		{
			CThostFtdcUserLogoutField requ;
			memset(&requ, 0, sizeof(requ));
			STRCPY(requ.BrokerID, COMPANY_ID);
			STRCPY(requ.UserID, _config.username.c_str());
			int ret = _pMarketDataAPI->ReqUserLogout(&requ, _requestID++);
			if (ret != 0)
			{
				LOG4CPLUS_ERROR(_logger, "行情登出失败-发送连接请求失败。");
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "行情登出请求已发送。");
			}
		}
		//等待
#ifdef _USE_CTP_MINI2
		while (!_isMdLoggedIn);
#else
		while (_isMdLoggedIn && _isMdConnected)
		{
		}
#endif

		if (_pMarketDataAPI != nullptr)
		{
			_pMarketDataAPI->RegisterSpi(nullptr);
			_pMarketDataAPI->Join();
			_pMarketDataAPI->Release();
			_pMarketDataAPI = nullptr;
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "无法注销行情服务！原因：" << e.what());

		_pMarketDataAPI = nullptr;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "无法注销行情服务！原因未知！");

		_pMarketDataAPI = nullptr;
	}
}

int MarketDataSourceCtp::startHQ(const MarketDataConfig& config)
{
	_config = config;

#ifdef _USE_CTP_MINI2
	connectMdFront();
	loginMdFront();
#else
	initCTP();
#endif

	return 0;
}

int MarketDataSourceCtp::stopHQ()
{
	releaseCTP();

	return 0;
}

int MarketDataSourceCtp::subsMarketData(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (_pMarketDataAPI && _isMdLoggedIn)
	{
		succ = _pMarketDataAPI->SubscribeMarketData(ppInstrumentID, nCount);

		if (succ != 0)
		{
			LOG4CPLUS_ERROR(_logger, "subsMarketData行情订阅失败-发送连接请求失败");
		}
		this_thread::sleep_for(100us);
	}
	return succ;
}

int MarketDataSourceCtp::unsubsMarketData(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (_pMarketDataAPI && _isMdLoggedIn)
	{
		succ = _pMarketDataAPI->UnSubscribeMarketData(ppInstrumentID, nCount);

		if (succ != 0)
		{
			LOG4CPLUS_ERROR(_logger, "unsubsMarketData行情取消订阅失败-发送连接请求失败");
		}
	}
	return succ;
}

int MarketDataSourceCtp::subsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (_pMarketDataAPI && _isMdLoggedIn)
	{
		succ = _pMarketDataAPI->SubscribeForQuoteRsp(ppInstrumentID, nCount);

		if (succ != 0)
		{
			LOG4CPLUS_ERROR(_logger, "subsRequestForQuote订阅询价失败-发送连接请求失败");
		}
	}
	return succ;
}

int MarketDataSourceCtp::unsubsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (_pMarketDataAPI && _isMdLoggedIn)
	{
		succ = _pMarketDataAPI->UnSubscribeForQuoteRsp(ppInstrumentID, nCount);

		if (succ != 0)
		{
			LOG4CPLUS_ERROR(_logger, "UnSubscribeForQuoteRsp取消订阅询价失败-发送连接请求失败");
		}
	}
	return succ;
}

void MarketDataSourceCtp::OnFrontConnected()
{
	try
	{
		LOG4CPLUS_INFO(_logger, "OnFrontConnected 行情前置已连接");
		_isMdConnected = true;

#ifndef _USE_CTP_MINI2
		CThostFtdcReqUserLoginField requ;
		memset(&requ, 0, sizeof(requ));
		STRCPY(requ.BrokerID, COMPANY_ID);
		STRCPY(requ.UserID, _config.username.c_str());
		STRCPY(requ.Password, _config.passwd.c_str());

		int ret = _pMarketDataAPI->ReqUserLogin(&requ, _requestID++);

		if (ret != 0)
		{
			LOG4CPLUS_ERROR(_logger, "行情登录失败-发送连接请求失败");
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "行情登录请求已发送" << _config.username);
		}
#endif
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情前置已连接但登录出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情前置已连接但登录出错！原因未知！");
	}
}

void MarketDataSourceCtp::OnFrontDisconnected(int nReason)
{
	try
	{
		string errorMsg = "";
		switch (nReason)
		{
		case 0x1001:
			errorMsg = "网络读失败";
			break;
		case 0x1002:
			errorMsg = "网络写失败";
			break;
		case 0x2001:
			errorMsg = "接收心跳超时";
			break;
		case 0x2002:
			errorMsg = "发送心跳失败";
			break;
		case 0x2003:
			errorMsg = "收到错误报文";
			break;
		default:
			errorMsg = "Unknown reason";
			break;
		}
		_isMdLoggedIn = false;
		_isMdConnected = false;

		LOG4CPLUS_ERROR(_logger, "ctp行情前置断开: errorCode=" << nReason << ", errorMessage=" << errorMsg);
		cout << "ctp行情前置断开: errorCode=" << nReason << ", errorMessage=" << errorMsg << endl;
		ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情前置连接断开！但处理函数出错了！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情前置连接断开！但处理函数出错了！原因未知！");
	}
}

void MarketDataSourceCtp::OnHeartBeatWarning(int nTimeLapse)
{
}

void MarketDataSourceCtp::OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	//char **ppInstrumentID = new char*[MAX_INSTRUMENT_NUM];

	if (pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "行情登录错误-" << pRspInfo->ErrorMsg);
	}
#ifdef _USE_CTP_MINI2
	else if (pRspUserLogin)
#else
	else
#endif
	{
		_isMdLoggedIn = true;

		LOG4CPLUS_INFO(_logger, "行情登录成功- " << "{日期" << LEVEL_3_DELIMINATOR << pRspUserLogin->TradingDay << "登入时间" << LEVEL_3_DELIMINATOR
			<< pRspUserLogin->LoginTime << " 资金账号" << LEVEL_3_DELIMINATOR << pRspUserLogin->UserID << '}');
	}
}

void MarketDataSourceCtp::OnRspUserLogout(CThostFtdcUserLogoutField* pUserLogout, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "用户登出错误-" << pRspInfo->ErrorMsg);
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "用户已登出-{资金账号" << LEVEL_3_DELIMINATOR << pUserLogout->UserID << '}');
		_isMdLoggedIn = false;
	}
}

void MarketDataSourceCtp::OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	try
	{
		LOG4CPLUS_ERROR(_logger, "行情请求错误-{错误代码" << LEVEL_3_DELIMINATOR << pRspInfo->ErrorID << ",错误信息" << LEVEL_3_DELIMINATOR <<
			pRspInfo->ErrorMsg << '}');
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情请求错误！错误处理也出错了！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情请求错误！错误处理也出错了！原因未知！");
	}
}

void MarketDataSourceCtp::OnRspSubMarketData(CThostFtdcSpecificInstrumentField* pSpecificInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "无法订阅 " << pSpecificInstrument->InstrumentID << " 的行情，具体错误：" << pRspInfo->ErrorMsg);
	}
#ifdef _USE_CTP_MINI2
	else if (pSpecificInstrument)
#else
	else
#endif
	{
		LOG4CPLUS_INFO(_logger, "订阅 " << pSpecificInstrument->InstrumentID << " 的行情成功！");
	}
#ifdef _USE_CTP_MINI2
	else if (!bIsLast)
	{
		LOG4CPLUS_ERROR(_logger, "Empty object ptr, not last");
	}
#endif
}

void MarketDataSourceCtp::OnRspUnSubMarketData(CThostFtdcSpecificInstrumentField* pSpecificInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "无法取消订阅 " << pSpecificInstrument->InstrumentID << " 的行情，具体错误：" << pRspInfo->ErrorMsg);
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "取消订阅 " << pSpecificInstrument->InstrumentID << " 的行情成功！");
	}
}

void MarketDataSourceCtp::OnRspSubForQuoteRsp(CThostFtdcSpecificInstrumentField* pSpecificInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "无法订阅 " << pSpecificInstrument->InstrumentID << " 的询价，具体错误：" << pRspInfo->ErrorMsg);
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "订阅 " << pSpecificInstrument->InstrumentID << " 的询价成功！");
	}
}

void MarketDataSourceCtp::OnRspUnSubForQuoteRsp(CThostFtdcSpecificInstrumentField* pSpecificInstrument, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
{
	if (pRspInfo && pRspInfo->ErrorID)
	{
		LOG4CPLUS_ERROR(_logger, "无法取消订阅 " << pSpecificInstrument->InstrumentID << " 的询价，具体错误：" << pRspInfo->ErrorMsg);
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "取消订阅 " << pSpecificInstrument->InstrumentID << " 的询价成功！");
	}
}

void MarketDataSourceCtp::OnRtnDepthMarketData(CThostFtdcDepthMarketDataField* pDepthMarketData)
{
	if (!pDepthMarketData)
	{
		return;
	}

	LOG4CPLUS_INFO(_marketDataLogger, "OnRtnDepth: " << *pDepthMarketData);

	SourceMarketDataDef mktData;

	mktData.instrumentId = string(pDepthMarketData->InstrumentID);

	mktData.bidvolumes[0] = pDepthMarketData->BidVolume1;
	mktData.bidvolumes[1] = pDepthMarketData->BidVolume2;
	mktData.bidvolumes[2] = pDepthMarketData->BidVolume3;
	mktData.bidvolumes[3] = pDepthMarketData->BidVolume4;
	mktData.bidvolumes[4] = pDepthMarketData->BidVolume5;

	mktData.bidprices[0] = pDepthMarketData->BidPrice1;
	mktData.bidprices[1] = pDepthMarketData->BidPrice2;
	mktData.bidprices[2] = pDepthMarketData->BidPrice3;
	mktData.bidprices[3] = pDepthMarketData->BidPrice4;
	mktData.bidprices[4] = pDepthMarketData->BidPrice5;

	mktData.askvolumes[0] = pDepthMarketData->AskVolume1;
	mktData.askvolumes[1] = pDepthMarketData->AskVolume2;
	mktData.askvolumes[2] = pDepthMarketData->AskVolume3;
	mktData.askvolumes[3] = pDepthMarketData->AskVolume4;
	mktData.askvolumes[4] = pDepthMarketData->AskVolume5;

	mktData.askprices[0] = pDepthMarketData->AskPrice1;
	mktData.askprices[1] = pDepthMarketData->AskPrice2;
	mktData.askprices[2] = pDepthMarketData->AskPrice3;
	mktData.askprices[3] = pDepthMarketData->AskPrice4;
	mktData.askprices[4] = pDepthMarketData->AskPrice5;

	mktData.lowerLimit = pDepthMarketData->LowerLimitPrice;
	mktData.upperLimit = pDepthMarketData->UpperLimitPrice;

	mktData.preclosePrice = pDepthMarketData->PreClosePrice;
	mktData.presettlePrice = pDepthMarketData->PreSettlementPrice;

	mktData.lastprice = pDepthMarketData->LastPrice;
	mktData.tradedVolume = pDepthMarketData->Volume;
	mktData.turnover = pDepthMarketData->Turnover;

	// UpdateTime格式: 15:05:06, UpdateMillisec格式: 468(int)
	if (TIMESIZE == strlen(pDepthMarketData->UpdateTime)) {
		mktData.lastupdateTime = atoi(pDepthMarketData->UpdateTime) * 3600000;
		mktData.lastupdateTime += atoi(pDepthMarketData->UpdateTime + 3) * 60000;
		mktData.lastupdateTime += atoi(pDepthMarketData->UpdateTime + 6) * 1000;
		mktData.lastupdateTime += pDepthMarketData->UpdateMillisec;
	}
	else {
		LOG4CPLUS_INFO(_marketDataLogger, "OnBestAndDeep time is error, updatetime is " << pDepthMarketData->UpdateTime << ", updatemillisec is " << pDepthMarketData->UpdateMillisec);
	}

	if (pMdSourceListener)
	{
		pMdSourceListener->onRtnMarketData(mktData);
	}
}

void MarketDataSourceCtp::OnRtnForQuoteRsp(CThostFtdcForQuoteRspField* pForQuoteRsp)
{
	try
	{
		if (!pForQuoteRsp)
		{
			return;
		}

		LOG4CPLUS_WARN(_marketDataLogger, "OnRtnForQuoteRsp: " << *pForQuoteRsp);

		QuoteRequest quoteRequest;
		quoteRequest.exchangeId = translateCtpExchangeId(pForQuoteRsp->ExchangeID);
		STRCPY(quoteRequest.instrumentId, pForQuoteRsp->InstrumentID);
		STRCPY(quoteRequest.quoteRequestId, pForQuoteRsp->ForQuoteSysID);

		stringstream ss;
		time_t rawtime;
		time(&rawtime);
		auto nowTime = localtime(&rawtime);
		ss << put_time(nowTime, "%F ") << pForQuoteRsp->ForQuoteTime;
		STRCPY(quoteRequest.exchangeTime, ss.str().c_str());

		int quoteRequestIdNum = atoi(quoteRequest.quoteRequestId);
		int dayNum = ((nowTime->tm_year * 100 + nowTime->tm_mon) * 100 + nowTime->tm_mday) * 100 + nowTime->tm_hour;
		int64_t internalQuoteRequestIdNum = dayNum * 1000000000 + quoteRequestIdNum;
		STRCPY(quoteRequest.internalQuoteRequestId, to_string(internalQuoteRequestIdNum).c_str());

        quoteRequest.receiveTime = getNowTimeNs();
		if (pMdSourceListener)
		{
			pMdSourceListener->onRtnForQuoteData(quoteRequest);
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因未知！");
	}
}
