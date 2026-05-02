#include "PositionCloseStrategy.h"
#include "../PriceManager.h"
#include "../OptionPricingUtility.h"
#include "../OrderService.h"

using namespace std;
using namespace std::chrono;

PositionCloseStrategy::InstrumentInfo::InstrumentInfo(Instrument* pInstrument_, PositionCloseStrategy* pStrategy_, int level_)
	:pInstrument(pInstrument_), pStrategy(pStrategy_), level(level_)
{
	tick = pInstrument->minimumTick;

	lastBidHitterFlag = pInstrument->bidSideHitterFlag[level];
	lastAskHitterFlag = pInstrument->askSideHitterFlag[level];
	lastBidDimerFlag = pInstrument->bidSideDimerFlag[level];
	lastAskDimerFlag = pInstrument->askSideDimerFlag[level];
}

PositionCloseStrategy::PositionCloseStrategy(int id_,
	PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
	std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_)
{
	setParameters(parameters_);
}

string PositionCloseStrategy::getParameters() const
{
	stringstream ss;
	ss << _hitCredit //0
		<< _delimeter << _hitVolume//1
		<< _delimeter << _dimeCredit//2
		<< _delimeter << _dimeVolume//3
		<< _delimeter << _closeMode//4
		<< _delimeter << _sendOrderCheckNum;//5

	return ss.str();
}

void PositionCloseStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if (!ss) return;
		if (getline(ss, value, _delimeter))
			_hitCredit = stoi(value);//0
		if (getline(ss, value, _delimeter))
			_hitVolume = stoi(value);//1
		if (getline(ss, value, _delimeter))
			_dimeCredit = stoi(value);//2
		if (getline(ss, value, _delimeter))
			_dimeVolume = stoi(value);//3
		if (getline(ss, value, _delimeter))
			_closeMode = stoi(value);//4
		if (getline(ss, value, _delimeter))
			_sendOrderCheckNum = stoi(value);//5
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

void PositionCloseStrategy::setQuickParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if (!ss) return;
		if (getline(ss, value, _delimeter))
			_hitCredit = stoi(value);//0
		if (getline(ss, value, _delimeter))
			_hitVolume = stoi(value);//1
		if (getline(ss, value, _delimeter))
			_dimeCredit = stoi(value);//2
		if (getline(ss, value, _delimeter))
			_dimeVolume = stoi(value);//3
		if (getline(ss, value, _delimeter))
			_closeMode = stoi(value);//4
		if (getline(ss, value, _delimeter));//5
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

bool PositionCloseStrategy::initStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start init strategy...");

	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int size = InstrumentManager::getInstance().getInstrumentsSize();
	auto appliedInstruments = _appliedInstruments;
	_positionList.clear();
	for (auto index : appliedInstruments)
	{
		if (index < 0 || index >= size) continue;
		auto& instrument = instruments[index];
		switch (instrument.instrumentType)
		{
		case InstrumentType::Options:
		case InstrumentType::Futures:
			if (!instrument.pBaseInstrument) continue;
			_positionList.push_back(InstrumentInfo(&instrument, this, _level));
			break;
		default:
			_appliedInstruments.erase(index);
			break;
		}
	}
	_positionMap.clear();
	for (auto& insInfo : _positionList)
	{
		auto& instrument = *insInfo.pInstrument;
		_positionMap[instrument.instrumentId] = &insInfo;
	}
	_orderFeedsByInternalOrderId.clear();

	LOG4CPLUS_INFO(_logger, "Finish init strategy...");

	_sendOrderCheckCount = 0;

	if (_priceSuggestor == NO_SUGGESTOR || _priceSuggestor == SUGGESTOR_UNINITIALIZED)
	{
		for (auto& insInfo : _positionList)
		{
			auto& instrument = *insInfo.pInstrument;
			instrument.errorId[_level] = ERROR_ID_NO_PRICESUGGESTOR;
		}
	}
	if (_portfolioId < 0 || _portfolioId >= MAXIMUM_PORTFOLIO_NUM)
	{
		for (auto& insInfo : _positionList)
		{
			auto& instrument = *insInfo.pInstrument;
			instrument.errorId[_level] = ERROR_ID_PLATFORM_NOT_AVAILABLE;
		}
	}
	_marketDataReader.readLast();
	return true;
}

