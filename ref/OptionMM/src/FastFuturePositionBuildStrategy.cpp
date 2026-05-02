#include <math.h>

#include "FastFuturePositionBuildStrategy.h"
#include "../InstrumentManager.h"
#include "../OrderService.h"

using namespace std;
using namespace std::chrono;

FastFuturePositionBuildStrategy::SimpleOrderStatus FastFuturePositionBuildStrategy::getSimpleOrderStatus(Order* order_)
{
	if (!order_)
	{
		return SimpleOrderStatus::Ready;
	}
	switch (order_->orderStatus)
	{
	case OrderStatus::PENDING_ADD:
		return SimpleOrderStatus::PendingAdd;
	case OrderStatus::EXCHANGE_ORDER:
	case OrderStatus::PARTIAL_FILLED:
		return SimpleOrderStatus::ExchangeOrder;
	case OrderStatus::PENDING_DELETE:
		return SimpleOrderStatus::PendingDelete;
	default:
		return SimpleOrderStatus::Terminated;
	}
}

int FastFuturePositionBuildStrategy::getTradedVolume(Order* order_)
{
	if (!order_) return 0;

	switch (order_->longShort)
	{
	case LONG_:
		return order_->volumeTraded;
	case SHORT_:
		return -order_->volumeTraded;
	default:
		return 0;
	}
}

int FastFuturePositionBuildStrategy::getOriginalVolume(Order* order_)
{
	if (!order_) return 0;
	if (order_->orderStatus == OrderStatus::INSERT_FAILED)
	{
		return 0;
	}
	switch (order_->longShort)
	{
	case LONG_:
		return order_->volumeOriginalTotal;
	case SHORT_:
		return -order_->volumeOriginalTotal;
	default:
		return 0;
	}
}

FastFuturePositionBuildStrategy::FastFuturePositionBuildStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_, isAffinity)
{
	setParameters(parameters_);
}

string FastFuturePositionBuildStrategy::getParameters() const
{
	stringstream ss;
	ss << _tartgetPosition//0
		<< _delimeter << _minTradeSpread//1
		<< _delimeter << _maxSelfTradeTimes//2
		<< _delimeter << _limitProtectTicks//3
		<< _delimeter << _waitMilliSeconds//4
		<< _delimeter << _hedgeProtectionTicks//5
		<< _delimeter << _selfTradeIntervalMilliSeconds//6
		<< _delimeter << _selfTradeOnMarketVolumeRatioPercent//7
		<< _delimeter << _limitHedgeFlag;//8

	return ss.str();
}

void FastFuturePositionBuildStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_tartgetPosition = stoi(value);//0
		getline(ss, value, _delimeter);
		if (!ss) return;
		_minTradeSpread = stoi(value);//1
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxSelfTradeTimes = stoi(value);//2
		getline(ss, value, _delimeter);
		if (!ss) return;
		_limitProtectTicks = stoi(value);//3
		getline(ss, value, _delimeter);
		if (!ss) return;
		_waitMilliSeconds = stoi(value);//4
		getline(ss, value, _delimeter);
		if (!ss) return;
		_hedgeProtectionTicks = stoi(value);//5
		getline(ss, value, _delimeter);
		if (!ss) return;
		_selfTradeIntervalMilliSeconds = stoi(value);//6
		getline(ss, value, _delimeter);
		if (!ss) return;
		_selfTradeOnMarketVolumeRatioPercent = stoi(value);//7
		getline(ss, value, _delimeter);
		if (!ss) return;
		_limitHedgeFlag = stoi(value);//8
	}
	catch (exception const& e)
	{
		pushLogForStrategy(_logger, "读取参数时出错:", e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "读取参数时出错:无", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

bool FastFuturePositionBuildStrategy::initStrategyJobs()
{
	if (_appliedInstruments.size() != 1)
	{
		pushLogForStrategy(_logger, "应用合约多于一个", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		return false;
	}

	auto instruments = InstrumentManager::getInstance().getInstruments();
	for (auto index : _appliedInstruments)
	{
		_pInstrument = &instruments[index];
	}

	_tick = _pInstrument->minimumTick;
	if (_tick <= 0)
	{
		pushLogForStrategy(_logger, "tick无效:", _tick, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		return false;
	}
	
	_selfTradeLogicChain = SelfTradeLogicChain::Ready;
	_pLimitOrder = nullptr;
	_pFAKOrder = nullptr;
	_selfTradeCount = 0;
	_netVolumeTraded = 0;
	_tradeChanceFlag = false;
	_newMarketDataFlag = false;
	_lastSelfTradeTime = steady_clock::now();
	_selfTradeVolume = 0;

	std::srand((unsigned)time(NULL));

	pushLogForStrategy(_logger, "策略初始化完成", "", __LINE__, 0);

	_marketDataReader.readLast();

	return true;
}

bool FastFuturePositionBuildStrategy::cleanUpStrategyJobs()
{
	pushLogForStrategy(_logger, "Start Deleting Orders...", "", __LINE__, 0);
	bool allFinishFlag = false;
	while (!allFinishFlag)
	{
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}

		switch (getSimpleOrderStatus(_pLimitOrder))
		{
		case SimpleOrderStatus::ExchangeOrder:
			deleteOrder(*_pLimitOrder);
			break;
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
			_pLimitOrder = nullptr;
			allFinishFlag = true;
			break;
		default:
			break;
		}
	}

	pushLogForStrategy(_logger, "Finish Deleting Orders...", "", __LINE__, 0, OMM_ALL_LOG_LEVEL);

	_orderFeedsByInternalOrderId.clear();
	pushLogForStrategy(_logger, "Finish Clearing OrderMap...", "", __LINE__, 0);
	pushLogForStrategy(_logger, "Finish Unsub OrderFeeds...", "", __LINE__, 0);
	pushLogForStrategy(_logger, "Finish Cleaning-up...", "", __LINE__, 0);

	return true;
}

void FastFuturePositionBuildStrategy::onOrder(Order const& order_)
{
	try
	{
		if (order_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
		if (retries >= MAX_SEND_RETRIES)
		{
			std::string str = "将Order推入队列(";
			str += to_string(_strategyId);
			str += ")时出现超过最大尝试次数. order=";
			pushLogForStrategy(_logger, order_, str.c_str(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
		}
	}
	catch (std::exception const& e)
	{
		std::string str = "将Order推入队列(";
		str += to_string(_strategyId);
		str += ")时出现异常.异常信息:";
		pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		std::string str = "将Order推入队列(";
		str += to_string(_strategyId);
		str += ")时出现异常.异常信息:无";
		pushLogForStrategy(_logger, str.c_str(), "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

void FastFuturePositionBuildStrategy::excludeUnwantedOrder(Order const& order_)
{
	if (order_.matchCondition == MatchCondition::FAK
		&& order_.orderStatus == OrderStatus::DELETED)
	{
		switch (order_.longShort)
		{
		case LONG_:
			for (int i = 0; i < MaxMarketDataLevel; ++i)
			{
				if (auto& ask = _marketData.asks[i]; ask && order_.price >= ask->price)
				{
					for (int j = i; j < MaxMarketDataLevel - 1; ++j)
					{
						_marketData.asks[j] = _marketData.asks[j + 1];
					}
					_marketData.asks[MaxMarketDataLevel - 1].reset();
				}
			}
			break;
		case SHORT_:
			for (int i = 0; i < MaxMarketDataLevel; ++i)
			{
				if (auto& bid = _marketData.bids[i]; bid && order_.price <= bid->price)
				{
					for (int j = i; j < MaxMarketDataLevel - 1; ++j)
					{
						_marketData.bids[j] = _marketData.bids[j + 1];
					}
					_marketData.bids[MaxMarketDataLevel - 1].reset();
				}
			}
			break;
		default:
			break;
		}
	}
}

void FastFuturePositionBuildStrategy::processMessage(Order const& order)
{
	{
		if (auto it = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
			it != _orderFeedsByInternalOrderId.end())
		{
			it->second = order;
			excludeUnwantedOrder(order);
			pushLogForStrategy(_logger, order, "OrderFeed=", __LINE__, 0);
		}
	}
}

void FastFuturePositionBuildStrategy::processMarketDatas()
{
	while (auto marketData = _marketDataReader.read())
    {
		if (!marketData->pInstrument) continue;
		if (_pInstrument && marketData->pInstrument == _pInstrument)
		{
			if (auto& ask = marketData->asks[0]; ask && ask->volume != 0)
			{
				if (auto& bid = marketData->bids[0]; bid && bid->volume != 0)
				{
					if (int(round((ask->price - bid->price) / _tick)) >= _minTradeSpread)
					{
						_tradeChanceFlag = true;
					}
				}
			}
			if (!_initMarketVolume)
			{
				_initMarketVolume = marketData->tradedVolume;
			}
			pushLogForStrategy(_logger, *marketData, "", __LINE__, 0);

			_newMarketDataFlag = true;
			_marketData = *marketData;
			// break;
		}
	}
}

void FastFuturePositionBuildStrategy::doStrategyJobs()
{
	processMarketDatas();

	Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto&& arg){processMessage(arg);}, feed);
    }

	strategyMain();
}

void FastFuturePositionBuildStrategy::strategyMain()
{
	try
	{
		while (!selfTradeLogicChain());
	}
	catch (std::exception const& e)
	{
		pushLogForStrategy(_logger, "Exception When Strategy Running=", e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (char const* e)
	{
		pushLogForStrategy(_logger, "Exception When Strategy Running=", e, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (int e)
	{
		pushLogForStrategy(_logger, "Exception When Strategy Running=", e, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
	catch (...)
	{
		pushLogForStrategy(_logger, "Exception When Strategy Running= No Reason.", "", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
	}
}

bool FastFuturePositionBuildStrategy::doSelfTrade()
{
	if (_pInstrument->bidSideTradingFlag[_level] == 0
		|| _pInstrument->askSideTradingFlag[_level] == 0)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-做市开关", "", __LINE__, 0);
		return false;
	}
	if (_pInstrument->retries[_level] >= _pInstrument->maxRetries[_level])
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-retry", "", __LINE__, 0);
		return false;
	}
	if (_pInstrument->bidSideTraded[_level] >= _pInstrument->bidSideTradesAllowed[_level]
		|| _pInstrument->askSideTraded[_level] >= _pInstrument->askSideTradesAllowed[_level])
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-成交打满", "", __LINE__, 0);
		return false;
	}
	if (_pInstrument->totalCancelCount >= _pInstrument->maxTotalCancelCount)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-撤单次数", "", __LINE__, 0);
		return false;
	}
	if (_maxSelfTradeTimes != 0 && _selfTradeCount >= _maxSelfTradeTimes)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-自成交次数", "", __LINE__, 0);
		return false;
	}
	if (_selfTradeOnMarketVolumeRatioPercent)
	{
		if (!_initMarketVolume
			|| _selfTradeVolume > (_marketData.tradedVolume - *_initMarketVolume) * _selfTradeOnMarketVolumeRatioPercent / 100)
		{
			pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-自成交比例", "", __LINE__, 0);
			return false;
		}
	}

	VolumeType lots = _pInstrument->lots[_level];
	if (lots <= 0)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单条件不满足-lots无效", "", __LINE__, 0);
		return false;
	}
	VolumeType volume = std::rand() % lots + 1;

	int limitId = orderIdGenerator++;
	int FAKId = orderIdGenerator++;
	Order& limitOrder = _orderFeedsByInternalOrderId[limitId];
	Order& FAKOrder = _orderFeedsByInternalOrderId[FAKId];
	limitOrder.strategyLocalId = limitId;
	FAKOrder.strategyLocalId = FAKId;
	auto marketBidVolume = _marketData.bids[0]->volume;
	auto marketAskVolume = _marketData.asks[0]->volume;
	if (marketBidVolume >= marketAskVolume)
	{
		if (marketBidVolume < volume)
		{
			pushLogForStrategy(_logger, "doSelfTrade: 市场流动性不足", "", __LINE__, 0);
			return false;
		}
		else
		{
			limitOrder.longShort = LONG_;
			FAKOrder.longShort = SHORT_;
			_selfTradePrice = _marketData.bids[0]->price + _tick;
		}
	}
	else// if (marketBidVolume < marketAskVolume)
	{
		if (marketAskVolume < volume)
		{
			pushLogForStrategy(_logger, "doSelfTrade: 市场流动性不足", "", __LINE__, 0);
			return false;
		}
		else
		{
			limitOrder.longShort = SHORT_;
			FAKOrder.longShort = LONG_;
			_selfTradePrice = _marketData.asks[0]->price - _tick;
		}
	}
	if (int(round((_selfTradePrice - _marketData.pInstrument->lowerLimit) / _tick)) <= _limitProtectTicks
		|| int(round((_marketData.pInstrument->upperLimit - _selfTradePrice) / _tick)) <= _limitProtectTicks)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 接近停板不报", "", __LINE__, 0);
		return false;
	}
	limitOrder.price = FAKOrder.price = _selfTradePrice;
	limitOrder.volumeTotal = limitOrder.volumeOriginalTotal = volume;
	FAKOrder.volumeTotal = FAKOrder.volumeOriginalTotal = volume;// +1;
	limitOrder.openClose = getOpenClose(limitOrder.longShort, limitOrder.volumeOriginalTotal);
	FAKOrder.openClose = getOpenClose(FAKOrder.longShort, FAKOrder.volumeOriginalTotal);
	limitOrder.orderType = FAKOrder.orderType = LIMIT;
	limitOrder.matchCondition = GFD;
	FAKOrder.matchCondition = FAK;
	STRCPY(limitOrder.instrumentId, _pInstrument->instrumentId);
	STRCPY(FAKOrder.instrumentId, _pInstrument->instrumentId);
	limitOrder.pInstrument = _pInstrument;
	FAKOrder.pInstrument = _pInstrument;
	limitOrder.timeOfMarketDataAtSend = _pInstrument->marketDataRecvOriginTime;
	FAKOrder.timeOfMarketDataAtSend = _pInstrument->marketDataRecvOriginTime;
	FAKOrder.sender = this;

	STRCPY(limitOrder.comments, "Lmt");
	STRCPY(FAKOrder.comments, "FAK");
	limitOrder.exchangeId = FAKOrder.exchangeId = _pInstrument->exchangeId;
	limitOrder.volumeTraded = FAKOrder.volumeTraded = 0;
	limitOrder.orderStatus = FAKOrder.orderStatus = PENDING_ADD;
	limitOrder.level = FAKOrder.level = _level;
	limitOrder.strategyId = FAKOrder.strategyId = _strategyId;
	limitOrder.portfolioId = FAKOrder.portfolioId = _portfolioId;
	limitOrder.orderMotive = FAKOrder.orderMotive = OrderMotive::Hedge;
	limitOrder.sender = this;

    CreateOrderRequest requestLimit;
    requestLimit.order = limitOrder;
	if (OrderService::getInstance().pushMessage(requestLimit))
	{
		_pLimitOrder = &limitOrder;
	}

    CreateOrderRequest requestFak;
    requestFak.order = FAKOrder;
	if (OrderService::getInstance().pushMessage(requestFak))
	{
		_pFAKOrder = &FAKOrder;
	}
	pushLogForStrategy(_logger, limitOrder, "策略准备下单=", __LINE__, 0);
	pushLogForStrategy(_logger, FAKOrder, "策略准备下单=", __LINE__, 0);
	if (!_pFAKOrder && !_pLimitOrder)
	{
		pushLogForStrategy(_logger, "doSelfTrade: 报单失败", "", __LINE__, 0);
		return false;
	}
	else
	{
		return true;
	}
}

bool FastFuturePositionBuildStrategy::doLimitHedge()
{
	if (_netVolumeTraded > 0)
	{
		if (_pInstrument->askSideTradingFlag[_level] == 0
			|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
			|| _pInstrument->askSideTraded[_level] >= _pInstrument->askSideTradesAllowed[_level])
		{
			return false;
		}
		Order hedgeOrder;
		hedgeOrder.longShort = SHORT_;
		hedgeOrder.price = _selfTradePrice;
		hedgeOrder.volumeOriginalTotal = _netVolumeTraded;
		hedgeOrder.openClose = getOpenClose(hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
		hedgeOrder.orderType = LIMIT;
		hedgeOrder.matchCondition = GFD;
		STRCPY(hedgeOrder.instrumentId, _pInstrument->instrumentId);
        hedgeOrder.pInstrument = _pInstrument;
		STRCPY(hedgeOrder.comments, "LmtHdg");
		hedgeOrder.exchangeId = _pInstrument->exchangeId;
		if (sendOrderWithoutInternalOrderId(hedgeOrder, _level, false))
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else if (_netVolumeTraded < 0)
	{
		if (_pInstrument->bidSideTradingFlag[_level] == 0
			|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
			|| _pInstrument->bidSideTraded[_level] >= _pInstrument->bidSideTradesAllowed[_level])
		{
			return false;
		}
		Order hedgeOrder;
		hedgeOrder.longShort = LONG_;
		hedgeOrder.price = _selfTradePrice;
		hedgeOrder.volumeOriginalTotal = -_netVolumeTraded;
		hedgeOrder.openClose = getOpenClose(hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
		hedgeOrder.orderType = LIMIT;
		hedgeOrder.matchCondition = GFD;
		STRCPY(hedgeOrder.instrumentId, _pInstrument->instrumentId);
        hedgeOrder.pInstrument = _pInstrument;
		STRCPY(hedgeOrder.comments, "LmtHdg");
		hedgeOrder.exchangeId = _pInstrument->exchangeId;
		if (sendOrderWithoutInternalOrderId(hedgeOrder, _level, false))
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	return false;
}

bool FastFuturePositionBuildStrategy::doHedge()
{
	if (_netVolumeTraded > 0)
	{
		if (_pInstrument->askSideTradingFlag[_level] == 0
			|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
			|| _pInstrument->askSideTraded[_level] >= _pInstrument->askSideTradesAllowed[_level])
		{
			return false;
		}
		PriceType hedgePrice = _selfTradePrice - _hedgeProtectionTicks * _tick;
		if (!_marketData.pInstrument || hedgePrice > _marketData.pInstrument->upperLimit)
		{
			return false;
		}
		hedgePrice = max<PriceType>(hedgePrice, _marketData.pInstrument->lowerLimit);
		if (auto& bid = _marketData.bids[0]; bid->volume && bid->price >= hedgePrice)
		{
			Order hedgeOrder;
			hedgeOrder.longShort = SHORT_;
			hedgeOrder.price = hedgePrice;
			hedgeOrder.volumeOriginalTotal = _netVolumeTraded;
			hedgeOrder.openClose = getOpenClose(hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
			hedgeOrder.orderType = LIMIT;
			hedgeOrder.matchCondition = FAK;
			STRCPY(hedgeOrder.instrumentId, _pInstrument->instrumentId);
            hedgeOrder.pInstrument = _pInstrument;
			STRCPY(hedgeOrder.comments, "Hdg");
			hedgeOrder.exchangeId = _pInstrument->exchangeId;
			_pFAKOrder = sendOrderWithoutInternalOrderId(hedgeOrder, _level, false);
			if (_pFAKOrder)
			{
				return true;
			}
			else
			{
				return false;
			}
		}
	}
	else if (_netVolumeTraded < 0)
	{
		if (_pInstrument->bidSideTradingFlag[_level] == 0
			|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
			|| _pInstrument->bidSideTraded[_level] >= _pInstrument->bidSideTradesAllowed[_level])
		{
			return false;
		}
		PriceType hedgePrice = _selfTradePrice + _hedgeProtectionTicks * _tick;
		if (!_marketData.pInstrument || hedgePrice < _marketData.pInstrument->lowerLimit)
		{
			return false;
		}
		hedgePrice = min<PriceType>(hedgePrice, _marketData.pInstrument->upperLimit);
		if (auto& ask = _marketData.asks[0]; ask->volume && ask->price <= hedgePrice)
		{
			Order hedgeOrder;
			hedgeOrder.longShort = LONG_;
			hedgeOrder.price = hedgePrice;
			hedgeOrder.volumeOriginalTotal = -_netVolumeTraded;
			hedgeOrder.openClose = getOpenClose(hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
			hedgeOrder.orderType = LIMIT;
			hedgeOrder.matchCondition = FAK;
			STRCPY(hedgeOrder.instrumentId, _pInstrument->instrumentId);
            hedgeOrder.pInstrument = _pInstrument;
			STRCPY(hedgeOrder.comments, "Hdg");
			hedgeOrder.exchangeId = _pInstrument->exchangeId;
			_pFAKOrder = sendOrderWithoutInternalOrderId(hedgeOrder, _level, false);
			if (_pFAKOrder)
			{
				return true;
			}
			else
			{
				return false;
			}
		}
	}
	return false;
}

bool FastFuturePositionBuildStrategy::selfTradeLogicChain()
{
	switch (_selfTradeLogicChain)
	{
	case SelfTradeLogicChain::Ready:
		if (_tradeChanceFlag)
		{
			_tradeChanceFlag = false;
			_newMarketDataFlag = false;
			if (auto nowTime = steady_clock::now();
				nowTime - _lastSelfTradeTime > static_cast<milliseconds>(_selfTradeIntervalMilliSeconds))
			{
				_marketDataGotTime = steady_clock::now();
				_selfTradeLogicChain = SelfTradeLogicChain::StrategicWait;
				pushLogForStrategy(_logger, "Ready to StrategicWait", "", __LINE__, 0);
				return false;
			}
			else
			{
				pushLogForStrategy(_logger, "Between interval, no reaction.", "", __LINE__, 0);
			}
		}
		break;
	case SelfTradeLogicChain::StrategicWait:
		if (_newMarketDataFlag)
		{
			_selfTradeLogicChain = SelfTradeLogicChain::Ready;
			pushLogForStrategy(_logger, "StrategicWait to Ready", "", __LINE__, 0);
			return false;
		}
		else if (auto nowTime = steady_clock::now();
			nowTime - _marketDataGotTime > static_cast<milliseconds>(_waitMilliSeconds))
		{
			_selfTradeLogicChain = SelfTradeLogicChain::SelfTrade;
			pushLogForStrategy(_logger, "StrategicWait to SelfTrade", "", __LINE__, 0);
			return false;
		}
		break;
	case SelfTradeLogicChain::SelfTrade:
		if (doSelfTrade())
		{
			_selfTradeLogicChain = SelfTradeLogicChain::WaitForFAK;
			pushLogForStrategy(_logger, "SelfTrade to WaitForFAK", "", __LINE__, 0);
			return false;
		}
		else
		{
			_selfTradeLogicChain = SelfTradeLogicChain::Ready;
			pushLogForStrategy(_logger, "SelfTrade to Ready", "", __LINE__, 0);
			return false;
		}
		break;
	case SelfTradeLogicChain::WaitForFAK:
		switch (getSimpleOrderStatus(_pFAKOrder))
		{
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
			if (auto FAKTradedVolume = getTradedVolume(_pFAKOrder);
				_limitHedgeFlag && FAKTradedVolume == getOriginalVolume(_pLimitOrder))
			{
				if (FAKTradedVolume != 0)
				{
					_selfTradeVolume += abs(FAKTradedVolume);
					++_selfTradeCount;
					_lastSelfTradeTime = steady_clock::now();
				}
				_pLimitOrder = _pFAKOrder = nullptr;
				_selfTradeLogicChain = SelfTradeLogicChain::Ready;
				pushLogForStrategy(_logger, "WaitForFAK to Ready: selfTradeCount", _selfTradeCount, __LINE__, 0);
				return false;
			}
			else
			{
				_selfTradeLogicChain = SelfTradeLogicChain::WaitForLimit;
				pushLogForStrategy(_logger, "WaitForFAK to WaitForLimit", "", __LINE__, 0);
				return false;
			}
		default:
			break;
		}
		break;
	case SelfTradeLogicChain::WaitForLimit:
		switch (getSimpleOrderStatus(_pLimitOrder))
		{
		case SimpleOrderStatus::ExchangeOrder:
			deleteOrder(*_pLimitOrder);
			break;
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
		{
			int FAKTradedVolume = getTradedVolume(_pFAKOrder);
			int limitTradedVolume = getTradedVolume(_pLimitOrder);
			_netVolumeTraded = FAKTradedVolume + limitTradedVolume;
			_pLimitOrder = _pFAKOrder = nullptr;
			if (FAKTradedVolume != 0 && limitTradedVolume != 0)
			{
				_selfTradeVolume += max(abs(FAKTradedVolume), abs(limitTradedVolume));
				++_selfTradeCount;
				_lastSelfTradeTime = steady_clock::now();
			}
			if (_netVolumeTraded == 0)
			{
				_selfTradeLogicChain = SelfTradeLogicChain::Ready;
				pushLogForStrategy(_logger, "WaitForLimit to Ready: selfTradeCount", _selfTradeCount, __LINE__, 0);
				return false;
			}
			else
			{
				if (_limitHedgeFlag)
				{
					_selfTradeLogicChain = SelfTradeLogicChain::LimitHedge;
					pushLogForStrategy(_logger, "WaitForLimit to LimitHedge: selfTradeCount", _selfTradeCount, __LINE__, 0);
					return false;
				}
				else
				{
					_selfTradeLogicChain = SelfTradeLogicChain::Hedge;
					pushLogForStrategy(_logger, "WaitForLimit to Hedge: selfTradeCount", _selfTradeCount, __LINE__, 0);
					return false;
				}
			}
		}
			break;
		default:
			break;
		}
		break;
	case SelfTradeLogicChain::LimitHedge:
		if (_netVolumeTraded != 0)
		{
			doLimitHedge();
		}
		_selfTradeLogicChain = SelfTradeLogicChain::Ready;
		pushLogForStrategy(_logger, "LimitHedge to Ready", "", __LINE__, 0);
		return false;
		break;
	case SelfTradeLogicChain::Hedge:
		if (getSimpleOrderStatus(_pFAKOrder) == SimpleOrderStatus::Terminated)
		{
			_netVolumeTraded += getTradedVolume(_pFAKOrder);
			_pFAKOrder = nullptr;
		}
		if (getSimpleOrderStatus(_pFAKOrder) == SimpleOrderStatus::Ready)
		{
			if (_netVolumeTraded != 0)
			{
				doHedge();
			}
			else
			{
				_selfTradeLogicChain = SelfTradeLogicChain::Ready;
				pushLogForStrategy(_logger, "Hedge to Ready", "", __LINE__, 0);
				return false;
			}
		}
	}
	return true;
}

OpenClose FastFuturePositionBuildStrategy::getOpenClose(LongShort longShort_, int volume_)
{
	if (_pInstrument->exchangeId != ExchangeId::SHFE
		&& _pInstrument->exchangeId != ExchangeId::INE)
	{
		switch (longShort_)
		{
		case LONG_:
			return (volume_ > _pInstrument->totalClosableShortPosition - _tartgetPosition) ? OPEN : CLOSE;
		case SHORT_:
			return (volume_ > _pInstrument->totalClosableLongPosition - _tartgetPosition) ? OPEN : CLOSE;
		default:
			break;
		}
	}
	else
	{
		switch (longShort_)
		{
		case LONG_:
			if (volume_ > _pInstrument->totalShortPosition - _tartgetPosition)
				return OPEN;
			else if (volume_ <= _pInstrument->todayClosableShortPosition)
				return CLOSE_TODAY;
			else if (volume_ <= _pInstrument->totalClosableShortPosition - _pInstrument->todayClosableShortPosition)
				return CLOSE;
			else
				return OPEN;
		case SHORT_:
			if (volume_ > _pInstrument->totalLongPosition - _tartgetPosition)
				return OPEN;
			else if (volume_ <= _pInstrument->todayClosableLongPosition)
				return CLOSE_TODAY;
			else if (volume_ <= _pInstrument->totalClosableLongPosition - _pInstrument->todayClosableLongPosition)
				return CLOSE;
			else
				return OPEN;
		default:
			break;
		}
	}
	return OPEN_CLOSE_UNINITIALIZED;
}
