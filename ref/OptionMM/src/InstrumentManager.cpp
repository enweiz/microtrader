/*************************************************************************
	> File Name: InstrumentManager.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn
	> Created Time: 2017年10月17日 17:26:42
 ************************************************************************/
#include <iostream>
#include <algorithm>
#include <map>
#include <array>
#include <chrono>
#include <thread>
#include <string.h>
#include <array>
#include <chrono>
#include <configuru.hpp>
#include "InstrumentManager.h"
#include "RiskService.h"
#include "VolatilityService.h"
#include "DatabaseManager.h"
#include "MarketDataService.h"
#include "Strategy.h"
#include "functions.h"
#include "Message/instrument.pb.h"

using namespace std;
using namespace date;
using namespace chrono;

InstrumentManager::InstrumentManager()
	: _expiries(new Expiry[MAX_EXPIRY_NUM]),
	_baseInfo(new BaseInfo[MAX_BASEINFO_NUM]),
	_numOfInstruments(0),
	_isReady(true),
	_isUpdating(false)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("InstrumentManager"));
	_instruments = new Instrument[MAX_INSTRUMENT_NUM];
}

InstrumentManager::~InstrumentManager()
{
	if(!_isStopOnUnexpectedExit)
	{
		stopPublish();
		_isReady = false;
		// delete[] _expiries;
		_expiries = nullptr;
		_baseInfo = nullptr;
		delete[] _instruments;
		_instruments = nullptr;
	}
}

bool InstrumentManager::stopOnUnexpectedExit()
{
	stopPublish();
	_isReady = false;
	// delete[] _expiries;
	_expiries = nullptr;
	_baseInfo = nullptr;
	delete[] _instruments;
	_instruments = nullptr;
	_isStopOnUnexpectedExit = true;
	return true;
}

// 允许抛异常，如果有异常，程序就退出，因为初始化过程不允许失败
bool InstrumentManager::initialize()
{
	try
	{
		//交易日计算是为了同交易日的统计
		//统计信息更新16:00:00为交易日界线
		auto nowTimet = system_clock::to_time_t(system_clock::now());
		auto local_time = *localtime(&nowTimet);
		auto hour = local_time.tm_hour;
		auto wday = local_time.tm_wday;
		if (wday == 6)//周六取周五
		{
			auto fridayTimet = system_clock::to_time_t(system_clock::now() - static_cast<seconds>(3600 * 24));
			auto friday_time = *localtime(&fridayTimet);
			auto year = friday_time.tm_year + 1900;
			auto month = friday_time.tm_mon + 1;
			auto day = friday_time.tm_mday;
			_tradingDay = year * 10000 + month * 100 + day;
		}
		else if (wday == 0)//周日取周五
		{
			auto fridayTimet = system_clock::to_time_t(system_clock::now() - static_cast<seconds>(3600 * 24 * 2));
			auto friday_time = *localtime(&fridayTimet);
			auto year = friday_time.tm_year + 1900;
			auto month = friday_time.tm_mon + 1;
			auto day = friday_time.tm_mday;
			_tradingDay = year * 10000 + month * 100 + day;
		}
		else
		{
			if (hour >= 16)//夜盘
			{
				auto year = local_time.tm_year + 1900;
				auto month = local_time.tm_mon + 1;
				auto day = local_time.tm_mday;
				_tradingDay = year * 10000 + month * 100 + day;
			}
			else if (hour <= 5)//凌晨盘
			{
				auto yesterdayTimet = system_clock::to_time_t(system_clock::now() - static_cast<seconds>(3600 * 24));
				auto yesterday_time = *localtime(&yesterdayTimet);
				auto year = yesterday_time.tm_year + 1900;
				auto month = yesterday_time.tm_mon + 1;
				auto day = yesterday_time.tm_mday;
				_tradingDay = year * 10000 + month * 100 + day;
			}
			else//白盘
			{
				if (wday == 1)//周一取上周五
				{
					auto fridayTimet = system_clock::to_time_t(system_clock::now() - static_cast<seconds>(3600 * 24 * 3));
					auto friday_time = *localtime(&fridayTimet);
					auto year = friday_time.tm_year + 1900;
					auto month = friday_time.tm_mon + 1;
					auto day = friday_time.tm_mday;
					_tradingDay = year * 10000 + month * 100 + day;
				}
				else
				{
					auto yesterdayTimet = system_clock::to_time_t(system_clock::now() - static_cast<seconds>(3600 * 24));
					auto yesterday_time = *localtime(&yesterdayTimet);
					auto year = yesterday_time.tm_year + 1900;
					auto month = yesterday_time.tm_mon + 1;
					auto day = yesterday_time.tm_mday;
					_tradingDay = year * 10000 + month * 100 + day;
				}
			}
		}
		LOG4CPLUS_INFO(_logger, "当前交易日:" << _tradingDay);

		setupMessageProcessor();
		setupInitialValues();
		downloadInstrumentsOnline();
		if (!refresh())
        {
		    LOG4CPLUS_FATAL(_logger, "合约信息获取错误");
			cout << "合约信息获取错误" << endl;
            return false;
        }

		startPublish();

		// 发送合约状态请求(使用tcpshm需要额外请求合约状态信息)
		for (std::map<PlatformId, IPlatformService*>::iterator it = _platformServices.begin(); it != _platformServices.end(); ++it) {
			if (it->second->_isTcpshm) {
				LOG4CPLUS_INFO(_logger, "开始通过柜台" << PLATFORM_IDS[(int)it->first] << "查询所有合约状态！");
				if (!it->second->queryInstrumentsStatus()) {
					LOG4CPLUS_FATAL(_logger, "Query instrument status error");
					return false;
				}
			}
		}

        setSeatIndex();
        setIsMM();

        recalcTotalCancleCount();

		return true;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "初始化Instrument Manager失败！");
		return false;
	}
}

void InstrumentManager::setupInitialValues()
{
	_numOfInstruments = 0;
	for (int i = 0; i < MAX_INSTRUMENT_NUM; ++i)
	{
		auto instrument = _instruments[i];

		instrument.instrumentId[0] = '\0';
		instrument.instrumentName[0] = '\0';
		instrument.refInstrumentId[0] = '\0';
		instrument.underlyingId[0] = '\0';
		instrument.platformService = nullptr;
		instrument.targetPosition = 0;
		instrument.totalLongPosition = 0;
		instrument.totalShortPosition = 0;
		instrument.todayLongPosition = 0;
		instrument.todayShortPosition = 0;

		instrument.totalClosableLongPosition = 0;
		instrument.totalClosableShortPosition = 0;
		instrument.todayClosableLongPosition = 0;
		instrument.todayClosableShortPosition = 0;
		for (int j = 0; j < MAX_LEVEL; j++)
		{
			instrument.pStrategy[j] = nullptr;
			instrument.maxRetries[j] = 50;
			instrument.retries[j] = 0;
			instrument.bidSideTradingFlag[j] = 1;
			instrument.askSideTradingFlag[j] = 1;

			instrument.askSideTradesAllowed[j] = 10;
			instrument.bidSideTradesAllowed[j] = 10;
			instrument.askSideTradesAutoClearAllowed[j] = 1000000000;
			instrument.bidSideTradesAutoClearAllowed[j] = 1000000000;
			instrument.askSideStatus[j] = READY;
			instrument.bidSideStatus[j] = READY;

			instrument.quoteStatus[j] = READY;
			instrument.askSideTraded[j] = 0;
			instrument.bidSideTraded[j] = 0;
			instrument.askSideTradedToClear[j] = 0;
			instrument.bidSideTradedToClear[j] = 0;

			instrument.bidInternalId[j] = 0;
			instrument.askInternalId[j] = 0;
			instrument.internalId[j] = 0;
			instrument.lots[j] = 0;
			instrument.volatilityBidSpread[j] = 0;
			instrument.volatilityAskSpread[j] = 0;
			instrument.baseBidSpread[j] = 0;
			instrument.baseAskSpread[j] = 0;
		}
		instrument.theoreticalVolatility = NAN;
		instrument.hedgeVolatility = NAN;
		instrument.hedgeVolFlag = true;
		instrument.bidOffset = 0;
		instrument.askOffset = 0;

		instrument.callPutMapIndex = -1;
		instrument.preclosePrice = NAN;
		instrument.presettlePrice = NAN;
		instrument.strike = 0;
		instrument.isCall = CALL;
		instrument.instrumentMultiplier = 0;
		instrument.minimumTick = 0.0;
		instrument.theta = 0;
		instrument.vega = 0;
		instrument.skewCashGamma = 0;
		instrument.delta = 0;
	}
}

void InstrumentManager::downloadInstruments(InstrumentFilteringCondition condition_)
{
	// 1. 初始化Instrument数组，HashTable与size
	// 2. 从数据库读取所有合约
	// 3. 通过入参条件从柜台下载合约，再对数据库已有的合约做更新与指定柜台，对数据库没有的合约插入
	// 4. 生成hash table
	try
	{
		DatabaseManager::getInstance().activateInstruments(condition_);
		refresh();
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败！");
		throw InternalErrorCode::INSTRUMENT_FILTERING_ERROR;
	}
}

