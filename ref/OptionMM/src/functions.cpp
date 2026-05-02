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
#include "PersistenceService.h"

using namespace std;
using namespace log4cplus;
using namespace configuru;
using namespace date;
using namespace PersistenceService;

void loadConfigurationJSON(std::string const& path_)
{
	auto config = parse_file(path_, FORGIVING);

	STRATEGY_LOGGER_NAME = (string)config["strategy"]["logger_name"];

	MESSAGE_MQ_ADDRESS = (string)config["message"]["address"];
	SERVER_PUBLISH_TOPIC_NAME = (string)config["message"]["server_publish_topic_name"];
	CLIENT_DEMAND_QUEUE_NAME = (string)config["message"]["client_demand_queue_name"];

	DATABASE_FILE_NAME = (string)config["database"]["database_file_name"];
	REDIS_HOST = (string)config["database"]["redis_host"];
	REDIS_PORT = (int)config["database"]["redis_port"];
	REDIS_DATABASE = (int)config["database"]["redis_database"];
	REDIS_PWD = (string)config["database"]["redis_pwd"];

	RISK_CALCULATION_INTERVAL = (int)config["risk"]["calculation_interval"];
	RISK_PUBLISH_INTERVAL = (int)config["risk"]["publish_interval"];
	string risk_future_mode_str = (string)config["risk"]["future_mode"];
	if ("true" == risk_future_mode_str || "True" == risk_future_mode_str || "TRUE" == risk_future_mode_str)
	{
		RISK_FUTURE_MODE = true;
	}

	MAX_OUTSTANDING_POSITION_THRESHOLD = (int)config["order/quote"]["outstanding_position_threshold"];

	for (auto& arrfo : config["future_obligation"].as_array())
	{
		string future_id = (string)arrfo["future_id"];
		FutureObligation fo;
		fo.maxTick = (int)arrfo["max_tick"];
		fo.minVolume = (int)arrfo["min_volume"];
		FUTURE_OBLIGATION_MAP[future_id] = fo;
	}

	string enable_close_switch_open = (string)config["optimization"]["enable_close_switch_open"];
	if (enable_close_switch_open == "true" || enable_close_switch_open == "TRUE") {
		ENABLE_CLOSE_SWITCH_OPEN = true;
	}
	else {
		ENABLE_CLOSE_SWITCH_OPEN = false;
	}

	string enable_suspend = (string)config["optimization"]["enable_suspend"];
	if (enable_suspend == "true" || enable_suspend == "TRUE") {
		ENABLE_SUSPEND = true;
	}
	else {
		ENABLE_SUSPEND = false;
	}

    if(config["optimization"].has_key("enable_firstpacket"))
    {
        string enable_firstpacket = (string)config["optimization"]["enable_firstpacket"];
        if (enable_firstpacket == "true" || enable_firstpacket == "TRUE") {
            ENABLE_FIRST_PACKET = true;
        }
        else {
            ENABLE_FIRST_PACKET = false;
        }
    }

	string enable_no_delete_again = (string)config["optimization"]["enable_no_delete_again"];
	if (enable_no_delete_again == "true" || enable_no_delete_again == "TRUE") {
		ENABLE_NO_DELETE_AGAIN = true;
	}
	else {
		ENABLE_NO_DELETE_AGAIN = false;
	}

	ERR_SUSPEND_TIME = (int)config["optimization"]["err_suspend_time"];
	TIMEOUT_UPPER_LIMIT = (int)config["optimization"]["timeout_upper_limit"];
	TIMEOUT_SUSPEND_TIME = (int)config["optimization"]["timeout_suspend_time"];

    if (config.has_key("log_level")) {
        if (config["log_level"].has_key("all")) {
            SET_ALL_LOG_LEVEL = (int)config["log_level"]["all"];
        }
        if (config["log_level"].has_key("PersistenceService")) {
            PERSISTENCESERVICE_LOG_LEVEL = (int)config["log_level"]["PersistenceService"];
        }
        if (config["log_level"].has_key("OrderService")) {
            ORDERSERVICE_LOG_LEVEL = (int)config["log_level"]["OrderService"];
        }
        if (config["log_level"].has_key("StrategyLogService")) {
            STRATEGY_LOG_LEVEL = (int)config["log_level"]["StrategyLogService"];
        }
        if (config["log_level"].has_key("md")) {
            MARKETDATA_LOG_LEVEL = (int)config["log_level"]["md"];
        }
        if (config["log_level"].has_key("counter")) {
            COUNTER_LOG_LEVEL = (int)config["log_level"]["counter"];
        }
    }

	if (config.has_key("log_num")) {
        if (config["log_num"].has_key("curve")) {
            CURVE_LOG_NUM = (int)config["log_num"]["curve"];
        }
        if (config["log_num"].has_key("expiryPricing")) {
            EXPIRY_PRICING_LOG_NUM = (int)config["log_num"]["expiryPricing"];
        }
    }

    if (config.has_key("cpu_affinity"))
    {
        if (config["cpu_affinity"].has_key("md_service"))
        {
            auto num = (int)config["cpu_affinity"]["md_service"];
            if (num > 0)
            {
                MD_SERVICE_CPU_AFFINITY_NUM = num;
            }
        }
        if (config["cpu_affinity"].has_key("vol_service"))
        {
            auto num = (int)config["cpu_affinity"]["vol_service"];
            if (num > 0)
            {
                VOL_SERVICE_CPU_AFFINITY_NUM = num;
            }
        }
        if (config["cpu_affinity"].has_key("order_service"))
        {
            auto num = (int)config["cpu_affinity"]["order_service"];
            if (num > 0)
            {
                ORDER_SERVICE_CPU_AFFINITY_NUM = num;
            }
        }
        if (config["cpu_affinity"].has_key("strategy_service"))
        {
            auto& arr = config["cpu_affinity"]["strategy_service"]; 
            if (arr.is_array())
            {
                for (const Config& element : arr.as_array())
                {
                    int num = (int)element;
                    if (num > 0)
                    {
                        STRATEGY_CPU_AFFINITY_NUM_SET.insert(num);
                    }
                }
            }
        }
    }

    if (config.has_key("persist")) {
        string persist_enable_str = (string)config["persist"]["enable"];
        if ("true" == persist_enable_str || "True" == persist_enable_str || "TRUE" == persist_enable_str) {
            PERSIST_ENABLE = true; 
        }
        PERSIST_LISTEN_ADDR = (string)config["persist"]["listen_addr"];
        PERSIST_LISTEN_PORT = (unsigned short)config["persist"]["listen_port"];
        PERSIST_TCP_DIR = (string)config["persist"]["tcp_dir"];
        PERSIST_NAME = (string)config["persist"]["name"];
    }
    if (config.has_key("speed_alarm")) {
        string enable_speed_alarm = (string)config["speed_alarm"]["enable"];
        if ("true" == enable_speed_alarm || "True" == enable_speed_alarm || "TRUE" == enable_speed_alarm) {
            SPEED_ALARM_ENABLE = true;
            SPEED_LIMIT_TIME_INTERVAL = (uint64_t)config["speed_alarm"]["time_interval"] * 1000 * 1000 * 1000; // use ns
            MAX_SPEED_LIMIT_PER_PERIOD = (uint32_t)config["speed_alarm"]["max_speed"];
            MAX_SUCCESSION_SPEED_LIMIT_EXCEEDED_LIMIT = (uint32_t)config["speed_alarm"]["succession_limit"];
            if (0 == SPEED_LIMIT_TIME_INTERVAL || 0 == MAX_SPEED_LIMIT_PER_PERIOD || 0 == MAX_SUCCESSION_SPEED_LIMIT_EXCEEDED_LIMIT) {
                SPEED_ALARM_ENABLE = false;
                std::cout  << "流控功能已关闭, 错误的流控参数配置（参数值必须大于0）!!!" << std::endl;
            }
        } else {
            SPEED_ALARM_ENABLE = false;
        }
    } else {
        SPEED_ALARM_ENABLE = false;
    }

    if (config.has_key("enable_switch"))
    {
        string enable_deleted_err_retry = (string)config["enable_switch"]["deleted_err_retry"];
        if ("true" == enable_deleted_err_retry || "True" == enable_deleted_err_retry || "TRUE" == enable_deleted_err_retry)
        {
            ENABLE_DELETED_ERR_RETRY = true;
        }
    }

    if (config.has_key("common"))
    {
        if (config["common"].has_key("stop_mm_day"))
        {
            STOP_MM_DAY = (uint32_t)config["common"]["stop_mm_day"];
        }
    }
}

void reloadLogJSON(std::string const& path_)
{
    try
    {
        auto config = parse_file(path_, FORGIVING);

        if (config.has_key("log_level"))
        {
            if (config["log_level"].has_key("OrderService"))
            {
                auto configValue = (int)config["log_level"]["OrderService"];
                if (configValue != ORDERSERVICE_LOG_LEVEL)
                {
                    ORDERSERVICE_LOG_LEVEL = configValue;
                    cout << "reload ORDERSERVICE_LOG_LEVEL:" << ORDERSERVICE_LOG_LEVEL << endl;
                }
            }
            if (config["log_level"].has_key("StrategyLogService"))
            {
                auto configValue = (int)config["log_level"]["StrategyLogService"];
                if (configValue != STRATEGY_LOG_LEVEL)
                {
                    STRATEGY_LOG_LEVEL = configValue;
                    cout << "reload STRATEGY_LOG_LEVEL:" << STRATEGY_LOG_LEVEL << endl;
                }
            }
        }
    }
    catch (exception& e)
    {
        cout << "reloadLogJSON处理函数出错！原因：" << e.what() << endl;
    }
    catch (...)
    {
        cout << "reloadLogJSON处理函数出错！" << endl;
    }
}

int hashInstrumentId(string const& instrumentCode_)
{
	shared_lock<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
	auto it = INSTRUMENT_HASH_TABLE.find(instrumentCode_);
	if (it == INSTRUMENT_HASH_TABLE.end())
		return -1;
	else
		return it->second;
}

