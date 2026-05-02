#define CONFIGURU_IMPLEMENTATION 1
#include "functions.h"

#include <memory>
#include <cstring>
#include <locale>
#include <string>
#include <chrono>
#include <iomanip>
#include <configuru.hpp>
#include <locale>
#include <codecvt>
#include "datatypes.h"
#include "ThostFtdcTraderApi.h"
#include "ThostFtdcUserApiStruct.h"
#include "TapTradeAPIDataType.h"
#include "TapQuoteAPIDataType.h"
#include "Strategy.h"
#include "VolatilityCurveBase.h"
#include "YieldCurveManager.h"


using namespace std;
using namespace log4cplus;
using namespace configuru;
using namespace date;

void loadConfigurationJSON(std::string const& path_)
{
    auto config = parse_file(path_, JSON);

    STRATEGY_LOGGER_NAME = (string)config["strategy"]["logger_name"];

    MESSAGE_MQ_ADDRESS = (string)config["message"]["address"];
    SERVER_PUBLISH_TOPIC_NAME = (string)config["message"]["server_publish_topic_name"];
    CLIENT_DEMAND_QUEUE_NAME = (string)config["message"]["client_demand_queue_name"];

    DATABASE_FILE_NAME = (string)config["database"]["database_file_name"];
    REDIS_HOST = (string)config["database"]["redis_host"];
    REDIS_PORT = (int)config["database"]["redis_port"];
    REDIS_DATABASE = (int)config["database"]["redis_database"];

    RISK_CALCULATION_INTERVAL = (int)config["risk"]["calculation_interval"];
    RISK_PUBLISH_INTERVAL = (int)config["risk"]["publish_interval"];

    MAX_OUTSTANDING_POSITION_THRESHOLD = (int)config["order/quote"]["outstanding_position_threshold"];

	HOLIDAY_WEIGHT = (double)config["option_pricing_utility"]["holiday_weight"];

	for (auto& arrfo : config["future_obligation"].as_array())
	{
		string future_id = (string)arrfo["future_id"];
		FutureObligation fo;
		fo.maxTick = (int)arrfo["max_tick"];
		fo.minVolume = (int)arrfo["min_volume"];
		FUTURE_OBLIGATION_MAP[future_id] = fo;
	}
}

void loadTradeApiConfigurationJSON(std::string const& path_)
{
	//APIID作为行情源唯一标识
	//APIID 1:CTP, 2:Esunny, 4:Rootnet, 8:Hundsun

	auto config = parse_file(path_, JSON);

	for (auto& arrta : config["tradeapis"].as_array())
	{
		string enable = (string)arrta["enable"];
		if (enable != "true") continue;

		int apiId = (int)arrta["apiid"];
		if (apiId == 1)//ctp
		{
			if (CTP_TRADE_API_AVAILABLE_FLAG) continue;

			CTP_TRADE_API_AVAILABLE_FLAG = true;
			strcpy(PATH_OF_LOCAL_FILES, ((string)arrta["path_of_local_files"]).c_str());
			strcpy(IP_ADDRESS_OF_TRADEFRONT, ((string)arrta["ip_address_of_trade_front"]).c_str());
			strcpy(IP_ADDRESS_OF_MARKETDATAFRONT, ((string)arrta["ip_address_of_market_front"]).c_str());
			strcpy(INVESTOR_ID, ((string)arrta["investor_id"]).c_str());
			strcpy(CTP_PASSWORD, ((string)arrta["password"]).c_str());
			strcpy(COMPANY_ID, ((string)arrta["company_id"]).c_str());
			PRODUCT_INFO = (string)arrta["product_info"];
			AUTH_CODE = (string)arrta["auth_code"];
			APP_ID = (string)arrta["app_id"];
		}
		else if (apiId == 2)//esunny
		{
			if (ESUNNY_TRADE_API_AVAILABLE_FLAG) continue;

			ESUNNY_TRADE_API_AVAILABLE_FLAG = true;
			STRCPY(ESUNNY_APIAUTHCODE, ((string)arrta["apiauthcode"]).c_str());
			STRCPY(ESUNNY_AUTHCODE, ((string)arrta["authcode"]).c_str());
			STRCPY(ESUNNY_APPID, ((string)arrta["appid"]).c_str());
			STRCPY(ESUNNY_SERVER_IP, ((string)arrta["server_ip"]).c_str());
			ESUNNY_SERVER_PORT = (unsigned short)arrta["trade_port"];
			ESUNNY_SERVER_QUOTE_PORT = (unsigned short)arrta["quote_port"];
			STRCPY(ESUNNY_USERNAME, ((string)arrta["username"]).c_str());
			STRCPY(ESUNNY_PASSWORD, ((string)arrta["password"]).c_str());
			STRCPY(ESUNNY_KEY_OPERATION_LOG_PATH, ((string)arrta["key_operation_log_path"]).c_str());
			STRCPY(ESUNNY_LOG_PATH, ((string)arrta["log_path"]).c_str());
		}
		else if (apiId == 4)//rootnet
		{
			if (ROOTNET_TRADE_API_AVAILABLE_FLAG) continue;

			ROOTNET_TRADE_API_AVAILABLE_FLAG = true;
			strcpy(ROOTNET_OPT_MODE, ((string)(arrta["opt_mode"])).c_str());
			strcpy(ROOTNET_OPTION_ACCOUNT_ID, ((string)(arrta["option_account_id"])).c_str());
			strcpy(ROOTNET_STOCK_ACCOUNT_ID, ((string)(arrta["stock_account_id"])).c_str());
			strcpy(ROOTNET_OPTION_ACCOUNT_PASSWORD, ((string)(arrta["option_account_password"])).c_str());
			strcpy(ROOTNET_STOCK_ACCOUNT_PASSWORD, ((string)(arrta["stock_account_password"])).c_str());
			strcpy(ROOTNET_REG_ID, ((string)(arrta["reg_id"])).c_str());
			strcpy(ROOTNET_PASSWORD, ((string)(arrta["password"])).c_str());
			strcpy(ROOTNET_OPT_ID, ((string)(arrta["opt_id"])).c_str());
		}
		else if (apiId == 8)//hundsun
		{
			if (HUNDSUN_TRADE_API_AVAILABLE_FLAG) continue;

			HUNDSUN_TRADE_API_AVAILABLE_FLAG = true;
			HUNDSUN_CONFIG_FILE_PATH = (string)(config["hundsun"]["config_file_path"]);
		}
		else if (apiId == 16)//hundsunO32
		{
			if (HUNDSUN_O32_TRADE_API_AVAILABLE_FLAG) continue;

			HUNDSUN_O32_TRADE_API_AVAILABLE_FLAG = true;

		}
	}
}

//void jstringToChar(JNIEnv *env, jstring jstr, char* rtn)
//{
//#ifndef USE_LINUX
//    int length = (env)->GetStringLength(jstr);
//    const jchar* jcstr = (env)->GetStringChars(jstr, 0);
//    int size = 0;
//    size = WideCharToMultiByte( CP_ACP, 0, (LPCWSTR) jcstr, length, rtn,
//            (length * 2 + 1), nullptr, nullptr);
//    if (size <= 0) return;
//    (env)->ReleaseStringChars(jstr, jcstr);
//    rtn[size] = 0;
//#else
//    jclass clsstring = env->FindClass("java/lang/String");
//    jstring strencode = env->NewStringUTF("GB2312");
//    jmethodID mid = env->GetMethodID(clsstring, "getBytes", "(Ljava/lang/String;)[B");
//    jbyteArray barr= (jbyteArray)env->CallObjectMethod(jstr, mid, strencode);
//    jsize alen = env->GetArrayLength(barr);
//    jbyte* ba = env->GetByteArrayElements(barr, JNI_FALSE);
//    if (alen > 0)
//    {
//        memcpy(rtn, ba, alen);
//        rtn[alen] = 0;
//    }
//    env->ReleaseByteArrayElements(barr, ba, 0);
//
//}

int hashInstrumentId(string const& instrumentCode_)
{
    shared_lock<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
    auto it = INSTRUMENT_HASH_TABLE.find(instrumentCode_);
    if (it == INSTRUMENT_HASH_TABLE.end())
        return -1;
    else
        return it->second;
}

bool compare(Instrument const& instrument_, Instrument const& cachedInstrument_)
{
    if (instrument_.theoreticalVolatility != cachedInstrument_.theoreticalVolatility) return false;
    if (instrument_.theoreticalPrice != cachedInstrument_.theoreticalPrice) return false;
    if (instrument_.skewCashDelta != cachedInstrument_.skewCashDelta) return false;
    if (instrument_.vega != cachedInstrument_.vega) return false;
    if (instrument_.skewCashGamma != cachedInstrument_.skewCashGamma) return false;
    if (instrument_.theta != cachedInstrument_.theta) return false;
    //if (instrument_.baseOffset != cachedInstrument_.baseOffset) return false;
    if (instrument_.offsetAdjustment != cachedInstrument_.offsetAdjustment) return false;
    if (instrument_.volatilityAdjustment != cachedInstrument_.volatilityAdjustment) return false;
    if (instrument_.bidOffset != cachedInstrument_.bidOffset) return false;
    if (instrument_.askOffset != cachedInstrument_.askOffset) return false;
    if (instrument_.bid1PriceOnMarket != cachedInstrument_.bid1PriceOnMarket) return false;
    if (instrument_.ask1PriceOnMarket != cachedInstrument_.ask1PriceOnMarket) return false;
    if (instrument_.bid1VolumeOnMarket != cachedInstrument_.bid1VolumeOnMarket) return false;
    if (instrument_.ask1VolumeOnMarket != cachedInstrument_.ask1VolumeOnMarket) return false;
    if (instrument_.pCurve != cachedInstrument_.pCurve) return false;
    if (instrument_.totalLongPosition != cachedInstrument_.totalLongPosition) return false;
    if (instrument_.totalShortPosition != cachedInstrument_.totalShortPosition) return false;
    //if (instrument_.panicModeMultiplier != cachedInstrument_.panicModeMultiplier) return false;
    //if (instrument_.spreadManualMultiplier != cachedInstrument_.spreadManualMultiplier) return false;
    for (int l = 0; l < MAX_LEVEL; l++)
    {
        if (instrument_.bidOrderPrice[l] != cachedInstrument_.bidOrderPrice[l] ||
            instrument_.pStrategy[l] != cachedInstrument_.pStrategy[l] ||
            instrument_.askOrderPrice[l] != cachedInstrument_.askOrderPrice[l] ||
            instrument_.bidSideTradingFlag[l] != cachedInstrument_.bidSideTradingFlag[l] ||
            instrument_.askSideTradingFlag[l] != cachedInstrument_.askSideTradingFlag[l] ||
            instrument_.retries[l] != cachedInstrument_.retries[l] ||
            instrument_.maxRetries[l] != cachedInstrument_.maxRetries[l] ||
            instrument_.bidVolume[l] != cachedInstrument_.bidVolume[l] ||
            instrument_.askVolume[l] != cachedInstrument_.askVolume[l] ||
            instrument_.bidQuantity[l] != cachedInstrument_.bidQuantity[l] ||
            instrument_.askQuantity[l] != cachedInstrument_.askQuantity[l] ||
            instrument_.bidSideTraded[l] != cachedInstrument_.bidSideTraded[l] ||
            instrument_.askSideTraded[l] != cachedInstrument_.askSideTraded[l] ||
			instrument_.bidSideTradedToClear[l] != cachedInstrument_.bidSideTradedToClear[l] ||
			instrument_.askSideTradedToClear[l] != cachedInstrument_.askSideTradedToClear[l] ||
            instrument_.volatilityBidSpread[l] != cachedInstrument_.volatilityBidSpread[l] ||
            instrument_.volatilityAskSpread[l] != cachedInstrument_.volatilityAskSpread[l] ||
            instrument_.baseBidSpread[l] != cachedInstrument_.baseBidSpread[l] ||
            instrument_.baseAskSpread[l] != cachedInstrument_.baseAskSpread[l] ||
            instrument_.bidSideTradesAllowed[l] != cachedInstrument_.bidSideTradesAllowed[l] ||
            instrument_.askSideTradesAllowed[l] != cachedInstrument_.askSideTradesAllowed[l] ||
			instrument_.bidSideTradesAutoClearAllowed[l] != cachedInstrument_.bidSideTradesAutoClearAllowed[l] ||
			instrument_.askSideTradesAutoClearAllowed[l] != cachedInstrument_.askSideTradesAutoClearAllowed[l] ||
            instrument_.bidSideStatus[l] != cachedInstrument_.bidSideStatus[l] ||
            instrument_.askSideStatus[l] != cachedInstrument_.askSideStatus[l] ||
            instrument_.bidInternalId[l] != cachedInstrument_.bidInternalId[l] ||
            instrument_.askInternalId[l] != cachedInstrument_.askInternalId[l] ||
            instrument_.bidSideOrderId[l] != cachedInstrument_.bidSideOrderId[l] ||
            instrument_.askSideOrderId[l] != cachedInstrument_.askSideOrderId[l] ||
            instrument_.lots[l] != cachedInstrument_.lots[l] ||
            //instrument_.errorId[l] != cachedInstrument_.errorId[l] ||
            instrument_.sensitivity[l] != cachedInstrument_.sensitivity[l])
        {
            return false;
        }
    }
    return true;
}

bool diffExpiryMapMessage(ExpirySetting const& expirySetting_, ExpirySetting& cachedExpirySetting_, std::unique_ptr<cms::MapMessage> & message_)
{
	bool ret = false;
	if (expirySetting_.baseOffset != cachedExpirySetting_.baseOffset)
	{
		auto baseOffset = expirySetting_.baseOffset;
		message_->setInt("bost", baseOffset);
		cachedExpirySetting_.baseOffset = baseOffset;
		ret = true;
	}
	if (expirySetting_.volOffset != cachedExpirySetting_.volOffset)
	{
		auto volOffset = expirySetting_.volOffset;
		message_->setInt("vost", volOffset);
		cachedExpirySetting_.volOffset = volOffset;
		ret = true;
	}
	if (expirySetting_.panicModeMultiplier != cachedExpirySetting_.panicModeMultiplier)
	{
		auto panicModeMultiplier = expirySetting_.panicModeMultiplier;
		message_->setInt("pmdm", panicModeMultiplier);
		cachedExpirySetting_.panicModeMultiplier = panicModeMultiplier;
		ret = true;
	}
	if (expirySetting_.spreadManualMultiplier != cachedExpirySetting_.spreadManualMultiplier)
	{
		auto spreadManualMultiplier = expirySetting_.spreadManualMultiplier;
		message_->setInt("smmt", spreadManualMultiplier);
		cachedExpirySetting_.spreadManualMultiplier = spreadManualMultiplier;
		ret = true;
	}
	if (expirySetting_.isDeleted != cachedExpirySetting_.isDeleted)
	{
		auto isDeleted = expirySetting_.isDeleted;
		message_->setBoolean("idlt", isDeleted);
		cachedExpirySetting_.isDeleted = isDeleted;
		ret = true;
	}
	if (expirySetting_.impliedBaseOffset != cachedExpirySetting_.impliedBaseOffset)
	{
		auto impliedBaseOffset = expirySetting_.impliedBaseOffset;
		message_->setInt("ibos", impliedBaseOffset);
		cachedExpirySetting_.impliedBaseOffset = impliedBaseOffset;
		ret = true;
	}
	return ret;
}

bool diffStaticsMapMessage(Instrument const& instrument_, Instrument & cachedInstrument_, std::unique_ptr<cms::MapMessage> & message_)
{
	bool ret = false;
	if (instrument_.obligationFullfilCount != cachedInstrument_.obligationFullfilCount)
	{
		auto obligationFullfilCount = instrument_.obligationFullfilCount;
		message_->setInt("offc", obligationFullfilCount);
		cachedInstrument_.obligationFullfilCount = obligationFullfilCount;
		ret = true;
	}
	if (instrument_.obligationCheckCount != cachedInstrument_.obligationCheckCount)
	{
		auto obligationCheckCount = instrument_.obligationCheckCount;
		message_->setInt("ockc", obligationCheckCount);
		cachedInstrument_.obligationCheckCount = obligationCheckCount;
		ret = true;
	}
	if (instrument_.totalCancelCount != cachedInstrument_.totalCancelCount)
	{
		auto totalCancelCount = instrument_.totalCancelCount;
		message_->setInt("tqct", totalCancelCount);
		cachedInstrument_.totalCancelCount = totalCancelCount;
		ret = true;
	}
	if (instrument_.totalSendCount != cachedInstrument_.totalSendCount)
	{
		auto totalSendCount = instrument_.totalSendCount;
		message_->setInt("tscc", totalSendCount);
		cachedInstrument_.totalSendCount = totalSendCount;
		ret = true;
	}
	if (instrument_.selfOrderSentVolume != cachedInstrument_.selfOrderSentVolume)
	{
		auto selfOrderSentVolume = instrument_.selfOrderSentVolume;
		message_->setInt("sosv", selfOrderSentVolume);
		cachedInstrument_.selfOrderSentVolume = selfOrderSentVolume;
		ret = true;
	}
	return ret;
}