void InstrumentManager::downloadInstrumentsOnline()
{
	std::vector<Instrument> instruments;
	for (std::map<PlatformId, IPlatformService*>::iterator it = _platformServices.begin(); it != _platformServices.end(); ++it)
	{
		int retry = 1;
		while (retry++ <= MAX_QUERY_RETRIES)
		{
			try
			{
				LOG4CPLUS_INFO(_logger, "开始通过柜台" << PLATFORM_IDS[(int)it->first] << "查询所有合约！");
				instruments = it->second->queryInstruments();
				LOG4CPLUS_INFO(_logger, "通过柜台" << PLATFORM_IDS[(int)it->first] << "查询得到了" << instruments.size() << "个合约！");
				break;
			}
			catch (InternalErrorCode e)
			{
				LOG4CPLUS_ERROR(_logger, "查询合约时出错！InteralErrorCode=" << e << "！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
			}
			catch (const exception& e)
			{
				LOG4CPLUS_ERROR(_logger, "查询合约时出错！原因：" << e.what() << "！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
			}
			catch (...)
			{
				LOG4CPLUS_ERROR(_logger, "查询合约时出错！原因未知！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
			}
		}
		if (retry > MAX_QUERY_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger, "查询合约时出错！超过最大重试次数:" << MAX_QUERY_RETRIES << "，放弃！");
		    throw InternalErrorCode::INSTRUMENT_INITIALIZATION_ERROR;
        }

		if (RISK_FUTURE_MODE)
		{
			// 期货模式
			checkFutureExpdateChangeAndModify(instruments);
		}
		else
		{
			// 期权模式
			// 校验期权到期时间是否发生变化
			checkOptionExpdateChangeAndModify(instruments);
			// 校验期权到期时间是否发生变化
		}

		LOG4CPLUS_INFO(_logger, "开始刷新数据库合约列表……");
		if (!DatabaseManager::getInstance().syncInsertOrUpdateInstrumentBaseInfo(instruments))
		{
			LOG4CPLUS_ERROR(_logger, "下载合约到数据库失败！");
			throw InternalErrorCode::INSTRUMENT_FILTERING_INSERT_DB_FAILURE;
		}
	}
}

void InstrumentManager::checkOptionExpdateChangeAndModify(std::vector<Instrument> const& instruments_)
{
	auto baseInfos = DatabaseManager::getInstance().queryAllInstrumentsBaseinfo();

	// instruments_ 保存的是新查询到的信息

	// baseInfos 是数据库中旧的信息

	std::map<std::string, int64_t> insExpdate;

	for (auto& v : baseInfos)
	{
		if (v.kind == "Call" || v.kind == "Put")
		{
			insExpdate[v.instrumentid] = v.expiryDate;
		}
	}

	// insExpdate存储的是旧的期权的到期时间的信息

	for (auto &i : instruments_)
	{
		auto newexp = expiryDateToLong(i.expDate);
		std::string id = i.instrumentId;
		std::string underlying = i.underlyingId;
		if (i.isCall == CALL || i.isCall == PUT)
		{
			if (insExpdate.find(id) == insExpdate.end()) continue;
			auto oldexp = insExpdate[id];

			if (newexp != oldexp)
			{
				ExpDateChangeInfo e;
				e.oldExp = oldexp;
				e.underlyingId = underlying;
				_expiryChange[e] = newexp;
			}
		}
	}

	for (auto &o : _expiryChange)
	{
		LOG4CPLUS_INFO(_logger, "expiry expdate change ,underlying id=" << o.first.underlyingId << ", old expdate is:" << longToExpiryDate(o.first.oldExp)
			<< ", new expdate is:" << longToExpiryDate(o.second));
	}

	// 更新期限
	DatabaseManager::getInstance().updateExpiryExpdateInfo(_expiryChange);

	// 更新曲线
	DatabaseManager::getInstance().updateCurveExpdateInfo(_expiryChange);
}

void InstrumentManager::checkFutureExpdateChangeAndModify(std::vector<Instrument> const& instruments_)
{
	auto baseInfos = DatabaseManager::getInstance().queryAllInstrumentsBaseinfo();

	// instruments_ 保存的是新查询到的信息

	// baseInfos 是数据库中旧的信息

	std::map<std::string, int64_t> insExpdate;

	for (auto& v : baseInfos)
	{
		// 只收集期货合约的信息
		if (v.kind == "NA")
		{
			insExpdate[v.instrumentid] = v.expiryDate;
		}
	}

	// insExpdate存储的是旧的期权的到期时间的信息

	// instruments_存储的是从柜台查询的新的到期时间的信息
	for (auto &i : instruments_)
	{
		auto newexp = expiryDateToLong(i.expDate);
		std::string id = i.instrumentId;
		std::string underlying = i.underlyingId;
		// 非期权合约
		if (i.isCall == NOT_APPLICABLE)
		{
			if (insExpdate.find(id) == insExpdate.end()) continue;
			auto oldexp = insExpdate[id];

			if (newexp != oldexp)
			{
				ExpDateChangeInfo e;
				e.oldExp = oldexp;
				e.underlyingId = underlying;
				_expiryChange[e] = newexp;
			}
		}
	}

	for (auto &o : _expiryChange)
	{
		LOG4CPLUS_INFO(_logger, "expiry expdate change ,underlying id=" << o.first.underlyingId << ", old expdate is:" << longToExpiryDate(o.first.oldExp)
			<< ", new expdate is:" << longToExpiryDate(o.second));
	}

	// 更新期限
	DatabaseManager::getInstance().updateExpiryExpdateInfo(_expiryChange);

}

bool InstrumentManager::refresh()
{
	vector<DatabaseInstrument> dbInstruments;
	auto ret = DatabaseManager::getInstance().queryAllInstruments(dbInstruments);
    // 数据库无法查询合约
    if (!ret)
    {
        return false;
    }

	if (RISK_FUTURE_MODE)
	{
		// 期货做市
		regenerateFuture(dbInstruments);
	}
	else
	{
		// 期权做市
		regenerateOption(dbInstruments);
	}

	LOG4CPLUS_INFO(_logger, "刷新内存及数据库合约列表完成！");
    return true;
}

// 设置期货合约isMM字段，当合约到期前一个月的9号，强制将isMM设置为false
int InstrumentManager::setIsMM()
{
    typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;

    time_t nowTime;
    time(&nowTime);
    struct tm* p = localtime(&nowTime);
	auto nowDate = ExpiryDateType{ date::year(p->tm_year + 1900) / date::month(p->tm_mon + 1) / date::day(p->tm_mday)};
    auto nowDays = floor<days>(nowDate);
    year_month_day nowYmd{nowDays};

    for (int index = 0; index < _numOfInstruments; ++index)
    {
        auto& instrument = _instruments[index];
        if (instrument.instrumentType == InstrumentType::Futures)
        {
            auto datedays = floor<days>(instrument.expDate);
            year_month_day insYmd{datedays};

            bool isForce = false;
            // 同一年
            if (insYmd.year() == nowYmd.year())
            {
                // 合约月份比当前月份大一月
                if (insYmd.month() > nowYmd.month() && insYmd.month() - nowYmd.month() == date::months(1))
                {
                    // 9号以后强制改isMM为false
                    if (nowYmd.day() >= date::day(STOP_MM_DAY) && instrument.isMM)
                    {
                        instrument.isMM = false;
                        isForce = true;
                        LOG4CPLUS_WARN(_logger, "强制修改isMM, instrumentId:" << instrument.instrumentId << " expDate:" << insYmd.year() << insYmd.month() << insYmd.day() << " isMM:" << instrument.isMM);
                    }
                }
                // 合约月份小于当前月份
                else if (insYmd.month() <= nowYmd.month() && instrument.isMM)
                {
                    instrument.isMM = false;
                    isForce = true;
                    LOG4CPLUS_WARN(_logger, "强制修改isMM, instrumentId:" << instrument.instrumentId << " expDate:" << insYmd.year() << insYmd.month() << insYmd.day() << " isMM:" << instrument.isMM);
                }
            }
            else if (insYmd.year() < nowYmd.year() && instrument.isMM)
            {
                instrument.isMM = false;
                isForce = true;
                LOG4CPLUS_WARN(_logger, "强制修改isMM, instrumentId:" << instrument.instrumentId << " expDate:" << insYmd.year() << insYmd.month() << insYmd.day() << " isMM:" << instrument.isMM);
            }
            // 合约年份比当前年份多一年
            else if (insYmd.year() - nowYmd.year() == date::years(1))
            {
                if (insYmd.month() == date::month(1) && nowYmd.month() == date::month(12))
                {
                    // 9号以后强制改isMM为false
                    if (nowYmd.day() >= date::day(STOP_MM_DAY) && instrument.isMM)
                    {
                        instrument.isMM = false;
                        isForce = true;
                        LOG4CPLUS_WARN(_logger, "强制修改isMM, instrumentId:" << instrument.instrumentId << " expDate:" << insYmd.year() << insYmd.month() << insYmd.day() << " isMM:" << instrument.isMM);
                    }
                }
            }

            if (isForce)
            {
                AbnormalPb pbMessage;
                pbMessage.set_instrumentid(instrument.instrumentId);
                pbMessage.set_time(getNowTimeNs()); // uint64_t nanosecond
                pbMessage.set_level(-1);
                pbMessage.set_abnormal_info("强制修改isMM为false");

                string text;
                if (pbMessage.SerializeToString(&text))
                {
                    _isMMAbnormalVec.push_back(text);
                }
                else
                {
                    LOG4CPLUS_ERROR(_logger, "强制修改isMM信息insert错误:" << pbMessage.ShortDebugString());
                }

                // publish to client
                InstrumentMessage instrumentMessage;
                instrumentMessage.set_is_mm(instrument.isMM);
                instrumentMessage.set_instrument_id(instrument.instrumentId);

                InstrumentMessagePack instrumentMessagePack;
                auto newInstrument = instrumentMessagePack.add_instrument();
                *newInstrument = instrumentMessage;
                if (instrumentMessagePack.instrument_size() > 0)
                {
                    string text;
                    if (instrumentMessagePack.SerializeToString(&text))
                    {
                        unique_ptr<TextMessage> diffMessage(_session->createTextMessage());
                        diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
                        diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
                        diffMessage->setText(text);
                        _producer->send(_destinationS2C.get(), diffMessage.get());
                        LOG4CPLUS_INFO(_logger, "Publish Update Message for isMM, ins:" << instrument.instrumentId << "[" << instrumentMessagePack.ShortDebugString() << "]");
                    }
                }

				DatabaseManager::getInstance().updateInstrument(instrument);
            }
        }
    }

    return 0;
}

// set交易所席位索引，目前用于郑商所v10
int InstrumentManager::setSeatIndex()
{
    using namespace configuru;
    auto config = parse_file("config.json", FORGIVING);
    for (int i = 0; i < _numOfInstruments; ++i)
    {
		auto& instrument = _instruments[i];
        if (config.has_key("seat_index"))
        {
            auto& index_arr = config["seat_index"];
            bool isFind = false;
            for (const Config& element : index_arr.as_array())
            {
                int index = (int)element["index"];
                if (index < 0)
                {
                    index = 0;
                }
                if (element["scope"].is_array())
                {
                    for (const Config& scope_element : element["scope"].as_array())
                    {
                        if (std::string_view(instrument.instrumentId) == (string)scope_element ||
                            std::string_view(instrument.underlyingId) == (string)scope_element)
                        {
                            instrument.exchangeSeatIndex = index;
                            isFind = true;
                            continue;
                        }
                    }
                }
                else
                {
                    LOG4CPLUS_ERROR(_logger, "设置交易席位索引信息scope必须是数组形式");
                    continue;
                }
                if (isFind)
                {
                    break;
                }
            }
            LOG4CPLUS_WARN(_logger, "设置instrument: " << instrument.instrumentId << " seatIndex:" << instrument.exchangeSeatIndex);
        }
    }

    if (config.has_key("round_seat_index"))
    {
        auto& index_arr = config["round_seat_index"];
        for (const Config& element : index_arr.as_array())
        {
            auto index = (int)element;
            if (index < 0)
            {
                LOG4CPLUS_WARN(_logger, "设置轮询席位异常:" << index);
				cout << "设置轮询席位异常:" << index << endl;
            }
            else
            {
                SEAT_VEC.push_back(index);
                LOG4CPLUS_WARN(_logger, "设置轮询席位:" << index);
				cout << "设置轮询席位:" << index << endl;
            }
        }
    }
    return 0;
}

bool recalcTotalCancleCount()
{
	for (int i = 0; i < _numOfInstruments; ++i)
	{
		auto& instrument = _instruments[i];
		auto totalCancelCountMap = instrument.platformService->getTotalCancelCount();
        auto iter = totalCancelCountMap.find(instrument.instrumentId);
        if (iter != _totalCancelCountMap.end())
        {
            auto platformTotalCancelCount = iter->second;
            if (platformTotalCancelCount > instrument.totalCancelCount)
            {
                LOG4CPLUS_WARN(_logger, "old totalCancelCount:" << instrument.totalCancelCount
                        << " new totalCancelCount:" << platformTotalCancelCount);
                instrument.totalCancelCount = platformTotalCancelCount;
                // TODO push abnormal info to client
            }
        }
    }
            
    return true;
}

// 先只考虑期权做市
void InstrumentManager::regenerateOption(std::vector<DatabaseInstrument> const& instruments_)
{
	using CallPutMapKey = std::tuple<PlatformId, ExchangeId, std::string, ExpiryDateType, PriceType, int>;

	LOG4CPLUS_INFO(_logger, "开始更新内存期限列表……");

	// dev新增
	std::vector<Instrument*> pNewInstrumentsBuffer;
	std::vector<Expiry*> pNewExpiriesBuffer;
	std::vector<BaseInfo*> pNewBaseInfoBuffer;

	for (DatabaseExpiry const& dbExpiry : DatabaseManager::getInstance().queryAllExpiriesDev())
	{
		ExpiryKey expiryKey;
		expiryKey.first = dbExpiry.productId;
		expiryKey.second = longToExpiryDate(dbExpiry.expDate);
		if (auto it = _expiryHash.find(expiryKey); it == _expiryHash.end())
		{
			Expiry* pExpiry = &_expiries[_numOfExpiries];
			pExpiry->exchangeId = static_cast<ExchangeId>(dbExpiry.exchangeId);

			pExpiry->expDate = expiryKey.second;

			pExpiry->daysToExpiry = OptionPricingUtility::daysToExpiryDate(pExpiry);
			OptionPricingUtility::setT(pExpiry);

			pExpiry->baseInstrumentMultiplier = dbExpiry.baseInstrumentMultiplier;
			strcpy(pExpiry->baseInstrumentId, dbExpiry.baseInstrumentId.c_str());
			//dev适配新增
			strcpy(pExpiry->originBaseFutureInstrumentId, dbExpiry.originBaseFutureInstrumentId.c_str());
			//dev适配新增end
			strcpy(pExpiry->productId, dbExpiry.productId.c_str());
			strcpy(pExpiry->underlyingId, dbExpiry.underlyingId.c_str());
			pExpiry->interestRate = dbExpiry.interestRate;
			pExpiry->quoteFlag = dbExpiry.quoteFlag;
			pExpiry->respondFlag = dbExpiry.respondFlag;
			pExpiry->hitFlag = dbExpiry.hitFlag;

			pExpiry->optionPricingModel = static_cast<OptionPricingModel>(dbExpiry.optionPricingModel);
			pExpiry->obligatedResponseSec = std::chrono::seconds{dbExpiry.obligatedResponseSec};
			pExpiry->maxResponseDelaySec = std::chrono::seconds{dbExpiry.maxResponseDelaySec};

			pExpiry->baseOffset = dbExpiry.baseOffset;
			pExpiry->baseAdjustment = dbExpiry.baseAdjustment;
			pExpiry->theoreticalPrice = dbExpiry.theoreticalPrice;

			// 如果从数据库中取出的理论价为0 实际为无效值 设置为NAN
			if (pExpiry->theoreticalPrice == 0)
			{
				pExpiry->theoreticalPrice = NAN;
			}

			pExpiry->futureHedgeIntercept = dbExpiry.futureHedgeIntercept;
			pExpiry->futureHedgeSlope = dbExpiry.futureHedgeSlope;
			pExpiry->futureHedgeMargin = dbExpiry.futureHedgeMargin;
			pExpiry->futureHedgeMaxPosition = dbExpiry.futureHedgeMaxPosition;
			pExpiry->futureHedgeMinIntercept = dbExpiry.futureHedgeMinIntercept;

			pExpiry->baseSpread = dbExpiry.baseSpread;
			pExpiry->maxBasePenalty = dbExpiry.maxBasePenalty;
			pExpiry->maxBasePenaltyRisk = dbExpiry.maxBasePenaltyRisk;

			pExpiry->atmSpread = dbExpiry.atmSpread;
			pExpiry->maxAtmPenalty = dbExpiry.maxAtmPenalty;
			pExpiry->maxAtmPenaltyRisk = dbExpiry.maxAtmPenaltyRisk;

			pExpiry->skewSpread = dbExpiry.skewSpread;
			pExpiry->maxSkewPenalty = dbExpiry.maxSkewPenalty;
			pExpiry->maxSkewPenaltyRisk = dbExpiry.maxSkewPenaltyRisk;

			pExpiry->convexSpread = dbExpiry.convexSpread;
			pExpiry->maxConvexPenalty = dbExpiry.maxConvexPenalty;
			pExpiry->maxConvexPenaltyRisk = dbExpiry.maxConvexPenaltyRisk;

			pExpiry->slopeSpread = dbExpiry.slopeSpread;
			pExpiry->maxSlopePenalty = dbExpiry.maxSlopePenalty;
			pExpiry->maxSlopePenaltyRisk = dbExpiry.maxSlopePenaltyRisk;

			pExpiry->spread = dbExpiry.spread;
			pExpiry->baseOffsetCycle = dbExpiry.baseOffsetCycle;

			pExpiry->targetDelta = dbExpiry.targetDelta;
			pExpiry->targetAtmSensi = dbExpiry.targetAtmSensi;
			pExpiry->targetSkewSensi = dbExpiry.targetSkewSensi;
			pExpiry->targetConvexSensi = dbExpiry.targetConvexSensi;
			pExpiry->targetPslopeSensi = dbExpiry.targetPslopeSensi;
			pExpiry->targetCslopeSensi = dbExpiry.targetCslopeSensi;

			pExpiry->quoteMultiplier = dbExpiry.quoteMultiplier;
			pExpiry->hitMultiplier = dbExpiry.hitMultiplier;
			pExpiry->dimingMultiplier = dbExpiry.dimingMultiplier;
			pExpiry->volPanicMultiplier = dbExpiry.volPanicMultiplier;
			pExpiry->validBaseSpreadRatio = dbExpiry.validBaseSpreadRatio;
			pExpiry->forwardVolumeThreshold = dbExpiry.forwardVolumeThreshold;
			// 迁移旧期限
			pExpiry->minTickMultiplier = dbExpiry.minTickMultiplier;
			// 迁移旧期限end
			// 贝叶斯迁移字段
			pExpiry->obligationLots = dbExpiry.obligationLots;
			pExpiry->responseDelaySec = dbExpiry.responseDelaySec;
			pExpiry->maxSpreadAlpha = dbExpiry.maxSpreadAlpha;
			// 贝叶斯迁移字段end
			pExpiry->futureHedgeFlag = dbExpiry.futureHedgeFlag;
			pExpiry->dimingFlag = dbExpiry.dimingFlag;
			pExpiry->isMainExpiry = dbExpiry.isMainExpiry;
			// 回应询价迭代
			pExpiry->quoteAllowExcMaxFlag = dbExpiry.quoteAllowExcMaxFlag;
			pExpiry->quoteAloneFlag = dbExpiry.quoteAloneFlag;
			// 回应询价迭代 end
			pExpiry->impliedVolVolumeThreshold = dbExpiry.impliedVolVolumeThreshold;
			++_numOfExpiries;
			_expiryHash[make_pair(pExpiry->productId, pExpiry->expDate)] = pExpiry;
			pNewExpiriesBuffer.push_back(pExpiry);
		}
	}

	// dev新增end
	LOG4CPLUS_INFO(_logger, "开始更新内存合约列表……");
	std::map<CallPutMapKey, std::vector<int>> callPutMap;
	for (DatabaseInstrument const& dbInstrument : instruments_)
	{
		unique_lock<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
		auto it = INSTRUMENT_HASH_TABLE.find(dbInstrument.instrumentId);
		if (it == INSTRUMENT_HASH_TABLE.end())
		{
			auto it = _deletedInstrumentMap.find(dbInstrument.instrumentId);
			if (it != _deletedInstrumentMap.end())
			{
				auto& instrument = _instruments[it->second];
				instrument.isDeleted = false;
				INSTRUMENT_HASH_TABLE[it->first] = it->second;
				_deletedInstrumentMap.erase(it);
				// 商品目前还是保留行情订阅的功能
				MarketDataService::getInstance().onAddInstrument(instrument);
				instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
				checkTradingDay(instrument);

				publishNewInstrument(instrument);
				pNewInstrumentsBuffer.push_back(&instrument);
			}
			else
			{
				Instrument& instrument = _instruments[_numOfInstruments];
				translateToInstrument(dbInstrument, instrument);
				CallPutMapKey key{ instrument.platformId, instrument.exchangeId, instrument.underlyingId, instrument.expDate, instrument.strike, instrument.instrumentMultiplier };
				std::vector<int>& v = callPutMap[key];
				v.push_back(_numOfInstruments);
				instrument.instrumentIndex = _numOfInstruments;

				auto it = _platformServices.find(instrument.platformId);
				if (it != _platformServices.end())
				{
					instrument.platformService = it->second;
					instrument.exchangeInstrumentIndex = instrument.platformService->getExchangeInstrumentIndex(string(instrument.instrumentId));
					if (YD_TRADE_API_AVAILABLE_FLAG)
					{
						// 易达同步交易所状态时，没有给出合约信息，导致启动omm时MarketDataService::getInstance().setTradingStatus失效
						instrument.tradingStatus = instrument.platformService->getTradingStatus(instrument);
					}
				}
				INSTRUMENT_HASH_TABLE[instrument.instrumentId] = _numOfInstruments++;
				if (!YD_TRADE_API_AVAILABLE_FLAG)
				{
					instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
				}
				// 商品目前还是保留行情订阅的功能
				MarketDataService::getInstance().onAddInstrument(instrument);
				checkTradingDay(instrument);

				LOG4CPLUS_DEBUG(_logger, "Size is:" << _numOfInstruments << ", New Instrument is " << toString(instrument));

				// dev新增 productId的处理
				smatch m;
				std::string id = instrument.instrumentId;
				regex_search(id, m, _underlyingAssetRegex);
				
				if (m[1].length() != 0)
				{
					STRCPY(instrument.productId, m[1].str().c_str());
				}
				if (m[0].length() != 0)
				{
					STRCPY(instrument.originBaseInstrumentId, m[0].str().c_str());
				}

				// dev新增end

				// 移动位置 需要先设置productid 再进行发布
				publishNewInstrument(instrument);
				// 移动位置 需要先设置productid 再进行发布 end
				pNewInstrumentsBuffer.push_back(&instrument);
			}
		}
		else
		{
			auto& currentInstrument = _instruments[it->second];
			if (dbInstrument.platformId == currentInstrument.platformId && static_cast<ExchangeId>(stoi(dbInstrument.exchangeId)) == currentInstrument.exchangeId)
			{
				currentInstrument.isDeleted = false;
				checkTradingDay(currentInstrument);
			}
			else
			{
				LOG4CPLUS_WARN(_logger, "Instrument[" << dbInstrument.instrumentId << "] already exists...");
			}
		}
	}
	LOG4CPLUS_INFO(_logger, "内存合约列表更新完成！");

	// callput map begin
	LOG4CPLUS_INFO(_logger, "开始构造Call-put Map……");
	for (auto it = callPutMap.begin(); it != callPutMap.end(); it++)
	{
		auto key = (*it).first;
		std::vector<int>& value = (*it).second;
		if (get<4>(key) > 0 && value.size() == 2)
		{
			_instruments[value[0]].callPutMapIndex = value[1];
			_instruments[value[1]].callPutMapIndex = value[0];
			_instruments[value[0]].pPairInstrument = &_instruments[value[1]];
			_instruments[value[1]].pPairInstrument = &_instruments[value[0]];
		}
		else
		{
			stringstream ss;
			ss << std::endl;
			for (size_t j = 0; j < value.size(); j++)
			{
				Instrument& p = _instruments[value[j]];
				ss << (p.isCall ? "CALL" : "PUT") << "-" << p.strike << "-" << p.instrumentId << "-" << p.expDate << "]" << std::endl;
			}
		}
	}
	LOG4CPLUS_INFO(_logger, "Call-put Map构造完成！");
	// callput map end

	// dev 新增 begin
	LOG4CPLUS_INFO(_logger, "Start initiliazing base instrument for expiry");

	// 检查期权合约对应的期限是否存在 如果不存在构建新期限结构
	for (int i = 0; i < _numOfInstruments; ++i)
	{
		auto& instrument = _instruments[i];
		switch(instrument.instrumentType)
		{
			case InstrumentType::Options:
				if (auto it = _expiryHash.find(make_pair(instrument.productId, instrument.expDate)); it == _expiryHash.end())
				{
					Expiry* pExpiry = &_expiries[_numOfExpiries];
					pExpiry->exchangeId = instrument.exchangeId;
					strcpy(pExpiry->underlyingId, instrument.underlyingId);
					strcpy(pExpiry->productId, instrument.productId);
					//dev适配新增
					strcpy(pExpiry->originBaseFutureInstrumentId, instrument.originBaseInstrumentId);
					//dev适配新增end
					pExpiry->expDate = instrument.expDate;
					pExpiry->daysToExpiry = OptionPricingUtility::daysToExpiryDate(pExpiry);
					pExpiry->minTickMultiplier = instrument.minimumTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);

					OptionPricingUtility::setT(pExpiry);
					++_numOfExpiries;
					_expiryHash[make_pair(pExpiry->productId, pExpiry->expDate)] = pExpiry;
					DatabaseManager::getInstance().upsertExpiry(pExpiry);
					pNewExpiriesBuffer.push_back(pExpiry);
				}
				break;
			default:
				break;
		}
	}
	// 检查期权合约对应的期限是否存在 如果不存在构建新期限结构 end

	// 使用期权构建期限已经完成 从数据库中读取期限也已经完成
	// 需要给合约的pExpiry进行赋值 另外期权对的配置也在这个阶段完成
	// 该期限对应的期货 也在这个阶段完成配置
	for (int i = 0; i < _numOfInstruments; ++i)
	{
		auto& instrument = _instruments[i];
		switch(instrument.instrumentType)
		{
			case InstrumentType::Options:
				if (auto it = _expiryHash.find(make_pair(instrument.productId, instrument.expDate)); it != _expiryHash.end())
				{
					Expiry* pExpiry = it->second;
					pExpiry->optionsInstruments.push_back(&instrument);
					instrument.pExpiry = pExpiry;
					switch(instrument.isCall)
					{
						case CALL:
							pExpiry->instrumentPairByStrike[instrument.strike].pCall = &instrument;
							break;
						case PUT:
							pExpiry->instrumentPairByStrike[instrument.strike].pPut = &instrument;
							break;
						default:
							break;
					}
				}
				break;
			case InstrumentType::Futures:
				for (auto e : _expiryHash)
				{
					Expiry* pExpiry = e.second;
					if (strcmp(pExpiry->originBaseFutureInstrumentId, instrument.originBaseInstrumentId) == 0)
					{
						pExpiry->pFutureInstrument = &instrument;
						pExpiry->expDateFuture = instrument.expDate;
						instrument.pExpiry = pExpiry;
						DatabaseManager::getInstance().upsertExpiry(pExpiry);
						break;
					}
				}
				break;
			default:
				break;
		}
	}
	_isReady = true;

	// 查询所有的baseinfo
	for (auto const& dbBaseInfo : DatabaseManager::getInstance().queryAllBaseInfo())
	{
		auto pInstrument = getInstrument(dbBaseInfo.instrumentId);
		if (pInstrument && !pInstrument->pBaseInfo)
		{
			BaseInfo& baseInfo = _baseInfo[_numOfBaseInfo++];
			baseInfo.pInstrument = pInstrument;
			baseInfo.dynamicBaseRefWindow = dbBaseInfo.dynamicBaseRefWindow;
			baseInfo.dynamicBaseAlpha = dbBaseInfo.dynamicBaseAlpha;
			baseInfo.dynamicBaseBeta = dbBaseInfo.dynamicBaseBeta;
			baseInfo.dynamicBaseWeight = dbBaseInfo.dynamicBaseWeight;
			baseInfo.dynamicBaseMinVolume = dbBaseInfo.dynamicBaseMinVolume;
			baseInfo.spreadAdjust = dbBaseInfo.spreadAdjust;
			baseInfo.maxBasePenalty = dbBaseInfo.maxBasePenalty;
			baseInfo.maxBasePenaltyRisk = dbBaseInfo.maxBasePenaltyRisk;
			baseInfo.priceReturnStd = dbBaseInfo.priceReturnStd;
			pInstrument->pBaseInfo = &baseInfo;
			newBaseInfoMessageChannel.write(
				[&baseInfo](NewBaseInfoMessage& newBaseInfo)
				{
				newBaseInfo.pBaseInfo = &baseInfo;
				}
				);
		}
	}

	for (int i = 0; i < _numOfExpiries; ++i)
	{
		Expiry* pExpiry = &_expiries[i];
		auto pBaseInstrument = getInstrument(pExpiry->baseInstrumentId);
		if (pBaseInstrument)
		{
			if (!pBaseInstrument->pBaseInfo)
			{
				BaseInfo& baseInfo = _baseInfo[_numOfBaseInfo++];
				baseInfo.pInstrument = pBaseInstrument;
				pBaseInstrument->pBaseInfo = &baseInfo;
				publishNewBaseInfo(baseInfo);
				DatabaseManager::getInstance().upsertBaseInfo(&baseInfo);
			}
		}
		pExpiry->pBaseInstrument = pBaseInstrument;
	}
	LOG4CPLUS_INFO(_logger, "Finish initializing base instrument");

	for (auto pNewExpiry : pNewExpiriesBuffer)
	{
		publishNewExpiry(*pNewExpiry);
		newExpiryMessageChannel.write(
				[pNewExpiry](NewExpiryMessage& newExpiry)
				{
					newExpiry.pExpiry = pNewExpiry;
				}
				);
	}

	for (auto pNewInstrument : pNewInstrumentsBuffer)
	{
		newInstrumentMessageChannel.write(
				[pNewInstrument](NewInstrumentMessage& newInstrument)
				{
					newInstrument.pInstrument = pNewInstrument;
				}
				);
	}
}

void InstrumentManager::regenerateFuture(std::vector<DatabaseInstrument> const& instruments_)
{
	// 平台id 交易所id underlyingId 到期时间 行权价 乘数
	using CallPutMapKey = std::tuple<PlatformId, ExchangeId, std::string, ExpiryDateType, PriceType, int>;
	LOG4CPLUS_INFO(_logger, "开始更新内存期限列表……");
	std::vector<Instrument*> pNewInstrumentsBuffer;

	for (DatabaseExpiry const& dbExpiry : DatabaseManager::getInstance().queryAllExpiriesDev())
	{
		ExpiryKey expiryKey;
		// 期限的构建不考虑平台id属性
		expiryKey.first = dbExpiry.productId;
		expiryKey.second = longToExpiryDate(dbExpiry.expDate);

		if (auto it = _expiryHash.find(expiryKey); it == _expiryHash.end())
		{
			Expiry* pExpiry = &_expiries[_numOfExpiries];
			pExpiry->exchangeId = static_cast<ExchangeId>(dbExpiry.exchangeId);
			pExpiry->expDate = expiryKey.second;

			pExpiry->daysToExpiry = OptionPricingUtility::daysToExpiryDate(pExpiry);

			pExpiry->baseInstrumentMultiplier = dbExpiry.baseInstrumentMultiplier;
			strcpy(pExpiry->baseInstrumentId, dbExpiry.baseInstrumentId.c_str());
			strcpy(pExpiry->originBaseFutureInstrumentId, dbExpiry.originBaseFutureInstrumentId.c_str());

			strcpy(pExpiry->productId, dbExpiry.productId.c_str());
			strcpy(pExpiry->underlyingId, dbExpiry.underlyingId.c_str());

			pExpiry->minTickMultiplier = dbExpiry.minTickMultiplier;

			pExpiry->baseOffset = dbExpiry.baseOffset;
			pExpiry->baseOffsetCycle = dbExpiry.baseOffsetCycle;

			// 对于期货来说 期限的理论价和中间价还没有使用

			++_numOfExpiries;
			_expiryHash[make_pair(pExpiry->productId, pExpiry->expDate)] = pExpiry;
		}
	}

	LOG4CPLUS_INFO(_logger, "开始更新内存合约列表……");
	// 合约内存列表是考虑平台id属性的
	std::map<CallPutMapKey, std::vector<int>> callPutMap;
	for (DatabaseInstrument const& dbInstrument : instruments_)
	{
		unique_lock<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
		auto it = INSTRUMENT_HASH_TABLE.find(dbInstrument.instrumentId);
		if (it == INSTRUMENT_HASH_TABLE.end())
		{
			auto it = _deletedInstrumentMap.find(dbInstrument.instrumentId);
			if (it != _deletedInstrumentMap.end())
			{
				auto& instrument = _instruments[it->second];
				instrument.isDeleted = false;
				INSTRUMENT_HASH_TABLE[it->first] = it->second;
				_deletedInstrumentMap.erase(it);
				MarketDataService::getInstance().onAddInstrument(instrument);
				instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
				checkTradingDay(instrument);

				publishNewInstrument(instrument);
				pNewInstrumentsBuffer.push_back(&instrument);
			}
			else
			{
				Instrument& instrument = _instruments[_numOfInstruments];
				translateToInstrument(dbInstrument, instrument);
				// 对于期货做市 不需要这么多信息来构建key todo
				CallPutMapKey key{ instrument.platformId, instrument.exchangeId, instrument.underlyingId, instrument.expDate, instrument.strike, instrument.instrumentMultiplier };

				std::vector<int>& v = callPutMap[key];
				v.push_back(_numOfInstruments);
				instrument.instrumentIndex = _numOfInstruments;

				auto it = _platformServices.find(instrument.platformId);
				if (it != _platformServices.end())
				{
					instrument.platformService = it->second;
					instrument.exchangeInstrumentIndex = instrument.platformService->getExchangeInstrumentIndex(string(instrument.instrumentId));
					if (YD_TRADE_API_AVAILABLE_FLAG)
					{
						// 易达同步交易所状态时，没有给出合约信息，导致启动omm时MarketDataService::getInstance().setTradingStatus失效
						instrument.tradingStatus = instrument.platformService->getTradingStatus(instrument);
					}
				}

				INSTRUMENT_HASH_TABLE[instrument.instrumentId] = _numOfInstruments++;

				if (!YD_TRADE_API_AVAILABLE_FLAG)
				{
					instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
				}
				MarketDataService::getInstance().onAddInstrument(instrument);
				checkTradingDay(instrument);

				LOG4CPLUS_DEBUG(_logger, "Size is:" << _numOfInstruments << ", New Instrument is " << toString(instrument));

				// dev新增 productId的处理
				smatch m;
				std::string id = instrument.instrumentId;
				regex_search(id, m, _underlyingAssetRegex);
				
				if (m[1].length() != 0)
				{
					STRCPY(instrument.productId, m[1].str().c_str());
				}
				if (m[0].length() != 0)
				{
					STRCPY(instrument.originBaseInstrumentId, m[0].str().c_str());
				}

				// dev新增end

				// 移动位置 需要先设置productid 再进行发布
				publishNewInstrument(instrument);
				// 移动位置 需要先设置productid 再进行发布 end
				pNewInstrumentsBuffer.push_back(&instrument);
			}
		}
		else
		{
			auto& currentInstrument = _instruments[it->second];
			if (dbInstrument.platformId == currentInstrument.platformId && static_cast<ExchangeId>(stoi(dbInstrument.exchangeId)) == currentInstrument.exchangeId)
			{
				currentInstrument.isDeleted = false;
				checkTradingDay(currentInstrument);
			}
			else
			{
				LOG4CPLUS_WARN(_logger, "Instrument[" << dbInstrument.instrumentId << "] already exists...");
			}
		}
	}
	LOG4CPLUS_INFO(_logger, "内存合约列表更新完成！");

	// ref instrument begin
	// for (int i = 0; i < _numOfInstruments; ++i)
	// {
	// 	if (int refInstrumentIndex = hashInstrumentId(_instruments[i].refInstrumentId);
	// 		refInstrumentIndex >= 0)
	// 	{
	// 		if (auto pRefInstrument = &_instruments[refInstrumentIndex];
	// 			pRefInstrument->instrumentType == InstrumentType::Futures
	// 			&& strcmp(pRefInstrument->underlyingId, _instruments[i].underlyingId) == 0)
	// 		{
	// 			_instruments[i].pRefInstrument = pRefInstrument;
	// 		}
	// 		else
	// 		{
	// 			strcpy(_instruments[i].refInstrumentId, "");
	// 			_instruments[i].pRefInstrument = nullptr;
	// 		}
	// 	}
	// 	else
	// 	{
	// 		strcpy(_instruments[i].refInstrumentId, "");
	// 		_instruments[i].pRefInstrument = nullptr;
	// 	}
	// }
	// LOG4CPLUS_INFO(_logger, "Ref Instrument Pointer更新完成！");
	// ref instrument end

	// dev 新增 begin
	LOG4CPLUS_INFO(_logger, "Start initiliazing base instrument for expiry");

	// 使用期货合约构建期限结构
	for (int i = 0; i < _numOfInstruments; ++i)
	{
		auto& instrument = _instruments[i];
		switch(instrument.instrumentType)
		{
			case InstrumentType::Futures:
				// 使用合约的productid和到期时间作为判断key的标准
				if (auto it = _expiryHash.find(make_pair(instrument.productId, instrument.expDate)); it == _expiryHash.end())
				{
					Expiry* pExpiry = &_expiries[_numOfExpiries];
					pExpiry->exchangeId = instrument.exchangeId;
					strcpy(pExpiry->underlyingId, instrument.underlyingId);
					strcpy(pExpiry->productId, instrument.productId);
					//dev适配新增
					strcpy(pExpiry->originBaseFutureInstrumentId, instrument.originBaseInstrumentId);
					//dev适配新增end
					pExpiry->expDate = instrument.expDate;
					pExpiry->daysToExpiry = OptionPricingUtility::daysToExpiryDate(pExpiry);
					pExpiry->minTickMultiplier = instrument.minimumTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);

					// 直接更新期限对应的期货信息
					pExpiry->pFutureInstrument = &instrument;
					pExpiry->expDateFuture = instrument.expDate;
					instrument.pExpiry = pExpiry;

					++_numOfExpiries;
					_expiryHash[make_pair(pExpiry->productId, pExpiry->expDate)] = pExpiry;
					DatabaseManager::getInstance().upsertExpiry(pExpiry);
					publishNewExpiry(*pExpiry);
				}
				else
				{
					auto pExpiry = _expiryHash[make_pair(instrument.productId, instrument.expDate)];
					// 直接更新期限对应的期货信息
					pExpiry->pFutureInstrument = &instrument;
					pExpiry->expDateFuture = instrument.expDate;
					instrument.pExpiry = pExpiry;
					// 直接更新期限对应的期货信息 end
				}
				break;
			default:
				break;
		}
	}
	// 使用期货合约构建期限结构 end

	// 到这个阶段，所有的期限准备就绪
	// 这一段是不是就不用了
	// for (int i = 0; i < _numOfInstruments; ++i)
	// {
	//     auto& instrument = _instruments[i];
	//     switch(instrument.instrumentType)
	//     {
	//         case InstrumentType::Futures:
	// 			for (auto e : _expiryHash)
	// 			{
	// 				Expiry* pExpiry = e.second;
	// 				if (strcmp(pExpiry->originBaseFutureInstrumentId, instrument.originBaseInstrumentId) == 0)
	// 				{
	// 					pExpiry->pFutureInstrument = &instrument;
	// 					pExpiry->expDateFuture = instrument.expDate;
	// 					instrument.pExpiry = pExpiry;

	// 					DatabaseManager::getInstance().upsertExpiry(pExpiry);
	// 					break;
	// 				}
	// 			}
	//             break;
	//         default:
	//             break;
	//     }
	// }

	_isReady = true;

	// 查询所有的baseinfo
	for (auto const& dbBaseInfo : DatabaseManager::getInstance().queryAllBaseInfo())
	{
		auto pInstrument = getInstrument(dbBaseInfo.instrumentId);
		if (pInstrument && !pInstrument->pBaseInfo)
		{
			BaseInfo& baseInfo = _baseInfo[_numOfBaseInfo++];
			baseInfo.pInstrument = pInstrument;
			baseInfo.dynamicBaseRefWindow = dbBaseInfo.dynamicBaseRefWindow;
			baseInfo.dynamicBaseAlpha = dbBaseInfo.dynamicBaseAlpha;
			baseInfo.dynamicBaseBeta = dbBaseInfo.dynamicBaseBeta;
			baseInfo.dynamicBaseWeight = dbBaseInfo.dynamicBaseWeight;
			baseInfo.dynamicBaseMinVolume = dbBaseInfo.dynamicBaseMinVolume;
			baseInfo.spreadAdjust = dbBaseInfo.spreadAdjust;
			baseInfo.priceReturnStd = dbBaseInfo.priceReturnStd;
			pInstrument->pBaseInfo = &baseInfo;
		}
	}
	// 查询所有的baseinfo

	for (int i = 0; i < _numOfExpiries; ++i)
	{
		Expiry* pExpiry = &_expiries[i];
		auto pBaseInstrument = getInstrument(pExpiry->baseInstrumentId);
		if (pBaseInstrument)
		{
			if (!pBaseInstrument->pBaseInfo)
			{
				BaseInfo& baseInfo = _baseInfo[_numOfBaseInfo++];
				baseInfo.pInstrument = pBaseInstrument;
				pBaseInstrument->pBaseInfo = &baseInfo;
				publishNewBaseInfo(baseInfo);
				DatabaseManager::getInstance().upsertBaseInfo(&baseInfo);
			}
		}
		pExpiry->pBaseInstrument = pBaseInstrument;
	}
	LOG4CPLUS_INFO(_logger, "Finish initializing base instrument");
	// 设置pBaseInstrument end

	// 推送新的合约信息
	for (auto pNewInstrument : pNewInstrumentsBuffer)
	{
		newInstrumentMessageChannel.write(
				[pNewInstrument](NewInstrumentMessage& newInstrument)
				{
					newInstrument.pInstrument = pNewInstrument;
				}
				);
	}
	// 推送新的合约信息 end
}

