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
#include "InstrumentManager.h"
#include "RiskService.h"
//#include "RootnetService.h"
#include "VolatilityService.h"
#include "DatabaseManager.h"
#include "MarketDataService.h"
#include "Strategy.h"
#include "functions.h"
#include "FTDCService.h"
#include "YieldCurveManager.h"
#include "OptionSyntheticConsolidator.h"

using namespace std;
using namespace date;
using namespace chrono;

InstrumentManager::InstrumentManager()
    : _size(0), _isReady(true), _isRefreshing(false), _isUpdating(false)
{
    _logger = log4cplus::Logger::getInstance( stringToTString("InstrumentManager"));
	_expiries = new ExpirySetting[MAX_EXPIRY_NUM];
    _instruments = new Instrument[MAX_INSTRUMENT_NUM];
}

InstrumentManager::~InstrumentManager()
{
    stopPublish();
	delete[] _expiries;
    delete[] _instruments;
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
        refresh();
        //RootnetService::getInstance().startListeningTradesOrders();
        _isReady = true;

		//consolidator鲁棒性检查
        for (int i = 0; i < _size; ++i)
        {
			if (_instruments[i].pInstrumentConsolidator)
			{
				if (_instruments[i].pInstrumentConsolidator->linkChildInstruments() == false)
				{
					LOG4CPLUS_ERROR(_logger, "Consolidator配置有误! 已清空。instrumentId:" << _instruments[i].instrumentId << ", childInstrument:" << toString(_instruments[i].pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR));
					cout << "Consolidator配置有误! instrumentId:" << _instruments[i].instrumentId << ", childInstrument:" << toString(_instruments[i].pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) << endl;
					cout << "对应Consolidator已清空, 请重新设置." << endl;
				}
			}
        }
        LOG4CPLUS_INFO(_logger, "合成合约的Child Instrument Pointer更新完成！");
		
        startPublish();
        return true;
    }
    catch(...)
    {
        // TODO: SEND OUT
        LOG4CPLUS_ERROR(_logger, "初始化Instrument Manager失败！");
        return false;
    }
}

void InstrumentManager::setupInitialValues()
{
	// 初始化ExpirySetting数组与expirySize
	_expirySize = 0;
	for (int i = 0; i < MAX_EXPIRY_NUM; ++i)
	{
		auto expirySetting = _expiries[i];

		expirySetting.underlyingId[0] = '\0';
		expirySetting.minTickMultiplier = 1;
		expirySetting.baseOffset = 0;
		expirySetting.volOffset = 0;
	}

    // 初始化Instrument数组与size
    _size = 0;
    for (int i = 0; i < MAX_INSTRUMENT_NUM; ++i)
    {
		auto instrument = _instruments[i];

        instrument.instrumentId[0] = '\0';
        instrument.instrumentName[0] = '\0';
        instrument.baseInstrumentId[0] = '\0';
        instrument.underlyingId[0] = '\0';
        instrument.platformService = nullptr;
        instrument.targetPosition = 0;
        instrument.totalLongPosition = 0;
        instrument.totalShortPosition = 0;
		instrument.totalClosableSelfLongPosition = 0;
		instrument.totalClosableSelfShortPosition = 0;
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
            instrument.internalQuoteId[j] = 0;
            instrument.sensitivity[j] = 0;
            instrument.lots[j] = 0;
            instrument.volatilityBidSpread[j] = 0;
            instrument.volatilityAskSpread[j] = 0;
            instrument.baseBidSpread[j] = 0;
            instrument.baseAskSpread[j] = 0;
        }
        //instrument.baseOffset = 0;
        instrument.theoreticalVolatility = UNINITIALIZED_UINT;
        instrument.offsetAdjustment = 0;
        instrument.volatilityAdjustment = 0;
        instrument.bidOffset = 0;
        instrument.askOffset = 0;
        instrument.bid1PriceOnMarket = 0;
        instrument.ask1PriceOnMarket = 0;
        instrument.bid1VolumeOnMarket = 0;
        instrument.ask1VolumeOnMarket = 0;
		instrument.followMarketDataRefreshFlag = false;
        instrument.callPutMapIndex = -1;
        instrument.preclosePrice = 0;
        instrument.presettlePrice = 0;
        instrument.strike = 0;
        instrument.isCall = CALL;
        instrument.instrumentMultiplier = 0;
        instrument.minimumTick = 0.0;
        instrument.minTickMultiplier = 0;
        instrument.lastRiskUpdateTime = UNINITIALIZED_UINT64T;
        instrument.theta = UNINITIALIZED_INT;
        instrument.vega = UNINITIALIZED_INT;
        instrument.skewCashGamma = UNINITIALIZED_INT;
        instrument.skewCashDelta = UNINITIALIZED_INT;
    }
}

// TODO: 保证该函数操作的原子性，即没有外部函数读取、更新Instruments的值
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
    catch(...)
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
            catch(InternalErrorCode e)
            {
                LOG4CPLUS_ERROR(_logger, "查询合约时出错！InteralErrorCode=" << e << "！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
            }
            catch(const exception &e)
            {
                LOG4CPLUS_ERROR(_logger, "查询合约时出错！原因：" << e.what() << "！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "查询合约时出错！原因未知！准备第" << retry << "/" << MAX_QUERY_RETRIES << "次重试");
            }
        }
        if (retry > MAX_QUERY_RETRIES)
        {
            LOG4CPLUS_ERROR(_logger, "查询合约时出错！超过最大重试次数:" << MAX_QUERY_RETRIES << "，放弃！");
        }
        LOG4CPLUS_INFO(_logger, "开始刷新数据库合约列表……");
        if (!DatabaseManager::getInstance().syncInsertOrUpdateInstrumentBaseInfo(instruments))
        {
            LOG4CPLUS_ERROR(_logger, "下载合约到数据库失败！");
            throw InternalErrorCode::INSTRUMENT_FILTERING_INSERT_DB_FAILURE;
        }
    }
}

// 启动、合约增删时内存及数据库的更新函数
// instruments_通常是从柜台获得，函数会比较柜台的值与数据库中存储的值，然后更新
// 对于数据库中存在但柜台中不存在的合约，合约名作特殊处理，对数据库中不存在但柜台中存在的新合约根据ignoreNonExistingValues来决定是否保存新合约
void InstrumentManager::refresh()
{
    // 1. 初始化Instrument数组，HashTable与size
    // 2. 从数据库读取所有合约
    // 3. 通过入参（一般是从柜台下载的合约），对数据库已有的合约做更新与指定柜台，对数据库没有的合约更据ignoreNonExistingValues决定是否插入
    // 4. 生成hash table
    auto const& dbInstruments = DatabaseManager::getInstance().queryAllInstruments();
	auto const& expiries = DatabaseManager::getInstance().queryAllExpiries();
    regenerate(dbInstruments, expiries);
    LOG4CPLUS_INFO(_logger, "刷新内存及数据库合约列表完成！");
	
	//己方持仓统计
	auto const& trades = DatabaseManager::getInstance().queryAllTrades();
	for (int i = 0; i < _size; ++i)
	{
		auto& instrument = _instruments[i];
		instrument.totalClosableSelfLongPosition = 0;
		instrument.totalClosableSelfShortPosition = 0;
	}
	for (auto& trade : trades)
	{
		size_t index = hashInstrumentId(trade.instrumentId);
		if (index < static_cast<size_t>(_size))
		{
			auto& instrument = _instruments[index];
			if (trade.longShort == LongShort::LONG_)
			{
				switch (trade.openClose)
				{
				case OpenClose::OPEN:
					instrument.totalClosableSelfLongPosition += trade.volumeTraded;
					break;
				case OpenClose::CLOSE:
				case OpenClose::CLOSE_TODAY:
				case OpenClose::FORCE_CLOSE:
					instrument.totalClosableSelfShortPosition -= trade.volumeTraded;
					break;
				default:
					break;
				}
			}
			else if (trade.longShort == LongShort::SHORT_)
			{
				switch (trade.openClose)
				{
				case OpenClose::OPEN:
					instrument.totalClosableSelfShortPosition += trade.volumeTraded;
					break;
				case OpenClose::CLOSE:
				case OpenClose::CLOSE_TODAY:
				case OpenClose::FORCE_CLOSE:
					instrument.totalClosableSelfLongPosition -= trade.volumeTraded;
					break;
				default:
					break;
				}
			}
		}
	}
	for (int i = 0; i < _size; ++i)
	{
		auto& instrument = _instruments[i];
		LOG4CPLUS_DEBUG(_logger, "己方成交持仓(" << i << "/" << _size << "): instrumentId=" << instrument.instrumentId << ", selfLong=" << instrument.totalClosableSelfLongPosition << ", selfShort=" << instrument.totalClosableSelfShortPosition);
	}
	LOG4CPLUS_INFO(_logger, "刷新己方成交持仓完成！");
}