string toString(Trade const& trade_)
{
	stringstream ss;
	ss << "tid" << LEVEL_3_DELIMINATOR << trade_.tradeId << LEVEL_2_DELIMINATOR
		<< "internalId" << LEVEL_3_DELIMINATOR << trade_.internalId << LEVEL_2_DELIMINATOR
		<< "strategyLocalId" << LEVEL_3_DELIMINATOR << trade_.strategyLocalId << LEVEL_2_DELIMINATOR
		<< "tiid" << LEVEL_3_DELIMINATOR << trade_.instrumentId << LEVEL_2_DELIMINATOR
		<< "tttime" << LEVEL_3_DELIMINATOR << trade_.tradeTime << LEVEL_2_DELIMINATOR
		<< "tbs" << LEVEL_3_DELIMINATOR << trade_.longShort << LEVEL_2_DELIMINATOR
		<< "toc" << LEVEL_3_DELIMINATOR << trade_.openClose << LEVEL_2_DELIMINATOR
		<< "ttrpr" << LEVEL_3_DELIMINATOR << trade_.tradedPrice << LEVEL_2_DELIMINATOR
		<< "basePriceTrade" << LEVEL_3_DELIMINATOR << trade_.basePriceTrade << LEVEL_2_DELIMINATOR
		<< "volatilityTrade" << LEVEL_3_DELIMINATOR << trade_.volatilityTrade << LEVEL_2_DELIMINATOR
        << "delta" << LEVEL_3_DELIMINATOR << trade_.delta << LEVEL_2_DELIMINATOR
        << "vega" << LEVEL_3_DELIMINATOR << trade_.vega<< LEVEL_2_DELIMINATOR
        << "tvoltrd" << LEVEL_3_DELIMINATOR << trade_.volumeTraded << LEVEL_2_DELIMINATOR
		<< "tcmns" << LEVEL_3_DELIMINATOR << trade_.comments << LEVEL_2_DELIMINATOR
		<< "tsid" << LEVEL_3_DELIMINATOR << trade_.strategyId << LEVEL_2_DELIMINATOR
		<< "deleted" << LEVEL_3_DELIMINATOR << trade_.isDeleted << LEVEL_2_DELIMINATOR
		<< "tpid" << LEVEL_3_DELIMINATOR << trade_.portfolioId << LEVEL_2_DELIMINATOR
        << "theoreticalPriceTrade" << LEVEL_3_DELIMINATOR << trade_.theoreticalPriceTrade << LEVEL_2_DELIMINATOR
        << "trigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(trade_.triggerEvent) << LEVEL_2_DELIMINATOR
        << "trigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(trade_.triggerEvent)] << LEVEL_2_DELIMINATOR
        << "basisTrade" << LEVEL_3_DELIMINATOR << trade_.basisTrade
		;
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
		<< LEVEL_2_DELIMINATOR << "productId" << LEVEL_3_DELIMINATOR << instrument_.productId
		<< LEVEL_2_DELIMINATOR << "upperlimit" << LEVEL_3_DELIMINATOR << instrument_.upperLimit
		<< LEVEL_2_DELIMINATOR << "lowerlimit" << LEVEL_3_DELIMINATOR << instrument_.lowerLimit
		<< LEVEL_2_DELIMINATOR << "longposition" << LEVEL_3_DELIMINATOR << instrument_.totalLongPosition
		<< LEVEL_2_DELIMINATOR << "shortposition" << LEVEL_3_DELIMINATOR << instrument_.totalShortPosition
		<< LEVEL_2_DELIMINATOR << "longNetOpen" << LEVEL_3_DELIMINATOR << instrument_.todayLongPosition
		<< LEVEL_2_DELIMINATOR << "shortNetOpen" << LEVEL_3_DELIMINATOR << instrument_.todayShortPosition
		<< LEVEL_2_DELIMINATOR << "precloseprice" << LEVEL_3_DELIMINATOR << instrument_.preclosePrice
		<< LEVEL_2_DELIMINATOR << "presettleprice" << LEVEL_3_DELIMINATOR << instrument_.presettlePrice
		<< LEVEL_2_DELIMINATOR << "mintick" << LEVEL_3_DELIMINATOR << instrument_.minimumTick
		<< LEVEL_2_DELIMINATOR << "cpmap" << LEVEL_3_DELIMINATOR << instrument_.callPutMapIndex
		// << LEVEL_2_DELIMINATOR << "strategyid" << LEVEL_3_DELIMINATOR << toString(instrument_.pStrategy)
		<< LEVEL_2_DELIMINATOR << "exchangeid" << LEVEL_3_DELIMINATOR << instrument_.exchangeId
		<< LEVEL_2_DELIMINATOR << "bidsidetradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradesAllowed)
		<< LEVEL_2_DELIMINATOR << "asksidetradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradesAllowed)
		<< LEVEL_2_DELIMINATOR << "lngtraded" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTraded)
		<< LEVEL_2_DELIMINATOR << "shttraded" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTraded)
		<< LEVEL_2_DELIMINATOR << "lots" << LEVEL_3_DELIMINATOR << toString(instrument_.lots)
		<< LEVEL_2_DELIMINATOR << "volatilitybidspread" << LEVEL_3_DELIMINATOR << toString(instrument_.volatilityBidSpread)
		<< LEVEL_2_DELIMINATOR << "volatilityaskspread" << LEVEL_3_DELIMINATOR << toString(instrument_.volatilityAskSpread)
		<< LEVEL_2_DELIMINATOR << "basebidspread" << LEVEL_3_DELIMINATOR << toString(instrument_.baseBidSpread)
		<< LEVEL_2_DELIMINATOR << "baseaskspread" << LEVEL_3_DELIMINATOR << toString(instrument_.baseAskSpread)
		<< LEVEL_2_DELIMINATOR << "theoreticalvolatility" << LEVEL_3_DELIMINATOR << instrument_.theoreticalVolatility
		<< LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << instrument_.theoreticalPrice
		<< LEVEL_2_DELIMINATOR << "bidoffset" << LEVEL_3_DELIMINATOR << instrument_.bidOffset
		<< LEVEL_2_DELIMINATOR << "askoffset" << LEVEL_3_DELIMINATOR << instrument_.askOffset
		<< LEVEL_2_DELIMINATOR << "errorid" << LEVEL_3_DELIMINATOR << toString(instrument_.errorId)
		<< LEVEL_2_DELIMINATOR << "atflag" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradingFlag)
		<< LEVEL_2_DELIMINATOR << "btflag" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradingFlag)
		<< LEVEL_2_DELIMINATOR << "maxretries" << LEVEL_3_DELIMINATOR << toString(instrument_.maxRetries)
		<< LEVEL_2_DELIMINATOR << "theta" << LEVEL_3_DELIMINATOR << instrument_.theta
		<< LEVEL_2_DELIMINATOR << "vega" << LEVEL_3_DELIMINATOR << instrument_.vega
		<< LEVEL_2_DELIMINATOR << "delta" << LEVEL_3_DELIMINATOR << instrument_.delta
        << LEVEL_2_DELIMINATOR << "shadowdelta" << LEVEL_3_DELIMINATOR << instrument_.shadowDelta
		<< LEVEL_2_DELIMINATOR << "gamma" << LEVEL_3_DELIMINATOR << instrument_.skewCashGamma
		<< LEVEL_2_DELIMINATOR << "instrumentType" << LEVEL_3_DELIMINATOR << static_cast<int>(instrument_.instrumentType)
		<< LEVEL_2_DELIMINATOR << "retries" << LEVEL_3_DELIMINATOR << toString(instrument_.retries)
		<< LEVEL_2_DELIMINATOR << "totalCancelCount" << LEVEL_3_DELIMINATOR << instrument_.totalCancelCount
		<< LEVEL_2_DELIMINATOR << "maxTotalCancelCount" << LEVEL_3_DELIMINATOR << instrument_.maxTotalCancelCount
		<< LEVEL_2_DELIMINATOR << "totalSendCount" << LEVEL_3_DELIMINATOR << instrument_.totalSendCount
		<< LEVEL_2_DELIMINATOR << "selfOrderSentVolume" << LEVEL_3_DELIMINATOR << instrument_.selfOrderSentVolume
		<< LEVEL_2_DELIMINATOR << "statisticTradingDay" << LEVEL_3_DELIMINATOR << instrument_.statisticTradingDay
		<< LEVEL_2_DELIMINATOR << "asksideautocleartradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradesAutoClearAllowed)
		<< LEVEL_2_DELIMINATOR << "bidsideautocleartradesallowed" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradesAutoClearAllowed)
		<< LEVEL_2_DELIMINATOR << "bstatus" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideStatus)
		<< LEVEL_2_DELIMINATOR << "astatus" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideStatus)
		<< LEVEL_2_DELIMINATOR << "qstatus" << LEVEL_3_DELIMINATOR << toString(instrument_.quoteStatus)
		<< LEVEL_2_DELIMINATOR << "lngtradedtoclear" << LEVEL_3_DELIMINATOR << toString(instrument_.bidSideTradedToClear)
		<< LEVEL_2_DELIMINATOR << "shttradedtoclear" << LEVEL_3_DELIMINATOR << toString(instrument_.askSideTradedToClear)
		<< LEVEL_2_DELIMINATOR << "lngorigvol" << LEVEL_3_DELIMINATOR << toString(instrument_.bidQuantity)
		<< LEVEL_2_DELIMINATOR << "shtorigvol" << LEVEL_3_DELIMINATOR << toString(instrument_.askQuantity)
		<< LEVEL_2_DELIMINATOR << "lngvol" << LEVEL_3_DELIMINATOR << toString(instrument_.bidVolume)
		<< LEVEL_2_DELIMINATOR << "shtvol" << LEVEL_3_DELIMINATOR << toString(instrument_.askVolume)
		<< LEVEL_2_DELIMINATOR << "lngioid" << LEVEL_3_DELIMINATOR << toString(instrument_.bidInternalId)
		<< LEVEL_2_DELIMINATOR << "shtioid" << LEVEL_3_DELIMINATOR << toString(instrument_.askInternalId)
		<< LEVEL_2_DELIMINATOR << "lngpr" << LEVEL_3_DELIMINATOR << toString(instrument_.bidOrderPrice)
		<< LEVEL_2_DELIMINATOR << "shtpr" << LEVEL_3_DELIMINATOR << toString(instrument_.askOrderPrice)
		<< LEVEL_2_DELIMINATOR << "isMM" << LEVEL_3_DELIMINATOR << instrument_.isMM
		;
	return ss.str();
}

string toString(const std::vector<std::string>& keyValuePairs_)
{
	stringstream ss;
	for (auto it = keyValuePairs_.begin(); it < keyValuePairs_.end(); it++)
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
	ss << LEVEL_2_DELIMINATOR << "cashDelta" << LEVEL_3_DELIMINATOR << risk_.cashDelta;
	ss << LEVEL_2_DELIMINATOR << "skewcashgamma" << LEVEL_3_DELIMINATOR << risk_.skewCashGamma;
	ss << LEVEL_2_DELIMINATOR << "vega" << LEVEL_3_DELIMINATOR << risk_.vega;
	ss << LEVEL_2_DELIMINATOR << "theta" << LEVEL_3_DELIMINATOR << risk_.theta;
	ss << LEVEL_2_DELIMINATOR << "slopeRisk" << LEVEL_3_DELIMINATOR << risk_.slopeRisk;
	ss << LEVEL_2_DELIMINATOR << "updatetime" << LEVEL_3_DELIMINATOR << risk_.updateTime;
	ss << LEVEL_2_DELIMINATOR << "markettradingpnl" << LEVEL_3_DELIMINATOR << risk_.marketTradingPnL;
	ss << LEVEL_2_DELIMINATOR << "marketPrice" << LEVEL_3_DELIMINATOR << risk_.marketPrice;
	ss << LEVEL_2_DELIMINATOR << "theoreticaltradingpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalTradingPnL;
	ss << LEVEL_2_DELIMINATOR << "theoreticalvolatility" << LEVEL_3_DELIMINATOR << risk_.theoreticalVolatility;
	ss << LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalPrice;
	ss << LEVEL_2_DELIMINATOR << "theoreticalbaseprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalBasePrice;
	ss << LEVEL_2_DELIMINATOR << "averagebuyprice" << LEVEL_3_DELIMINATOR << risk_.averageBuyPrice;
	ss << LEVEL_2_DELIMINATOR << "averagesellprice" << LEVEL_3_DELIMINATOR << risk_.averageSellPrice;

	ss << LEVEL_2_DELIMINATOR << "shadowCashDelta" << LEVEL_3_DELIMINATOR << risk_.shadowCashDelta;
	ss << LEVEL_2_DELIMINATOR << "deltaafterreset" << LEVEL_3_DELIMINATOR << risk_.deltaAfterReset;
	ss << LEVEL_2_DELIMINATOR << "vegaafterreset" << LEVEL_3_DELIMINATOR << risk_.vegaAfterReset;
	
	ss << LEVEL_2_DELIMINATOR << "dayDeltaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayDeltaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "deltaAtReset" << LEVEL_3_DELIMINATOR << risk_.deltaAtReset;
    if (0 != risk_.deltaAtReset)
    {
        ss << LEVEL_2_DELIMINATOR << "dSRate" << LEVEL_3_DELIMINATOR << risk_.dayDeltaPositionResult/ risk_.deltaAtReset;
    }
    ss << LEVEL_2_DELIMINATOR << "dayBasisPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayBasisPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayGammaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayGammaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayThetaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayThetaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayVegaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayVegaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayResidualPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayResidualPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayPositionResultTheoretical" << LEVEL_3_DELIMINATOR << risk_.dayPositionResultTheoretical;

	ss << LEVEL_2_DELIMINATOR << "daySpreadResult" << LEVEL_3_DELIMINATOR << risk_.daySpreadResult;
	ss << LEVEL_2_DELIMINATOR << "dayPenaltyResult" << LEVEL_3_DELIMINATOR << risk_.dayPenaltyResult;
	ss << LEVEL_2_DELIMINATOR << "dayDeltaTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayDeltaTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayBasisTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayBasisTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayVegaTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayVegaTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayResidualTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayResidualTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayTradeResultTheoretical" << LEVEL_3_DELIMINATOR << risk_.dayTradeResultTheoretical;

	return ss.str();
}

template<typename Out>
void split(const std::string& s, char delim, Out result)
{
	std::stringstream ss;
	ss.str(s);
	std::string item;
	while (std::getline(ss, item, delim))
	{
		*(result++) = item;
	}
}
std::vector<std::string> split(const std::string& s, char delim)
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
	else if (exchangeId_ == "INE")
	{
		return INE;
	}
	else if (exchangeId_ == "GFEX")
	{
		return GFEX;
	}
	else
	{
		return UNKNOWN_EXCHANGE;
	}
}

void initializeLogger(const string& loggerName_, int singleFileSize_, int numOfFile_)
{
	//SharedAppenderPtr pConsoleAppender(new ConsoleAppender());
	std::string loggerFileName = loggerName_ + ".log";
	SharedAppenderPtr pFileAppender(new RollingFileAppender(stringToTString(loggerFileName), singleFileSize_, numOfFile_));
	Layout* pPatternLayout = new PatternLayout(stringToTString("%D{%Y-%m-%d %H:%M:%S.%Q} %-5p - %m[%L]%n"));
	//Layout* pPatternLayout1 = new PatternLayout("%D{%Y-%m-%d %H:%M:%S.%q} %-5p - %m[%l]%n");
	//pConsoleAppender->setLayout(std::auto_ptr<Layout>(pPatternLayout1));
	pFileAppender->setLayout(std::unique_ptr<Layout>(pPatternLayout));
	SharedAppenderPtr pAsyncAppender(new AsyncAppender(pFileAppender, 100000));
	if (Logger::exists(stringToTString(loggerName_))) return;
	auto logger = Logger::getInstance(stringToTString(loggerName_));
	logger.setLogLevel(ALL_LOG_LEVEL);

    if (OMM_INFO_LOG_LEVEL == SET_ALL_LOG_LEVEL)
    {
        logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    }
    else if (OMM_WARN_LOG_LEVEL == SET_ALL_LOG_LEVEL)
    {
        logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    }
    else if (OMM_ERROR_LOG_LEVEL == SET_ALL_LOG_LEVEL)
    {
        logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    }
    else if (OMM_FATAL_LOG_LEVEL == SET_ALL_LOG_LEVEL)
    {
        logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    }
	//logger.addAppender(pConsoleAppender);
	logger.addAppender(pAsyncAppender);
}