void InstrumentManager::unregisterTradingPlatform(IPlatformService* pPlatformService_)
{
	if (pPlatformService_ != nullptr)
	{
		if (pPlatformService_->getPlatformId() == UNKNOWN_PLATFORM)
		{
			LOG4CPLUS_ERROR(_logger, "无法取消注册UNKNOWN的柜台服务！");
		}
		else
		{
			PlatformId platformId = pPlatformService_->getPlatformId();
			if (_platformServices.find(platformId) == _platformServices.end())
			{
				LOG4CPLUS_INFO(_logger, "无法取消注册" << PLATFORM_IDS[(int)pPlatformService_->getPlatformId()] << "柜台服务！因为内存中无此服务！");
			}
			else
			{
				_platformServices.erase(platformId);
				if (_isReady)
				{
					for (int i = 0; i < _numOfInstruments; i++)
					{
						if (_instruments[i].platformService->getPlatformId() == pPlatformService_->getPlatformId())
						{
							_instruments[i].platformService = nullptr;
							for (auto it = _platformServices.begin(); it != _platformServices.end(); ++it)
							{
								if (it->second->canHandle(_instruments[i]))
								{
									_instruments[i].platformService = it->second;
								}
							}
						}
					}
				}
				LOG4CPLUS_INFO(_logger, "已成功取消注册" << PLATFORM_IDS[(int)pPlatformService_->getPlatformId()] << "柜台服务！");
			}
		}
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "无法取消注册空的柜台服务！");
	}
}

void InstrumentManager::registerTradingPlatform(IPlatformService* pPlatformService_)
{
	if (pPlatformService_ != nullptr)
	{
		if (pPlatformService_->getPlatformId() == UNKNOWN_PLATFORM)
		{
			LOG4CPLUS_ERROR(_logger, "无法注册UNKNOWN的柜台服务！");
		}
		else
		{
			_platformServices[pPlatformService_->getPlatformId()] = pPlatformService_;
			if (_isReady)
			{
				for (int i = 0; i < _numOfInstruments; i++)
				{
					if (pPlatformService_->canHandle(_instruments[i])) _instruments[i].platformService = pPlatformService_;
				}
			}
			LOG4CPLUS_INFO(_logger, "已成功注册" << PLATFORM_IDS[(int)pPlatformService_->getPlatformId()] << "柜台服务！");
		}
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "无法注册空的柜台服务！");
	}
}

// 该函数不处理异常，异常由调用者负责处理
void InstrumentManager::deleteInstrumentsByCondition(vector<string> const& instrumentIds_)
{
	if (!_isReady)
	{
		LOG4CPLUS_ERROR(_logger, "删除合约失败！InstrumentManager未就绪！");
		throw InternalErrorCode::INSTRUMENT_DELETE_FAILURE;
	}
	_isReady = false;

	for (auto const& instrumentId : instrumentIds_)
	{
		auto index = hashInstrumentId(instrumentId);
		if (index < 0 || index >= _numOfInstruments)
			continue;
		
		auto& instrument = _instruments[index];
		
		_instruments[index].isDeleted = true;
		lock_guard<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
		INSTRUMENT_HASH_TABLE.erase(instrumentId);
		_deletedInstrumentMap[instrumentId] = index;

		// for (int i = 0; i < _numOfInstruments; ++i)
		// {
		// 	if (strcmp(_instruments[i].refInstrumentId, instrumentId.c_str()) == 0)
		// 	{
		// 		_instruments[i].pRefInstrument = nullptr;
		// 		strcpy(_instruments[i].refInstrumentId, "");
		// 	}
		// }

		for (int i = 0; i < _numOfExpiries; ++i)
		{
			auto pExpiry = &_expiries[i];
			if (auto pBaseInstrument = pExpiry->pBaseInstrument; pBaseInstrument)
			{
				if (strcmp(pBaseInstrument->instrumentId, instrumentId.c_str()) == 0)
				{
					pExpiry->pBaseInstrument = nullptr;
				}
			}
			if (auto pFutureInstrument = pExpiry->pFutureInstrument; pFutureInstrument)
			{
				if (strcmp(pFutureInstrument->instrumentId, instrumentId.c_str()) == 0)
				{
					pExpiry->pFutureInstrument = nullptr;
				}
			}
		}

		// 直接数据库删除 内存中的结构怎么维护的 todo
		if (instrument.pBaseInfo)
		{
			DatabaseManager::getInstance().syncDeleteBaseInfo(instrument.pBaseInfo);
		}

		MarketDataService::getInstance().onRemoveInstrument(instrument);

		// 暂不实现
		// removeInstrumentMessageChannel.write(
		// 	[pInstrument](RemoveInstrumentMessage& removeInstrument)
		// 	{
		// 		removeInstrument.pInstrument = pInstrument;
		// 	}
		// );
	}
	
    _isReady = true;

	DatabaseManager::getInstance().deactivateInstruments(instrumentIds_);
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_DELETE_INSTRUMENT);
	int index = 0;
	for (auto instrumentId : instrumentIds_)
	{
		message->setString(to_string(index++), instrumentId);
	}
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Delete Instrument[" << toString(message.get()) << "]");
	return;
}

Instrument* InstrumentManager::getInstruments()
{
	if (!_isReady)
	{
		LOG4CPLUS_ERROR(_logger, "获取合约列表失败！InstrumentManager未就绪！");
		return nullptr;
	}
	return _instruments;
}

int InstrumentManager::getInstrumentsSize() const
{
	if (!_isReady)
	{
		LOG4CPLUS_ERROR(_logger, "获取合约列表大小失败！InstrumentManager未就绪！");
		return 0;
	}
	return _numOfInstruments;
}

void InstrumentManager::onMessage(Message const* message_)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	if (mapMessage)
	{
		LOG4CPLUS_INFO(_logger, "Get MapMessage: " << toString(mapMessage));
	}
	MessageType type = static_cast<MessageType>(message_->getByteProperty("Type"));
	
	switch (type)
	{
	case QUERY_ALL_INSTRUMENTS:
		handleQueryAllInstrumentsRequest(mapMessage);
		break;
	case QUERY_ALL_EXCHANGE_AND_UNDERLYINGS:
		handleQueryAllExchangeAndUnderlyingsRequest(mapMessage);
		break;
	case ASYNC_UPDATE_INSTRUMENT:
		handleUpdateInstrumentRequest(dynamic_cast<TextMessage const*>(message_));
		break;
	case DOWNLOAD_INSTRUMENT_BY_CONDITION:
		handleDownloadInstrumentByConditionRequest(mapMessage);
		break;
	case DELETE_INSTRUMENT_BY_CONDITION:
		// 删除合约 数据库中的合约不会真正删除 会将isdelelted置为false
		handleDeleteInstrumentByConditionRequest(mapMessage);
		break;
	case CLEANUP_EXPIRED_INSTRUMENTS:
		handleCleanupExpiredInstrumentsRequest(mapMessage);
		break;
	case QUERY_OUT_OF_CONTROL_ORDER_NUM://商品特有
		handleQueryOutOfControlOrderNum();
		break;
	case DELETE_OUT_OF_CONTROL_ORDERS://商品特有
		handleDeleteOutOfControlOrdersRequest();
		break;
    case QUERY_ABNORMAL_MESSAGE://商品特有
        handleQueryAbnormalMessage(mapMessage);
        break;

	case UPDATE_EXPIRY://dev新增
		handleUpdateExpiryRequest(dynamic_cast<TextMessage const*>(message_));
		break;
	case QUERY_ALL_EXPIRIES://dev新增
		handleQueryAllExpiriesRequest(mapMessage);
		break;

	case UPDATE_BASEINFO://dev新增
		handleUpdateBaseInfoRequest(dynamic_cast<TextMessage const*>(message_));
		break;
	case QUERY_ALL_BASEINFO://dev新增
		handleQueryAllBaseInfoRequest(mapMessage);
		break;
	case DELETE_BASEINFO://dev新增
		handleDeleteBaseInfoRequest(dynamic_cast<TextMessage const*>(message_));
		break;
    default:
		break;
	}
}

void InstrumentManager::handleQueryAbnormalMessage(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());

        // 将强制改isMM的信息推送到前端
        auto& isMMVec = _isMMAbnormalVec;
        for (auto item : isMMVec)
        {
            unique_ptr<TextMessage> isMMMessage(_session->createTextMessage());
            isMMMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            isMMMessage->setByteProperty("Type", (unsigned char)PUBLISH_ABNORMAL_MESSAGE);
			isMMMessage->setCMSCorrelationID(message_->getCMSMessageID());
			isMMMessage->setBooleanProperty("IsLast", false);
            isMMMessage->setText(item);
            _producer->send(tmpDest.get(), isMMMessage.get());
        }

		// 将到期日变化的信息推送到前端
		// 期货删除合约 应该清理期限
		for (auto &o : _expiryChange)
		{
			AbnormalPb pbMessage;
			pbMessage.set_instrumentid(o.first.underlyingId);
			pbMessage.set_time(getNowTimeNs()); // uint64_t nanosecond
			pbMessage.set_level(-1);
			
			std::stringstream ss;
			ss << "Expdate change, underlyingId is:" << o.first.underlyingId << ", old date is:"
			<< longToExpiryDate(o.first.oldExp) << ", new date is:" << longToExpiryDate(o.second);

			std::string expdateChangeMsg = ss.str();

			pbMessage.set_abnormal_info(expdateChangeMsg);

			std::string text;
			if (pbMessage.SerializeToString(&text))
			{
				unique_ptr<TextMessage> isMMMessage(_session->createTextMessage());
				isMMMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
				isMMMessage->setByteProperty("Type", (unsigned char)PUBLISH_ABNORMAL_MESSAGE);
				isMMMessage->setCMSCorrelationID(message_->getCMSMessageID());
				isMMMessage->setBooleanProperty("IsLast", false);
				isMMMessage->setText(text);
				_producer->send(tmpDest.get(), isMMMessage.get());
			}
		}

        unique_ptr<TextMessage> isMMMessage(_session->createTextMessage());
        isMMMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
        isMMMessage->setByteProperty("Type", (unsigned char)PUBLISH_ABNORMAL_MESSAGE);
        isMMMessage->setCMSCorrelationID(message_->getCMSMessageID());
        isMMMessage->setBooleanProperty("IsLast", true);
        _producer->send(tmpDest.get(), isMMMessage.get());
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "查询异常提示信息错误:" << e.what());
	}
}

void InstrumentManager::handleUpdateInstrumentRequest(TextMessage const* message_)
{
	try
	{
		if (!message_)
		{
			LOG4CPLUS_ERROR(_logger, "Message Ptr is Null.");
			return;
		}
		InstrumentMessage instrumentMessage;
		if (!instrumentMessage.ParseFromString(message_->getText()))
		{
			LOG4CPLUS_ERROR(_logger, "Failed Parsing InstrumentMessage.");
			return;
		}
		LOG4CPLUS_DEBUG(_logger, "Update Instrument Message[" << instrumentMessage.ShortDebugString() << "]");
		if (!instrumentMessage.IsInitialized())
		{
			LOG4CPLUS_ERROR(_logger, "Required Field Missing.");
			return;
		}
		auto instrumentIndex = hashInstrumentId(instrumentMessage.instrument_id());
		if (instrumentIndex < 0 || instrumentIndex >= _numOfInstruments)
		{
			LOG4CPLUS_ERROR(_logger, "Unresolved instrument");
		}
		Instrument& instrument = _instruments[instrumentIndex];
		Instrument& cachedInstrument = _cachedInstruments[instrumentIndex];

		if (instrumentMessage.has_bid_offset())
		{
			auto bidOffset = instrumentMessage.bid_offset();
			instrument.bidOffset = bidOffset;
			cachedInstrument.bidOffset = bidOffset;
		}
		if (instrumentMessage.has_ask_offset())
		{
			auto askOffset = instrumentMessage.ask_offset();
			instrument.askOffset = askOffset;
			cachedInstrument.askOffset = askOffset;
		}

		// if (instrumentMessage.has_ref_instrument_id())
		// {
		// 	auto refInstrumentId = instrumentMessage.ref_instrument_id();
		// 	auto index = hashInstrumentId(refInstrumentId);
		// 	if (index >= 0 && index < _numOfInstruments)
		// 	{
		// 		if (auto pRefInstrument = &_instruments[index];
		// 			pRefInstrument->instrumentType == InstrumentType::Futures
		// 			&& strcmp(pRefInstrument->underlyingId, instrument.underlyingId) == 0)
		// 		{
		// 			STRCPY(instrument.refInstrumentId, refInstrumentId.c_str());
		// 			instrument.pRefInstrument = pRefInstrument;
		// 		}
		// 		else
		// 		{
		// 			STRCPY(instrument.refInstrumentId, "");
		// 			instrument.pRefInstrument = nullptr;
		// 		}
		// 	}
		// 	else
		// 	{
		// 		STRCPY(instrument.refInstrumentId, "");
		// 		instrument.pRefInstrument = nullptr;
		// 	}
		// 	STRCPY(cachedInstrument.refInstrumentId, refInstrumentId.c_str());
		// }

		if (instrumentMessage.has_min_volume())
		{
			auto minVolume = instrumentMessage.min_volume();
			instrument.minVolume = minVolume;
			cachedInstrument.minVolume = minVolume;
		}
		if (instrumentMessage.has_is_responding())
		{
			auto isOnlyResponding = instrumentMessage.is_responding();
			instrument.isOnlyResponding = isOnlyResponding;
			cachedInstrument.isOnlyResponding = isOnlyResponding;
		}

		if (instrumentMessage.has_max_total_cancel_count())
		{
			auto maxTotalCancelCount = instrumentMessage.max_total_cancel_count();
			instrument.maxTotalCancelCount = maxTotalCancelCount;
			cachedInstrument.maxTotalCancelCount = maxTotalCancelCount;
		}

		if (instrumentMessage.has_net_volume_traded())
		{
			auto netVolumeTraded = instrumentMessage.net_volume_traded();
			instrument.netVolumeTraded = netVolumeTraded;
			cachedInstrument.netVolumeTraded = netVolumeTraded;
		}
        if (instrumentMessage.has_hit_flag())
        {
            auto hitFlag = instrumentMessage.hit_flag();
            instrument.hitFlag = hitFlag;
            cachedInstrument.hitFlag = hitFlag;
        }
        if (instrumentMessage.has_hit_lots())
        {
            auto hitLots = instrumentMessage.hit_lots();
            instrument.hitLots = hitLots;
            cachedInstrument.hitLots = hitLots;
        }
		if (instrumentMessage.has_price_suggestor())
        {
            auto insPriceSuggestor = instrumentMessage.price_suggestor();
            instrument._insPriceSuggestor = static_cast<PriceSuggestorSimple>(insPriceSuggestor);
            cachedInstrument._insPriceSuggestor = static_cast<PriceSuggestorSimple>(insPriceSuggestor);
        }

        if (instrumentMessage.has_order_spread_ratio())
        {
            auto orderSpreadRatio = instrumentMessage.order_spread_ratio();
            if (orderSpreadRatio > 0)
            {
                instrument.orderSpreadRatio = orderSpreadRatio;
                cachedInstrument.orderSpreadRatio = orderSpreadRatio;
            }
            else
            {
                instrumentMessage.set_order_spread_ratio(instrument.orderSpreadRatio);
            }
        }

        if (instrumentMessage.has_far_thresh())
        {
            auto farThresh = instrumentMessage.far_thresh();
            if (farThresh > 0)
            {
                instrument.farThresh = farThresh;
                cachedInstrument.farThresh = farThresh;
            }
            else
            {
                instrumentMessage.set_far_thresh(instrument.farThresh);
            }
        }

        if (instrumentMessage.has_near_thresh())
        {
            auto nearThresh = instrumentMessage.near_thresh();
            if (nearThresh >= -0.8 && nearThresh <= 0)
            {
                instrument.nearThresh = nearThresh;
                cachedInstrument.nearThresh = nearThresh;
            }
            else
            {
                instrumentMessage.set_near_thresh(instrument.nearThresh);
            }
        }

        if (instrumentMessage.has_order_lots())
        {
            int orderLots = instrumentMessage.order_lots();
            if (orderLots >= 0)
            {
                instrument.orderLots = orderLots;
                cachedInstrument.orderLots = orderLots;
            }
            else
            {
                instrumentMessage.set_order_lots(instrument.orderLots);
            }
        }

        if (instrumentMessage.has_order_min_lots())
        {
            auto orderMinLots = instrumentMessage.order_min_lots();

            if (orderMinLots > instrument.orderLots)
            {
                instrument.orderMinLots = instrument.orderLots;
                cachedInstrument.orderMinLots = instrument.orderLots;
                instrumentMessage.set_order_min_lots(instrument.orderMinLots);
            }
            else
            {
                instrument.orderMinLots = orderMinLots;
                cachedInstrument.orderMinLots = orderMinLots;
            }
        }

        if (instrument.orderMinLots > instrument.orderLots)
        {
            instrument.orderMinLots = instrument.orderLots;
            cachedInstrument.orderMinLots = instrument.orderLots;
            instrumentMessage.set_order_min_lots(instrument.orderMinLots);
        }

        if (instrumentMessage.has_is_mm())
        {
            auto isMM = instrumentMessage.is_mm();
            instrument.isMM = isMM;
            cachedInstrument.isMM = isMM;
        }

        if (instrumentMessage.has_hold())
        {
            auto hold = instrumentMessage.hold();
            instrument.hold = hold;
            cachedInstrument.hold = hold;
        }

		// 新增字段
		if (instrumentMessage.has_fader_base_volume())
        {
            auto faderBaseVolume = instrumentMessage.fader_base_volume();
            instrument.faderBaseVolume = faderBaseVolume;
            cachedInstrument.faderBaseVolume = faderBaseVolume;
        }
		if (instrumentMessage.has_spread_coeff())
        {
            auto spreadCoeff = instrumentMessage.spread_coeff();
            instrument.spreadCoeff = spreadCoeff;
            cachedInstrument.spreadCoeff = spreadCoeff;
        }
		// 新增字段end

		for (int level = 0; level < instrumentMessage.bid_side_trades_allowed_size(); ++level)
		{
			auto bidAllowed = instrumentMessage.bid_side_trades_allowed(level);
			instrument.bidSideTradesAllowed[level] = bidAllowed;
			cachedInstrument.bidSideTradesAllowed[level] = bidAllowed;
		}

		for (int level = 0; level < instrumentMessage.ask_side_trades_allowed_size(); ++level)
		{
			auto askAllowed = instrumentMessage.ask_side_trades_allowed(level);
			instrument.askSideTradesAllowed[level] = askAllowed;
			cachedInstrument.askSideTradesAllowed[level] = askAllowed;
		}

		for (int level = 0; level < instrumentMessage.bid_side_trades_auto_clear_allowed_size(); ++level)
		{
			auto bidAutoClearAllowed = instrumentMessage.bid_side_trades_auto_clear_allowed(level);
			instrument.bidSideTradesAutoClearAllowed[level] = bidAutoClearAllowed;
			cachedInstrument.bidSideTradesAutoClearAllowed[level] = bidAutoClearAllowed;
		}

		for (int level = 0; level < instrumentMessage.ask_side_trades_auto_clear_allowed_size(); ++level)
		{
			auto askAutoClearAllowed = instrumentMessage.ask_side_trades_auto_clear_allowed(level);
			instrument.askSideTradesAutoClearAllowed[level] = askAutoClearAllowed;
			cachedInstrument.askSideTradesAutoClearAllowed[level] = askAutoClearAllowed;
		}

		for (int level = 0; level < instrumentMessage.bid_side_trading_flag_size(); ++level)
		{
			auto btFlag = instrumentMessage.bid_side_trading_flag(level);
			instrument.bidSideTradingFlag[level] = btFlag;
			cachedInstrument.bidSideTradingFlag[level] = btFlag;
		}

		for (int level = 0; level < instrumentMessage.ask_side_trading_flag_size(); ++level)
		{
			auto atFlag = instrumentMessage.ask_side_trading_flag(level);
			instrument.askSideTradingFlag[level] = atFlag;
			cachedInstrument.askSideTradingFlag[level] = atFlag;
		}

		for (int level = 0; level < instrumentMessage.bid_side_traded_size(); ++level)
		{
			int bidSideTraded = instrumentMessage.bid_side_traded(level);
			instrument.bidSideTraded[level] = bidSideTraded;
			cachedInstrument.bidSideTraded[level] = bidSideTraded;
		}

		for (int level = 0; level < instrumentMessage.ask_side_traded_size(); ++level)
		{
			int askSideTraded = instrumentMessage.ask_side_traded(level);
			instrument.askSideTraded[level] = askSideTraded;
			cachedInstrument.askSideTraded[level] = askSideTraded;
		}

		for (int level = 0; level < instrumentMessage.bid_side_traded_to_clear_size(); ++level)
		{
			int bidSideTradedToClear = instrumentMessage.bid_side_traded_to_clear(level);
			instrument.bidSideTradedToClear[level] = bidSideTradedToClear;
			cachedInstrument.bidSideTradedToClear[level] = bidSideTradedToClear;
		}

		for (int level = 0; level < instrumentMessage.ask_side_traded_to_clear_size(); ++level)
		{
			int askSideTradedToClear = instrumentMessage.ask_side_traded_to_clear(level);
			instrument.askSideTradedToClear[level] = askSideTradedToClear;
			cachedInstrument.askSideTradedToClear[level] = askSideTradedToClear;
		}

		for (int level = 0; level < instrumentMessage.lots_size(); ++level)
		{
			int lots = instrumentMessage.lots(level);
			instrument.lots[level] = lots;
			cachedInstrument.lots[level] = lots;
		}

		for (int level = 0; level < instrumentMessage.volatility_bid_spread_size(); ++level)
		{
			auto volatilityBidSpread = instrumentMessage.volatility_bid_spread(level);
			instrument.volatilityBidSpread[level] = volatilityBidSpread;
			cachedInstrument.volatilityBidSpread[level] = volatilityBidSpread;
		}

		for (int level = 0; level < instrumentMessage.volatility_ask_spread_size(); ++level)
		{
			auto volatilityAskSpread = instrumentMessage.volatility_ask_spread(level);
			instrument.volatilityAskSpread[level] = volatilityAskSpread;
			cachedInstrument.volatilityAskSpread[level] = volatilityAskSpread;
		}

		for (int level = 0; level < instrumentMessage.base_bid_spread_size(); ++level)
		{
			auto baseBidSpread = instrumentMessage.base_bid_spread(level);
			instrument.baseBidSpread[level] = baseBidSpread;
			cachedInstrument.baseBidSpread[level] = baseBidSpread;
		}

		for (int level = 0; level < instrumentMessage.base_ask_spread_size(); ++level)
		{
			auto baseAskSpread = instrumentMessage.base_ask_spread(level);
			instrument.baseAskSpread[level] = baseAskSpread;
			cachedInstrument.baseAskSpread[level] = baseAskSpread;
		}

		for (int level = 0; level < instrumentMessage.retries_size(); ++level)
		{
			int retries = instrumentMessage.retries(level);
			instrument.retries[level] = retries;
			cachedInstrument.retries[level] = retries;
		}

		for (int level = 0; level < instrumentMessage.max_retries_size(); ++level)
		{
			int maxRetries = instrumentMessage.max_retries(level);
			instrument.maxRetries[level] = maxRetries;
			cachedInstrument.maxRetries[level] = maxRetries;
		}

		// dev新增
		if (instrumentMessage.has_excluded_from_volatility_fit())
		{
			instrument.excludedFromVolatilityFit = instrumentMessage.excluded_from_volatility_fit();
			cachedInstrument.excludedFromVolatilityFit = instrumentMessage.excluded_from_volatility_fit();
		}

		if (instrumentMessage.has_excluded_from_forward_calc())
		{
			instrument.excludedFromForwardCalc = instrumentMessage.excluded_from_forward_calc();
			cachedInstrument.excludedFromForwardCalc = instrumentMessage.excluded_from_forward_calc();
		}
		//dev新增 end

		if (!DatabaseManager::getInstance().updateInstrument(instrument))
		{
			LOG4CPLUS_ERROR(_logger, "将更新合约数据写入数据库失败...");
		}

		unique_ptr<TextMessage> messageToSend(dynamic_cast<TextMessage*>(message_->clone()));
		messageToSend->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
		messageToSend->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
		InstrumentMessagePack instrumentMessagePack;
		auto newMessage = instrumentMessagePack.add_instrument();
		*newMessage = instrumentMessage;
		string text;
		if (instrumentMessagePack.SerializeToString(&text))
		{
			messageToSend->setText(text);
			_producer->send(_destinationS2C.get(), messageToSend.get());
			LOG4CPLUS_INFO(_logger, "Updated: " << instrumentMessagePack.ShortDebugString());
		}
		else
		{
			LOG4CPLUS_WARN(_logger, "Update message serialization failed: " << instrumentMessage.ShortDebugString());
		}
	}
	catch (cms::CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when updating instrument:" << e.what());
	}
	catch (exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "exception when updating instrument:" << e.what());
	}
}