bool PositionCloseStrategy::cleanUpStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start Deleting Orders...");
	_lastStopStrategyTime = system_clock::now();
	++_stopStrategyCount;
	bool allOrderTerminated = true;
	{
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}		
		for (auto& insInfo : _positionList)
		{
			if (insInfo.pInstrument->tradingStatus == InstrumentTradingStatus::Trading)
			{
				switch (insInfo.getSimpleOrderStatus(insInfo.pDimeBidOrder))
				{
				case InstrumentInfo::SimpleOrderStatus::Ready:
				case InstrumentInfo::SimpleOrderStatus::Terminated:
					insInfo.pDimeBidOrder = nullptr;
					break;
				case InstrumentInfo::SimpleOrderStatus::ExchangeOrder:
					deleteOrder(*insInfo.pDimeBidOrder);
					allOrderTerminated = false;
					break;
				default:
					allOrderTerminated = false;
					break;
				}
				switch (insInfo.getSimpleOrderStatus(insInfo.pDimeAskOrder))
				{
				case InstrumentInfo::SimpleOrderStatus::Ready:
				case InstrumentInfo::SimpleOrderStatus::Terminated:
					insInfo.pDimeAskOrder = nullptr;
					break;
				case InstrumentInfo::SimpleOrderStatus::ExchangeOrder:
					deleteOrder(*insInfo.pDimeAskOrder);
					allOrderTerminated = false;
					break;
				default:
					allOrderTerminated = false;
					break;
				}
			}
			else
			{
				switch (insInfo.getSimpleOrderStatus(insInfo.pDimeBidOrder))
				{
				case InstrumentInfo::SimpleOrderStatus::Ready:
				case InstrumentInfo::SimpleOrderStatus::Terminated:
					insInfo.pDimeBidOrder = nullptr;
					break;
				default:
					allOrderTerminated = false;
					break;
				}
				switch (insInfo.getSimpleOrderStatus(insInfo.pDimeAskOrder))
				{
				case InstrumentInfo::SimpleOrderStatus::Ready:
				case InstrumentInfo::SimpleOrderStatus::Terminated:
					insInfo.pDimeAskOrder = nullptr;
					break;
				default:
					allOrderTerminated = false;
					break;
				}
			}
		}
	}

    for (auto& insInfo : _positionList)
    {
        auto pInstrument = insInfo.pInstrument;
        if (pInstrument)
        {
            DatabaseManager::getInstance().updateInstrument(*pInstrument);
        }
    }

	LOG4CPLUS_INFO(_logger, "Finish Unsub OrderFeeds...");

	return allOrderTerminated;
}

void PositionCloseStrategy::processMarketDatas()
{
	while (auto pNextMd = _marketDataReader.read())
    {
		if (!pNextMd->pInstrument) continue;
		MarketData marketData = *pNextMd;
		if (auto insInfoIt = _positionMap.find(marketData.pInstrument->instrumentId); insInfoIt != _positionMap.end())
		{
			auto& insInfo = *insInfoIt->second;
			switch (insInfo.getSimpleOrderStatus(insInfo.pDimeAskOrder))
			{
			case InstrumentInfo::SimpleOrderStatus::ExchangeOrder:
				for (int i = 0; i < MaxMarketDataLevel; ++i)
				{
					if (auto& ask = marketData.asks[i];
						ask && ask->volume > 0 && abs(ask->price - insInfo.pDimeAskOrder->price) < 0.5 * insInfo.tick)
					{
						ask->volume = max<int>(ask->volume - insInfo.pDimeAskOrder->volumeTotal, 0);
						if (ask->volume == 0)
						{
							for (int j = i; j < MaxMarketDataLevel - 1; ++j)
							{
								marketData.asks[j] = marketData.asks[j + 1];
							}
							marketData.asks[MaxMarketDataLevel - 1].reset();
						}
						break;
					}
				}
				break;
			default:
				break;
			}
			switch (insInfo.getSimpleOrderStatus(insInfo.pDimeBidOrder))
			{
			case InstrumentInfo::SimpleOrderStatus::ExchangeOrder:
				for (int i = 0; i < MaxMarketDataLevel; ++i)
				{
					if (auto& bid = marketData.bids[i]; 
						bid && bid->volume > 0 && abs(bid->price - insInfo.pDimeBidOrder->price) < 0.5 * insInfo.tick)
					{
						bid->volume = max<int>(bid->volume - insInfo.pDimeBidOrder->volumeTotal, 0);
						if (bid->volume == 0)
						{
							for (int j = i; j < MaxMarketDataLevel - 1; ++j)
							{
								marketData.bids[j] = marketData.bids[j + 1];
							}
							marketData.bids[MaxMarketDataLevel - 1].reset();
						}
						break;
					}
				}
				break;
			default:
				break;
			}

			insInfo.marketData = marketData;
			insInfo.recheckHitFlag = true;
		}
	}
}