tostream& operator<<(log4cplus::tostream& os, Trade const& tradeFeed)
{
	os << "TradeFeed={" << toString(tradeFeed) << "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, Order const& orderFeed)
{
	os << "Order={"
		<< "InstrumentId" << LEVEL_3_DELIMINATOR << orderFeed.instrumentId << LEVEL_1_DELIMINATOR
		<< "InternalId" << LEVEL_3_DELIMINATOR << orderFeed.internalId << LEVEL_1_DELIMINATOR
		<< "userFieldInt" << LEVEL_3_DELIMINATOR << orderFeed.userFieldInt << LEVEL_1_DELIMINATOR
		<< "StrategyID" << LEVEL_3_DELIMINATOR << orderFeed.strategyId << LEVEL_1_DELIMINATOR
		<< "strategyLocalId" << LEVEL_3_DELIMINATOR << orderFeed.strategyLocalId << LEVEL_1_DELIMINATOR
		<< "PortfolioID" << LEVEL_3_DELIMINATOR << orderFeed.portfolioId << LEVEL_1_DELIMINATOR
		<< "orderMotive" << LEVEL_3_DELIMINATOR << orderFeed.orderMotive << LEVEL_1_DELIMINATOR
		<< "LongShort" << LEVEL_3_DELIMINATOR << orderFeed.longShort << LEVEL_1_DELIMINATOR
		<< "OpenClose" << LEVEL_3_DELIMINATOR << orderFeed.openClose << LEVEL_1_DELIMINATOR
		<< "MatchCondition" << LEVEL_3_DELIMINATOR << orderFeed.matchCondition << LEVEL_1_DELIMINATOR
		<< "Quantity" << LEVEL_3_DELIMINATOR << orderFeed.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "OrderPrice" << LEVEL_3_DELIMINATOR << orderFeed.price << LEVEL_1_DELIMINATOR
		<< "BasePrice" << LEVEL_3_DELIMINATOR << orderFeed.basePrice << LEVEL_1_DELIMINATOR
        << "volatility" <<LEVEL_3_DELIMINATOR << orderFeed.volatility << LEVEL_1_DELIMINATOR
        << "basis" <<LEVEL_3_DELIMINATOR << orderFeed.basis << LEVEL_1_DELIMINATOR
		<< "OrderStatus" << LEVEL_3_DELIMINATOR << orderFeed.orderStatus << LEVEL_1_DELIMINATOR
		<< "VolumeTraded" << LEVEL_3_DELIMINATOR << orderFeed.volumeTraded << LEVEL_1_DELIMINATOR
		<< "VolumeTotal" << LEVEL_3_DELIMINATOR << orderFeed.volumeTotal << LEVEL_1_DELIMINATOR
		<< "ErrorMessage" << LEVEL_3_DELIMINATOR << orderFeed.errorMessage << LEVEL_1_DELIMINATOR
        << "Motive" <<LEVEL_3_DELIMINATOR << static_cast<int>(orderFeed.orderMotive) << LEVEL_1_DELIMINATOR
		<< "Level" << LEVEL_3_DELIMINATOR << orderFeed.level << LEVEL_1_DELIMINATOR
		<< "ErrID" << LEVEL_3_DELIMINATOR << orderFeed.errId << LEVEL_1_DELIMINATOR
		<< "TCreateCounterRes" << LEVEL_3_DELIMINATOR << orderFeed.createCounterResponseTime << LEVEL_1_DELIMINATOR
		<< "TCancelCounterRes" << LEVEL_3_DELIMINATOR << orderFeed.cancelCounterResponseTime << LEVEL_1_DELIMINATOR
		<< "TIni" << LEVEL_3_DELIMINATOR << orderFeed.timeInit << LEVEL_1_DELIMINATOR
		<< "TDelIni" << LEVEL_3_DELIMINATOR << orderFeed.timeDelInit << LEVEL_1_DELIMINATOR
		<< "TSndCall" << LEVEL_3_DELIMINATOR << orderFeed.timeSendCall << LEVEL_1_DELIMINATOR
		<< "TSnd" << LEVEL_3_DELIMINATOR << orderFeed.timeSend << LEVEL_1_DELIMINATOR
		<< "TSndMd" << LEVEL_3_DELIMINATOR << orderFeed.timeOfMarketDataAtSend << LEVEL_1_DELIMINATOR
		<< "TFed" << LEVEL_3_DELIMINATOR << orderFeed.timeFeed << LEVEL_1_DELIMINATOR
		<< "TDelCall" << LEVEL_3_DELIMINATOR << orderFeed.timeDeleteCall << LEVEL_1_DELIMINATOR
		<< "TDel" << LEVEL_3_DELIMINATOR << orderFeed.timeDelete << LEVEL_1_DELIMINATOR
		<< "TDelMd" << LEVEL_3_DELIMINATOR << orderFeed.timeOfMarketDataAtDelete << LEVEL_1_DELIMINATOR
		<< "TOMMBaseInsMd" << LEVEL_3_DELIMINATOR << orderFeed.ommBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "TGatewayBaseInsMd" << LEVEL_3_DELIMINATOR << orderFeed.gatewayBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "CretTrigTime" << LEVEL_3_DELIMINATOR << orderFeed.createTriggerTime << LEVEL_1_DELIMINATOR
		<< "CretTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(orderFeed.createTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CretTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(orderFeed.createTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "CaclTrigTime" << LEVEL_3_DELIMINATOR << orderFeed.cancelTriggerTime << LEVEL_1_DELIMINATOR
		<< "CaclTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(orderFeed.cancelTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CaclTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(orderFeed.cancelTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "Comments" << LEVEL_3_DELIMINATOR << orderFeed.comments
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputOrderActionField& inputOrderActionFeed)
{
	os << "FtdcOrderActionErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "OrderActionRef" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderActionRef << LEVEL_1_DELIMINATOR
		<< "OrderRef" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "OrderSysID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.OrderSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "LimitPrice" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.LimitPrice << LEVEL_1_DELIMINATOR
		<< "VolumeChange" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.VolumeChange << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputOrderActionFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputQuoteActionField& inputQuoteActionFeed)
{
	os << "FtdcQuoteActionErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "QuoteActionRef" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteActionRef << LEVEL_1_DELIMINATOR
		<< "QuoteRef" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "QuoteSysID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.QuoteSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputQuoteActionFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcOrderActionField& orderActionFeed)
{
	os << "FtdcOrderActionErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << orderActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << orderActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "OrderActionRef" << LEVEL_3_DELIMINATOR << orderActionFeed.OrderActionRef << LEVEL_1_DELIMINATOR
		<< "OrderRef" << LEVEL_3_DELIMINATOR << orderActionFeed.OrderRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << orderActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << orderActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << orderActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << orderActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "OrderSysID" << LEVEL_3_DELIMINATOR << orderActionFeed.OrderSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << orderActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "LimitPrice" << LEVEL_3_DELIMINATOR << orderActionFeed.LimitPrice << LEVEL_1_DELIMINATOR
		<< "VolumeChange" << LEVEL_3_DELIMINATOR << orderActionFeed.VolumeChange << LEVEL_1_DELIMINATOR
		<< "ActionDate" << LEVEL_3_DELIMINATOR << orderActionFeed.ActionDate << LEVEL_1_DELIMINATOR
		<< "ActionTime" << LEVEL_3_DELIMINATOR << orderActionFeed.ActionTime << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << orderActionFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "InstallID" << LEVEL_3_DELIMINATOR << orderActionFeed.InstallID << LEVEL_1_DELIMINATOR
		<< "OrderLocalID" << LEVEL_3_DELIMINATOR << orderActionFeed.OrderLocalID << LEVEL_1_DELIMINATOR
		<< "ActionLocalID" << LEVEL_3_DELIMINATOR << orderActionFeed.ActionLocalID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << orderActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << orderActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << orderActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << orderActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(orderActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << orderActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "BranchID" << LEVEL_3_DELIMINATOR << orderActionFeed.BranchID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << orderActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << orderActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << orderActionFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcQuoteActionField& quoteActionFeed)
{
	os << "FtdcQuoteActionErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << quoteActionFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << quoteActionFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "QuoteActionRef" << LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteActionRef << LEVEL_1_DELIMINATOR
		<< "QuoteRef" << LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteRef << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << quoteActionFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << quoteActionFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << quoteActionFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << quoteActionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "QuoteSysID" << LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteSysID << LEVEL_1_DELIMINATOR
		<< "ActionFlag" << LEVEL_3_DELIMINATOR << quoteActionFeed.ActionFlag << LEVEL_1_DELIMINATOR
		<< "ActionDate" << LEVEL_3_DELIMINATOR << quoteActionFeed.ActionDate << LEVEL_1_DELIMINATOR
		<< "ActionTime" << LEVEL_3_DELIMINATOR << quoteActionFeed.ActionTime << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << quoteActionFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "InstallID" << LEVEL_3_DELIMINATOR << quoteActionFeed.InstallID << LEVEL_1_DELIMINATOR
		<< "QuoteLocalID" << LEVEL_3_DELIMINATOR << quoteActionFeed.QuoteLocalID << LEVEL_1_DELIMINATOR
		<< "ActionLocalID" << LEVEL_3_DELIMINATOR << quoteActionFeed.ActionLocalID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << quoteActionFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << quoteActionFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << quoteActionFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << quoteActionFeed.UserID << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(quoteActionFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << quoteActionFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "BranchID" << LEVEL_3_DELIMINATOR << quoteActionFeed.BranchID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << quoteActionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << quoteActionFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << quoteActionFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputOrderField& inputOrderFeed)
{
	os << "FtdcOrderErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputOrderFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputOrderFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputOrderFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "OrderRef" << LEVEL_3_DELIMINATOR << inputOrderFeed.OrderRef << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputOrderFeed.UserID << LEVEL_1_DELIMINATOR
		<< "OrderPriceType" << LEVEL_3_DELIMINATOR << inputOrderFeed.OrderPriceType << LEVEL_1_DELIMINATOR
		<< "Direction" << LEVEL_3_DELIMINATOR << inputOrderFeed.Direction << LEVEL_1_DELIMINATOR
		<< "CombOffsetFlag" << LEVEL_3_DELIMINATOR << inputOrderFeed.CombOffsetFlag << LEVEL_1_DELIMINATOR
		<< "CombHedgeFlag" << LEVEL_3_DELIMINATOR << inputOrderFeed.CombHedgeFlag << LEVEL_1_DELIMINATOR
		<< "LimitPrice" << LEVEL_3_DELIMINATOR << inputOrderFeed.LimitPrice << LEVEL_1_DELIMINATOR
		<< "VolumeTotalOriginal" << LEVEL_3_DELIMINATOR << inputOrderFeed.VolumeTotalOriginal << LEVEL_1_DELIMINATOR
		<< "TimeCondition" << LEVEL_3_DELIMINATOR << inputOrderFeed.TimeCondition << LEVEL_1_DELIMINATOR
		<< "GTDDate" << LEVEL_3_DELIMINATOR << inputOrderFeed.GTDDate << LEVEL_1_DELIMINATOR
		<< "VolumeCondition" << LEVEL_3_DELIMINATOR << inputOrderFeed.VolumeCondition << LEVEL_1_DELIMINATOR
		<< "MinVolume" << LEVEL_3_DELIMINATOR << inputOrderFeed.MinVolume << LEVEL_1_DELIMINATOR
		<< "ContingentCondition" << LEVEL_3_DELIMINATOR << inputOrderFeed.ContingentCondition << LEVEL_1_DELIMINATOR
		<< "StopPrice" << LEVEL_3_DELIMINATOR << inputOrderFeed.StopPrice << LEVEL_1_DELIMINATOR
		<< "ForceCloseReason" << LEVEL_3_DELIMINATOR << inputOrderFeed.ForceCloseReason << LEVEL_1_DELIMINATOR
		<< "IsAutoSuspend" << LEVEL_3_DELIMINATOR << inputOrderFeed.IsAutoSuspend << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << inputOrderFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputOrderFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "UserForceClose" << LEVEL_3_DELIMINATOR << inputOrderFeed.UserForceClose << LEVEL_1_DELIMINATOR
		<< "IsSwapOrder" << LEVEL_3_DELIMINATOR << inputOrderFeed.IsSwapOrder << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputOrderFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputOrderFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "AccountID" << LEVEL_3_DELIMINATOR << inputOrderFeed.AccountID << LEVEL_1_DELIMINATOR
		<< "CurrencyID" << LEVEL_3_DELIMINATOR << inputOrderFeed.CurrencyID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputOrderFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputOrderFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputOrderFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcInputQuoteField& inputQuoteFeed)
{
	os << "FtdcQuoteErrorFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "QuoteRef" << LEVEL_3_DELIMINATOR << inputQuoteFeed.QuoteRef << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.UserID << LEVEL_1_DELIMINATOR
		<< "AskPrice" << LEVEL_3_DELIMINATOR << inputQuoteFeed.AskPrice << LEVEL_1_DELIMINATOR
		<< "BidPrice" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BidPrice << LEVEL_1_DELIMINATOR
		<< "AskVolume" << LEVEL_3_DELIMINATOR << inputQuoteFeed.AskVolume << LEVEL_1_DELIMINATOR
		<< "BidVolume" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BidVolume << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "AskOffsetFlag" << LEVEL_3_DELIMINATOR << inputQuoteFeed.AskOffsetFlag << LEVEL_1_DELIMINATOR
		<< "BidOffsetFlag" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BidOffsetFlag << LEVEL_1_DELIMINATOR
		<< "AskHedgeFlag" << LEVEL_3_DELIMINATOR << inputQuoteFeed.AskHedgeFlag << LEVEL_1_DELIMINATOR
		<< "BidHedgeFlag" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BidHedgeFlag << LEVEL_1_DELIMINATOR
		<< "AskOrderRef" << LEVEL_3_DELIMINATOR << inputQuoteFeed.AskOrderRef << LEVEL_1_DELIMINATOR
		<< "BidOrderRef" << LEVEL_3_DELIMINATOR << inputQuoteFeed.BidOrderRef << LEVEL_1_DELIMINATOR
		<< "ForQuoteSysID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.ForQuoteSysID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << inputQuoteFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << inputQuoteFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << inputQuoteFeed.MacAddress
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcOrderField& orderFeed)
{
	os << "FtdcOrderFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << orderFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << orderFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << orderFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << orderFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "InsertDate" << LEVEL_3_DELIMINATOR << orderFeed.InsertDate << LEVEL_1_DELIMINATOR
		<< "InsertTime" << LEVEL_3_DELIMINATOR << orderFeed.InsertTime << LEVEL_1_DELIMINATOR
		<< "OrderSysID" << LEVEL_3_DELIMINATOR << orderFeed.OrderSysID << LEVEL_1_DELIMINATOR
		<< "OrderRef" << LEVEL_3_DELIMINATOR << orderFeed.OrderRef << LEVEL_1_DELIMINATOR
		<< "OrderLocalID" << LEVEL_3_DELIMINATOR << orderFeed.OrderLocalID << LEVEL_1_DELIMINATOR
		<< "OrderStatus" << LEVEL_3_DELIMINATOR << orderFeed.OrderStatus << LEVEL_1_DELIMINATOR
		<< "OrderSubmitStatus" << LEVEL_3_DELIMINATOR << orderFeed.OrderSubmitStatus << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(orderFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << orderFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "OrderPriceType" << LEVEL_3_DELIMINATOR << orderFeed.OrderPriceType << LEVEL_1_DELIMINATOR
		<< "Direction" << LEVEL_3_DELIMINATOR << orderFeed.Direction << LEVEL_1_DELIMINATOR
		<< "LimitPrice" << LEVEL_3_DELIMINATOR << orderFeed.LimitPrice << LEVEL_1_DELIMINATOR
		<< "VolumeTotalOriginal" << LEVEL_3_DELIMINATOR << orderFeed.VolumeTotalOriginal << LEVEL_1_DELIMINATOR
		<< "VolumeTraded" << LEVEL_3_DELIMINATOR << orderFeed.VolumeTraded << LEVEL_1_DELIMINATOR
		<< "VolumeTotal" << LEVEL_3_DELIMINATOR << orderFeed.VolumeTotal << LEVEL_1_DELIMINATOR
		<< "TimeCondition" << LEVEL_3_DELIMINATOR << orderFeed.TimeCondition << LEVEL_1_DELIMINATOR
		<< "GTDDate" << LEVEL_3_DELIMINATOR << orderFeed.GTDDate << LEVEL_1_DELIMINATOR
		<< "VolumeCondition" << LEVEL_3_DELIMINATOR << orderFeed.VolumeCondition << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << orderFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << orderFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << orderFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "ExchangeInstID" << LEVEL_3_DELIMINATOR << orderFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << orderFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "TradingDay" << LEVEL_3_DELIMINATOR << orderFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "SettlementID" << LEVEL_3_DELIMINATOR << orderFeed.SettlementID << LEVEL_1_DELIMINATOR
		<< "OrderSource" << LEVEL_3_DELIMINATOR << orderFeed.OrderSource << LEVEL_1_DELIMINATOR
		<< "OrderType" << LEVEL_3_DELIMINATOR << orderFeed.OrderType << LEVEL_1_DELIMINATOR
		<< "RelativeOrderSysID" << LEVEL_3_DELIMINATOR << orderFeed.RelativeOrderSysID << LEVEL_1_DELIMINATOR
		<< "ActiveTime" << LEVEL_3_DELIMINATOR << orderFeed.ActiveTime << LEVEL_1_DELIMINATOR
		<< "CancelTime" << LEVEL_3_DELIMINATOR << orderFeed.CancelTime << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, const CThostFtdcQuoteField& quoteFeed)
{
	os << "FtdcQuoteFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << quoteFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << quoteFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << quoteFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "QuoteRef" << LEVEL_3_DELIMINATOR << quoteFeed.QuoteRef << LEVEL_1_DELIMINATOR
		<< "AskOrderRef" << LEVEL_3_DELIMINATOR << quoteFeed.AskOrderRef << LEVEL_1_DELIMINATOR
		<< "BidOrderRef" << LEVEL_3_DELIMINATOR << quoteFeed.BidOrderRef << LEVEL_1_DELIMINATOR
		<< "QuoteStatus" << LEVEL_3_DELIMINATOR << quoteFeed.QuoteStatus << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << quoteFeed.UserID << LEVEL_1_DELIMINATOR
		<< "AskPrice" << LEVEL_3_DELIMINATOR << quoteFeed.AskPrice << LEVEL_1_DELIMINATOR
		<< "BidPrice" << LEVEL_3_DELIMINATOR << quoteFeed.BidPrice << LEVEL_1_DELIMINATOR
		<< "AskVolume" << LEVEL_3_DELIMINATOR << quoteFeed.AskVolume << LEVEL_1_DELIMINATOR
		<< "BidVolume" << LEVEL_3_DELIMINATOR << quoteFeed.BidVolume << LEVEL_1_DELIMINATOR
		<< "RequestID" << LEVEL_3_DELIMINATOR << quoteFeed.RequestID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << quoteFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "AskOffsetFlag" << LEVEL_3_DELIMINATOR << quoteFeed.AskOffsetFlag << LEVEL_1_DELIMINATOR
		<< "BidOffsetFlag" << LEVEL_3_DELIMINATOR << quoteFeed.BidOffsetFlag << LEVEL_1_DELIMINATOR
		<< "AskHedgeFlag" << LEVEL_3_DELIMINATOR << quoteFeed.AskHedgeFlag << LEVEL_1_DELIMINATOR
		<< "BidHedgeFlag" << LEVEL_3_DELIMINATOR << quoteFeed.BidHedgeFlag << LEVEL_1_DELIMINATOR
		<< "QuoteLocalID" << LEVEL_3_DELIMINATOR << quoteFeed.QuoteLocalID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << quoteFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << quoteFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << quoteFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "ExchangeInstID" << LEVEL_3_DELIMINATOR << quoteFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << quoteFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "InstallID" << LEVEL_3_DELIMINATOR << quoteFeed.InstallID << LEVEL_1_DELIMINATOR
		<< "NotifySequence" << LEVEL_3_DELIMINATOR << quoteFeed.NotifySequence << LEVEL_1_DELIMINATOR
		<< "OrderSubmitStatus" << LEVEL_3_DELIMINATOR << quoteFeed.OrderSubmitStatus << LEVEL_1_DELIMINATOR
		<< "TradingDay" << LEVEL_3_DELIMINATOR << quoteFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "SettlementID" << LEVEL_3_DELIMINATOR << quoteFeed.SettlementID << LEVEL_1_DELIMINATOR
		<< "QuoteSysID" << LEVEL_3_DELIMINATOR << quoteFeed.QuoteSysID << LEVEL_1_DELIMINATOR
		<< "AskOrderSysID" << LEVEL_3_DELIMINATOR << quoteFeed.AskOrderSysID << LEVEL_1_DELIMINATOR
		<< "BidOrderSysID" << LEVEL_3_DELIMINATOR << quoteFeed.BidOrderSysID << LEVEL_1_DELIMINATOR
		<< "InsertDate" << LEVEL_3_DELIMINATOR << quoteFeed.InsertDate << LEVEL_1_DELIMINATOR
		<< "InsertTime" << LEVEL_3_DELIMINATOR << quoteFeed.InsertTime << LEVEL_1_DELIMINATOR
		<< "CancelTime" << LEVEL_3_DELIMINATOR << quoteFeed.CancelTime << LEVEL_1_DELIMINATOR
		<< "FrontID" << LEVEL_3_DELIMINATOR << quoteFeed.FrontID << LEVEL_1_DELIMINATOR
		<< "SessionID" << LEVEL_3_DELIMINATOR << quoteFeed.SessionID << LEVEL_1_DELIMINATOR
		<< "UserProductInfo" << LEVEL_3_DELIMINATOR << quoteFeed.UserProductInfo << LEVEL_1_DELIMINATOR
		<< "StatusMsg" << LEVEL_3_DELIMINATOR << gb2312ToUtf8(quoteFeed.StatusMsg) << LEVEL_1_DELIMINATOR
		<< "ForQuoteSysID" << LEVEL_3_DELIMINATOR << quoteFeed.ForQuoteSysID << LEVEL_1_DELIMINATOR
		<< "BranchID" << LEVEL_3_DELIMINATOR << quoteFeed.BranchID << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << quoteFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "AccountID" << LEVEL_3_DELIMINATOR << quoteFeed.AccountID << LEVEL_1_DELIMINATOR
		<< "CurrencyID" << LEVEL_3_DELIMINATOR << quoteFeed.CurrencyID << LEVEL_1_DELIMINATOR
		<< "IPAddress" << LEVEL_3_DELIMINATOR << quoteFeed.IPAddress << LEVEL_1_DELIMINATOR
		<< "MacAddress" << LEVEL_3_DELIMINATOR << quoteFeed.MacAddress << LEVEL_1_DELIMINATOR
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

tostream& operator<<(tostream& os, const CThostFtdcTradeField& tradeFeed)
{
	os << "FtdcTradeFeed={"
		<< "BrokerID" << LEVEL_3_DELIMINATOR << tradeFeed.BrokerID << LEVEL_1_DELIMINATOR
		<< "InvestorID" << LEVEL_3_DELIMINATOR << tradeFeed.InvestorID << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << tradeFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "OrderRef" << LEVEL_3_DELIMINATOR << tradeFeed.OrderRef << LEVEL_1_DELIMINATOR
		<< "UserID" << LEVEL_3_DELIMINATOR << tradeFeed.UserID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << tradeFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "TradeID" << LEVEL_3_DELIMINATOR << tradeFeed.TradeID << LEVEL_1_DELIMINATOR
		<< "Direction" << LEVEL_3_DELIMINATOR << tradeFeed.Direction << LEVEL_1_DELIMINATOR
		<< "OrderSysID" << LEVEL_3_DELIMINATOR << tradeFeed.OrderSysID << LEVEL_1_DELIMINATOR
		<< "ParticipantID" << LEVEL_3_DELIMINATOR << tradeFeed.ParticipantID << LEVEL_1_DELIMINATOR
		<< "ClientID" << LEVEL_3_DELIMINATOR << tradeFeed.ClientID << LEVEL_1_DELIMINATOR
		<< "TradingRole" << LEVEL_3_DELIMINATOR << tradeFeed.TradingRole << LEVEL_1_DELIMINATOR
		<< "ExchangeInstID" << LEVEL_3_DELIMINATOR << tradeFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
		<< "OffsetFlag" << LEVEL_3_DELIMINATOR << tradeFeed.OffsetFlag << LEVEL_1_DELIMINATOR
		<< "HedgeFlag" << LEVEL_3_DELIMINATOR << tradeFeed.HedgeFlag << LEVEL_1_DELIMINATOR
		<< "Price" << LEVEL_3_DELIMINATOR << tradeFeed.Price << LEVEL_1_DELIMINATOR
		<< "Volume" << LEVEL_3_DELIMINATOR << tradeFeed.Volume << LEVEL_1_DELIMINATOR
		<< "TradeDate" << LEVEL_3_DELIMINATOR << tradeFeed.TradeDate << LEVEL_1_DELIMINATOR
		<< "TradeTime" << LEVEL_3_DELIMINATOR << tradeFeed.TradeTime << LEVEL_1_DELIMINATOR
		<< "TradeType" << LEVEL_3_DELIMINATOR << tradeFeed.TradeType << LEVEL_1_DELIMINATOR
		<< "PriceSource" << LEVEL_3_DELIMINATOR << tradeFeed.PriceSource << LEVEL_1_DELIMINATOR
		<< "TraderID" << LEVEL_3_DELIMINATOR << tradeFeed.TraderID << LEVEL_1_DELIMINATOR
		<< "OrderLocalID" << LEVEL_3_DELIMINATOR << tradeFeed.OrderLocalID << LEVEL_1_DELIMINATOR
		<< "ClearingPartID" << LEVEL_3_DELIMINATOR << tradeFeed.ClearingPartID << LEVEL_1_DELIMINATOR
		<< "BusinessUnit" << LEVEL_3_DELIMINATOR << tradeFeed.BusinessUnit << LEVEL_1_DELIMINATOR
		<< "SequenceNo" << LEVEL_3_DELIMINATOR << tradeFeed.SequenceNo << LEVEL_1_DELIMINATOR
		<< "TradingDay" << LEVEL_3_DELIMINATOR << tradeFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "SettlementID" << LEVEL_3_DELIMINATOR << tradeFeed.SettlementID << LEVEL_1_DELIMINATOR
		<< "BrokerOrderSeq" << LEVEL_3_DELIMINATOR << tradeFeed.BrokerOrderSeq << LEVEL_1_DELIMINATOR
		<< "TradeSource" << LEVEL_3_DELIMINATOR << tradeFeed.TradeSource
		<< "}";
	return os;
}

tostream& operator<<(tostream& os, const CThostFtdcDepthMarketDataField& mdFeed)
{
	os << "FtdcMarketData={"
		<< "BidPrice1" << LEVEL_3_DELIMINATOR << mdFeed.BidPrice1 << LEVEL_1_DELIMINATOR
		<< "AskPrice1" << LEVEL_3_DELIMINATOR << mdFeed.AskPrice1 << LEVEL_1_DELIMINATOR
		<< "BidVolume1" << LEVEL_3_DELIMINATOR << mdFeed.BidVolume1 << LEVEL_1_DELIMINATOR
		<< "AskVolume1" << LEVEL_3_DELIMINATOR << mdFeed.AskVolume1 << LEVEL_1_DELIMINATOR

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

		<< "TradingDay" << LEVEL_3_DELIMINATOR << mdFeed.TradingDay << LEVEL_1_DELIMINATOR
		<< "InstrumentID" << LEVEL_3_DELIMINATOR << mdFeed.InstrumentID << LEVEL_1_DELIMINATOR
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << mdFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "ExchangeInstID" << LEVEL_3_DELIMINATOR << mdFeed.ExchangeInstID << LEVEL_1_DELIMINATOR
		<< "LastPrice" << LEVEL_3_DELIMINATOR << mdFeed.LastPrice << LEVEL_1_DELIMINATOR
		<< "Volume" << LEVEL_3_DELIMINATOR << mdFeed.Volume << LEVEL_1_DELIMINATOR
		<< "PreSettlementPrice" << LEVEL_3_DELIMINATOR << mdFeed.PreSettlementPrice << LEVEL_1_DELIMINATOR
		<< "PreClosePrice" << LEVEL_3_DELIMINATOR << mdFeed.PreClosePrice << LEVEL_1_DELIMINATOR
		<< "PreOpenInterest" << LEVEL_3_DELIMINATOR << mdFeed.PreOpenInterest << LEVEL_1_DELIMINATOR
		<< "OpenPrice" << LEVEL_3_DELIMINATOR << mdFeed.OpenPrice << LEVEL_1_DELIMINATOR
		<< "HighestPrice" << LEVEL_3_DELIMINATOR << mdFeed.HighestPrice << LEVEL_1_DELIMINATOR
		<< "LowestPrice" << LEVEL_3_DELIMINATOR << mdFeed.LowestPrice << LEVEL_1_DELIMINATOR
		<< "Turnover" << LEVEL_3_DELIMINATOR << mdFeed.Turnover << LEVEL_1_DELIMINATOR
		<< "OpenInterest" << LEVEL_3_DELIMINATOR << mdFeed.OpenInterest << LEVEL_1_DELIMINATOR
		<< "ClosePrice" << LEVEL_3_DELIMINATOR << mdFeed.ClosePrice << LEVEL_1_DELIMINATOR
		<< "SettlementPrice" << LEVEL_3_DELIMINATOR << mdFeed.SettlementPrice << LEVEL_1_DELIMINATOR
		<< "UpperLimitPrice" << LEVEL_3_DELIMINATOR << mdFeed.UpperLimitPrice << LEVEL_1_DELIMINATOR
		<< "LowerLimitPrice" << LEVEL_3_DELIMINATOR << mdFeed.LowerLimitPrice << LEVEL_1_DELIMINATOR
		<< "PreDelta" << LEVEL_3_DELIMINATOR << mdFeed.PreDelta << LEVEL_1_DELIMINATOR
		<< "CurrDelta" << LEVEL_3_DELIMINATOR << mdFeed.CurrDelta << LEVEL_1_DELIMINATOR
		<< "UpdateTime" << LEVEL_3_DELIMINATOR << mdFeed.UpdateTime << LEVEL_1_DELIMINATOR
		<< "UpdateMillisec" << LEVEL_3_DELIMINATOR << mdFeed.UpdateMillisec << LEVEL_1_DELIMINATOR
		<< "ActionDay" << LEVEL_3_DELIMINATOR << mdFeed.ActionDay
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
#ifdef _USE_CTP
		<< "ExchangeID" << LEVEL_3_DELIMINATOR << investorPositionFeed.ExchangeID << LEVEL_1_DELIMINATOR
		<< "YdStrikeFrozen" << LEVEL_3_DELIMINATOR << investorPositionFeed.YdStrikeFrozen << LEVEL_1_DELIMINATOR
		<< "InvestUnitID" << LEVEL_3_DELIMINATOR << investorPositionFeed.InvestUnitID << LEVEL_1_DELIMINATOR
		<< "PositionCostOffset" << LEVEL_3_DELIMINATOR << investorPositionFeed.PositionCostOffset << LEVEL_1_DELIMINATOR
#endif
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
		switch (valueType)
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
	for (int i = 0; i < length_; ++i)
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
	for (int i = 0; i < Size; ++i)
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

std::string gb2312ToUtf8(const char* charGb2312)
{
	if (!charGb2312) return "";
	std::string strGb2312 = charGb2312;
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

tostream& operator<<(log4cplus::tostream& os, InfluxdbOrder const& orderFeed)
{
	os << "Order={"
		<< "InstrumentId" << LEVEL_3_DELIMINATOR << orderFeed.instrumentId << LEVEL_1_DELIMINATOR
		<< "InternalId" << LEVEL_3_DELIMINATOR << orderFeed.internalId << LEVEL_1_DELIMINATOR
		<< "userFieldInt" << LEVEL_3_DELIMINATOR << orderFeed.userFieldInt << LEVEL_1_DELIMINATOR
		<< "strategyLocalId" << LEVEL_3_DELIMINATOR << orderFeed.strategyLocalId << LEVEL_1_DELIMINATOR
		<< "ErrID" << LEVEL_3_DELIMINATOR << orderFeed.errId << LEVEL_1_DELIMINATOR
		<< "StrategyID" << LEVEL_3_DELIMINATOR << orderFeed.strategyId << LEVEL_1_DELIMINATOR
		<< "PortfolioID" << LEVEL_3_DELIMINATOR << orderFeed.portfolioId << LEVEL_1_DELIMINATOR
		<< "orderMotive" << LEVEL_3_DELIMINATOR << orderFeed.orderMotive << LEVEL_1_DELIMINATOR
		<< "LongShort" << LEVEL_3_DELIMINATOR << orderFeed.longShort << LEVEL_1_DELIMINATOR
		<< "OpenClose" << LEVEL_3_DELIMINATOR << orderFeed.openClose << LEVEL_1_DELIMINATOR
		<< "MatchCondition" << LEVEL_3_DELIMINATOR << orderFeed.matchCondition << LEVEL_1_DELIMINATOR
		<< "Quantity" << LEVEL_3_DELIMINATOR << orderFeed.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "OrderPrice" << LEVEL_3_DELIMINATOR << orderFeed.price << LEVEL_1_DELIMINATOR
		<< "BasePrice" << LEVEL_3_DELIMINATOR << orderFeed.basePrice << LEVEL_1_DELIMINATOR
		<< "OrderStatus" << LEVEL_3_DELIMINATOR << orderFeed.orderStatus << LEVEL_1_DELIMINATOR
		<< "VolumeTraded" << LEVEL_3_DELIMINATOR << orderFeed.volumeTraded << LEVEL_1_DELIMINATOR
		<< "VolumeTotal" << LEVEL_3_DELIMINATOR << orderFeed.volumeTotal << LEVEL_1_DELIMINATOR
		<< "ErrorMessage" << LEVEL_3_DELIMINATOR << orderFeed.errorMessage << LEVEL_1_DELIMINATOR
		<< "Level" << LEVEL_3_DELIMINATOR << orderFeed.level << LEVEL_1_DELIMINATOR
		<< "TIni" << LEVEL_3_DELIMINATOR << orderFeed.timeInit << LEVEL_1_DELIMINATOR
		<< "TDelIni" << LEVEL_3_DELIMINATOR << orderFeed.timeDelInit << LEVEL_1_DELIMINATOR
		<< "TSndCall" << LEVEL_3_DELIMINATOR << orderFeed.timeSendCall << LEVEL_1_DELIMINATOR
		<< "TSnd" << LEVEL_3_DELIMINATOR << orderFeed.timeSend << LEVEL_1_DELIMINATOR
		<< "TSndMd" << LEVEL_3_DELIMINATOR << orderFeed.timeOfMarketDataAtSend << LEVEL_1_DELIMINATOR
		<< "TFed" << LEVEL_3_DELIMINATOR << orderFeed.timeFeed << LEVEL_1_DELIMINATOR
		<< "TDelCall" << LEVEL_3_DELIMINATOR << orderFeed.timeDeleteCall << LEVEL_1_DELIMINATOR
		<< "TDel" << LEVEL_3_DELIMINATOR << orderFeed.timeDelete << LEVEL_1_DELIMINATOR
		<< "TDelMd" << LEVEL_3_DELIMINATOR << orderFeed.timeOfMarketDataAtDelete << LEVEL_1_DELIMINATOR
		<< "TOMMBaseInsMd" << LEVEL_3_DELIMINATOR << orderFeed.ommBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "TGatewayBaseInsMd" << LEVEL_3_DELIMINATOR << orderFeed.gatewayBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "CretTrigTime" << LEVEL_3_DELIMINATOR << orderFeed.createTriggerTime << LEVEL_1_DELIMINATOR
		<< "CretTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(orderFeed.createTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CretTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(orderFeed.createTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "CaclTrigTime" << LEVEL_3_DELIMINATOR << orderFeed.cancelTriggerTime << LEVEL_1_DELIMINATOR
		<< "CaclTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(orderFeed.cancelTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CaclTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(orderFeed.cancelTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "Comments" << LEVEL_3_DELIMINATOR << orderFeed.comments
		<< "}";
	return os;
}
tostream& operator<<(log4cplus::tostream& os, InfluxdbOrderFeed const& orderFeed)
{
	os << "Order={"
		<< "InternalId" << LEVEL_3_DELIMINATOR << orderFeed.internalId << LEVEL_1_DELIMINATOR
		<< "ErrID" << LEVEL_3_DELIMINATOR << orderFeed.errId << LEVEL_1_DELIMINATOR
		<< "LongShort" << LEVEL_3_DELIMINATOR << orderFeed.longShort << LEVEL_1_DELIMINATOR
		<< "OrderStatus" << LEVEL_3_DELIMINATOR << orderFeed.orderStatus << LEVEL_1_DELIMINATOR
		<< "VolumeTraded" << LEVEL_3_DELIMINATOR << orderFeed.volumeTraded << LEVEL_1_DELIMINATOR
		<< "VolumeTotal" << LEVEL_3_DELIMINATOR << orderFeed.volumeTotal << LEVEL_1_DELIMINATOR
		<< "ErrorMessage" << LEVEL_3_DELIMINATOR << orderFeed.errorMessage << LEVEL_1_DELIMINATOR
		<< "}";
	return os;
}

tostream& operator<<(log4cplus::tostream& os, Quote const& quoteFeed)
{
	os << "Quote={"
		<< "instrumentId" << LEVEL_3_DELIMINATOR << quoteFeed.instrumentId << LEVEL_1_DELIMINATOR
		<< "internalId" << LEVEL_3_DELIMINATOR << quoteFeed.internalId << LEVEL_1_DELIMINATOR
		<< "strategyLocalId" << LEVEL_3_DELIMINATOR << quoteFeed.strategyLocalId << LEVEL_1_DELIMINATOR
		<< "prevInternalId" << LEVEL_3_DELIMINATOR << quoteFeed.prevInternalId << LEVEL_1_DELIMINATOR
		<< "quoteRequestId" << LEVEL_3_DELIMINATOR << quoteFeed.quoteRequestId << LEVEL_1_DELIMINATOR
		<< "bidOpenClose" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.openClose << LEVEL_1_DELIMINATOR
		<< "askOpenClose" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.openClose << LEVEL_1_DELIMINATOR
		<< "bidVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "askVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "bidVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "askVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "bidVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "askVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "bidOrderPrice" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.price << LEVEL_1_DELIMINATOR
		<< "askOrderPrice" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.price << LEVEL_1_DELIMINATOR
		<< "baseBidPrice" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.basePrice << LEVEL_1_DELIMINATOR
		<< "baseAskPrice" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.basePrice << LEVEL_1_DELIMINATOR
		<< "quoteStatus" << LEVEL_3_DELIMINATOR << quoteFeed.quoteStatus << LEVEL_1_DELIMINATOR
		<< "bidOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "askOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "strategyID" << LEVEL_3_DELIMINATOR << quoteFeed.strategyId << LEVEL_1_DELIMINATOR
		<< "portfolioID" << LEVEL_3_DELIMINATOR << quoteFeed.portfolioId << LEVEL_1_DELIMINATOR
		<< "orderMotive" << LEVEL_3_DELIMINATOR << quoteFeed.orderMotive << LEVEL_1_DELIMINATOR
		<< "errorMessage" << LEVEL_3_DELIMINATOR << quoteFeed.errorMessage << LEVEL_1_DELIMINATOR
		<< "errorId" << LEVEL_3_DELIMINATOR << quoteFeed.errId << LEVEL_1_DELIMINATOR
		<< "level" << LEVEL_3_DELIMINATOR << quoteFeed.level << LEVEL_1_DELIMINATOR
		<< "TCreateCounterRes" << LEVEL_3_DELIMINATOR << quoteFeed.createCounterResponseTime << LEVEL_1_DELIMINATOR
		<< "TCancelCounterRes" << LEVEL_3_DELIMINATOR << quoteFeed.cancelCounterResponseTime << LEVEL_1_DELIMINATOR
		<< "TIni" << LEVEL_3_DELIMINATOR << quoteFeed.timeInit << LEVEL_1_DELIMINATOR
		<< "TDelIni" << LEVEL_3_DELIMINATOR << quoteFeed.timeDelInit << LEVEL_1_DELIMINATOR
		<< "TSndCall" << LEVEL_3_DELIMINATOR << quoteFeed.timeSendCall << LEVEL_1_DELIMINATOR
		<< "TSnd" << LEVEL_3_DELIMINATOR << quoteFeed.timeSend << LEVEL_1_DELIMINATOR
		<< "TSndMd" << LEVEL_3_DELIMINATOR << quoteFeed.timeOfMarketDataAtSend << LEVEL_1_DELIMINATOR
		<< "TFed" << LEVEL_3_DELIMINATOR << quoteFeed.timeFeed << LEVEL_1_DELIMINATOR
		<< "TDelCall" << LEVEL_3_DELIMINATOR << quoteFeed.timeDeleteCall << LEVEL_1_DELIMINATOR
		<< "TDel" << LEVEL_3_DELIMINATOR << quoteFeed.timeDelete << LEVEL_1_DELIMINATOR
		<< "TDelMd" << LEVEL_3_DELIMINATOR << quoteFeed.timeOfMarketDataAtDelete << LEVEL_1_DELIMINATOR
		<< "TOMMBaseInsMd" << LEVEL_3_DELIMINATOR << quoteFeed.ommBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "TGatewayBaseInsMd" << LEVEL_3_DELIMINATOR << quoteFeed.gatewayBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "CretTrigTime" << LEVEL_3_DELIMINATOR << quoteFeed.createTriggerTime << LEVEL_1_DELIMINATOR
		<< "CretTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(quoteFeed.createTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CretTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(quoteFeed.createTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "CaclTrigTime" << LEVEL_3_DELIMINATOR << quoteFeed.cancelTriggerTime << LEVEL_1_DELIMINATOR
		<< "CaclTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(quoteFeed.cancelTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CaclTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(quoteFeed.cancelTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "comments" << LEVEL_3_DELIMINATOR << quoteFeed.comments << LEVEL_1_DELIMINATOR
		<< "userFieldInt" << LEVEL_3_DELIMINATOR << quoteFeed.userFieldInt
		<< "}";
	return os;
}
tostream& operator<<(log4cplus::tostream& os, InfluxdbQuote const& quoteFeed)
{
	os << "Quote={"
		<< "instrumentId" << LEVEL_3_DELIMINATOR << quoteFeed.instrumentId << LEVEL_1_DELIMINATOR
		<< "internalId" << LEVEL_3_DELIMINATOR << quoteFeed.internalId << LEVEL_1_DELIMINATOR
		<< "strategyLocalId" << LEVEL_3_DELIMINATOR << quoteFeed.strategyLocalId << LEVEL_1_DELIMINATOR
		<< "prevInternalId" << LEVEL_3_DELIMINATOR << quoteFeed.prevInternalId << LEVEL_1_DELIMINATOR
		<< "quoteRequestId" << LEVEL_3_DELIMINATOR << quoteFeed.quoteRequestId << LEVEL_1_DELIMINATOR
		<< "bidOpenClose" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.openClose << LEVEL_1_DELIMINATOR
		<< "askOpenClose" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.openClose << LEVEL_1_DELIMINATOR
		<< "bidVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "askVolumeOriginalTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeOriginalTotal << LEVEL_1_DELIMINATOR
		<< "bidVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "askVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "bidVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "askVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "bidOrderPrice" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.price << LEVEL_1_DELIMINATOR
		<< "askOrderPrice" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.price << LEVEL_1_DELIMINATOR
		<< "baseBidPrice" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.basePrice << LEVEL_1_DELIMINATOR
		<< "baseAskPrice" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.basePrice << LEVEL_1_DELIMINATOR
		<< "quoteStatus" << LEVEL_3_DELIMINATOR << quoteFeed.quoteStatus << LEVEL_1_DELIMINATOR
		<< "bidOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "askOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "strategyID" << LEVEL_3_DELIMINATOR << quoteFeed.strategyId << LEVEL_1_DELIMINATOR
		<< "portfolioID" << LEVEL_3_DELIMINATOR << quoteFeed.portfolioId << LEVEL_1_DELIMINATOR
		<< "platformId" << LEVEL_3_DELIMINATOR << quoteFeed.platformId << LEVEL_1_DELIMINATOR
		<< "orderMotive" << LEVEL_3_DELIMINATOR << quoteFeed.orderMotive << LEVEL_1_DELIMINATOR
		<< "errorMessage" << LEVEL_3_DELIMINATOR << quoteFeed.errorMessage << LEVEL_1_DELIMINATOR
		<< "errorId" << LEVEL_3_DELIMINATOR << quoteFeed.errId << LEVEL_1_DELIMINATOR
		<< "level" << LEVEL_3_DELIMINATOR << quoteFeed.level << LEVEL_1_DELIMINATOR
		<< "TIni" << LEVEL_3_DELIMINATOR << quoteFeed.timeInit << LEVEL_1_DELIMINATOR
		<< "TDelIni" << LEVEL_3_DELIMINATOR << quoteFeed.timeDelInit << LEVEL_1_DELIMINATOR
		<< "TSndCall" << LEVEL_3_DELIMINATOR << quoteFeed.timeSendCall << LEVEL_1_DELIMINATOR
		<< "TSnd" << LEVEL_3_DELIMINATOR << quoteFeed.timeSend << LEVEL_1_DELIMINATOR
		<< "TSndMd" << LEVEL_3_DELIMINATOR << quoteFeed.timeOfMarketDataAtSend << LEVEL_1_DELIMINATOR
		<< "TFed" << LEVEL_3_DELIMINATOR << quoteFeed.timeFeed << LEVEL_1_DELIMINATOR
		<< "TDelCall" << LEVEL_3_DELIMINATOR << quoteFeed.timeDeleteCall << LEVEL_1_DELIMINATOR
		<< "TDel" << LEVEL_3_DELIMINATOR << quoteFeed.timeDelete << LEVEL_1_DELIMINATOR
		<< "TDelMd" << LEVEL_3_DELIMINATOR << quoteFeed.timeOfMarketDataAtDelete << LEVEL_1_DELIMINATOR
		<< "TOMMBaseInsMd" << LEVEL_3_DELIMINATOR << quoteFeed.ommBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "TGatewayBaseInsMd" << LEVEL_3_DELIMINATOR << quoteFeed.gatewayBaseInstrumentMdTime << LEVEL_1_DELIMINATOR
		<< "CretTrigTime" << LEVEL_3_DELIMINATOR << quoteFeed.createTriggerTime << LEVEL_1_DELIMINATOR
		<< "CretTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(quoteFeed.createTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CretTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(quoteFeed.createTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "CaclTrigTime" << LEVEL_3_DELIMINATOR << quoteFeed.cancelTriggerTime << LEVEL_1_DELIMINATOR
		<< "CaclTrigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(quoteFeed.cancelTriggerEvent) << LEVEL_1_DELIMINATOR
		<< "CaclTrigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(quoteFeed.cancelTriggerEvent)] << LEVEL_1_DELIMINATOR
		<< "comments" << LEVEL_3_DELIMINATOR << quoteFeed.comments << LEVEL_1_DELIMINATOR
		<< "userFieldInt" << LEVEL_3_DELIMINATOR << quoteFeed.userFieldInt
		<< "}";
	return os;
}
tostream& operator<<(log4cplus::tostream& os, InfluxdbQuoteFeed const& quoteFeed)
{
	os << "Quote={"
		<< "bidInternalId" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.internalId << LEVEL_1_DELIMINATOR
		<< "askInternalId" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.internalId << LEVEL_1_DELIMINATOR
		<< "bidVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "askVolumeTraded" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTraded << LEVEL_1_DELIMINATOR
		<< "bidVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "askVolumeTotal" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.volumeTotal << LEVEL_1_DELIMINATOR
		<< "bidOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.bidSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "askOrderStatus" << LEVEL_3_DELIMINATOR << quoteFeed.askSide.orderStatus << LEVEL_1_DELIMINATOR
		<< "errorMessage" << LEVEL_3_DELIMINATOR << quoteFeed.errorMessage << LEVEL_1_DELIMINATOR
		<< "errorId" << LEVEL_3_DELIMINATOR << quoteFeed.errId << LEVEL_1_DELIMINATOR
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
		<< "internalId" << LEVEL_3_DELIMINATOR << exec_.internalId << LEVEL_1_DELIMINATOR
		<< "execId" << LEVEL_3_DELIMINATOR << exec_.execId << LEVEL_1_DELIMINATOR
		<< "lastUpdateTime" << LEVEL_3_DELIMINATOR << exec_.lastUpdateTime << LEVEL_1_DELIMINATOR
		<< "errorMessage" << LEVEL_3_DELIMINATOR << exec_.errorMessage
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

tostream& operator<<(log4cplus::tostream& os, InfluxdbTrade const& tradeFeed)
{
	os << "TradeFeed={" << toString(tradeFeed) << "}";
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

log4cplus::tstring stringToTString(const string& str_)
{
	//在Linux环境下不做任何处理，因为已经是wstring
	return str_;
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
		<< "DateTimeStamp" << LEVEL_3_DELIMINATOR << info.DateTimeStamp
		<< "}";
	return os;
}

void loadTradeApiConfigurationJSON(std::string const& path_)
{
	//APIID作为行情源唯一标识
	//APIID 1:CTP, 2:Esunny, 4:Rootnet, 8:Hundsun

	auto config = parse_file(path_, FORGIVING);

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
		else if (apiId == 32) //TcpShm
		{
			if (TCPSHM_TRADE_API_AVAILABLE_FLAG) continue;

			TCPSHM_TRADE_API_AVAILABLE_FLAG = true;

			string use_shm = (string)arrta["use_shm"];
			if (use_shm == "true")
				USE_SHM = true;
			else
				USE_SHM = false;
			TRADE_SERVER_IP = (string)arrta["server_ip"];
			TRADE_SERVER_PORT = (unsigned short)arrta["server_port"];
			TRADE_CLIENT_NAME = (string)arrta["client_name"];
			GATEWAY = (string)arrta["gateway"];
		}
		else if (apiId == 64) // esunny v10 dstar
		{
			if (DSTAR_TRADE_API_AVAILABLE_FLAG) continue;

			DSTAR_TRADE_API_AVAILABLE_FLAG = true;
			DSTAR_LOGPATH = (string)arrta["log_path"];
			DSTAR_ADDR = (string)arrta["address"];
			DSTAR_PORT = (unsigned short)arrta["port"];
			DSTAR_ORDER_ADDR = (string)arrta["order_address"];
			DSTAR_ORDER_PORT = (unsigned short)arrta["order_port"];
			DSTAR_ACCOUNTNO = (string)arrta["account_no"];
			DSTAR_PASSWORD = (string)arrta["password"];
			DSTAR_APPID = (string)arrta["appid"];
			DSTAR_LICENSENO = (string)arrta["license_no"];
			RECV_DATA_CPU_ID = (unsigned int)arrta["recv_data_cpu_id"];
        }
		else if (apiId == 128) // yd
		{
			if (YD_TRADE_API_AVAILABLE_FLAG) continue;
            YD_TRADE_API_AVAILABLE_FLAG = true;
			YD_USERNAME = ((string)arrta["username"]).c_str();
			YD_PASSWORD = ((string)arrta["password"]).c_str();
			YD_APPID = ((string)arrta["appid"]).c_str();
			YD_AUTHCODE = ((string)arrta["authcode"]).c_str();
        }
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
	else if (exchangeId_ == "GFEX")
	{
		return GFEX;
	}
	else
	{
		return UNKNOWN_EXCHANGE;
	}
}

string toString(InfluxdbTrade const& trade_)
{
	stringstream ss;
	ss << "tid" << LEVEL_3_DELIMINATOR << trade_.tradeId << LEVEL_2_DELIMINATOR
		<< "internalId" << LEVEL_3_DELIMINATOR << trade_.internalId << LEVEL_2_DELIMINATOR
		<< "tttime" << LEVEL_3_DELIMINATOR << trade_.tradeTime << LEVEL_2_DELIMINATOR
		<< "tbs" << LEVEL_3_DELIMINATOR << trade_.longShort << LEVEL_2_DELIMINATOR
		<< "trealpr" << LEVEL_3_DELIMINATOR << trade_.tradedPrice << LEVEL_2_DELIMINATOR
        << "trigEv" << LEVEL_3_DELIMINATOR << static_cast<int>(trade_.triggerEvent) << LEVEL_2_DELIMINATOR
        << "trigEvName" << LEVEL_3_DELIMINATOR << TriggerEventName[static_cast<int>(trade_.triggerEvent)] << LEVEL_2_DELIMINATOR
		<< "tvoltrd" << LEVEL_3_DELIMINATOR << trade_.volumeTraded << LEVEL_2_DELIMINATOR;
	return ss.str();
}

string toString(InfluxdbRisk const& risk_)
{
	stringstream ss;
	ss << "instrumentid" << LEVEL_3_DELIMINATOR << risk_.instrumentId;
	ss << LEVEL_2_DELIMINATOR << "portfolioid" << LEVEL_3_DELIMINATOR << risk_.portfolioId;
	ss << LEVEL_2_DELIMINATOR << "exchangeid" << LEVEL_3_DELIMINATOR << risk_.exchangeId;
	ss << LEVEL_2_DELIMINATOR << "longposition" << LEVEL_3_DELIMINATOR << risk_.longPosition;
	ss << LEVEL_2_DELIMINATOR << "shortposition" << LEVEL_3_DELIMINATOR << risk_.shortPosition;
	ss << LEVEL_2_DELIMINATOR << "cashDelta" << LEVEL_3_DELIMINATOR << risk_.cashDelta;
	ss << LEVEL_2_DELIMINATOR << "skewcashgamma" << LEVEL_3_DELIMINATOR << risk_.skewCashGamma;
	ss << LEVEL_2_DELIMINATOR << "vega" << LEVEL_3_DELIMINATOR << risk_.vega;
	ss << LEVEL_2_DELIMINATOR << "theta" << LEVEL_3_DELIMINATOR << risk_.theta;
	ss << LEVEL_2_DELIMINATOR << "slopeRisk" << LEVEL_3_DELIMINATOR << risk_.slopeRisk;
	ss << LEVEL_2_DELIMINATOR << "updatetime" << LEVEL_3_DELIMINATOR << risk_.updateTime;
	ss << LEVEL_2_DELIMINATOR << "markettradingpnl" << LEVEL_3_DELIMINATOR << risk_.marketTradingPnL;
	ss << LEVEL_2_DELIMINATOR << "marketPrice" << LEVEL_3_DELIMINATOR << risk_.marketPrice;
	ss << LEVEL_2_DELIMINATOR << "theoreticaltradingpnl" << LEVEL_3_DELIMINATOR << risk_.theoreticalTradingPnL;
	ss << LEVEL_2_DELIMINATOR << "theoreticalvolatility" << LEVEL_3_DELIMINATOR << risk_.theoreticalVolatility;
	ss << LEVEL_2_DELIMINATOR << "theoreticalprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalPrice;
	ss << LEVEL_2_DELIMINATOR << "theoreticalbaseprice" << LEVEL_3_DELIMINATOR << risk_.theoreticalBasePrice;
	ss << LEVEL_2_DELIMINATOR << "averagebuyprice" << LEVEL_3_DELIMINATOR << risk_.averageBuyPrice;
	ss << LEVEL_2_DELIMINATOR << "averagesellprice" << LEVEL_3_DELIMINATOR << risk_.averageSellPrice;

	ss << LEVEL_2_DELIMINATOR << "shadowCashDelta" << LEVEL_3_DELIMINATOR << risk_.shadowCashDelta;
	ss << LEVEL_2_DELIMINATOR << "deltaafterreset" << LEVEL_3_DELIMINATOR << risk_.deltaAfterReset;
	ss << LEVEL_2_DELIMINATOR << "vegaafterreset" << LEVEL_3_DELIMINATOR << risk_.vegaAfterReset;
	
	ss << LEVEL_2_DELIMINATOR << "dayDeltaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayDeltaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayBasisPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayBasisPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayGammaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayGammaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayThetaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayThetaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayVegaPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayVegaPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayResidualPositionResult" << LEVEL_3_DELIMINATOR << risk_.dayResidualPositionResult;
	ss << LEVEL_2_DELIMINATOR << "dayPositionResultTheoretical" << LEVEL_3_DELIMINATOR << risk_.dayPositionResultTheoretical;

	ss << LEVEL_2_DELIMINATOR << "daySpreadResult" << LEVEL_3_DELIMINATOR << risk_.daySpreadResult;
	ss << LEVEL_2_DELIMINATOR << "dayPenaltyResult" << LEVEL_3_DELIMINATOR << risk_.dayPenaltyResult;
	ss << LEVEL_2_DELIMINATOR << "dayDeltaTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayDeltaTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayBasisTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayBasisTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayVegaTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayVegaTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayResidualTradeResult" << LEVEL_3_DELIMINATOR << risk_.dayResidualTradeResult;
	ss << LEVEL_2_DELIMINATOR << "dayTradeResultTheoretical" << LEVEL_3_DELIMINATOR << risk_.dayTradeResultTheoretical;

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

string toString(MarketData const& marketData_)
{
	stringstream ss;
	// 大数组方案 同步权益修改
	if (marketData_.pInstrument) {
		ss << "instrumentId" << LEVEL_3_DELIMINATOR << marketData_.pInstrument->instrumentId << LEVEL_2_DELIMINATOR;
	} else {
		ss << "instrumentId" << LEVEL_3_DELIMINATOR << LEVEL_2_DELIMINATOR;
	}
	int level = 1;
	for (auto priceVolume : marketData_.bids)
	{
		if (!priceVolume) break;
		ss << "Bid" << level << "Price" << LEVEL_3_DELIMINATOR << priceVolume->price << LEVEL_2_DELIMINATOR
			<< "Bid" << level << "Volume" << LEVEL_3_DELIMINATOR << priceVolume->volume << LEVEL_2_DELIMINATOR;
		++level;
	}
	level = 1;
	for (auto priceVolume : marketData_.asks)
	{
		if (!priceVolume) break;
		ss << "Ask" << level << "Price" << LEVEL_3_DELIMINATOR << priceVolume->price << LEVEL_2_DELIMINATOR
			<< "Ask" << level << "Volume" << LEVEL_3_DELIMINATOR << priceVolume->volume << LEVEL_2_DELIMINATOR;
		++level;
	}

	level = 1;
	for (auto count : marketData_.bidImplyCount)
	{
		if (!count) break;
		ss << "BidImplycount" << level << LEVEL_3_DELIMINATOR << *count << LEVEL_2_DELIMINATOR;
		++level;
	}
	level = 1;
	for (auto count : marketData_.askImplyCount)
	{
		if (!count) break;
		ss << "AskImplycount" << level << LEVEL_3_DELIMINATOR << *count << LEVEL_2_DELIMINATOR;
		++level;
	}

	ss << "lastPrice" << LEVEL_3_DELIMINATOR << marketData_.lastPrice << LEVEL_2_DELIMINATOR;
	ss << "tradedVolume" << LEVEL_3_DELIMINATOR << marketData_.tradedVolume << LEVEL_2_DELIMINATOR;
	ss << "turnover" << LEVEL_3_DELIMINATOR << static_cast<int64_t>(marketData_.turnover) << LEVEL_2_DELIMINATOR;
	return ss.str();
}

string toString(Pricing const& pricing_)
{
	stringstream ss;

	ss << "makerInstrumentId" << LEVEL_3_DELIMINATOR << pricing_.makerInstrumentId << LEVEL_2_DELIMINATOR;
	ss << "referInstrumentId" << LEVEL_3_DELIMINATOR << pricing_.referInstrumentId << LEVEL_2_DELIMINATOR;
	ss << "makerTheo" << LEVEL_3_DELIMINATOR << pricing_.makerTheo << LEVEL_2_DELIMINATOR;

	ss << "referTheo" << LEVEL_3_DELIMINATOR << pricing_.referTheo << LEVEL_2_DELIMINATOR;
	ss << "makerMid" << LEVEL_3_DELIMINATOR << pricing_.makerMid << LEVEL_2_DELIMINATOR;
	ss << "offset" << LEVEL_3_DELIMINATOR << pricing_.offset << LEVEL_2_DELIMINATOR;

	ss << "offsetCycle" << LEVEL_3_DELIMINATOR << pricing_.offsetCycle << LEVEL_2_DELIMINATOR;
	ss << "pricingTime" << LEVEL_3_DELIMINATOR << pricing_.pricingTime << LEVEL_2_DELIMINATOR;
	ss << "referTime" << LEVEL_3_DELIMINATOR << pricing_.referTime << LEVEL_2_DELIMINATOR;
	return ss.str();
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


bool pushMsgForPersist(log4cplus::Logger& logger, Quote& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }
    InfluxdbQuote iQuote;
    memcpy(&iQuote, &arg, sizeof(Quote));
    STRNCPY(iQuote.influxdb_note, noteStr, sizeof(iQuote.influxdb_note));
    iQuote.influxdb_time = nowTime_;

    STRNCPY(iQuote.fileName, fileName_, sizeof(iQuote.fileName));
    iQuote.lineNum = lineNum_;

    iQuote.bInsertInfluxdb = bInsertInfluxdb;
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(iQuote);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger& logger, QuoteFeed& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, bool bInsertInfluxdb)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }
    InfluxdbQuoteFeed iQuoteFeed;
    memcpy(&iQuoteFeed, &arg, sizeof(QuoteFeed));
    STRNCPY(iQuoteFeed.influxdb_note, noteStr, sizeof(iQuoteFeed.influxdb_note));
    STRNCPY(iQuoteFeed.fileName, fileName_, sizeof(iQuoteFeed.fileName));
    iQuoteFeed.lineNum = lineNum_;
    iQuoteFeed.bInsertInfluxdb = bInsertInfluxdb;
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(iQuoteFeed);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger& logger, Order& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }
    InfluxdbOrder iOrder;
    memcpy(&iOrder, &arg, sizeof(Order));
    STRNCPY(iOrder.influxdb_note, noteStr, sizeof(iOrder.influxdb_note));
    iOrder.influxdb_time = nowTime_;
    STRNCPY(iOrder.fileName, fileName_, sizeof(iOrder.fileName));
    iOrder.lineNum = lineNum_;
    iOrder.bInsertInfluxdb = bInsertInfluxdb;
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(iOrder);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger& logger, OrderFeed& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, bool bInsertInfluxdb)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }
    InfluxdbOrderFeed iOrderFeed;
    memcpy(&iOrderFeed, &arg, sizeof(OrderFeed));
    STRNCPY(iOrderFeed.influxdb_note, noteStr, sizeof(iOrderFeed.influxdb_note));
    STRNCPY(iOrderFeed.fileName, fileName_, sizeof(iOrderFeed.fileName));
    iOrderFeed.lineNum = lineNum_;
    iOrderFeed.bInsertInfluxdb = bInsertInfluxdb;
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(iOrderFeed);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, Trade& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }
    InfluxdbTrade iTrade;
    memcpy(&iTrade, &arg, sizeof(Trade));
    STRNCPY(iTrade.influxdb_note, noteStr, sizeof(iTrade.influxdb_note));
    iTrade.influxdb_time = nowTime_;
    STRNCPY(iTrade.fileName, fileName_, sizeof(iTrade.fileName));
    iTrade.lineNum = lineNum_;
    iTrade.bInsertInfluxdb = bInsertInfluxdb;
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(iTrade);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger& logger, string& noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_)
{   // 需要持久化的日志入队列
    if (!PERSIST_ENABLE)
    {
        LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr);
        return false;
    }
    PersistenceService::PersistLogInfo logInfo(noteStr, nowTime_, fileName_, lineNum_);
    bool ret = PersistenceService::PersistenceService::getInstance().pushMessage(logInfo);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr);
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, Risk& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_, bool bInsertInfluxdb)
{
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << toString(arg) << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << toString(arg) << "]");
        }
        return false;
    }

    InfluxdbRisk iRisk;
    memcpy(&iRisk, &arg, sizeof(Risk));
    STRNCPY(iRisk.influxdb_note, noteStr, sizeof(iRisk.influxdb_note));
    iRisk.influxdb_time = nowTime_;
    STRNCPY(iRisk.fileName, fileName_, sizeof(iRisk.fileName));
    iRisk.lineNum = lineNum_;
    iRisk.bInsertInfluxdb = bInsertInfluxdb;

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(iRisk);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << toString(arg) << "]");
    }
    return ret;
}