void InstrumentManager::handleQueryAllInstrumentsRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		{
			unique_ptr<TextMessage> message(_session->createTextMessage());
			message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBooleanProperty("IsLast", false);
			message->setBooleanProperty("IsInstrument", true);

			InstrumentMessagePack instrumentMessagePack;
			for (int i = 0; i < _numOfInstruments; ++i)
			{
				if (_instruments[i].isDeleted) continue;
				auto newMessage = instrumentMessagePack.add_instrument();
				toMessage(_instruments[i], *newMessage);
			}
			if (instrumentMessagePack.instrument_size() > 0)
			{
				string text;
				if (instrumentMessagePack.SerializeToString(&text))
				{
					message->setText(text);
					_producer->send(tmpDest.get(), message.get());
					// LOG4CPLUS_INFO(_logger, "Publish All Instruments[" << instrumentMessagePack.ShortDebugString() << "]");
				}
			}
		}
		{
			unique_ptr<TextMessage> message(_session->createTextMessage());
			message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBooleanProperty("IsLast", true);
			message->setBooleanProperty("IsInstrument", true);
			_producer->send(tmpDest.get(), message.get());
		}
        publishAccountAsset();
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
	}
}

void InstrumentManager::handleQueryAllExchangeAndUnderlyingsRequest(cms::MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		auto platformExchangeAndUnderlyings = DatabaseManager::getInstance().queryAllPlatformExchangeAndUnderlyings();
		for (auto const& [platformId, exchangeAndUnderlyingMap] : platformExchangeAndUnderlyings)
		{
			for (auto const& [exchangeId, underlyings] : exchangeAndUnderlyingMap)
			{
				unique_ptr<MapMessage> message(_session->createMapMessage());
				message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
				message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXCHANGE_AND_UNDERLYINGS);
				message->setCMSCorrelationID(message_->getCMSMessageID());
				message->setString(to_string(platformId) + "," + to_string(exchangeId), toString(underlyings, INNER_LEVEL_1_DELIMINATOR));
				message->setBoolean("IsLast", false);
				_producer->send(tmpDest.get(), message.get());
				LOG4CPLUS_INFO(_logger, "Publish All exchange and Underlyings[" << toString(message.get()) << "]");
			}
		}
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXCHANGE_AND_UNDERLYINGS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send exchange and underlyings snapshot:" << e.what());
	}
}

void InstrumentManager::handleDownloadInstrumentByConditionRequest(MapMessage const* message_)
{
	unique_ptr<MapMessage> responseMessage(_session->createMapMessage());
	responseMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	responseMessage->setByteProperty("Type", (unsigned char)DOWNLOAD_INSTRUMENT_BY_CONDITION);
	try
	{
		if (!message_->itemExists("plid"))
		{
			LOG4CPLUS_ERROR(_logger, "无法解析下载合约消息，没有platformid字段");
			responseMessage->setByteProperty("Result", RESPONSE_FAILURE);
			return;
		}
		if (!message_->itemExists("exid"))
		{
			LOG4CPLUS_ERROR(_logger, "无法解析下载合约消息，没有exchangeid字段");
			responseMessage->setByteProperty("Result", RESPONSE_FAILURE);
			return;
		}
		if (!message_->itemExists("ulid"))
		{
			LOG4CPLUS_ERROR(_logger, "无法解析下载合约消息，没有underlyingid字段");
			responseMessage->setByteProperty("Result", RESPONSE_FAILURE);
			return;
		}
		InstrumentFilteringCondition condition;
		condition.platformId = static_cast<PlatformId>(message_->getByte("plid"));
		condition.exchangeId = static_cast<ExchangeId>(message_->getByte("exid"));
		condition.underlyingId = message_->getString("ulid");
		downloadInstruments(condition);
		responseMessage->setByteProperty("Result", RESPONSE_SUCCESS);
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败，异常信息: " << e.what());
		responseMessage->setByteProperty("Result", RESPONSE_ERROR);
	}
	catch (char const* e)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败，异常信息: " << e);
		responseMessage->setByteProperty("Result", RESPONSE_ERROR);
	}
	catch (int e)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败，异常代码: " << e);
		responseMessage->setByteProperty("Result", RESPONSE_ERROR);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "下载合约失败，异常代码: 无");
		responseMessage->setByteProperty("Result", RESPONSE_ERROR);
	}
	_producer->send(_destinationS2C.get(), responseMessage.get());
}

void InstrumentManager::handleDeleteInstrumentByConditionRequest(MapMessage const* message_)
{
    unique_ptr<MapMessage> responseMessage(_session->createMapMessage());
    responseMessage->setByteProperty("Group", INSTRUMENT_MESSAGE);
    responseMessage->setByteProperty("Type", DELETE_INSTRUMENT_BY_CONDITION);
    try
    {
        vector<string> instrumentIds;
        for (auto const& key : message_->getMapNames())
        {
            instrumentIds.push_back(message_->getString(key));
        }
        deleteInstrumentsByCondition(instrumentIds);
        responseMessage->setByteProperty("Result", RESPONSE_SUCCESS);
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "删除合约失败，异常信息: " << e.what());
        responseMessage->setByteProperty("Result", RESPONSE_ERROR);
    }
    catch (char const* e)
    {
        LOG4CPLUS_ERROR(_logger, "删除合约失败，异常信息: " << e);
        responseMessage->setByteProperty("Result", RESPONSE_ERROR);
    }
    catch (int e)
    {
        LOG4CPLUS_ERROR(_logger, "删除合约失败，异常代码: " << e);
        responseMessage->setByteProperty("Result", RESPONSE_ERROR);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "删除合约失败，异常代码: 无");
        responseMessage->setByteProperty("Result", RESPONSE_ERROR);
    }
    _producer->send(_destinationS2C.get(), responseMessage.get());
}

void InstrumentManager::handleCleanupExpiredInstrumentsRequest(cms::MapMessage const* message_)
{
	if (!message_->itemExists("crdt"))
	{
		LOG4CPLUS_ERROR(_logger, "Cleanup Expired Instruments Failed. Current Date not Specified.");
	}
	auto expiryDate = longToExpiryDate(message_->getLong("crdt"));
	if (DatabaseManager::getInstance().syncCleanupExpiredInstruments(expiryDate))
	{
		vector<string> expiredInstrumentsInMemory;
		for (int i = 0; i < _numOfInstruments; ++i)
		{
			if (!_instruments[i].isDeleted && _instruments[i].expDate < expiryDate)
			{
				switch (_instruments[i].instrumentType)
				{
				case InstrumentType::Options:
				case InstrumentType::Futures:
					expiredInstrumentsInMemory.push_back(_instruments[i].instrumentId);
					break;
				default:
					break;
				}
			}
		}
		deleteInstrumentsByCondition(expiredInstrumentsInMemory);
	}

	// dev新增
	// 清理到期期限
	for (int i = 0; i < _numOfExpiries; ++i)
    {
		// 期权和期货的到期日 都小于expiryDate才会清理
        if (!_expiries[i].deleted && _expiries[i].expDate < expiryDate
			&& _expiries[i].expDateFuture < expiryDate)
        {
            deleteExpiry(&_expiries[i]);
        }
    }
	// 清理到期期限end
	// dev新增end
}

void InstrumentManager::doPublish()
{
	_cachedInstruments.reset(new Instrument[MAX_INSTRUMENT_NUM]);
    _cachedExpiries.reset(new Expiry[MAX_EXPIRY_NUM]);
    _cachedBaseInfo.reset(new BaseInfo[MAX_EXPIRY_NUM]);
    try
	{
		// 500->100
		auto quickPublishFreq = static_cast<chrono::milliseconds>(100);
		auto slowPublishFreq = static_cast<chrono::seconds>(1);
		auto inputDatabaseFreq = static_cast<chrono::seconds>(60);

		_slowPeriods = slowPublishFreq / quickPublishFreq;
		_logPeriods = inputDatabaseFreq / quickPublishFreq;

		// 频率控制的一些量 END

		while (_isPublishing)
		{
			// 资金查询情况
	        if (system_clock::now() - _lastAccountPublishTime > 60s)
            {
                sendQueryAccountRequest();
                _lastAccountPublishTime = system_clock::now();
                // 当郑商所没有回报时也能更新资金情况
                if (ExchangeId::CZCE == _accountField.exchangeId)
                {
                    _accountField.available = _accountField.preEquity + RiskService::getInstance().getFloatingPnL() + _accountField.closeProfit - _accountField.exchangeMargin - _accountField.frozenMargin - _accountField.commission;        
                    _accountField.positionProfit = RiskService::getInstance().getFloatingPnL();
					LOG4CPLUS_INFO(_logger, "available:" << _accountField.available << " preEquity:" << _accountField.preEquity
                            << " positionProfit:" << _accountField.positionProfit << " closeProfit:" << _accountField.closeProfit
                            << " exchangeMargin:" << _accountField.exchangeMargin << " frozenMargin:" << _accountField.frozenMargin
                            << " commission:" << _accountField.commission);
                    _accountUpdated = true;
                }
            }

			// 客户端交互
			unique_ptr<Message> message = unique_ptr<Message>(_consumer->receiveNoWait());
			while (message)
			{
				onMessage(message.get());
				message.reset(_consumer->receiveNoWait());
			}
			// 客户端交互 END

			// 推送合约信息 等价于dev分支的 publishInstruments

			InstrumentMessagePack instrumentMessagePack;
			// 慢速控制的累加点
			_countSlow++;
			for (int index = 0; index < _numOfInstruments; ++index)
			{
				//连续义务统计以一个较高的采样频率进行，但发布用较慢频率
				auto& instrument = _instruments[index];
				if (instrument.instrumentType == InstrumentType::Options
						&& !instrument.isOnlyResponding
						&& instrument.pExpiry // 适配dev新增
						&& instrument.pExpiry->quoteFlag // 适配dev新增
						&& instrument.tradingStatus == InstrumentTradingStatus::Trading)
				{
					instrument.obligationFullfilCount += OptionPricingUtility::isObligationOK(instrument, 0, true);
					instrument.obligationCheckCount += 1;
				}

				InstrumentMessage message;
				if (diffMessage(_instruments[index], _cachedInstruments[index], message) == true)
				{
					message.set_instrument_id(_instruments[index].instrumentId);
					auto newInstrument = instrumentMessagePack.add_instrument();
					*newInstrument = message;
				}
			}

			if (instrumentMessagePack.instrument_size() > 0)
			{
				string text;
				if (instrumentMessagePack.SerializeToString(&text))
				{
					unique_ptr<TextMessage> diffMessage(_session->createTextMessage());
					diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
					diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
					diffMessage->setText(text);
					_producer->send(_destinationS2C.get(), diffMessage.get());
					//LOG4CPLUS_INFO(_logger, "Publish Update Message[" << instrumentMessagePack.ShortDebugString() << "]");
				}
			}
			if (_countSlow == _slowPeriods) _countSlow = 0;

			// dev新增
			publishExpiries();

			for (int i = 0; i < _numOfBaseInfo; ++i)
			{
				publishBaseInfo(i);
			}
			// dev新增 end

			// 更新数据库
			if (_countFlushDb++ == _logPeriods)
			{
				_countFlushDb = 0;
				for (int index = 0; index < _numOfInstruments; ++index)
				{
					DatabaseManager::getInstance().updateInstrument(_instruments[index]);
				}
			}
			// 更新数据库 end

			// 时间卡控及推送资金情况
			this_thread::sleep_for(quickPublishFreq);
            if(_accountUpdated){
                publishAccountAsset();
                _accountUpdated = false;
            }

            AbnormalInfo abnormalMessage;
            while (_abnormalQueue.try_dequeue(abnormalMessage))
            {
                sendAbnormalQueue(abnormalMessage);
            }
		}
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Publish Instrument时发生CMSException: " << e.what() << "\n停止publish");
		_isPublishing = false;
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Publish Instrument时发生异常: " << e.what() << "\n停止publish");
		_isPublishing = false;
	}
}

bool InstrumentManager::sendAbnormalQueue(const AbnormalInfo& info_)
{
    AbnormalPb pbMessage;
    pbMessage.set_instrumentid(info_.instrumentId);
    pbMessage.set_time(info_.time); // uint64_t nanosecond
    pbMessage.set_level(info_.level);
    pbMessage.set_abnormal_info(info_.abnormalInfo);

    string text;
    if (pbMessage.SerializeToString(&text))
    {
        unique_ptr<TextMessage> abnormalTextMessage(_session->createTextMessage());
        abnormalTextMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
        abnormalTextMessage->setByteProperty("Type", (unsigned char)PUBLISH_ABNORMAL_MESSAGE); // 99
        abnormalTextMessage->setText(text);
        _producer->send(_destinationS2C.get(), abnormalTextMessage.get());
        LOG4CPLUS_INFO(_logger, "Publish Abnormal Message[" << pbMessage.ShortDebugString() << "]");
    }
    return true;
}

void InstrumentManager::startPublish()
{
    try
    {
        if (_publishThread.joinable())
        {
            LOG4CPLUS_INFO(_logger, "Publish已经开始，无法再次开始");
            return;
        }

        _isPublishing = true;
        _publishThread = thread(&InstrumentManager::doPublish, this);
        LOG4CPLUS_INFO(_logger, "开始Publish Instrument");
    }
    catch (CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, "开始Publish Instrument时发生CMSException: " << e.what() << "\n停止publish");        
        _isPublishing = false;
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "开始Publish Instrument时发生异常: " << e.what() << "\n停止publish");        
        _isPublishing = false;
    }
}

void InstrumentManager::stopPublish()
{
    try
    {
        _isPublishing = false;
        if (_publishThread.joinable()) _publishThread.join();
        LOG4CPLUS_INFO(_logger, "停止Publish Instrument...");
    }
    catch (CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, "停止Publish Instrument时发生CMSException: " << e.what());        
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "停止Publish Instrument时发生异常: " << e.what());        
    }
}

void InstrumentManager::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(INSTRUMENT_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool InstrumentManager::toMessage(Instrument const& instrument_, InstrumentMessage& instrumentMessage_)
{
	instrumentMessage_.set_instrument_id(instrument_.instrumentId);

	instrumentMessage_.set_bid_offset(instrument_.bidOffset);
	instrumentMessage_.set_ask_offset(instrument_.askOffset);
	instrumentMessage_.set_ref_instrument_id(instrument_.refInstrumentId);

	instrumentMessage_.set_minimum_tick(instrument_.minimumTick);
	instrumentMessage_.set_min_volume(instrument_.minVolume);
	instrumentMessage_.set_is_responding(instrument_.isOnlyResponding);

	instrumentMessage_.set_max_total_cancel_count(instrument_.maxTotalCancelCount);
	instrumentMessage_.set_underlying_id(instrument_.underlyingId);

	for (auto bidSideTradesAllowed : instrument_.bidSideTradesAllowed) instrumentMessage_.add_bid_side_trades_allowed(bidSideTradesAllowed);
	for (auto askSideTradesAllowed : instrument_.askSideTradesAllowed) instrumentMessage_.add_ask_side_trades_allowed(askSideTradesAllowed);
	for (auto bidSideTradesAutoClearAllowed : instrument_.bidSideTradesAutoClearAllowed) instrumentMessage_.add_bid_side_trades_auto_clear_allowed(bidSideTradesAutoClearAllowed);
	for (auto askSideTradesAutoClearAllowed : instrument_.askSideTradesAutoClearAllowed) instrumentMessage_.add_ask_side_trades_auto_clear_allowed(askSideTradesAutoClearAllowed);

	for (auto bidSideTradingFlag : instrument_.bidSideTradingFlag) instrumentMessage_.add_bid_side_trading_flag(bidSideTradingFlag);
	for (auto askSideTradingFlag : instrument_.askSideTradingFlag) instrumentMessage_.add_ask_side_trading_flag(askSideTradingFlag);

	// 临时保留
	for (auto bidSideHitterFlag : instrument_.bidSideHitterFlag) instrumentMessage_.add_bid_side_hitter_flag(bidSideHitterFlag);
	for (auto askSideHitterFlag : instrument_.askSideHitterFlag) instrumentMessage_.add_ask_side_hitter_flag(askSideHitterFlag);
	for (auto bidSideDimerFlag : instrument_.bidSideDimerFlag) instrumentMessage_.add_bid_side_dimer_flag(bidSideDimerFlag);
	for (auto askSideDimerFlag : instrument_.askSideDimerFlag) instrumentMessage_.add_ask_side_dimer_flag(askSideDimerFlag);
	for (auto sensitivity : instrument_.sensitivity) instrumentMessage_.add_sensitivity(sensitivity);
	// 临时保留end

	for (auto bidSideTraded : instrument_.bidSideTraded) instrumentMessage_.add_bid_side_traded(bidSideTraded);
	for (auto askSideTraded : instrument_.askSideTraded) instrumentMessage_.add_ask_side_traded(askSideTraded);
	for (auto bidSideTradedToClear : instrument_.bidSideTradedToClear) instrumentMessage_.add_bid_side_traded_to_clear(bidSideTradedToClear);
	for (auto askSideTradedToClear : instrument_.askSideTradedToClear) instrumentMessage_.add_ask_side_traded_to_clear(askSideTradedToClear);
	for (auto lots : instrument_.lots) instrumentMessage_.add_lots(lots);

	for (auto volatilityBidSpread : instrument_.volatilityBidSpread) instrumentMessage_.add_volatility_bid_spread(volatilityBidSpread);
	for (auto volatilityAskSpread : instrument_.volatilityAskSpread) instrumentMessage_.add_volatility_ask_spread(volatilityAskSpread);
	for (auto baseBidSpread : instrument_.baseBidSpread) instrumentMessage_.add_base_bid_spread(baseBidSpread);
	for (auto baseAskSpread : instrument_.baseAskSpread) instrumentMessage_.add_base_ask_spread(baseAskSpread);
	for (auto retries : instrument_.retries) instrumentMessage_.add_retries(retries);
	for (auto maxRetries : instrument_.maxRetries) instrumentMessage_.add_max_retries(maxRetries);

	instrumentMessage_.set_platform_id(static_cast<unsigned char>(instrument_.platformId));
	instrumentMessage_.set_instrument_name(instrument_.instrumentName);
	instrumentMessage_.set_expiry_date(expiryDateToLong(instrument_.expDate));
	instrumentMessage_.set_is_call((unsigned char)instrument_.isCall);
	instrumentMessage_.set_strike(instrument_.strike);

	instrumentMessage_.set_instrument_multiplier(instrument_.instrumentMultiplier);
	instrumentMessage_.set_upper_limit(instrument_.upperLimit);
	instrumentMessage_.set_lower_limit(instrument_.lowerLimit);
	instrumentMessage_.set_total_long_position(instrument_.totalLongPosition);
	instrumentMessage_.set_total_short_position(instrument_.totalShortPosition);

	instrumentMessage_.set_pre_close_price(isnan(instrument_.preclosePrice) ? -1 : instrument_.preclosePrice);
	instrumentMessage_.set_pre_settle_price(isnan(instrument_.presettlePrice) ? -1 : instrument_.presettlePrice);
	instrumentMessage_.set_theoretical_price(instrument_.theoreticalPrice);
	instrumentMessage_.set_theoretical_volatility(instrument_.theoreticalVolatility);

	instrumentMessage_.set_hedge_volatility(instrument_.hedgeVolatility);
	instrumentMessage_.set_quote_volatility(instrument_.quoteVolatility);
	instrumentMessage_.set_bid_implied_volatility(instrument_.bidImpliedVolatility);
	instrumentMessage_.set_ask_implied_volatility(instrument_.askImpliedVolatility);
	instrumentMessage_.set_exchange_id((unsigned char)instrument_.exchangeId);

	for (auto errorId : instrument_.errorId) instrumentMessage_.add_error_id(errorId);
	for (auto bidSideStatus : instrument_.bidSideStatus) instrumentMessage_.add_bid_side_status(bidSideStatus);
	for (auto askSideStatus : instrument_.askSideStatus) instrumentMessage_.add_ask_side_status(askSideStatus);

	for (auto bidQuantity : instrument_.bidQuantity) instrumentMessage_.add_bid_quantity(bidQuantity);
	for (auto askQuantity : instrument_.askQuantity) instrumentMessage_.add_ask_quantity(askQuantity);
	for (auto pStrategy : instrument_.pStrategy) instrumentMessage_.add_strategy_id(pStrategy ? pStrategy->getId() : -1);
	
	for (auto bidVolume : instrument_.bidVolume) instrumentMessage_.add_bid_volume(bidVolume);
	for (auto askVolume : instrument_.askVolume) instrumentMessage_.add_ask_volume(askVolume);
	for (auto bidInternalId : instrument_.bidInternalId) instrumentMessage_.add_bid_internal_id(bidInternalId);
	for (auto askInternalId : instrument_.askInternalId) instrumentMessage_.add_ask_internal_id(askInternalId);
	
	for (auto bidOrderPrice : instrument_.bidOrderPrice) instrumentMessage_.add_bid_order_price(bidOrderPrice);
	for (auto askOrderPrice : instrument_.askOrderPrice) instrumentMessage_.add_ask_order_price(askOrderPrice);
	// 临时保留
	for (auto suggestedBidPrice : instrument_.suggestedBidPrice) instrumentMessage_.add_theoretical_bid_price(*suggestedBidPrice);
	for (auto suggestedAskPrice : instrument_.suggestedAskPrice) instrumentMessage_.add_theoretical_ask_price(*suggestedAskPrice);
	// 临时保留 end

	instrumentMessage_.set_is_deleted(instrument_.isDeleted);
	instrumentMessage_.set_instrument_type(static_cast<unsigned char>(instrument_.instrumentType));
	instrumentMessage_.set_trading_status(static_cast<unsigned char>(instrument_.tradingStatus.load()));
	instrumentMessage_.set_total_cancel_count(instrument_.totalCancelCount);

	instrumentMessage_.set_obligation_fullfil_count(instrument_.obligationFullfilCount);
	instrumentMessage_.set_obligation_check_count(instrument_.obligationCheckCount);
	instrumentMessage_.set_total_send_count(instrument_.totalSendCount);
	instrumentMessage_.set_self_order_sent_volume(instrument_.selfOrderSentVolume);

	instrumentMessage_.set_target_position(instrument_.targetPosition);
	instrumentMessage_.set_bid_fader(instrument_.bidFader);
	instrumentMessage_.set_ask_fader(instrument_.askFader);
	instrumentMessage_.set_net_volume_traded(instrument_.netVolumeTraded);

	instrumentMessage_.set_hit_flag(instrument_.hitFlag);
	instrumentMessage_.set_hit_lots(instrument_.hitLots);
	instrumentMessage_.set_price_suggestor(static_cast<unsigned char>(instrument_._insPriceSuggestor));

    instrumentMessage_.set_order_spread_ratio(instrument_.orderSpreadRatio);
    instrumentMessage_.set_far_thresh(instrument_.farThresh);
    instrumentMessage_.set_near_thresh(instrument_.nearThresh);
    instrumentMessage_.set_order_min_lots(instrument_.orderMinLots);
    instrumentMessage_.set_order_lots(instrument_.orderLots);
    instrumentMessage_.set_make_volume_bid_order_price(instrument_.makeVolumeBidOrderPrice);
    instrumentMessage_.set_make_volume_bid_order_volume(instrument_.makeVolumeBidOrderVolume);
    instrumentMessage_.set_make_volume_ask_order_price(instrument_.makeVolumeAskOrderPrice);
    instrumentMessage_.set_make_volume_ask_order_volume(instrument_.makeVolumeAskOrderVolume);
    instrumentMessage_.set_make_volume_net_position(instrument_.makeVolumeLongPosition - instrument_.makeVolumeShortPosition);
    instrumentMessage_.set_make_volume_total_volume(instrument_.makeVolumeTotalVolume);
    instrumentMessage_.set_make_volume_trade_percent(instrument_.makeVolumeTradePercent);
    instrumentMessage_.set_make_volume_spread_pnl(instrument_.makeVolumeSpreadPnl);
    instrumentMessage_.set_make_volume_penalty_pnl(instrument_.makeVolumePenaltyPnl);

    instrumentMessage_.set_is_mm(instrument_.isMM);
    instrumentMessage_.set_hold(instrument_.hold);
	// 新增字段
    instrumentMessage_.set_fader_base_volume(instrument_.faderBaseVolume);
    instrumentMessage_.set_spread_coeff(instrument_.spreadCoeff);
	// 新增字段end

	//dev新增
	instrumentMessage_.set_product_id(instrument_.productId);
	
    instrumentMessage_.set_excluded_from_volatility_fit(instrument_.excludedFromVolatilityFit);
    instrumentMessage_.set_excluded_from_forward_calc(instrument_.excludedFromForwardCalc);
	//dev新增end

	instrumentMessage_.set_market_total_pos(instrument_.marketTotalPos);
	instrumentMessage_.set_suggested_mid_price(instrument_.suggestedMidPrice);

	if (instrument_.pMarketData) {
		instrumentMessage_.set_last_price_on_market(instrument_.pMarketData->lastPrice);
		instrumentMessage_.set_market_volume(instrument_.pMarketData->tradedVolume);
		instrumentMessage_.set_market_turnover(instrument_.pMarketData->turnover);

		instrumentMessage_.set_bid1_price_on_market(instrument_.pMarketData->bids[0]->price);
		instrumentMessage_.set_bid1_volume_on_market(instrument_.pMarketData->bids[0]->volume);
		instrumentMessage_.set_ask1_price_on_market(instrument_.pMarketData->asks[0]->price);
		instrumentMessage_.set_ask1_volume_on_market(instrument_.pMarketData->asks[0]->volume);

		instrumentMessage_.set_bid2_price_on_market(instrument_.pMarketData->bids[1]->price);
		instrumentMessage_.set_bid2_volume_on_market(instrument_.pMarketData->bids[1]->volume);
		instrumentMessage_.set_ask2_price_on_market(instrument_.pMarketData->asks[1]->price);
		instrumentMessage_.set_ask2_volume_on_market(instrument_.pMarketData->asks[1]->volume);

		instrumentMessage_.set_bid3_price_on_market(instrument_.pMarketData->bids[2]->price);
		instrumentMessage_.set_bid3_volume_on_market(instrument_.pMarketData->bids[2]->volume);
		instrumentMessage_.set_ask3_price_on_market(instrument_.pMarketData->asks[2]->price);
		instrumentMessage_.set_ask3_volume_on_market(instrument_.pMarketData->asks[2]->volume);

		instrumentMessage_.set_bid4_price_on_market(instrument_.pMarketData->bids[3]->price);
		instrumentMessage_.set_bid4_volume_on_market(instrument_.pMarketData->bids[3]->volume);
		instrumentMessage_.set_ask4_price_on_market(instrument_.pMarketData->asks[3]->price);
		instrumentMessage_.set_ask4_volume_on_market(instrument_.pMarketData->asks[3]->volume);

		instrumentMessage_.set_bid5_price_on_market(instrument_.pMarketData->bids[4]->price);
		instrumentMessage_.set_bid5_volume_on_market(instrument_.pMarketData->bids[4]->volume);
		instrumentMessage_.set_ask5_price_on_market(instrument_.pMarketData->asks[4]->price);
		instrumentMessage_.set_ask5_volume_on_market(instrument_.pMarketData->asks[4]->volume);
	} else {
		instrumentMessage_.set_last_price_on_market(0);
		instrumentMessage_.set_market_volume(0);
		instrumentMessage_.set_market_turnover(0);

		instrumentMessage_.set_bid1_price_on_market(0);
		instrumentMessage_.set_bid1_volume_on_market(0);
		instrumentMessage_.set_ask1_price_on_market(0);
		instrumentMessage_.set_ask1_volume_on_market(0);

		instrumentMessage_.set_bid2_price_on_market(0);
		instrumentMessage_.set_bid2_volume_on_market(0);
		instrumentMessage_.set_ask2_price_on_market(0);
		instrumentMessage_.set_ask2_volume_on_market(0);

		instrumentMessage_.set_bid3_price_on_market(0);
		instrumentMessage_.set_bid3_volume_on_market(0);
		instrumentMessage_.set_ask3_price_on_market(0);
		instrumentMessage_.set_ask3_volume_on_market(0);

		instrumentMessage_.set_bid4_price_on_market(0);
		instrumentMessage_.set_bid4_volume_on_market(0);
		instrumentMessage_.set_ask4_price_on_market(0);
		instrumentMessage_.set_ask4_volume_on_market(0);

		instrumentMessage_.set_bid5_price_on_market(0);
		instrumentMessage_.set_bid5_volume_on_market(0);
		instrumentMessage_.set_ask5_price_on_market(0);
		instrumentMessage_.set_ask5_volume_on_market(0);
	}

	// 增加时间信息
	instrumentMessage_.set_market_time(instrument_.marketTime);
	instrumentMessage_.set_local_time(instrument_.marketDataRecvOriginTime);
	// 增加时间信息 end

	// 市场机会显示
	instrumentMessage_.set_volume_increment(instrument_.volumeIncrement);
	instrumentMessage_.set_credit_multiple(instrument_.creditMultiple);
	instrumentMessage_.set_pl(instrument_.pl);
	instrumentMessage_.set_min_spread(instrument_.minSpread);
	// 市场机会显示 end
    
    instrumentMessage_.set_min_bid_spread(instrument_.minBidSpread);
    instrumentMessage_.set_min_ask_spread(instrument_.minAskSpread);

	return true;
}

void InstrumentManager::publishNewInstrument(Instrument const& instrument_)
{
	unique_ptr<TextMessage> message(_session->createTextMessage());
	message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_INSTRUMENT);
	InstrumentMessagePack instrumentMessagePack;
	auto newMessage = instrumentMessagePack.add_instrument();
	toMessage(instrument_, *newMessage);
	string text;
	if (instrumentMessagePack.SerializeToString(&text))
	{
		message->setText(text);
		_producer->send(_destinationS2C.get(), message.get());
		LOG4CPLUS_INFO(_logger, "Publish New Instrument[" << instrumentMessagePack.ShortDebugString() << "]");
	}
}