void PositionCloseStrategy::processMessage(Order const& order)
{
	{
		if (auto it = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
			it != _orderFeedsByInternalOrderId.end())
		{
			it->second = order;
			if (order.matchCondition == MatchCondition::FAK
				&& order.orderStatus == OrderStatus::DELETED)
			{
				if (auto insInfoIt = _positionMap.find(order.instrumentId);
					insInfoIt != _positionMap.end())
				{
					auto& insInfo = *insInfoIt->second;
					auto& marketData = insInfo.marketData;
					bool mdChangeFlag = false;
					switch (order.longShort)
					{
					case LONG_:
						for (int i = 0; i < MaxMarketDataLevel; ++i)
						{
							if (auto& ask = marketData.asks[i]; ask && order.price >= ask->price)
							{
								mdChangeFlag = true;
								for (int j = i; j < MaxMarketDataLevel - 1; ++j)
								{
									marketData.asks[j] = marketData.asks[j + 1];
								}
								marketData.asks[MaxMarketDataLevel - 1].reset();
							}
						}
						break;
					case SHORT_:
						for (int i = 0; i < MaxMarketDataLevel; ++i)
						{
							mdChangeFlag = true;
							if (auto& bid = marketData.bids[i]; bid && order.price <= bid->price)
							{
								for (int j = i; j < MaxMarketDataLevel - 1; ++j)
								{
									marketData.bids[j] = marketData.bids[j + 1];
								}
								marketData.bids[MaxMarketDataLevel - 1].reset();
							}
						}
						break;
					default:
						break;
					}
					if (mdChangeFlag)
					{
						insInfo.recheckHitFlag = true;
					}
				}
			}
		}
	}
}

void PositionCloseStrategy::doStrategyJobs()
{
	processMarketDatas();
	
	Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}

	strategyMain();
}

