#include "DominantHedgerStrategy.h"
#include "../InstrumentManager.h"
#include "../OrderService.h"
#include "../OptionPricingUtility.h"
#include "../StrategyManager.h"

using namespace std;
using namespace chrono;

DominantHedgerStrategy::UnderlyingInfo::UnderlyingInfo(char underlyingId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_)
{
	strcpy(underlyingId, underlyingId_);
	level = level_;
	pLogger = pLogger_;
}

string DominantHedgerStrategy::UnderlyingInfo::doubleToString(const double& dbNum)
{
	char* chCode;
	chCode = new(std::nothrow)char[20];
	sprintf(chCode, "%.2lf", dbNum);  // .2 是控制输出精度的，两位小数
	string strCode(chCode);
	delete[]chCode;
	return strCode;
}

string DominantHedgerStrategy::UnderlyingInfo::toString()
{
	stringstream ss;
	ss << underlyingId//0
		<< _innerUnderlyingDelimeter << dominantId//1
		<< _innerUnderlyingDelimeter << orderLimit//2
		<< _innerUnderlyingDelimeter << deltaLimit//3
		<< _innerUnderlyingDelimeter << static_cast<int>(paras.runningStatus)//4
		<< _innerUnderlyingDelimeter << paras.minDelta//5
		<< _innerUnderlyingDelimeter << paras.maxDelta//6
		<< _innerUnderlyingDelimeter << paras.targetDelta//7
		<< _innerUnderlyingDelimeter << paras.creditTick//8
		<< _innerUnderlyingDelimeter << paras.maxLots//9
		<< _innerUnderlyingDelimeter << paras.interval//10
		<< _innerUnderlyingDelimeter << doubleToString(avgPrice)//11
		<< _innerUnderlyingDelimeter << toHedgeDelta//12
		<< _innerUnderlyingDelimeter << totalDelta//13
		<< _innerUnderlyingDelimeter << orderCount//14
		<< _innerUnderlyingDelimeter << deltaCount//15
		<< _innerUnderlyingDelimeter << paras.clearFlag;//16
	return ss.str();
}

void DominantHedgerStrategy::UnderlyingInfo::setString(string const& str_)
{
	try
	{
		LOG4CPLUS_WARN(*pLogger, "setString:" << str_);

		stringstream ss;
		ss.str(str_);
		string value;
		getline(ss, value, _innerUnderlyingDelimeter);//0
		if (!ss) return;
		getline(ss, value, _innerUnderlyingDelimeter);//1
		if (!ss) return;
		char newDominantId[CHAR_SMALL_SIZE] = { 0 };
		strcpy(newDominantId, value.c_str());
		
		getline(ss, value, _innerUnderlyingDelimeter);//2
		if (!ss) return;
		auto newOrderLimit = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//3
		if (!ss) return;
		auto newDeltaLimit = stoi(value);
		
		getline(ss, value, _innerUnderlyingDelimeter);//4
		if (!ss) return;
		auto newRunningStatus = RunningStatus::Stop;
		getline(ss, value, _innerUnderlyingDelimeter);//5
		if (!ss) return;
		auto newMinDelta = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//6
		if (!ss) return;
		auto newMaxDelta = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//7
		if (!ss) return;
		auto newTargetDelta = 0;
		getline(ss, value, _innerUnderlyingDelimeter);//8
		if (!ss) return;
		auto newCreditTick = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//9
		if (!ss) return;
		auto newMaxLots = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//10
		if (!ss) return;
		auto newInterval = stod(value);

		getline(ss, value, _innerUnderlyingDelimeter);//11
		if (!ss) return;
		getline(ss, value, _innerUnderlyingDelimeter);//12
		if (!ss) return;
		getline(ss, value, _innerUnderlyingDelimeter);//13
		if (!ss) return;
		getline(ss, value, _innerUnderlyingDelimeter);//14
		if (!ss) return;
		getline(ss, value, _innerUnderlyingDelimeter);//15
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter);//16
		if (!ss) return;
		bool newClearFlag = false;

		if (newMinDelta >= 0 && newMaxDelta >= newMinDelta && newMaxLots >= 1 && newOrderLimit >= 10 && newDeltaLimit >= 10 && newCreditTick >= 0)
		{
			auto instruments = InstrumentManager::getInstance().getInstruments();
			auto size = InstrumentManager::getInstance().getInstrumentsSize();
			if (auto index = hashInstrumentId(newDominantId); index >= 0 && index < size)
			{
				strcpy(dominantId, newDominantId);
				pDominant = &instruments[index];
			}
			else
			{
				strcpy(dominantId, "");
				pDominant = nullptr;
			}
			
			orderLimit = newOrderLimit;
			deltaLimit = newDeltaLimit;
			paras.runningStatus = newRunningStatus;
			paras.minDelta = newMinDelta;
			paras.maxDelta = newMaxDelta;
			paras.targetDelta = newTargetDelta;
			paras.creditTick = newCreditTick;
			paras.maxLots = newMaxLots;
			paras.interval = newInterval;
			paras.clearFlag = newClearFlag;
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:无");
	}
}