bool InstrumentManager::translateToInstrument(DatabaseInstrument const& dbins_, Instrument& instrument_)
{
	STRNCPY(instrument_.instrumentId, dbins_.instrumentId.c_str(), CHAR_SMALL_SIZE - 1);
	STRCPY(instrument_.instrumentName, dbins_.instrumentname.c_str());
	instrument_.expDate = longToExpiryDate(dbins_.expiryDate);
	if (dbins_.kind == "Call")
	{
		instrument_.isCall = CALL;
	}
	else if (dbins_.kind == "Put")
	{
		instrument_.isCall = PUT;
	}
	else if (dbins_.kind == "NA")
	{
		instrument_.isCall = NOT_APPLICABLE;
	}
	else
	{
		instrument_.isCall = CALL_PUT_UNINITIALIZED;
	}
	instrument_.strike = dbins_.strike;
	instrument_.instrumentMultiplier = dbins_.multiplier;
	STRCPY(instrument_.underlyingId, dbins_.underlyingid.c_str());
	instrument_.minimumTick = dbins_.minTick;
	instrument_.exchangeId = (ExchangeId)stoi(dbins_.exchangeId);

	try {
		instrument_.preclosePrice = stod(dbins_.precloseprice);
	}
	catch (...){
		instrument_.preclosePrice = NAN;
	}

	try {
		instrument_.presettlePrice = stod(dbins_.presettleprice);
	}
	catch (...){
		instrument_.presettlePrice = NAN;
	}

	stringToIntArray(dbins_.bidsidetradesallowed, instrument_.bidSideTradesAllowed);
	stringToIntArray(dbins_.asksidetradesallowed, instrument_.askSideTradesAllowed);
	stringToIntArray(dbins_.bidsidetradesautoclearallowed, instrument_.bidSideTradesAutoClearAllowed);
	stringToIntArray(dbins_.asksidetradesautoclearallowed, instrument_.askSideTradesAutoClearAllowed);
	stringToIntArray(dbins_.lots, instrument_.lots);

	stringToIntArray(dbins_.volatilitybidspread, instrument_.volatilityBidSpread);
	stringToIntArray(dbins_.volatilityaskspread, instrument_.volatilityAskSpread);
	stringToIntArray(dbins_.basebidspread, instrument_.baseBidSpread);
	stringToIntArray(dbins_.baseaskspread, instrument_.baseAskSpread);
	stringToIntArray(dbins_.bidSideTradingFlag, instrument_.bidSideTradingFlag);
	stringToIntArray(dbins_.askSideTradingFlag, instrument_.askSideTradingFlag);

	if (dbins_.theoreticalprice == -1)
	{
		instrument_.theoreticalPrice = NAN;
	}
	else
	{
		instrument_.theoreticalPrice = dbins_.theoreticalprice;// theoreticalprice代替theoreticalvolatility的位置
	}
	
	instrument_.hedgeVolatility = dbins_.hedgevolatility;
	instrument_.netVolumeTraded = dbins_.netVolumeTraded;
	instrument_.hitFlag = dbins_.hitFlag;
	instrument_.hitLots = dbins_.hitLots;
    instrument_.isMM = dbins_.isMM;
    instrument_.hold = dbins_.hold;

	// 新增字段
    instrument_.faderBaseVolume = dbins_.faderBaseVolume;
    instrument_.spreadCoeff = dbins_.spreadCoeff;
	// 新增字段end
	
	instrument_.bidOffset = dbins_.bidoffset;
	instrument_.askOffset = dbins_.askoffset;

	stringToIntArray(dbins_.maxRetries, instrument_.maxRetries);
	instrument_.upperLimit = dbins_.upperLimit;
	instrument_.lowerLimit = dbins_.lowerLimit;

	instrument_.totalLongPosition = dbins_.longposition;
	instrument_.totalShortPosition = dbins_.shortposition;

	instrument_.totalClosableLongPosition = dbins_.longposition;
	instrument_.totalClosableShortPosition = dbins_.shortposition;

	instrument_.todayLongPosition = dbins_.todayLongPosition;
	instrument_.todayShortPosition = dbins_.todayShortPosition;

	instrument_.todayClosableLongPosition = dbins_.todayLongPosition;
	instrument_.todayClosableShortPosition = dbins_.todayShortPosition;

	instrument_.platformId = dbins_.platformId;
	STRCPY(instrument_.refInstrumentId, dbins_.refinstrumentid.c_str());
	instrument_.instrumentType = dbins_.instrumentType;

	instrument_.minVolume = dbins_.minVolume;
	instrument_.isOnlyResponding = dbins_.isOnlyResponding;
		
	instrument_.totalCancelCount = dbins_.totalCancelCount;

	instrument_.maxTotalCancelCount = dbins_.maxTotalCancelCount;
	instrument_.totalSendCount = dbins_.totalSendCount;
	instrument_.selfOrderSentVolume = dbins_.selfOrderSentVolume;

	instrument_.statisticTradingDay = dbins_.statisticTradingDay;
	instrument_.obligationFullfilCount = dbins_.obligationFullfilCount;
	instrument_.obligationCheckCount = dbins_.obligationCheckCount;

	// 合约增加定价器字段
	instrument_._insPriceSuggestor = static_cast<PriceSuggestorSimple>(dbins_.insPricesuggestor);
	// 合约增加定价器字段end
	
	//dev新增
    instrument_.excludedFromForwardCalc = dbins_.excludedFromForwardCalc;
    instrument_.excludedFromVolatilityFit = dbins_.excludedFromVolatilityFit;
	//dev新增end

    instrument_.orderSpreadRatio = dbins_.orderSpreadRatio;
    instrument_.farThresh = dbins_.farThresh;
    instrument_.nearThresh = dbins_.nearThresh;
    instrument_.orderMinLots = dbins_.orderMinLots;
    instrument_.orderLots = dbins_.orderLots;
    instrument_.makeVolumeTotalVolume = dbins_.makeVolumeTotalVolume;
    instrument_.makeVolumeLongPosition = dbins_.makeVolumeLongPosition;
    instrument_.makeVolumeShortPosition = dbins_.makeVolumeShortPosition;
    instrument_.makeVolumeTradePercent = dbins_.makeVolumeTradePercent;
    instrument_.makeVolumeSpreadPnl = dbins_.makeVolumeSpreadPnl;
    instrument_.makeVolumePenaltyPnl = dbins_.makeVolumePenaltyPnl;

	return true;
}

bool InstrumentManager::diffMessage(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_)
{
	bool ret = false;
	double halfTick = instrument_.minimumTick * 0.5;
	double roughCompare = 0.001;
	double fineCompare = 0.0001;

	ret = diffMessageMarketData(instrument_, cachedInstrument_, message_);

	if (instrument_.totalLongPosition != cachedInstrument_.totalLongPosition)
	{
		auto totalLongPosition = instrument_.totalLongPosition;
		message_.set_total_long_position(totalLongPosition);
		cachedInstrument_.totalLongPosition = totalLongPosition;
		ret = true;
	}
	if (instrument_.totalShortPosition != cachedInstrument_.totalShortPosition)
	{
		auto totalShortPosition = instrument_.totalShortPosition;
		message_.set_total_short_position(totalShortPosition);
		cachedInstrument_.totalShortPosition = totalShortPosition;
		ret = true;
	}

	// 把删除的一些diffcheck拿回来
	if (doubleDiffCheck(instrument_.bidOffset, cachedInstrument_.bidOffset))
	{
		auto bidOffset = instrument_.bidOffset;
		message_.set_bid_offset(bidOffset);
		cachedInstrument_.bidOffset = bidOffset;
		ret = true;
	}
	if (doubleDiffCheck(instrument_.askOffset, cachedInstrument_.askOffset))
	{
		auto askOffset = instrument_.askOffset;
		message_.set_ask_offset(askOffset);
		cachedInstrument_.askOffset = askOffset;
		ret = true;
	}

	// if (instrument_.pCurve != cachedInstrument_.pCurve)
	// {
	// 	auto pCurve = instrument_.pCurve;
	// 	message_.set_curve_name(pCurve ? pCurve->getName() : "");
	// 	cachedInstrument_.pCurve = pCurve;
	// 	ret = true;
	// }

	if (instrument_.targetPosition != cachedInstrument_.targetPosition)
	{
		auto targetPosition = instrument_.targetPosition;
		message_.set_target_position(targetPosition);
		cachedInstrument_.targetPosition = targetPosition;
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

	if (instrument_.minVolume != cachedInstrument_.minVolume)
	{
		auto minVolume = instrument_.minVolume;
		message_.set_min_volume(minVolume);
		cachedInstrument_.minVolume = minVolume;
		ret = true;
	}

	if (instrument_.isOnlyResponding != cachedInstrument_.isOnlyResponding)
	{
		auto isOnlyResponding = instrument_.isOnlyResponding;
		message_.set_is_responding(isOnlyResponding);
		cachedInstrument_.isOnlyResponding = isOnlyResponding;
		ret = true;
	}

	// if (instrument_.obligatedResponseSec != cachedInstrument_.obligatedResponseSec)
	// {
	// 	auto obligatedResponseSec = instrument_.obligatedResponseSec;
	// 	message_.set_obligated_response_sec(obligatedResponseSec.count());
	// 	cachedInstrument_.obligatedResponseSec = obligatedResponseSec;
	// 	ret = true;
	// }
	// if (instrument_.maxResponseDelaySec != cachedInstrument_.maxResponseDelaySec)
	// {
	// 	auto maxResponseDelaySec = instrument_.maxResponseDelaySec;
	// 	message_.set_max_response_delay_sec(maxResponseDelaySec.count());
	// 	cachedInstrument_.maxResponseDelaySec = maxResponseDelaySec;
	// 	ret = true;
	// }

	if (instrument_.maxTotalCancelCount != cachedInstrument_.maxTotalCancelCount)
	{
		auto maxTotalCancelCount = instrument_.maxTotalCancelCount;
		message_.set_max_total_cancel_count(maxTotalCancelCount);
		cachedInstrument_.maxTotalCancelCount = maxTotalCancelCount;
		ret = true;
	}

	if (strcmp(instrument_.underlyingId, cachedInstrument_.underlyingId) != 0)
	{
		auto underlyingId = instrument_.underlyingId;
		message_.set_underlying_id(underlyingId);
		STRCPY(cachedInstrument_.underlyingId, underlyingId);
		ret = true;
	}

	if (instrument_.hitFlag != cachedInstrument_.hitFlag)
    {
        bool hitFlag = instrument_.hitFlag;
        message_.set_hit_flag(hitFlag);
        cachedInstrument_.hitFlag = hitFlag;
        ret = true;
    }

    if (instrument_.hitLots != cachedInstrument_.hitLots)
    {
        int hitLots = instrument_.hitLots;
        message_.set_hit_lots(hitLots);
        cachedInstrument_.hitLots = hitLots;
        ret = true;
    }

	if (instrument_.hold != cachedInstrument_.hold)
    {
        auto hold = instrument_.hold;
        message_.set_hold(hold);
        cachedInstrument_.hold = hold;
        ret = true;
    }

	if (instrument_.lots != cachedInstrument_.lots)
	{
		auto lots = instrument_.lots;
		for (auto v : lots) message_.add_lots(v);
		cachedInstrument_.lots = lots;
		ret = true;
	}

	if (instrument_.bidSideTradingFlag != cachedInstrument_.bidSideTradingFlag)
	{
		auto bidSideTradingFlag = instrument_.bidSideTradingFlag;
		for (auto v : bidSideTradingFlag) message_.add_bid_side_trading_flag(v);
		cachedInstrument_.bidSideTradingFlag = bidSideTradingFlag;
		ret = true;
	}
	if (instrument_.askSideTradingFlag != cachedInstrument_.askSideTradingFlag)
	{
		auto askSideTradingFlag = instrument_.askSideTradingFlag;
		for (auto v : askSideTradingFlag) message_.add_ask_side_trading_flag(v);
		cachedInstrument_.askSideTradingFlag = askSideTradingFlag;
		ret = true;
	}

	if (instrument_.bidSideHitterFlag != cachedInstrument_.bidSideHitterFlag)
	{
		auto bidSideHitterFlag = instrument_.bidSideHitterFlag;
		for (auto v : bidSideHitterFlag) message_.add_bid_side_hitter_flag(v);
		cachedInstrument_.bidSideHitterFlag = bidSideHitterFlag;
		ret = true;
	}
	if (instrument_.askSideHitterFlag != cachedInstrument_.askSideHitterFlag)
	{
		auto askSideHitterFlag = instrument_.askSideHitterFlag;
		for (auto v : askSideHitterFlag) message_.add_ask_side_hitter_flag(v);
		cachedInstrument_.askSideHitterFlag = askSideHitterFlag;
		ret = true;
	}
	if (instrument_.bidSideDimerFlag != cachedInstrument_.bidSideDimerFlag)
	{
		auto bidSideDimerFlag = instrument_.bidSideDimerFlag;
		for (auto v : bidSideDimerFlag) message_.add_bid_side_dimer_flag(v);
		cachedInstrument_.bidSideDimerFlag = bidSideDimerFlag;
		ret = true;
	}
	if (instrument_.askSideDimerFlag != cachedInstrument_.askSideDimerFlag)
	{
		auto askSideDimerFlag = instrument_.askSideDimerFlag;
		for (auto v : askSideDimerFlag) message_.add_ask_side_dimer_flag(v);
		cachedInstrument_.askSideDimerFlag = askSideDimerFlag;
		ret = true;
	}

	if (instrument_.maxRetries != cachedInstrument_.maxRetries)
	{
		auto maxRetries = instrument_.maxRetries;
		for (auto v : maxRetries) message_.add_max_retries(v);
		cachedInstrument_.maxRetries = maxRetries;
		ret = true;
	}

	if (instrument_.bidQuantity != cachedInstrument_.bidQuantity)
	{
		auto bidQuantity = instrument_.bidQuantity;
		//message_->setInt("bidQ" + to_string(l), bidQuantity);
		cachedInstrument_.bidQuantity = bidQuantity;
		//ret = true;
	}
	if (instrument_.askQuantity != cachedInstrument_.askQuantity)
	{
		auto askQuantity = instrument_.askQuantity;
		//message_->setInt("askQ" + to_string(l), askQuantity);
		cachedInstrument_.askQuantity = askQuantity;
		//ret = true;
	}

	if (DoubleArrayDiffCheck(instrument_.volatilityBidSpread, cachedInstrument_.volatilityBidSpread))
	{
		auto volatilityBidSpread = instrument_.volatilityBidSpread;
		for (auto v : volatilityBidSpread) message_.add_volatility_bid_spread(v);
		cachedInstrument_.volatilityBidSpread = volatilityBidSpread;
		ret = true;
	}
	if (DoubleArrayDiffCheck(instrument_.volatilityAskSpread, cachedInstrument_.volatilityAskSpread))
	{
		auto volatilityAskSpread = instrument_.volatilityAskSpread;
		for (auto v : volatilityAskSpread) message_.add_volatility_ask_spread(v);
		cachedInstrument_.volatilityAskSpread = volatilityAskSpread;
		ret = true;
	}

	if (DoubleArrayDiffCheck(instrument_.baseBidSpread, cachedInstrument_.baseBidSpread))
	{
		auto baseBidSpread = instrument_.baseBidSpread;
		for (auto v : baseBidSpread) message_.add_base_bid_spread(v);
		cachedInstrument_.baseBidSpread = baseBidSpread;
		ret = true;
	}
	if (DoubleArrayDiffCheck(instrument_.baseAskSpread, cachedInstrument_.baseAskSpread))
	{
		auto baseAskSpread = instrument_.baseAskSpread;
		for (auto v : baseAskSpread) message_.add_base_ask_spread(v);
		cachedInstrument_.baseAskSpread = baseAskSpread;
		ret = true;
	}

	if (instrument_.bidSideTradesAllowed != cachedInstrument_.bidSideTradesAllowed)
	{
		auto bidSideTradesAllowed = instrument_.bidSideTradesAllowed;
		for (auto v : bidSideTradesAllowed) message_.add_bid_side_trades_allowed(v);
		cachedInstrument_.bidSideTradesAllowed = bidSideTradesAllowed;
		ret = true;
	}
	if (instrument_.askSideTradesAllowed != cachedInstrument_.askSideTradesAllowed)
	{
		auto askSideTradesAllowed = instrument_.askSideTradesAllowed;
		for (auto v : askSideTradesAllowed) message_.add_ask_side_trades_allowed(v);
		cachedInstrument_.askSideTradesAllowed = askSideTradesAllowed;
		ret = true;
	}

	if (instrument_.bidSideTradesAutoClearAllowed != cachedInstrument_.bidSideTradesAutoClearAllowed)
	{
		auto bidSideTradesAutoClearAllowed = instrument_.bidSideTradesAutoClearAllowed;
		for (auto v : bidSideTradesAutoClearAllowed) message_.add_bid_side_trades_auto_clear_allowed(v);
		cachedInstrument_.bidSideTradesAutoClearAllowed = bidSideTradesAutoClearAllowed;
		ret = true;
	}
	if (instrument_.askSideTradesAutoClearAllowed != cachedInstrument_.askSideTradesAutoClearAllowed)
	{
		auto askSideTradesAutoClearAllowed = instrument_.askSideTradesAutoClearAllowed;
		for (auto v : askSideTradesAutoClearAllowed) message_.add_ask_side_trades_auto_clear_allowed(v);
		cachedInstrument_.askSideTradesAutoClearAllowed = askSideTradesAutoClearAllowed;
		ret = true;
	}

	if (instrument_.bidInternalId != cachedInstrument_.bidInternalId)
	{
		auto bidInternalId = instrument_.bidInternalId;
		//message_->setInt("bidInternalId" + to_string(l), bidInternalId);
		cachedInstrument_.bidInternalId = bidInternalId;
		//ret = true;
	}
	if (instrument_.askInternalId != cachedInstrument_.askInternalId)
	{
		auto askInternalId = instrument_.askInternalId;
		//message_->setInt("askInternalId" + to_string(l), askInternalId);
		cachedInstrument_.askInternalId = askInternalId;
		//ret = true;
	}

	if (instrument_.sensitivity != cachedInstrument_.sensitivity)
	{
		auto sensitivity = instrument_.sensitivity;
		for (auto v : sensitivity) message_.add_sensitivity(v);
		cachedInstrument_.sensitivity = sensitivity;
		ret = true;
	}

	// 把删除的一些diffcheck拿回来 end

	if (doubleDiffCheck(instrument_.upperLimit, cachedInstrument_.upperLimit, halfTick))
	{
		PriceType upperLimit = instrument_.upperLimit;
		message_.set_upper_limit(upperLimit);
		cachedInstrument_.upperLimit = upperLimit;
		ret = true;
	}
	if (doubleDiffCheck(instrument_.lowerLimit, cachedInstrument_.lowerLimit, halfTick))
	{
		PriceType lowerLimit = instrument_.lowerLimit;
		message_.set_lower_limit(lowerLimit);
		cachedInstrument_.lowerLimit = lowerLimit;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.presettlePrice, cachedInstrument_.presettlePrice, halfTick))
	{
		PriceType presettlePrice = instrument_.presettlePrice;
		message_.set_pre_settle_price(presettlePrice);
		cachedInstrument_.presettlePrice = presettlePrice;
		ret = true;
	}

	// if (strcmp(instrument_.refInstrumentId, cachedInstrument_.refInstrumentId) != 0)
	// {
	// 	auto refInstrumentId = instrument_.refInstrumentId;
	// 	message_.set_ref_instrument_id(refInstrumentId);
	// 	STRCPY(cachedInstrument_.refInstrumentId, refInstrumentId);
	// 	ret = true;
	// }

	if (instrument_.tradingStatus != cachedInstrument_.tradingStatus)
	{
		auto tradingStatus = instrument_.tradingStatus;
		message_.set_trading_status(static_cast<unsigned char>(tradingStatus.load()));
		cachedInstrument_.tradingStatus = tradingStatus;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.bidFader, cachedInstrument_.bidFader, halfTick))
	{
		auto bidFader = instrument_.bidFader;
		message_.set_bid_fader(bidFader);
		cachedInstrument_.bidFader = bidFader;
		ret = true;
	}
	if (doubleDiffCheck(instrument_.askFader, cachedInstrument_.askFader, halfTick))
	{
		auto askFader = instrument_.askFader;
		message_.set_ask_fader(askFader);
		cachedInstrument_.askFader = askFader;
		ret = true;
	}

	if (instrument_.netVolumeTraded != cachedInstrument_.netVolumeTraded)
	{
		auto netVolumeTraded = instrument_.netVolumeTraded;
		message_.set_net_volume_traded(netVolumeTraded);
		cachedInstrument_.netVolumeTraded = netVolumeTraded;
		ret = true;
	}

    if (instrument_.isMM != cachedInstrument_.isMM)
    {
        bool isMM = instrument_.isMM;
        message_.set_is_mm(isMM);
        cachedInstrument_.isMM = isMM;
        ret = true;
    }

    if (instrument_.orderSpreadRatio != cachedInstrument_.orderSpreadRatio)
    {
        auto const& orderSpreadRatio = instrument_.orderSpreadRatio;
        message_.set_order_spread_ratio(orderSpreadRatio);
		cachedInstrument_.orderSpreadRatio = orderSpreadRatio;
		ret = true;
    }

    if (instrument_.farThresh != cachedInstrument_.farThresh)
    {
        auto const& farThresh = instrument_.farThresh;
        message_.set_far_thresh(farThresh);
		cachedInstrument_.farThresh = farThresh;
		ret = true;

    }

    if (instrument_.nearThresh != cachedInstrument_.nearThresh)
    {
        auto const& nearThresh = instrument_.nearThresh;
        message_.set_near_thresh(nearThresh);
		cachedInstrument_.nearThresh = nearThresh;
		ret = true;

    }

    if (instrument_.orderMinLots != cachedInstrument_.orderMinLots)
    {
        auto const& orderMinLots = instrument_.orderMinLots; 
        message_.set_order_min_lots(orderMinLots);
		cachedInstrument_.orderMinLots = orderMinLots;
		ret = true;
    }

    if (instrument_.orderLots != cachedInstrument_.orderLots)
    {

        auto const& orderLots = instrument_.orderLots;
        message_.set_order_lots(orderLots);
		cachedInstrument_.orderLots = orderLots;
		ret = true;
    }

    if (doubleDiffCheck(instrument_.makeVolumeBidOrderPrice, cachedInstrument_.makeVolumeBidOrderPrice, halfTick))
    {
        auto const& makeVolumeBidOrderPrice = instrument_.makeVolumeBidOrderPrice;
        message_.set_make_volume_bid_order_price(makeVolumeBidOrderPrice);
		cachedInstrument_.makeVolumeBidOrderPrice = makeVolumeBidOrderPrice;
		ret = true;
    }

    if (instrument_.makeVolumeBidOrderVolume != cachedInstrument_.makeVolumeBidOrderVolume)
    {
        auto const& makeVolumeBidOrderVolume = instrument_.makeVolumeBidOrderVolume;
        message_.set_make_volume_bid_order_volume(makeVolumeBidOrderVolume);
		cachedInstrument_.makeVolumeBidOrderVolume = makeVolumeBidOrderVolume;
		ret = true;
    }

    if (doubleDiffCheck(instrument_.makeVolumeAskOrderPrice, cachedInstrument_.makeVolumeAskOrderPrice, halfTick))
    {
        auto const& makeVolumeAskOrderPrice = instrument_.makeVolumeAskOrderPrice;
        message_.set_make_volume_ask_order_price(makeVolumeAskOrderPrice);
		cachedInstrument_.makeVolumeAskOrderPrice = makeVolumeAskOrderPrice;
		ret = true;
    }

    if (instrument_.makeVolumeAskOrderVolume != cachedInstrument_.makeVolumeAskOrderVolume)
    {
        auto const& makeVolumeAskOrderVolume = instrument_.makeVolumeAskOrderVolume;
        message_.set_make_volume_ask_order_volume(makeVolumeAskOrderVolume);
		cachedInstrument_.makeVolumeAskOrderVolume = makeVolumeAskOrderVolume;
		ret = true;
    }

    if (instrument_.makeVolumeLongPosition - instrument_.makeVolumeShortPosition != cachedInstrument_.makeVolumeLongPosition - cachedInstrument_.makeVolumeShortPosition)
    {
        auto const& makeVolumeNetPosition = instrument_.makeVolumeLongPosition - instrument_.makeVolumeShortPosition;
        message_.set_make_volume_net_position(makeVolumeNetPosition);
        cachedInstrument_.makeVolumeLongPosition = instrument_.makeVolumeLongPosition;
        cachedInstrument_.makeVolumeShortPosition = instrument_.makeVolumeShortPosition;
		ret = true;
    }

    if (instrument_.makeVolumeTotalVolume != cachedInstrument_.makeVolumeTotalVolume)
    {
        auto const& makeVolumeTotalVolume = instrument_.makeVolumeTotalVolume;
        message_.set_make_volume_total_volume(makeVolumeTotalVolume);
		cachedInstrument_.makeVolumeTotalVolume = makeVolumeTotalVolume;
		ret = true;
    }

    if (instrument_.makeVolumeTradePercent != cachedInstrument_.makeVolumeTradePercent)
    {
        auto const& makeVolumeTradePercent = instrument_.makeVolumeTradePercent;
        message_.set_make_volume_trade_percent(makeVolumeTradePercent);
		cachedInstrument_.makeVolumeTradePercent = makeVolumeTradePercent;
		ret = true;
    }

    if (instrument_.makeVolumeSpreadPnl != cachedInstrument_.makeVolumeSpreadPnl)
    {
        auto const& makeVolumeSpreadPnl = instrument_.makeVolumeSpreadPnl; 
        message_.set_make_volume_spread_pnl(makeVolumeSpreadPnl);
		cachedInstrument_.makeVolumeSpreadPnl = makeVolumeSpreadPnl;
		ret = true;
    }

    if (instrument_.makeVolumePenaltyPnl != cachedInstrument_.makeVolumePenaltyPnl)
    {
        auto const& makeVolumePenaltyPnl = instrument_.makeVolumePenaltyPnl;
        message_.set_make_volume_penalty_pnl(makeVolumePenaltyPnl);
		cachedInstrument_.makeVolumePenaltyPnl = makeVolumePenaltyPnl;
		ret = true;
    }


	if (DoubleArrayDiffCheck(instrument_.bidOrderPrice, cachedInstrument_.bidOrderPrice, halfTick))
	{
		auto bidOrderPrice = instrument_.bidOrderPrice;
		for (auto v : bidOrderPrice) message_.add_bid_order_price(v);
		cachedInstrument_.bidOrderPrice = bidOrderPrice;
		ret = true;
	}
	if (DoubleArrayDiffCheck(instrument_.askOrderPrice, cachedInstrument_.askOrderPrice, halfTick))
	{
		auto askOrderPrice = instrument_.askOrderPrice;
		for (auto v : askOrderPrice) message_.add_ask_order_price(v);
		cachedInstrument_.askOrderPrice = askOrderPrice;
		ret = true;
	}

	if (instrument_.retries != cachedInstrument_.retries)
	{
		auto retries = instrument_.retries;
		for (auto v : retries) message_.add_retries(v);
		cachedInstrument_.retries = retries;
		ret = true;
	}

	if (instrument_.bidVolume != cachedInstrument_.bidVolume)
	{
		auto bidVolume = instrument_.bidVolume;
		for (auto v : bidVolume) message_.add_bid_volume(v);
		cachedInstrument_.bidVolume = bidVolume;
		ret = true;
	}

	if (instrument_.askVolume != cachedInstrument_.askVolume)
	{
		auto askVolume = instrument_.askVolume;
		for (auto v : askVolume) message_.add_ask_volume(v);
		cachedInstrument_.askVolume = askVolume;
		ret = true;
	}

	if (instrument_.bidSideTraded != cachedInstrument_.bidSideTraded)
	{
		auto bidSideTraded = instrument_.bidSideTraded;
		for (auto v : bidSideTraded) message_.add_bid_side_traded(v);
		cachedInstrument_.bidSideTraded = bidSideTraded;
		ret = true;
	}
	if (instrument_.askSideTraded != cachedInstrument_.askSideTraded)
	{
		auto askSideTraded = instrument_.askSideTraded;
		for (auto v : askSideTraded) message_.add_ask_side_traded(v);
		cachedInstrument_.askSideTraded = askSideTraded;
		ret = true;
	}

	if (instrument_.bidSideTradedToClear != cachedInstrument_.bidSideTradedToClear)
	{
		auto bidSideTradedToClear = instrument_.bidSideTradedToClear;
		for (auto v : bidSideTradedToClear) message_.add_bid_side_traded_to_clear(v);
		cachedInstrument_.bidSideTradedToClear = bidSideTradedToClear;
		ret = true;
	}

	if (instrument_.askSideTradedToClear != cachedInstrument_.askSideTradedToClear)
	{
		auto askSideTradedToClear = instrument_.askSideTradedToClear;
		for (auto v : askSideTradedToClear) message_.add_ask_side_traded_to_clear(v);
		cachedInstrument_.askSideTradedToClear = askSideTradedToClear;
		ret = true;
	}

	if (instrument_.bidSideStatus != cachedInstrument_.bidSideStatus)
	{
		auto bidSideStatus = instrument_.bidSideStatus;
		for (auto v : bidSideStatus) message_.add_bid_side_status(v);
		cachedInstrument_.bidSideStatus = bidSideStatus;
		ret = true;
	}

	if (instrument_.askSideStatus != cachedInstrument_.askSideStatus)
	{
		auto askSideStatus = instrument_.askSideStatus;
		for (auto v : askSideStatus) message_.add_ask_side_status(v);
		cachedInstrument_.askSideStatus = askSideStatus;
		ret = true;
	}

	if (instrument_.pStrategy != cachedInstrument_.pStrategy)
	{
		auto pStrategy = instrument_.pStrategy;
		for (auto v : pStrategy) message_.add_strategy_id(v ? v->getId() : -1);
		cachedInstrument_.pStrategy = pStrategy;
		ret = true;
	}

	if (instrument_.errorId != cachedInstrument_.errorId)
	{
		auto errorId = instrument_.errorId;
		for (auto v : errorId) message_.add_error_id(v);
		cachedInstrument_.errorId = errorId;
		ret = true;
	}
	
	if (doubleDiffCheck(instrument_.quoteVolatility, cachedInstrument_.quoteVolatility, fineCompare))
	{
		auto quoteVolatility = instrument_.quoteVolatility;
		message_.set_quote_volatility(quoteVolatility);
		cachedInstrument_.quoteVolatility = quoteVolatility;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.theoreticalPrice, cachedInstrument_.theoreticalPrice, halfTick))
	{
		message_.set_theoretical_price(instrument_.theoreticalPrice);
		cachedInstrument_.theoreticalPrice = instrument_.theoreticalPrice;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.suggestedMidPrice, cachedInstrument_.suggestedMidPrice, halfTick))
	{
		double suggestedMidPrice = instrument_.suggestedMidPrice;
		message_.set_suggested_mid_price(suggestedMidPrice);
		cachedInstrument_.suggestedMidPrice = suggestedMidPrice;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.pl, cachedInstrument_.pl, halfTick))
	{
		double pl = instrument_.pl;
		message_.set_pl(pl);
		message_.set_volume_increment(instrument_.volumeIncrement);
		cachedInstrument_.pl = pl;
		ret = true;
	}

	if (doubleDiffCheck(instrument_.creditMultiple, cachedInstrument_.creditMultiple, 0.001))
	{
		double creditMultiple = instrument_.creditMultiple;
		message_.set_credit_multiple(creditMultiple);
		message_.set_min_spread(instrument_.minSpread);
		cachedInstrument_.creditMultiple = creditMultiple;
		ret = true;
	}
	
    if (doubleDiffCheck(instrument_.minBidSpread, cachedInstrument_.minBidSpread, 0.001))
	{
		double minBidSpread = instrument_.minBidSpread;
		message_.set_min_bid_spread(instrument_.minBidSpread);
		cachedInstrument_.minBidSpread = minBidSpread;
		ret = true;
	}
    
    if (doubleDiffCheck(instrument_.minAskSpread, cachedInstrument_.minAskSpread, 0.001))
	{
		double minAskSpread = instrument_.minAskSpread;
		message_.set_min_ask_spread(instrument_.minAskSpread);
		cachedInstrument_.minAskSpread = minAskSpread;
		ret = true;
	}

	// 统计信息的推送 + 慢速信息推送
	if (_countSlow == _slowPeriods)
	{
		auto staticRet = diffStaticsMessage(instrument_, cachedInstrument_, message_);
		if (staticRet) 
		{
			ret = true;
		}
		// 慢速信息推送

		// 服务端推送理论波动率
		if (doubleDiffCheck(instrument_.theoreticalVolatility, cachedInstrument_.theoreticalVolatility, fineCompare))
		{
			message_.set_theoretical_volatility(instrument_.theoreticalVolatility);
			cachedInstrument_.theoreticalVolatility = instrument_.theoreticalVolatility;
			ret = true;
		}
		// 服务端推送理论波动率end

		
		if (doubleDiffCheck(instrument_.bidImpliedVolatility, cachedInstrument_.bidImpliedVolatility, fineCompare))
		{
			auto bidImpliedVolatility = instrument_.bidImpliedVolatility;
			message_.set_bid_implied_volatility(bidImpliedVolatility);
			cachedInstrument_.bidImpliedVolatility = bidImpliedVolatility;
			ret = true;
		}

		if (doubleDiffCheck(instrument_.askImpliedVolatility, cachedInstrument_.askImpliedVolatility, fineCompare))
		{
			auto askImpliedVolatility = instrument_.askImpliedVolatility;
			message_.set_ask_implied_volatility(askImpliedVolatility);
			cachedInstrument_.askImpliedVolatility = askImpliedVolatility;
			ret = true;
		}

		if (instrument_.marketTotalPos != cachedInstrument_.marketTotalPos)
		{
			auto marketTotalPos = instrument_.marketTotalPos;
			message_.set_market_total_pos(marketTotalPos);
			cachedInstrument_.marketTotalPos = marketTotalPos;
			ret = true;
		}

		if (doubleDiffCheck(instrument_.hedgeVolatility, cachedInstrument_.hedgeVolatility, roughCompare))
		{
			auto hedgeVolatility = instrument_.hedgeVolatility;
			message_.set_hedge_volatility(hedgeVolatility);
			cachedInstrument_.hedgeVolatility = hedgeVolatility;
			ret = true;
		}

		// 临时保留
		bool flag = false;
		for (int l = 0; l < MAX_LEVEL; ++l) {
			if (doubleDiffCheck(*instrument_.suggestedBidPrice[l], *cachedInstrument_.suggestedBidPrice[l]), halfTick) {
				flag = true;
			}
		}

		if (flag) {
			auto suggestedBidPrice = instrument_.suggestedBidPrice;
			for (auto v : suggestedBidPrice) message_.add_theoretical_bid_price(*v);
			cachedInstrument_.suggestedBidPrice = suggestedBidPrice;
			ret = true;
		}

		flag = false;
		for (int l = 0; l < MAX_LEVEL; ++l) {
			if (doubleDiffCheck(*instrument_.suggestedAskPrice[l], *cachedInstrument_.suggestedAskPrice[l]), halfTick) {
				flag = true;
			}
		}

		if (flag) {
			auto suggestedAskPrice = instrument_.suggestedAskPrice;
			for (auto v : suggestedAskPrice) message_.add_theoretical_ask_price(*v);
			cachedInstrument_.suggestedAskPrice = suggestedAskPrice;
			ret = true;
		}
		// 临时保留 end

		// 慢速信息推送 end
	}
	// 统计信息的推送 end


	if (ret) { // 发送时间戳
		message_.set_market_time(instrument_.marketTime);
		message_.set_local_time(instrument_.marketDataRecvOriginTime);
	}

	return ret;
}

