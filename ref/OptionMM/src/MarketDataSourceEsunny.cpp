#include "MarketDataSourceEsunny.h"
#include "../EsunnyService.h"
#include "../ClientService.h"

using namespace std;

static const int TIMESIZE = strlen("15:05:06.468");

MarketDataSourceEsunny::MarketDataSourceEsunny() :
	_pEsunnyMarketDataAPI(nullptr), _isEsunnyConnected(false), _isEsunnyLoggedIn(false), _isEsunnyReady(false), _esunnySessionID(0)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	_marketDataLogger = log4cplus::Logger::getInstance(stringToTString("MarketDataRecords"));
}

void MarketDataSourceEsunny::initEsunny()
{
	LOG4CPLUS_INFO(_logger, "开始初始化易盛行情...");
	if (_pEsunnyMarketDataAPI != nullptr) releaseEsunny();

	TapAPIApplicationInfo appInfo;
	STRCPY(appInfo.AuthCode, ESUNNY_AUTHCODE);
	STRCPY(appInfo.KeyOperationLogPath, ESUNNY_KEY_OPERATION_LOG_PATH);
	TAPIINT32 createResult = TAPIERROR_SUCCEED;
	_pEsunnyMarketDataAPI = CreateTapQuoteAPI(&appInfo, createResult);

	if (!_pEsunnyMarketDataAPI)
	{
		LOG4CPLUS_ERROR(_logger, "创建易盛服务行情接口时出错-" << EsunnyService::getInnerErrorMessage(createResult));
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "易盛服务行情接口已创建，版本信息-" << GetTapQuoteAPIVersion());
		_pEsunnyMarketDataAPI->SetAPINotify(this);
		SetTapQuoteAPIDataPath(ESUNNY_LOG_PATH);
		SetTapQuoteAPILogLevel(APILOGLEVEL_WARNING);
		_pEsunnyMarketDataAPI->SetHostAddress(_config.addr.c_str(), _config.port);
		//在这里登录易盛账号
		initializeEsunnyAPI();
	}
}

void MarketDataSourceEsunny::initializeEsunnyAPI()
{
	TapAPIQuoteLoginAuth loginAuth;
	memset(&loginAuth, 0, sizeof(loginAuth));
	STRCPY(loginAuth.UserNo, _config.username.c_str());
	STRCPY(loginAuth.Password, _config.passwd.c_str());
	loginAuth.ISModifyPassword = APIYNFLAG_NO;
	loginAuth.ISDDA = APIYNFLAG_NO;

	int loginResult = _pEsunnyMarketDataAPI->Login(&loginAuth);
	if (loginResult)
	{
		cout << "登录易盛服务行情接口时出错: errorCode:" << loginResult << ", errorMessage:" << EsunnyService::getInnerErrorMessage(loginResult) << endl;
		LOG4CPLUS_ERROR(_logger, "登录易盛服务行情接口时出错: errorCode:" << loginResult << ", errorMessage:" << EsunnyService::getInnerErrorMessage(loginResult));
		return;
	}
	{
		unique_lock<mutex> lck(_syncQueryMutex);
		if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return _isEsunnyLoggedIn && _isEsunnyReady; }))
		{
			LOG4CPLUS_ERROR(_logger, "易盛行情登录请求失败, 请求超时.");
			cout << "易盛行情登录请求失败, 请求超时." << endl;
			return;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "易盛行情登录成功。");
		}
	}

	if (!EsunnyService::getInstance().isExchangeStateReady())
	{
		EsunnyService::getInstance().queryExchangState();
	}
}