double round2Tick(double price_, double tick_, RoundPolicy roundPolicy_)
{
    if (tick_ >= 1)
    {
        int tick = round(tick_);
        switch(roundPolicy_)
        {
            case RoundPolicy::RoundToNearest:
                return round(price_ / tick) * tick;
            case RoundPolicy::RoundDown:
                return floor(price_ / tick) * tick;
            case RoundPolicy::RoundUp:
                return ceil(price_ / tick) * tick;
        }
    }
    else
    {
        int multiplier = round(1. / tick_);
        switch(roundPolicy_)
        {
            case RoundPolicy::RoundToNearest:
                return round(price_ * multiplier) / multiplier;
            case RoundPolicy::RoundDown:
                return floor(price_ * multiplier) / multiplier;
            case RoundPolicy::RoundUp:
                return ceil(price_ * multiplier) / multiplier;
        }
    }
    return price_;
}

bool pushMsgForPersist(log4cplus::Logger logger, GatewayCreateOrderResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_)
{
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }

    InfluxdbGatewayCreateOrderResponse iData;
    memcpy(&iData, &arg, sizeof(GatewayCreateOrderResponse));
    STRNCPY(iData.influxdb_note, noteStr, sizeof(iData.influxdb_note));
    iData.influxdb_time = nowTime_;
    STRNCPY(iData.fileName, fileName_, sizeof(iData.fileName));
    iData.lineNum = lineNum_;

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(iData);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, GatewayCancelOrderResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_)
{
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }

    InfluxdbGatewayCancelOrderResponse iData;
    memcpy(&iData, &arg, sizeof(GatewayCancelOrderResponse));
    STRNCPY(iData.influxdb_note, noteStr, sizeof(iData.influxdb_note));
    iData.influxdb_time = nowTime_;
    STRNCPY(iData.fileName, fileName_, sizeof(iData.fileName));
    iData.lineNum = lineNum_;

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(iData);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, GatewayCreateQuoteResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_)
{
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }

    InfluxdbGatewayCreateQuoteResponse iData;
    memcpy(&iData, &arg, sizeof(GatewayCreateQuoteResponse));
    STRNCPY(iData.influxdb_note, noteStr, sizeof(iData.influxdb_note));
    iData.influxdb_time = nowTime_;
    STRNCPY(iData.fileName, fileName_, sizeof(iData.fileName));
    iData.lineNum = lineNum_;

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(iData);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, GatewayCancelQuoteResponse& arg, char const* noteStr, const char* fileName_, const uint32_t lineNum_, uint64_t nowTime_)
{
    if (!PERSIST_ENABLE || NULL == noteStr)
    {
        if (NULL == noteStr)
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") [" << arg << "]");
        }
        else
        {
            LOG4CPLUS_INFO(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
        }
        return false;
    }

    InfluxdbGatewayCancelQuoteResponse iData;
    memcpy(&iData, &arg, sizeof(GatewayCancelQuoteResponse));
    STRNCPY(iData.influxdb_note, noteStr, sizeof(iData.influxdb_note));
    iData.influxdb_time = nowTime_;
    STRNCPY(iData.fileName, fileName_, sizeof(iData.fileName));
    iData.lineNum = lineNum_;

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(iData);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "(" << fileName_ << ":" << lineNum_ << ") " << noteStr << ":[" << arg << "]");
    }
    return ret;
}