bool InstrumentManager::diffMessageMarketData(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_)
{
	bool ret = false;
	double halfTick = instrument_.minimumTick * 0.5;
	if (instrument_.pMarketData != cachedInstrument_.pMarketData) {
		if (instrument_.pMarketData) {
			if (!cachedInstrument_.pMarketData) {
				message_.set_last_price_on_market(instrument_.pMarketData->lastPrice);
				message_.set_market_volume(instrument_.pMarketData->tradedVolume);
				message_.set_market_turnover(instrument_.pMarketData->turnover);
				message_.set_bid1_price_on_market(instrument_.pMarketData->bids[0]->price);
				message_.set_bid1_volume_on_market(instrument_.pMarketData->bids[0]->volume);
				message_.set_ask1_price_on_market(instrument_.pMarketData->asks[0]->price);
				message_.set_ask1_volume_on_market(instrument_.pMarketData->asks[0]->volume);

				message_.set_bid2_price_on_market(instrument_.pMarketData->bids[1]->price);
				message_.set_bid2_volume_on_market(instrument_.pMarketData->bids[1]->volume);
				message_.set_ask2_price_on_market(instrument_.pMarketData->asks[1]->price);
				message_.set_ask2_volume_on_market(instrument_.pMarketData->asks[1]->volume);

				message_.set_bid3_price_on_market(instrument_.pMarketData->bids[2]->price);
				message_.set_bid3_volume_on_market(instrument_.pMarketData->bids[2]->volume);
				message_.set_ask3_price_on_market(instrument_.pMarketData->asks[2]->price);
				message_.set_ask3_volume_on_market(instrument_.pMarketData->asks[2]->volume);

				message_.set_bid4_price_on_market(instrument_.pMarketData->bids[3]->price);
				message_.set_bid4_volume_on_market(instrument_.pMarketData->bids[3]->volume);
				message_.set_ask4_price_on_market(instrument_.pMarketData->asks[3]->price);
				message_.set_ask4_volume_on_market(instrument_.pMarketData->asks[3]->volume);

				message_.set_bid5_price_on_market(instrument_.pMarketData->bids[4]->price);
				message_.set_bid5_volume_on_market(instrument_.pMarketData->bids[4]->volume);
				message_.set_ask5_price_on_market(instrument_.pMarketData->asks[4]->price);
				message_.set_ask5_volume_on_market(instrument_.pMarketData->asks[4]->volume);
			} else {
				if (doubleDiffCheck(instrument_.pMarketData->lastPrice, cachedInstrument_.pMarketData->lastPrice, halfTick))
					message_.set_last_price_on_market(instrument_.pMarketData->lastPrice);
				if (instrument_.pMarketData->tradedVolume != cachedInstrument_.pMarketData->tradedVolume)
					message_.set_market_volume(instrument_.pMarketData->tradedVolume);
				if (instrument_.pMarketData->turnover != cachedInstrument_.pMarketData->turnover)
					message_.set_market_turnover(instrument_.pMarketData->turnover);

				if (doubleDiffCheck(instrument_.pMarketData->bids[0]->price, cachedInstrument_.pMarketData->bids[0]->price, halfTick))
					message_.set_bid1_price_on_market(instrument_.pMarketData->bids[0]->price);
				if (instrument_.pMarketData->bids[0]->volume != cachedInstrument_.pMarketData->bids[0]->volume)
					message_.set_bid1_volume_on_market(instrument_.pMarketData->bids[0]->volume);
				if (doubleDiffCheck(instrument_.pMarketData->asks[0]->price, cachedInstrument_.pMarketData->asks[0]->price, halfTick))
					message_.set_ask1_price_on_market(instrument_.pMarketData->asks[0]->price);
				if (instrument_.pMarketData->asks[0]->volume != cachedInstrument_.pMarketData->asks[0]->volume)
					message_.set_ask1_volume_on_market(instrument_.pMarketData->asks[0]->volume);

				if (doubleDiffCheck(instrument_.pMarketData->bids[1]->price, cachedInstrument_.pMarketData->bids[1]->price, halfTick))
					message_.set_bid2_price_on_market(instrument_.pMarketData->bids[1]->price);
				if (instrument_.pMarketData->bids[1]->volume != cachedInstrument_.pMarketData->bids[1]->volume)
					message_.set_bid2_volume_on_market(instrument_.pMarketData->bids[1]->volume);
				if (doubleDiffCheck(instrument_.pMarketData->asks[1]->price, cachedInstrument_.pMarketData->asks[1]->price, halfTick))
					message_.set_ask2_price_on_market(instrument_.pMarketData->asks[1]->price);
				if (instrument_.pMarketData->asks[1]->volume != cachedInstrument_.pMarketData->asks[1]->volume)
					message_.set_ask2_volume_on_market(instrument_.pMarketData->asks[1]->volume);

				if (doubleDiffCheck(instrument_.pMarketData->bids[2]->price, cachedInstrument_.pMarketData->bids[2]->price, halfTick))
					message_.set_bid3_price_on_market(instrument_.pMarketData->bids[2]->price);
				if (instrument_.pMarketData->bids[2]->volume != cachedInstrument_.pMarketData->bids[2]->volume)
					message_.set_bid3_volume_on_market(instrument_.pMarketData->bids[2]->volume);
				if (doubleDiffCheck(instrument_.pMarketData->asks[2]->price, cachedInstrument_.pMarketData->asks[2]->price, halfTick))
					message_.set_ask3_price_on_market(instrument_.pMarketData->asks[2]->price);
				if (instrument_.pMarketData->asks[2]->volume != cachedInstrument_.pMarketData->asks[2]->volume)
					message_.set_ask3_volume_on_market(instrument_.pMarketData->asks[2]->volume);

				if (doubleDiffCheck(instrument_.pMarketData->bids[3]->price, cachedInstrument_.pMarketData->bids[3]->price, halfTick))
					message_.set_bid4_price_on_market(instrument_.pMarketData->bids[3]->price);
				if (instrument_.pMarketData->bids[3]->volume != cachedInstrument_.pMarketData->bids[3]->volume)
					message_.set_bid4_volume_on_market(instrument_.pMarketData->bids[3]->volume);
				if (doubleDiffCheck(instrument_.pMarketData->asks[3]->price, cachedInstrument_.pMarketData->asks[3]->price, halfTick))
					message_.set_ask4_price_on_market(instrument_.pMarketData->asks[3]->price);
				if (instrument_.pMarketData->asks[3]->volume != cachedInstrument_.pMarketData->asks[3]->volume)
					message_.set_ask4_volume_on_market(instrument_.pMarketData->asks[3]->volume);

				if (doubleDiffCheck(instrument_.pMarketData->bids[4]->price, cachedInstrument_.pMarketData->bids[4]->price, halfTick))
					message_.set_bid5_price_on_market(instrument_.pMarketData->bids[4]->price);
				if (instrument_.pMarketData->bids[4]->volume != cachedInstrument_.pMarketData->bids[4]->volume)
					message_.set_bid5_volume_on_market(instrument_.pMarketData->bids[4]->volume);
				if (doubleDiffCheck(instrument_.pMarketData->asks[4]->price, cachedInstrument_.pMarketData->asks[4]->price, halfTick))
					message_.set_ask5_price_on_market(instrument_.pMarketData->asks[4]->price);
				if (instrument_.pMarketData->asks[4]->volume != cachedInstrument_.pMarketData->asks[4]->volume)
					message_.set_ask5_volume_on_market(instrument_.pMarketData->asks[4]->volume);
			}
		}
		cachedInstrument_.pMarketData = instrument_.pMarketData;
		ret = true;
	}
	return ret;
}

void InstrumentManager::handleQueryOutOfControlOrderNum()
{
	string response = "";
	for (auto& platformPair : _platformServices)
	{
		auto& pPlatform = platformPair.second;
		auto result = pPlatform->getOutOfControlOrdersNum();
		if (result.orderNum != 0 || result.quoteNum != 0)
		{
			response += PLATFORM_IDS[pPlatform->getPlatformId()] + ": order留单="s + to_string(result.orderNum) + ", quote留单=" + to_string(result.quoteNum) + "\n";
		}
	}

	unique_ptr<TextMessage> message(_session->createTextMessage());
	message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_OUT_OF_CONTROL_ORDER_NUM);
	message->setText(response);
	_producer->send(_destinationS2C.get(), message.get());
}

void InstrumentManager::handleDeleteOutOfControlOrdersRequest()
{
	LOG4CPLUS_INFO(_logger, "开始全撤在外留单...");
	for (auto& platformPair : _platformServices)
	{
		auto& pPlatform = platformPair.second;
		pPlatform->deleteOutOfControlOrders();
	}
	LOG4CPLUS_INFO(_logger, "全撤在外留单完成");
}

void InstrumentManager::deleteOutOfControlOrdersRequest()
{
	LOG4CPLUS_INFO(_logger, "开始全撤在外留单...");
	for (auto& platformPair : _platformServices)
	{
		auto& pPlatform = platformPair.second;
		pPlatform->deleteOutOfControlOrders();
	}
	LOG4CPLUS_INFO(_logger, "全撤在外留单完成");
}

void InstrumentManager::sendQueryAccountRequest()
{
	LOG4CPLUS_INFO(_logger, "开始查询账号资金...");
	for (auto& platformPair : _platformServices)
	{
		auto& pPlatform = platformPair.second;
		pPlatform->queryAccountInformation();
	}
	LOG4CPLUS_INFO(_logger, "查询账号资金完成");
}

void InstrumentManager::setAccountAsset(AccountField accountField)
{
    if(_accountField != accountField)
    {
        _accountField = accountField;
        if (ExchangeId::CZCE == accountField.exchangeId)
        {
            _accountField.available = accountField.preEquity + RiskService::getInstance().getFloatingPnL() + accountField.closeProfit - accountField.exchangeMargin - accountField.frozenMargin - accountField.commission;        
            _accountField.positionProfit = RiskService::getInstance().getFloatingPnL();
        }
        _accountUpdated = true;
    }
}

bool InstrumentManager::sendAbnormalInfo(const AbnormalInfo& info)
{
    LOG4CPLUS_DEBUG(_logger, "收到委托order请求：" << toString(info));
    int retries = 0;
    while (!_abnormalQueue.try_enqueue(info))
    {
        if (retries++ > MAX_PUSHORDERTRADE_TRIALS)
        {
            LOG4CPLUS_ERROR(_logger, "enqueue abnormal info error:" << toString(info));
            return false;
        }
    }
    return true;
}

void InstrumentManager::publishAccountAsset()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_ACCOUNT_FIELD);
	message->setDouble("exmg",_accountField.exchangeMargin);
	message->setDouble("comm",_accountField.commission);
	message->setDouble("avai",_accountField.available);
	message->setDouble("clpf",_accountField.closeProfit);
	message->setDouble("pspf",_accountField.positionProfit);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Account Message[" << _accountField.available << "]");
}