void MarketDataSourceEsunny::releaseEsunny()
{
	try
	{
		if (_pEsunnyMarketDataAPI)
		{
			auto logoutResult = _pEsunnyMarketDataAPI->Disconnect();
			if (!logoutResult)
			{
				LOG4CPLUS_INFO(_logger, "易盛行情登出请求已发送。");
			}
			else
			{
				LOG4CPLUS_ERROR(_logger, "登出易盛服务行情接口时出错-错误码:" << logoutResult);
				_pEsunnyMarketDataAPI = nullptr;
			}
			unique_lock<mutex> lck(_syncQueryMutex);
			if (!_queryConditionVariable.wait_for(lck, chrono::seconds(10), [this] {return !_isEsunnyLoggedIn; }))
			{
				LOG4CPLUS_ERROR(_logger, "登出请求失败, 请求超时.");
				_pEsunnyMarketDataAPI = nullptr;
			}
			if (_pEsunnyMarketDataAPI)
			{
				FreeTapQuoteAPI(_pEsunnyMarketDataAPI);
			}
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "无法注销行情服务（内存可能会有所泄漏）！原因：" << e.what());
		_pEsunnyMarketDataAPI = nullptr;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "无法注销行情服务（内存可能会有所泄漏）！原因未知！");
		_pEsunnyMarketDataAPI = nullptr;
	}
}

int MarketDataSourceEsunny::startHQ(const MarketDataConfig& config)
{
	_config = config;
	initEsunny();
	return 0;
}

int MarketDataSourceEsunny::stopHQ()
{
	releaseEsunny();
	return 0;
}

int MarketDataSourceEsunny::subsMarketData(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (nCount > 0)
	{
		for (int i = 0; i < nCount; i++)
		{
			string instrumentIdStr = ppInstrumentID[i];

			TapAPIContract contractQry;
			STRCPY(contractQry.Commodity.ExchangeNo, "ZCE");
			STRCPY(contractQry.Commodity.CommodityNo, instrumentIdStr.substr(0, 2).c_str());
			STRCPY(contractQry.ContractNo1, instrumentIdStr.substr(2, 3).c_str());
			contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_FUTURES;
			contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_NONE;
			contractQry.CallOrPutFlag2 = TAPI_CALLPUT_FLAG_NONE;

			if (string::size_type idx1 = instrumentIdStr.find("C", 2); idx1 != string::npos)
			{
				contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
				contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_CALL;

				STRCPY(contractQry.StrikePrice1, instrumentIdStr.substr(idx1 + 1).c_str());
			}
			else if (string::size_type idx2 = instrumentIdStr.find("P", 2); idx2 != string::npos)
			{
				contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
				contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_PUT;

				STRCPY(contractQry.StrikePrice1, instrumentIdStr.substr(idx2 + 1).c_str());
			}

			auto result = _pEsunnyMarketDataAPI->SubscribeQuote(&++_esunnySessionID, &contractQry);
			if (result)
			{
				//LOG4CPLUS_ERROR(_logger, idx1<< "|" << idx2 << "|" << contractQry.Commodity.CommodityType << "|" << contractQry.CallOrPutFlag1);
				LOG4CPLUS_ERROR(_logger, instrumentIdStr << "易盛行情订阅请求发送失败！, ErrorCode:" << result << ", ErrorMessage:" << EsunnyService::getInnerErrorMessage(result) << "instrumentid:" << instrumentIdStr);
			}
            else
            {
				LOG4CPLUS_WARN(_logger, instrumentIdStr << "易盛行情订阅请求发送success！instrumentid:" << instrumentIdStr << " CallOrPutFlag1:" << contractQry.CallOrPutFlag1 <<
                    " StrikePrice1:" << contractQry.StrikePrice1 << " CommodityType:" << contractQry.Commodity.CommodityType);
            }
		}
	}
	return succ;
}

int MarketDataSourceEsunny::unsubsMarketData(char* ppInstrumentID[], int nCount)
{
	int succ = 0;
	if (nCount > 0)
	{
		for (int i = 0; i < nCount; i++)
		{
			string instrumentIdStr = ppInstrumentID[i];

			TapAPIContract contractQry;
			STRCPY(contractQry.Commodity.ExchangeNo, "ZCE");
			STRCPY(contractQry.Commodity.CommodityNo, instrumentIdStr.substr(0, 2).c_str());
			STRCPY(contractQry.ContractNo1, instrumentIdStr.substr(2, 3).c_str());
			contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_FUTURES;
			contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_NONE;
			contractQry.CallOrPutFlag2 = TAPI_CALLPUT_FLAG_NONE;

			if (string::size_type idx1 = instrumentIdStr.find("C", 2); idx1 != string::npos)
			{
				contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
				contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_CALL;
			}
			else if (string::size_type idx2 = instrumentIdStr.find("P", 2); idx2 != string::npos)
			{
				contractQry.Commodity.CommodityType = TAPI_COMMODITY_TYPE_OPTION;
				contractQry.CallOrPutFlag1 = TAPI_CALLPUT_FLAG_PUT;
			}

			auto result = _pEsunnyMarketDataAPI->UnSubscribeQuote(&++_esunnySessionID, &contractQry);
			if (result)
			{
				LOG4CPLUS_ERROR(_logger, "易盛行情取消订阅请求发送失败！, ErrorCode:" << result << ", ErrorMessage:" << EsunnyService::getInnerErrorMessage(result));
			}
		}
	}
	return succ;
}