// 底层函数，用于更新_instruments数组，同时重新生成所有映射；
// 只被refresh调用，避免其它函数直接使用
void InstrumentManager::regenerate(std::vector<DatabaseInstrument> const& instruments_, std::vector<ExpirySetting> const& expiries_)
{
    using CallPutMapKey = std::tuple<PlatformId, ExchangeId, std::string, ExpiryDateType, PriceType, int>;
    try
    {
		LOG4CPLUS_INFO(_logger, "开始更新内存期限列表……");
		//默认给一个空结构体，这个结构体不应被修改
		if (_expirySize == 0)
		{
			_expiries[_expirySize++] = ExpirySetting();
		}
		for (auto const& expirySetting : expiries_)
		{
			ExpiryKey expKey{ expirySetting.exchangeId, expirySetting.underlyingId, expirySetting.expDate };
			if (_expiriesMap.find(expKey) == _expiriesMap.end())
			{
				_expiries[_expirySize] = expirySetting;
				_expiriesMap[expKey] = _expirySize++;
			}
			else
			{
				_expiries[_expiriesMap[expKey]] = expirySetting;
			}
		}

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
                    MarketDataService::getInstance().onAddInstrument(instrument);
                    instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
                    instrument.daysToExpiry = OptionPricingUtility::daysToExpiryDate(instrument);

					if (instrument.statisticTradingDay != _tradingDay)
					{
						instrument.obligationFullfilCount = 0;
						instrument.obligationCheckCount = 0;
						instrument.totalCancelCount = 0;
						instrument.totalSendCount = 0;
						instrument.selfOrderSentVolume = 0;
						instrument.statisticTradingDay = _tradingDay;
						DatabaseManager::getInstance().updateInstrument(instrument);
						LOG4CPLUS_DEBUG(_logger, "合约统计信息更新: instrumentId=" << instrument.instrumentId << ", tradingDay=" << instrument.statisticTradingDay);
					}

					if (instrument.instrumentType == InstrumentType::Options)
					{
						ExpiryKey expKey{ instrument.exchangeId, instrument.underlyingId, instrument.expDate };
						auto expIt = _expiriesMap.find(expKey);
						if (expIt != _expiriesMap.end())
						{
							instrument.pExpiry = &_expiries[expIt->second];
							_expiriesToInstrumentIdSetsMap[expKey].insert(instrument.instrumentIndex);
						}
						else
						{
							ExpirySetting newExpiry;
							newExpiry.exchangeId = instrument.exchangeId;
							strcpy(newExpiry.underlyingId, instrument.underlyingId);
							newExpiry.expDate = instrument.expDate;
							newExpiry.minTickMultiplier = instrument.minTickMultiplier;
							bool ret = DatabaseManager::getInstance().syncUpsertExpiry(newExpiry);
							if (ret)
							{
								ExpirySetting& expiry = _expiries[_expirySize];
								expiry = newExpiry;
								instrument.pExpiry = &expiry;
								_expiriesToInstrumentIdSetsMap[expKey].insert(instrument.instrumentIndex);
								_expiriesMap[expKey] = _expirySize++;

								unique_ptr<MapMessage> message(_session->createMapMessage());
								message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
								message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_EXPIRY);
								toMapMessage(expiry, message);
								_producer->send(_destinationS2C.get(), message.get());
								LOG4CPLUS_INFO(_logger, "Publish New Expiry[" << toString(message.get()) << "]");
							}
							else
							{
								LOG4CPLUS_ERROR(_logger, "生成新期限失败！[" << toString(newExpiry) << "]");
							}
						}
					}
					else
					{
						instrument.pExpiry = &_expiries[0];
					}

                    unique_ptr<MapMessage> message(_session->createMapMessage());
                    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
                    message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_INSTRUMENT);
                    toMapMessage(instrument, message);
                    _producer->send(_destinationS2C.get(), message.get());
                    LOG4CPLUS_INFO(_logger, "Publish New Instrument[" << toString(message.get()) << "]");
                }
                else
                {
                    Instrument& instrument = _instruments[_size];
                    translateToInstrument(dbInstrument, instrument);
                    CallPutMapKey key{instrument.platformId, instrument.exchangeId, instrument.underlyingId, instrument.expDate, instrument.strike, instrument.instrumentMultiplier};
                    std::vector<int>& v = callPutMap[key];
                    v.push_back(_size);
                    atomic_store(&(instrument.pCurve), VolatilityService::getInstance().getCurrentVolatilityCurve(instrument.exchangeId, instrument.underlyingId, instrument.expDate));
                    instrument.instrumentIndex = _size;
                    
                    if (instrument.baseInstrumentId[0] == '\0') STRCPY(instrument.baseInstrumentId, instrument.underlyingId);
                    auto it =_platformServices.find(instrument.platformId);
                    if (it != _platformServices.end())
                    {
                        instrument.platformService = it->second;
                    }
                    INSTRUMENT_HASH_TABLE[instrument.instrumentId] = _size++;
                    instrument.tradingStatus = MarketDataService::getInstance().getTradingStatus(instrument.exchangeId, instrument.underlyingId);
                    MarketDataService::getInstance().onAddInstrument(instrument);
                    instrument.daysToExpiry = OptionPricingUtility::daysToExpiryDate(instrument);

					if (instrument.statisticTradingDay != _tradingDay)
					{
						instrument.obligationFullfilCount = 0;
						instrument.obligationCheckCount = 0;
						instrument.totalCancelCount = 0;
						instrument.totalSendCount = 0;
						instrument.selfOrderSentVolume = 0;
						instrument.statisticTradingDay = _tradingDay;
						DatabaseManager::getInstance().updateInstrument(instrument);
						LOG4CPLUS_DEBUG(_logger, "合约统计信息更新: instrumentId=" << instrument.instrumentId << ", tradingDay=" << instrument.statisticTradingDay);
					}

					LOG4CPLUS_DEBUG(_logger, "Size is:" << _size << ", New Instrument is " << toString(instrument));

					if (instrument.instrumentType == InstrumentType::Options)
					{
						ExpiryKey expKey{ instrument.exchangeId, instrument.underlyingId, instrument.expDate };
						auto expIt = _expiriesMap.find(expKey);
						if (expIt != _expiriesMap.end())
						{
							instrument.pExpiry = &_expiries[expIt->second];
							_expiriesToInstrumentIdSetsMap[expKey].insert(instrument.instrumentIndex);
						}
						else
						{
							ExpirySetting newExpiry;
							newExpiry.exchangeId = instrument.exchangeId;
							strcpy(newExpiry.underlyingId, instrument.underlyingId);
							newExpiry.expDate = instrument.expDate;
							newExpiry.minTickMultiplier = instrument.minTickMultiplier;
							bool ret = DatabaseManager::getInstance().syncUpsertExpiry(newExpiry);
							if (ret)
							{
								ExpirySetting& expiry = _expiries[_expirySize];
								expiry = newExpiry;
								instrument.pExpiry = &expiry;
								_expiriesToInstrumentIdSetsMap[expKey].insert(instrument.instrumentIndex);
								_expiriesMap[expKey] = _expirySize++;

								unique_ptr<MapMessage> message(_session->createMapMessage());
								message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
								message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_EXPIRY);
								toMapMessage(expiry, message);
								_producer->send(_destinationS2C.get(), message.get());
								LOG4CPLUS_INFO(_logger, "Publish New Expiry[" << toString(message.get()) << "]");
							}
							else
							{
								LOG4CPLUS_ERROR(_logger, "生成新期限失败！[" << toString(newExpiry) << "]");
							}
						}
					}
					else
					{
						instrument.pExpiry = &_expiries[0];
					}

                    unique_ptr<MapMessage> message(_session->createMapMessage());
                    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
                    message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_INSTRUMENT);
                    toMapMessage(instrument, message);
                    _producer->send(_destinationS2C.get(), message.get());
                    VolatilityService::getInstance().onNewInstrument(&instrument);
                    LOG4CPLUS_INFO(_logger, "Publish New Instrument[" << toString(message.get()) << "]");
                }
            }
            else
            {
                auto &currentInstrument = _instruments[it->second];
                if (dbInstrument.platformId == currentInstrument.platformId && static_cast<ExchangeId>(stoi(dbInstrument.exchangeId)) == currentInstrument.exchangeId)
                {
                    currentInstrument.isDeleted = false;

					if (currentInstrument.statisticTradingDay != _tradingDay)
					{
						currentInstrument.obligationFullfilCount = 0;
						currentInstrument.obligationCheckCount = 0;
						currentInstrument.totalCancelCount = 0;
						currentInstrument.totalSendCount = 0;
						currentInstrument.selfOrderSentVolume = 0;
						currentInstrument.statisticTradingDay = _tradingDay;
						DatabaseManager::getInstance().updateInstrument(currentInstrument);
						LOG4CPLUS_DEBUG(_logger, "合约统计信息更新: instrumentId=" << currentInstrument.instrumentId << ", tradingDay=" << currentInstrument.statisticTradingDay);
					}

					if (currentInstrument.instrumentType == InstrumentType::Options)
					{
						ExpiryKey expKey{ currentInstrument.exchangeId, currentInstrument.underlyingId, currentInstrument.expDate };
						auto expIt = _expiriesMap.find(expKey);
						if (expIt != _expiriesMap.end())
						{
							currentInstrument.pExpiry = &_expiries[expIt->second];
							_expiriesToInstrumentIdSetsMap[expKey].insert(currentInstrument.instrumentIndex);
						}
						else
						{
							ExpirySetting newExpiry;
							newExpiry.exchangeId = currentInstrument.exchangeId;
							strcpy(newExpiry.underlyingId, currentInstrument.underlyingId);
							newExpiry.expDate = currentInstrument.expDate;
							newExpiry.minTickMultiplier = currentInstrument.minTickMultiplier;
							bool ret = DatabaseManager::getInstance().syncUpsertExpiry(newExpiry);
							if (ret)
							{
								ExpirySetting& expiry = _expiries[_expirySize];
								expiry = newExpiry;
								currentInstrument.pExpiry = &expiry;
								_expiriesToInstrumentIdSetsMap[expKey].insert(currentInstrument.instrumentIndex);
								_expiriesMap[expKey] = _expirySize++;
							}
							else
							{
								LOG4CPLUS_ERROR(_logger, "生成新期限失败！[" << toString(newExpiry) << "]");
							}
						}
					}
					else
					{
						currentInstrument.pExpiry = &_expiries[0];
					}
                }
                else
                {
                    LOG4CPLUS_WARN(_logger, "Instrument[" << dbInstrument.instrumentId << "] already exists...");
                }
            }
        }
        LOG4CPLUS_INFO(_logger, "内存合约列表更新完成！");

		for (int i = 0; i < _expirySize; ++i)
		{
			LOG4CPLUS_INFO(_logger, "期限数据：" << toString(_expiries[i]));
		}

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
                    ss << (p.isCall? "CALL" : "PUT") << "-" << p.strike << "-" << p.instrumentId << "-" << p.expDate << "]" << std::endl;
                }
            }
        }
        LOG4CPLUS_INFO(_logger, "Call-put Map构造完成！");
        for (int i = 0; i < _size; ++i)
        {
            int baseInstrumentIndex = hashInstrumentId(_instruments[i].baseInstrumentId);
            if (baseInstrumentIndex >= 0)
            {
                _instruments[i].pBaseInstrument = &_instruments[baseInstrumentIndex];
            }
            else
            {
                strcpy(_instruments[i].baseInstrumentId, "");
            }
        }
        LOG4CPLUS_INFO(_logger, "Base Instrument Pointer更新完成！");
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "内存合约列表更新失败, 原因:" << e.what());
        throw InternalErrorCode::INSTRUMENT_REFRESH_ERROR;
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "内存合约列表更新失败！");
        throw InternalErrorCode::INSTRUMENT_REFRESH_ERROR;
    }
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
                    for (int i = 0; i < _size; i++)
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
                for (int i = 0; i < _size; i++)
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
    for (auto const& instrumentId : instrumentIds_)
    {
        auto index = hashInstrumentId(instrumentId);
        if (index < 0 || index >= _size)
            continue;
        auto& instrument = _instruments[index];
        switch(instrument.instrumentType)
        {
            case InstrumentType::Consolidate:
                DatabaseManager::getInstance().syncDeleteInstrument(instrument);
                instrument.pInstrumentConsolidator.reset();
                break;
            default:
                break;
        }
        _instruments[index].isDeleted = true;
        lock_guard<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
        INSTRUMENT_HASH_TABLE.erase(instrumentId);
        _deletedInstrumentMap[instrumentId] = index;
        for (int i = 0; i < _size; ++i)
        {
            if (strcmp(_instruments[i].baseInstrumentId, instrumentId.c_str()) == 0)
            {
                _instruments[i].pBaseInstrument = nullptr;
                strcpy(_instruments[i].baseInstrumentId, "");
            }
        }

		if (instrument.instrumentType == InstrumentType::Options)
		{
			ExpiryKey expKey{ instrument.exchangeId, instrument.underlyingId, instrument.expDate };
			auto& expirySet = _expiriesToInstrumentIdSetsMap[expKey];
			expirySet.erase(index);
			if (expirySet.empty() && _expiriesMap.find(expKey) != _expiriesMap.end())
			{
				auto expIndex = _expiriesMap[expKey];
				auto& expiry = _expiries[expIndex];
				expiry.isDeleted = true;
				DatabaseManager::getInstance().syncUpsertExpiry(expiry);
				publishExpiry(expIndex);
			}
		}

        MarketDataService::getInstance().onRemoveInstrument(instrument);
    }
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