DominantHedgerStrategy::UnderlyingParas DominantHedgerStrategy::UnderlyingInfo::setQuickString(string const& str_)
{
	try
	{
		LOG4CPLUS_WARN(*pLogger, "setQuickString:" << str_);

		UnderlyingParas newParas{};
		stringstream ss;
		ss.str(str_);
		string value;
		getline(ss, value, _innerUnderlyingDelimeter);//0
		if (!ss) return newParas;
		getline(ss, value, _innerUnderlyingDelimeter);//1
		if (!ss) return newParas;
		//strcpy(dominantId, value.c_str());
		getline(ss, value, _innerUnderlyingDelimeter);//2
		if (!ss) return newParas;
		//orderLimit = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//3
		if (!ss) return newParas;
		//deltaLimit = stod(value);
		
		getline(ss, value, _innerUnderlyingDelimeter);//4
		if (!ss) return newParas;
		auto newRunningStatus = static_cast<RunningStatus>(stoi(value));
		
		getline(ss, value, _innerUnderlyingDelimeter);//5
		if (!ss) return newParas;
		auto newMinDelta = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//6
		if (!ss) return newParas;
		auto newMaxDelta = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//7
		if (!ss) return newParas;
		auto newTargetDelta = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//8
		if (!ss) return newParas;
		auto newCreditTick = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//9
		if (!ss) return newParas;
		auto newMaxLots = stoi(value);
		getline(ss, value, _innerUnderlyingDelimeter);//10
		if (!ss) return newParas;
		auto newInterval = stod(value);

		getline(ss, value, _innerUnderlyingDelimeter);//11
		if (!ss) return newParas;
		getline(ss, value, _innerUnderlyingDelimeter);//12
		if (!ss) return newParas;
		getline(ss, value, _innerUnderlyingDelimeter);//13
		if (!ss) return newParas;
		getline(ss, value, _innerUnderlyingDelimeter);//14
		if (!ss) return newParas;
		getline(ss, value, _innerUnderlyingDelimeter);//15
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter);//16
		if (!ss) return newParas;
		bool newClearFlag = stoi(value);
		
		if (newMinDelta >= 0 && newMaxDelta >= newMinDelta && newMaxDelta >= 1 && newMaxLots >= 1 && newCreditTick >= 0)
		{
			if (newRunningStatus > RunningStatus::Pause || newRunningStatus < RunningStatus::Stop || !pDominant)
			{
				newParas.runningStatus = RunningStatus::Stop;
			}
			else
			{
				newParas.runningStatus = newRunningStatus;
			}
			newParas.minDelta = newMinDelta;
			newParas.maxDelta = newMaxDelta;
			newParas.targetDelta = newTargetDelta;
			newParas.creditTick = newCreditTick;
			newParas.maxLots = newMaxLots;
			newParas.interval = newInterval;
			newParas.clearFlag = newClearFlag;
			newParas.validFlag = true;
		}
		return newParas;
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:无");
	}
	return UnderlyingParas();
}

DominantHedgerStrategy::DominantHedgerStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_, isAffinity)
{
	_underlyingList.clear();
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto size = InstrumentManager::getInstance().getInstrumentsSize();
	set<string> underlyingSet{};
	for (int i = 0; i < size; ++i)
	{
		if (auto& ins = instruments[i]; underlyingSet.find(ins.underlyingId) == underlyingSet.cend())
		{
			_underlyingList.emplace_back(UnderlyingInfo{ ins.underlyingId, _level, &_logger });
			underlyingSet.insert(ins.underlyingId);
		}
	}
	_underlyingMap.clear();
	for (auto& underInfo : _underlyingList)
	{
		_underlyingMap[underInfo.underlyingId] = &underInfo;
	}

	setParameters(parameters_);
	for (auto& underInfo : _underlyingList)
	{
		underInfo.paras.runningStatus = RunningStatus::Stop;
		underInfo.paras.clearFlag = false;
		underInfo.totalDelta = 0;
		underInfo.toHedgeDelta = 0;
		underInfo.paras.targetDelta = 0;
		underInfo.avgPrice = 0;
	}

	_lastPublishTime = getNowTimeNs();
	StrategyManager::getInstance().publishStrategy(this);
	DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
}

string DominantHedgerStrategy::getUnderlyingParas() const
{
	stringstream ss;
	for (auto& pair : _underlyingMap)
	{
		auto& underInfo = *pair.second;
		ss << underInfo.toString() << _underlyingDelimeter;
	}
	return ss.str();
}