bool pushMsgForPersist(const Instrument& arg, bool isAfterReset)
{
    persist::InfluxdbInstrument data;
    data.set_instrumentid(arg.instrumentId);
    data.set_total_long_position(arg.totalLongPosition);
    data.set_today_long_position(arg.todayLongPosition);
    data.set_total_short_position(arg.totalShortPosition);
    data.set_today_short_position(arg.todayShortPosition);
    data.set_instrument_multiplier(arg.instrumentMultiplier);
    data.set_pre_close_price(arg.preclosePrice);
    data.set_pre_settle_price(arg.presettlePrice);
    data.set_expiry_date(expiryDateToLong(arg.expDate));
    // 标记是否resetpnl后记录
    data.set_is_after_reset(isAfterReset);

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(data);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "Persist instrument info error: " << toString(arg) << "]");
    }
    return ret;
}

bool pushMsgForPersist(const Pricing& arg)
{
    persist::InfluxdbPricing data;
    data.set_makerins(arg.makerInstrumentId);
    data.set_referins(arg.referInstrumentId);
    data.set_makertheo(arg.makerTheo);
    data.set_refertheo(arg.referTheo);
    data.set_makermid(arg.makerMid);
    data.set_offset(arg.offset);
    data.set_offsetcycle(arg.offsetCycle);
    data.set_pricingtime(arg.pricingTime);
    data.set_refertime(arg.referTime);

	auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(data);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "Persist Pricing info error: " << toString(arg) << "]");
    }
    return ret;
}