ExpirySetting* InstrumentManager::getExpiries()
{
	if (!_isReady)
	{
		LOG4CPLUS_ERROR(_logger, "获取期限列表失败！InstrumentManager未就绪！");
		return nullptr;
	}
	return _expiries;
}

int InstrumentManager::getInstrumentsSize() const
{
    if (!_isReady)
    {
        LOG4CPLUS_ERROR(_logger, "获取合约列表大小失败！InstrumentManager未就绪！");
        return 0;
    }
    return _size;
}

int InstrumentManager::getExpiriesSize() const
{
	if (!_isReady)
	{
		LOG4CPLUS_ERROR(_logger, "获取期限列表大小失败！InstrumentManager未就绪！");
		return 0;
	}
	return _expirySize;
}

// 一个Update没有结束前不会有另一个Update运行，所以当useSyncPersist_=true时慎用
// refreshing与updating之间须要由人工保证不冲突
bool InstrumentManager::updateInstrument( Instrument const& instrument_, bool persistToDB_, bool useSyncPersist_)
{
    if (!_isReady)
    {
        LOG4CPLUS_ERROR(_logger, "更新合约失败！InstrumentManager未就绪！Instrument=[" << toString(instrument_) << "]");
        return false;
    }
    bool isUpdating = false;
    if (_isUpdating.compare_exchange_strong(isUpdating, true) == false)
    {
        // TODO SEND OUT
        LOG4CPLUS_INFO(_logger, "正在更新Instruments，无法重新更新！Instruments=" << toString(instrument_) << "]");
        return false;
    }
    try
    {
        string instrumentId = instrument_.instrumentId;
        int instrumentIndex = hashInstrumentId(instrumentId.c_str());
        if (instrumentIndex < 0)
        {
            LOG4CPLUS_ERROR(_logger, "更新合约时找不到目标合约的instrumentId！Instrument=[" << toString(instrument_) << "]");
            _isUpdating = false;
            return false;
        }
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        instruments[instrumentIndex] = instrument_;
        if (persistToDB_)
        {
            if (useSyncPersist_)
            {
                if (!DatabaseManager::getInstance().syncUpdateInstrument(instruments[instrumentIndex]))
                {
                    _isUpdating = false;
                    LOG4CPLUS_ERROR(_logger, "更新内存合约成功，但无法更新数据库！Instrument=[" << toString(instrument_) << "]");
                    return false;
                }
            }
            else
            {
                DatabaseManager::getInstance().updateInstrument(instruments[instrumentIndex]);
            }
        }
        _isUpdating = false;
        return true;
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "更新合约时出错！原因：" << e.what() << "！Instrument=[" << toString(instrument_) << "]");
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "更新合约时出错！原因未知！Instrument=[" << toString(instrument_) << "]");
    }
    _isUpdating = false;
    return false;
}