void PositionCloseStrategy::strategyMain()
{
	try
	{
		for (auto& insInfo : _positionList)
		{
			if (insInfo.pInstrument->tradingStatus == InstrumentTradingStatus::Trading)
			{
				insInfo.refreshTheoreticalPrices();
				while (!insInfo.hitterLogicChain());

				insInfo.refreshDime();
				while (!insInfo.askDimerLogicChain());
				while (!insInfo.bidDimerLogicChain());
			}
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
	}
	catch (char const* e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
	}
	catch (int e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running= No Reason.");
	}
}

bool PositionCloseStrategy::sendOrder(Order& order_)
{
	if (++_sendOrderCheckCount > _sendOrderCheckNum)
	{
		for (auto& insInfo : _positionList)
		{
			auto pInstrument = insInfo.pInstrument;
			pInstrument->askSideHitterFlag[_level] = false;
			pInstrument->bidSideHitterFlag[_level] = false;
			pInstrument->askSideDimerFlag[_level] = false;
			pInstrument->bidSideDimerFlag[_level] = false;
			pInstrument->errorId[_level] = ERROR_ID_HITTERDIMER_SEND_ORDER_LIMIT;
		}

		return false;
	}

	if (!Strategy::sendOrder(order_))
	{
		if (auto insInfoIt = _positionMap.find(order_.instrumentId);
			insInfoIt != _positionMap.end())
		{
			auto& insInfo = *insInfoIt->second;
			insInfo.pInstrument->errorId[_level] = ERROR_ID_SEND_QUOTE_ERROR;
		}
		return false;
	}
	else
	{
		return true;
	}
}

void PositionCloseStrategy::InstrumentInfo::refreshTheoreticalPrices()
{
	PriceType newTheoPrice = pInstrument->theoreticalPrice;
	if (abs(newTheoPrice - lastTheoPrice) > 0.5 * tick)
	{
		recheckHitFlag = true;

		//LOG4CPLUS_DEBUG(pStrategy->_logger, "theoP=" << newTheoPrice << ", id=" << pInstrument->instrumentId);
	}
	lastTheoPrice = newTheoPrice;

	bool newAskHitterFlag = pInstrument->askSideHitterFlag[level];
	if (!lastAskHitterFlag && newAskHitterFlag)
	{
		recheckHitFlag = true;
	}
	bool newBidHitterFlag = pInstrument->bidSideHitterFlag[level];
	if (!lastBidHitterFlag && newBidHitterFlag)
	{
		recheckHitFlag = true;
	}
	lastAskHitterFlag = newAskHitterFlag;
	lastBidHitterFlag = newBidHitterFlag;

	lastAskDimerFlag = pInstrument->askSideDimerFlag[level];
	lastBidDimerFlag = pInstrument->bidSideDimerFlag[level];
}

PositionCloseStrategy::InstrumentInfo::SimpleOrderStatus PositionCloseStrategy::InstrumentInfo::getSimpleOrderStatus(Order* order_)
{
	if (!order_) return SimpleOrderStatus::Ready;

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

bool PositionCloseStrategy::InstrumentInfo::checkHit()
{
	int hitCredit = pStrategy->_hitCredit;

	if (lastBidHitterFlag)
	{
		int hitBuyVolume = 0;
		optional<PriceType> hitBuyPrice = nullopt;
		for (auto& ask : marketData.asks)
		{
			if (ask && ask->volume > 0
				&& ask->price < lastTheoPrice - hitCredit * tick + 0.5 * tick)
			{
				hitBuyVolume += ask->volume;
				hitBuyPrice = ask->price;
			}
			else
			{
				break;
			}
		}
		if (hitBuyVolume > 0 && hitBuyPrice)
		{
			hitVolume = hitBuyVolume;
			hitPrice = hitBuyPrice;
			hitLongShort = LongShort::LONG_;

			//LOG4CPLUS_DEBUG(pStrategy->_logger, "checkHit: 1, instrumentId=" << pInstrument->instrumentId << ", hitVolume=" << hitVolume
			//	<< ", hitPrice=" << *hitPrice << ", hitLongShort=" << hitLongShort);

			return true;
		}
	}
	if (lastAskHitterFlag)
	{
		int hitSellVolume = 0;
		optional<PriceType> hitSellPrice = nullopt;
		for (auto& bid : marketData.bids)
		{
			if (bid && bid->volume > 0
				&& bid->price > lastTheoPrice + hitCredit * tick - 0.5 * tick)
			{
				hitSellVolume += bid->volume;
				hitSellPrice = bid->price;
			}
			else
			{
				break;
			}
		}
		if (hitSellVolume > 0 && hitSellPrice)
		{
			hitVolume = hitSellVolume;
			hitPrice = hitSellPrice;
			hitLongShort = LongShort::SHORT_;

			//LOG4CPLUS_DEBUG(pStrategy->_logger, "checkHit: 1, instrumentId=" << pInstrument->instrumentId << ", hitVolume=" << hitVolume
			//	<< ", hitPrice=" << *hitPrice << ", hitLongShort=" << hitLongShort);

			return true;
		}
	}

	return false;
}

bool PositionCloseStrategy::InstrumentInfo::checkCanSend(LongShort longShort_)
{
	if (pInstrument->totalCancelCount >= pInstrument->maxTotalCancelCount)
	{
		pInstrument->errorId[level] = ERROR_ID_TOTAL_CANCEL_LIMIT;
		return false;
	}

	switch (longShort_)
	{
	case LONG_:
		if (pInstrument->retries[level] >= pInstrument->maxRetries[level]
			|| pInstrument->bidSideTraded[level] >= pInstrument->bidSideTradesAllowed[level])
		{
			pInstrument->errorId[level] = ERROR_ID_CONTROLLED;
			return false;
		}
		break;
	case SHORT_:
		if (pInstrument->retries[level] >= pInstrument->maxRetries[level]
			|| pInstrument->askSideTraded[level] >= pInstrument->askSideTradesAllowed[level])
		{
			pInstrument->errorId[level] = ERROR_ID_CONTROLLED;
			return false;
		}
		break;
	default:
		return false;
	}
	return true;
}

bool PositionCloseStrategy::InstrumentInfo::hitterLogicChain()
{
	switch (_hitterLogicChain)
	{
	case HitterLogicChain::Ready:
		if (recheckHitFlag)
		{
			recheckHitFlag = false;
			_hitterLogicChain = HitterLogicChain::Hit;
		}
		break;
	case HitterLogicChain::Hit:
		if (checkHit() && checkCanSend(hitLongShort) && doSendHitOrder())
		{
			_hitterLogicChain = HitterLogicChain::Finish;
			return false;
		}
		else
		{
			_hitterLogicChain = HitterLogicChain::Ready;
		}
		break;
	case HitterLogicChain::Finish:
		switch (getSimpleOrderStatus(pHitOrder))
		{
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
			pHitOrder = nullptr;
			_hitterLogicChain = HitterLogicChain::Hit;
			break;
		default:
			break;
		}
		break;
	}
	return true;
}

bool PositionCloseStrategy::InstrumentInfo::doSendHitOrder()
{
	bool closeMode = pStrategy->_closeMode;
	int _hitVolume = pStrategy->_hitVolume;

	auto& instrument = *pInstrument;

	if (pHitOrder)
	{
		instrument.errorId[level] = ERROR_ID_INVALID_QUOTE_STATUS;
		return false;
	}

	Order order;

	if (hitLongShort == LongShort::LONG_SHORT_UNINITIALIZED)
	{
		instrument.errorId[level] = ERROR_ID_INVALID_QUOTE;
		return false;
	}
	order.longShort = hitLongShort;

	if (!hitPrice)
	{
		instrument.errorId[level] = ERROR_ID_INVALID_PRICE;
		return false;
	}
	order.price = *hitPrice;

	auto volume = min<VolumeType>(_hitVolume, hitVolume);
	if (closeMode)
	{
		volume = min<VolumeType>(volume, getClosableVolume(order.longShort));
	}
	if (volume <= 0)
	{
		instrument.errorId[level] = ERROR_ID_INVALID_QUOTE;
		return false;
	}
	order.volumeOriginalTotal = volume;

	order.openClose = getOpenClose(order.longShort, order.volumeOriginalTotal);
	if (closeMode && order.openClose == OPEN)
	{
		instrument.errorId[level] = ERROR_ID_CANNOT_CLOSE_POSITION;
		return false;
	}
	
	order.orderStatus = OrderStatus::PENDING_ADD;
	STRCPY(order.instrumentId, instrument.instrumentId);
	order.orderType = LIMIT;
	order.matchCondition = FAK;
	order.exchangeId = instrument.exchangeId;
	STRCPY(order.comments, "Hit");

	order.delta = instrument.skewCashDelta;
	order.vega = instrument.vega;
	order.theoreticalPrice = instrument.theoreticalPrice;
	order.volatility = instrument.theoreticalVolatility;
	if (auto pBaseInstrument = instrument.pBaseInstrument; pBaseInstrument)
	{
		switch (pBaseInstrument->instrumentType)
		{
		case InstrumentType::Consolidate:
			if (auto pRefInstrument = pBaseInstrument->pRefInstrument; pRefInstrument)
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(*pRefInstrument);
				order.basis = OptionPricingUtility::getNarrowS0(instrument) - order.basePrice + (instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN);
			}
			else
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
				order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			}
			break;
		case InstrumentType::Futures:
		default:
			order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
			order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			break;
		}
	}
	else
	{
		order.basePrice = NAN;
		order.basis = NAN;
	}

	int64_t internalOrderId = orderIdGenerator++;
	order.strategyLocalId = internalOrderId;
	order.orderMotive = OrderMotive::Hit;
	Order& finOrder = pStrategy->_orderFeedsByInternalOrderId[internalOrderId] = order;
	if (pStrategy->sendOrder(finOrder))
	{
		pHitOrder = &finOrder;
		instrument.errorId[level] = ERROR_ID_NO_ERROR;
		return true;
	}
	else
	{
		return false;
	}
}