bool diffMapMessage(Instrument const& instrument_, Instrument & cachedInstrument_, std::unique_ptr<cms::MapMessage> & message_)
{
    bool ret = false;
    if (instrument_.offsetAdjustment != cachedInstrument_.offsetAdjustment)
    {
        auto offsetAdjustment = instrument_.offsetAdjustment;
        message_->setInt("osad", offsetAdjustment);
        cachedInstrument_.offsetAdjustment = offsetAdjustment;
        ret = true;
    }
    if (instrument_.volatilityAdjustment != cachedInstrument_.volatilityAdjustment)
    {
        auto volatilityAdjustment = instrument_.volatilityAdjustment;
        message_->setInt("voad", volatilityAdjustment);
        cachedInstrument_.volatilityAdjustment = volatilityAdjustment;
        ret = true;
    }
    if (instrument_.bidOffset != cachedInstrument_.bidOffset)
    {
        auto bidOffset = instrument_.bidOffset;
        message_->setInt("oBid", bidOffset);
        cachedInstrument_.bidOffset = bidOffset;
        ret = true;
    }
    if (instrument_.askOffset != cachedInstrument_.askOffset)
    {
        auto askOffset = instrument_.askOffset;
        message_->setInt("oAsk", askOffset);
        cachedInstrument_.askOffset = askOffset;
        ret = true;
    }
	if (instrument_.lastPriceOnMarket != cachedInstrument_.lastPriceOnMarket)
	{
		auto lastPriceOnMarket = instrument_.lastPriceOnMarket;
		message_->setInt("lpom", lastPriceOnMarket);
		cachedInstrument_.lastPriceOnMarket = lastPriceOnMarket;
		ret = true;
	}
    if (instrument_.bid1PriceOnMarket != cachedInstrument_.bid1PriceOnMarket)
    {
        auto bid1PriceOnMarket = instrument_.bid1PriceOnMarket;
        message_->setInt("b1p", bid1PriceOnMarket);
        cachedInstrument_.bid1PriceOnMarket = bid1PriceOnMarket;
        ret = true;
    }
    if (instrument_.ask1PriceOnMarket != cachedInstrument_.ask1PriceOnMarket)
    {
        auto ask1PriceOnMarket = instrument_.ask1PriceOnMarket;
        message_->setInt("a1p", ask1PriceOnMarket);
        cachedInstrument_.ask1PriceOnMarket = ask1PriceOnMarket;
        ret = true;
    }
    if (instrument_.bid1VolumeOnMarket != cachedInstrument_.bid1VolumeOnMarket)
    {
        auto bid1VolumeOnMarket = instrument_.bid1VolumeOnMarket;
        message_->setInt("b1v", bid1VolumeOnMarket);
        cachedInstrument_.bid1VolumeOnMarket = bid1VolumeOnMarket;
        ret = true;
    }
    if (instrument_.ask1VolumeOnMarket != cachedInstrument_.ask1VolumeOnMarket)
    {
        auto ask1VolumeOnMarket = instrument_.ask1VolumeOnMarket;
        message_->setInt("a1v", ask1VolumeOnMarket);
        cachedInstrument_.ask1VolumeOnMarket = ask1VolumeOnMarket;
        ret = true;
    }
	if (instrument_.bid2PriceOnMarket != cachedInstrument_.bid2PriceOnMarket)
	{
		auto bid2PriceOnMarket = instrument_.bid2PriceOnMarket;
		message_->setInt("b2p", bid2PriceOnMarket);
		cachedInstrument_.bid2PriceOnMarket = bid2PriceOnMarket;
		ret = true;
	}
	if (instrument_.ask2PriceOnMarket != cachedInstrument_.ask2PriceOnMarket)
	{
		auto ask2PriceOnMarket = instrument_.ask2PriceOnMarket;
		message_->setInt("a2p", ask2PriceOnMarket);
		cachedInstrument_.ask2PriceOnMarket = ask2PriceOnMarket;
		ret = true;
	}
	if (instrument_.bid2VolumeOnMarket != cachedInstrument_.bid2VolumeOnMarket)
	{
		auto bid2VolumeOnMarket = instrument_.bid2VolumeOnMarket;
		message_->setInt("b2v", bid2VolumeOnMarket);
		cachedInstrument_.bid2VolumeOnMarket = bid2VolumeOnMarket;
		ret = true;
	}
	if (instrument_.ask2VolumeOnMarket != cachedInstrument_.ask2VolumeOnMarket)
	{
		auto ask2VolumeOnMarket = instrument_.ask2VolumeOnMarket;
		message_->setInt("a2v", ask2VolumeOnMarket);
		cachedInstrument_.ask2VolumeOnMarket = ask2VolumeOnMarket;
		ret = true;
	}
	if (instrument_.bid3PriceOnMarket != cachedInstrument_.bid3PriceOnMarket)
	{
		auto bid3PriceOnMarket = instrument_.bid3PriceOnMarket;
		message_->setInt("b3p", bid3PriceOnMarket);
		cachedInstrument_.bid3PriceOnMarket = bid3PriceOnMarket;
		ret = true;
	}
	if (instrument_.ask3PriceOnMarket != cachedInstrument_.ask3PriceOnMarket)
	{
		auto ask3PriceOnMarket = instrument_.ask3PriceOnMarket;
		message_->setInt("a3p", ask3PriceOnMarket);
		cachedInstrument_.ask3PriceOnMarket = ask3PriceOnMarket;
		ret = true;
	}
	if (instrument_.bid3VolumeOnMarket != cachedInstrument_.bid3VolumeOnMarket)
	{
		auto bid3VolumeOnMarket = instrument_.bid3VolumeOnMarket;
		message_->setInt("b3v", bid3VolumeOnMarket);
		cachedInstrument_.bid3VolumeOnMarket = bid3VolumeOnMarket;
		ret = true;
	}
	if (instrument_.ask3VolumeOnMarket != cachedInstrument_.ask3VolumeOnMarket)
	{
		auto ask3VolumeOnMarket = instrument_.ask3VolumeOnMarket;
		message_->setInt("a3v", ask3VolumeOnMarket);
		cachedInstrument_.ask3VolumeOnMarket = ask3VolumeOnMarket;
		ret = true;
	}
	if (instrument_.bid4PriceOnMarket != cachedInstrument_.bid4PriceOnMarket)
	{
		auto bid4PriceOnMarket = instrument_.bid4PriceOnMarket;
		message_->setInt("b4p", bid4PriceOnMarket);
		cachedInstrument_.bid4PriceOnMarket = bid4PriceOnMarket;
		ret = true;
	}
	if (instrument_.ask4PriceOnMarket != cachedInstrument_.ask4PriceOnMarket)
	{
		auto ask4PriceOnMarket = instrument_.ask4PriceOnMarket;
		message_->setInt("a4p", ask4PriceOnMarket);
		cachedInstrument_.ask4PriceOnMarket = ask4PriceOnMarket;
		ret = true;
	}
	if (instrument_.bid4VolumeOnMarket != cachedInstrument_.bid4VolumeOnMarket)
	{
		auto bid4VolumeOnMarket = instrument_.bid4VolumeOnMarket;
		message_->setInt("b4v", bid4VolumeOnMarket);
		cachedInstrument_.bid4VolumeOnMarket = bid4VolumeOnMarket;
		ret = true;
	}
	if (instrument_.ask4VolumeOnMarket != cachedInstrument_.ask4VolumeOnMarket)
	{
		auto ask4VolumeOnMarket = instrument_.ask4VolumeOnMarket;
		message_->setInt("a4v", ask4VolumeOnMarket);
		cachedInstrument_.ask4VolumeOnMarket = ask4VolumeOnMarket;
		ret = true;
	}
	if (instrument_.bid5PriceOnMarket != cachedInstrument_.bid5PriceOnMarket)
	{
		auto bid5PriceOnMarket = instrument_.bid5PriceOnMarket;
		message_->setInt("b5p", bid5PriceOnMarket);
		cachedInstrument_.bid5PriceOnMarket = bid5PriceOnMarket;
		ret = true;
	}
	if (instrument_.ask5PriceOnMarket != cachedInstrument_.ask5PriceOnMarket)
	{
		auto ask5PriceOnMarket = instrument_.ask5PriceOnMarket;
		message_->setInt("a5p", ask5PriceOnMarket);
		cachedInstrument_.ask5PriceOnMarket = ask5PriceOnMarket;
		ret = true;
	}
	if (instrument_.bid5VolumeOnMarket != cachedInstrument_.bid5VolumeOnMarket)
	{
		auto bid5VolumeOnMarket = instrument_.bid5VolumeOnMarket;
		message_->setInt("b5v", bid5VolumeOnMarket);
		cachedInstrument_.bid5VolumeOnMarket = bid5VolumeOnMarket;
		ret = true;
	}
	if (instrument_.ask5VolumeOnMarket != cachedInstrument_.ask5VolumeOnMarket)
	{
		auto ask5VolumeOnMarket = instrument_.ask5VolumeOnMarket;
		message_->setInt("a5v", ask5VolumeOnMarket);
		cachedInstrument_.ask5VolumeOnMarket = ask5VolumeOnMarket;
		ret = true;
	}
	/*if (instrument_.theoreticalPrice != cachedInstrument_.theoreticalPrice)
	{
		auto theoreticalPrice = instrument_.theoreticalPrice;
		message_->setInt("thpr", theoreticalPrice);
		cachedInstrument_.theoreticalPrice = theoreticalPrice;
		ret = true;
	}
	if (instrument_.theoreticalVolatility != cachedInstrument_.theoreticalVolatility)
	{
		auto theoreticalVolatility = instrument_.theoreticalVolatility;
		message_->setInt("thvl", theoreticalVolatility);
		cachedInstrument_.theoreticalVolatility = theoreticalVolatility;
		ret = true;
	}*/
	if (instrument_.pCurve != cachedInstrument_.pCurve)
    {
        auto pCurve = instrument_.pCurve;
        message_->setString("crve",pCurve ?  pCurve->getName() : "");
        cachedInstrument_.pCurve = pCurve;
        ret = true;
    }

    if (instrument_.targetPosition != cachedInstrument_.targetPosition)
    {
        auto targetPosition = instrument_.targetPosition;
        message_->setInt("tpos", targetPosition);
        cachedInstrument_.targetPosition = targetPosition;
        ret = true;
    }
    if (instrument_.totalLongPosition != cachedInstrument_.totalLongPosition)
    {
        auto totalLongPosition = instrument_.totalLongPosition;
        message_->setInt("lPos", totalLongPosition);
        cachedInstrument_.totalLongPosition = totalLongPosition;
        ret = true;
    }
    if (instrument_.totalShortPosition != cachedInstrument_.totalShortPosition)
    {
        auto totalShortPosition = instrument_.totalShortPosition;
        message_->setInt("sPos", totalShortPosition);
        cachedInstrument_.totalShortPosition = totalShortPosition;
        ret = true;
    }
    if (instrument_.upperLimit != cachedInstrument_.upperLimit)
    {
        int64_t upperLimit = instrument_.upperLimit;
        message_->setInt("ulim", upperLimit);
        cachedInstrument_.upperLimit = upperLimit;
        ret = true;
    }
    if (instrument_.lowerLimit != cachedInstrument_.lowerLimit)
    {
        int64_t lowerLimit = instrument_.lowerLimit;
        message_->setInt("llim", lowerLimit);
        cachedInstrument_.lowerLimit = lowerLimit;
        ret = true;
    }
	if (instrument_.presettlePrice != cachedInstrument_.presettlePrice)
	{
		int presettlePrice = instrument_.presettlePrice;
		message_->setInt("pstp", presettlePrice);
		cachedInstrument_.presettlePrice = presettlePrice;
		ret = true;
	}
	if (instrument_.marketVolume != cachedInstrument_.marketVolume)
	{
		int64_t marketVolume = instrument_.marketVolume;
		message_->setLong("mktv", marketVolume);
		cachedInstrument_.marketVolume = marketVolume;
		ret = true;
	}
	if (instrument_.marketTurnover != cachedInstrument_.marketTurnover)
	{
		int64_t marketTurnover = instrument_.marketTurnover;
		message_->setLong("mktt", marketTurnover);
		cachedInstrument_.marketTurnover = marketTurnover;
		ret = true;
	}
    if (instrument_.todayLongPosition != cachedInstrument_.todayLongPosition)
    {
        auto todayLongPosition = instrument_.todayLongPosition;
        //message_->setInt("lNetOpen", todayLongPosition);
        cachedInstrument_.todayLongPosition = todayLongPosition;
        //ret = true;
    }
    if (instrument_.todayShortPosition != cachedInstrument_.todayShortPosition)
    {
        auto todayShortPosition = instrument_.todayShortPosition;
        //message_->setInt("sNetOpen", todayShortPosition);
        cachedInstrument_.todayShortPosition = todayShortPosition;
        //ret = true;
    }
    if (strcmp(instrument_.baseInstrumentId, cachedInstrument_.baseInstrumentId) != 0)
    {
        auto baseInstrumentId = instrument_.baseInstrumentId;
        message_->setString("biid", baseInstrumentId);
        STRCPY(cachedInstrument_.baseInstrumentId, baseInstrumentId);
        ret = true;
    }
    if (instrument_.optionPricingModel != cachedInstrument_.optionPricingModel)
    {
        auto optionPricingModel = instrument_.optionPricingModel;
        message_->setByte("opmd", static_cast<unsigned char>(optionPricingModel.load()));
        cachedInstrument_.optionPricingModel = optionPricingModel;
        ret = true;
    }
	if (instrument_.pYieldCurveClass != cachedInstrument_.pYieldCurveClass)
	{
		int yieldCurveId = -1;
		if (instrument_.pYieldCurveClass != nullptr)
		{
			yieldCurveId = instrument_.pYieldCurveClass->yieldCurveId;
		}
		message_->setInt("ycid", yieldCurveId);
		cachedInstrument_.pYieldCurveClass = instrument_.pYieldCurveClass;
		ret = true;
	}
    if (instrument_.isExcludeFromCurveFitting != cachedInstrument_.isExcludeFromCurveFitting)
    {
        auto isExcludeFromCurveFitting = instrument_.isExcludeFromCurveFitting;
        message_->setBoolean("exft", isExcludeFromCurveFitting);
        cachedInstrument_.isExcludeFromCurveFitting = isExcludeFromCurveFitting;
        ret = true;
    }
    if (instrument_.baseInstrumentMultiplier != cachedInstrument_.baseInstrumentMultiplier)
    {
        auto baseInstrumentMultiplier = instrument_.baseInstrumentMultiplier;
        message_->setInt("binm", baseInstrumentMultiplier);
        cachedInstrument_.baseInstrumentMultiplier = baseInstrumentMultiplier;
        ret = true;
    }
    if (instrument_.pInstrumentConsolidator &&
            cachedInstrument_.pInstrumentConsolidator &&
            instrument_.pInstrumentConsolidator->getChildInstrumentIds() != cachedInstrument_.pInstrumentConsolidator->getChildInstrumentIds())
    {
        message_->setString("ciid", toString(instrument_.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR));
        cachedInstrument_.pInstrumentConsolidator->setChildInstrumentIds(instrument_.pInstrumentConsolidator->getChildInstrumentIds());
        ret = true;
    }
    if (instrument_.tradingStatus != cachedInstrument_.tradingStatus)
    {
        auto tradingStatus = instrument_.tradingStatus;
        message_->setByte("tdst", static_cast<unsigned char>(tradingStatus.load()));
        cachedInstrument_.tradingStatus = tradingStatus;
        ret = true;
    }
    if (instrument_.minVolume != cachedInstrument_.minVolume)
    {
        auto minVolume = instrument_.minVolume;
        message_->setInt("mivo", minVolume);
        cachedInstrument_.minVolume = minVolume;
        ret = true;
    }
    if (instrument_.isResponding != cachedInstrument_.isResponding)
    {
        auto isResponding = instrument_.isResponding;
        message_->setBoolean("ires", isResponding);
        cachedInstrument_.isResponding = isResponding;
        ret = true;
    }
    if (instrument_.obligatedResponseSec != cachedInstrument_.obligatedResponseSec)
    {
        auto obligatedResponseSec = instrument_.obligatedResponseSec;
        message_->setLong("obrs", obligatedResponseSec.count());
        cachedInstrument_.obligatedResponseSec = obligatedResponseSec;
        ret = true;
    }
	if (instrument_.maxResponseDelaySec != cachedInstrument_.maxResponseDelaySec)
	{
		auto maxResponseDelaySec = instrument_.maxResponseDelaySec;
		message_->setInt("mrds", maxResponseDelaySec.count());
		cachedInstrument_.maxResponseDelaySec = maxResponseDelaySec;
		ret = true;
	}
	if (instrument_.maxTotalCancelCount != cachedInstrument_.maxTotalCancelCount)
	{
		auto maxTotalCancelCount = instrument_.maxTotalCancelCount;
		message_->setInt("mtqc", maxTotalCancelCount);
		cachedInstrument_.maxTotalCancelCount = maxTotalCancelCount;
		ret = true;
	}
	//if (instrument_.panicModeMultiplier != cachedInstrument_.panicModeMultiplier)
	//{
	//	auto panicModeMultiplier = instrument_.panicModeMultiplier;
	//	message_->setLong("pmdm", panicModeMultiplier);
	//	cachedInstrument_.panicModeMultiplier = panicModeMultiplier;
	//	ret = true;
	//}
	//if (instrument_.spreadManualMultiplier != cachedInstrument_.spreadManualMultiplier)
	//{
	//	auto spreadManualMultiplier = instrument_.spreadManualMultiplier;
	//	message_->setLong("smmt", spreadManualMultiplier);
	//	cachedInstrument_.spreadManualMultiplier = spreadManualMultiplier;
	//	ret = true;
	//}
	if (strcmp(instrument_.underlyingId, cachedInstrument_.underlyingId) != 0)
    {
        auto underlyingId = instrument_.underlyingId;
        message_->setString("ulid", underlyingId);
        STRCPY(cachedInstrument_.underlyingId, underlyingId);
        ret = true;
    }

    if(abs(instrument_.bidFader - cachedInstrument_.bidFader) >= instrument_.minimumTick)
    {
        auto bidFader = instrument_.bidFader;
        message_->setInt("bfdr",bidFader);
        cachedInstrument_.bidFader = bidFader;
        ret = true;
    }
    if(abs(instrument_.askFader - cachedInstrument_.askFader) >= instrument_.minimumTick)
    {
        auto askFader = instrument_.askFader;
        message_->setInt("afdr",askFader);
        cachedInstrument_.askFader = askFader;
        ret = true;
    }
    if(instrument_.netVolumeTraded != cachedInstrument_.netVolumeTraded)
    {
        auto netVolumeTraded = instrument_.netVolumeTraded;
        message_->setInt("nvtd",netVolumeTraded);
        cachedInstrument_.netVolumeTraded = netVolumeTraded;
        ret = true;
    }

    for (int l = 0; l < MAX_LEVEL; l++)
    {
        if (instrument_.lots[l] != cachedInstrument_.lots[l])
        {
            auto lots = instrument_.lots[l];
            message_->setInt("lots" + to_string(l), lots);
            cachedInstrument_.lots[l] = lots;
            ret = true;
        }
        if (instrument_.bidOrderPrice[l] != cachedInstrument_.bidOrderPrice[l])
        {
            auto bidOrderPrice = instrument_.bidOrderPrice[l];
            message_->setInt("bidP" + to_string(l), bidOrderPrice);
            cachedInstrument_.bidOrderPrice[l] = bidOrderPrice;
            ret = true;
        }
        if (instrument_.askOrderPrice[l] != cachedInstrument_.askOrderPrice[l])
        {
            auto askOrderPrice = instrument_.askOrderPrice[l];
            message_->setInt("askP" + to_string(l), askOrderPrice);
            cachedInstrument_.askOrderPrice[l] = askOrderPrice;
            ret = true;
        }
		if (instrument_.pStrategy[l] != cachedInstrument_.pStrategy[l])
		{
			auto pStrategy = instrument_.pStrategy[l];
			message_->setInt("stid" + to_string(l), pStrategy ? pStrategy->getId() : -1);
			cachedInstrument_.pStrategy[l] = pStrategy;
			ret = true;
		}
        if (instrument_.bidSideTradingFlag[l] != cachedInstrument_.bidSideTradingFlag[l])
        {
            int bidSideTradingFlag = instrument_.bidSideTradingFlag[l];
            message_->setByte("btfl" + to_string(l), bidSideTradingFlag);
            cachedInstrument_.bidSideTradingFlag[l] = bidSideTradingFlag;
            ret = true;
        }
        if (instrument_.askSideTradingFlag[l] != cachedInstrument_.askSideTradingFlag[l])
        {
            int askSideTradingFlag = instrument_.askSideTradingFlag[l];
            message_->setByte("atfl" + to_string(l), askSideTradingFlag);
            cachedInstrument_.askSideTradingFlag[l] = askSideTradingFlag;
            ret = true;
        }
        if (instrument_.retries[l] != cachedInstrument_.retries[l])
        {
            auto retries = instrument_.retries[l];
            message_->setInt("rtrs" + to_string(l), retries);
            cachedInstrument_.retries[l] = retries;
            ret = true;
        }
        if (instrument_.maxRetries[l] != cachedInstrument_.maxRetries[l])
        {
            auto maxRetries = instrument_.maxRetries[l];
            message_->setInt("mart" + to_string(l), maxRetries);
            cachedInstrument_.maxRetries[l] = maxRetries;
            ret = true;
        }

        if (instrument_.bidVolume[l] != cachedInstrument_.bidVolume[l])
        {
            auto bidVolume = instrument_.bidVolume[l];
            message_->setInt("bidV" + to_string(l), bidVolume);
            cachedInstrument_.bidVolume[l] = bidVolume;
            ret = true;
        }
        if (instrument_.askVolume[l] != cachedInstrument_.askVolume[l])
        {
            auto askVolume = instrument_.askVolume[l];
            message_->setInt("askV" + to_string(l), askVolume);
            cachedInstrument_.askVolume[l] = askVolume;
            ret = true;
        }
        if (instrument_.bidQuantity[l] != cachedInstrument_.bidQuantity[l])
        {
            auto bidQuantity = instrument_.bidQuantity[l];
            //message_->setInt("bidQ" + to_string(l), bidQuantity);
            cachedInstrument_.bidQuantity[l] = bidQuantity;
            //ret = true;
        }
        if (instrument_.askQuantity[l] != cachedInstrument_.askQuantity[l])
        {
            auto askQuantity = instrument_.askQuantity[l];
            //message_->setInt("askQ" + to_string(l), askQuantity);
            cachedInstrument_.askQuantity[l] = askQuantity;
            //ret = true;
        }
        if (instrument_.bidSideTraded[l] != cachedInstrument_.bidSideTraded[l])
        {
            auto bidSideTraded = instrument_.bidSideTraded[l];
            message_->setInt("bdtd" + to_string(l), bidSideTraded);
            cachedInstrument_.bidSideTraded[l] = bidSideTraded;
            ret = true;
        }
        if (instrument_.askSideTraded[l] != cachedInstrument_.askSideTraded[l])
        {
            auto askSideTraded = instrument_.askSideTraded[l];
            message_->setInt("aktd" + to_string(l), askSideTraded);
            cachedInstrument_.askSideTraded[l] = askSideTraded;
            ret = true;
        }
		if (instrument_.bidSideTradedToClear[l] != cachedInstrument_.bidSideTradedToClear[l])
		{
			auto bidSideTradedToClear = instrument_.bidSideTradedToClear[l];
			message_->setInt("bstc" + to_string(l), bidSideTradedToClear);
			cachedInstrument_.bidSideTradedToClear[l] = bidSideTradedToClear;
			ret = true;
		}
		if (instrument_.askSideTradedToClear[l] != cachedInstrument_.askSideTradedToClear[l])
		{
			auto askSideTradedToClear = instrument_.askSideTradedToClear[l];
			message_->setInt("astc" + to_string(l), askSideTradedToClear);
			cachedInstrument_.askSideTradedToClear[l] = askSideTradedToClear;
			ret = true;
		}
        if (instrument_.volatilityBidSpread[l] != cachedInstrument_.volatilityBidSpread[l])
        {
            auto volatilityBidSpread = instrument_.volatilityBidSpread[l];
            message_->setInt("vobd" + to_string(l), volatilityBidSpread);
            cachedInstrument_.volatilityBidSpread[l] = volatilityBidSpread;
            ret = true;
        }
        if (instrument_.volatilityAskSpread[l] != cachedInstrument_.volatilityAskSpread[l])
        {
            auto volatilityAskSpread = instrument_.volatilityAskSpread[l];
            message_->setInt("voak" + to_string(l), volatilityAskSpread);
            cachedInstrument_.volatilityAskSpread[l] = volatilityAskSpread;
            ret = true;
        }
        if (instrument_.baseBidSpread[l] != cachedInstrument_.baseBidSpread[l])
        {
            auto baseBidSpread = instrument_.baseBidSpread[l];
            message_->setInt("bobd" + to_string(l), baseBidSpread);
            cachedInstrument_.baseBidSpread[l] = baseBidSpread;
            ret = true;
        }
        if (instrument_.baseAskSpread[l] != cachedInstrument_.baseAskSpread[l])
        {
            auto baseAskSpread = instrument_.baseAskSpread[l];
            message_->setInt("boak" + to_string(l), baseAskSpread);
            cachedInstrument_.baseAskSpread[l] = baseAskSpread;
            ret = true;
        }
        if (instrument_.bidSideTradesAllowed[l] != cachedInstrument_.bidSideTradesAllowed[l])
        {
            auto bidSideTradesAllowed = instrument_.bidSideTradesAllowed[l];
            message_->setInt("bdal" + to_string(l), bidSideTradesAllowed);
            cachedInstrument_.bidSideTradesAllowed[l] = bidSideTradesAllowed;
            ret = true;
        }
        if( instrument_.askSideTradesAllowed[l] != cachedInstrument_.askSideTradesAllowed[l])
        {
            auto askSideTradesAllowed = instrument_.askSideTradesAllowed[l];
            message_->setInt("akal" + to_string(l), askSideTradesAllowed);
            cachedInstrument_.askSideTradesAllowed[l] = askSideTradesAllowed;
            ret = true;
        }
		if (instrument_.bidSideTradesAutoClearAllowed[l] != cachedInstrument_.bidSideTradesAutoClearAllowed[l])
		{
			auto bidSideTradesAutoClearAllowed = instrument_.bidSideTradesAutoClearAllowed[l];
			message_->setInt("baca" + to_string(l), bidSideTradesAutoClearAllowed);
			cachedInstrument_.bidSideTradesAutoClearAllowed[l] = bidSideTradesAutoClearAllowed;
			ret = true;
		}
		if (instrument_.askSideTradesAutoClearAllowed[l] != cachedInstrument_.askSideTradesAutoClearAllowed[l])
		{
			auto askSideTradesAutoClearAllowed = instrument_.askSideTradesAutoClearAllowed[l];
			message_->setInt("aaca" + to_string(l), askSideTradesAutoClearAllowed);
			cachedInstrument_.askSideTradesAutoClearAllowed[l] = askSideTradesAutoClearAllowed;
			ret = true;
		}
        if (instrument_.bidSideStatus[l] != cachedInstrument_.bidSideStatus[l])
        {
            auto bidSideStatus = instrument_.bidSideStatus[l];
            message_->setByte("bsst" + to_string(l), (unsigned char)bidSideStatus);
            cachedInstrument_.bidSideStatus[l] = bidSideStatus;
            ret = true;
        }
        if (instrument_.askSideStatus[l] != cachedInstrument_.askSideStatus[l])
        {
            auto askSideStatus = instrument_.askSideStatus[l];
            message_->setByte("asst" + to_string(l), (unsigned char)askSideStatus);
            cachedInstrument_.askSideStatus[l] = askSideStatus;
            ret = true;
        }
        if (instrument_.bidInternalId[l] != cachedInstrument_.bidInternalId[l])
        {
            auto bidInternalId = instrument_.bidInternalId[l];
            //message_->setInt("bidInternalId" + to_string(l), bidInternalId);
            cachedInstrument_.bidInternalId[l] = bidInternalId;
            //ret = true;
        }
        if (instrument_.askInternalId[l] != cachedInstrument_.askInternalId[l])
        {
            auto askInternalId = instrument_.askInternalId[l];
            //message_->setInt("askInternalId" + to_string(l), askInternalId);
            cachedInstrument_.askInternalId[l] = askInternalId;
            //ret = true;
        }
        if (instrument_.sensitivity[l] != cachedInstrument_.sensitivity[l])
        {
            auto sensitivity = instrument_.sensitivity[l];
            message_->setInt("sstv" + to_string(l), sensitivity);
            cachedInstrument_.sensitivity[l] = sensitivity;
            ret = true;
        }
        if (instrument_.errorId[l] != cachedInstrument_.errorId[l])
        {
            auto errorId = instrument_.errorId[l];
            message_->setInt("erid" + to_string(l), errorId);
            cachedInstrument_.errorId[l] = errorId;
            ret = true;
        }
		if (*instrument_.suggestedBidPrice[l] != *cachedInstrument_.suggestedBidPrice[l])
		{
			int suggestedBidPrice = *instrument_.suggestedBidPrice[l];
			message_->setInt("thbp" + to_string(l), suggestedBidPrice);
			cachedInstrument_.suggestedBidPrice[l] = suggestedBidPrice;
			ret = true;
		}
		if (*instrument_.suggestedAskPrice[l] != *cachedInstrument_.suggestedAskPrice[l])
		{
			int suggestedAskPrice = *instrument_.suggestedAskPrice[l];
			message_->setInt("thap" + to_string(l), suggestedAskPrice);
			cachedInstrument_.suggestedAskPrice[l] = suggestedAskPrice;
			ret = true;
		}
    }
    return ret;
}