void InstrumentManager::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_INSTRUMENTS:
            handleQueryAllInstrumentsRequest(mapMessage);
            break;
        case QUERY_ALL_EXCHANGE_AND_UNDERLYINGS:
            handleQueryAllExchangeAndUnderlyingsRequest(mapMessage);
            break;
        case ADD_INSTRUMENT:
            handleAddInstrumentRequest(mapMessage);
            break;
        case ASYNC_UPDATE_INSTRUMENT:
            handleUpdateInstrumentRequest(mapMessage);
            break;
		case ASYNC_UPDATE_EXPIRY:
			handleUpdateExpiryRequest(mapMessage);
			break;
        case DOWNLOAD_INSTRUMENT_BY_CONDITION:
            handleDownloadInstrumentByConditionRequest(mapMessage);
            break;
        case DELETE_INSTRUMENT_BY_CONDITION:
            handleDeleteInstrumentByConditionRequest(mapMessage);
            break;
        case CLEANUP_EXPIRED_INSTRUMENTS:
            handleCleanupExpiredInstrumentsRequest(mapMessage);
            break;
        default:
            break;
    }
}

void InstrumentManager::handleAddInstrumentRequest(MapMessage const* message_)
{
    try
    {
        Instrument& instrument = _instruments[_size];
        strcpy(instrument.instrumentId, message_->getString("inid").c_str());
        strcpy(instrument.underlyingId, message_->getString("ulid").c_str());
        instrument.exchangeId = static_cast<ExchangeId>(message_->getByte("exid"));
        instrument.instrumentType = static_cast<InstrumentType>(message_->getByte("intp"));
        instrument.expDate = longToExpiryDate(message_->getLong("expd"));
        instrument.minimumTick = message_->getDouble("mitk");
        instrument.minTickMultiplier = instrument.minimumTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);
        //instrument.baseOffset = 0;
        instrument.isCall = CallPutType::NOT_APPLICABLE;
		
		if (instrument.instrumentType == InstrumentType::Options)
		{
			ExpiryKey expKey{ instrument.exchangeId, instrument.underlyingId, instrument.expDate };
			auto expIt = _expiriesMap.find(expKey);
			if (expIt != _expiriesMap.end())
			{
				instrument.pExpiry = &_expiries[expIt->second];
			}
			else
			{
				ExpirySetting newExpiry;
				newExpiry.exchangeId = instrument.exchangeId;
				strcpy(newExpiry.underlyingId, instrument.underlyingId);
				newExpiry.expDate = instrument.expDate;
				newExpiry.minTickMultiplier = instrument.minTickMultiplier;
				bool ret = DatabaseManager::getInstance().syncUpsertExpiry(newExpiry);
				if (ret)
				{
					ExpirySetting& expiry = _expiries[_expirySize];
					expiry = newExpiry;
					instrument.pExpiry = &expiry;
					_expiriesMap[expKey] = _expirySize++;
					publishNewExpiry(expiry);
				}
				else
				{
					LOG4CPLUS_ERROR(_logger, "生成新期限失败！[" << toString(newExpiry) << "]");
				}
			}
		}
		else
		{
			instrument.pExpiry = &_expiries[0];
		}
        
		auto consolidatorType = static_cast<ConsolidatorType>(message_->getByte("cstp"));
        switch (consolidatorType)
        {
            case ConsolidatorType::OptionSynthetic:
                instrument.pInstrumentConsolidator = make_shared<OptionSyntheticConsolidator>(instrument.exchangeId, instrument.underlyingId, instrument.expDate, &instrument);
                for (auto instrumentId : split(message_->getString("ciid"), INNER_LEVEL_1_DELIMINATOR))
                {
                    instrument.pInstrumentConsolidator->addInstrument(instrumentId);
                }
				if (instrument.pInstrumentConsolidator->linkChildInstruments() == false)
				{
					LOG4CPLUS_ERROR(_logger, "Consolidator配置有误! 已清空。instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR));
					cout << "Consolidator配置有误! instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) << endl;
					cout << "对应Consolidator已清空, 请重新设置." << endl;
				}
                break;
            default:
                break;
        }
        unique_lock<shared_mutex> lock(HASH_INSTRUMENT_MUTEX);
        auto it = INSTRUMENT_HASH_TABLE.find(instrument.instrumentId);
        if (it != INSTRUMENT_HASH_TABLE.end())
        {
            LOG4CPLUS_ERROR(_logger, "添加合约出错，该ID已存在:" << instrument.instrumentId);
            return;
        }
        INSTRUMENT_HASH_TABLE[instrument.instrumentId] = _size;
        ++_size;
        lock.unlock();
        if (!DatabaseManager::getInstance().syncInsertInstrument(instrument))
        {
            LOG4CPLUS_ERROR(_logger, "将新加合约数据写入数据库失败...");
        }
        VolatilityService::getInstance().onNewInstrument(&_instruments[_size - 1]);
        publishNewInstrument(instrument);
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "添加新合约发生错误:" << e.what());

    }
}

void InstrumentManager::handleUpdateExpiryRequest(cms::MapMessage const* message_)
{
	try
	{
		auto exchangeId = static_cast<ExchangeId>(message_->getByte("exid"));
		auto underlyingId = message_->getString("ulid");
		auto expDate = longToExpiryDate(message_->getLong("expd"));
		
		ExpiryKey expKey{ exchangeId, underlyingId, expDate };
		auto expIt = _expiriesMap.find(expKey);
		if (expIt == _expiriesMap.end())
		{
			return;
		}

		auto& expiry = _expiries[expIt->second];
		auto& cachedExpiry = _cachedExpiries[expIt->second];
		for (auto const& key : message_->getMapNames())
		{
			if (key == "bost")
			{
				auto baseOffset = message_->getInt(key);
				expiry.baseOffset = baseOffset;
				cachedExpiry.baseOffset = baseOffset;
			}
			else if (key == "vost")
			{
				auto volOffset = message_->getInt(key);
				expiry.volOffset = volOffset;
				cachedExpiry.volOffset = volOffset;
			}
			else if (key == "pmdm")
			{
				auto panicModeMultiplier = message_->getInt(key);
				if (panicModeMultiplier < (int)DOUBLE_MULTIPLIER) panicModeMultiplier = DOUBLE_MULTIPLIER;//此数必为非负
				expiry.panicModeMultiplier = panicModeMultiplier;
				cachedExpiry.panicModeMultiplier = panicModeMultiplier;
			}
			else if (key == "smmt")
			{
				auto spreadManualMultiplier = message_->getInt(key);
				if (spreadManualMultiplier < 0) spreadManualMultiplier = 0;//此数必为非负
				expiry.spreadManualMultiplier = spreadManualMultiplier;
				cachedExpiry.spreadManualMultiplier = spreadManualMultiplier;
			}
		}
		if (!DatabaseManager::getInstance().syncUpdateExpiry(expiry))
		{
			LOG4CPLUS_ERROR(_logger, "将更新期限数据写入数据库失败...");
		}
		unique_ptr<MapMessage> messageToSend(dynamic_cast<MapMessage*>(message_->clone()));
		messageToSend->setByteProperty("Type", (unsigned char)PUBLISH_EXPIRY);
		_producer->send(_destinationS2C.get(), messageToSend.get());
		LOG4CPLUS_INFO(_logger, "Updated expiry: " << toString(messageToSend.get()));
		LOG4CPLUS_INFO(_logger, "Updated expiry: expiry=" << toString(expiry) << ", cachedExpiry=" << toString(cachedExpiry));
	}
	catch (cms::CMSException &e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when updating expiry:" << e.what());
	}
	catch (exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "exception when updating expiry:" << e.what());
	}
}