void PositionCloseStrategy::InstrumentInfo::refreshDime()
{
	int dimeCredit = pStrategy->_dimeCredit;

	if (auto& bid1 = marketData.bids[0];
		bid1 && bid1->volume > 0 && bid1->price < lastTheoPrice - dimeCredit * tick)
	{
		//if (abs(*bidDimePrice - (bid1->price + tick)) > 0.5 * tick)
		//{
		//	LOG4CPLUS_DEBUG(pStrategy->_logger, "refreshDime: bidDimePrice=" << bid1->price + tick << ", id=" << pInstrument->instrumentId);
		//}

		bidDimePrice = bid1->price + tick;
	}
	else
	{
		bidDimePrice = nullopt;
	}
	if (auto& ask1 = marketData.asks[0];
		ask1 && ask1->volume > 0 && ask1->price > lastTheoPrice + dimeCredit * tick)
	{
		//if (abs(*askDimePrice - (ask1->price - tick)) > 0.5 * tick)
		//{
		//	LOG4CPLUS_DEBUG(pStrategy->_logger, "refreshDime: askDimePrice=" << ask1->price - tick << ", id=" << pInstrument->instrumentId);
		//}

		askDimePrice = ask1->price - tick;
	}
	else
	{
		askDimePrice = nullopt;
	}
}