void DominantHedgerStrategy::setUnderlyingParas(std::string const& str_)
{
	LOG4CPLUS_WARN(_logger, "setUnderlyingParas:" << str_);

	stringstream ss;
	ss.str(str_);
	string underlyingStr;
	getline(ss, underlyingStr, _underlyingDelimeter);
	while (ss)
	{
		stringstream underlyingSS;
		underlyingSS.str(underlyingStr);
		string underlyingId;
		getline(underlyingSS, underlyingId, _innerUnderlyingDelimeter);

		LOG4CPLUS_WARN(_logger, "setUnderlyingParas: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);

		if (auto it = _underlyingMap.find(underlyingId); it != _underlyingMap.cend())
		{
			it->second->setString(underlyingStr);
		}

		getline(ss, underlyingStr, _underlyingDelimeter);
	}
}

void DominantHedgerStrategy::setQuickUnderlyingParas(std::string const& str_)
{
	stringstream ss;
	ss.str(str_);
	string underlyingStr;
	getline(ss, underlyingStr, _underlyingDelimeter);
	while (ss)
	{
		stringstream underlyingSS;
		underlyingSS.str(underlyingStr);
		string underlyingId;
		getline(underlyingSS, underlyingId, _innerUnderlyingDelimeter);

		LOG4CPLUS_WARN(_logger, "setQuickUnderlyingParas: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);

		if (auto it = _underlyingMap.find(underlyingId); it != _underlyingMap.cend())
		{
			auto& underInfo = *it->second;
			if (!underInfo.pDominant)
			{
				underInfo.setString(underlyingStr);
				if (underInfo.pDominant)
				{
					_dominantMap[underInfo.pDominant] = &underInfo;
					underInfo.priceTick = underInfo.pDominant->minimumTick;
					underInfo.totalDelta = 0;
					underInfo.toHedgeDelta = 0;
					underInfo.avgPrice = 0;
					underInfo.paras.targetDelta = 0;
					underInfo.paras.runningStatus = RunningStatus::Stop;
					underInfo.paras.clearFlag = false;
					underInfo.orderCount = 0;
					underInfo.deltaCount = 0;

					LOG4CPLUS_WARN(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
				}
			}
			else if (auto&& newParas = underInfo.setQuickString(underlyingStr); newParas.validFlag && newParas != it->second->paras)
			{
				_paraSetQueue.try_enqueue(ParaSetMessage{ it->second, newParas });
			}
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "setQuickUnderlyingParas未找到underInfo: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);
		}

		getline(ss, underlyingStr, _underlyingDelimeter);
	}
}

string DominantHedgerStrategy::getParameters() const
{
	stringstream ss;
	ss << getUnderlyingParas();

	return ss.str();
}

void DominantHedgerStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		setUnderlyingParas(value);//0
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:无");
	}
}

void DominantHedgerStrategy::setQuickParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		setQuickUnderlyingParas(value);//0
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "读取快速参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "读取快速参数时出错:无");
	}
}