string toString(Trade const& trade_)
{
    stringstream ss;
    ss << "tid" << LEVEL_3_DELIMINATOR << trade_.tradeId << LEVEL_2_DELIMINATOR
        << "toid" <<LEVEL_3_DELIMINATOR << trade_.orderId << LEVEL_2_DELIMINATOR
        << "internalOrderId" <<LEVEL_3_DELIMINATOR << trade_.internalOrderId << LEVEL_2_DELIMINATOR
        << "tiid" <<LEVEL_3_DELIMINATOR << trade_.instrumentId << LEVEL_2_DELIMINATOR
        << "tttime" <<LEVEL_3_DELIMINATOR << trade_.tradeTime << LEVEL_2_DELIMINATOR
        << "tbs" <<LEVEL_3_DELIMINATOR << trade_.longShort << LEVEL_2_DELIMINATOR
        << "toc" <<LEVEL_3_DELIMINATOR << trade_.openClose << LEVEL_2_DELIMINATOR
        << "ttrpr" <<LEVEL_3_DELIMINATOR << trade_.tradedPrice << LEVEL_2_DELIMINATOR
        << "tradedBasePrice" <<LEVEL_3_DELIMINATOR << trade_.tradedBasePrice << LEVEL_2_DELIMINATOR
        << "delta" <<LEVEL_3_DELIMINATOR << trade_.delta << LEVEL_2_DELIMINATOR
        << "tvoltrd" <<LEVEL_3_DELIMINATOR << trade_.volumeTraded << LEVEL_2_DELIMINATOR
        << "tcmns" <<LEVEL_3_DELIMINATOR << trade_.comments << LEVEL_2_DELIMINATOR
        << "tsid" <<LEVEL_3_DELIMINATOR << trade_.strategyId << LEVEL_2_DELIMINATOR
        << "deleted" <<LEVEL_3_DELIMINATOR << trade_.isDeleted << LEVEL_2_DELIMINATOR
        << "tpid" <<LEVEL_3_DELIMINATOR << trade_.portfolioId;
    return ss.str();
}

string toString(Portfolio const& portfolio_)
{
    stringstream ss;
    ss << "portfolioid" << LEVEL_3_DELIMINATOR << portfolio_.portfolioId << LEVEL_2_DELIMINATOR
        << "portfolioname" << LEVEL_3_DELIMINATOR << portfolio_.portfolioName;
    return ss.str();
}

string toString(InstrumentFilteringCondition const& filter_)
{
    stringstream ss;
    ss << "exchangeid" << LEVEL_3_DELIMINATOR << (int)filter_.exchangeId << LEVEL_2_DELIMINATOR
        << "underlyingid" << LEVEL_3_DELIMINATOR << filter_.underlyingId;
    return ss.str();
}


string toString(Instrument const& instrument_)
{
    stringstream ss;
	ss << "instrumentid" << LEVEL_3_DELIMINATOR << instrument_.instrumentId
		<< LEVEL_2_DELIMINATOR << "platformId" << LEVEL_3_DELIMINATOR << instrument_.platformId
		<< LEVEL_2_DELIMINATOR << "instrumentIndex" << LEVEL_3_DELIMINATOR << instrument_.instrumentIndex
		<< LEVEL_2_DELIMINATOR << "instrumentname" << LEVEL_3_DELIMINATOR << instrument_.instrumentName
		<< LEVEL_2_DELIMINATOR << "expirydate" << LEVEL_3_DELIMINATOR << instrument_.expDate
		<< LEVEL_2_DELIMINATOR << "kind" << LEVEL_3_DELIMINATOR << CALL_PUT_TYPE_NAMES[(int)instrument_.isCall]
		<< LEVEL_2_DELIMINATOR << "strike" << LEVEL_3_DELIMINATOR << instrument_.strike
		<< LEVEL_2_DELIMINATOR << "multiplier" << LEVEL_3_DELIMINATOR << instrument_.instrumentMultiplier
		<< LEVEL_2_DELIMINATOR << "underlyingid" << LEVEL_3_DELIMINATOR << instrument_.underlyingId
		<< LEVEL_2_DELIMINATOR << "upperlimit" << LEVEL_3_DELIMINATOR << instrument_.upperLimit
		<< LEVEL_2_DELIMINATOR << "lowerlimit" << LEVEL_3_DELIMINATOR << instrument_.lowerLimit
		<< LEVEL_2_DELIMINATOR << "marketVolume" << LEVEL_3_DELIMINATOR << instrument_.marketVolume
		<< LEVEL_2_DELIMINATOR << "marketTurnover" << LEVEL_3_DELIMINATOR << instrument_.marketTurnover
		<< LEVEL_2_DELIMINATOR << "longposition" << LEVEL_3_DELIMINATOR << instrument_.totalLongPosition
		<< LEVEL_2_DELIMINATOR << "shortposition" << LEVEL_3_DELIMINATOR << instrument_.totalShortPosition
		<< LEVEL_2_DELIMINATOR << "longNetOpen" << LEVEL_3_DELIMINATOR << instrument_.todayLongPosition
		<< LEVEL_2_DELIMINATOR << "shortNetOpen" << LEVEL_3_DELIMINATOR << instrument_.todayShortPosition
		<< LEVEL_2_DELIMINATOR << "precloseprice" << LEVEL_3_DELIMINATOR << instrument_.preclosePrice
		<< LEVEL_2_DELIMINATOR << "presettleprice" << LEVEL_3_DELIMINATOR << instrument_.presettlePrice
		<< LEVEL_2_DELIMINATOR << "mintickmul" << LEVEL_3_DELIMINATOR << instrument_.minTickMultiplier
		<< LEVEL_2_DELIMINATOR << "mintick" << LEVEL_3_DELIMINATOR << instrument_.minimumTick
		<< LEVEL_2_DELIMINATOR << "cpmap" << LEVEL_3_DELIMINATOR << instrument_.callPutMapIndex
		<< LEVEL_2_DELIMINATOR << "strategyid" << LEVEL_3_DELIMINATOR << toString(instrument_.pStrategy)
		<< LEVEL_2_DELIMINATOR << "exchangeid" << LEVEL_3_DELIMINATOR << instrument_.exchangeId
		<< LEVEL_2_DELIMINATOR << "bidsidetradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradesAllowed)
		<< LEVEL_2_DELIMINATOR << "asksidetradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradesAllowed)
		<< LEVEL_2_DELIMINATOR << "asksideautocleartradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradesAutoClearAllowed)
		<< LEVEL_2_DELIMINATOR << "bidsideautocleartradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradesAutoClearAllowed)
		<< LEVEL_2_DELIMINATOR << "bstatus" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideStatus)
		<< LEVEL_2_DELIMINATOR << "astatus" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideStatus)
		<< LEVEL_2_DELIMINATOR << "qstatus" << LEVEL_3_DELIMINATOR << toString(instrument_.quoteStatus)
		<< LEVEL_2_DELIMINATOR << "lngtraded" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTraded)
		<< LEVEL_2_DELIMINATOR << "shttraded" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTraded)
		<< LEVEL_2_DELIMINATOR << "lngtradedtoclear" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradedToClear)
		<< LEVEL_2_DELIMINATOR << "shttradedtoclear" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradedToClear)
		<< LEVEL_2_DELIMINATOR << "sensitivity" << LEVEL_3_DELIMINATOR << toString(instrument_.sensitivity)
		<< LEVEL_2_DELIMINATOR << "lots" << LEVEL_3_DELIMINATOR << toString(instrument_.lots)
		<< LEVEL_2_DELIMINATOR << "volatilitybidspread" << LEVEL_3_DELIMINATOR << toString(instrument_.volatilityBidSpread)
		<< LEVEL_2_DELIMINATOR << "volatilityaskspread" << LEVEL_3_DELIMINATOR << toString(instrument_.volatilityAskSpread)
		<< LEVEL_2_DELIMINATOR << "basebidspread" << LEVEL_3_DELIMINATOR << toString(instrument_.baseBidSpread)
		<< LEVEL_2_DELIMINATOR << "baseaskspread" << LEVEL_3_DELIMINATOR << toString(instrument_.baseAskSpread)
		<< LEVEL_2_DELIMINATOR << "theoreticalvolatility" << LEVEL_3_DELIMINATOR << instrument_.theoreticalVolatility
		<< LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << instrument_.theoreticalPrice
		<< LEVEL_2_DELIMINATOR << "offsetadjustment" << LEVEL_3_DELIMINATOR << instrument_.offsetAdjustment
		<< LEVEL_2_DELIMINATOR << "volatilityadjustment" << LEVEL_3_DELIMINATOR << instrument_.volatilityAdjustment
		<< LEVEL_2_DELIMINATOR << "bidoffset" << LEVEL_3_DELIMINATOR << instrument_.bidOffset
		<< LEVEL_2_DELIMINATOR << "askoffset" << LEVEL_3_DELIMINATOR << instrument_.askOffset
		<< LEVEL_2_DELIMINATOR << "baseinstrumentid" << LEVEL_3_DELIMINATOR << instrument_.baseInstrumentId
		<< LEVEL_2_DELIMINATOR << "errorid" << LEVEL_3_DELIMINATOR << toString(instrument_.errorId)
		<< LEVEL_2_DELIMINATOR << "mbid1p" << LEVEL_3_DELIMINATOR << instrument_.bid1PriceOnMarket
		<< LEVEL_2_DELIMINATOR << "mbid1v" << LEVEL_3_DELIMINATOR << instrument_.bid1VolumeOnMarket
		<< LEVEL_2_DELIMINATOR << "mask1p" << LEVEL_3_DELIMINATOR << instrument_.ask1PriceOnMarket
		<< LEVEL_2_DELIMINATOR << "mask1v" << LEVEL_3_DELIMINATOR << instrument_.ask1VolumeOnMarket
		<< LEVEL_2_DELIMINATOR << "atflag" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradingFlag)
		<< LEVEL_2_DELIMINATOR << "btflag" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradingFlag)
		<< LEVEL_2_DELIMINATOR << "lngorigvol" << LEVEL_3_DELIMINATOR << toString(instrument_.bidQuantity)
		<< LEVEL_2_DELIMINATOR << "shtorigvol" << LEVEL_3_DELIMINATOR << toString(instrument_.askQuantity)
		<< LEVEL_2_DELIMINATOR << "lngvol" << LEVEL_3_DELIMINATOR << toString(instrument_.bidVolume)
		<< LEVEL_2_DELIMINATOR << "shtvol" << LEVEL_3_DELIMINATOR << toString(instrument_.askVolume)
		<< LEVEL_2_DELIMINATOR << "lngioid" << LEVEL_3_DELIMINATOR << toString(instrument_.bidInternalId)
		<< LEVEL_2_DELIMINATOR << "shtioid" << LEVEL_3_DELIMINATOR << toString(instrument_.askInternalId)
		<< LEVEL_2_DELIMINATOR << "lngoid" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideOrderId)
		<< LEVEL_2_DELIMINATOR << "shtoid" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideOrderId)
		<< LEVEL_2_DELIMINATOR << "lngpr" << LEVEL_3_DELIMINATOR << toString(instrument_.bidOrderPrice)
		<< LEVEL_2_DELIMINATOR << "shtpr" << LEVEL_3_DELIMINATOR << toString(instrument_.askOrderPrice)
		<< LEVEL_2_DELIMINATOR << "maxretries" << LEVEL_3_DELIMINATOR << toString(instrument_.maxRetries)
		<< LEVEL_2_DELIMINATOR << "curve" << LEVEL_3_DELIMINATOR << (instrument_.pCurve ? instrument_.pCurve->getName() : "")
		<< LEVEL_2_DELIMINATOR << "theta" << LEVEL_3_DELIMINATOR << instrument_.theta
		<< LEVEL_2_DELIMINATOR << "vega" << LEVEL_3_DELIMINATOR << instrument_.vega
		<< LEVEL_2_DELIMINATOR << "delta" << LEVEL_3_DELIMINATOR << instrument_.skewCashDelta
		<< LEVEL_2_DELIMINATOR << "gamma" << LEVEL_3_DELIMINATOR << instrument_.skewCashGamma
		<< LEVEL_2_DELIMINATOR << "isExcludeFromCurveFitting" << LEVEL_3_DELIMINATOR << instrument_.isExcludeFromCurveFitting
		<< LEVEL_2_DELIMINATOR << "pricingModel" << LEVEL_3_DELIMINATOR << static_cast<int>(instrument_.optionPricingModel.load())
		<< LEVEL_2_DELIMINATOR << "instrumentType" << LEVEL_3_DELIMINATOR << static_cast<int>(instrument_.instrumentType)
		<< LEVEL_2_DELIMINATOR << "consolidatorType" << LEVEL_3_DELIMINATOR << static_cast<int>(instrument_.pInstrumentConsolidator ? instrument_.pInstrumentConsolidator->getType() : ConsolidatorType::NoConsolidator)
		<< LEVEL_2_DELIMINATOR << "childInstruments" << LEVEL_3_DELIMINATOR << (instrument_.pInstrumentConsolidator ? toString(instrument_.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) : "")
		<< LEVEL_2_DELIMINATOR << "retries" << LEVEL_3_DELIMINATOR << toString(instrument_.retries)
		<< LEVEL_2_DELIMINATOR << "totalCancelCount" << LEVEL_3_DELIMINATOR << instrument_.totalCancelCount
		<< LEVEL_2_DELIMINATOR << "maxTotalCancelCount" << LEVEL_3_DELIMINATOR << instrument_.maxTotalCancelCount
		<< LEVEL_2_DELIMINATOR << "totalSendCount" << LEVEL_3_DELIMINATOR << instrument_.totalSendCount
		<< LEVEL_2_DELIMINATOR << "selfOrderSentVolume" << LEVEL_3_DELIMINATOR << instrument_.selfOrderSentVolume
		<< LEVEL_2_DELIMINATOR << "statisticTradingDay" << LEVEL_3_DELIMINATOR << instrument_.statisticTradingDay;
    return ss.str();
}