bool pushMsgForPersist(log4cplus::Logger logger, CurveParameters& arg)
{
    persist::InfluxdbSviCurveParameters data;
    data.set_future_instrument_id(arg.futureInstrumentId);
    data.set_base_instrument_id(arg.baseInstrumentId);
    data.set_base_marketdata_time(arg.baseMarketDataTime);
    data.set_dynamic_base_price(arg.dynamicBasePrice);
    data.set_base_offset(arg.baseOffset);
    data.set_forward_price(arg.forwardPrice);
    data.set_fit_time(arg.fitTime);
    data.set_time_to_expiry(arg.timeToExpiry);
    data.set_best_atm_vol(arg.bestAtmvol);
    data.set_best_skew(arg.bestSkew);
    data.set_best_convex(arg.bestConvex);
    data.set_best_cslope(arg.bestCslope);
    data.set_best_pslope(arg.bestPslope);
    data.set_cur_atm_vol(arg.curAtmvol);
    data.set_cur_skew(arg.curSkew);
    data.set_cur_convex(arg.curConvex);
    data.set_cur_cslope(arg.curCslope);
    data.set_cur_pslope(arg.curPslope);
    auto ret = PersistenceService::PersistenceService::getInstance().pushMessage(data);
    if (!ret)
    {
        LOG4CPLUS_WARN(logger, "Persist CurveParameters info error: " << toString(arg) << "]");
    }
    return ret;
}