bool DominantHedgerStrategy::initStrategyJobs()
{
	OrderService::getInstance().registerTradeListener(this);
	
	Feed feed;
	while (_feedQueue.try_dequeue(feed));

	_dominantMap.clear();
	for (auto& underInfo : _underlyingList)
	{
		if (underInfo.pDominant)
		{
			_dominantMap[underInfo.pDominant] = &underInfo;
			underInfo.priceTick = underInfo.pDominant->minimumTick;
			underInfo.pOrder = nullptr;
			underInfo.deleteFlag = false;
			underInfo.lastMarketData = MarketData();
			underInfo.midPrice.reset();
			underInfo.bestAskPrice.reset();
			underInfo.bestBidPrice.reset();
			underInfo.reset();

			LOG4CPLUS_WARN(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
		}
	}

	StrategyManager::getInstance().publishStrategy(this);

	_marketDataReader.readLast();
	_volatilityReader.readLast();

	return true;
}

bool DominantHedgerStrategy::cleanUpStrategyJobs()
{
    _currentTriggerEvent = TriggerEvent::CleanUp;
    _eventTriggerTime = getNowTimeNs();

	LOG4CPLUS_WARN(_logger, "Start Cleaning-up...");
	_lastStopStrategyTime = system_clock::now();
	++_stopStrategyCount;

	OrderService::getInstance().unregisterTradeListener(this);

	LOG4CPLUS_WARN(_logger, "Start Deleting Orders...");
	for (auto& underInfo : _underlyingList)
	{
		doDeleteOrder(underInfo);
	}

	for (auto& underInfo : _underlyingList)
	{
		if (underInfo.pDominant)
		{
            DatabaseManager::getInstance().updateInstrument(*underInfo.pDominant);
        }
    }

	LOG4CPLUS_WARN(_logger, "Finish Cleaning-up...");
	return true;
}

void DominantHedgerStrategy::onTrade(Trade const& trade_)
{
	try
	{
		if (trade_.strategyId == _strategyId || trade_.portfolioId != _portfolioId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(trade_));
		if (retries >= MAX_SEND_RETRIES)
			LOG4CPLUS_ERROR(_logger, "将Trade(" << trade_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void DominantHedgerStrategy::onOrder(Order const& order_)
{
	try
	{
		if (order_.strategyId != _strategyId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
		if (retries >= MAX_SEND_RETRIES)
			LOG4CPLUS_ERROR(_logger, "将Order(" << order_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void DominantHedgerStrategy::processMarketDatas()
{
    _currentTriggerEvent = TriggerEvent::MarketData;
    while (auto marketData = _marketDataReader.read())
    {
		if (!marketData->pInstrument) continue;
		doProcessMarketData(*marketData);
	}
}

void DominantHedgerStrategy::doProcessMarketData(const MarketData& marketData_)
{
	if (auto it = _dominantMap.find(marketData_.pInstrument); it != _dominantMap.cend())
	{
		LOG4CPLUS_INFO(_logger, "processMarketDatas:" << ::toString(marketData_));

		auto& underInfo = *it->second;
		underInfo.lastMarketData = marketData_;
		if (auto& ask = marketData_.asks[0]; ask && ask->volume > 0)
		{
			underInfo.bestAskPrice = ask->price;
		}
		else if (underInfo.pDominant && 
                (underInfo.pDominant->tradingStatus == InstrumentTradingStatus::Trading || underInfo.pDominant->tradingStatus == InstrumentTradingStatus::MidBreak))
		{
			underInfo.bestAskPrice.reset();
			if (underInfo.paras.runningStatus == RunningStatus::Start)
			{
				auto&& paraSet = ParaSetMessage{ it->second, underInfo.paras };
				paraSet.newParas.runningStatus = RunningStatus::Pause;
				LOG4CPLUS_WARN(_logger, "processMarketDatas-无效价格pause: under=" << underInfo.underlyingId << ::toString(marketData_));
				_paraSetQueue.try_enqueue(paraSet);
			}
		}

		if (auto& bid = marketData_.bids[0]; bid && bid->volume > 0)
		{
			underInfo.bestBidPrice = bid->price;
		}
		else if (underInfo.pDominant && 
                (underInfo.pDominant->tradingStatus == InstrumentTradingStatus::Trading || underInfo.pDominant->tradingStatus == InstrumentTradingStatus::MidBreak))
		{
			underInfo.bestBidPrice.reset();
			if (underInfo.paras.runningStatus == RunningStatus::Start)
			{
				auto&& paraSet = ParaSetMessage{ it->second, underInfo.paras };
				paraSet.newParas.runningStatus = RunningStatus::Pause;
				LOG4CPLUS_WARN(_logger, "processMarketDatas-无效价格pause: under=" << underInfo.underlyingId << ::toString(marketData_));
				_paraSetQueue.try_enqueue(paraSet);
			}
		}

		// 期权模式
		if (!RISK_FUTURE_MODE)
		{
			if (auto newMidPrice = getMidPrice(marketData_); newMidPrice)
			{
				underInfo.midPrice = newMidPrice;
				LOG4CPLUS_INFO(_logger, "doProcessMarketData: midPrice=" << newMidPrice.value_or(0));
			}
		}
	}
}

void DominantHedgerStrategy::processMessage(Trade const& trade_)
{
    _currentTriggerEvent = TriggerEvent::TradeFeed;
	Trade trade = trade_;
	{
		LOG4CPLUS_INFO(_logger, "processTrades:" << trade);

		if (!trade.pInstrument)
		{
			if (auto index = hashInstrumentId(trade.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				trade.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}
		if (auto it = _underlyingMap.find(trade.pInstrument->underlyingId); it != _underlyingMap.cend())
		{
			if (auto& underInfo = *it->second; underInfo.paras.runningStatus != RunningStatus::Stop)
			{
				// part 1
				double tradedDelta = (trade.longShort == LongShort::LONG_ ? trade.delta * trade.volumeTraded : -trade.delta * trade.volumeTraded);
				underInfo.refreshHedgePrice(tradedDelta);
			}
		}
	}
}

void DominantHedgerStrategy::processMessage(Order const& order_)
{
    _currentTriggerEvent = TriggerEvent::OrderFeed;
	Order order = order_;
	{
		LOG4CPLUS_INFO(_logger, "processOrders:" << order);

		auto it = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
		if (it == _orderFeedsByInternalOrderId.cend())
		{
			LOG4CPLUS_ERROR(_logger, "找不到原订单, order[" << order << "]");
			// continue;
			return;
		}
		auto& oldOrder = it->second;

		if (!order.pInstrument)
		{
			if (auto index = hashInstrumentId(order.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				order.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}
		if (auto it = _dominantMap.find(order.pInstrument); it != _dominantMap.cend())
		{
			auto& underInfo = *it->second;

			if (order.matchCondition == MatchCondition::FAK && order.orderStatus == OrderStatus::DELETED)
			{
				MarketData newMarketData = underInfo.lastMarketData;
				switch (order.longShort)
				{
				case LongShort::LONG_:
				{
					int invalidCount = -1;
					for (int i = 0; i < MaxMarketDataLevel; ++i)
					{
						if (auto& ask = newMarketData.asks[i];
							ask->volume > 0 && ask->price < order.price + 0.5 * underInfo.priceTick)
						{
							invalidCount = i;
						}
						else
						{
							break;
						}
					}
					if (invalidCount > -1)
					{
						for (int i = 0; i < MaxMarketDataLevel - invalidCount - 1; ++i)
						{
							newMarketData.asks[i] = newMarketData.asks[i + 1];
						}
						for (int i = MaxMarketDataLevel - invalidCount - 1; i < MaxMarketDataLevel; ++i)
						{
							newMarketData.asks[i] = PriceVolume();
						}
						doProcessMarketData(newMarketData);
					}
				}
					break;
				case LongShort::SHORT_:
				{
					int invalidCount = -1;
					for (int i = 0; i < MaxMarketDataLevel; ++i)
					{
						if (auto& bid = newMarketData.bids[i];
							bid->volume > 0 && bid->price > order.price - 0.5 * underInfo.priceTick)
						{
							invalidCount = i;
						}
						else
						{
							break;
						}
					}
					if (invalidCount > -1)
					{
						for (int i = 0; i < MaxMarketDataLevel - invalidCount - 1; ++i)
						{
							newMarketData.bids[i] = newMarketData.bids[i + 1];
						}
						for (int i = MaxMarketDataLevel - invalidCount - 1; i < MaxMarketDataLevel; ++i)
						{
							newMarketData.bids[i] = PriceVolume();
						}
						doProcessMarketData(newMarketData);
					}
				}
					break;
				default:
					break;
				}
			}

			if (underInfo.paras.runningStatus != RunningStatus::Stop)
			{
				auto newTradedVolume = max<VolumeType>(order.volumeTraded, oldOrder.volumeTraded) - oldOrder.volumeTraded;
				underInfo.deltaCount += newTradedVolume;
				// part 1
				if (newTradedVolume > 0)
				{
					int tradedDelta = (order.longShort == LongShort::LONG_ ? newTradedVolume : -newTradedVolume);
					underInfo.refreshHedgePrice(tradedDelta);
				}

				oldOrder = order;

				if (underInfo.deltaCount < underInfo.deltaLimit)
				{
					// 成交状态
					switch (getSimpleOrderStatus(&oldOrder))
					{
					case SimpleOrderStatus::Terminated:
						underInfo.pOrder = nullptr;
						underInfo.deleteFlag = false;
						underInfo.refreshHedgeStatus();
						renewOrder(underInfo);
						break;
					case SimpleOrderStatus::ExchangeOrder:
						if (underInfo.deleteFlag)
						{
							doDeleteOrder(underInfo);
						}
						break;
					default:
						break;
					}
				}
				else
				{
					// 限流状态
					switch (getSimpleOrderStatus(&oldOrder))
					{
					case SimpleOrderStatus::Terminated:
						underInfo.pOrder = nullptr;
						underInfo.deleteFlag = false;
						break;
					case SimpleOrderStatus::ExchangeOrder:
						doDeleteOrder(underInfo);
						break;
					default:
						break;
					}

					auto&& paraSet = ParaSetMessage{ it->second, underInfo.paras };
					paraSet.newParas.runningStatus = RunningStatus::Pause;
					LOG4CPLUS_WARN(_logger, "processOrders-deltaLimit pause: under=" << underInfo.underlyingId);
					_paraSetQueue.try_enqueue(paraSet);
				}
			}
			else
			{
				// 对冲停止状态
				oldOrder = order;
				switch (getSimpleOrderStatus(&oldOrder))
				{
				case SimpleOrderStatus::Terminated:
					underInfo.pOrder = nullptr;
					underInfo.deleteFlag = false;
					break;
				case SimpleOrderStatus::ExchangeOrder:
					doDeleteOrder(underInfo);
					break;
				default:
					break;
				}
			}
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "找不到underInfo, processOrders: id=" << order.pInstrument->instrumentId);
		}
	}
}

void DominantHedgerStrategy::processMessages()
{
    _currentTriggerEvent = TriggerEvent::Message;
	ParaSetMessage paraSetMessage;
	while (_paraSetQueue.try_dequeue(paraSetMessage))
	{
		auto& underInfo = *paraSetMessage.underInfo_;

		LOG4CPLUS_WARN(_logger, "processMessages: id=" << underInfo.underlyingId << ", paras=" << paraSetMessage.newParas.toString());

		if (paraSetMessage.newParas.clearFlag)
		{
			underInfo.orderCount = 0;
			underInfo.deltaCount = 0;
			paraSetMessage.newParas.clearFlag = false;
		}

		if (underInfo.midPrice)
		{
			if (paraSetMessage.newParas.runningStatus == RunningStatus::Start && underInfo.paras.runningStatus == RunningStatus::Stop)
			{
				underInfo.avgPrice = *underInfo.midPrice;
			}
			else
			{
				auto oldAdjustDelta = underInfo.totalDelta - underInfo.paras.targetDelta;
				auto newAdjustDelta = underInfo.totalDelta - paraSetMessage.newParas.targetDelta;
				if (oldAdjustDelta * newAdjustDelta <= 0)
				{
					underInfo.avgPrice = *underInfo.midPrice;
				}
				else if (abs(newAdjustDelta) > abs(oldAdjustDelta))
				{
					auto effectTradedDelta = newAdjustDelta - oldAdjustDelta;
					underInfo.avgPrice = (*underInfo.midPrice * effectTradedDelta + underInfo.avgPrice * oldAdjustDelta) / newAdjustDelta;
				}
			}
		}

		auto oldRunningStatus = underInfo.paras.runningStatus;
		underInfo.paras = paraSetMessage.newParas;
		switch (paraSetMessage.newParas.runningStatus)
		{
		case RunningStatus::Stop:
			underInfo.reset();
			break;
		case RunningStatus::Start:
			if (oldRunningStatus == RunningStatus::Pause)
			{
				if (underInfo.orderCount >= underInfo.orderLimit) underInfo.orderCount = 0;
				if (underInfo.deltaCount >= underInfo.deltaLimit) underInfo.deltaCount = 0;
			}
			break;
		case RunningStatus::Pause:
            AbnormalInfo abnormalMessage;
		    if (underInfo.pDominant)
            {
                abnormalMessage.instrumentId = underInfo.pDominant->instrumentId;
            }
            abnormalMessage.time = getNowTimeNs();
            abnormalMessage.abnormalInfo = "主力对冲pause";
            InstrumentManager::getInstance().sendAbnormalInfo(abnormalMessage);
			break;
		}
		
		underInfo.refreshHedgeStatus();
		renewOrder(underInfo);

		StrategyManager::getInstance().asyncPublishStrategy(this);
		DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
	}
}

void DominantHedgerStrategy::handleTimes()
{
    _currentTriggerEvent = TriggerEvent::Time;
	auto nowTime = getNowTimeNs();
	bool tradingFlag = false;
	for (auto& underInfo : _underlyingList)
	{
		if (underInfo.pDominant)
		{
			if (underInfo.pDominant->tradingStatus == InstrumentTradingStatus::Trading)
			{
				tradingFlag = true;
			}
			if (nowTime - underInfo.lastHeartBeatTime > underInfo.paras.interval * 1000000000)
			{
				// 心跳事件
				underInfo.lastHeartBeatTime = nowTime;

				if (underInfo.paras.runningStatus != RunningStatus::Stop)
				{
					underInfo.refreshHedgeStatus();
				}
				renewOrder(underInfo);
			}
		}
	}
	if (tradingFlag && nowTime - _lastPublishTime > 1000000000)
	{
		_lastPublishTime = nowTime;
		StrategyManager::getInstance().asyncPublishStrategy(this);
	}
}

void DominantHedgerStrategy::processMessage(PricingFinishedMessage const* pMsg_)
{
    if (!pMsg_->pExpiry) return;
    if (!pMsg_->pExpiry->pFutureInstrument) return;

	auto pInstrument = pMsg_->pExpiry->pFutureInstrument;
	if (auto it = _dominantMap.find(pInstrument); it != _dominantMap.cend())
	{

		auto& underInfo = *it->second;

		underInfo.midPrice = pInstrument->suggestedMidPrice;
		LOG4CPLUS_INFO(_logger, "processMessage PricingFinishedMessage: midPrice=" << *underInfo.midPrice);
	}

}

void DominantHedgerStrategy::doStrategyJobs()
{
    _eventTriggerTime = getNowTimeNs();
	processMarketDatas();

	// 期货模式
	if (RISK_FUTURE_MODE)
	{
		while (auto pMsg = _volatilityReader.read())
		{
			processMessage(pMsg);
		}
	}

	Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}
	processMessages();
	handleTimes();
}

void DominantHedgerStrategy::UnderlyingInfo::reset()
{
	totalDelta = 0;
	toHedgeDelta = 0;
	avgPrice = midPrice.value_or(0);
	paras.targetDelta = 0;
	paras.runningStatus = RunningStatus::Stop;
	orderCount = 0;
	deltaCount = 0;

	hedgePrice.reset();
	hedgeVolume = 0;
	hedgerStatus = UnderlyingInfo::HedgerStatus::Moderate;
	actualOrderStatus = UnderlyingInfo::HedgerStatus::Moderate;

	lastHeartBeatTime = getNowTimeNs();
}

void DominantHedgerStrategy::UnderlyingInfo::refreshHedgePrice(double tradedDelta_)
{
	if (midPrice)
	{
		auto adjustDelta = totalDelta - paras.targetDelta;
		if (adjustDelta >= 0)
		{
			if (tradedDelta_ > 0)
			{
				avgPrice = (*midPrice * tradedDelta_ + avgPrice * adjustDelta) / (adjustDelta + tradedDelta_);
				totalDelta += tradedDelta_;
			}
			else
			{
				totalDelta += tradedDelta_;
				if (totalDelta - paras.targetDelta < 0)
				{
					avgPrice = *midPrice;
				}
			}
		}
		else
		{
			if (tradedDelta_ > 0)
			{
				totalDelta += tradedDelta_;
				if (totalDelta - paras.targetDelta >= 0)
				{
					avgPrice = *midPrice;
				}
			}
			else
			{
				avgPrice = (*midPrice * tradedDelta_ + avgPrice * adjustDelta) / (adjustDelta + tradedDelta_);
				totalDelta += tradedDelta_;
			}
		}
	}
}

void DominantHedgerStrategy::UnderlyingInfo::refreshHedgeStatus()
{
	if (totalDelta - paras.targetDelta > paras.maxDelta)
	{
		// sell
		toHedgeDelta = ceil(totalDelta - paras.targetDelta - paras.minDelta);
		if (bestAskPrice)
		{
			if (pOrder && actualOrderStatus == HedgerStatus::Aggressive)
			{
				hedgePrice = *bestAskPrice;
			}
			else
			{
				hedgePrice = *bestAskPrice - priceTick;
			}
		}
		else
		{
			hedgePrice.reset();
		}
		hedgeVolume = -min<VolumeType>(min<VolumeType>(paras.maxLots, toHedgeDelta), pDominant->lots[level]);
		hedgerStatus = HedgerStatus::Aggressive;
	}
	else if (totalDelta - paras.targetDelta < -paras.maxDelta)
	{
		// buy
		toHedgeDelta = -ceil(-(totalDelta - paras.targetDelta + paras.minDelta));
		if (bestAskPrice)
		{
			if (pOrder && actualOrderStatus == HedgerStatus::Aggressive)
			{
				hedgePrice = *bestBidPrice;
			}
			else
			{
				hedgePrice = *bestBidPrice + priceTick;
			}
		}
		else
		{
			hedgePrice.reset();
		}
		hedgeVolume = min<VolumeType>(min<VolumeType>(paras.maxLots, -toHedgeDelta), pDominant->lots[level]);
		hedgerStatus = HedgerStatus::Aggressive;
	}
	else if (abs(totalDelta - paras.targetDelta) > paras.minDelta)
	{
		if (totalDelta - paras.targetDelta > 0)
		{
			// sell
			toHedgeDelta = ceil(totalDelta - paras.targetDelta);
			hedgePrice = round2Tick(avgPrice + paras.creditTick * priceTick, priceTick, RoundPolicy::RoundUp);
			hedgeVolume = -min<VolumeType>(toHedgeDelta, pDominant->lots[level]);
			hedgerStatus = HedgerStatus::Moderate;
		}
		else// if (totalDelta - targetDelta < 0)
		{
			// buy
			toHedgeDelta = -ceil(-(totalDelta - paras.targetDelta));
			hedgePrice = round2Tick(avgPrice - paras.creditTick * priceTick, priceTick, RoundPolicy::RoundDown);
			hedgeVolume = min<VolumeType>(-toHedgeDelta, pDominant->lots[level]);
			hedgerStatus = HedgerStatus::Moderate;
		}
	}
	else
	{
		toHedgeDelta = 0;
		// hedgePrice.reset();
		if (totalDelta - paras.targetDelta > 0)
		{
			// sell
			hedgePrice = round2Tick(avgPrice + paras.creditTick * priceTick, priceTick, RoundPolicy::RoundUp);
		}
		else// if (totalDelta - targetDelta < 0)
		{
			// buy
			hedgePrice = round2Tick(avgPrice - paras.creditTick * priceTick, priceTick, RoundPolicy::RoundDown);
		}
		hedgeVolume = 0;
		hedgerStatus = UnderlyingInfo::HedgerStatus::Moderate;
	}

	if (hedgePrice && (*hedgePrice > pDominant->upperLimit - 5.5 * priceTick || *hedgePrice < pDominant->lowerLimit + 5.5 * priceTick))
	{
		hedgePrice.reset();
	}

	LOG4CPLUS_INFO(*pLogger, "refreshHedgeStatus: underInfo=" << underlyingId << ", hedgerStatus=" << static_cast<int>(hedgerStatus)
		<< ", hedgePrice=" << hedgePrice.value_or(0) << ", hedgeVolume=" << hedgeVolume
		<< ", totalDelta=" << totalDelta << ", avgPrice=" << avgPrice);
}

bool DominantHedgerStrategy::sendHedgeOrder(UnderlyingInfo& underInfo_)
{
	if (underInfo_.pDominant && underInfo_.pDominant->tradingStatus != InstrumentTradingStatus::Trading) return false;
	if (!underInfo_.midPrice) return false;
	auto strategyLocalId = orderIdGenerator++;
	Order& hedgeOrder = _orderFeedsByInternalOrderId[strategyLocalId];
	if (underInfo_.hedgeVolume > 0)
	{
		hedgeOrder.longShort = LongShort::LONG_;
		hedgeOrder.volumeOriginalTotal = underInfo_.hedgeVolume;
	}
	else// if (underInfo_.hedgeVolume < 0)
	{
		hedgeOrder.longShort = LongShort::SHORT_;
		hedgeOrder.volumeOriginalTotal = -underInfo_.hedgeVolume;
	}
	hedgeOrder.price = *underInfo_.hedgePrice;
	strcpy(hedgeOrder.instrumentId, underInfo_.pDominant->instrumentId);
	hedgeOrder.pInstrument = underInfo_.pDominant;
	hedgeOrder.openClose = OpenClose::AUTO_OPEN_CLOSE;
	hedgeOrder.orderType = LIMIT;;
	hedgeOrder.exchangeId = underInfo_.pDominant->exchangeId;
	hedgeOrder.strategyLocalId = strategyLocalId;

	hedgeOrder.orderMotive = OrderMotive::Hedge;
	if ((hedgeOrder.longShort == LongShort::SHORT_ && underInfo_.bestBidPrice
		&& hedgeOrder.price < *underInfo_.bestBidPrice + 0.5 * underInfo_.priceTick)
		|| (hedgeOrder.longShort == LongShort::LONG_ && underInfo_.bestAskPrice
			&& hedgeOrder.price > *underInfo_.bestAskPrice - 0.5 * underInfo_.priceTick))
	{
		hedgeOrder.matchCondition = FAK;
	}
	else
	{
		hedgeOrder.matchCondition = GFD;
	}
	switch (underInfo_.hedgerStatus)
	{
	case UnderlyingInfo::HedgerStatus::Aggressive:
		strcpy(hedgeOrder.comments, "AggHdg");
        hedgeOrder.createTriggerEvent = TriggerEvent::AggHdg;
		break;
	case UnderlyingInfo::HedgerStatus::Moderate:
		strcpy(hedgeOrder.comments, "ModHdg");
        hedgeOrder.createTriggerEvent = TriggerEvent::ModHdg;
		break;
	}
	underInfo_.actualOrderStatus = underInfo_.hedgerStatus;
	if (easySendOrder(hedgeOrder))
	{
		underInfo_.pOrder = &hedgeOrder;
		return true;
	}
	else
	{
		return false;
	}
}

bool DominantHedgerStrategy::UnderlyingInfo::canSendOrder()
{
	if (!pDominant
		|| !hedgePrice
		|| pDominant->totalCancelCount >= pDominant->maxTotalCancelCount)
	{
		return false;
	}
	if (hedgeVolume > 0)
	{
		if (pDominant->bidSideTradingFlag[level] == 0
			|| pDominant->retries[level] >= pDominant->maxRetries[level]
			|| pDominant->bidSideTraded[level] >= pDominant->bidSideTradesAllowed[level])
		{
			return false;
		}
	}
	else if (hedgeVolume < 0)
	{
		if (pDominant->askSideTradingFlag[level] == 0
			|| pDominant->retries[level] >= pDominant->maxRetries[level]
			|| pDominant->askSideTraded[level] >= pDominant->askSideTradesAllowed[level])
		{
			return false;
		}
	}
	else
	{
		return false;
	}
	return true;
}

inline bool DominantHedgerStrategy::UnderlyingInfo::reHedgeNeeded()
{
	auto preHedgeVolume = (pOrder->longShort == LongShort::LONG_ ? pOrder->volumeTotal : -pOrder->volumeTotal);

	LOG4CPLUS_INFO(*pLogger, "reHedgeNeeded:"
		<< ", volumeChange && exceed minDelta=" << bool((abs(preHedgeVolume + totalDelta - paras.targetDelta) > paras.minDelta && (preHedgeVolume != hedgeVolume)))
		<< ", hedgePriceNAN=" << bool(!hedgePrice)
		<< ", priceChange=" << bool(abs(pOrder->price - hedgePrice.value_or(0)) > 0.5 * priceTick));

	return
		(abs(preHedgeVolume + totalDelta - paras.targetDelta) > paras.minDelta && (preHedgeVolume != hedgeVolume)) 
		|| !hedgePrice
		|| abs(pOrder->price - hedgePrice.value_or(0)) > 0.5 * priceTick;
}

void DominantHedgerStrategy::renewOrder(UnderlyingInfo& underInfo_)
{
	switch (underInfo_.paras.runningStatus)
	{
	case RunningStatus::Start:
		switch (getSimpleOrderStatus(underInfo_.pOrder))
		{
		case SimpleOrderStatus::Ready:
			if (underInfo_.orderCount >= underInfo_.orderLimit)
			{
				// 报单次数超限 转为暂停
				auto&& paraSet = ParaSetMessage{ &underInfo_, underInfo_.paras };
				paraSet.newParas.runningStatus = RunningStatus::Pause;
				LOG4CPLUS_WARN(_logger, "renewOrder-orderLimit pause: under=" << underInfo_.underlyingId);
				_paraSetQueue.try_enqueue(paraSet);
			}
			else if (underInfo_.canSendOrder())
			{
				underInfo_.orderCount += sendHedgeOrder(underInfo_);
			}
			break;
		case SimpleOrderStatus::ExchangeOrder:
			if (underInfo_.reHedgeNeeded())
			{
				doDeleteOrder(underInfo_);
			}
			break;
		default:
			break;
		}
		break;
	case RunningStatus::Pause:
		doDeleteOrder(underInfo_);
		break;
	case RunningStatus::Stop:
		doDeleteOrder(underInfo_);
		break;
	}
}

void DominantHedgerStrategy::doDeleteOrder(UnderlyingInfo& underInfo_)
{
	if (underInfo_.pDominant && underInfo_.pDominant->tradingStatus != InstrumentTradingStatus::Trading) return;

	switch (getSimpleOrderStatus(underInfo_.pOrder))
	{
	case SimpleOrderStatus::PendingAdd:
	case SimpleOrderStatus::PendingDelete:
		underInfo_.deleteFlag = true;
		break;
	case SimpleOrderStatus::ExchangeOrder:
		if (underInfo_.pOrder->matchCondition == MatchCondition::GFD)
		{
			easyDeleteOrder(*underInfo_.pOrder);
		}
		underInfo_.deleteFlag = true;
		break;
	default:
		break;
	}
}

bool DominantHedgerStrategy::easySendOrder(Order& order_)
{
	LOG4CPLUS_INFO(_logger, "策略准备下单:" << order_);
	
	return sendOrder(order_);
}

bool DominantHedgerStrategy::easyDeleteOrder(Order& order_)
{
	LOG4CPLUS_INFO(_logger, "策略准备撤单:" << order_);

	return deleteOrder(order_);
}

optional<PriceType> DominantHedgerStrategy::getMidPrice(const MarketData& marketData_)
{
    PriceType bidPrice = marketData_.bids[0]->price;
    PriceType askPrice = marketData_.asks[0]->price;
	VolumeType bidVolume = marketData_.bids[0]->volume;
	VolumeType askVolume = marketData_.asks[0]->volume;
	if (bidVolume > 0 && askVolume > 0)
		return (bidPrice + askPrice) * 0.5;
	else if (bidVolume > 0)
		return bidPrice;
	else if (askVolume > 0)
		return askPrice;
	else
		return nullopt;
}