string toString(const std::vector<std::string>& keyValuePairs_)
{
    stringstream ss;
    for (auto it = keyValuePairs_. begin(); it < keyValuePairs_.end(); it++)
    {
        ss << (*it) << LEVEL_2_DELIMINATOR;
    }
    string ret = ss.str();
    return ret;
}

string toString(Risk const& risk_)
{
    stringstream ss;
    ss << "instrumentid" << LEVEL_3_DELIMINATOR << risk_.instrumentId;
    ss << LEVEL_2_DELIMINATOR << "portfolioid" << LEVEL_3_DELIMINATOR << risk_.portfolioId;
    ss << LEVEL_2_DELIMINATOR << "exchangeid" << LEVEL_3_DELIMINATOR << risk_.exchangeId;
    ss << LEVEL_2_DELIMINATOR << "longposition" << LEVEL_3_DELIMINATOR << risk_.longPosition;
    ss << LEVEL_2_DELIMINATOR << "shortposition" << LEVEL_3_DELIMINATOR << risk_.shortPosition;
    ss << LEVEL_2_DELIMINATOR << "skewcashdelta" << LEVEL_3_DELIMINATOR << risk_.skewCashDelta;
    ss << LEVEL_2_DELIMINATOR << "skewcashgamma" << LEVEL_3_DELIMINATOR << risk_.skewCashGamma;
    ss << LEVEL_2_DELIMINATOR << "vega" << LEVEL_3_DELIMINATOR << risk_.vega;
    ss << LEVEL_2_DELIMINATOR << "theta" << LEVEL_3_DELIMINATOR << risk_.theta;
    ss << LEVEL_2_DELIMINATOR << "slope" << LEVEL_3_DELIMINATOR << risk_.slope;
    ss << LEVEL_2_DELIMINATOR << "updatetime" << LEVEL_3_DELIMINATOR << risk_.updateTime;
    ss << LEVEL_2_DELIMINATOR << "marketpositionpnl" << LEVEL_3_DELIMINATOR << risk_.marketPositionPnL;
    ss << LEVEL_2_DELIMINATOR << "markettradingpnl" << LEVEL_3_DELIMINATOR << risk_.marketTradingPnL;
    ss << LEVEL_2_DELIMINATOR << "theoreticalpositionpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalPositionPnL;
    ss << LEVEL_2_DELIMINATOR << "marketPrice" << LEVEL_3_DELIMINATOR << risk_.marketPrice;
    ss << LEVEL_2_DELIMINATOR << "theoreticaltradingpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalTradingPnL;
    ss << LEVEL_2_DELIMINATOR << "theoreticalvolatility" << LEVEL_3_DELIMINATOR << risk_.theoreticalVolatility;
    ss << LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalPrice;
    ss << LEVEL_2_DELIMINATOR << "theoreticalbaseprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalBasePrice;
    ss << LEVEL_2_DELIMINATOR << "intradaylongposition" << LEVEL_3_DELIMINATOR << risk_.intradayLongPosition;
    ss << LEVEL_2_DELIMINATOR << "intradayshortposition" << LEVEL_3_DELIMINATOR << risk_.intradayShortPosition;
    ss << LEVEL_2_DELIMINATOR << "averagebuyprice" << LEVEL_3_DELIMINATOR << risk_.averageBuyPrice;
    ss << LEVEL_2_DELIMINATOR << "averagesellprice" << LEVEL_3_DELIMINATOR << risk_.averageSellPrice;
    ss << LEVEL_2_DELIMINATOR << "theoreticalbeforeresetpositionpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalBeforeResetPositionPnL;
    ss << LEVEL_2_DELIMINATOR << "theoreticalafterresettradingpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalAfterResetTradingPnL;
    return ss.str();
}

string toString(PortfolioAdjust const& adjust_)
{
	stringstream ss;
	ss << "originPortfolioId" << LEVEL_3_DELIMINATOR << adjust_.originPortfolioId
		<< LEVEL_2_DELIMINATOR << "targetPortfolioId" << LEVEL_3_DELIMINATOR << adjust_.targetPortfolioId
		<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << adjust_.instrumentId
		<< LEVEL_2_DELIMINATOR << "exchangeId" << LEVEL_3_DELIMINATOR << adjust_.exchangeId
		<< LEVEL_2_DELIMINATOR << "newTargetLongPosition" << LEVEL_3_DELIMINATOR << adjust_.newTargetLongPosition
		<< LEVEL_2_DELIMINATOR << "newTargetShortPosition" << LEVEL_3_DELIMINATOR << adjust_.newTargetShortPosition;
	return ss.str();
}

string toString(PositionRecord const& positionRecord_)
{
	stringstream ss;
	ss << "instrumentid" << LEVEL_3_DELIMINATOR << positionRecord_.instrumentId;
	ss << LEVEL_2_DELIMINATOR << "portfolioid" << LEVEL_3_DELIMINATOR << positionRecord_.portfolioId;
	ss << LEVEL_2_DELIMINATOR << "exchangeid" << LEVEL_3_DELIMINATOR << positionRecord_.exchangeId;
	ss << LEVEL_2_DELIMINATOR << "longposition" << LEVEL_3_DELIMINATOR << positionRecord_.longPosition;
	ss << LEVEL_2_DELIMINATOR << "shortposition" << LEVEL_3_DELIMINATOR << positionRecord_.shortPosition;
	ss << LEVEL_2_DELIMINATOR << "averagebuyprice" << LEVEL_3_DELIMINATOR << positionRecord_.averageBuyPrice;
	ss << LEVEL_2_DELIMINATOR << "averagesellprice" << LEVEL_3_DELIMINATOR << positionRecord_.averageSellPrice;
	ss << LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << positionRecord_.theoreticalPrice;
	ss << LEVEL_2_DELIMINATOR << "updatetime" << LEVEL_3_DELIMINATOR << positionRecord_.updateTime;
	return ss.str();
}

string toString(ExpirySetting const& expirySetting_)
{
	stringstream ss;
	ss << "exchangeId" << LEVEL_3_DELIMINATOR << expirySetting_.exchangeId
	 << LEVEL_2_DELIMINATOR << "underlyingId" << LEVEL_3_DELIMINATOR << expirySetting_.underlyingId
	 << LEVEL_2_DELIMINATOR << "expDate" << LEVEL_3_DELIMINATOR << expirySetting_.expDate
	 << LEVEL_2_DELIMINATOR << "isDeleted" << LEVEL_3_DELIMINATOR << expirySetting_.isDeleted
	 << LEVEL_2_DELIMINATOR << "minTickMultiplier" << LEVEL_3_DELIMINATOR << expirySetting_.minTickMultiplier
	 << LEVEL_2_DELIMINATOR << "baseOffset" << LEVEL_3_DELIMINATOR << expirySetting_.baseOffset
	 << LEVEL_2_DELIMINATOR << "volOffset" << LEVEL_3_DELIMINATOR << expirySetting_.volOffset
	 << LEVEL_2_DELIMINATOR << "panicModeMultiplier" << LEVEL_3_DELIMINATOR << expirySetting_.panicModeMultiplier
	 << LEVEL_2_DELIMINATOR << "spreadManualMultiplier" << LEVEL_3_DELIMINATOR << expirySetting_.spreadManualMultiplier;
	return ss.str();
}

string toString(QuoteRequest const& quoteRequest_)
{
	stringstream ss;
	ss << "exchangeId" << LEVEL_3_DELIMINATOR << quoteRequest_.exchangeId
		<< LEVEL_2_DELIMINATOR << "instrumentId" << LEVEL_3_DELIMINATOR << quoteRequest_.instrumentId
		<< LEVEL_2_DELIMINATOR << "quoteRequestId" << LEVEL_3_DELIMINATOR << quoteRequest_.quoteRequestId
		<< LEVEL_2_DELIMINATOR << "exchangeTime" << LEVEL_3_DELIMINATOR << quoteRequest_.exchangeTime
		<< LEVEL_2_DELIMINATOR << "responsedFlag" << LEVEL_3_DELIMINATOR << quoteRequest_.responsedFlag
		<< LEVEL_2_DELIMINATOR << "internalQuoteRequestId" << LEVEL_3_DELIMINATOR << quoteRequest_.internalQuoteRequestId;
	return ss.str();
}

template<typename Out>
void split(const std::string &s, char delim, Out result)
{
    std::stringstream ss;
    ss.str(s);
    std::string item;
    while (std::getline(ss, item, delim))
    {
        *(result++) = item;
    }
}
std::vector<std::string> split(const std::string &s, char delim)
{
    std::vector<std::string> elems;
    split(s, delim, std::back_inserter(elems));
    return elems;
}

ExchangeId translateRootnetExchangeId(std::string const& exchangeId_)
{
    if (!exchangeId_.empty())
    {
        switch (exchangeId_[0])
        {
            case '0':
            case '2':
            case 'X':
                return SSE;
                break;
            case '1':
            case '3':
            case 'Y':
                return SZSE;
                break;
            case 'F':
                return CFFEX;
                break;
            case 'D':
                return DCE;
                break;
            case 'Z':
                return CZCE;
                break;
            case 'S':
                return SHFE;
                break;
            default:
                return UNKNOWN_EXCHANGE;
                break;
        }
    }
    else
    {
        return UNKNOWN_EXCHANGE;
    }
}

ExchangeId translateCtpExchangeId(std::string const& exchangeId_)
{
    if (exchangeId_ == "SSE")
    {
        return SSE;
    }
    else if (exchangeId_ == "SZSE")
    {
        return SZSE;
    }
    else if (exchangeId_ == "CFFEX")
    {
        return CFFEX;
    }
    else if (exchangeId_ == "SHFE")
    {
        return SHFE;
    }
    else if (exchangeId_ == "DCE")
    {
        return DCE;
    }
    else if (exchangeId_ == "CZCE")
    {
        return CZCE;
    }
    else
    {
        return UNKNOWN_EXCHANGE;
    }
}

ExchangeId translateEsunnyExchangeId(std::string const& exchangeId_)
{
	if (exchangeId_ == "ZCE")
	{
		return CZCE;
	}
	else if (exchangeId_ == "CFFEX")
	{
		return CFFEX;
	}
	else if (exchangeId_ == "DCE")
	{
		return DCE;
	}
	else if (exchangeId_ == "SHFE")
	{
		return SHFE;
	}
	else if (exchangeId_ == "INE")
	{
		return INE;
	}
	else
	{
		return UNKNOWN_EXCHANGE;
	}
}

void initializeLogger(const string &loggerName_, int singleFileSize_, int numOfFile_)
{
    //SharedAppenderPtr pConsoleAppender(new ConsoleAppender());
    std::string loggerFileName = loggerName_ + ".log";
    SharedAppenderPtr pFileAppender(new RollingFileAppender(stringToTString(loggerFileName), singleFileSize_, numOfFile_));
    Layout* pPatternLayout = new PatternLayout(stringToTString("%D{%Y-%m-%d %H:%M:%S.%Q} %-5p - %m[%l]%n"));
    //Layout* pPatternLayout1 = new PatternLayout("%D{%Y-%m-%d %H:%M:%S.%q} %-5p - %m[%l]%n");
    //pConsoleAppender->setLayout(std::auto_ptr<Layout>(pPatternLayout1));
    pFileAppender->setLayout(std::unique_ptr<Layout>(pPatternLayout));
    SharedAppenderPtr pAsyncAppender( new AsyncAppender(pFileAppender, 100000));
    if (Logger::exists(stringToTString(loggerName_))) return;
    auto logger = Logger::getInstance(stringToTString(loggerName_));
    logger.setLogLevel(ALL_LOG_LEVEL);
    //logger.addAppender(pConsoleAppender);
    logger.addAppender(pAsyncAppender);
}

log4cplus::tstring stringToTString(const string &str_)
{
    //在Linux环境下不做任何处理，因为已经是wstring
    return str_;
}


tostream& operator<<(log4cplus::tostream& os, Trade const& tradeFeed)
{
    os << "TradeFeed={" << toString(tradeFeed) << "}";
    return os;
}

tostream& operator<<(log4cplus::tostream& os, Order const& orderFeed)
{
    os << "Order={"
        << "InstrumentId" <<LEVEL_3_DELIMINATOR << orderFeed.instrumentId << LEVEL_1_DELIMINATOR
        << "InternalOrderId" <<LEVEL_3_DELIMINATOR << orderFeed.internalOrderId << LEVEL_1_DELIMINATOR
        << "OrderID" <<LEVEL_3_DELIMINATOR << orderFeed.orderId << LEVEL_1_DELIMINATOR
        << "StrategyID" <<LEVEL_3_DELIMINATOR << orderFeed.strategyId << LEVEL_1_DELIMINATOR
        << "PortfolioID" <<LEVEL_3_DELIMINATOR << orderFeed.portfolioId << LEVEL_1_DELIMINATOR
        << "PlatformId" <<LEVEL_3_DELIMINATOR << orderFeed.platformId << LEVEL_1_DELIMINATOR
        << "SourceId" <<LEVEL_3_DELIMINATOR << orderFeed.sourceId << LEVEL_1_DELIMINATOR
        << "LongShort" <<LEVEL_3_DELIMINATOR << orderFeed.longShort << LEVEL_1_DELIMINATOR
        << "OpenClose" <<LEVEL_3_DELIMINATOR << orderFeed.openClose << LEVEL_1_DELIMINATOR
        << "MatchCondition" <<LEVEL_3_DELIMINATOR << orderFeed.matchCondition << LEVEL_1_DELIMINATOR
        << "Quantity" << LEVEL_3_DELIMINATOR << orderFeed.volumeOriginalTotal << LEVEL_1_DELIMINATOR
        << "OrderPrice" <<LEVEL_3_DELIMINATOR << orderFeed.orderPrice << LEVEL_1_DELIMINATOR
        << "BasePrice" <<LEVEL_3_DELIMINATOR << orderFeed.basePrice << LEVEL_1_DELIMINATOR
        << "OrderStatus" << LEVEL_3_DELIMINATOR << orderFeed.orderStatus << LEVEL_1_DELIMINATOR
        << "TradedPrice" <<LEVEL_3_DELIMINATOR << orderFeed.tradedPrice << LEVEL_1_DELIMINATOR
        << "VolumeTraded" <<LEVEL_3_DELIMINATOR << orderFeed.volumeTraded << LEVEL_1_DELIMINATOR
        << "VolumeTotal" <<LEVEL_3_DELIMINATOR << orderFeed.volumeTotal << LEVEL_1_DELIMINATOR
        << "ErrorMessage" <<LEVEL_3_DELIMINATOR << orderFeed.errorMessage << LEVEL_1_DELIMINATOR
        << "LastUpdateTime" <<LEVEL_3_DELIMINATOR << orderFeed.lastUpdateTime << LEVEL_1_DELIMINATOR
        << "Level" <<LEVEL_3_DELIMINATOR << orderFeed.level << LEVEL_1_DELIMINATOR
        << "LastTradedTime" <<LEVEL_3_DELIMINATOR << orderFeed.lastTradedTime << LEVEL_1_DELIMINATOR
		<< "Comments" << LEVEL_3_DELIMINATOR << orderFeed.comments
        << "}";
    return os;
}
tostream& operator<<(log4cplus::tostream& os, Quote const& quoteFeed)
{
    os << "Quote={"
        << "instrumentId" <<LEVEL_3_DELIMINATOR << quoteFeed.instrumentId << LEVEL_1_DELIMINATOR
        << "internalQuoteId" <<LEVEL_3_DELIMINATOR << quoteFeed.internalQuoteId << LEVEL_1_DELIMINATOR
        << "prevInternalQuoteId" <<LEVEL_3_DELIMINATOR << quoteFeed.prevInternalQuoteId << LEVEL_1_DELIMINATOR
        << "bidInternalOrderId" <<LEVEL_3_DELIMINATOR << quoteFeed.bidInternalOrderId << LEVEL_1_DELIMINATOR
        << "askInternalOrderId" <<LEVEL_3_DELIMINATOR << quoteFeed.askInternalOrderId << LEVEL_1_DELIMINATOR
        << "quoteID" <<LEVEL_3_DELIMINATOR << quoteFeed.quoteId << LEVEL_1_DELIMINATOR
        << "quoteRequestId" <<LEVEL_3_DELIMINATOR << quoteFeed.quoteRequestId << LEVEL_1_DELIMINATOR
        << "bidOrderID" <<LEVEL_3_DELIMINATOR << quoteFeed.bidOrderId << LEVEL_1_DELIMINATOR
        << "askOrderID" <<LEVEL_3_DELIMINATOR << quoteFeed.askOrderId << LEVEL_1_DELIMINATOR
        << "bidOpenClose" <<LEVEL_3_DELIMINATOR << quoteFeed.bidOpenClose << LEVEL_1_DELIMINATOR
        << "askOpenClose" <<LEVEL_3_DELIMINATOR << quoteFeed.askOpenClose << LEVEL_1_DELIMINATOR
        << "bidVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidVolumeOriginalTotal << LEVEL_1_DELIMINATOR
        << "askVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askVolumeOriginalTotal << LEVEL_1_DELIMINATOR
        << "bidVolumeTraded" <<LEVEL_3_DELIMINATOR << quoteFeed.bidVolumeTraded << LEVEL_1_DELIMINATOR
        << "askVolumeTraded" <<LEVEL_3_DELIMINATOR << quoteFeed.askVolumeTraded << LEVEL_1_DELIMINATOR
        << "bidVolumeTotal" <<LEVEL_3_DELIMINATOR << quoteFeed.bidVolumeTotal << LEVEL_1_DELIMINATOR
        << "askVolumeTotal" <<LEVEL_3_DELIMINATOR << quoteFeed.askVolumeTotal << LEVEL_1_DELIMINATOR
        << "bidOrderPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.bidOrderPrice << LEVEL_1_DELIMINATOR
        << "askOrderPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.askOrderPrice << LEVEL_1_DELIMINATOR
        << "baseBidPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.baseBidPrice << LEVEL_1_DELIMINATOR
        << "baseAskPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.baseAskPrice << LEVEL_1_DELIMINATOR
        << "quoteStatus" << LEVEL_3_DELIMINATOR << quoteFeed.quoteStatus << LEVEL_1_DELIMINATOR
        << "bidOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.bidOrderStatus << LEVEL_1_DELIMINATOR
        << "askOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.askOrderStatus << LEVEL_1_DELIMINATOR
        << "strategyID" <<LEVEL_3_DELIMINATOR << quoteFeed.strategyId << LEVEL_1_DELIMINATOR
        << "portfolioID" <<LEVEL_3_DELIMINATOR << quoteFeed.portfolioId << LEVEL_1_DELIMINATOR
        << "platformId" <<LEVEL_3_DELIMINATOR << quoteFeed.platformId << LEVEL_1_DELIMINATOR
        << "sourceId" <<LEVEL_3_DELIMINATOR << quoteFeed.sourceId << LEVEL_1_DELIMINATOR
        << "errorMessage" <<LEVEL_3_DELIMINATOR << quoteFeed.errorMessage << LEVEL_1_DELIMINATOR
        << "insertTime" <<LEVEL_3_DELIMINATOR << quoteFeed.insertTime << LEVEL_1_DELIMINATOR
        << "cancelTime" <<LEVEL_3_DELIMINATOR << quoteFeed.cancelTime << LEVEL_1_DELIMINATOR
        << "level" <<LEVEL_3_DELIMINATOR << quoteFeed.level << LEVEL_1_DELIMINATOR
        << "lastTradedTime" <<LEVEL_3_DELIMINATOR << quoteFeed.lastTradedTime
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputOrderActionField& inputOrderActionFeed)
{
    os << "FtdcOrderActionErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "OrderActionRef" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderActionRef << LEVEL_1_DELIMINATOR
        << "OrderRef" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderRef << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.RequestID << LEVEL_1_DELIMINATOR
        << "FrontID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.FrontID << LEVEL_1_DELIMINATOR
        << "SessionID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.SessionID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "OrderSysID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderSysID << LEVEL_1_DELIMINATOR
        << "ActionFlag" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
        << "LimitPrice" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.LimitPrice << LEVEL_1_DELIMINATOR
        << "VolumeChange" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.VolumeChange << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.UserID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << inputOrderActionFeed.MacAddress
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputQuoteActionField& inputQuoteActionFeed)
{
    os << "FtdcQuoteActionErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "QuoteActionRef" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteActionRef << LEVEL_1_DELIMINATOR
        << "QuoteRef" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteRef << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.RequestID << LEVEL_1_DELIMINATOR
        << "FrontID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.FrontID << LEVEL_1_DELIMINATOR
        << "SessionID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.SessionID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "QuoteSysID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteSysID << LEVEL_1_DELIMINATOR
        << "ActionFlag" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.UserID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ClientID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << inputQuoteActionFeed.MacAddress
        << "}";
    return os;
}