// MarketData Order Quote Trade Risk std::string

bool pushLogForStrategy(log4cplus::Logger& logger, const MarketData& arg, char const* noteStr, const uint32_t lineNum_, uint64_t nowTime_, int level)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<MarketData> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		std::stringstream ss;
		ss << "MarketData got: instrumentId=" << arg.pInstrument->instrumentId << ", marketData=" << ::toString(arg);
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, ss.str());
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, ss.str());
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, ss.str());
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, ss.str());
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, ss.str());
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, LogVec<MulKeyValueItem>& mkv, uint64_t nowTime_)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    MulKeyValue log;
    log.mulKeyValue = mkv;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
        stringstream ss;
        ss << "强制sink," << noteStr << ":[";
        for (auto& item : mkv)
        {
            if (holds_alternative<int>(item.value))
            {
                ss << item.key << "|" << std::get<int>(item.value);
            }
            else if (holds_alternative<int64_t>(item.value))
            {
                ss << item.key << "|" << std::get<int64_t>(item.value);
            }
            else if (holds_alternative<uint32_t>(item.value))
            {
                ss << item.key << "|" << std::get<uint32_t>(item.value);
            }
            else if (holds_alternative<uint64_t>(item.value))
            {
                ss << item.key << "|" << std::get<uint64_t>(item.value);
            }
            else if (holds_alternative<long long>(item.value))
            {
                ss << item.key << "|" << std::get<long long>(item.value);
            }
            else if (holds_alternative<float>(item.value))
            {
                ss << item.key << "|" << std::get<float>(item.value);
            }
            else if (holds_alternative<double>(item.value))
            {
                ss << item.key << "|" << std::get<double>(item.value);
            }
        }
        ss << "]";

		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, ss.str());
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, ss.str());
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, ss.str());
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, ss.str());
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, ss.str());
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, char const* value, uint64_t nowTime_)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<std::string> log;
    log.value = string(value);
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, noteStr << ":" << value);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, noteStr << ":" << value);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, noteStr << ":" << value);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, noteStr << ":" << value);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, noteStr << ":" << value);
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, char* value, uint64_t nowTime_)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<std::string> log;
    log.value = string(value);
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, noteStr << ":" << value);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, noteStr << ":" << value);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, noteStr << ":" << value);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, noteStr << ":" << value);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, noteStr << ":" << value);
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(int level, const uint32_t lineNum_, log4cplus::Logger& logger, char const* noteStr, const std::string& arg, uint64_t nowTime_)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<std::string> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, noteStr << arg);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, noteStr << arg);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, noteStr << arg);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, noteStr << arg);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, noteStr << arg);
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Order &arg, char const* noteStr, const uint32_t lineNum_, uint64_t nowTime_, int level)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<Order> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, "OrderFeed[" << log.value << "]");
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, "OrderFeed[" << log.value << "]");
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, "OrderFeed[" << log.value << "]");
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, "OrderFeed[" << log.value << "]");
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, "OrderFeed[" << log.value << "]");
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Risk &arg, char const* noteStr, const uint32_t lineNum_, uint64_t nowTime_, int level)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<Risk> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, "log_note=" << log.log_note << ", Risk=" << toString(log.value));
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, "log_note=" << log.log_note << ", Risk=" << toString(log.value));
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, "log_note=" << log.log_note << ", Risk=" << toString(log.value));
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, "log_note=" << log.log_note << ", Risk=" << toString(log.value));
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, "log_note=" << log.log_note << ", Risk=" << toString(log.value));
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Quote &arg, char const* noteStr, const uint32_t lineNum_, uint64_t nowTime_, int level)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<Quote> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, "log_note=" << log.log_note << ", quote=" << log.value);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, "log_note=" << log.log_note << ", quote=" << log.value);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, "log_note=" << log.log_note << ", quote=" << log.value);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, "log_note=" << log.log_note << ", quote=" << log.value);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, "log_note=" << log.log_note << ", quote=" << log.value);
			break;
		default:
			break;
		}
    }
    return ret;
}