int MarketDataSourceEsunny::subsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	int succ = 0;

	return succ;
}

int MarketDataSourceEsunny::unsubsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	int succ = 0;

	return succ;
}

void TAP_CDECL MarketDataSourceEsunny::OnRspLogin(TAPIINT32 errorCode, const TapAPIQuotLoginRspInfo* info)
{
	if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "易盛服务行情接口登录发生异常，错误码：" << errorCode);
	}
	else
	{
		LOG4CPLUS_INFO(_logger, "易盛服务行情接口登录成功: " << *info);
		unique_lock<mutex> lck(_syncQueryMutex);
		_isEsunnyLoggedIn = true;
		_isEsunnyConnected = true;
		_queryConditionVariable.notify_all();
	}
}

void TAP_CDECL MarketDataSourceEsunny::OnAPIReady()
{
	LOG4CPLUS_INFO(_logger, "易盛服务交易接口连接成功");
	unique_lock<mutex> lck(_syncQueryMutex);
	_isEsunnyReady = true;
	_queryConditionVariable.notify_all();
}

void TAP_CDECL MarketDataSourceEsunny::OnDisconnect(TAPIINT32 reasonCode)
{
	auto errorMessage = EsunnyService::getInnerErrorMessage(reasonCode);
	LOG4CPLUS_ERROR(_logger, "易盛服务行情接口断开: errorCode:" << reasonCode << ", errorMessage:" << errorMessage);

	unique_lock<mutex> lck(_syncQueryMutex);
	_isEsunnyConnected = false;
	_isEsunnyLoggedIn = false;
	_isEsunnyReady = false;
	_queryConditionVariable.notify_all();

	cout << "易盛服务行情接口断开: errorCode:" << reasonCode << ", errorMessage:" << errorMessage << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void TAP_CDECL MarketDataSourceEsunny::OnRspQryCommodity(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIQuoteCommodityInfo* info)
{
	//已在交易接口实现
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL MarketDataSourceEsunny::OnRspQryContract(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIQuoteContractInfo* info)
{
	//已在交易接口实现
	LOG4CPLUS_ERROR(_logger, "易盛服务函数回调-" << __FUNCTION__);
}

void TAP_CDECL MarketDataSourceEsunny::OnRspSubscribeQuote(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIQuoteWhole* info)
{
	LOG4CPLUS_INFO(_logger, "OnRspSubscribeQuote: sessionID:" << sessionID << ", errorCode:" << errorCode << ", isLast:" << isLast);
	if (info)// && sessionID == _sessionID)
	{
		OnRtnQuote(info);
	}
	else if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "易盛订阅行情信息返回值发生异常, ErrorCode:" << errorCode << ", ErrorMessage:" << EsunnyService::getInnerErrorMessage(errorCode));
	}
}

void TAP_CDECL MarketDataSourceEsunny::OnRspUnSubscribeQuote(TAPIUINT32 sessionID, TAPIINT32 errorCode, TAPIYNFLAG isLast, const TapAPIContract* info)
{
	if (info)
	{
		LOG4CPLUS_INFO(_logger, "易盛取消订阅行情: errorCode=" << errorCode << ", ErrorMessage=" << EsunnyService::getInnerErrorMessage(errorCode)
			<< ", ExchangeNo=" << info->Commodity.ExchangeNo
			<< ", CommodityType=" << info->Commodity.CommodityType
			<< ", CommodityNo=" << info->Commodity.CommodityNo
			<< ", ContractNo1=" << info->ContractNo1 << ", StrikePrice1=" << info->StrikePrice1 << ", CallOrPutFlag1=" << info->CallOrPutFlag1
			<< ", ContractNo2=" << info->ContractNo2 << ", StrikePrice2=" << info->StrikePrice2 << ", CallOrPutFlag2=" << info->CallOrPutFlag2);
	}
	else if (errorCode)
	{
		LOG4CPLUS_ERROR(_logger, "易盛取消订阅行情信息返回值发生异常, ErrorCode=" << errorCode << ", ErrorMessage=" << EsunnyService::getInnerErrorMessage(errorCode));
	}
}