tostream& operator<<(tostream& os, const CThostFtdcOrderActionField& orderActionFeed)
{
    os << "FtdcOrderActionErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << orderActionFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << orderActionFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "OrderActionRef" <<LEVEL_3_DELIMINATOR << orderActionFeed.OrderActionRef << LEVEL_1_DELIMINATOR
        << "OrderRef" <<LEVEL_3_DELIMINATOR << orderActionFeed.OrderRef << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << orderActionFeed.RequestID << LEVEL_1_DELIMINATOR
        << "FrontID" <<LEVEL_3_DELIMINATOR << orderActionFeed.FrontID << LEVEL_1_DELIMINATOR
        << "SessionID" <<LEVEL_3_DELIMINATOR << orderActionFeed.SessionID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << orderActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "OrderSysID" <<LEVEL_3_DELIMINATOR << orderActionFeed.OrderSysID << LEVEL_1_DELIMINATOR
        << "ActionFlag" <<LEVEL_3_DELIMINATOR << orderActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
        << "LimitPrice" <<LEVEL_3_DELIMINATOR << orderActionFeed.LimitPrice << LEVEL_1_DELIMINATOR
        << "VolumeChange" <<LEVEL_3_DELIMINATOR << orderActionFeed.VolumeChange << LEVEL_1_DELIMINATOR
        << "ActionDate" <<LEVEL_3_DELIMINATOR << orderActionFeed.ActionDate << LEVEL_1_DELIMINATOR
        << "ActionTime" <<LEVEL_3_DELIMINATOR << orderActionFeed.ActionTime << LEVEL_1_DELIMINATOR
        << "TraderID" <<LEVEL_3_DELIMINATOR << orderActionFeed.TraderID << LEVEL_1_DELIMINATOR
        << "InstallID" <<LEVEL_3_DELIMINATOR << orderActionFeed.InstallID << LEVEL_1_DELIMINATOR
        << "OrderLocalID" <<LEVEL_3_DELIMINATOR << orderActionFeed.OrderLocalID << LEVEL_1_DELIMINATOR
        << "ActionLocalID" <<LEVEL_3_DELIMINATOR << orderActionFeed.ActionLocalID << LEVEL_1_DELIMINATOR
        << "ParticipantID" <<LEVEL_3_DELIMINATOR << orderActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << orderActionFeed.ClientID << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << orderActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << orderActionFeed.UserID << LEVEL_1_DELIMINATOR
        << "StatusMsg" <<LEVEL_3_DELIMINATOR << gb2312ToUtf8(orderActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << orderActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "BranchID" <<LEVEL_3_DELIMINATOR << orderActionFeed.BranchID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << orderActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << orderActionFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << orderActionFeed.MacAddress
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcQuoteActionField& quoteActionFeed)
{
    os << "FtdcQuoteActionErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "QuoteActionRef" <<LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteActionRef << LEVEL_1_DELIMINATOR
        << "QuoteRef" <<LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteRef << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.RequestID << LEVEL_1_DELIMINATOR
        << "FrontID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.FrontID << LEVEL_1_DELIMINATOR
        << "SessionID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.SessionID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "QuoteSysID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteSysID << LEVEL_1_DELIMINATOR
        << "ActionFlag" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
        << "ActionDate" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ActionDate << LEVEL_1_DELIMINATOR
        << "ActionTime" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ActionTime << LEVEL_1_DELIMINATOR
        << "TraderID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.TraderID << LEVEL_1_DELIMINATOR
        << "InstallID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.InstallID << LEVEL_1_DELIMINATOR
        << "QuoteLocalID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteLocalID << LEVEL_1_DELIMINATOR
        << "ActionLocalID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ActionLocalID << LEVEL_1_DELIMINATOR
        << "ParticipantID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.ClientID << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << quoteActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.UserID << LEVEL_1_DELIMINATOR
        << "StatusMsg" <<LEVEL_3_DELIMINATOR << gb2312ToUtf8(quoteActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "BranchID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.BranchID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << quoteActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << quoteActionFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << quoteActionFeed.MacAddress
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputOrderField& inputOrderFeed)
{
    os << "FtdcOrderErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "OrderRef" <<LEVEL_3_DELIMINATOR << inputOrderFeed.OrderRef << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.UserID << LEVEL_1_DELIMINATOR
        << "OrderPriceType" <<LEVEL_3_DELIMINATOR << inputOrderFeed.OrderPriceType << LEVEL_1_DELIMINATOR
        << "Direction" <<LEVEL_3_DELIMINATOR << inputOrderFeed.Direction << LEVEL_1_DELIMINATOR
        << "CombOffsetFlag" <<LEVEL_3_DELIMINATOR << inputOrderFeed.CombOffsetFlag << LEVEL_1_DELIMINATOR
        << "CombHedgeFlag" <<LEVEL_3_DELIMINATOR << inputOrderFeed.CombHedgeFlag << LEVEL_1_DELIMINATOR
        << "LimitPrice" <<LEVEL_3_DELIMINATOR << inputOrderFeed.LimitPrice << LEVEL_1_DELIMINATOR
        << "VolumeTotalOriginal" <<LEVEL_3_DELIMINATOR << inputOrderFeed.VolumeTotalOriginal << LEVEL_1_DELIMINATOR
        << "TimeCondition" <<LEVEL_3_DELIMINATOR << inputOrderFeed.TimeCondition << LEVEL_1_DELIMINATOR
        << "GTDDate" <<LEVEL_3_DELIMINATOR << inputOrderFeed.GTDDate << LEVEL_1_DELIMINATOR
        << "VolumeCondition" <<LEVEL_3_DELIMINATOR << inputOrderFeed.VolumeCondition << LEVEL_1_DELIMINATOR
        << "MinVolume" <<LEVEL_3_DELIMINATOR << inputOrderFeed.MinVolume << LEVEL_1_DELIMINATOR
        << "ContingentCondition" <<LEVEL_3_DELIMINATOR << inputOrderFeed.ContingentCondition << LEVEL_1_DELIMINATOR
        << "StopPrice" <<LEVEL_3_DELIMINATOR << inputOrderFeed.StopPrice << LEVEL_1_DELIMINATOR
        << "ForceCloseReason" <<LEVEL_3_DELIMINATOR << inputOrderFeed.ForceCloseReason << LEVEL_1_DELIMINATOR
        << "IsAutoSuspend" <<LEVEL_3_DELIMINATOR << inputOrderFeed.IsAutoSuspend << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << inputOrderFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.RequestID << LEVEL_1_DELIMINATOR
        << "UserForceClose" <<LEVEL_3_DELIMINATOR << inputOrderFeed.UserForceClose << LEVEL_1_DELIMINATOR
        << "IsSwapOrder" <<LEVEL_3_DELIMINATOR << inputOrderFeed.IsSwapOrder << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "AccountID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.AccountID << LEVEL_1_DELIMINATOR
        << "CurrencyID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.CurrencyID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << inputOrderFeed.ClientID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << inputOrderFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << inputOrderFeed.MacAddress
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputQuoteField& inputQuoteFeed)
{
    os << "FtdcQuoteErrorFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "QuoteRef" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.QuoteRef << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.UserID << LEVEL_1_DELIMINATOR
        << "AskPrice" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.AskPrice << LEVEL_1_DELIMINATOR
        << "BidPrice" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BidPrice << LEVEL_1_DELIMINATOR
        << "AskVolume" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.AskVolume << LEVEL_1_DELIMINATOR
        << "BidVolume" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BidVolume << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.RequestID << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "AskOffsetFlag" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.AskOffsetFlag << LEVEL_1_DELIMINATOR
        << "BidOffsetFlag" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BidOffsetFlag << LEVEL_1_DELIMINATOR
        << "AskHedgeFlag" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.AskHedgeFlag << LEVEL_1_DELIMINATOR
        << "BidHedgeFlag" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BidHedgeFlag << LEVEL_1_DELIMINATOR
        << "AskOrderRef" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.AskOrderRef << LEVEL_1_DELIMINATOR
        << "BidOrderRef" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.BidOrderRef << LEVEL_1_DELIMINATOR
        << "ForQuoteSysID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.ForQuoteSysID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.ClientID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << inputQuoteFeed.MacAddress
        << "}";
    return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcOrderField& orderFeed)
{
    os << "FtdcOrderFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << orderFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << orderFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << orderFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << orderFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "InsertDate" <<LEVEL_3_DELIMINATOR << orderFeed.InsertDate << LEVEL_1_DELIMINATOR
        << "InsertTime" <<LEVEL_3_DELIMINATOR << orderFeed.InsertTime << LEVEL_1_DELIMINATOR
        << "OrderSysID" <<LEVEL_3_DELIMINATOR << orderFeed.OrderSysID << LEVEL_1_DELIMINATOR
        << "OrderRef" <<LEVEL_3_DELIMINATOR << orderFeed.OrderRef << LEVEL_1_DELIMINATOR
        << "OrderLocalID" <<LEVEL_3_DELIMINATOR << orderFeed.OrderLocalID << LEVEL_1_DELIMINATOR
        << "OrderStatus" <<LEVEL_3_DELIMINATOR << orderFeed.OrderStatus << LEVEL_1_DELIMINATOR
        << "OrderSubmitStatus" <<LEVEL_3_DELIMINATOR << orderFeed.OrderSubmitStatus << LEVEL_1_DELIMINATOR
        << "StatusMsg" <<LEVEL_3_DELIMINATOR << gb2312ToUtf8(orderFeed.StatusMsg) << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << orderFeed.RequestID << LEVEL_1_DELIMINATOR
        << "OrderPriceType" <<LEVEL_3_DELIMINATOR << orderFeed.OrderPriceType << LEVEL_1_DELIMINATOR
        << "Direction" <<LEVEL_3_DELIMINATOR << orderFeed.Direction << LEVEL_1_DELIMINATOR
        << "LimitPrice" <<LEVEL_3_DELIMINATOR << orderFeed.LimitPrice << LEVEL_1_DELIMINATOR
        << "VolumeTotalOriginal" <<LEVEL_3_DELIMINATOR << orderFeed.VolumeTotalOriginal << LEVEL_1_DELIMINATOR
        << "VolumeTraded" <<LEVEL_3_DELIMINATOR << orderFeed.VolumeTraded << LEVEL_1_DELIMINATOR
        << "VolumeTotal" <<LEVEL_3_DELIMINATOR << orderFeed.VolumeTotal << LEVEL_1_DELIMINATOR
        << "TimeCondition" <<LEVEL_3_DELIMINATOR << orderFeed.TimeCondition << LEVEL_1_DELIMINATOR
        << "GTDDate" <<LEVEL_3_DELIMINATOR << orderFeed.GTDDate << LEVEL_1_DELIMINATOR
        << "VolumeCondition" <<LEVEL_3_DELIMINATOR << orderFeed.VolumeCondition << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << orderFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "ParticipantID" <<LEVEL_3_DELIMINATOR << orderFeed.ParticipantID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << orderFeed.ClientID << LEVEL_1_DELIMINATOR
        << "ExchangeInstID" <<LEVEL_3_DELIMINATOR << orderFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
        << "TraderID" <<LEVEL_3_DELIMINATOR << orderFeed.TraderID << LEVEL_1_DELIMINATOR
        << "TradingDay" <<LEVEL_3_DELIMINATOR << orderFeed.TradingDay << LEVEL_1_DELIMINATOR
        << "SettlementID" <<LEVEL_3_DELIMINATOR << orderFeed.SettlementID << LEVEL_1_DELIMINATOR
        << "OrderSource" <<LEVEL_3_DELIMINATOR << orderFeed.OrderSource << LEVEL_1_DELIMINATOR
        << "OrderType" <<LEVEL_3_DELIMINATOR << orderFeed.OrderType << LEVEL_1_DELIMINATOR
        << "RelativeOrderSysID" <<LEVEL_3_DELIMINATOR << orderFeed.RelativeOrderSysID << LEVEL_1_DELIMINATOR
        << "ActiveTime" <<LEVEL_3_DELIMINATOR << orderFeed.ActiveTime << LEVEL_1_DELIMINATOR
        << "CancelTime" <<LEVEL_3_DELIMINATOR << orderFeed.CancelTime << LEVEL_1_DELIMINATOR
        << "}";
    return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcQuoteField& quoteFeed)
{
    os << "FtdcQuoteFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << quoteFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << quoteFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << quoteFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "QuoteRef" <<LEVEL_3_DELIMINATOR << quoteFeed.QuoteRef << LEVEL_1_DELIMINATOR
        << "AskOrderRef" <<LEVEL_3_DELIMINATOR << quoteFeed.AskOrderRef << LEVEL_1_DELIMINATOR
        << "BidOrderRef" <<LEVEL_3_DELIMINATOR << quoteFeed.BidOrderRef << LEVEL_1_DELIMINATOR
        << "QuoteStatus" <<LEVEL_3_DELIMINATOR << quoteFeed.QuoteStatus << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << quoteFeed.UserID << LEVEL_1_DELIMINATOR
        << "AskPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.AskPrice << LEVEL_1_DELIMINATOR
        << "BidPrice" <<LEVEL_3_DELIMINATOR << quoteFeed.BidPrice << LEVEL_1_DELIMINATOR
        << "AskVolume" <<LEVEL_3_DELIMINATOR << quoteFeed.AskVolume << LEVEL_1_DELIMINATOR
        << "BidVolume" <<LEVEL_3_DELIMINATOR << quoteFeed.BidVolume << LEVEL_1_DELIMINATOR
        << "RequestID" <<LEVEL_3_DELIMINATOR << quoteFeed.RequestID << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << quoteFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "AskOffsetFlag" <<LEVEL_3_DELIMINATOR << quoteFeed.AskOffsetFlag << LEVEL_1_DELIMINATOR
        << "BidOffsetFlag" <<LEVEL_3_DELIMINATOR << quoteFeed.BidOffsetFlag << LEVEL_1_DELIMINATOR
        << "AskHedgeFlag" <<LEVEL_3_DELIMINATOR << quoteFeed.AskHedgeFlag << LEVEL_1_DELIMINATOR
        << "BidHedgeFlag" <<LEVEL_3_DELIMINATOR << quoteFeed.BidHedgeFlag << LEVEL_1_DELIMINATOR
        << "QuoteLocalID" <<LEVEL_3_DELIMINATOR << quoteFeed.QuoteLocalID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << quoteFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "ParticipantID" <<LEVEL_3_DELIMINATOR << quoteFeed.ParticipantID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << quoteFeed.ClientID << LEVEL_1_DELIMINATOR
        << "ExchangeInstID" <<LEVEL_3_DELIMINATOR << quoteFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
        << "TraderID" <<LEVEL_3_DELIMINATOR << quoteFeed.TraderID << LEVEL_1_DELIMINATOR
        << "InstallID" <<LEVEL_3_DELIMINATOR << quoteFeed.InstallID << LEVEL_1_DELIMINATOR
        << "NotifySequence" <<LEVEL_3_DELIMINATOR << quoteFeed.NotifySequence << LEVEL_1_DELIMINATOR
        << "OrderSubmitStatus" <<LEVEL_3_DELIMINATOR << quoteFeed.OrderSubmitStatus << LEVEL_1_DELIMINATOR
        << "TradingDay" <<LEVEL_3_DELIMINATOR << quoteFeed.TradingDay << LEVEL_1_DELIMINATOR
        << "SettlementID" <<LEVEL_3_DELIMINATOR << quoteFeed.SettlementID << LEVEL_1_DELIMINATOR
        << "QuoteSysID" <<LEVEL_3_DELIMINATOR << quoteFeed.QuoteSysID << LEVEL_1_DELIMINATOR
        << "AskOrderSysID" <<LEVEL_3_DELIMINATOR << quoteFeed.AskOrderSysID << LEVEL_1_DELIMINATOR
        << "BidOrderSysID" <<LEVEL_3_DELIMINATOR << quoteFeed.BidOrderSysID << LEVEL_1_DELIMINATOR
        << "InsertDate" <<LEVEL_3_DELIMINATOR << quoteFeed.InsertDate << LEVEL_1_DELIMINATOR
        << "InsertTime" <<LEVEL_3_DELIMINATOR << quoteFeed.InsertTime << LEVEL_1_DELIMINATOR
        << "CancelTime" <<LEVEL_3_DELIMINATOR << quoteFeed.CancelTime << LEVEL_1_DELIMINATOR
        << "FrontID" <<LEVEL_3_DELIMINATOR << quoteFeed.FrontID << LEVEL_1_DELIMINATOR
        << "SessionID" <<LEVEL_3_DELIMINATOR << quoteFeed.SessionID << LEVEL_1_DELIMINATOR
        << "UserProductInfo" <<LEVEL_3_DELIMINATOR << quoteFeed.UserProductInfo << LEVEL_1_DELIMINATOR
        << "StatusMsg" <<LEVEL_3_DELIMINATOR << gb2312ToUtf8(quoteFeed.StatusMsg) << LEVEL_1_DELIMINATOR
        << "ForQuoteSysID" <<LEVEL_3_DELIMINATOR << quoteFeed.ForQuoteSysID << LEVEL_1_DELIMINATOR
        << "BranchID" <<LEVEL_3_DELIMINATOR << quoteFeed.BranchID << LEVEL_1_DELIMINATOR
        << "InvestUnitID" <<LEVEL_3_DELIMINATOR << quoteFeed.InvestUnitID << LEVEL_1_DELIMINATOR
        << "AccountID" <<LEVEL_3_DELIMINATOR << quoteFeed.AccountID << LEVEL_1_DELIMINATOR
        << "CurrencyID" <<LEVEL_3_DELIMINATOR << quoteFeed.CurrencyID << LEVEL_1_DELIMINATOR
        << "IPAddress" <<LEVEL_3_DELIMINATOR << quoteFeed.IPAddress << LEVEL_1_DELIMINATOR
        << "MacAddress" <<LEVEL_3_DELIMINATOR << quoteFeed.MacAddress << LEVEL_1_DELIMINATOR
        << "}";
    return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcExecOrderActionField& inputExecActionFeed)
{
	os << "CThostFtdcExecOrderActionField={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "ExecOrderActionRef" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderActionRef << LEVEL_1_DELIMINATOR
		<< "ExecOrderRef" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "ExecOrderSysID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "ActionDate" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionDate << LEVEL_1_DELIMINATOR
		<< "ActionTime" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionTime << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "InstallID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InstallID << LEVEL_1_DELIMINATOR
		<< "ExecOrderLocalID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderLocalID << LEVEL_1_DELIMINATOR
		<< "ActionLocalID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionLocalID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "OrderActionStatus" << LEVEL_3_DELIMINATOR << inputExecActionFeed.OrderActionStatus << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "ActionType" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionType << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(inputExecActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "BranchID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BranchID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.MacAddress << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInvestorPositionField& investorPositionFeed)
{
	os << "CThostFtdcInvestorPositionField={"
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << investorPositionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "BrokerID" << LEVEL_3_DELIMINATOR << investorPositionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << investorPositionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "PosiDirection" << LEVEL_3_DELIMINATOR << investorPositionFeed.PosiDirection << LEVEL_1_DELIMINATOR
		<< "HedgeFlag" << LEVEL_3_DELIMINATOR << investorPositionFeed.HedgeFlag << LEVEL_1_DELIMINATOR
		<< "PositionDate" << LEVEL_3_DELIMINATOR << investorPositionFeed.PositionDate << LEVEL_1_DELIMINATOR
		<< "YdPosition" << LEVEL_3_DELIMINATOR << investorPositionFeed.YdPosition << LEVEL_1_DELIMINATOR
		<< "Position" << LEVEL_3_DELIMINATOR << investorPositionFeed.Position << LEVEL_1_DELIMINATOR
		<< "LongFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.LongFrozen << LEVEL_1_DELIMINATOR
		<< "ShortFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.ShortFrozen << LEVEL_1_DELIMINATOR
		<< "LongFrozenAmount" << LEVEL_3_DELIMINATOR << investorPositionFeed.LongFrozenAmount << LEVEL_1_DELIMINATOR
		<< "ShortFrozenAmount" << LEVEL_3_DELIMINATOR << investorPositionFeed.ShortFrozenAmount << LEVEL_1_DELIMINATOR
		<< "OpenVolume" << LEVEL_3_DELIMINATOR << investorPositionFeed.OpenVolume << LEVEL_1_DELIMINATOR
		<< "CloseVolume" << LEVEL_3_DELIMINATOR << investorPositionFeed.CloseVolume << LEVEL_1_DELIMINATOR
		<< "OpenAmount" << LEVEL_3_DELIMINATOR << investorPositionFeed.OpenAmount << LEVEL_1_DELIMINATOR
		<< "CloseAmount" << LEVEL_3_DELIMINATOR << investorPositionFeed.CloseAmount << LEVEL_1_DELIMINATOR
		<< "PositionCost" << LEVEL_3_DELIMINATOR << investorPositionFeed.PositionCost << LEVEL_1_DELIMINATOR
		<< "PreMargin" << LEVEL_3_DELIMINATOR << investorPositionFeed.PreMargin << LEVEL_1_DELIMINATOR
		<< "UseMargin" << LEVEL_3_DELIMINATOR << investorPositionFeed.UseMargin << LEVEL_1_DELIMINATOR
		<< "FrozenMargin" << LEVEL_3_DELIMINATOR << investorPositionFeed.FrozenMargin << LEVEL_1_DELIMINATOR
		<< "FrozenCash" << LEVEL_3_DELIMINATOR << investorPositionFeed.FrozenCash << LEVEL_1_DELIMINATOR
		<< "FrozenCommission" << LEVEL_3_DELIMINATOR << investorPositionFeed.FrozenCommission << LEVEL_1_DELIMINATOR
		<< "CashIn" << LEVEL_3_DELIMINATOR << investorPositionFeed.CashIn << LEVEL_1_DELIMINATOR
		<< "Commission" << LEVEL_3_DELIMINATOR << investorPositionFeed.Commission << LEVEL_1_DELIMINATOR
		<< "CloseProfit" << LEVEL_3_DELIMINATOR << investorPositionFeed.CloseProfit << LEVEL_1_DELIMINATOR
		<< "PositionProfit" << LEVEL_3_DELIMINATOR << investorPositionFeed.PositionProfit << LEVEL_1_DELIMINATOR
		<< "PreSettlementPrice" << LEVEL_3_DELIMINATOR << investorPositionFeed.PreSettlementPrice << LEVEL_1_DELIMINATOR
		<< "SettlementPrice" << LEVEL_3_DELIMINATOR << investorPositionFeed.SettlementPrice << LEVEL_1_DELIMINATOR
		<< "TradingDay" << LEVEL_3_DELIMINATOR << investorPositionFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "SettlementID" << LEVEL_3_DELIMINATOR << investorPositionFeed.SettlementID << LEVEL_1_DELIMINATOR
		<< "OpenCost" << LEVEL_3_DELIMINATOR << investorPositionFeed.OpenCost << LEVEL_1_DELIMINATOR
		<< "ExchangeMargin" << LEVEL_3_DELIMINATOR << investorPositionFeed.ExchangeMargin << LEVEL_1_DELIMINATOR
		<< "CombPosition" << LEVEL_3_DELIMINATOR << investorPositionFeed.CombPosition << LEVEL_1_DELIMINATOR
		<< "CombLongFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.CombLongFrozen << LEVEL_1_DELIMINATOR
		<< "CombShortFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.CombShortFrozen << LEVEL_1_DELIMINATOR
		<< "CloseProfitByDate" << LEVEL_3_DELIMINATOR << investorPositionFeed.CloseProfitByDate << LEVEL_1_DELIMINATOR
		<< "CloseProfitByTrade" << LEVEL_3_DELIMINATOR << investorPositionFeed.CloseProfitByTrade << LEVEL_1_DELIMINATOR
		<< "TodayPosition" << LEVEL_3_DELIMINATOR << investorPositionFeed.TodayPosition << LEVEL_1_DELIMINATOR
		<< "MarginRateByMoney" << LEVEL_3_DELIMINATOR << investorPositionFeed.MarginRateByMoney << LEVEL_1_DELIMINATOR
		<< "MarginRateByVolume" << LEVEL_3_DELIMINATOR << investorPositionFeed.MarginRateByVolume << LEVEL_1_DELIMINATOR
		<< "StrikeFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.StrikeFrozen << LEVEL_1_DELIMINATOR
		<< "StrikeFrozenAmount" << LEVEL_3_DELIMINATOR << investorPositionFeed.StrikeFrozenAmount << LEVEL_1_DELIMINATOR
		<< "AbandonFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.AbandonFrozen << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << investorPositionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "YdStrikeFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.YdStrikeFrozen << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << investorPositionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "PositionCostOffset" << LEVEL_3_DELIMINATOR << investorPositionFeed.PositionCostOffset << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcExecOrderField& inputExecActionFeed)
{
	os << "CThostFtdcExecOrderField={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "ExecOrderRef" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderRef << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "Volume" << LEVEL_3_DELIMINATOR << inputExecActionFeed.Volume << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "OffsetFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.OffsetFlag << LEVEL_1_DELIMINATOR
		<< "HedgeFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.HedgeFlag << LEVEL_1_DELIMINATOR
		<< "ActionType" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionType << LEVEL_1_DELIMINATOR
		<< "PosiDirection" << LEVEL_3_DELIMINATOR << inputExecActionFeed.PosiDirection << LEVEL_1_DELIMINATOR
		<< "ReservePositionFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ReservePositionFlag << LEVEL_1_DELIMINATOR
		<< "CloseFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.CloseFlag << LEVEL_1_DELIMINATOR
		<< "ExecOrderLocalID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderLocalID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "ExchangeInstID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "InstallID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InstallID << LEVEL_1_DELIMINATOR
		<< "OrderSubmitStatus" << LEVEL_3_DELIMINATOR << inputExecActionFeed.OrderSubmitStatus << LEVEL_1_DELIMINATOR
		<< "NotifySequence" << LEVEL_3_DELIMINATOR << inputExecActionFeed.NotifySequence << LEVEL_1_DELIMINATOR
		<< "TradingDay" << LEVEL_3_DELIMINATOR << inputExecActionFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "SettlementID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.SettlementID << LEVEL_1_DELIMINATOR
		<< "ExecOrderSysID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderSysID << LEVEL_1_DELIMINATOR
		<< "InsertDate" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InsertDate << LEVEL_1_DELIMINATOR
		<< "InsertTime" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InsertTime << LEVEL_1_DELIMINATOR
		<< "CancelTime" << LEVEL_3_DELIMINATOR << inputExecActionFeed.CancelTime << LEVEL_1_DELIMINATOR
		<< "ExecResult" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecResult << LEVEL_1_DELIMINATOR
		<< "ClearingPartID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ClearingPartID << LEVEL_1_DELIMINATOR
		<< "SequenceNo" << LEVEL_3_DELIMINATOR << inputExecActionFeed.SequenceNo << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "UserProductInfo" << LEVEL_3_DELIMINATOR << inputExecActionFeed.UserProductInfo << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(inputExecActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "ActiveUserID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActiveUserID << LEVEL_1_DELIMINATOR
		<< "BrokerExecOrderSeq" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BrokerExecOrderSeq << LEVEL_1_DELIMINATOR
		<< "BranchID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BranchID << LEVEL_1_DELIMINATOR
		<< "UserProductInfo" << LEVEL_3_DELIMINATOR << inputExecActionFeed.UserProductInfo << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "AccountID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.AccountID << LEVEL_1_DELIMINATOR
		<< "CurrencyID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.CurrencyID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.MacAddress << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputExecOrderField& inputExecActionFeed)
{
	os << "CThostFtdcInputExecOrderField={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "ExecOrderRef" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExecOrderRef << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "Volume" << LEVEL_3_DELIMINATOR << inputExecActionFeed.Volume << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << inputExecActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "OffsetFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.OffsetFlag << LEVEL_1_DELIMINATOR
		<< "HedgeFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.HedgeFlag << LEVEL_1_DELIMINATOR
		<< "ActionType" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ActionType << LEVEL_1_DELIMINATOR
		<< "PosiDirection" << LEVEL_3_DELIMINATOR << inputExecActionFeed.PosiDirection << LEVEL_1_DELIMINATOR
		<< "ReservePositionFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ReservePositionFlag << LEVEL_1_DELIMINATOR
		<< "CloseFlag" << LEVEL_3_DELIMINATOR << inputExecActionFeed.CloseFlag << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "AccountID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.AccountID << LEVEL_1_DELIMINATOR
		<< "CurrencyID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.CurrencyID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputExecActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputExecActionFeed.MacAddress << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcInputExecOrderActionField& execActionFeed)
{
	os << "CThostFtdcInputExecOrderActionField={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << execActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << execActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "ExecOrderActionRef" << LEVEL_3_DELIMINATOR << execActionFeed.ExecOrderActionRef << LEVEL_1_DELIMINATOR
		<< "ExecOrderRef" << LEVEL_3_DELIMINATOR << execActionFeed.ExecOrderRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << execActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << execActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << execActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << execActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "ExecOrderSysID" << LEVEL_3_DELIMINATOR << execActionFeed.ExecOrderSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << execActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << execActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << execActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << execActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << execActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << execActionFeed.MacAddress << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const QuoteRequest& quoteRequest_)
{
    os << "QuoteRequest={" 
        << "exchangeId" << LEVEL_3_DELIMINATOR << EXCHANGE_IDS[quoteRequest_.exchangeId] << LEVEL_1_DELIMINATOR
        << "instrumentId" << LEVEL_3_DELIMINATOR << quoteRequest_.instrumentId << LEVEL_1_DELIMINATOR
        << "exchangeTime" << LEVEL_3_DELIMINATOR << quoteRequest_.exchangeTime << LEVEL_1_DELIMINATOR
        << "quoteRequestId" << LEVEL_3_DELIMINATOR << quoteRequest_.quoteRequestId
		<< "}";
    return os;
}

tostream& operator<<(log4cplus::tostream& os, const Exec& exec_)
{
	os << "Exec={"
		<< "exchangeId" << LEVEL_3_DELIMINATOR << EXCHANGE_IDS[exec_.exchangeId] << LEVEL_1_DELIMINATOR
		<< "platformId" << LEVEL_3_DELIMINATOR << PLATFORM_IDS[exec_.platformId] << LEVEL_1_DELIMINATOR
		<< "instrumentId" << LEVEL_3_DELIMINATOR << exec_.instrumentId << LEVEL_1_DELIMINATOR
		<< "execStatus" << LEVEL_3_DELIMINATOR << exec_.execStatus << LEVEL_1_DELIMINATOR
		<< "execResult" << LEVEL_3_DELIMINATOR << exec_.execResult << LEVEL_1_DELIMINATOR
		<< "volume" << LEVEL_3_DELIMINATOR << exec_.volume << LEVEL_1_DELIMINATOR
		<< "execType" << LEVEL_3_DELIMINATOR << EXEC_ACTION_NAMES[exec_.execType] << LEVEL_1_DELIMINATOR
		<< "internalExecId" << LEVEL_3_DELIMINATOR << exec_.internalExecId << LEVEL_1_DELIMINATOR
		<< "execId" << LEVEL_3_DELIMINATOR << exec_.execId << LEVEL_1_DELIMINATOR
		<< "lastUpdateTime" << LEVEL_3_DELIMINATOR << exec_.lastUpdateTime << LEVEL_1_DELIMINATOR
		<< "errorMessage" << LEVEL_3_DELIMINATOR << exec_.errorMessage
		<< "}";
	return os;
}

/*
tostream& operator<<(log4cplus::tostream& os, Order const& orderFeed)
{
    os << "OrderFeed={"
        << "InstrumentIndex" <<LEVEL_3_DELIMINATOR << orderFeed.instrumentIndex << LEVEL_1_DELIMINATOR
        << "OrderStatus" <<LEVEL_3_DELIMINATOR << ORDER_STATUS[(int)orderFeed.orderStatus] << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << EXCHANGE_IDS[(int)orderFeed.exchangeId] << LEVEL_1_DELIMINATOR
        << "InternalOrderId" <<LEVEL_3_DELIMINATOR << orderFeed.internalOrderId << LEVEL_1_DELIMINATOR
        << "OrderID" <<LEVEL_3_DELIMINATOR << orderFeed.orderId << LEVEL_1_DELIMINATOR
        << "StrategyID" <<LEVEL_3_DELIMINATOR << orderFeed.strategyId << LEVEL_1_DELIMINATOR
        << "PortfolioID" <<LEVEL_3_DELIMINATOR << orderFeed.portfolioId << LEVEL_1_DELIMINATOR
        << "PlatformId" <<LEVEL_3_DELIMINATOR << orderFeed.platformId << LEVEL_1_DELIMINATOR
        << "SourceId" <<LEVEL_3_DELIMINATOR << orderFeed.sourceId << LEVEL_1_DELIMINATOR
        << "LongShort" <<LEVEL_3_DELIMINATOR << orderFeed.longShort << LEVEL_1_DELIMINATOR
        << "OpenClose" <<LEVEL_3_DELIMINATOR << orderFeed.openClose << LEVEL_1_DELIMINATOR
        << "MatchCondition" <<LEVEL_3_DELIMINATOR << orderFeed.matchCondition << LEVEL_1_DELIMINATOR
        //<< "TradedPrice" <<LEVEL_3_DELIMINATOR << orderFeed.tradedPrice << LEVEL_1_DELIMINATOR
        << "VolumeTraded" <<LEVEL_3_DELIMINATOR << orderFeed.volumeTraded << LEVEL_1_DELIMINATOR
        << "VolumeTotal" <<LEVEL_3_DELIMINATOR << orderFeed.volumeTotal << LEVEL_1_DELIMINATOR
        << "VolumeOriginalTotal" <<LEVEL_3_DELIMINATOR << orderFeed.volumeOriginalTotal << LEVEL_1_DELIMINATOR
        << "OrderPrice" <<LEVEL_3_DELIMINATOR << orderFeed.orderPrice << LEVEL_1_DELIMINATOR
        << "ErrorMessage" <<LEVEL_3_DELIMINATOR << orderFeed.errorMessage << LEVEL_1_DELIMINATOR
        << "LastUpdateTime" <<LEVEL_3_DELIMINATOR << orderFeed.lastUpdateTime << LEVEL_1_DELIMINATOR
        << "LastTradedTime" <<LEVEL_3_DELIMINATOR << orderFeed.lastTradedTime
        << "}";
    return os;
}*/

tostream& operator<<(tostream& os, const CThostFtdcTradeField& tradeFeed)
{
    os << "FtdcTradeFeed={"
        << "BrokerID" <<LEVEL_3_DELIMINATOR << tradeFeed.BrokerID << LEVEL_1_DELIMINATOR
        << "InvestorID" <<LEVEL_3_DELIMINATOR << tradeFeed.InvestorID << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << tradeFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "OrderRef" <<LEVEL_3_DELIMINATOR << tradeFeed.OrderRef << LEVEL_1_DELIMINATOR
        << "UserID" <<LEVEL_3_DELIMINATOR << tradeFeed.UserID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << tradeFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "TradeID" <<LEVEL_3_DELIMINATOR << tradeFeed.TradeID << LEVEL_1_DELIMINATOR
        << "Direction" <<LEVEL_3_DELIMINATOR << tradeFeed.Direction << LEVEL_1_DELIMINATOR
        << "OrderSysID" <<LEVEL_3_DELIMINATOR << tradeFeed.OrderSysID << LEVEL_1_DELIMINATOR
        << "ParticipantID" <<LEVEL_3_DELIMINATOR << tradeFeed.ParticipantID << LEVEL_1_DELIMINATOR
        << "ClientID" <<LEVEL_3_DELIMINATOR << tradeFeed.ClientID << LEVEL_1_DELIMINATOR
        << "TradingRole" <<LEVEL_3_DELIMINATOR << tradeFeed.TradingRole << LEVEL_1_DELIMINATOR
        << "ExchangeInstID" <<LEVEL_3_DELIMINATOR << tradeFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
        << "OffsetFlag" <<LEVEL_3_DELIMINATOR << tradeFeed.OffsetFlag << LEVEL_1_DELIMINATOR
        << "HedgeFlag" <<LEVEL_3_DELIMINATOR << tradeFeed.HedgeFlag << LEVEL_1_DELIMINATOR
        << "Price" <<LEVEL_3_DELIMINATOR << tradeFeed.Price << LEVEL_1_DELIMINATOR
        << "Volume" <<LEVEL_3_DELIMINATOR << tradeFeed.Volume << LEVEL_1_DELIMINATOR
        << "TradeDate" <<LEVEL_3_DELIMINATOR << tradeFeed.TradeDate << LEVEL_1_DELIMINATOR
        << "TradeTime" <<LEVEL_3_DELIMINATOR << tradeFeed.TradeTime << LEVEL_1_DELIMINATOR
        << "TradeType" <<LEVEL_3_DELIMINATOR << tradeFeed.TradeType << LEVEL_1_DELIMINATOR
        << "PriceSource" <<LEVEL_3_DELIMINATOR << tradeFeed.PriceSource << LEVEL_1_DELIMINATOR
        << "TraderID" <<LEVEL_3_DELIMINATOR << tradeFeed.TraderID << LEVEL_1_DELIMINATOR
        << "OrderLocalID" <<LEVEL_3_DELIMINATOR << tradeFeed.OrderLocalID << LEVEL_1_DELIMINATOR
        << "ClearingPartID" <<LEVEL_3_DELIMINATOR << tradeFeed.ClearingPartID << LEVEL_1_DELIMINATOR
        << "BusinessUnit" <<LEVEL_3_DELIMINATOR << tradeFeed.BusinessUnit << LEVEL_1_DELIMINATOR
        << "SequenceNo" <<LEVEL_3_DELIMINATOR << tradeFeed.SequenceNo << LEVEL_1_DELIMINATOR
        << "TradingDay" <<LEVEL_3_DELIMINATOR << tradeFeed.TradingDay << LEVEL_1_DELIMINATOR
        << "SettlementID" <<LEVEL_3_DELIMINATOR << tradeFeed.SettlementID << LEVEL_1_DELIMINATOR
        << "BrokerOrderSeq" <<LEVEL_3_DELIMINATOR << tradeFeed.BrokerOrderSeq << LEVEL_1_DELIMINATOR
        << "TradeSource" <<LEVEL_3_DELIMINATOR << tradeFeed.TradeSource
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcDepthMarketDataField& mdFeed)
{
    os << "FtdcMarketData={"
        << "BidPrice1" <<LEVEL_3_DELIMINATOR << mdFeed.BidPrice1 << LEVEL_1_DELIMINATOR
        << "AskPrice1" <<LEVEL_3_DELIMINATOR << mdFeed.AskPrice1 << LEVEL_1_DELIMINATOR
        << "BidVolume1" <<LEVEL_3_DELIMINATOR << mdFeed.BidVolume1 << LEVEL_1_DELIMINATOR
        << "AskVolume1" <<LEVEL_3_DELIMINATOR << mdFeed.AskVolume1 << LEVEL_1_DELIMINATOR
		
		<< "BidPrice2" << LEVEL_3_DELIMINATOR << mdFeed.BidPrice2 << LEVEL_1_DELIMINATOR
		<< "AskPrice2" << LEVEL_3_DELIMINATOR << mdFeed.AskPrice2 << LEVEL_1_DELIMINATOR
		<< "BidVolume2" << LEVEL_3_DELIMINATOR << mdFeed.BidVolume2 << LEVEL_1_DELIMINATOR
		<< "AskVolume2" << LEVEL_3_DELIMINATOR << mdFeed.AskVolume2 << LEVEL_1_DELIMINATOR

		<< "BidPrice3" << LEVEL_3_DELIMINATOR << mdFeed.BidPrice3 << LEVEL_1_DELIMINATOR
		<< "AskPrice3" << LEVEL_3_DELIMINATOR << mdFeed.AskPrice3 << LEVEL_1_DELIMINATOR
		<< "BidVolume3" << LEVEL_3_DELIMINATOR << mdFeed.BidVolume3 << LEVEL_1_DELIMINATOR
		<< "AskVolume3" << LEVEL_3_DELIMINATOR << mdFeed.AskVolume3 << LEVEL_1_DELIMINATOR

		<< "BidPrice4" << LEVEL_3_DELIMINATOR << mdFeed.BidPrice4 << LEVEL_1_DELIMINATOR
		<< "AskPrice4" << LEVEL_3_DELIMINATOR << mdFeed.AskPrice4 << LEVEL_1_DELIMINATOR
		<< "BidVolume4" << LEVEL_3_DELIMINATOR << mdFeed.BidVolume4 << LEVEL_1_DELIMINATOR
		<< "AskVolume4" << LEVEL_3_DELIMINATOR << mdFeed.AskVolume4 << LEVEL_1_DELIMINATOR

		<< "BidPrice5" << LEVEL_3_DELIMINATOR << mdFeed.BidPrice5 << LEVEL_1_DELIMINATOR
		<< "AskPrice5" << LEVEL_3_DELIMINATOR << mdFeed.AskPrice5 << LEVEL_1_DELIMINATOR
		<< "BidVolume5" << LEVEL_3_DELIMINATOR << mdFeed.BidVolume5 << LEVEL_1_DELIMINATOR
		<< "AskVolume5" << LEVEL_3_DELIMINATOR << mdFeed.AskVolume5 << LEVEL_1_DELIMINATOR
        
		<< "TradingDay" <<LEVEL_3_DELIMINATOR << mdFeed.TradingDay << LEVEL_1_DELIMINATOR
        << "InstrumentID" <<LEVEL_3_DELIMINATOR << mdFeed.InstrumentID << LEVEL_1_DELIMINATOR
        << "ExchangeID" <<LEVEL_3_DELIMINATOR << mdFeed.ExchangeID << LEVEL_1_DELIMINATOR
        << "ExchangeInstID" <<LEVEL_3_DELIMINATOR << mdFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
        << "LastPrice" <<LEVEL_3_DELIMINATOR << mdFeed.LastPrice << LEVEL_1_DELIMINATOR
        << "Volume" <<LEVEL_3_DELIMINATOR << mdFeed.Volume << LEVEL_1_DELIMINATOR
        << "PreSettlementPrice" <<LEVEL_3_DELIMINATOR << mdFeed.PreSettlementPrice << LEVEL_1_DELIMINATOR
        << "PreClosePrice" <<LEVEL_3_DELIMINATOR << mdFeed.PreClosePrice << LEVEL_1_DELIMINATOR
        << "PreOpenInterest" <<LEVEL_3_DELIMINATOR << mdFeed.PreOpenInterest << LEVEL_1_DELIMINATOR
        << "OpenPrice" <<LEVEL_3_DELIMINATOR << mdFeed.OpenPrice << LEVEL_1_DELIMINATOR
        << "HighestPrice" <<LEVEL_3_DELIMINATOR << mdFeed.HighestPrice << LEVEL_1_DELIMINATOR
        << "LowestPrice" <<LEVEL_3_DELIMINATOR << mdFeed.LowestPrice << LEVEL_1_DELIMINATOR
        << "Turnover" <<LEVEL_3_DELIMINATOR << mdFeed.Turnover << LEVEL_1_DELIMINATOR
        << "OpenInterest" <<LEVEL_3_DELIMINATOR << mdFeed.OpenInterest << LEVEL_1_DELIMINATOR
        << "ClosePrice" <<LEVEL_3_DELIMINATOR << mdFeed.ClosePrice << LEVEL_1_DELIMINATOR
        << "SettlementPrice" <<LEVEL_3_DELIMINATOR << mdFeed.SettlementPrice << LEVEL_1_DELIMINATOR
        << "UpperLimitPrice" <<LEVEL_3_DELIMINATOR << mdFeed.UpperLimitPrice << LEVEL_1_DELIMINATOR
        << "LowerLimitPrice" <<LEVEL_3_DELIMINATOR << mdFeed.LowerLimitPrice << LEVEL_1_DELIMINATOR
        << "PreDelta" <<LEVEL_3_DELIMINATOR << mdFeed.PreDelta << LEVEL_1_DELIMINATOR
        << "CurrDelta" <<LEVEL_3_DELIMINATOR << mdFeed.CurrDelta << LEVEL_1_DELIMINATOR
        << "UpdateTime" <<LEVEL_3_DELIMINATOR << mdFeed.UpdateTime << LEVEL_1_DELIMINATOR
        << "UpdateMillisec" <<LEVEL_3_DELIMINATOR << mdFeed.UpdateMillisec << LEVEL_1_DELIMINATOR
        << "ActionDay" <<LEVEL_3_DELIMINATOR << mdFeed.ActionDay
        << "}";
    return os;
}

tostream& operator<<(tostream& os, const CThostFtdcForQuoteRspField& mdFeed)
{
	os << "FtdcForQuoteRsp={"
		<< "TradingDay" << LEVEL_3_DELIMINATOR << mdFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << mdFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "ForQuoteSysID" << LEVEL_3_DELIMINATOR << mdFeed.ForQuoteSysID << LEVEL_1_DELIMINATOR
		<< "ForQuoteTime" << LEVEL_3_DELIMINATOR << mdFeed.ForQuoteTime << LEVEL_1_DELIMINATOR
		<< "ActionDay" << LEVEL_3_DELIMINATOR << mdFeed.ActionDay << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << mdFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPITradeLoginRspInfo& loginRspInfo)
{
	os << "TapAPITradeLoginRspInfo={"
		<< "用户编号" << LEVEL_3_DELIMINATOR << loginRspInfo.UserNo << LEVEL_1_DELIMINATOR
		<< "用户类型" << LEVEL_3_DELIMINATOR << loginRspInfo.UserType << LEVEL_1_DELIMINATOR
		<< "用户名" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(loginRspInfo.UserName) << LEVEL_1_DELIMINATOR
		<< "行情临时密码" << LEVEL_3_DELIMINATOR << loginRspInfo.QuoteTempPassword << LEVEL_1_DELIMINATOR
		<< "预留信息" << LEVEL_3_DELIMINATOR << loginRspInfo.ReservedInfo << LEVEL_1_DELIMINATOR
		<< "上次登录IP" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginIP << LEVEL_1_DELIMINATOR
		<< "上次登录端口" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginPort << LEVEL_1_DELIMINATOR
		<< "上次登录时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginTime << LEVEL_1_DELIMINATOR
		<< "上次退出时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLogoutTime << LEVEL_1_DELIMINATOR
		<< "当前交易日期" << LEVEL_3_DELIMINATOR << loginRspInfo.TradeDate << LEVEL_1_DELIMINATOR
		<< "上次结算时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastSettleTime << LEVEL_1_DELIMINATOR
		<< "系统启动时间" << LEVEL_3_DELIMINATOR << loginRspInfo.StartTime << LEVEL_1_DELIMINATOR
		<< "系统初始化时间" << LEVEL_3_DELIMINATOR << loginRspInfo.InitTime
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIAccountInfo& info)
{
	os << "TapAPIAccountInfo={"
		<< "资金账号" << LEVEL_3_DELIMINATOR << info.AccountNo << LEVEL_1_DELIMINATOR
		<< "账号类型" << LEVEL_3_DELIMINATOR << info.AccountType << LEVEL_1_DELIMINATOR
		<< "账号状态" << LEVEL_3_DELIMINATOR << info.AccountState << LEVEL_1_DELIMINATOR
		<< "账号简称" << LEVEL_3_DELIMINATOR << info.AccountShortName << LEVEL_1_DELIMINATOR
		<< "是否持证者" << LEVEL_3_DELIMINATOR << info.AccountIsDocHolder << LEVEL_1_DELIMINATOR
		<< "是否是做市商" << LEVEL_3_DELIMINATOR << info.IsMarketMaker << LEVEL_1_DELIMINATOR
		<< "父子账号类型" << LEVEL_3_DELIMINATOR << info.AccountFamilyType
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIFundData& info)
{
	os << setiosflags(ios::fixed) << setprecision(2) << "TapAPIFundData={"
		<< "AccountID" << LEVEL_3_DELIMINATOR << info.AccountNo << LEVEL_1_DELIMINATOR
		<< "前账户权益" << LEVEL_3_DELIMINATOR << info.PreBalance << LEVEL_1_DELIMINATOR
		<< "账户权益" << LEVEL_3_DELIMINATOR << info.Balance << LEVEL_1_DELIMINATOR
		<< "可用资金" << LEVEL_3_DELIMINATOR << info.Available << LEVEL_1_DELIMINATOR
		<< "可取资金" << LEVEL_3_DELIMINATOR << info.CanDraw << LEVEL_1_DELIMINATOR
		<< "持仓盈亏" << LEVEL_3_DELIMINATOR << info.PositionProfit << LEVEL_1_DELIMINATOR
		<< "平仓盈亏" << LEVEL_3_DELIMINATOR << info.CloseProfit
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPICommodityInfo& info)
{
	os << "TapAPICommodityInfo={"
		<< "CommodityType" << LEVEL_3_DELIMINATOR << info.CommodityType << LEVEL_1_DELIMINATOR
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << info.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << info.CommodityNo << LEVEL_1_DELIMINATOR
		<< "CommodityName" << LEVEL_3_DELIMINATOR << info.CommodityName << LEVEL_1_DELIMINATOR
		<< "ContractSize" << LEVEL_3_DELIMINATOR << info.ContractSize << LEVEL_1_DELIMINATOR
		<< "CommodityTickSize" << LEVEL_3_DELIMINATOR << info.CommodityTickSize
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIPositionInfo& info)
{
	os << "TapAPIPositionInfo={"
		<< "CommodityType" << LEVEL_3_DELIMINATOR << info.CommodityType << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << info.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo" << LEVEL_3_DELIMINATOR << info.ContractNo << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag" << LEVEL_3_DELIMINATOR << info.CallOrPutFlag << LEVEL_1_DELIMINATOR
		<< "StrikePrice" << LEVEL_3_DELIMINATOR << info.StrikePrice << LEVEL_1_DELIMINATOR
		<< "MatchSide" << LEVEL_3_DELIMINATOR << info.MatchSide << LEVEL_1_DELIMINATOR
		<< "PositionQty" << LEVEL_3_DELIMINATOR << info.PositionQty << LEVEL_1_DELIMINATOR
		<< "PreSettlePrice" << LEVEL_3_DELIMINATOR << info.PreSettlePrice
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIDeepQuoteQryRsp& info)
{
	os << "TapAPIDeepQuoteQryRsp={"
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << info.Contract.Commodity.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "CommodityType" << LEVEL_3_DELIMINATOR << info.Contract.Commodity.CommodityType << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << info.Contract.Commodity.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo1" << LEVEL_3_DELIMINATOR << info.Contract.ContractNo1 << LEVEL_1_DELIMINATOR
		<< "StrikePrice1" << LEVEL_3_DELIMINATOR << info.Contract.StrikePrice1 << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag1" << LEVEL_3_DELIMINATOR << info.Contract.CallOrPutFlag1 << LEVEL_1_DELIMINATOR
		<< "ContractNo2" << LEVEL_3_DELIMINATOR << info.Contract.ContractNo2 << LEVEL_1_DELIMINATOR
		<< "StrikePrice2" << LEVEL_3_DELIMINATOR << info.Contract.StrikePrice2 << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag2" << LEVEL_3_DELIMINATOR << info.Contract.CallOrPutFlag2 << LEVEL_1_DELIMINATOR
		<< "Price" << LEVEL_3_DELIMINATOR << info.DeepQuote.Price << LEVEL_1_DELIMINATOR
		<< "Qty" << LEVEL_3_DELIMINATOR << info.DeepQuote.Qty << LEVEL_1_DELIMINATOR
		<< "Side" << LEVEL_3_DELIMINATOR << info.DeepQuote.Side
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIExchangeStateInfo& info)
{
	os << "TapAPIExchangeStateInfo={"
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << info.CommodityNo << LEVEL_1_DELIMINATOR
		<< "CommodityType" << LEVEL_3_DELIMINATOR << int(info.CommodityType) << LEVEL_1_DELIMINATOR
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << info.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "ExchangeTime" << LEVEL_3_DELIMINATOR << info.ExchangeTime << LEVEL_1_DELIMINATOR
		<< "TradingState" << LEVEL_3_DELIMINATOR << info.TradingState << LEVEL_1_DELIMINATOR
		<< "UpperChannelNo" << LEVEL_3_DELIMINATOR << info.UpperChannelNo
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIOrderInfo& OrderInfo)
{
	os << "TapAPIOrderInfo={"
		<< "OrderState" << LEVEL_3_DELIMINATOR << OrderInfo.OrderState << LEVEL_1_DELIMINATOR
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << OrderInfo.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "CommodityType" << LEVEL_3_DELIMINATOR << OrderInfo.CommodityType << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << OrderInfo.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo" << LEVEL_3_DELIMINATOR << OrderInfo.ContractNo << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag" << LEVEL_3_DELIMINATOR << OrderInfo.CallOrPutFlag << LEVEL_1_DELIMINATOR
		<< "StrikePrice" << LEVEL_3_DELIMINATOR << OrderInfo.StrikePrice << LEVEL_1_DELIMINATOR
		<< "OrderNo" << LEVEL_3_DELIMINATOR << OrderInfo.OrderNo << LEVEL_1_DELIMINATOR
		<< "RefInt" << LEVEL_3_DELIMINATOR << OrderInfo.RefString << LEVEL_1_DELIMINATOR
		<< "OrderSide" << LEVEL_3_DELIMINATOR << OrderInfo.OrderSide << LEVEL_1_DELIMINATOR
		<< "PositionEffect" << LEVEL_3_DELIMINATOR << OrderInfo.PositionEffect << LEVEL_1_DELIMINATOR
		<< "PositionEffect2" << LEVEL_3_DELIMINATOR << OrderInfo.PositionEffect2 << LEVEL_1_DELIMINATOR
		<< "OrderQty" << LEVEL_3_DELIMINATOR << OrderInfo.OrderQty << LEVEL_1_DELIMINATOR
		<< "OrderQty2" << LEVEL_3_DELIMINATOR << OrderInfo.OrderQty2 << LEVEL_1_DELIMINATOR
		<< "OrderPrice" << LEVEL_3_DELIMINATOR << OrderInfo.OrderPrice << LEVEL_1_DELIMINATOR
		<< "OrderPrice2" << LEVEL_3_DELIMINATOR << OrderInfo.OrderPrice2 << LEVEL_1_DELIMINATOR
		<< "OrderMatchQty" << LEVEL_3_DELIMINATOR << OrderInfo.OrderMatchQty << LEVEL_1_DELIMINATOR
		<< "OrderMatchQty2" << LEVEL_3_DELIMINATOR << OrderInfo.OrderMatchQty2 << LEVEL_1_DELIMINATOR
		<< "OrderCanceledQty" << LEVEL_3_DELIMINATOR << OrderInfo.OrderCanceledQty << LEVEL_1_DELIMINATOR
		<< "TimeInForce" << LEVEL_3_DELIMINATOR << OrderInfo.TimeInForce << LEVEL_1_DELIMINATOR
		<< "OrderType" << LEVEL_3_DELIMINATOR << OrderInfo.OrderType << LEVEL_1_DELIMINATOR
		<< "ErrorText" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(OrderInfo.ErrorText) << LEVEL_1_DELIMINATOR
		<< "ErrorCode" << LEVEL_3_DELIMINATOR << OrderInfo.ErrorCode << LEVEL_1_DELIMINATOR
		<< "InquiryNo" << LEVEL_3_DELIMINATOR << OrderInfo.InquiryNo << LEVEL_1_DELIMINATOR
		<< "OrderInsertTime" << LEVEL_3_DELIMINATOR << OrderInfo.OrderInsertTime << LEVEL_1_DELIMINATOR
		<< "OrderUpdateTime" << LEVEL_3_DELIMINATOR << OrderInfo.OrderUpdateTime << LEVEL_1_DELIMINATOR
		<< "systemtime" << LEVEL_3_DELIMINATOR << getLocalTimeMicro()
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIFillInfo& TradeInfo)
{
	os << "TapAPIFillInfo={"
		<< "CommodityType" << LEVEL_3_DELIMINATOR << TradeInfo.CommodityType << LEVEL_1_DELIMINATOR
		<< "MatchDateTime" << LEVEL_3_DELIMINATOR << TradeInfo.MatchDateTime << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << TradeInfo.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo" << LEVEL_3_DELIMINATOR << TradeInfo.ContractNo << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag" << LEVEL_3_DELIMINATOR << TradeInfo.CallOrPutFlag << LEVEL_1_DELIMINATOR
		<< "StrikePrice" << LEVEL_3_DELIMINATOR << TradeInfo.StrikePrice << LEVEL_1_DELIMINATOR
		<< "OrderNo" << LEVEL_3_DELIMINATOR << TradeInfo.OrderNo << LEVEL_1_DELIMINATOR
		<< "MatchSide" << LEVEL_3_DELIMINATOR << TradeInfo.MatchSide << LEVEL_1_DELIMINATOR
		<< "PositionEffect" << LEVEL_3_DELIMINATOR << TradeInfo.PositionEffect << LEVEL_1_DELIMINATOR
		<< "MatchQty" << LEVEL_3_DELIMINATOR << TradeInfo.MatchQty << LEVEL_1_DELIMINATOR
		<< "MatchPrice" << LEVEL_3_DELIMINATOR << TradeInfo.MatchPrice << LEVEL_1_DELIMINATOR
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << TradeInfo.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "MatchNo" << LEVEL_3_DELIMINATOR << TradeInfo.MatchNo << LEVEL_1_DELIMINATOR
		<< "ExchangeMatchNo" << LEVEL_3_DELIMINATOR << TradeInfo.ExchangeMatchNo << LEVEL_1_DELIMINATOR
		<< "systemtime" << LEVEL_3_DELIMINATOR << getLocalTimeMicro()
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPINewOrder& order)
{
	os << "TapAPINewOrder={"
		<< "AccountNo" << LEVEL_3_DELIMINATOR << order.AccountNo << LEVEL_1_DELIMINATOR
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << order.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "CommodityType" << LEVEL_3_DELIMINATOR << order.CommodityType << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << order.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo" << LEVEL_3_DELIMINATOR << order.ContractNo << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag" << LEVEL_3_DELIMINATOR << order.CallOrPutFlag << LEVEL_1_DELIMINATOR
		<< "StrikePrice" << LEVEL_3_DELIMINATOR << order.StrikePrice << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag2" << LEVEL_3_DELIMINATOR << order.CallOrPutFlag2 << LEVEL_1_DELIMINATOR
		<< "OrderSide" << LEVEL_3_DELIMINATOR << order.OrderSide << LEVEL_1_DELIMINATOR
		<< "OrderSource" << LEVEL_3_DELIMINATOR << order.OrderSource << LEVEL_1_DELIMINATOR
		<< "OrderType" << LEVEL_3_DELIMINATOR << order.OrderType << LEVEL_1_DELIMINATOR
		<< "PositionEffect" << LEVEL_3_DELIMINATOR << order.PositionEffect << LEVEL_1_DELIMINATOR
		<< "PositionEffect2" << LEVEL_3_DELIMINATOR << order.PositionEffect2 << LEVEL_1_DELIMINATOR
		<< "HedgeFlag" << LEVEL_3_DELIMINATOR << order.HedgeFlag << LEVEL_1_DELIMINATOR
		<< "HedgeFlag2" << LEVEL_3_DELIMINATOR << order.HedgeFlag2 << LEVEL_1_DELIMINATOR
		<< "OrderQty" << LEVEL_3_DELIMINATOR << order.OrderQty << LEVEL_1_DELIMINATOR
		<< "OrderPrice" << LEVEL_3_DELIMINATOR << order.OrderPrice << LEVEL_1_DELIMINATOR
		<< "OrderQty2" << LEVEL_3_DELIMINATOR << order.OrderQty2 << LEVEL_1_DELIMINATOR
		<< "OrderPrice2" << LEVEL_3_DELIMINATOR << order.OrderPrice2 << LEVEL_1_DELIMINATOR
		<< "TimeInForce" << LEVEL_3_DELIMINATOR << order.TimeInForce << LEVEL_1_DELIMINATOR
		<< "OrderMinQty" << LEVEL_3_DELIMINATOR << order.OrderMinQty << LEVEL_1_DELIMINATOR
		<< "RefInt" << LEVEL_3_DELIMINATOR << order.RefString << LEVEL_1_DELIMINATOR
		<< "MarketLevel" << LEVEL_3_DELIMINATOR << to_string(order.MarketLevel) << LEVEL_1_DELIMINATOR
		<< "TacticsType" << LEVEL_3_DELIMINATOR << order.TacticsType << LEVEL_1_DELIMINATOR
		<< "TriggerCondition" << LEVEL_3_DELIMINATOR << order.TriggerCondition << LEVEL_1_DELIMINATOR
		<< "TriggerPriceType" << LEVEL_3_DELIMINATOR << order.TriggerPriceType << LEVEL_1_DELIMINATOR
		<< "InquiryNo" << LEVEL_3_DELIMINATOR << order.InquiryNo << LEVEL_1_DELIMINATOR
		<< "IsRiskOrder" << LEVEL_3_DELIMINATOR << order.IsRiskOrder << LEVEL_1_DELIMINATOR
		<< "AddOneIsValid" << LEVEL_3_DELIMINATOR << order.AddOneIsValid << LEVEL_1_DELIMINATOR
		<< "FutureAutoCloseFlag" << LEVEL_3_DELIMINATOR << order.FutureAutoCloseFlag
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIReqQuoteNotice& pForQuoteRsp)
{
	os << "TapAPIReqQuoteNotice={"
		<< "ExchangeNo" << LEVEL_3_DELIMINATOR << pForQuoteRsp.ExchangeNo << LEVEL_1_DELIMINATOR
		<< "CommodityType" << LEVEL_3_DELIMINATOR << pForQuoteRsp.CommodityType << LEVEL_1_DELIMINATOR
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << pForQuoteRsp.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo" << LEVEL_3_DELIMINATOR << pForQuoteRsp.ContractNo << LEVEL_1_DELIMINATOR
		<< "StrikePrice" << LEVEL_3_DELIMINATOR << pForQuoteRsp.StrikePrice << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag" << LEVEL_3_DELIMINATOR << pForQuoteRsp.CallOrPutFlag << LEVEL_1_DELIMINATOR
		<< "InquiryNo" << LEVEL_3_DELIMINATOR << pForQuoteRsp.InquiryNo << LEVEL_1_DELIMINATOR
		<< "UpdateTime" << LEVEL_3_DELIMINATOR << pForQuoteRsp.UpdateTime
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIQuotLoginRspInfo& loginRspInfo)
{
	os << "TapAPIQuotLoginRspInfo={"
		<< "用户编号" << LEVEL_3_DELIMINATOR << loginRspInfo.UserNo << LEVEL_1_DELIMINATOR
		<< "用户类型" << LEVEL_3_DELIMINATOR << loginRspInfo.UserType << LEVEL_1_DELIMINATOR
		<< "用户名" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(loginRspInfo.UserName) << LEVEL_1_DELIMINATOR
		<< "行情临时密码" << LEVEL_3_DELIMINATOR << loginRspInfo.QuoteTempPassword << LEVEL_1_DELIMINATOR
		<< "预留信息" << LEVEL_3_DELIMINATOR << loginRspInfo.ReservedInfo << LEVEL_1_DELIMINATOR
		<< "上次登录IP" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginIP << LEVEL_1_DELIMINATOR
		<< "上次登录端口" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginProt << LEVEL_1_DELIMINATOR
		<< "上次登录时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLoginTime << LEVEL_1_DELIMINATOR
		<< "上次退出时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastLogoutTime << LEVEL_1_DELIMINATOR
		<< "当前交易日期" << LEVEL_3_DELIMINATOR << loginRspInfo.TradeDate << LEVEL_1_DELIMINATOR
		<< "上次结算时间" << LEVEL_3_DELIMINATOR << loginRspInfo.LastSettleTime << LEVEL_1_DELIMINATOR
		<< "系统启动时间" << LEVEL_3_DELIMINATOR << loginRspInfo.StartTime << LEVEL_1_DELIMINATOR
		<< "系统初始化时间" << LEVEL_3_DELIMINATOR << loginRspInfo.InitTime
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const TapAPIQuoteWhole& info)
{
	os << "TapAPIQuoteWhole={"
		<< "CommodityNo" << LEVEL_3_DELIMINATOR << info.Contract.Commodity.CommodityNo << LEVEL_1_DELIMINATOR
		<< "ContractNo1" << LEVEL_3_DELIMINATOR << info.Contract.ContractNo1 << LEVEL_1_DELIMINATOR
		<< "CallOrPutFlag1" << LEVEL_3_DELIMINATOR << info.Contract.CallOrPutFlag1 << LEVEL_1_DELIMINATOR
		<< "StrikePrice1" << LEVEL_3_DELIMINATOR << info.Contract.StrikePrice1 << LEVEL_1_DELIMINATOR
		<< "bid1PriceOnMarket" << LEVEL_3_DELIMINATOR << info.QBidPrice[0] << LEVEL_1_DELIMINATOR
		<< "ask1PriceOnMarket" << LEVEL_3_DELIMINATOR << info.QAskPrice[0] << LEVEL_1_DELIMINATOR
		<< "bid1VolumeOnMarket" << LEVEL_3_DELIMINATOR << info.QBidQty[0] << LEVEL_1_DELIMINATOR
		<< "ask1VolumeOnMarket" << LEVEL_3_DELIMINATOR << info.QAskQty[0] << LEVEL_1_DELIMINATOR
		<< "QLimitUpPrice" << LEVEL_3_DELIMINATOR << info.QLimitUpPrice << LEVEL_1_DELIMINATOR
		<< "QLimitDownPrice" << LEVEL_3_DELIMINATOR << info.QLimitDownPrice << LEVEL_1_DELIMINATOR
		<< "QPreClosingPrice" << LEVEL_3_DELIMINATOR << info.QPreClosingPrice << LEVEL_1_DELIMINATOR
		<< "QPreSettlePrice" << LEVEL_3_DELIMINATOR << info.QPreSettlePrice << LEVEL_1_DELIMINATOR
		<< "QTotalQty" << LEVEL_3_DELIMINATOR << info.QTotalQty << LEVEL_1_DELIMINATOR
		<< "QTotalTurnover" << LEVEL_3_DELIMINATOR << info.QTotalTurnover << LEVEL_1_DELIMINATOR
		<< "QLastPrice" << LEVEL_3_DELIMINATOR << info.QLastPrice << LEVEL_1_DELIMINATOR
		<< "TradingState" << LEVEL_3_DELIMINATOR << int(info.TradingState) << LEVEL_1_DELIMINATOR
		<< "QPositionQty" << LEVEL_3_DELIMINATOR << info.QPositionQty
		<< "}";
	return os;
}

std::string toString(cms::Message const* message)
{
    stringstream ss;
    for (auto p : message->getPropertyNames())
    {
        ss << p << LEVEL_3_DELIMINATOR << message->getStringProperty(p) << LEVEL_2_DELIMINATOR;
    }
    return ss.str();
}
std::string toString(cms::MapMessage const* message)
{
    stringstream ss;
    ss << toString((cms::Message const*)message);
    for (auto key : message->getMapNames())
    {
        cms::Message::ValueType valueType = message->getValueType(key);
        switch(valueType)
        {
            case cms::Message::BYTE_ARRAY_TYPE:
                ss << key << LEVEL_3_DELIMINATOR;
                for (auto byte : message->getBytes(key))
                    ss << (int)byte << INNER_LEVEL_1_DELIMINATOR;
                ss << LEVEL_2_DELIMINATOR;
                break;
            default:
                ss << key << LEVEL_3_DELIMINATOR << message->getString(key) << LEVEL_2_DELIMINATOR;
                break;
        }
    }
    return ss.str();
}

tostream& operator<<(log4cplus::tostream& outs, const std::string& string)
{
    outs << string.c_str();
    return outs;
}


std::string getDateTimeString(std::chrono::system_clock::time_point t)
{
      auto as_time_t = std::chrono::system_clock::to_time_t(t);
      std::tm tm = *localtime(&as_time_t);
      ostringstream ss;
      //ss.imbue(std::locale("zh_CN.utf8"));
      ss << put_time(&tm, "%Y-%m-%d %H:%M:%S");
      return ss.str();
}

vector<unsigned char> toByteArray(const volatile int* array_, int length_)
{
    vector<unsigned char> arrayOfBytes(4 * length_);
    for (int i = 0; i< length_; ++i)
    {
        int value = array_[i];
        for (int j = 0; j < 4; j++)
            arrayOfBytes[4 * i + 3 - j] = (value >> j * 8);
    }
    return arrayOfBytes;
}

template<std::size_t Size>
std::vector<unsigned char> toByteArray(std::array<std::atomic<int>, Size> const& array_)
{
    vector<unsigned char> arrayOfBytes(4 * Size);
    for (int i = 0; i< Size; ++i)
    {
        int value = array_[i];
        for (int j = 0; j < 4; j++)
            arrayOfBytes[4 * i + 3 - j] = (value >> j * 8);
    }
    return arrayOfBytes;
}

vector<unsigned char> toByteArray(const volatile OrderStatus* array_, int length_)
{
    vector<unsigned char> arrayOfBytes(length_);
    for (int i = 0; i < length_; ++i)
    {
        arrayOfBytes[i] = (unsigned char)array_[i];
    }
    return arrayOfBytes;
}
vector<unsigned char> toByteArray(const volatile PriceSuggestor* array_, int length_)
{
    vector<unsigned char> arrayOfBytes(length_);
    for (int i = 0; i < length_; ++i)
    {
        arrayOfBytes[i] = (unsigned char)array_[i];
    }
    return arrayOfBytes;
}

vector<unsigned char> toByteArray(const volatile ErrorId* array_, int length_)
{
    vector<unsigned char> arrayOfBytes(length_);
    for (int i = 0; i < length_; ++i)
    {
        arrayOfBytes[i] = (unsigned char)array_[i];
    }
    return arrayOfBytes;
}

vector<unsigned char> toByteArray(const volatile ExchangeId* array_, int length_)
{
    vector<unsigned char> arrayOfBytes(length_);
    for (int i = 0; i < length_; ++i)
    {
        arrayOfBytes[i] = (unsigned char)array_[i];
    }
    return arrayOfBytes;
}

std::pair<Order, Order> getDerivedOrders(Quote const& quote_)
{
    Order bidOrder;
    strcpy(bidOrder.orderId, quote_.bidOrderId);
    bidOrder.orderPrice = quote_.bidOrderPrice;
    bidOrder.longShort = LONG_;
    bidOrder.openClose = quote_.bidOpenClose;
    bidOrder.volumeOriginalTotal = quote_.bidVolumeOriginalTotal;
    bidOrder.volumeTotal = quote_.bidVolumeTotal;
    bidOrder.volumeTraded = quote_.bidVolumeTraded;
    bidOrder.orderStatus = quote_.bidOrderStatus;
    bidOrder.instrumentId = quote_.instrumentId;
    bidOrder.level = quote_.level;
    bidOrder.strategyId = quote_.strategyId;
    bidOrder.portfolioId = quote_.portfolioId;
    bidOrder.platformId = quote_.platformId;
    bidOrder.sourceId = quote_.sourceId;
    bidOrder.internalOrderId = quote_.bidInternalOrderId;
    bidOrder.exchangeId = quote_.exchangeId;
    bidOrder.orderType = LIMIT;
    bidOrder.matchCondition = GFD;
    bidOrder.correlatedQuoteId = quote_.internalQuoteId;
    bidOrder.basePrice = quote_.baseBidPrice;
	strcpy(bidOrder.errorMessage, quote_.errorMessage);
	strcpy(bidOrder.comments, quote_.comments);

    Order askOrder;
    strcpy(askOrder.orderId, quote_.askOrderId);
    askOrder.orderPrice = quote_.askOrderPrice;
    askOrder.longShort = SHORT_;
    askOrder.openClose = quote_.askOpenClose;
    askOrder.volumeOriginalTotal = quote_.askVolumeOriginalTotal;
    askOrder.volumeTotal = quote_.askVolumeTotal;
    askOrder.volumeTraded = quote_.askVolumeTraded;
    askOrder.orderStatus = quote_.askOrderStatus;
    askOrder.instrumentId = quote_.instrumentId;
    askOrder.level = quote_.level;
    askOrder.strategyId = quote_.strategyId;
    askOrder.portfolioId = quote_.portfolioId;
    askOrder.platformId = quote_.platformId;
    askOrder.sourceId = quote_.sourceId;
    askOrder.internalOrderId = quote_.askInternalOrderId;
    askOrder.exchangeId = quote_.exchangeId;
    askOrder.orderType = LIMIT;
    askOrder.matchCondition = GFD;
    askOrder.correlatedQuoteId = quote_.internalQuoteId;
    askOrder.basePrice = quote_.baseAskPrice;
	strcpy(askOrder.errorMessage, quote_.errorMessage);
	strcpy(askOrder.comments, quote_.comments);

    return make_pair(bidOrder, askOrder);
}

std::string gb2312ToUtf8(std::string const &strGb2312)
{
    std::vector<wchar_t> buff(strGb2312.size());
    std::locale loc("zh_CN.GB18030");
    wchar_t* pwszNext = nullptr;
    const char* pszNext = nullptr;
    mbstate_t state = {};
    int res = std::use_facet<std::codecvt<wchar_t, char, mbstate_t> >
        (loc).in(state,
                strGb2312.data(), strGb2312.data() + strGb2312.size(), pszNext,
                buff.data(), buff.data() + buff.size(), pwszNext);

    if (std::codecvt_base::ok == res)
    {
        std::wstring_convert<std::codecvt_utf8<wchar_t>> cutf8;
        return cutf8.to_bytes(std::wstring(buff.data(), pwszNext));
    }

    return "";
}

std::string systemTimePointToString(std::chrono::system_clock::time_point timePoint_)
{
    using namespace std::chrono;
    auto ms = duration_cast<milliseconds>(timePoint_.time_since_epoch()) % 1000;
    auto timer = system_clock::to_time_t(timePoint_);
    std::tm bt = *std::localtime(&timer);
    std::ostringstream oss;
    oss << std::put_time(&bt, "%H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count();

    return oss.str();
}

std::string systemDateTimePointToString(std::chrono::system_clock::time_point timePoint_)
{
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(timePoint_.time_since_epoch()) % 1000;
	auto timer = system_clock::to_time_t(timePoint_);
	std::tm bt = *std::localtime(&timer);
	std::ostringstream oss;
	oss << std::put_time(&bt, "%Y-%m-%d %H:%M:%S");
	oss << '.' << std::setfill('0') << std::setw(3) << ms.count();

	return oss.str();
}

int base64_encode(const unsigned char *sourcedata, int sourdatalen, char *base64)
{
	int i = 0, j = 0;
	unsigned char trans_index = 0;//索引为8位，但高两位都为0
	// const int datalength = strlen((const char*)sourcedata);
	const int datalength = sourdatalen;
	for (; i < datalength; i += 3) {
		trans_index = ((sourcedata[i] >> 2) & 0x3f);
		base64[j++] = base64char[(int)trans_index];
		//第二个
		trans_index = ((sourcedata[i] << 4) & 0x30);
		if ((i + 1) < datalength) {
			trans_index |= ((sourcedata[i + 1] >> 4) & 0x0f);
			base64[j++] = base64char[(int)trans_index];
		}
		else {
			base64[j++] = base64char[(int)trans_index];

			base64[j++] = padding_char;

			base64[j++] = padding_char;

			break;//超出总长度退出循环
		}
		//第三个
		trans_index = ((sourcedata[i + 1] << 2) & 0x3c);
		if ((i + 2) < datalength) {
			trans_index |= ((sourcedata[i + 2] >> 6) & 0x03);
			base64[j++] = base64char[(int)trans_index];

			trans_index = sourcedata[i + 2] & 0x3f;
			base64[j++] = base64char[(int)trans_index];
		}
		else {
			base64[j++] = base64char[(int)trans_index];

			base64[j++] = padding_char;

			break;
		}
	}

	base64[j] = '\0';

	return 0;
}