void InstrumentManager::handleUpdateInstrumentRequest(MapMessage const* message_)
{
    try
    {
        if (!message_->itemExists("inid"))
        {
            LOG4CPLUS_ERROR(_logger, "Instrument Update消息没有InstrumentId信息.");
            return;
        }

        smatch matchResult;
        auto instrumentIndex = hashInstrumentId(message_->getString("inid"));
        Instrument &instrument = _instruments[instrumentIndex];
        Instrument &cachedInstrument = _cachedInstruments[instrumentIndex];
        for (auto const& key : message_->getMapNames())
        {
			if (key == "osad")
            {
                auto offsetAdjustment = message_->getInt(key);
                instrument.offsetAdjustment = offsetAdjustment;
                cachedInstrument.offsetAdjustment = offsetAdjustment;
            }
            else if (key == "voad")
            {
                auto volatilityAdjustment = message_->getInt(key);
                instrument.volatilityAdjustment = volatilityAdjustment;
                cachedInstrument.volatilityAdjustment = volatilityAdjustment;
            }
            else if (key == "oBid")
            {
                auto bidOffset = message_->getInt(key);
                instrument.bidOffset = bidOffset;
                cachedInstrument.bidOffset = bidOffset;
            }
            else if (key == "oAsk")
            {
                auto askOffset = message_->getInt(key);
                instrument.askOffset = askOffset;
                cachedInstrument.askOffset = askOffset;
            }
            else if (key == "biid")
            {
                auto baseInstrumentId = message_->getString(key);
                auto index = hashInstrumentId(baseInstrumentId);
                if (index >= 0 && index < _size)
                {
                    STRCPY(instrument.baseInstrumentId, baseInstrumentId.c_str());
                    instrument.pBaseInstrument = &_instruments[index];
                    if(instrument.pInstrumentConsolidator) 
                    {
						if (instrument.pInstrumentConsolidator->linkChildInstruments() == false)
						{
							LOG4CPLUS_ERROR(_logger, "Consolidator配置有误! 已清空。instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR));
							cout << "Consolidator配置有误! instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) << endl;
							cout << "对应Consolidator已清空, 请重新设置." << endl;
						}
                    }
                }
                else
                {
                    STRCPY(instrument.baseInstrumentId, "");
                    instrument.pBaseInstrument = nullptr;
                }
                STRCPY(cachedInstrument.baseInstrumentId, baseInstrumentId.c_str());
            }
            else if (key == "binm")
            {
                auto baseInstrumentMultiplier = message_->getInt(key);
                instrument.baseInstrumentMultiplier = baseInstrumentMultiplier;
                cachedInstrument.baseInstrumentMultiplier = baseInstrumentMultiplier;
            }
            else if (key == "opmd")
            {
                auto optionPricingModel = static_cast<OptionPricingModel>(message_->getByte(key));
                instrument.optionPricingModel = optionPricingModel;
                cachedInstrument.optionPricingModel = optionPricingModel;
            }
            else if (key == "mitk")
            {
                auto minimumTick = message_->getDouble(key);
                instrument.minimumTick = minimumTick;
                instrument.minTickMultiplier = instrument.minimumTick >= 1 ? 1 : (int)(1 / instrument.minimumTick + 0.5);
                cachedInstrument.minimumTick = minimumTick;
                cachedInstrument.minTickMultiplier = instrument.minTickMultiplier;
            }
            else if(key == "ciid")
            {
                instrument.pInstrumentConsolidator->setChildInstrumentIds(split(message_->getString(key), INNER_LEVEL_1_DELIMINATOR));
				if (instrument.pInstrumentConsolidator->linkChildInstruments() == false)
				{
					LOG4CPLUS_ERROR(_logger, "Consolidator配置有误! 已清空。instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR));
					cout << "Consolidator配置有误! instrumentId:" << instrument.instrumentId << ", childInstrument:" << toString(instrument.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) << endl;
					cout << "对应Consolidator已清空, 请重新设置." << endl;
				}
            }
            else if (key == "ycid")
            {
                auto yieldcurveid = message_->getInt(key);
                auto& ins = YieldCurveManager::getInstance();
                if (yieldcurveid < 0 || static_cast<size_t>(yieldcurveid) >= ins.getYieldCurvesSize())
                {
                    instrument.pYieldCurveClass = nullptr;
                }
                else
                {
                    instrument.pYieldCurveClass = ins.getYieldCurvebyId(yieldcurveid);
                }
            }
            else if (key == "exft")
            {
                auto isExcludeFromCurveFitting = message_->getBoolean(key);
                instrument.isExcludeFromCurveFitting = isExcludeFromCurveFitting;
                cachedInstrument.isExcludeFromCurveFitting = isExcludeFromCurveFitting;
            }
            else if (key == "mivo")
            {
                auto minVolume = message_->getInt(key);
                instrument.minVolume = minVolume;
                cachedInstrument.minVolume = minVolume;
            }
            else if (key == "ires")
            {
                auto isResponding = message_->getBoolean(key);
                instrument.isResponding = isResponding;
                cachedInstrument.isResponding = isResponding;
            }
            else if (key == "obrs")
            {
                auto obligatedResponseSec = chrono::seconds(message_->getLong(key));
                instrument.obligatedResponseSec = obligatedResponseSec;
                cachedInstrument.obligatedResponseSec = obligatedResponseSec;
            }
			else if (key == "mrds")
			{
				auto maxResponseDelaySec = chrono::seconds(message_->getLong(key));
				instrument.maxResponseDelaySec = maxResponseDelaySec;
				cachedInstrument.maxResponseDelaySec = maxResponseDelaySec;
			}
			else if (key == "mtqc")
			{
				auto maxTotalCancelCount = message_->getInt(key);
				instrument.maxTotalCancelCount = maxTotalCancelCount;
				cachedInstrument.maxTotalCancelCount = maxTotalCancelCount;
			}
            else if (key == "tpos")
            {
                auto targetPosition = message_->getInt(key);
                instrument.targetPosition = targetPosition;
                cachedInstrument.targetPosition = targetPosition;
            }
            else if (key == "bfdr")
            {
                auto bidFader = message_->getInt(key);
                instrument.bidFader = bidFader;
                cachedInstrument.bidFader = bidFader;
            }
            else if (key == "afdr")
            {
                auto askFader = message_->getInt(key);
                instrument.askFader = askFader;
                cachedInstrument.askFader = askFader;
            }
            else if (key == "nvtd")
            {
                auto netVolumeTraded = message_->getInt(key);
                instrument.netVolumeTraded = netVolumeTraded;
                cachedInstrument.netVolumeTraded = netVolumeTraded;
            }
			//else if (key == "pmdm")
			//{
			//	auto panicModeMultiplier = message_->getLong(key);
			//	if (panicModeMultiplier < DOUBLE_MULTIPLIER) panicModeMultiplier = DOUBLE_MULTIPLIER;//此数必为非负
			//	instrument.panicModeMultiplier = panicModeMultiplier;
			//	cachedInstrument.panicModeMultiplier = panicModeMultiplier;
			//}
			//else if (key == "smmt")
			//{
			//	auto spreadManualMultiplier = message_->getLong(key);
			//	if (spreadManualMultiplier < 0) spreadManualMultiplier = 0;//此数必为非负
			//	instrument.spreadManualMultiplier = spreadManualMultiplier;
			//	cachedInstrument.spreadManualMultiplier = spreadManualMultiplier;
			//}
            else if (key == "ulid")
            {
                auto underlyingId = message_->getString(key);
                strcpy(instrument.underlyingId, underlyingId.c_str());
                strcpy(cachedInstrument.underlyingId, underlyingId.c_str());
            }
            else if (regex_match(key, matchResult, _bidAllowedRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.bidSideTradesAllowed[level] = message_->getInt(key);
                cachedInstrument.bidSideTradesAllowed[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _askAllowedRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.askSideTradesAllowed[level] = message_->getInt(key);
                cachedInstrument.askSideTradesAllowed[level] = message_->getInt(key);
            }
			else if (regex_match(key, matchResult, _askAutoClearAllowedRegex))
			{
				int level = stoi(matchResult[1].str());
				instrument.askSideTradesAutoClearAllowed[level] = message_->getInt(key);
				cachedInstrument.askSideTradesAutoClearAllowed[level] = message_->getInt(key);
			}
			else if (regex_match(key, matchResult, _bidAutoClearAllowedRegex))
			{
				int level = stoi(matchResult[1].str());
				instrument.bidSideTradesAutoClearAllowed[level] = message_->getInt(key);
				cachedInstrument.bidSideTradesAutoClearAllowed[level] = message_->getInt(key);
			}
            else if (regex_match(key, matchResult, _btFlagRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.bidSideTradingFlag[level] = message_->getInt(key);
                if(instrument.pInstrumentConsolidator) 
                {
                    auto pConsolidator = instrument.pInstrumentConsolidator;
                    auto bidInfo = pConsolidator->getManipulatedBidInfo();
                    auto askInfo = pConsolidator->getManipulatedAskInfo();
                    instrument.bid1PriceOnMarket = bidInfo.first;
                    instrument.ask1PriceOnMarket = askInfo.first;
                    instrument.bid1VolumeOnMarket = bidInfo.second;
                    instrument.ask1VolumeOnMarket = askInfo.second;
					instrument.followMarketDataRefreshFlag = true;
                }
                cachedInstrument.bidSideTradingFlag[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _atFlagRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.askSideTradingFlag[level] = message_->getInt(key);
                cachedInstrument.askSideTradingFlag[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _bidTradedRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.bidSideTraded[level] = message_->getInt(key);
                cachedInstrument.bidSideTraded[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _askTradedRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.askSideTraded[level] = message_->getInt(key);
                cachedInstrument.askSideTraded[level] = message_->getInt(key);
            }
			else if (regex_match(key, matchResult, _bidTradedToClearRegex))
			{
				int level = stoi(matchResult[1].str());
				instrument.bidSideTradedToClear[level] = message_->getInt(key);
				cachedInstrument.bidSideTradedToClear[level] = message_->getInt(key);
			}
			else if (regex_match(key, matchResult, _askTradedToClearRegex))
			{
				int level = stoi(matchResult[1].str());
				instrument.askSideTradedToClear[level] = message_->getInt(key);
				cachedInstrument.askSideTradedToClear[level] = message_->getInt(key);
			}
            else if (regex_match(key, matchResult, _sensitivityRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.sensitivity[level] = message_->getInt(key);
                cachedInstrument.sensitivity[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _lotsRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.lots[level] = message_->getInt(key);
                if(instrument.pInstrumentConsolidator) 
                {
                    auto pConsolidator = instrument.pInstrumentConsolidator;
                    auto bidInfo = pConsolidator->getManipulatedBidInfo();
                    auto askInfo = pConsolidator->getManipulatedAskInfo();
                    instrument.bid1PriceOnMarket = bidInfo.first;
                    instrument.ask1PriceOnMarket = askInfo.first;
                    instrument.bid1VolumeOnMarket = bidInfo.second;
                    instrument.ask1VolumeOnMarket = askInfo.second;
					instrument.followMarketDataRefreshFlag = true;
                }
                cachedInstrument.lots[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _voBidRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.volatilityBidSpread[level] = message_->getInt(key);
                cachedInstrument.volatilityBidSpread[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _voAskRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.volatilityAskSpread[level] = message_->getInt(key);
                cachedInstrument.volatilityAskSpread[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _boBidRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.baseBidSpread[level] = message_->getInt(key);
                cachedInstrument.baseBidSpread[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _boAskRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.baseAskSpread[level] = message_->getInt(key);
                cachedInstrument.baseAskSpread[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _retriesRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.retries[level] = message_->getInt(key);
                cachedInstrument.retries[level] = message_->getInt(key);
            }
            else if (regex_match(key, matchResult, _maxRetriesRegex))
            {
                int level = stoi(matchResult[1].str());
                instrument.maxRetries[level] = message_->getInt(key);
                cachedInstrument.maxRetries[level] = message_->getInt(key);
            }
        }
        if (!DatabaseManager::getInstance().updateInstrument(instrument))
        {
            LOG4CPLUS_ERROR(_logger, "将更新合约数据写入数据库失败...");
        }
        unique_ptr<MapMessage> messageToSend(dynamic_cast<MapMessage*>(message_->clone()));
        messageToSend->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
        _producer->send(_destinationS2C.get(), messageToSend.get());
        LOG4CPLUS_INFO(_logger, "Updated: " << toString(messageToSend.get()));
    }
    catch (cms::CMSException &e)
    {
        LOG4CPLUS_ERROR(_logger, "CMSException when updating instrument:" << e.what());
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "exception when updating instrument:" << e.what());
    }
}

void InstrumentManager::handleQueryAllInstrumentsRequest(MapMessage const* message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (int i = 0; i < _size; ++i)
        {
            if (_instruments[i].isDeleted) continue;
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
			message->setBoolean("IsInstrument", true);
            //message->setInt("instrumentindex", i);
            toMapMessage(_instruments[i], message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Instruments[" << toString(message.get()) << "]");
        }
		for (int i = 1; i < _expirySize; ++i)
		{
			unique_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBoolean("IsLast", false);
			message->setBoolean("IsInstrument", false);
			toMapMessage(_expiries[i], message);
			_producer->send(tmpDest.get(), message.get());
			LOG4CPLUS_INFO(_logger, "Publish All Expiries[" << toString(message.get()) << "]");
		}
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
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
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_INSTRUMENTS);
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
        for (int i = 0; i < _size; ++i)
        {
            if (!_instruments[i].isDeleted && _instruments[i].expDate < expiryDate)
            {
                switch(_instruments[i].instrumentType)
                {
                    case InstrumentType::Options:
                    case InstrumentType::Futures:
                    case InstrumentType::Consolidate:
                        expiredInstrumentsInMemory.push_back(_instruments[i].instrumentId);
                        break;
                    default:
                        break;
                }
            }
        }
        deleteInstrumentsByCondition(expiredInstrumentsInMemory);
    }
}

void InstrumentManager::doPublish()
{
    _cachedInstruments.reset(new Instrument[MAX_INSTRUMENT_NUM]);
	_cachedExpiries.reset(new ExpirySetting[MAX_EXPIRY_NUM]);
    try
    {
		auto quickPublishFreq = static_cast<chrono::milliseconds>(30);
		auto slowPublishFreq = static_cast<chrono::seconds>(1);
		auto inputDatabaseFreq = static_cast<chrono::seconds>(60);
		int slowPeriods = slowPublishFreq / quickPublishFreq;
		int logPeriods = inputDatabaseFreq / slowPublishFreq;
		int count = 0;
		int count2 = 0;
        while (_isPublishing)
        {
            unique_ptr<Message> message = unique_ptr<Message>(_consumer->receiveNoWait());
            while (message) 
            {
                onMessage(message.get());
                message.reset(_consumer->receiveNoWait());
            }

            for (int index = 0; index < _size; ++index)
            {
				//连续义务统计以一个较高的采样频率进行，但发布用较慢频率
				auto& instrument = _instruments[index];
				if (instrument.instrumentType == InstrumentType::Options
					&& !instrument.isResponding
					&& instrument.tradingStatus == InstrumentTradingStatus::Trading)
				{
					instrument.obligationFullfilCount += OptionPricingUtility::isObligationOK(instrument, 0, true);
					instrument.obligationCheckCount += 1;
				}
				//else if (instrument.instrumentType == InstrumentType::Futures
				//	&& instrument.tradingStatus == InstrumentTradingStatus::Trading)
				//{
				//	instrument.obligationFullfilCount += OptionPricingUtility::isObligationOK(instrument, 0, true);
				//	instrument.obligationCheckCount += 1;
				//}

                publishInstrument(index);
            }
			
			for (int index = 1; index < _expirySize; ++index)
			{
				publishExpiry(index);
			}

			if (count++ == slowPeriods)
			{
				count = 0;
				for (int index = 0; index < _size; ++index)
				{
					publishInstrumentStatics(index);
				}
				if (count2++ == logPeriods)
				{
					count2 = 0;
					for (int index = 0; index < _size; ++index)
					{
						DatabaseManager::getInstance().updateInstrument(_instruments[index]);
						/*LOG4CPLUS_DEBUG(_logger, "update Instrument to database: instrumentid=" << _instruments[index].instrumentId << ", statisticTradingDay=" << _instruments[index].statisticTradingDay << ", obligationFullfilCount=" << _instruments[index].obligationFullfilCount << ", obligationCheckCount=" << _instruments[index].obligationCheckCount);*/
					}
				}
			}
            this_thread::sleep_for(quickPublishFreq);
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
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(INSTRUMENT_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void InstrumentManager::send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_)
{
    try
    {
        _producer->send(dest_.get(), message_.get());
        LOG4CPLUS_INFO(_logger, "Message Sent: " << toString((MapMessage*)message_.get()));
    }
    catch(CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, e.what());
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, e.what());
    }
}

bool InstrumentManager::toMapMessage(ExpirySetting const& expiry_, std::unique_ptr<cms::MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成ExpirySetting消息失败，创建的message为空");
		return false;
	}
	message_->setByte("exid", static_cast<unsigned char>(expiry_.exchangeId));
	message_->setString("ulid", expiry_.underlyingId);
	message_->setLong("expd", expiryDateToLong(expiry_.expDate));
	message_->setInt("mtml", expiry_.minTickMultiplier);
	message_->setBoolean("idlt", expiry_.isDeleted);
	message_->setInt("bost", expiry_.baseOffset);
	message_->setInt("vost", expiry_.volOffset);
	message_->setInt("pmdm", expiry_.panicModeMultiplier);
	message_->setInt("smmt", expiry_.spreadManualMultiplier);
	message_->setInt("ibos", expiry_.impliedBaseOffset);

	return true;
}

bool InstrumentManager::toMapMessage(Instrument const& instrument_, unique_ptr<MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成Instrument消息失败，创建的message为空");
        return false;
    }
    message_->setString("inid", instrument_.instrumentId);
    message_->setByte("plid", static_cast<unsigned char>(instrument_.platformId));
    message_->setString("innm", instrument_.instrumentName);
    message_->setLong("expd", expiryDateToLong(instrument_.expDate));
    message_->setByte("kind", (unsigned char)instrument_.isCall);
    message_->setInt("strk", instrument_.strike);
    message_->setInt("mtpl", instrument_.instrumentMultiplier);
    message_->setString("ulid", instrument_.underlyingId);
    message_->setInt("lpom", instrument_.lastPriceOnMarket);
    message_->setInt("ulim", instrument_.upperLimit);
    message_->setInt("llim", instrument_.lowerLimit);
    message_->setLong("mktv", instrument_.marketVolume);
    message_->setLong("mktt", instrument_.marketTurnover);
    message_->setInt("lpos", instrument_.totalLongPosition);
    message_->setInt("spos", instrument_.totalShortPosition);
    message_->setInt("pclp", instrument_.preclosePrice);
    message_->setInt("pstp", instrument_.presettlePrice);
    message_->setInt("thpr", instrument_.theoreticalPrice);
    message_->setInt("thvl", instrument_.theoreticalVolatility);
    message_->setInt("mtml", instrument_.minTickMultiplier);
    message_->setDouble("mitk", instrument_.minimumTick);
    message_->setByte("exid", (unsigned char)instrument_.exchangeId);
    message_->setInt("osad", instrument_.offsetAdjustment);
    message_->setInt("voad", instrument_.volatilityAdjustment);
    message_->setInt("oBid", instrument_.bidOffset);
    message_->setInt("oAsk", instrument_.askOffset);
    message_->setString("biid", instrument_.baseInstrumentId);

    message_->setInt("mbdp", instrument_.bid1PriceOnMarket);
    message_->setInt("mbdv", instrument_.bid1VolumeOnMarket);
    message_->setInt("makp", instrument_.ask1PriceOnMarket);
    message_->setInt("makv", instrument_.ask1VolumeOnMarket);

	message_->setInt("mb2p", instrument_.bid2PriceOnMarket);
	message_->setInt("mb2v", instrument_.bid2VolumeOnMarket);
	message_->setInt("ma2p", instrument_.ask2PriceOnMarket);
	message_->setInt("ma2v", instrument_.ask2VolumeOnMarket);

	message_->setInt("mb3p", instrument_.bid3PriceOnMarket);
	message_->setInt("mb3v", instrument_.bid3VolumeOnMarket);
	message_->setInt("ma3p", instrument_.ask3PriceOnMarket);
	message_->setInt("ma3v", instrument_.ask3VolumeOnMarket);

	message_->setInt("mb4p", instrument_.bid4PriceOnMarket);
	message_->setInt("mb4v", instrument_.bid4VolumeOnMarket);
	message_->setInt("ma4p", instrument_.ask4PriceOnMarket);
	message_->setInt("ma4v", instrument_.ask4VolumeOnMarket);

	message_->setInt("mb5p", instrument_.bid5PriceOnMarket);
	message_->setInt("mb5v", instrument_.bid5VolumeOnMarket);
	message_->setInt("ma5p", instrument_.ask5PriceOnMarket);
	message_->setInt("ma5v", instrument_.ask5VolumeOnMarket);

    message_->setString("crve", instrument_.pCurve ? instrument_.pCurve->getName() : "");
    message_->setBytes("erid", toByteArray(instrument_.errorId));
    message_->setBytes("bdal", toByteArray(instrument_.bidSideTradesAllowed));
    message_->setBytes("akal", toByteArray(instrument_.askSideTradesAllowed));
    message_->setBytes("aaca", toByteArray(instrument_.askSideTradesAutoClearAllowed));
    message_->setBytes("baca", toByteArray(instrument_.bidSideTradesAutoClearAllowed));
    message_->setBytes("bsst", toByteArray(instrument_.bidSideStatus));
    message_->setBytes("asst", toByteArray(instrument_.askSideStatus));
    message_->setBytes("bdtd", toByteArray(instrument_.bidSideTraded));
    message_->setBytes("aktd", toByteArray(instrument_.askSideTraded));
    message_->setBytes("bstc", toByteArray(instrument_.bidSideTradedToClear));
    message_->setBytes("astc", toByteArray(instrument_.askSideTradedToClear));
    message_->setBytes("sstv", toByteArray(instrument_.sensitivity));
    message_->setBytes("lots", toByteArray(instrument_.lots));
    message_->setBytes("vobd", toByteArray(instrument_.volatilityBidSpread));
    message_->setBytes("voak", toByteArray(instrument_.volatilityAskSpread));
    message_->setBytes("bobd", toByteArray(instrument_.baseBidSpread));
    message_->setBytes("boak", toByteArray(instrument_.baseAskSpread));
    message_->setBytes("atfl", toByteArray(instrument_.askSideTradingFlag));
    message_->setBytes("btfl", toByteArray(instrument_.bidSideTradingFlag));
    message_->setBytes("lovo", toByteArray(instrument_.bidQuantity));
    message_->setBytes("sovo", toByteArray(instrument_.askQuantity));
	std::array<int, MAX_LEVEL> strategyId;
	for (int i = 0; i < MAX_LEVEL; ++i)
	{
		strategyId[i] = instrument_.pStrategy[i] ? instrument_.pStrategy[i]->getId() : -1;
	}
    message_->setBytes("stid", toByteArray(strategyId));
    message_->setBytes("lvol", toByteArray(instrument_.bidVolume));
    message_->setBytes("svol", toByteArray(instrument_.askVolume));
    message_->setBytes("liin", toByteArray(instrument_.bidInternalId));
    message_->setBytes("siin", toByteArray(instrument_.askInternalId));
    message_->setBytes("lorp", toByteArray(instrument_.bidOrderPrice));
    message_->setBytes("sorp", toByteArray(instrument_.askOrderPrice));
	std::array<int, MAX_LEVEL> theoreticalBidPrice, theoreticalAskPrice;
	for (int i = 0; i < MAX_LEVEL; ++i)
	{
		theoreticalBidPrice[i] = *instrument_.suggestedBidPrice[i];
		theoreticalAskPrice[i] = *instrument_.suggestedAskPrice[i];
	}
	message_->setBytes("thbp", toByteArray(theoreticalBidPrice));
	message_->setBytes("thap", toByteArray(theoreticalAskPrice));
    message_->setBytes("mart", toByteArray(instrument_.maxRetries));
    message_->setBytes("rtrs", toByteArray(instrument_.retries));
    message_->setBoolean("idlt", instrument_.isDeleted);
    message_->setByte("opmd", static_cast<unsigned char>(instrument_.optionPricingModel.load()));
	message_->setInt("ycid", instrument_.pYieldCurveClass == nullptr ? -1 : instrument_.pYieldCurveClass->yieldCurveId);
    message_->setInt("binm", instrument_.baseInstrumentMultiplier);
    message_->setBoolean("exft", instrument_.isExcludeFromCurveFitting.load());
    message_->setByte("intp", static_cast<unsigned char>(instrument_.instrumentType));
    message_->setByte("cstp", static_cast<unsigned char>(instrument_.pInstrumentConsolidator ? instrument_.pInstrumentConsolidator->getType() : ConsolidatorType::NoConsolidator));
    message_->setString("ciid", instrument_.pInstrumentConsolidator ? toString(instrument_.pInstrumentConsolidator->getChildInstrumentIds(), INNER_LEVEL_1_DELIMINATOR) : "");
    message_->setByte("tdst", static_cast<unsigned char>(instrument_.tradingStatus.load()));
    message_->setInt("mivo", instrument_.minVolume);
    message_->setBoolean("ires", instrument_.isResponding);
    message_->setLong("obrs", instrument_.obligatedResponseSec.count());
    message_->setLong("mrds", instrument_.maxResponseDelaySec.count());
	message_->setInt("tqct", instrument_.totalCancelCount);
	message_->setInt("mtqc", instrument_.maxTotalCancelCount);
	message_->setInt("offc", instrument_.obligationFullfilCount);
	message_->setInt("ockc", instrument_.obligationCheckCount);
	message_->setInt("tscc", instrument_.totalSendCount);
	message_->setInt("sosv", instrument_.selfOrderSentVolume);
    message_->setInt("tpos", instrument_.targetPosition);

    message_->setInt("bfdr", instrument_.bidFader);
    message_->setInt("afdr", instrument_.askFader);
    message_->setInt("nvtd", instrument_.netVolumeTraded);

    return true;
}

void InstrumentManager::publishInstrument(int index_)
{
    unique_ptr<MapMessage> diffMessage(_session->createMapMessage());
    if (diffMapMessage(_instruments[index_], _cachedInstruments[index_], diffMessage) == false) return;
    diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
    diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
    //diffMessage->setInt("instrumentIndex", index_);
    diffMessage->setString("inid", _instruments[index_].instrumentId);
    _producer->send(_destinationS2C.get(), diffMessage.get());
    LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(diffMessage.get()) << "]");
}

void InstrumentManager::publishInstrumentStatics(int index_)
{
	unique_ptr<MapMessage> diffMessage(_session->createMapMessage());
	if (diffStaticsMapMessage(_instruments[index_], _cachedInstruments[index_], diffMessage) == false) return;
	diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_INSTRUMENT);
	diffMessage->setString("inid", _instruments[index_].instrumentId);
	_producer->send(_destinationS2C.get(), diffMessage.get());
	LOG4CPLUS_INFO(_logger, "Publish Statics Message[" << toString(diffMessage.get()) << "]");
}

void InstrumentManager::publishExpiry(int index_)
{
	unique_ptr<MapMessage> diffMessage(_session->createMapMessage());
	auto& expiry = _expiries[index_];
	if (diffExpiryMapMessage(expiry, _cachedExpiries[index_], diffMessage) == false) return;
	diffMessage->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_EXPIRY);
	diffMessage->setByte("exid", static_cast<unsigned char>(expiry.exchangeId));
	diffMessage->setString("ulid", expiry.underlyingId);
	diffMessage->setLong("expd", expiryDateToLong(expiry.expDate));
	_producer->send(_destinationS2C.get(), diffMessage.get());
	LOG4CPLUS_INFO(_logger, "Publish Expiry Message[" << toString(diffMessage.get()) << "]");
}

void InstrumentManager::publishNewInstrument(Instrument const& instrument_)
{
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_INSTRUMENT);
    toMapMessage(instrument_, message);
    _producer->send(_destinationS2C.get(), message.get());
    LOG4CPLUS_INFO(_logger, "Publish New Instrument[" << toString(message.get()) << "]");
}

void InstrumentManager::publishNewExpiry(ExpirySetting const& expirySetting_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)INSTRUMENT_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_NEW_EXPIRY);
	toMapMessage(expirySetting_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish New Expiry[" << toString(message.get()) << "]");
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
    instrument_.preclosePrice = stoi(dbins_.precloseprice);
    instrument_.minimumTick = dbins_.minTick;
    instrument_.minTickMultiplier = instrument_.minimumTick >= 1 ? 1 : (int)(1 / instrument_.minimumTick + 0.5);
    instrument_.exchangeId = (ExchangeId)stoi(dbins_.exchangeId);
    instrument_.presettlePrice = stoi(dbins_.presettleprice);
    stringToIntArray(dbins_.bidsidetradesallowed, instrument_.bidSideTradesAllowed);
    stringToIntArray(dbins_.asksidetradesallowed, instrument_.askSideTradesAllowed);
    stringToIntArray(dbins_.bidsidetradesautoclearallowed, instrument_.bidSideTradesAutoClearAllowed);
    stringToIntArray(dbins_.asksidetradesautoclearallowed, instrument_.askSideTradesAutoClearAllowed);
    stringToIntArray(dbins_.sensitivity, instrument_.sensitivity);
    stringToIntArray(dbins_.lots, instrument_.lots);
    stringToIntArray(dbins_.volatilitybidspread, instrument_.volatilityBidSpread);
    stringToIntArray(dbins_.volatilityaskspread, instrument_.volatilityAskSpread);
    stringToIntArray(dbins_.basebidspread, instrument_.baseBidSpread);
    stringToIntArray(dbins_.baseaskspread, instrument_.baseAskSpread);
    stringToIntArray(dbins_.bidSideTradingFlag, instrument_.bidSideTradingFlag);
    stringToIntArray(dbins_.askSideTradingFlag, instrument_.askSideTradingFlag);
    //instrument_.baseOffset = dbins_.baseoffset;
    instrument_.theoreticalVolatility = dbins_.theoreticalvolatility;
    instrument_.offsetAdjustment = dbins_.offsetadjustment;
    instrument_.volatilityAdjustment = dbins_.volatilityadjustment;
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
    instrument_.optionPricingModel.store(dbins_.optionPricingModel);
    instrument_.baseInstrumentMultiplier = dbins_.baseInstrumentMultiplier;
	auto& yieldCurveManager = YieldCurveManager::getInstance();
	instrument_.pYieldCurveClass = yieldCurveManager.getYieldCurvebyId(dbins_.yieldcurveId);
    instrument_.platformId = dbins_.platformId;
    STRCPY(instrument_.baseInstrumentId, dbins_.baseinstrumentid.c_str());
    instrument_.instrumentType = dbins_.instrumentType;
    switch(dbins_.consolidatorType)
    {
        case ConsolidatorType::OptionSynthetic:
            instrument_.pInstrumentConsolidator = make_shared<OptionSyntheticConsolidator>(instrument_.exchangeId, instrument_.underlyingId, instrument_.expDate, &instrument_);
            instrument_.pInstrumentConsolidator->setChildInstrumentIds(split(dbins_.childInstruments, INNER_LEVEL_1_DELIMINATOR));
        default:
            break;
    }
    instrument_.minVolume = dbins_.minVolume;
    instrument_.isResponding = dbins_.isResponding;
    instrument_.obligatedResponseSec = chrono::seconds(dbins_.obligatedResponseSec);
    instrument_.maxResponseDelaySec = chrono::seconds(dbins_.maxResponseDelaySec);
	instrument_.totalCancelCount = dbins_.totalCancelCount;
	instrument_.maxTotalCancelCount = dbins_.maxTotalCancelCount;
	instrument_.totalSendCount = dbins_.totalSendCount;
	instrument_.selfOrderSentVolume = dbins_.selfOrderSentVolume;
	instrument_.statisticTradingDay = dbins_.statisticTradingDay;
	instrument_.obligationFullfilCount = dbins_.obligationFullfilCount;
	instrument_.obligationCheckCount = dbins_.obligationCheckCount;

    instrument_.targetPosition = dbins_.targetPosition;

    return true;
}