void TAP_CDECL MarketDataSourceEsunny::OnRtnQuote(const TapAPIQuoteWhole* info)
{
	if (!info)
	{
		return;
	}
	LOG4CPLUS_INFO(_marketDataLogger, "OnRtnQuote: " << *info);

	try
	{
		auto& contract = info->Contract;
		auto& commodity = contract.Commodity;
		string instrumentId;
		switch (commodity.CommodityType)
		{
		case TAPI_COMMODITY_TYPE_OPTION:
			instrumentId = string(commodity.CommodityNo) + contract.ContractNo1 + contract.CallOrPutFlag1 + contract.StrikePrice1;
			break;
		case TAPI_COMMODITY_TYPE_FUTURES:
			instrumentId = string(commodity.CommodityNo) + contract.ContractNo1;
			break;
		default:
			return;
		}

		SourceMarketDataDef mktData;

		mktData.instrumentId = string(instrumentId);

		mktData.bidvolumes[0] = info->QBidQty[0];
		mktData.bidvolumes[1] = info->QBidQty[1];
		mktData.bidvolumes[2] = info->QBidQty[2];
		mktData.bidvolumes[3] = info->QBidQty[3];
		mktData.bidvolumes[4] = info->QBidQty[4];

		mktData.bidprices[0] = info->QBidPrice[0];
		mktData.bidprices[1] = info->QBidPrice[1];
		mktData.bidprices[2] = info->QBidPrice[2];
		mktData.bidprices[3] = info->QBidPrice[3];
		mktData.bidprices[4] = info->QBidPrice[4];

		mktData.askvolumes[0] = info->QAskQty[0];
		mktData.askvolumes[1] = info->QAskQty[1];
		mktData.askvolumes[2] = info->QAskQty[2];
		mktData.askvolumes[3] = info->QAskQty[3];
		mktData.askvolumes[4] = info->QAskQty[4];

		mktData.askprices[0] = info->QAskPrice[0];
		mktData.askprices[1] = info->QAskPrice[1];
		mktData.askprices[2] = info->QAskPrice[2];
		mktData.askprices[3] = info->QAskPrice[3];
		mktData.askprices[4] = info->QAskPrice[4];

		mktData.lowerLimit = info->QLimitDownPrice;
		mktData.upperLimit = info->QLimitUpPrice;

		mktData.preclosePrice = info->QPreClosingPrice;
		mktData.presettlePrice = info->QPreSettlePrice;

		mktData.lastprice = info->QLastPrice;
		mktData.tradedVolume = info->QTotalQty;
		mktData.turnover = info->QTotalTurnover;

		// UpdateTime格式: 2021-02-04 15:33:35.000
		string updateTime(info->DateTimeStamp);
		string::size_type position = updateTime.find(' ');
		if (position != updateTime.npos) {
			string finalTime = updateTime.substr(position + 1);
			if (TIMESIZE == finalTime.size()) {
				mktData.lastupdateTime = atoi(finalTime.c_str()) * 3600000;
				mktData.lastupdateTime += atoi(finalTime.c_str() + 3) * 60000;
				mktData.lastupdateTime += atoi(finalTime.c_str() + 6) * 1000;
				mktData.lastupdateTime += atoi(finalTime.c_str() + 9);
			}
			else {
				LOG4CPLUS_INFO(_marketDataLogger, "OnBestAndDeep time is error: " << info->DateTimeStamp);
			}
		}
		else {
			LOG4CPLUS_INFO(_marketDataLogger, "OnBestAndDeep time is error: " << info->DateTimeStamp);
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