bool InstrumentManager::diffStaticsMessage(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_)
{
	bool ret = false;
	if (instrument_.obligationFullfilCount != cachedInstrument_.obligationFullfilCount)
	{
		auto obligationFullfilCount = instrument_.obligationFullfilCount;
		message_.set_obligation_fullfil_count(obligationFullfilCount);
		cachedInstrument_.obligationFullfilCount = obligationFullfilCount;
		ret = true;
	}
	if (instrument_.obligationCheckCount != cachedInstrument_.obligationCheckCount)
	{
		auto obligationCheckCount = instrument_.obligationCheckCount;
		message_.set_obligation_check_count(obligationCheckCount);
		cachedInstrument_.obligationCheckCount = obligationCheckCount;
		ret = true;
	}
	if (instrument_.totalCancelCount != cachedInstrument_.totalCancelCount)
	{
		auto totalCancelCount = instrument_.totalCancelCount;
		message_.set_total_cancel_count(totalCancelCount);
		cachedInstrument_.totalCancelCount = totalCancelCount;
		ret = true;
	}
	if (instrument_.totalSendCount != cachedInstrument_.totalSendCount)
	{
		auto totalSendCount = instrument_.totalSendCount;
		message_.set_total_send_count(totalSendCount);
		cachedInstrument_.totalSendCount = totalSendCount;
		ret = true;
	}
	if (instrument_.selfOrderSentVolume != cachedInstrument_.selfOrderSentVolume)
	{
		auto selfOrderSentVolume = instrument_.selfOrderSentVolume;
		message_.set_self_order_sent_volume(selfOrderSentVolume);
		cachedInstrument_.selfOrderSentVolume = selfOrderSentVolume;
		ret = true;
	}
	return ret;
}

void InstrumentManager::checkTradingDay(Instrument& instrument)
{
	if (instrument.statisticTradingDay != _tradingDay)
	{
		instrument.obligationFullfilCount = 0;
		instrument.obligationCheckCount = 0;
		instrument.totalCancelCount = 0;
		instrument.totalSendCount = 0;
		instrument.selfOrderSentVolume = 0;
		instrument.statisticTradingDay = _tradingDay;
        instrument.makeVolumeTotalVolume = 0;
        instrument.makeVolumeLongPosition = 0;
        instrument.makeVolumeShortPosition = 0;
        instrument.makeVolumeTradePercent = 0;
        instrument.makeVolumeSpreadPnl = 0;
        instrument.makeVolumePenaltyPnl = 0;
		DatabaseManager::getInstance().updateInstrument(instrument);
		LOG4CPLUS_DEBUG(_logger, "合约统计信息更新: instrumentId=" << instrument.instrumentId << ", tradingDay=" << instrument.statisticTradingDay);
	}
}

// dev分支新增
void InstrumentManager::deleteExpiry(Expiry* pExpiry)
{
    pExpiry->deleted = true;
    DatabaseManager::getInstance().deleteExpiry(pExpiry);
    unique_ptr<TextMessage> message(_session->createTextMessage());
    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
    message->setByteProperty("Type", (unsigned char)DELETE_EXPIRY);
    PublishExpiryDeleted protoMessage;
    protoMessage.set_product_id(pExpiry->productId);
    protoMessage.set_expiry_date(pExpiry->expDate.time_since_epoch().count());
    string text;
    if (protoMessage.SerializeToString(&text))
    {
        message->setText(text);
        _producer->send(_destinationS2C.get(), message.get());
        LOG4CPLUS_INFO(_logger, "Delete Expiry[" << protoMessage.ShortDebugString() << "]");
    }

	// 清理期限信息推送
	removeExpiryMessageChannel.write(
		[pExpiry](RemoveExpiryMessage& removeExpiry)
		{
			removeExpiry.pExpiry = pExpiry;
		}
	);
}

void InstrumentManager::handleDeleteBaseInfoRequest(TextMessage const* message_)
{
    if (!_isReady)
    {
        LOG4CPLUS_ERROR(_logger, "Delete baseInfo failed. InstrumentManager not ready");
        return;
    }
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "Delete baseInfo failed. Message is nullptr");
        return;
    }
    DeleteBaseInfoRequest request;
    if (request.ParseFromString(message_->getText()))
    {
        auto pInstrument = getInstrument(request.instrument_id());
        if (pInstrument && pInstrument->pBaseInfo)
        {
            auto pBaseInfo = pInstrument->pBaseInfo;
            DatabaseManager::getInstance().syncDeleteBaseInfo(pBaseInfo);
            unique_ptr<TextMessage> message(_session->createTextMessage());
            message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)DELETE_BASEINFO);
            PublishBaseInfoDeleted protoMessage;
            string text;
            if (protoMessage.SerializeToString(&text))
            {
                message->setText(text);
                _producer->send(_destinationS2C.get(), message.get());
            }
        }

    }
}

void InstrumentManager::publishExpiries()
{
    ExpiryMessagePackDev msgPack;
    for (int i = 0; i < _numOfExpiries; ++i)
    {
        ExpiryMessageDev message;
        Expiry& expiry = _expiries[i];
        if (!expiry.deleted)
        {
            if (diffMessage(expiry, _cachedExpiries[i], message))
            {
                message.set_exp_date(expiry.expDate.time_since_epoch().count());
                message.set_product_id(expiry.productId);
                *msgPack.add_expiry() = message;
            }
        }
    }
    if (msgPack.expiry_size() != 0)
    {
        string text;
        if (msgPack.SerializeToString(&text))
        {
            unique_ptr<TextMessage> diffMessage(_session->createTextMessage());
            diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_EXPIRY_DEV);
            diffMessage->setText(text);
            _producer->send(_destinationS2C.get(), diffMessage.get());
            // LOG4CPLUS_INFO(_logger, "PublishExpiryUpdateMessage[" << msgPack.ShortDebugString() << "]");
        }
    }
}
void InstrumentManager::publishBaseInfo(int index_)
{
    BaseInfoMessage message;
    BaseInfo& baseInfo = _baseInfo[index_];
    if (!baseInfo.pInstrument->isDeleted)
    {
        if (diffMessage(baseInfo, _cachedBaseInfo[index_], message))
        {
            message.set_instrument_id(baseInfo.pInstrument->instrumentId);
            string text;
            if (message.SerializeToString(&text))
            {
                unique_ptr<TextMessage> diffMessage(_session->createTextMessage());
                diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
                diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_BASEINFO);
                diffMessage->setText(text);
                _producer->send(_destinationS2C.get(), diffMessage.get());
                // LOG4CPLUS_INFO(_logger, "Publish BaseInfo Update Message[" << message.ShortDebugString() << "]");
            }
        }
    }
}

void InstrumentManager::publishNewExpiry(Expiry const& expiry_)
{
    unique_ptr<TextMessage> message(_session->createTextMessage());
    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_EXPIRY_DEV);
    ExpiryMessageDev expiryMessage;
    toMessage(expiry_, expiryMessage);
    string text;
    if (expiryMessage.SerializeToString(&text))
    {
        message->setText(text);
        _producer->send(_destinationS2C.get(), message.get());
        LOG4CPLUS_INFO(_logger, "Publish New Expiry[" << expiryMessage.ShortDebugString() << "]");
    }
}
void InstrumentManager::publishNewBaseInfo(BaseInfo const& baseInfo_)
{
    unique_ptr<TextMessage> message(_session->createTextMessage());
    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_BASEINFO);
    BaseInfoMessage baseInfoMessage;
    toMessage(baseInfo_, baseInfoMessage);
    string text;
    if (baseInfoMessage.SerializeToString(&text))
    {
        message->setText(text);
        _producer->send(_destinationS2C.get(), message.get());
        LOG4CPLUS_INFO(_logger, "Publish New BaseInfo[" << baseInfoMessage.ShortDebugString() << "]");
    }
}

bool InstrumentManager::toMessage(Expiry const& expiry_, ExpiryMessageDev &expiryMessage_)
{
    expiryMessage_.set_exp_date(expiry_.expDate.time_since_epoch().count());
    expiryMessage_.set_product_id(expiry_.productId);
    expiryMessage_.set_theoretical_price(expiry_.theoreticalPrice);
    expiryMessage_.set_suggested_mid_price(expiry_.suggestedMidPrice);
    expiryMessage_.set_base_offset(expiry_.baseOffset);
	expiryMessage_.set_option_forward(expiry_.optionForward);

    expiryMessage_.set_time_to_expiry(expiry_.timeToExpiry);
    expiryMessage_.set_trading_status(static_cast<int>(expiry_.tradingStatus));
    expiryMessage_.set_days_to_expiry(expiry_.daysToExpiry);
    expiryMessage_.set_base_instrument_id(expiry_.baseInstrumentId);
    expiryMessage_.set_base_instrument_multiplier(expiry_.baseInstrumentMultiplier);
    expiryMessage_.set_underlying_id(expiry_.underlyingId);
    if (expiry_.pFutureInstrument)
    {
        expiryMessage_.set_future_instrument_id(expiry_.pFutureInstrument->instrumentId);
    }
    else
    {
        expiryMessage_.set_future_instrument_id("");
    }
    if (expiry_.pCurve)
    {
        expiryMessage_.set_volatility_curve_name(expiry_.pCurve->getName());
    }
    else
    {
        expiryMessage_.set_volatility_curve_name("");
    }
    expiryMessage_.set_interest_rate(expiry_.interestRate);
    expiryMessage_.set_quote_flag(expiry_.quoteFlag);
    expiryMessage_.set_respond_flag(expiry_.respondFlag);
    expiryMessage_.set_hit_flag(expiry_.hitFlag);

    expiryMessage_.set_option_pricing_model(static_cast<int>(expiry_.optionPricingModel));
    expiryMessage_.set_obligated_response_sec(expiry_.obligatedResponseSec.count());
    expiryMessage_.set_base_adjustment(expiry_.baseAdjustment);

    expiryMessage_.set_future_hedge_intercept(expiry_.futureHedgeIntercept);
    expiryMessage_.set_future_hedge_slope(expiry_.futureHedgeSlope);
    expiryMessage_.set_future_hedge_margin(expiry_.futureHedgeMargin);
    expiryMessage_.set_future_hedge_max_position(expiry_.futureHedgeMaxPosition);
    expiryMessage_.set_future_hedge_min_intercept(expiry_.futureHedgeMinIntercept);

    expiryMessage_.set_base_spread(expiry_.baseSpread);
    expiryMessage_.set_max_base_penalty(expiry_.maxBasePenalty);
    expiryMessage_.set_max_base_penalty_risk(expiry_.maxBasePenaltyRisk);

    expiryMessage_.set_atm_spread(expiry_.atmSpread);
    expiryMessage_.set_max_atm_penalty(expiry_.maxAtmPenalty);
    expiryMessage_.set_max_atm_penalty_risk(expiry_.maxAtmPenaltyRisk);

    expiryMessage_.set_skew_spread(expiry_.skewSpread);
    expiryMessage_.set_max_skew_penalty(expiry_.maxSkewPenalty);
    expiryMessage_.set_max_skew_penalty_risk(expiry_.maxSkewPenaltyRisk);

    expiryMessage_.set_convex_spread(expiry_.convexSpread);
    expiryMessage_.set_max_convex_penalty(expiry_.maxConvexPenalty);
    expiryMessage_.set_max_convex_penalty_risk(expiry_.maxConvexPenaltyRisk);

    expiryMessage_.set_slope_spread(expiry_.slopeSpread);
    expiryMessage_.set_max_slope_penalty(expiry_.maxSlopePenalty);
    expiryMessage_.set_max_slope_penalty_risk(expiry_.maxSlopePenaltyRisk);

    expiryMessage_.set_spread(expiry_.spread);
    expiryMessage_.set_base_offset_cycle(expiry_.baseOffsetCycle);

    expiryMessage_.set_target_delta(expiry_.targetDelta);
    expiryMessage_.set_target_atm_sensi(expiry_.targetAtmSensi);
    expiryMessage_.set_target_skew_sensi(expiry_.targetSkewSensi);
    expiryMessage_.set_target_convex_sensi(expiry_.targetConvexSensi);
    expiryMessage_.set_target_pslope_sensi(expiry_.targetPslopeSensi);
    expiryMessage_.set_target_cslope_sensi(expiry_.targetCslopeSensi);

    expiryMessage_.set_quote_multiplier(expiry_.quoteMultiplier);
    expiryMessage_.set_hit_multiplier(expiry_.hitMultiplier);
    expiryMessage_.set_diming_multiplier(expiry_.dimingMultiplier);
    expiryMessage_.set_vol_panic_multiplier(expiry_.volPanicMultiplier);

    expiryMessage_.set_valid_base_spread_ratio(expiry_.validBaseSpreadRatio);
    expiryMessage_.set_forward_volume_threshold(expiry_.forwardVolumeThreshold);
    expiryMessage_.set_exchange_id(static_cast<int>(expiry_.exchangeId));
	// 旧期限迁移
	expiryMessage_.set_min_tick_multiplier(expiry_.minTickMultiplier);
	
	// 旧期限迁移end

	// 贝叶斯迁移字段
	expiryMessage_.set_obligation_lots(expiry_.obligationLots);
	expiryMessage_.set_response_delay_sec(expiry_.responseDelaySec);
	expiryMessage_.set_max_spread_alpha(expiry_.maxSpreadAlpha);

	// 贝叶斯迁移字段end

	expiryMessage_.set_future_hedge_flag(expiry_.futureHedgeFlag);

	// 大商所主力期限配置
	expiryMessage_.set_is_main_expiry(expiry_.isMainExpiry);
	// 大商所主力期限配置end

	// 增加basepenalty
	expiryMessage_.set_base_penalty(expiry_.basePenalty);
	// 增加basepenalty end

	// 回应询价迭代
	expiryMessage_.set_quote_allow_excmax_flag(expiry_.quoteAllowExcMaxFlag);
	expiryMessage_.set_quote_alone_flag(expiry_.quoteAloneFlag);
	// 回应询价迭代 end

	expiryMessage_.set_implied_vol_volume_threshold(expiry_.impliedVolVolumeThreshold);

	expiryMessage_.set_diming_flag(expiry_.dimingFlag);

    return true;
}
bool InstrumentManager::toMessage(BaseInfo const& baseInfo_, BaseInfoMessage &baseInfoMessage_)
{
    baseInfoMessage_.set_instrument_id(baseInfo_.pInstrument->instrumentId);
    baseInfoMessage_.set_dynamic_base_ref_window(baseInfo_.dynamicBaseRefWindow);
    baseInfoMessage_.set_dynamic_base_alpha(baseInfo_.dynamicBaseAlpha);
    baseInfoMessage_.set_dynamic_base_beta(baseInfo_.dynamicBaseBeta);
    baseInfoMessage_.set_dynamic_base_weight(baseInfo_.dynamicBaseWeight);
    baseInfoMessage_.set_dynamic_base_min_volume(baseInfo_.dynamicBaseMinVolume);
    baseInfoMessage_.set_spread_adjust(baseInfo_.spreadAdjust);
    baseInfoMessage_.set_price_return_std(baseInfo_.priceReturnStd);
    baseInfoMessage_.set_dynamic_base_price(baseInfo_.dynamicBasePrice);
    baseInfoMessage_.set_dynamic_base_bid_spread(baseInfo_.dynamicBaseBidSpread);
    baseInfoMessage_.set_dynamic_base_ask_spread(baseInfo_.dynamicBaseAskSpread);
	baseInfoMessage_.set_max_base_penalty(baseInfo_.maxBasePenalty);
    baseInfoMessage_.set_max_base_penalty_risk(baseInfo_.maxBasePenaltyRisk);
    baseInfoMessage_.set_cash_delta(baseInfo_.cashDelta);
    return true;
}

bool InstrumentManager::diffMessage(Expiry const& expiry_, Expiry & cachedExpiry_, ExpiryMessageDev& message_)
{
    bool ret = false;
	double roughCompare = 0.001;
	double fineCompare = 0.0001;

    if (expiry_.tradingStatus != cachedExpiry_.tradingStatus)
    {
        auto tradingStatus = expiry_.tradingStatus;
        message_.set_trading_status(static_cast<int>(tradingStatus));
        cachedExpiry_.tradingStatus = tradingStatus;
        ret = true;
    }

    if (expiry_.daysToExpiry != cachedExpiry_.daysToExpiry)
    {
        auto daysToExpiry = expiry_.daysToExpiry;
        message_.set_days_to_expiry(daysToExpiry);
        cachedExpiry_.daysToExpiry = daysToExpiry;
        ret = true;
    }

	if (doubleDiffCheck(expiry_.timeToExpiry, cachedExpiry_.timeToExpiry, fineCompare))
    {
        auto timeToExpiry = expiry_.timeToExpiry;
        message_.set_time_to_expiry(timeToExpiry);
        cachedExpiry_.timeToExpiry = timeToExpiry;
        ret = true;
    }

    if (expiry_.pCurve != cachedExpiry_.pCurve)
    {
        auto pCurve = expiry_.pCurve;
        if (pCurve)
        {
            message_.set_volatility_curve_name(pCurve->getName());
        }
        else
        {
            message_.set_volatility_curve_name("");
        }
        cachedExpiry_.pCurve = pCurve;
        ret = true;
    }

	if (expiry_.pFutureInstrument != cachedExpiry_.pFutureInstrument)
    {
        auto pFuture = expiry_.pFutureInstrument;
        if (pFuture)
        {
            message_.set_future_instrument_id(expiry_.pFutureInstrument->instrumentId);
        }
        else
        {
            message_.set_future_instrument_id("");
        }
		cachedExpiry_.pFutureInstrument = pFuture;
        ret = true;
    }

    // if (expiry_.quoteFlag != cachedExpiry_.quoteFlag)
    // {
    //     auto quoteFlag = expiry_.quoteFlag;
    //     message_.set_quote_flag(quoteFlag);
    //     cachedExpiry_.quoteFlag = quoteFlag;
    //     ret = true;
    // }

    // if (expiry_.respondFlag != cachedExpiry_.respondFlag)
    // {
    //     auto respondFlag = expiry_.respondFlag;
    //     message_.set_respond_flag(respondFlag);
    //     cachedExpiry_.respondFlag = respondFlag;
    //     ret = true;
    // }

    // if (expiry_.hitFlag != cachedExpiry_.hitFlag)
    // {
    //     auto hitFlag = expiry_.hitFlag;
    //     message_.set_hit_flag(hitFlag);
    //     cachedExpiry_.hitFlag = hitFlag;
    //     ret = true;
    // }

    if (doubleDiffCheck(expiry_.baseOffset, cachedExpiry_.baseOffset, fineCompare))
    {
        auto baseOffset = expiry_.baseOffset;
        message_.set_base_offset(baseOffset);
        cachedExpiry_.baseOffset = baseOffset;
        ret = true;
    }

    if (doubleDiffCheck(expiry_.theoreticalPrice, cachedExpiry_.theoreticalPrice, fineCompare))
    {
        auto theoreticalPrice = expiry_.theoreticalPrice;
        message_.set_theoretical_price(theoreticalPrice);
        cachedExpiry_.theoreticalPrice = theoreticalPrice;
        ret = true;
    }

    if (doubleDiffCheck(expiry_.suggestedMidPrice, cachedExpiry_.suggestedMidPrice, fineCompare))
    {
        auto suggestedMidPrice = expiry_.suggestedMidPrice;
        message_.set_suggested_mid_price(suggestedMidPrice);
        cachedExpiry_.suggestedMidPrice = suggestedMidPrice;
        ret = true;
    }

	if (doubleDiffCheck(expiry_.optionForward, cachedExpiry_.optionForward, fineCompare))
    {
        auto optionForward = expiry_.optionForward;
        message_.set_option_forward(optionForward);
        cachedExpiry_.optionForward = optionForward;
        ret = true;
    }

	// 增加basepenalty显示
	if (doubleDiffCheck(expiry_.basePenalty, cachedExpiry_.basePenalty, roughCompare))
    {
        auto basePenalty = expiry_.basePenalty;
        message_.set_base_penalty(basePenalty);
        cachedExpiry_.basePenalty = basePenalty;
        ret = true;
    }
	// 增加basepenalty显示 end

	// 回应询价迭代
	if (expiry_.quoteAllowExcMaxFlag != cachedExpiry_.quoteAllowExcMaxFlag)
    {
        auto quoteAllowExcMaxFlag = expiry_.quoteAllowExcMaxFlag;
        message_.set_quote_allow_excmax_flag(quoteAllowExcMaxFlag);
        cachedExpiry_.quoteAllowExcMaxFlag = quoteAllowExcMaxFlag;
        ret = true;
    }
	if (expiry_.quoteAloneFlag != cachedExpiry_.quoteAloneFlag)
    {
        auto quoteAloneFlag = expiry_.quoteAloneFlag;
        message_.set_quote_alone_flag(quoteAloneFlag);
        cachedExpiry_.quoteAloneFlag = quoteAloneFlag;
        ret = true;
    }
	// 回应询价迭代 end

    return ret;
}

bool InstrumentManager::diffMessage(BaseInfo const& baseInfo_, BaseInfo & cachedBaseInfo_, BaseInfoMessage& message_)
{
    bool ret = false;
	double roughCompare = 0.001;
    if (doubleDiffCheck(baseInfo_.dynamicBasePrice, cachedBaseInfo_.dynamicBasePrice, roughCompare))
    {
        auto dynamicBasePrice = baseInfo_.dynamicBasePrice;
        message_.set_dynamic_base_price(dynamicBasePrice);
        cachedBaseInfo_.dynamicBasePrice = dynamicBasePrice;
        ret = true;
    }
    if (doubleDiffCheck(baseInfo_.dynamicBaseBidSpread, cachedBaseInfo_.dynamicBaseBidSpread, roughCompare))
    {
        auto dynamicBaseBidSpread = baseInfo_.dynamicBaseBidSpread;
        message_.set_dynamic_base_bid_spread(dynamicBaseBidSpread);
        cachedBaseInfo_.dynamicBaseBidSpread = dynamicBaseBidSpread;
        ret = true;
    }
    if (doubleDiffCheck(baseInfo_.dynamicBaseAskSpread, cachedBaseInfo_.dynamicBaseAskSpread, roughCompare))
    {
        auto dynamicBaseAskSpread = baseInfo_.dynamicBaseAskSpread;
        message_.set_dynamic_base_ask_spread(dynamicBaseAskSpread);
        cachedBaseInfo_.dynamicBaseAskSpread = dynamicBaseAskSpread;
        ret = true;
    }
	if (doubleDiffCheck(baseInfo_.cashDelta, cachedBaseInfo_.cashDelta, roughCompare))
    {
        auto cashDelta = baseInfo_.cashDelta;
        message_.set_cash_delta(cashDelta);
        cachedBaseInfo_.cashDelta = cashDelta;
        ret = true;
    }
    return ret;
}