bool pushLogForStrategy(log4cplus::Logger& logger, const Trade &arg, char const* noteStr, const uint32_t lineNum_, uint64_t nowTime_, int level)
{
	if (level < STRATEGY_LOG_LEVEL) {
		return false;
	}
    LogKeyValue<Trade> log;
	log.value = arg;
    STRNCPY(log.log_note, noteStr, sizeof(log.log_note));
    log.log_time = nowTime_;
    log.lineNum = lineNum_;
	log.level = level;
	log.logger_name = logger.getName();

    bool ret = StrategyLogService::getInstance().logMessage(log);
    if (!ret) {
		switch (level)
		{
		case OMM_ALL_LOG_LEVEL:
			LOG4CPLUS_DEBUG(logger, "log_note=" << log.log_note << ", trade=" << log.value);
			break;
		case OMM_INFO_LOG_LEVEL:
			LOG4CPLUS_INFO(logger, "log_note=" << log.log_note << ", trade=" << log.value);
			break;
		case OMM_WARN_LOG_LEVEL:
			LOG4CPLUS_WARN(logger, "log_note=" << log.log_note << ", trade=" << log.value);
			break;
		case OMM_ERROR_LOG_LEVEL:
			LOG4CPLUS_ERROR(logger, "log_note=" << log.log_note << ", trade=" << log.value);
			break;
		case OMM_FATAL_LOG_LEVEL:
			LOG4CPLUS_FATAL(logger, "log_note=" << log.log_note << ", trade=" << log.value);
			break;
		default:
			break;
		}
    }
    return ret;
}

string toString(AbnormalInfo const& info_)
{
	stringstream ss;
	ss << "ins" << LEVEL_3_DELIMINATOR << info_.instrumentId << LEVEL_2_DELIMINATOR
		<< "time" << LEVEL_3_DELIMINATOR << info_.time << LEVEL_2_DELIMINATOR
		<< "level" << LEVEL_3_DELIMINATOR << info_.level << LEVEL_2_DELIMINATOR
		<< "abnormalInfo" << LEVEL_3_DELIMINATOR << info_.abnormalInfo << LEVEL_2_DELIMINATOR
		;
	return ss.str();
}

string toString(CurveParameters const& info_)
{
	stringstream ss;
	ss << "futureInstrumentId" << LEVEL_3_DELIMINATOR << info_.futureInstrumentId<< LEVEL_2_DELIMINATOR
	    << "baseInstrumentId" << LEVEL_3_DELIMINATOR << info_.baseInstrumentId << LEVEL_2_DELIMINATOR
	    << "baseMarketDataTime" << LEVEL_3_DELIMINATOR << info_.baseMarketDataTime << LEVEL_2_DELIMINATOR
	    << "dynamicBasePrice" << LEVEL_3_DELIMINATOR << info_.dynamicBasePrice << LEVEL_2_DELIMINATOR
	    << "baseOffset" << LEVEL_3_DELIMINATOR << info_.baseOffset << LEVEL_2_DELIMINATOR
	    << "forwardPrice" << LEVEL_3_DELIMINATOR << info_.forwardPrice << LEVEL_2_DELIMINATOR
	    << "fitTime" << LEVEL_3_DELIMINATOR << info_.fitTime << LEVEL_2_DELIMINATOR
	    << "timeToExpiry" << LEVEL_3_DELIMINATOR << info_.timeToExpiry << LEVEL_2_DELIMINATOR
	    << "bestAtmvol" << LEVEL_3_DELIMINATOR << info_.bestAtmvol << LEVEL_2_DELIMINATOR
	    << "bestSkew" << LEVEL_3_DELIMINATOR << info_.bestSkew << LEVEL_2_DELIMINATOR
	    << "bestConvex" << LEVEL_3_DELIMINATOR << info_.bestConvex << LEVEL_2_DELIMINATOR
	    << "bestCslope" << LEVEL_3_DELIMINATOR << info_.bestCslope << LEVEL_2_DELIMINATOR
	    << "bestPslope" << LEVEL_3_DELIMINATOR << info_.bestPslope << LEVEL_2_DELIMINATOR
	    << "curAtmvol" << LEVEL_3_DELIMINATOR << info_.curAtmvol << LEVEL_2_DELIMINATOR
	    << "curSkew" << LEVEL_3_DELIMINATOR << info_.curSkew << LEVEL_2_DELIMINATOR
	    << "curConvex" << LEVEL_3_DELIMINATOR << info_.curConvex << LEVEL_2_DELIMINATOR
	    << "curCslope" << LEVEL_3_DELIMINATOR << info_.curCslope << LEVEL_2_DELIMINATOR
	    << "curPslope" << LEVEL_3_DELIMINATOR << info_.curPslope << LEVEL_2_DELIMINATOR
        ;
	return ss.str();
}

bool cpupin(int cpuid) {
    cpu_set_t mySet;
    CPU_ZERO(&mySet);
    CPU_SET(cpuid, &mySet);
    if (sched_setaffinity(0, sizeof(cpu_set_t), &mySet))
    {
        std::cout << "cpu affinity failed, md_service_cpu_affinity_num is " << cpuid << std::endl;
        return false;
    }
    return true;
}

// **************** 策略日志结束