bool PositionCloseStrategy::InstrumentInfo::askDimerLogicChain()
{
	int dimeVolume = pStrategy->_dimeVolume;
	switch (_askDimerLogicChain)
	{
	case DimerLogicChain::Ready:
		if (lastAskDimerFlag && checkCanSend(SHORT_) && doSendDimeOrder(SHORT_))
		{
			_askDimerLogicChain = DimerLogicChain::Diming;
			return false;
		}
		break;
	case DimerLogicChain::Diming:
		switch (getSimpleOrderStatus(pDimeAskOrder))
		{
		case SimpleOrderStatus::ExchangeOrder:
			if (!askDimePrice
				|| abs(*askDimePrice - pDimeAskOrder->price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| pDimeAskOrder->volumeTotal != dimeVolume
				|| !lastAskDimerFlag
				|| !checkCanSend(SHORT_))
			{
				pStrategy->deleteOrder(*pDimeAskOrder);
			}
			break;
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
			pDimeAskOrder = nullptr;
			_askDimerLogicChain = DimerLogicChain::Ready;
			break;
		default:
			break;
		}
		break;
	}
	return true;
}

bool PositionCloseStrategy::InstrumentInfo::bidDimerLogicChain()
{
	int dimeVolume = pStrategy->_dimeVolume;
	switch (_bidDimerLogicChain)
	{
	case DimerLogicChain::Ready:
		if (lastBidDimerFlag && checkCanSend(LONG_) && doSendDimeOrder(LONG_))
		{
			_bidDimerLogicChain = DimerLogicChain::Diming;
			return false;
		}
		break;
	case DimerLogicChain::Diming:
		switch (getSimpleOrderStatus(pDimeBidOrder))
		{
		case SimpleOrderStatus::ExchangeOrder:
			if (!bidDimePrice
				|| abs(*bidDimePrice - pDimeBidOrder->price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| pDimeBidOrder->volumeTotal != dimeVolume
				|| !lastBidDimerFlag
				|| !checkCanSend(LONG_))
			{
				pStrategy->deleteOrder(*pDimeBidOrder);
			}
			break;
		case SimpleOrderStatus::Ready:
		case SimpleOrderStatus::Terminated:
			pDimeBidOrder = nullptr;
			_bidDimerLogicChain = DimerLogicChain::Ready;
			break;
		default:
			break;
		}
		break;
	}
	return true;
}

bool PositionCloseStrategy::InstrumentInfo::doSendDimeOrder(LongShort longShort_)
{
	int dimeVolume = pStrategy->_dimeVolume;
	bool closeMode = pStrategy->_closeMode;

	auto& instrument = *pInstrument;

	if (dimeVolume <= 0)
	{
		instrument.errorId[level] = ERROR_ID_INVALID_QUOTE;
		return false;
	}

	Order order;

	switch (longShort_)
	{
	case LONG_:
		if (pDimeBidOrder)
		{
			instrument.errorId[level] = ERROR_ID_INVALID_QUOTE_STATUS;
			return false;
		}
		if (!bidDimePrice)
		{
			instrument.errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
		order.price = *bidDimePrice;
		break;
	case SHORT_:
		if (pDimeAskOrder)
		{
			instrument.errorId[level] = ERROR_ID_INVALID_QUOTE_STATUS;
			return false;
		}
		if (!askDimePrice)
		{
			instrument.errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
		order.price = *askDimePrice;
		break;
	default:
		return false;
	}

	order.longShort = longShort_;
	order.volumeOriginalTotal = dimeVolume;
	order.openClose = getOpenClose(order.longShort, order.volumeOriginalTotal);
	if (closeMode && order.openClose == OPEN)
	{
		instrument.errorId[level] = ERROR_ID_CANNOT_CLOSE_POSITION;
		return false;
	}

	order.orderStatus = OrderStatus::PENDING_ADD;
	STRCPY(order.instrumentId, instrument.instrumentId);
	order.orderType = LIMIT;
	order.matchCondition = GFD;
	order.exchangeId = instrument.exchangeId;
	STRCPY(order.comments, "Dime");

	order.delta = instrument.skewCashDelta;
	order.vega = instrument.vega;
	order.theoreticalPrice = instrument.theoreticalPrice;
	order.volatility = instrument.theoreticalVolatility;
	if (auto pBaseInstrument = instrument.pBaseInstrument; pBaseInstrument)
	{
		switch (pBaseInstrument->instrumentType)
		{
		case InstrumentType::Consolidate:
			if (auto pRefInstrument = pBaseInstrument->pRefInstrument; pRefInstrument)
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(*pRefInstrument);
				order.basis = OptionPricingUtility::getNarrowS0(instrument) - order.basePrice + (instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN);
			}
			else
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
				order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			}
			break;
		case InstrumentType::Futures:
		default:
			order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
			order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			break;
		}
	}
	else
	{
		order.basePrice = NAN;
		order.basis = NAN;
	}

	int64_t internalOrderId = orderIdGenerator++;
	order.strategyLocalId = internalOrderId;
	order.orderMotive = OrderMotive::Dime;
	Order& finOrder = pStrategy->_orderFeedsByInternalOrderId[internalOrderId] = order;
	if (pStrategy->sendOrder(finOrder))
	{
		switch (longShort_)
		{
		case LONG_:
			pDimeBidOrder = &finOrder;
			break;
		case SHORT_:
			pDimeAskOrder = &finOrder;
			break;
		default:
			instrument.errorId[level] = ERROR_ID_INVALID_QUOTE;
			return false;
		}
		instrument.errorId[level] = ERROR_ID_NO_ERROR;
		return true;
	}
	else
	{
		return false;
	}
}

int PositionCloseStrategy::InstrumentInfo::getClosableVolume(LongShort longShort_)
{
	if (pInstrument->exchangeId != ExchangeId::SHFE && pInstrument->exchangeId != ExchangeId::INE)
	{
		switch (longShort_)
		{
		case LONG_:
			return pInstrument->totalClosableShortPosition;
		case SHORT_:
			return pInstrument->totalClosableLongPosition;
		default:
			break;
		}
	}
	else
	{
		switch (longShort_)
		{
		case LONG_:
			return max<VolumeType>(pInstrument->todayClosableShortPosition, pInstrument->totalClosableShortPosition - pInstrument->todayClosableShortPosition);
		case SHORT_:
			return max<VolumeType>(pInstrument->todayClosableLongPosition, pInstrument->totalClosableLongPosition - pInstrument->todayClosableLongPosition);
		default:
			break;
		}
	}
	return 0;
}

OpenClose PositionCloseStrategy::InstrumentInfo::getOpenClose(LongShort longShort_, int volume_)
{
	if (pInstrument->exchangeId != ExchangeId::SHFE && pInstrument->exchangeId != ExchangeId::INE)
	{
		switch (longShort_)
		{
		case LONG_:
			return (volume_ > pInstrument->totalClosableShortPosition) ? OPEN : CLOSE;
		case SHORT_:
			return (volume_ > pInstrument->totalClosableLongPosition) ? OPEN : CLOSE;
		default:
			break;
		}
	}
	else
	{
		switch (longShort_)
		{
		case LONG_:
			if (volume_ > pInstrument->totalShortPosition)
				return OPEN;
			else if (volume_ <= pInstrument->todayClosableShortPosition)
				return CLOSE_TODAY;
			else if (volume_ <= pInstrument->totalClosableShortPosition - pInstrument->todayClosableShortPosition)
				return CLOSE;
			else
				return OPEN;
		case SHORT_:
			if (volume_ > pInstrument->totalLongPosition)
				return OPEN;
			else if (volume_ <= pInstrument->todayClosableLongPosition)
				return CLOSE_TODAY;
			else if (volume_ <= pInstrument->totalClosableLongPosition - pInstrument->todayClosableLongPosition)
				return CLOSE;
			else
				return OPEN;
		default:
			break;
		}
	}
	return OPEN_CLOSE_UNINITIALIZED;
}