void InstrumentManager::handleUpdateExpiryRequest(TextMessage const* message_)
{
    try
    {
        if (!message_) 
        {
            LOG4CPLUS_ERROR(_logger, "Message Ptr is Null.");
            return;
        }
        ExpiryMessageDev expiryMessage;
        if (!expiryMessage.ParseFromString(message_->getText()))
        {
            LOG4CPLUS_ERROR(_logger, "Failed Parsing ExpiryMessageDev.");
            return;
        }
        // LOG4CPLUS_DEBUG(_logger, "Update Message[" << expiryMessage.ShortDebugString() << "]");
        if (!expiryMessage.IsInitialized())
        {
            LOG4CPLUS_ERROR(_logger, "Required Field Missing.");
            return;
        }
        Expiry* pExpiry = getExpiry(expiryMessage.product_id(), longToExpiryDate(expiryMessage.exp_date()));
        auto index = pExpiry - &_expiries[0];
        Expiry* pExpiryCached = &_cachedExpiries[index];
        if (pExpiry)
        {
            if (expiryMessage.has_base_offset())
            {
                pExpiry->baseOffset = expiryMessage.base_offset();
                pExpiryCached->baseOffset = expiryMessage.base_offset();
            }
            if (expiryMessage.has_base_instrument_id())
            {
                auto pBaseInstrument = getInstrument(expiryMessage.base_instrument_id());
                if (pBaseInstrument)
                {
	                strcpy(pExpiry->baseInstrumentId, expiryMessage.base_instrument_id().c_str());
                    if (!pBaseInstrument->pBaseInfo)
                    {
                        BaseInfo& baseInfo = _baseInfo[_numOfBaseInfo++];
                        baseInfo.pInstrument = pBaseInstrument;
                        pBaseInstrument->pBaseInfo = &baseInfo;
                        publishNewBaseInfo(baseInfo);
                        DatabaseManager::getInstance().upsertBaseInfo(&baseInfo);
						newBaseInfoMessageChannel.write(
							[&baseInfo](NewBaseInfoMessage& newBaseInfo)
							{
							newBaseInfo.pBaseInfo = &baseInfo;
							}
							);
                    }
					pExpiry->pBaseInstrument = pBaseInstrument;

					strcpy(pExpiryCached->baseInstrumentId, pExpiry->baseInstrumentId);
					pExpiryCached->pBaseInstrument = pExpiry->pBaseInstrument;
					pExpiry->baseOffset = NAN;
					pExpiryCached->baseOffset = NAN;

					expiryMessage.set_base_offset(pExpiry->baseOffset);
                }
				else
				{
					LOG4CPLUS_ERROR(_logger, "invalid base instrument");
					expiryMessage.set_base_instrument_id(pExpiry->baseInstrumentId);
				}
            }

            if (expiryMessage.has_base_instrument_multiplier())
            {
                pExpiry->baseInstrumentMultiplier = expiryMessage.base_instrument_multiplier();
                pExpiryCached->baseInstrumentMultiplier = expiryMessage.base_instrument_multiplier();
            }

            if (expiryMessage.has_interest_rate())
            {
                auto interestRate = expiryMessage.interest_rate();
                if (interestRate < 0)
                {
                    expiryMessage.set_interest_rate(pExpiry->interestRate);
                }
                else
                {
                    pExpiry->interestRate = interestRate;
                    pExpiryCached->interestRate = interestRate;
                }
            }
            if (expiryMessage.has_quote_flag())
            {
                pExpiry->quoteFlag = expiryMessage.quote_flag();
                pExpiryCached->quoteFlag = expiryMessage.quote_flag();
            }
            if (expiryMessage.has_respond_flag())
            {
                pExpiry->respondFlag = expiryMessage.respond_flag();
                pExpiryCached->respondFlag = expiryMessage.respond_flag();
            }
            if (expiryMessage.has_hit_flag())
            {
                pExpiry->hitFlag = expiryMessage.hit_flag();
                pExpiryCached->hitFlag = expiryMessage.hit_flag();
            }

            if (expiryMessage.has_option_pricing_model())
            {
                pExpiry->optionPricingModel = static_cast<OptionPricingModel>(expiryMessage.option_pricing_model());
                pExpiryCached->optionPricingModel = static_cast<OptionPricingModel>(expiryMessage.option_pricing_model());
            }

            if (expiryMessage.has_obligated_response_sec())
            {
                auto obligatedResponseSec = expiryMessage.obligated_response_sec();
                if (obligatedResponseSec < 0)
                {
                    expiryMessage.set_obligated_response_sec(pExpiry->obligatedResponseSec.count());
                }
                else
                {
                    pExpiry->obligatedResponseSec = std::chrono::seconds{obligatedResponseSec};
                    pExpiryCached->obligatedResponseSec = std::chrono::seconds{obligatedResponseSec};
                }
            }
            if (expiryMessage.has_base_adjustment())
            {
                pExpiry->baseAdjustment = expiryMessage.base_adjustment();
                pExpiryCached->baseAdjustment = expiryMessage.base_adjustment();
            }

            if (expiryMessage.has_future_hedge_intercept())
            {
                auto futureHedgeIntercept = expiryMessage.future_hedge_intercept();
                if (futureHedgeIntercept < 0)
                {
                    expiryMessage.set_future_hedge_intercept(pExpiry->futureHedgeIntercept);
                }
                else
                {
                    pExpiry->futureHedgeIntercept = futureHedgeIntercept;
                    pExpiryCached->futureHedgeIntercept = futureHedgeIntercept;
                }
            }
            if (expiryMessage.has_future_hedge_slope())
            {
                auto futureHedgeSlope = expiryMessage.future_hedge_slope();
                if (futureHedgeSlope < 0)
                {
                    expiryMessage.set_future_hedge_slope(pExpiry->futureHedgeSlope);
                }
                else
                {
                    pExpiry->futureHedgeSlope = futureHedgeSlope;
                    pExpiryCached->futureHedgeSlope = futureHedgeSlope;
                }
            }
            if (expiryMessage.has_future_hedge_margin())
            {
                auto futureHedgeMargin = expiryMessage.future_hedge_margin();
                if (futureHedgeMargin < 0)
                {
                    expiryMessage.set_future_hedge_margin(pExpiry->futureHedgeMargin);
                }
                else
                {
                    pExpiry->futureHedgeMargin = futureHedgeMargin;
                    pExpiryCached->futureHedgeMargin = futureHedgeMargin;
                }
            }
            if (expiryMessage.has_future_hedge_max_position())
            {
                auto futureHedgeMaxPosition = expiryMessage.future_hedge_max_position();
                if (futureHedgeMaxPosition < 0)
                {
                    expiryMessage.set_future_hedge_max_position(pExpiry->futureHedgeMaxPosition);
                }
                else
                {
                    pExpiry->futureHedgeMaxPosition = futureHedgeMaxPosition;
                    pExpiryCached->futureHedgeMaxPosition = futureHedgeMaxPosition;
                }
            }
            if (expiryMessage.has_future_hedge_min_intercept())
            {
                auto futureHedgeMinIntercept = expiryMessage.future_hedge_min_intercept();
                if (futureHedgeMinIntercept < 0)
                {
                    expiryMessage.set_future_hedge_min_intercept(pExpiry->futureHedgeMinIntercept);
                }
                else
                {
                    pExpiry->futureHedgeMinIntercept = futureHedgeMinIntercept;
                    pExpiryCached->futureHedgeMinIntercept = futureHedgeMinIntercept;
                }
            }
            if (expiryMessage.has_base_spread())
            {
                auto baseSpread = expiryMessage.base_spread();
                if (baseSpread < 0 || baseSpread < pExpiry->maxBasePenalty * 0.2)
                {
                    expiryMessage.set_base_spread(pExpiry->baseSpread);
                }
                else
                {
                    pExpiry->baseSpread = baseSpread;
                    pExpiryCached->baseSpread = baseSpread;
                }
            }
            if (expiryMessage.has_max_base_penalty())
            {
                auto maxBasePenalty = expiryMessage.max_base_penalty();
                if (maxBasePenalty < 0 || maxBasePenalty > pExpiry->baseSpread * 5.0)
                {
                    expiryMessage.set_max_base_penalty(pExpiry->maxBasePenalty);
                }
                else
                {
                    pExpiry->maxBasePenalty = maxBasePenalty;
                    pExpiryCached->maxBasePenalty = maxBasePenalty;
                }
            }
            if (expiryMessage.has_max_base_penalty_risk())
            {
                auto maxBasePenaltyRisk = expiryMessage.max_base_penalty_risk();
                if (maxBasePenaltyRisk < 0)
                {
                    expiryMessage.set_max_base_penalty_risk(pExpiry->maxBasePenaltyRisk);
                }
                else
                {
                    pExpiry->maxBasePenaltyRisk = maxBasePenaltyRisk;
                    pExpiryCached->maxBasePenaltyRisk = maxBasePenaltyRisk;
                }
            }
            if (expiryMessage.has_atm_spread())
            {
                auto atmSpread = expiryMessage.atm_spread();
                if (atmSpread < 0 || atmSpread < pExpiry->maxAtmPenalty * 0.2)
                {
                    expiryMessage.set_atm_spread(pExpiry->atmSpread);
                }
                else
                {
                    pExpiry->atmSpread = atmSpread;
                    pExpiryCached->atmSpread = atmSpread;
                }
            }
            if (expiryMessage.has_max_atm_penalty())
            {
                auto maxAtmPenalty = expiryMessage.max_atm_penalty();
                if (maxAtmPenalty < 0 || maxAtmPenalty > pExpiry->atmSpread * 5.0)
                {
                    expiryMessage.set_max_atm_penalty(pExpiry->maxAtmPenalty);
                }
                else
                {
                    pExpiry->maxAtmPenalty = maxAtmPenalty;
                    pExpiryCached->maxAtmPenalty = maxAtmPenalty;
                }
            }
            if (expiryMessage.has_max_atm_penalty_risk())
            {
                auto maxAtmPenaltyRisk = expiryMessage.max_atm_penalty_risk();
                if (maxAtmPenaltyRisk < 0)
                {
                    expiryMessage.set_max_atm_penalty_risk(pExpiry->maxAtmPenaltyRisk);
                }
                else
                {
                    pExpiry->maxAtmPenaltyRisk = maxAtmPenaltyRisk;
                    pExpiryCached->maxAtmPenaltyRisk = maxAtmPenaltyRisk;
                }
            }
            if (expiryMessage.has_skew_spread())
            {
                auto skewSpread = expiryMessage.skew_spread();
                if (skewSpread < 0)
                {
                    expiryMessage.set_skew_spread(pExpiry->skewSpread);
                }
                else
                {
                    pExpiry->skewSpread = skewSpread;
                    pExpiryCached->skewSpread = skewSpread;
                }
            }
            if (expiryMessage.has_max_skew_penalty())
            {
                auto maxSkewPenalty = expiryMessage.max_skew_penalty();
                if (maxSkewPenalty < 0)
                {
                    expiryMessage.set_max_skew_penalty(pExpiry->maxSkewPenalty);
                }
                else
                {
                    pExpiry->maxSkewPenalty = maxSkewPenalty;
                    pExpiryCached->maxSkewPenalty = maxSkewPenalty;
                }
            }
            if (expiryMessage.has_max_skew_penalty_risk())
            {
                auto maxSkewPenaltyRisk = expiryMessage.max_skew_penalty_risk();
                if (maxSkewPenaltyRisk < 0)
                {
                    expiryMessage.set_max_skew_penalty_risk(pExpiry->maxSkewPenaltyRisk);
                }
                else
                {
                    pExpiry->maxSkewPenaltyRisk = maxSkewPenaltyRisk;
                    pExpiryCached->maxSkewPenaltyRisk = maxSkewPenaltyRisk;
                }
            }
            if (expiryMessage.has_convex_spread())
            {
                auto convexSpread = expiryMessage.convex_spread();
                if (convexSpread < 0)
                {
                    expiryMessage.set_convex_spread(pExpiry->convexSpread);
                }
                else
                {
                    pExpiry->convexSpread = convexSpread;
                    pExpiryCached->convexSpread = convexSpread;
                }
            }
            if (expiryMessage.has_max_convex_penalty())
            {
                auto maxConvexPenalty = expiryMessage.max_convex_penalty();
                if (maxConvexPenalty < 0)
                {
                    expiryMessage.set_max_convex_penalty(pExpiry->maxConvexPenalty);
                }
                else
                {
                    pExpiry->maxConvexPenalty = maxConvexPenalty;
                    pExpiryCached->maxConvexPenalty = maxConvexPenalty;
                }
            }
            if (expiryMessage.has_max_convex_penalty_risk())
            {
                auto maxConvexPenaltyRisk = expiryMessage.max_convex_penalty_risk();
                if (maxConvexPenaltyRisk < 0)
                {
                    expiryMessage.set_max_convex_penalty_risk(pExpiry->maxConvexPenaltyRisk);
                }
                else
                {
                    pExpiry->maxConvexPenaltyRisk = maxConvexPenaltyRisk;
                    pExpiryCached->maxConvexPenaltyRisk = maxConvexPenaltyRisk;
                }
            }
            if (expiryMessage.has_slope_spread())
            {
                auto slopeSpread = expiryMessage.slope_spread();
                if (slopeSpread < 0)
                {
                    expiryMessage.set_slope_spread(pExpiry->slopeSpread);
                }
                else
                {
                    pExpiry->slopeSpread = slopeSpread;
                    pExpiryCached->slopeSpread = slopeSpread;
                }
            }
            if (expiryMessage.has_max_slope_penalty())
            {
                auto maxSlopePenalty = expiryMessage.max_slope_penalty();
                if (maxSlopePenalty < 0)
                {
                    expiryMessage.set_max_slope_penalty(pExpiry->maxSlopePenalty);
                }
                else
                {
                    pExpiry->maxSlopePenalty = maxSlopePenalty;
                    pExpiryCached->maxSlopePenalty = maxSlopePenalty;
                }
            }
            if (expiryMessage.has_max_slope_penalty_risk())
            {
                auto maxSlopePenaltyRisk = expiryMessage.max_slope_penalty_risk();
                if (maxSlopePenaltyRisk < 0)
                {
                    expiryMessage.set_max_slope_penalty_risk(pExpiry->maxSlopePenaltyRisk);
                }
                else
                {
                    pExpiry->maxSlopePenaltyRisk = maxSlopePenaltyRisk;
                    pExpiryCached->maxSlopePenaltyRisk = maxSlopePenaltyRisk;
                }
            }
			
            if (expiryMessage.has_spread())
            {
                auto spread = expiryMessage.spread();
                if (spread < 0)
                {
                    expiryMessage.set_spread(pExpiry->spread);
                }
                else
                {
                    pExpiry->spread = spread;
                    pExpiryCached->spread = spread;
                }
            }

            if (expiryMessage.has_base_offset_cycle())
            {
                auto baseOffsetCycle = expiryMessage.base_offset_cycle();
                if (baseOffsetCycle <= 0)
                {
                    expiryMessage.set_base_offset_cycle(pExpiry->baseOffsetCycle);
                }
                else
                {
                    pExpiry->baseOffsetCycle = baseOffsetCycle;
                    pExpiryCached->baseOffsetCycle = baseOffsetCycle;
                }
            }
            if (expiryMessage.has_target_delta())
            {
                pExpiry->targetDelta = expiryMessage.target_delta();
                pExpiryCached->targetDelta = expiryMessage.target_delta();
            }
            if (expiryMessage.has_target_atm_sensi())
            {
                pExpiry->targetAtmSensi = expiryMessage.target_atm_sensi();
                pExpiryCached->targetAtmSensi = expiryMessage.target_atm_sensi();
            }
            if (expiryMessage.has_target_skew_sensi())
            {
                pExpiry->targetSkewSensi = expiryMessage.target_skew_sensi();
                pExpiryCached->targetSkewSensi = expiryMessage.target_skew_sensi();
            }
            if (expiryMessage.has_target_convex_sensi())
            {
                pExpiry->targetConvexSensi = expiryMessage.target_convex_sensi();
                pExpiryCached->targetConvexSensi = expiryMessage.target_convex_sensi();
            }
            if (expiryMessage.has_target_pslope_sensi())
            {
                pExpiry->targetPslopeSensi = expiryMessage.target_pslope_sensi();
                pExpiryCached->targetPslopeSensi = expiryMessage.target_pslope_sensi();
            }
            if (expiryMessage.has_target_cslope_sensi())
            {
                pExpiry->targetCslopeSensi = expiryMessage.target_cslope_sensi();
                pExpiryCached->targetCslopeSensi = expiryMessage.target_cslope_sensi();
            }
            if (expiryMessage.has_quote_multiplier())
            {
                auto quoteMultiplier = expiryMessage.quote_multiplier();
                if (quoteMultiplier <= 0)
                {
                    expiryMessage.set_quote_multiplier(pExpiry->quoteMultiplier);
                }
                else
                {
                    pExpiry->quoteMultiplier = quoteMultiplier;
                    pExpiryCached->quoteMultiplier = quoteMultiplier;
                }
            }
            if (expiryMessage.has_hit_multiplier())
            {
                auto hitMultiplier = expiryMessage.hit_multiplier();
                if (hitMultiplier <= 0)
                {
                    expiryMessage.set_hit_multiplier(pExpiry->hitMultiplier);
                }
                else
                {
                    pExpiry->hitMultiplier = hitMultiplier;
                    pExpiryCached->hitMultiplier = hitMultiplier;
                }
            }
            if (expiryMessage.has_diming_multiplier())
            {
                auto dimingMultiplier = expiryMessage.diming_multiplier();
				// 不允许设置为小于1的值
                if (dimingMultiplier < 1.0)
                {
                    expiryMessage.set_diming_multiplier(pExpiry->dimingMultiplier);
                }
                else
                {
                    pExpiry->dimingMultiplier = dimingMultiplier;
                    pExpiryCached->dimingMultiplier = dimingMultiplier;
                }
            }
            if (expiryMessage.has_vol_panic_multiplier())
            {
                auto volPanicMultiplier = expiryMessage.vol_panic_multiplier();
				// 不允许设置为小于1的值
                if (volPanicMultiplier < 1.0)
                {
                    expiryMessage.set_vol_panic_multiplier(pExpiry->volPanicMultiplier);
                }
                else
                {
                    pExpiry->volPanicMultiplier = volPanicMultiplier;
                    pExpiryCached->volPanicMultiplier = volPanicMultiplier;
                }
            }
            if (expiryMessage.has_valid_base_spread_ratio())
            {
                pExpiry->validBaseSpreadRatio = expiryMessage.valid_base_spread_ratio();
                pExpiryCached->validBaseSpreadRatio = expiryMessage.valid_base_spread_ratio();
            }
            if (expiryMessage.has_forward_volume_threshold())
            {
                pExpiry->forwardVolumeThreshold = expiryMessage.forward_volume_threshold();
                pExpiryCached->forwardVolumeThreshold = expiryMessage.forward_volume_threshold();
            }

			// 贝叶斯策略迁移
			// 非法设置的过滤 每个字段都要有一个合法值范围
			if (expiryMessage.has_obligation_lots())
            {
                pExpiry->obligationLots = expiryMessage.obligation_lots();
                pExpiryCached->obligationLots = expiryMessage.obligation_lots();
            }
			if (expiryMessage.has_response_delay_sec())
            {
                pExpiry->responseDelaySec = expiryMessage.response_delay_sec();
                pExpiryCached->responseDelaySec = expiryMessage.response_delay_sec();
            }
			if (expiryMessage.has_max_spread_alpha())
            {
                pExpiry->maxSpreadAlpha = expiryMessage.max_spread_alpha();
                pExpiryCached->maxSpreadAlpha = expiryMessage.max_spread_alpha();
            }
			// 贝叶斯策略迁移 end

			// 期货对冲flag
			if (expiryMessage.has_future_hedge_flag())
            {
                pExpiry->futureHedgeFlag = expiryMessage.future_hedge_flag();
                pExpiryCached->futureHedgeFlag = expiryMessage.future_hedge_flag();
            }
			// 期货对冲flag end
			if (expiryMessage.has_diming_flag())
            {
                pExpiry->dimingFlag = expiryMessage.diming_flag();
                pExpiryCached->dimingFlag = expiryMessage.diming_flag();
            }

			// 回应询价迭代flag
			if (expiryMessage.has_quote_allow_excmax_flag())
            {
                pExpiry->quoteAllowExcMaxFlag = expiryMessage.quote_allow_excmax_flag();
                pExpiryCached->quoteAllowExcMaxFlag = expiryMessage.quote_allow_excmax_flag();
            }
			if (expiryMessage.has_quote_alone_flag())
            {
                pExpiry->quoteAloneFlag = expiryMessage.quote_alone_flag();
                pExpiryCached->quoteAloneFlag = expiryMessage.quote_alone_flag();
            }
			// 回应询价迭代flag end

			if (expiryMessage.has_implied_vol_volume_threshold())
            {
                pExpiry->impliedVolVolumeThreshold = expiryMessage.implied_vol_volume_threshold();
                pExpiryCached->impliedVolVolumeThreshold = expiryMessage.implied_vol_volume_threshold();
            }

			// 大商所主力期限设置
			// is_main_expiry
			if (expiryMessage.has_is_main_expiry())
            {
                pExpiry->isMainExpiry = expiryMessage.is_main_expiry();
                pExpiryCached->isMainExpiry = expiryMessage.is_main_expiry();
            }
			// 大商所主力期限设置 end

            if (!DatabaseManager::getInstance().upsertExpiry(pExpiry))
            {
                LOG4CPLUS_ERROR(_logger, "Dump expiry to database failed...");
            }

            unique_ptr<TextMessage> messageToSend(dynamic_cast<TextMessage*>(message_->clone()));
            messageToSend->setByteProperty("Type", (unsigned char)PUBLISH_EXPIRY_DEV);
			// 通过pack进行发送
			ExpiryMessagePackDev msgPack;
			auto newExpiry = msgPack.add_expiry();
    		*newExpiry = expiryMessage;

            string text;
            // if (expiryMessage.SerializeToString(&text))
            if (msgPack.SerializeToString(&text))
            {
                messageToSend->setText(text);
                _producer->send(_destinationS2C.get(), messageToSend.get());
                // LOG4CPLUS_INFO(_logger, "Updated: " << expiryMessage.ShortDebugString());
                LOG4CPLUS_INFO(_logger, "Updated: " << msgPack.ShortDebugString());
            }
            else
            {
                LOG4CPLUS_INFO(_logger, "Update message serialization failed: " << msgPack.ShortDebugString());
            }
            pExpiry->updated = true;
        }
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "ExpiryUpdateException:" << e.what());
    }
}
void InstrumentManager::handleUpdateBaseInfoRequest(TextMessage const* message_)
{
    try
    {
        if (!message_) 
        {
            LOG4CPLUS_ERROR(_logger, "Message Ptr is Null.");
            return;
        }
        BaseInfoMessage baseInfoMessage;
        if (!baseInfoMessage.ParseFromString(message_->getText()))
        {
            LOG4CPLUS_ERROR(_logger, "Failed Parsing BaseInfoMessage.");
            return;
        }
        LOG4CPLUS_DEBUG(_logger, "Update Message[" << baseInfoMessage.ShortDebugString() << "]");
        if (!baseInfoMessage.IsInitialized())
        {
            LOG4CPLUS_ERROR(_logger, "Required Field Missing.");
            return;
        }
        Instrument* pInstrument = getInstrument(baseInfoMessage.instrument_id());
        if (pInstrument && pInstrument->pBaseInfo)
        {
            auto pBaseInfo = pInstrument->pBaseInfo;
            auto index = pBaseInfo - &_baseInfo[0];
            BaseInfo* pBaseInfoCached = &_cachedBaseInfo[index];
            if (baseInfoMessage.has_dynamic_base_ref_window())
            {
                int dynamicBaseRefWindow = min<int>(BaseInfo::DynamicBaseMaxRefWindowSize, baseInfoMessage.dynamic_base_ref_window());
                pBaseInfo->dynamicBaseRefWindow = dynamicBaseRefWindow;
                pBaseInfoCached->dynamicBaseRefWindow = dynamicBaseRefWindow;
                baseInfoMessage.set_dynamic_base_ref_window(dynamicBaseRefWindow);
            }
            if (baseInfoMessage.has_dynamic_base_alpha())
            {
                pBaseInfo->dynamicBaseAlpha = baseInfoMessage.dynamic_base_alpha();
                pBaseInfoCached->dynamicBaseAlpha = baseInfoMessage.dynamic_base_alpha();
            }
            if (baseInfoMessage.has_dynamic_base_beta())
            {
                pBaseInfo->dynamicBaseBeta = baseInfoMessage.dynamic_base_beta();
                pBaseInfoCached->dynamicBaseBeta = baseInfoMessage.dynamic_base_beta();
            }
            if (baseInfoMessage.has_dynamic_base_weight())
            {
                pBaseInfo->dynamicBaseWeight = baseInfoMessage.dynamic_base_weight();
                pBaseInfoCached->dynamicBaseWeight = baseInfoMessage.dynamic_base_weight();
            }
            if (baseInfoMessage.has_dynamic_base_min_volume())
            {
                pBaseInfo->dynamicBaseMinVolume = baseInfoMessage.dynamic_base_min_volume();
                pBaseInfoCached->dynamicBaseMinVolume = baseInfoMessage.dynamic_base_min_volume();
            }
            if (baseInfoMessage.has_spread_adjust())
            {
                pBaseInfo->spreadAdjust = baseInfoMessage.spread_adjust();
                pBaseInfoCached->spreadAdjust = baseInfoMessage.spread_adjust();
            }
			if (baseInfoMessage.has_max_base_penalty())
            {
                pBaseInfo->maxBasePenalty = baseInfoMessage.max_base_penalty();
                pBaseInfoCached->maxBasePenalty = baseInfoMessage.max_base_penalty();
            }
            if (baseInfoMessage.has_max_base_penalty_risk())
            {
                pBaseInfo->maxBasePenaltyRisk = baseInfoMessage.max_base_penalty_risk();
                pBaseInfoCached->maxBasePenaltyRisk = baseInfoMessage.max_base_penalty_risk();
            }
			if (baseInfoMessage.has_price_return_std())
            {
                pBaseInfo->priceReturnStd = baseInfoMessage.price_return_std();
                pBaseInfoCached->priceReturnStd = baseInfoMessage.price_return_std();
            }
            if (!DatabaseManager::getInstance().upsertBaseInfo(pBaseInfo))
            {
                LOG4CPLUS_ERROR(_logger, "Dump expiry to database failed...");
            }
            unique_ptr<TextMessage> messageToSend(dynamic_cast<TextMessage*>(message_->clone()));
            messageToSend->setByteProperty("Type", (unsigned char)PUBLISH_BASEINFO);
            string text;
            if (baseInfoMessage.SerializeToString(&text))
            {
                messageToSend->setText(text);
                _producer->send(_destinationS2C.get(), messageToSend.get());
                LOG4CPLUS_INFO(_logger, "Updated: " << baseInfoMessage.ShortDebugString());
            }
            else
            {
                LOG4CPLUS_INFO(_logger, "Update message serialization failed: " << baseInfoMessage.ShortDebugString());
            }
        }
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "BaseInfoUpdateException:" << e.what());
    }
}

void InstrumentManager::handleQueryAllExpiriesRequest(cms::MapMessage const* message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (int i = 0; i < _numOfExpiries; ++i)
        {
            if (_expiries[i].deleted) continue;
            unique_ptr<TextMessage> message(_session->createTextMessage());
            message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXPIRIES);
            message->setBooleanProperty("IsLast", false);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            ExpiryMessageDev expiryMessage;
            toMessage(_expiries[i], expiryMessage);
            string text;
            if (expiryMessage.SerializeToString(&text))
            {
                message->setText(text);
                _producer->send(tmpDest.get(), message.get());
                LOG4CPLUS_INFO(_logger, "Publish All Expiries New[" << expiryMessage.ShortDebugString() << "]");
            }
        }
        unique_ptr<TextMessage> message(_session->createTextMessage());
        message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXPIRIES);
        message->setBooleanProperty("IsLast", true);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
    }
}
void InstrumentManager::handleQueryAllBaseInfoRequest(cms::MapMessage const* message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (int i = 0; i < _numOfBaseInfo; ++i)
        {
            if (_baseInfo[i].pInstrument->isDeleted) continue;
            unique_ptr<TextMessage> message(_session->createTextMessage());
            message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_BASEINFO);
            message->setBooleanProperty("IsLast", false);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            BaseInfoMessage baseInfoMessage;
            toMessage(_baseInfo[i], baseInfoMessage);
            string text;
            if (baseInfoMessage.SerializeToString(&text))
            {
                message->setText(text);
                _producer->send(tmpDest.get(), message.get());
                // LOG4CPLUS_INFO(_logger, "Publish All BaseInfo[" << baseInfoMessage.ShortDebugString() << "]");
            }
        }
        unique_ptr<TextMessage> message(_session->createTextMessage());
        message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_BASEINFO);
        message->setBooleanProperty("IsLast", true);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
    }
}

// dev分支新增 end
