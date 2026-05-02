#include "FlexibleHedgeFutureMarketMakingStrategy.h"
#include "OrderService.h"
#include "InstrumentManager.h"
#include "math.h"

using namespace std;
using namespace std::chrono;

log4cplus::Logger *_testLogger = nullptr;

//void TraversalibleMarketDataRecordQueue::setRollingWindow(int second_)
//{
//	_recordTime = static_cast<chrono::seconds>(second_);
//}
//
//void TraversalibleMarketDataRecordQueue::insertData(PriceType newPrice_)
//{
//	//if (newPrice_ > 0)
//	//{
//	//	MarketDataRecord newRecord;
//	//	newRecord.freshTime = chrono::steady_clock::now();
//	//	newRecord.lastPriceOnMarket = newPrice_;
//
//	//	_data.push_back(newRecord);
//	//}
//}
//
//void TraversalibleMarketDataRecordQueue::clear()
//{
//	_data.clear();
//}

//OptionalPrice TraversalibleMarketDataRecordQueue::getInterval()
//{
//	//OptionalPrice maxPrice = nullopt, minPrice = nullopt;
//	//try
//	//{
//	//	auto startTime = chrono::steady_clock::now() - _recordTime;
//	//	if (_data.size())
//	//	{
//	//		for (auto& data : _data)
//	//		{
//	//			if (data.freshTime > startTime)
//	//			{
//	//				maxPrice = maxPrice ? max(*maxPrice, data.lastPriceOnMarket) : data.lastPriceOnMarket;
//	//				minPrice = minPrice ? min(*minPrice, data.lastPriceOnMarket) : data.lastPriceOnMarket;
//	//			}
//	//			//else
//	//			//{
//	//			//	_data.erase(_data.begin(), it.base());
//	//			//	break;
//	//			//}
//	//		}
//	//	}
//	//}
//	//catch (std::exception const& e)
//	//{
//	//	cout << "Exception When getInterval=" << e.what() << endl;
//	//	LOG4CPLUS_ERROR(logger, "Exception When getInterval=" << e.what());
//	//}
//	//catch (char const *e)
//	//{
//	//	cout << "Exception When getInterval=" << e << endl;
//	//	LOG4CPLUS_ERROR(logger, "Exception When getInterval=" << e);
//	//}
//	//catch (int e)
//	//{
//	//	cout << "Exception When getInterval=" << e << endl;
//	//	LOG4CPLUS_ERROR(logger, "Exception When getInterval=" << e);
//	//}
//	//catch (...)
//	//{
//	//	cout << "Exception When getInterval= No Reason." << endl;
//	//	LOG4CPLUS_ERROR(logger, "Exception When getInterval= No Reason.");
//	//}
//	//if (minPrice && maxPrice)
//	//{
//	//	return *maxPrice - *minPrice;
//	//}
//	//else
//	//{
//		return nullopt;
//	//}
//}

bool OptionalPricePair::compareIntegrity(OptionalPricePair const& rhs) const
{
	if ((bidPrice && !rhs.bidPrice)
		|| (!bidPrice && rhs.bidPrice)
		|| (askPrice && !rhs.askPrice)
		|| (!askPrice && !rhs.askPrice))
	{
		return true;
	}
	else
	{
		return false;
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::clear()
{
	bidOrder = nullptr;
	askOrder = nullptr;
}

bool FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::isTraded() const
{
	return (bidOrder && bidOrder->volumeTraded != 0)
		|| (askOrder && askOrder->volumeTraded != 0);
}

int FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getTradedPositionExposure() const
{
	int ret = 0;
	if (bidOrder)
	{
		ret += bidOrder->volumeTraded;
	}
	if (askOrder)
	{
		ret -= askOrder->volumeTraded;
	}
	return ret;
}

PriceType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getTradedMoneyExposure() const
{
	PriceType ret = 0;
	if (bidOrder)
	{
		ret += bidOrder->volumeTraded * bidOrder->orderPrice;
	}
	if (askOrder)
	{
		ret -= askOrder->volumeTraded * askOrder->orderPrice;
	}
	return ret;
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getBidOriginalVolume() const
{
	return bidOrder ? bidOrder->volumeOriginalTotal : 0;
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getBidTotalVolume() const
{
	return bidOrder ? bidOrder->volumeTotal : 0;
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getBidResidueVolume() const
{
	return bidOrder ? bidOrder->volumeOriginalTotal - bidOrder->volumeTraded : 0;
}

OptionalPrice FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getBidPrice() const
{
	if (bidOrder)
	{
		return bidOrder->orderPrice;
	}
	else
	{
		return nullopt;
	}
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getAskOriginalVolume() const
{
	return askOrder ? askOrder->volumeOriginalTotal : 0;
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getAskTotalVolume() const
{
	return askOrder ? askOrder->volumeTotal : 0;
}

VolumeType FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getAskResidueVolume() const
{
	return askOrder ? askOrder->volumeOriginalTotal - askOrder->volumeTraded : 0;
}

OptionalPrice FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getAskPrice() const
{
	if (askOrder)
	{
		return askOrder->orderPrice;
	}
	else
	{
		return nullopt;
	}
}

OptionalPricePair FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getQuotePrices() const
{
	OptionalPricePair ret;
	if (bidOrder)
	{
		ret.bidPrice = bidOrder->orderPrice;
	}
	if (askOrder)
	{
		ret.askPrice = askOrder->orderPrice;
	}
	return ret;
}

QuoteStatus FlexibleHedgeFutureMarketMakingStrategy::SyntheticQuote::getSyntheticQuoteStatus()
{
	if (bidOrder && bidOrder->orderStatus == OrderStatus::INSERT_FAILED) bidOrder = nullptr;
	if (askOrder && askOrder->orderStatus == OrderStatus::INSERT_FAILED) askOrder = nullptr;

	OrderStatus bidStatus = bidOrder ? bidOrder->orderStatus : OrderStatus::READY;
	OrderStatus askStatus = askOrder ? askOrder->orderStatus : OrderStatus::READY;

	auto isBothStatus = [=](OrderStatus status_) { return bidStatus == status_ && askStatus == status_; };
	auto isAnyStatus = [=](OrderStatus status_) { return bidStatus == status_ || askStatus == status_; };
	QuoteStatus ret = QuoteStatus::ERROR_STATUS;
	
	if (isBothStatus(OrderStatus::FILLED))
	{
		ret = QuoteStatus::FILLED;
	}
	else if (isBothStatus(OrderStatus::READY))
	{
		ret = QuoteStatus::READY;
	}
	else if (isBothStatus(OrderStatus::EXCHANGE_ORDER))
	{
		ret = QuoteStatus::EXCHANGE_ORDER;
	}
	else if (isAnyStatus(OrderStatus::PENDING_ADD))
	{
		if (isAnyStatus(OrderStatus::PENDING_ADD) || isAnyStatus(OrderStatus::EXCHANGE_ORDER)
			|| isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::PENDING_ADD;
		}
	}
	else if (isAnyStatus(OrderStatus::PENDING_DELETE))
	{
		if (isAnyStatus(OrderStatus::PENDING_DELETE) || isAnyStatus(OrderStatus::EXCHANGE_ORDER) || isAnyStatus(OrderStatus::PARTIAL_FILLED)
			|| isAnyStatus(OrderStatus::FILLED) || isAnyStatus(OrderStatus::DELETED)
			|| isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::PENDING_DELETE;
		}
	}
	else if (isAnyStatus(OrderStatus::EXCHANGE_ORDER))
	{
		if (isAnyStatus(OrderStatus::PARTIAL_FILLED) || isAnyStatus(OrderStatus::FILLED) || isAnyStatus(OrderStatus::DELETED)
			|| isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::PARTIAL_FILLED;
		}
	}
	else if (isAnyStatus(OrderStatus::PARTIAL_FILLED))
	{
		if (isAnyStatus(OrderStatus::PARTIAL_FILLED) || isAnyStatus(OrderStatus::FILLED) || isAnyStatus(OrderStatus::DELETED)
			|| isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::PARTIAL_FILLED;
		}
	}
	else if (isAnyStatus(OrderStatus::DELETED))
	{
		if (isAnyStatus(OrderStatus::DELETED) || isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::DELETED;
		}
	}
	else if (isAnyStatus(OrderStatus::FILLED))
	{
		if (isAnyStatus(OrderStatus::DELETED))
		{
			ret = QuoteStatus::DELETED;
		}
		else if (isAnyStatus(OrderStatus::READY))
		{
			ret = QuoteStatus::FILLED;
		}
	}

	if (ret == QuoteStatus::ERROR_STATUS)
	{
		// log
		if (_testLogger)
		{
			LOG4CPLUS_ERROR(*_testLogger, "超预期合成双边单状态: bidStatus=" << bidStatus << ", askStatus=" << askStatus);
			//assert(false);
		}
	}
	return ret;
}

FlexibleHedgeFutureMarketMakingStrategy::FlexibleHedgeFutureMarketMakingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	_testLogger = &_logger;
	setParameters(parameters_);
}

char _delimeter = ';';
string FlexibleHedgeFutureMarketMakingStrategy::getParameters() const
{
	stringstream ss;
	ss << _requoteTicks//0
		<< _delimeter << _backupTicks//1
		<< _delimeter << _limitProtectTicks//2
		<< _delimeter << _positionLimit//3
		<< _delimeter << _hedgeProtectionTicks//4
		<< _delimeter << _maxQuoteTick//5
		<< _delimeter << _windowSize//6

		<< _delimeter << _obligationJoinVolume//7
		<< _delimeter << _obligationMinQuoteTick//8
		<< _delimeter << _spreadJoinVolume//9
		<< _delimeter << _spreadMinQuoteTick//10

		<< _delimeter << _tolerablePositionExposure//11
		<< _delimeter << _orderBookStableDepth//12
		<< _delimeter << _orderBookStableCommittee//13
		<< _delimeter << _limitHedgeProfitTick//14

		<< _delimeter << _stopLossTick//15

		<< _delimeter << _samePlaceHedgeThreshold//16
		<< _delimeter << _stableHedgeShiftingTime//17
		<< _delimeter << _smallTradeHedgeWaitTime//18
		
		<< _delimeter << _baseWindowSize//19

		<< _delimeter << _doubleLevelQuoteFlag//20
		<< _delimeter << _finishQuickHedgeFlag//21

		<< _delimeter << _aggressiveBOSFlag//22
		<< _delimeter << _noCrossFlag;//23

	return ss.str();
}

void FlexibleHedgeFutureMarketMakingStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_requoteTicks = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_backupTicks = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_limitProtectTicks = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_positionLimit = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_hedgeProtectionTicks = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxQuoteTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_windowSize = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_obligationJoinVolume = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_obligationMinQuoteTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_spreadJoinVolume = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_spreadMinQuoteTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_tolerablePositionExposure = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_orderBookStableDepth = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_orderBookStableCommittee = stod(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_limitHedgeProfitTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_stopLossTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_samePlaceHedgeThreshold = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_stableHedgeShiftingTime = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_smallTradeHedgeWaitTime = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_baseWindowSize = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_doubleLevelQuoteFlag = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_finishQuickHedgeFlag = stoi(value);
		
		getline(ss, value, _delimeter);
		if (!ss) return;
		_aggressiveBOSFlag = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_noCrossFlag = stoi(value);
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

bool FlexibleHedgeFutureMarketMakingStrategy::initStrategyJobs()
{
	OrderService::getInstance().registerOrderListener(this);
	auto instruments = InstrumentManager::getInstance().getInstruments();
	_instrumentBook.clear();
	for (auto index : _appliedInstruments)
	{
		auto pInstrument = &instruments[index];
		MarketDataService::getInstance().subscribeMarketData(this, pInstrument->instrumentId);
		auto& insInfo = _instrumentBook[pInstrument->instrumentId];
		insInfo.pInstrument = pInstrument;
		//insInfo.marketDataRecordQueue.setRollingWindow(_volatilityTimeRollingWindow);
		if (pInstrument->pBaseInstrument && pInstrument->pBaseInstrument->instrumentId != pInstrument->instrumentId)
		{
			insInfo.pBaseInstrument = pInstrument->pBaseInstrument;
			MarketDataService::getInstance().subscribeMarketData(this, insInfo.pBaseInstrument->instrumentId);
		}
	}

	return true;
}

bool FlexibleHedgeFutureMarketMakingStrategy::cleanUpStrategyJobs()
{
	LOG4CPLUS_DEBUG(_logger, "Start Deleting Orders...");
	while (true)
	{
		bool allOrderTerminated = true;
		for (auto &pair : _instrumentBook)
		{
			bool thisOrderTerminated = true;
			auto& insInfo_ = pair.second;
			if (insInfo_.quoteMode != QuoteMode::CLEAN_UP_MODE)
			{
				if (auto obligationQuoteStatus = insInfo_.obligationOrder.getSyntheticQuoteStatus(); obligationQuoteStatus != QuoteStatus::READY)
				{
					switch (obligationQuoteStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						thisOrderTerminated = false;
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						thisOrderTerminated = false;
						deleteQuote(insInfo_.obligationOrder);
						break;
					default:
						if (auto newTradedNetPosition = insInfo_.obligationOrder.getTradedPositionExposure(); newTradedNetPosition)
						{
							insInfo_.positionExposure += newTradedNetPosition;
							insInfo_.moneyExposure += insInfo_.obligationOrder.getTradedMoneyExposure();
							updateAverageTradeCost(insInfo_);
						}
						insInfo_.obligationOrder.clear();
						break;
					}
				}
				if (auto spreadQuoteStatus = insInfo_.spreadOrder.getSyntheticQuoteStatus(); spreadQuoteStatus != QuoteStatus::READY)
				{
					switch (spreadQuoteStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						thisOrderTerminated = false;
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						thisOrderTerminated = false;
						deleteQuote(insInfo_.spreadOrder);
						break;
					default:
						if (auto newTradedNetPosition = insInfo_.spreadOrder.getTradedPositionExposure(); newTradedNetPosition)
						{
							insInfo_.positionExposure += newTradedNetPosition;
							insInfo_.moneyExposure += insInfo_.spreadOrder.getTradedMoneyExposure();
							updateAverageTradeCost(insInfo_);
						}
						insInfo_.spreadOrder.clear();
						break;
					}
				}
				if (auto hedgeOrder = insInfo_.hedgeOrder; hedgeOrder)
				{
					switch (hedgeOrder->orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						thisOrderTerminated = false;
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						thisOrderTerminated = false;
						deleteOrder(*hedgeOrder);
						break;
					default:
						if (auto hedgeOrder = insInfo_.hedgeOrder; hedgeOrder->volumeTraded)
						{
							switch (hedgeOrder->longShort)
							{
							case LONG_:
								insInfo_.positionExposure += hedgeOrder->volumeTraded;
								insInfo_.moneyExposure += hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
								break;
							case SHORT_:
								insInfo_.positionExposure -= hedgeOrder->volumeTraded;
								insInfo_.moneyExposure -= hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
								break;
							default:
								break;
							}
							updateAverageTradeCost(insInfo_);
						}
						insInfo_.hedgeOrder = nullptr;
						break;
					}
				}
			}
			if (_finishQuickHedgeFlag && insInfo_.positionExposure != 0 && thisOrderTerminated
				&& !isInstrumentLimitedNotToQuote(insInfo_.pInstrument))
			{
				insInfo_.quoteMode = QuoteMode::CLEAN_UP_MODE;
				if (insInfo_.hedgeRetries < 5)
				{
					thisOrderTerminated = false;
					doQuickHedge(insInfo_);
				}
			}
			allOrderTerminated &= thisOrderTerminated;
			updateInstrumentObligationStat(insInfo_);
		}
		if (allOrderTerminated) break;
		processOrders();
	}
	LOG4CPLUS_DEBUG(_logger, "Finish Deleting Orders...");
	_instrumentBook.clear();
	_orderFeedsByInternalOrderId.clear();
	OrderService::getInstance().unregisterOrderListener(this);
	MarketDataService::getInstance().unsubscribeMarketData(this);
	LOG4CPLUS_DEBUG(_logger, "Finish Cleaning-up...");
	return true;
}

void FlexibleHedgeFutureMarketMakingStrategy::strategyMain()
{
	try
	{
		MarketData marketData;
		while (_marketDataQueue.try_dequeue(marketData))
		{
			processMarketData(marketData);
		}

		for (auto& insInfoPair : _instrumentBook)
		{
			doQuote(insInfoPair.second);
			updateInstrumentObligationStat(insInfoPair.second);
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(logger, "Exception When Strategy Running=" << e.what());
	}
	catch (char const *e)
	{
		LOG4CPLUS_ERROR(logger, "Exception When Strategy Running=" << e);
	}
	catch (int e)
	{
		LOG4CPLUS_ERROR(logger, "Exception When Strategy Running=" << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(logger, "Exception When Strategy Running= No Reason.");
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::doQuote(InstrumentQuoteInfo& insInfo_)
{
	auto pInstrument = insInfo_.pInstrument;
	switch (insInfo_.quoteMode)
	{
	case QuoteMode::STABLE_QUOTE_MODE:
	{
		auto obligationQuoteStatus = insInfo_.obligationOrder.getSyntheticQuoteStatus();
		auto spreadQuoteStatus = insInfo_.spreadOrder.getSyntheticQuoteStatus();
		bool modeChangeFlag = insInfo_.positionExposure != 0;
		if (obligationQuoteStatus == QuoteStatus::READY && spreadQuoteStatus == QuoteStatus::READY)
		{
			if (modeChangeFlag)
			{
				//insInfo_.bias = BiasCondition::NEUTRAL;
				if (/*(abs(insInfo_.positionExposure) > _tolerablePositionExposure)
					||*/ !isOrderBookStable(insInfo_))
				{
					LOG4CPLUS_DEBUG(_logger, "STABLE_QUOTE_MODE->QUICK_HEDGE_MODE, reason:"
						<< (abs(insInfo_.positionExposure) > _tolerablePositionExposure ? "持仓超限" : "")
						<< (!isOrderBookStable(insInfo_) ? "盘口不稳" : ""));
					insInfo_.quoteMode = QuoteMode::QUICK_HEDGE_MODE;
					break;
				}
				else
				{
					LOG4CPLUS_DEBUG(_logger, "STABLE_QUOTE_MODE->STABLE_HEDGE_MODE, reason: positionExposure=" << insInfo_.positionExposure);
					insInfo_.quoteMode = QuoteMode::STABLE_HEDGE_MODE;
					break;
				}
			}
			else
			{
				insInfo_.breakDownFlag = false;
			}
		}
		switch (obligationQuoteStatus)
		{
		case QuoteStatus::READY:
		{
			if (modeChangeFlag || !isOrderBookStable(insInfo_)) break;
			if (isInstrumentLimitedNotToQuote(pInstrument)) break;
			bool ret = sendQuote(insInfo_.obligationOrder, pInstrument, getObligationSuggestedPrices(insInfo_), pInstrument->lots[_level] - _doubleLevelQuoteFlag, "MM");
			if (_aggressiveBOSFlag && ret)
			{
				LOG4CPLUS_DEBUG(_logger, "SendQuote: conservativeBaseBid=" << insInfo_.conservativeBaseBid.value_or(0)
					<< ", bidBaseOffset=" << insInfo_.bidBaseOffset.value_or(0)
					<< ", baseBid=" << (insInfo_.baseMarketData.bids[0] ? insInfo_.baseMarketData.bids[0]->price : 0)
					<< ", conservativeBaseAsk=" << insInfo_.conservativeBaseAsk.value_or(0)
					<< ", askBaseOffset=" << insInfo_.askBaseOffset.value_or(0)
					<< ", baseAsk=" << (insInfo_.baseMarketData.asks[0] ? insInfo_.baseMarketData.asks[0]->price : 0));
			}
		}
			break;
		case QuoteStatus::PENDING_ADD:
			break;
		case QuoteStatus::EXCHANGE_ORDER:
			if (modeChangeFlag || !isOrderBookStable(insInfo_)
				|| isObligationNeedChange(insInfo_)
				|| isInstrumentLimitedNotToQuote(pInstrument))
			{
				deleteQuote(insInfo_.obligationOrder);
			}
			break;
		case QuoteStatus::PARTIAL_FILLED:
			deleteQuote(insInfo_.obligationOrder);
			break;
		case QuoteStatus::PENDING_DELETE:
			break;
		case QuoteStatus::DELETED:
		case QuoteStatus::FILLED:
			if (auto newTradedNetPosition = insInfo_.obligationOrder.getTradedPositionExposure(); newTradedNetPosition)
			{
				insInfo_.tradeStart = steady_clock::now();
				insInfo_.positionExposure += newTradedNetPosition;
				insInfo_.moneyExposure += insInfo_.obligationOrder.getTradedMoneyExposure();
				if (insInfo_.obligationOrder.getAskResidueVolume() == 0 && insInfo_.obligationOrder.getAskOriginalVolume() != 0)
				{
					LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getAskResidueVolume=" << insInfo_.obligationOrder.getAskResidueVolume()
						<< ", getAskOriginalVolume=" << insInfo_.obligationOrder.getAskOriginalVolume());
					insInfo_.breakDownFlag = true;
					insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getAskPrice());
					insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
				}
				else if (insInfo_.obligationOrder.getBidResidueVolume() == 0 && insInfo_.obligationOrder.getBidOriginalVolume() != 0)
				{
					LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getBidResidueVolume=" << insInfo_.obligationOrder.getBidResidueVolume()
						<< ", getBidOriginalVolume=" << insInfo_.obligationOrder.getBidOriginalVolume());
					insInfo_.breakDownFlag = true;
					insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getBidPrice());
					insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
				}
				else
				{
					updateAverageTradeCost(insInfo_);
				}
			}
			insInfo_.obligationOrder.clear();
			break;
		default:
			// log
			LOG4CPLUS_ERROR(_logger, "超预期obligationOrder状态: obligationQuoteStatus=" << obligationQuoteStatus);
			//assert(false);
			break;
		}
		if (_doubleLevelQuoteFlag)
		{
			switch (spreadQuoteStatus)
			{
			case QuoteStatus::READY:
				if (modeChangeFlag || !isOrderBookStable(insInfo_)) break;
				if (isInstrumentLimitedNotToQuote(pInstrument)) break;
				sendQuote(insInfo_.spreadOrder, pInstrument, getSpreadSuggestedPrices(insInfo_), 1, "MM", false);
				break;
			case QuoteStatus::PENDING_ADD:
				break;
			case QuoteStatus::EXCHANGE_ORDER:
				if (modeChangeFlag || !isOrderBookStable(insInfo_)
					|| isSpreadNeedChange(insInfo_)
					|| isInstrumentLimitedNotToQuote(pInstrument))
				{
					deleteQuote(insInfo_.spreadOrder);
				}
				break;
			case QuoteStatus::PARTIAL_FILLED:
				deleteQuote(insInfo_.spreadOrder);
				break;
			case QuoteStatus::PENDING_DELETE:
				break;
			case QuoteStatus::DELETED:
			case QuoteStatus::FILLED:
				if (auto newTradedNetPosition = insInfo_.spreadOrder.getTradedPositionExposure(); newTradedNetPosition)
				{
					insInfo_.tradeStart = steady_clock::now();
					insInfo_.positionExposure += newTradedNetPosition;
					if (!insInfo_.breakDownFlag || !insInfo_.positionExposure)
					{
						insInfo_.moneyExposure += insInfo_.spreadOrder.getTradedMoneyExposure();
						updateAverageTradeCost(insInfo_);
					}
					else
					{
						// 击穿模式且敞口非零，这里隐含了价差单不会导致义务单的击穿成交敞口反向
						insInfo_.moneyExposure += insInfo_.averageTradeCost * newTradedNetPosition;
					}
				}
				insInfo_.spreadOrder.clear();
				break;
			default:
				// log
				LOG4CPLUS_ERROR(_logger, "超预期spreadOrder状态: spreadQuoteStatus=" << spreadQuoteStatus);
				//assert(false);
				break;
			}
		}
	}
		break;
	case QuoteMode::STABLE_HEDGE_MODE:
	{
		auto obligationQuoteStatus = insInfo_.obligationOrder.getSyntheticQuoteStatus();
		auto hedgeOrderStatus = insInfo_.hedgeOrder ? insInfo_.hedgeOrder->orderStatus : OrderStatus::READY;
		bool modeChangeFlag = insInfo_.positionExposure == 0
							//|| (abs(insInfo_.positionExposure) > _tolerablePositionExposure)
							|| !isOrderBookStable(insInfo_)
							|| insInfo_.stopLossFlag;
		if (obligationQuoteStatus == QuoteStatus::READY && hedgeOrderStatus == OrderStatus::READY)
		{
			if (modeChangeFlag)
			{
				// 击穿模式只在模式转换时可以置false，因为对稳定对冲模式而言这是一个一次性的状态，一旦进入就要进入大敞口对冲状态直至对冲到零，击穿模式定死成交成本为击穿价格
				insInfo_.breakDownFlag = false;
				insInfo_.stopLossFlag = false;
				insInfo_.limitObligationOrderTradedFlag = false;
				insInfo_.bigNetPositionFlag = false;
				if (insInfo_.positionExposure == 0)
				{
					LOG4CPLUS_DEBUG(_logger, "STABLE_HEDGE_MODE->STABLE_QUOTE_MODE, reason: positionExposure=" << insInfo_.positionExposure);
					insInfo_.quoteMode = QuoteMode::STABLE_QUOTE_MODE;
					break;
				}
				else// if (abs(insInfo_.positionExposure) > _tolerablePositionExposure || !isOrderBookStable(insInfo_) || insInfo_.stopLossFlag)
				{
					LOG4CPLUS_DEBUG(_logger, "STABLE_HEDGE_MODE->QUICK_HEDGE_MODE, reason:"
						//<< (abs(insInfo_.positionExposure) > _tolerablePositionExposure ? "持仓超限" : "")
						<< (!isOrderBookStable(insInfo_) ? "盘口不稳" : "")
						<< (insInfo_.stopLossFlag ? "止损" : ""));
					insInfo_.quoteMode = QuoteMode::QUICK_HEDGE_MODE;
					break;
				}
			}
		}
		// 如果在稳定报价状态进入击穿模式，这里会直接进入大敞口对冲模式，不会报义务单，所以不会重复触发击穿模式
		if ((abs(insInfo_.positionExposure) > _tolerablePositionExposure || insInfo_.breakDownFlag)
			&& !insInfo_.bigNetPositionFlag)
		{
			LOG4CPLUS_DEBUG(_logger, "进入大敞口对冲模式, positionExposure=" << insInfo_.positionExposure
				<< ", _tolerablePositionExposure=" << _tolerablePositionExposure << ", breakDownFlag=" << insInfo_.breakDownFlag);
			insInfo_.bigNetPositionFlag = true;
			insInfo_.stableHedgeShiftStart = steady_clock::now();
		}
		switch (hedgeOrderStatus)
		{
		case OrderStatus::READY:
		{
			if (modeChangeFlag) break;
			if (isInstrumentLimitedNotToQuote(pInstrument)) break;
			if (obligationQuoteStatus != OrderStatus::READY) break;
			int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

			bool samePlaceFlag = false;
			bool shiftFlag = false;
			Order hedgeOrder;
			if (insInfo_.positionExposure > 0)
			{
				hedgeOrder.longShort = SHORT_;
				//hedgeOrder.volumeOriginalTotal = min(insInfo_.positionExposure, pInstrument->lots[_level].load());
				hedgeOrder.volumeOriginalTotal = insInfo_.positionExposure;
				if (insInfo_.positionExposure < _samePlaceHedgeThreshold)
				{
					hedgeOrder.orderPrice = insInfo_.averageTradeCost + _limitHedgeProfitTick * tick;
				}
				else
				{
					hedgeOrder.orderPrice = insInfo_.averageTradeCost;
					samePlaceFlag = true;
				}
				if (insInfo_.bigNetPositionFlag)
				{
					auto shiftTicks = duration_cast<seconds>(chrono::steady_clock::now() - insInfo_.stableHedgeShiftStart).count() / _stableHedgeShiftingTime;
					if (shiftTicks)
					{
						//LOG4CPLUS_DEBUG(_logger, "shiftTicks=" << shiftTicks);
						hedgeOrder.orderPrice -= shiftTicks * tick;
						shiftFlag = true;
					}
				}
			}
			else //if (insInfo_.positionExposure < 0)
			{
				hedgeOrder.longShort = LONG_;
				//hedgeOrder.volumeOriginalTotal = min(-insInfo_.positionExposure, pInstrument->lots[_level].load());
				hedgeOrder.volumeOriginalTotal = -insInfo_.positionExposure;
				if (-insInfo_.positionExposure < _samePlaceHedgeThreshold)
				{
					hedgeOrder.orderPrice = insInfo_.averageTradeCost - _limitHedgeProfitTick * tick;
				}
				else
				{
					hedgeOrder.orderPrice = insInfo_.averageTradeCost;
					samePlaceFlag = true;
				}
				if (insInfo_.bigNetPositionFlag)
				{
					auto shiftTicks = duration_cast<seconds>(chrono::steady_clock::now() - insInfo_.stableHedgeShiftStart).count() / _stableHedgeShiftingTime;
					if (shiftTicks)
					{
						//LOG4CPLUS_DEBUG(_logger, "shiftTicks=" << shiftTicks);
						hedgeOrder.orderPrice += shiftTicks * tick;
						shiftFlag = true;
					}
				}
			}
			if (isHedgeLimitNeedStopLoss(insInfo_, hedgeOrder))
			{
				LOG4CPLUS_DEBUG(_logger, "触发止损, reason: 价差");
				insInfo_.stopLossFlag = true;
				break;
			}
			hedgeOrder.instrumentId = pInstrument->instrumentId;
			hedgeOrder.openClose = getOpenClose(pInstrument, hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
			hedgeOrder.orderType = LIMIT;
			hedgeOrder.matchCondition = GFD;
			hedgeOrder.exchangeId = pInstrument->exchangeId;
			hedgeOrder.basePrice = hedgeOrder.orderPrice;
			if (shiftFlag)
			{
				strcpy(hedgeOrder.comments, "lmtHedgeShift");
			}
			else if (samePlaceFlag)
			{
				strcpy(hedgeOrder.comments, "lmtHedgeNormal");
			}
			else
			{
				strcpy(hedgeOrder.comments, "lmtHedgeProfit");
			}
			
			insInfo_.hedgeOrder = sendOrderWithoutInternalOrderId(hedgeOrder, _level, false);
			if (insInfo_.hedgeOrder)
			{
				insInfo_.limitObligationOrderTradedFlag = false;
			}
			LOG4CPLUS_DEBUG(_logger, "STABLE_HEDGE_MODE hedgeOrder: moneyExposure=" << insInfo_.moneyExposure
				<< ", positionExposure=" << insInfo_.positionExposure << ", orderPrice=" << hedgeOrder.orderPrice
				<< ", tick=" << tick << ", limitHedgeProfitTick=" << _limitHedgeProfitTick);
		}
			break;
		case OrderStatus::PENDING_ADD:
			break;
		case OrderStatus::EXCHANGE_ORDER:
		case OrderStatus::PARTIAL_FILLED:
			// 对冲单价格坏于止损限度，止损
			if (isHedgeLimitNeedStopLoss(insInfo_, *insInfo_.hedgeOrder))
			{
				LOG4CPLUS_DEBUG(_logger, "触发止损, reason: 价差");
				insInfo_.stopLossFlag = true;
				deleteOrder(*insInfo_.hedgeOrder);
			}
			else if (modeChangeFlag
				|| isInstrumentLimitedNotToQuote(pInstrument))
			{
				deleteOrder(*insInfo_.hedgeOrder);
			}
			else if (insInfo_.limitObligationOrderTradedFlag || insInfo_.bigNetPositionFlag)
			{
				int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
				Order hedgeOrder;
				if (insInfo_.positionExposure > 0)
				{
					hedgeOrder.longShort = SHORT_;
					//hedgeOrder.volumeOriginalTotal = min(insInfo_.positionExposure, pInstrument->lots[_level].load());
					hedgeOrder.volumeOriginalTotal = insInfo_.positionExposure;
					if (insInfo_.positionExposure < _samePlaceHedgeThreshold)
					{
						hedgeOrder.orderPrice = insInfo_.averageTradeCost + _limitHedgeProfitTick * tick;
					}
					else
					{
						hedgeOrder.orderPrice = insInfo_.averageTradeCost;
					}
					if (insInfo_.bigNetPositionFlag)
					{
						auto shiftTicks = duration_cast<seconds>(chrono::steady_clock::now() - insInfo_.stableHedgeShiftStart).count() / _stableHedgeShiftingTime;
						if (shiftTicks)
						{
							//LOG4CPLUS_DEBUG(_logger, "shiftTicks=" << shiftTicks);
							hedgeOrder.orderPrice -= shiftTicks * tick;
						}
					}
				}
				else //if (insInfo_.positionExposure < 0)
				{
					hedgeOrder.longShort = LONG_;
					//hedgeOrder.volumeOriginalTotal = min(-insInfo_.positionExposure, pInstrument->lots[_level].load());
					hedgeOrder.volumeOriginalTotal = -insInfo_.positionExposure;
					if (-insInfo_.positionExposure < _samePlaceHedgeThreshold)
					{
						hedgeOrder.orderPrice = insInfo_.averageTradeCost - _limitHedgeProfitTick * tick;
					}
					else
					{
						hedgeOrder.orderPrice = insInfo_.averageTradeCost;
					}
					if (insInfo_.bigNetPositionFlag)
					{
						auto shiftTicks = duration_cast<seconds>(chrono::steady_clock::now() - insInfo_.stableHedgeShiftStart).count() / _stableHedgeShiftingTime;
						if (shiftTicks)
						{
							//LOG4CPLUS_DEBUG(_logger, "shiftTicks=" << shiftTicks);
							hedgeOrder.orderPrice += shiftTicks * tick;
						}
					}
				}
				if (hedgeOrder.longShort != insInfo_.hedgeOrder->longShort
					|| hedgeOrder.volumeOriginalTotal != insInfo_.hedgeOrder->volumeOriginalTotal
					|| hedgeOrder.orderPrice != insInfo_.hedgeOrder->orderPrice)
				{
					deleteOrder(*insInfo_.hedgeOrder);
				}
				else
				{
					insInfo_.limitObligationOrderTradedFlag = false;
				}
			}
			break;
		case OrderStatus::PENDING_DELETE:
			break;
		case OrderStatus::INSERT_FAILED:
		case OrderStatus::DELETED:
		case OrderStatus::FILLED:
			if (auto hedgeOrder = insInfo_.hedgeOrder; hedgeOrder->volumeTraded)
			{
				switch (hedgeOrder->longShort)
				{
				case LONG_:
					insInfo_.positionExposure += hedgeOrder->volumeTraded;
					break;
				case SHORT_:
					insInfo_.positionExposure -= hedgeOrder->volumeTraded;
					break;
				default:
					break;
				}
				if (!insInfo_.breakDownFlag || !insInfo_.positionExposure)
				{
					switch (hedgeOrder->longShort)
					{
					case LONG_:
						insInfo_.moneyExposure += hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
						break;
					case SHORT_:
						insInfo_.moneyExposure -= hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
						break;
					default:
						break;
					}
					updateAverageTradeCost(insInfo_);
				}
				else
				{
					// 击穿模式且敞口非零
					// 当义务单非对冲方向击穿时，击穿成交量必大于等于对冲单可能的成交量，此时击穿结论仍成立，成本为击穿价格，总量为击穿量减此处成交量
					// 当义务单对冲方向击穿时，对冲单成交与击穿成交同向，且击穿价格必不好于对冲价格，此时击穿结论仍成立，成本为击穿价格，总量为击穿量加此处成交量
					switch (hedgeOrder->longShort)
					{
					case LONG_:
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
						break;
					case SHORT_:
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
						break;
					default:
						break;
					}
				}
			}
			insInfo_.hedgeOrder = nullptr;
			break;
		default:
			// log
			LOG4CPLUS_ERROR(_logger, "超预期hedgeOrder状态: hedgeOrderStatus=" << hedgeOrderStatus);
			//assert(false);
			break;
		}
		switch (obligationQuoteStatus)
		{
		case QuoteStatus::READY:
		{
			if (insInfo_.bigNetPositionFlag) break;
			if (modeChangeFlag) break;
			if (!insInfo_.hedgeOrder) break;
			if (insInfo_.limitObligationOrderTradedFlag) break;
			if (isInstrumentLimitedNotToQuote(pInstrument)) break;
			
			VolumeType askVolume = 0, bidVolume = 0;
			switch (insInfo_.hedgeOrder->longShort)
			{
			case LONG_:
				bidVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal);
				askVolume = pInstrument->lots[_level];
				break;
			case SHORT_:
				bidVolume = pInstrument->lots[_level];
				askVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal);
				break;
			default:
				break;
			}
			bool ret = sendUnbalanceQuote(insInfo_.obligationOrder, pInstrument, getObligationSuggestedPricesWithLimitHedge(insInfo_), askVolume, bidVolume, "MM");
			if (_aggressiveBOSFlag && ret)
			{
				LOG4CPLUS_DEBUG(_logger, "SendQuote: conservativeBaseBid=" << insInfo_.conservativeBaseBid.value_or(0)
					<< ", bidBaseOffset=" << insInfo_.bidBaseOffset.value_or(0)
					<< ", baseBid=" << (insInfo_.baseMarketData.bids[0] ? insInfo_.baseMarketData.bids[0]->price : 0)
					<< ", conservativeBaseAsk=" << insInfo_.conservativeBaseAsk.value_or(0)
					<< ", askBaseOffset=" << insInfo_.askBaseOffset.value_or(0)
					<< ", baseAsk=" << (insInfo_.baseMarketData.asks[0] ? insInfo_.baseMarketData.asks[0]->price : 0));
			}
		}
			break;
		case QuoteStatus::PENDING_ADD:
			break;
		case QuoteStatus::EXCHANGE_ORDER:
		case QuoteStatus::PARTIAL_FILLED:
		{
			if (modeChangeFlag
				|| insInfo_.obligationOrder.isTraded()
				|| !insInfo_.hedgeOrder
				|| isInstrumentLimitedNotToQuote(pInstrument))
			{
				deleteQuote(insInfo_.obligationOrder);
			}
			else if (insInfo_.hedgeOrder->volumeTraded)
			{
				switch (insInfo_.hedgeOrder->longShort)
				{
				case LONG_:
					if (auto newBidVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal); 
						newBidVolume != insInfo_.obligationOrder.getBidOriginalVolume())
					{
						deleteQuote(insInfo_.obligationOrder);
					}
					break;
				case SHORT_:
					if (auto newAskVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal);
						newAskVolume != insInfo_.obligationOrder.getAskOriginalVolume())
					{
						deleteQuote(insInfo_.obligationOrder);
					}
					break;
				default:
					break;
				}
			}
			else
			{
				VolumeType askVolume = 0, bidVolume = 0;
				switch (insInfo_.hedgeOrder->longShort)
				{
				case LONG_:
					bidVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal);
					askVolume = pInstrument->lots[_level];
					break;
				case SHORT_:
					bidVolume = pInstrument->lots[_level];
					askVolume = max(0, pInstrument->lots[_level] - insInfo_.hedgeOrder->volumeTotal);
					break;
				default:
					break;
				}
				if ((!insInfo_.obligationOrder.bidOrder && bidVolume)
					|| (!insInfo_.obligationOrder.askOrder && askVolume))
				{
					deleteQuote(insInfo_.obligationOrder);
				}
			}
		}
			break;
		case QuoteStatus::PENDING_DELETE:
			break;
		case QuoteStatus::DELETED:
		case QuoteStatus::FILLED:
			if (auto newTradedNetPosition = insInfo_.obligationOrder.getTradedPositionExposure(); newTradedNetPosition)
			{
				// 这里隐含了对冲单不会改变原有净持仓敞口的方向，所以新的义务单成交与当前净持仓敞口方向的比较就是和最初净持仓敞口方向的比较
				if (insInfo_.positionExposure * (insInfo_.positionExposure + newTradedNetPosition) < 0)
				{
					// 当净持仓敞口变方向时，重置成交时间，重置平均成交成本为此次成交成本
					insInfo_.tradeStart = steady_clock::now();
					insInfo_.positionExposure += newTradedNetPosition;
					if (newTradedNetPosition > 0)
					{
						insInfo_.moneyExposure = insInfo_.positionExposure * (*insInfo_.obligationOrder.getBidPrice());
					}
					else
					{
						insInfo_.moneyExposure = insInfo_.positionExposure * (*insInfo_.obligationOrder.getAskPrice());
					}
				}
				else
				{
					insInfo_.positionExposure += newTradedNetPosition;
					insInfo_.moneyExposure += insInfo_.obligationOrder.getTradedMoneyExposure();
				}
				// 这里的逻辑是优先看义务单大边的击穿情况，在稳定对冲模式义务单不可能两腿平衡
				if (insInfo_.obligationOrder.getAskOriginalVolume() > insInfo_.obligationOrder.getBidOriginalVolume())
				{
					if (insInfo_.obligationOrder.getAskResidueVolume() == 0 && insInfo_.obligationOrder.getAskOriginalVolume() != 0)
					{
						LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getAskResidueVolume=" << insInfo_.obligationOrder.getAskResidueVolume()
							<< ", getAskOriginalVolume=" << insInfo_.obligationOrder.getAskOriginalVolume());
						insInfo_.breakDownFlag = true;
						insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getAskPrice());
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
					}
					else if (insInfo_.obligationOrder.getBidResidueVolume() == 0 && insInfo_.obligationOrder.getBidOriginalVolume() != 0)
					{
						LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getBidResidueVolume=" << insInfo_.obligationOrder.getBidResidueVolume()
							<< ", getBidOriginalVolume=" << insInfo_.obligationOrder.getBidOriginalVolume());
						insInfo_.breakDownFlag = true;
						insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getBidPrice());
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
					}
					else
					{
						updateAverageTradeCost(insInfo_);
					}
				}
				else
				{
					if (insInfo_.obligationOrder.getBidResidueVolume() == 0 && insInfo_.obligationOrder.getBidOriginalVolume() != 0)
					{
						LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getBidResidueVolume=" << insInfo_.obligationOrder.getBidResidueVolume()
							<< ", getBidOriginalVolume=" << insInfo_.obligationOrder.getBidOriginalVolume());
						insInfo_.breakDownFlag = true;
						insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getBidPrice());
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
					}
					else if (insInfo_.obligationOrder.getAskResidueVolume() == 0 && insInfo_.obligationOrder.getAskOriginalVolume() != 0)
					{
						LOG4CPLUS_DEBUG(_logger, "触发击穿模式: getAskResidueVolume=" << insInfo_.obligationOrder.getAskResidueVolume()
							<< ", getAskOriginalVolume=" << insInfo_.obligationOrder.getAskOriginalVolume());
						insInfo_.breakDownFlag = true;
						insInfo_.averageTradeCost = *(insInfo_.obligationOrder.getAskPrice());
						insInfo_.moneyExposure = insInfo_.positionExposure * insInfo_.averageTradeCost;
					}
					else
					{
						updateAverageTradeCost(insInfo_);
					}
				}
				insInfo_.limitObligationOrderTradedFlag = true;
			}
			insInfo_.obligationOrder.clear();
			break;
		default:
			// log
			LOG4CPLUS_ERROR(_logger, "超预期obligationOrder状态: obligationQuoteStatus=" << obligationQuoteStatus);
			//assert(false);
			break;
		}
	}
		break;
	case QuoteMode::QUICK_HEDGE_MODE:
	{
		auto hedgeOrderStatus = insInfo_.hedgeOrder ? insInfo_.hedgeOrder->orderStatus : OrderStatus::READY;
		bool modeChangeFlag = insInfo_.positionExposure == 0;
		if (hedgeOrderStatus == OrderStatus::READY)
		{
			if (modeChangeFlag)
			{
				LOG4CPLUS_DEBUG(_logger, "QUICK_HEDGE_MODE->STABLE_QUOTE_MODE, reason: positionExposure=" << insInfo_.positionExposure);
				insInfo_.hedgeRetries = 0;
				insInfo_.quoteMode = QuoteMode::STABLE_QUOTE_MODE;
				break;
			}
		}
		doQuickHedge(insInfo_);
	}
		break;
	default:
		break;
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::doQuickHedge(InstrumentQuoteInfo& insInfo_)
{
	auto pInstrument = insInfo_.pInstrument;
	auto hedgeOrderStatus = insInfo_.hedgeOrder ? insInfo_.hedgeOrder->orderStatus : OrderStatus::READY;
	switch (hedgeOrderStatus)
	{
	case READY:
	{
		//if (modeChangeFlag) break;
		if (isInstrumentLimitedNotToQuote(pInstrument)) break;
		int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

		Order hedgeOrder;
		if (insInfo_.positionExposure > 0)
		{
			hedgeOrder.longShort = SHORT_;
			hedgeOrder.volumeOriginalTotal = insInfo_.positionExposure;
			PriceType hedgePrice = max<PriceType>(min<PriceType>(insInfo_.averageTradeCost - insInfo_.hedgeRetries * tick, insInfo_.marketData.bids[0]->price), insInfo_.marketData.asks[0].value_or(PriceVolume{ insInfo_.averageTradeCost, 0 }).price - _hedgeProtectionTicks * tick);
			hedgePrice = max<PriceType>(hedgePrice, insInfo_.averageTradeCost - insInfo_.hedgeRetries * tick - _stopLossTick * tick);
			hedgeOrder.orderPrice = hedgePrice;
		}
		else //if (insInfo_.positionExposure < 0)
		{
			hedgeOrder.longShort = LONG_;
			hedgeOrder.volumeOriginalTotal = -insInfo_.positionExposure;
			PriceType hedgePrice = min<PriceType>(max<PriceType>(insInfo_.averageTradeCost + insInfo_.hedgeRetries * tick, insInfo_.marketData.asks[0]->price), insInfo_.marketData.asks[0].value_or(PriceVolume{ insInfo_.averageTradeCost, 0 }).price + _hedgeProtectionTicks * tick);
			hedgePrice = min<PriceType>(hedgePrice, insInfo_.averageTradeCost + insInfo_.hedgeRetries * tick + _stopLossTick * tick);
			hedgeOrder.orderPrice = hedgePrice;
		}
		hedgeOrder.instrumentId = pInstrument->instrumentId;
		hedgeOrder.openClose = getOpenClose(pInstrument, hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
		hedgeOrder.orderType = LIMIT;
		hedgeOrder.matchCondition = FAK;
		hedgeOrder.exchangeId = pInstrument->exchangeId;
		hedgeOrder.basePrice = hedgeOrder.orderPrice;
		strcpy(hedgeOrder.comments, "fakHedge");

		insInfo_.hedgeOrder = sendOrderWithoutInternalOrderId(hedgeOrder, _level, false);

		LOG4CPLUS_DEBUG(_logger, "QUICK_HEDGE_MODE hedgeOrder: moneyExposure=" << insInfo_.moneyExposure
			<< ", positionExposure=" << insInfo_.positionExposure);
	}
	break;
	case OrderStatus::PENDING_ADD:
		break;
	case OrderStatus::EXCHANGE_ORDER:
		break;
	case OrderStatus::PARTIAL_FILLED:
		break;
	case OrderStatus::DELETED:
	case OrderStatus::INSERT_FAILED:
		++insInfo_.hedgeRetries;
		[[fallthrough]];
	case OrderStatus::FILLED:
		if (auto hedgeOrder = insInfo_.hedgeOrder; hedgeOrder->volumeTraded)
		{
			switch (hedgeOrder->longShort)
			{
			case LONG_:
				insInfo_.positionExposure += hedgeOrder->volumeTraded;
				insInfo_.moneyExposure += hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
				//insInfo_.bias = BiasCondition::UP;
				break;
			case SHORT_:
				insInfo_.positionExposure -= hedgeOrder->volumeTraded;
				insInfo_.moneyExposure -= hedgeOrder->orderPrice * hedgeOrder->volumeTraded;
				//insInfo_.bias = BiasCondition::DOWN;
				break;
			default:
				break;
			}
			updateAverageTradeCost(insInfo_);
		}
		insInfo_.hedgeOrder = nullptr;
		break;
	default:
		// log
		LOG4CPLUS_ERROR(_logger, "超预期hedgeOrder状态: hedgeOrderStatus=" << hedgeOrderStatus);
		//assert(false);
		break;
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::processOrders()
{
	Order order;
	while (_orderFeedQueue.try_dequeue(order))
	{
		_orderFeedsByInternalOrderId[order.internalOrderId] = order;

		if (order.orderStatus == OrderStatus::FILLED && order.matchCondition == GFD)
		{
			for (auto& insInfoPair : _instrumentBook)
			{
				if (auto& insInfo = insInfoPair.second; 
					insInfo.pInstrument->instrumentId == order.instrumentId)
				{
					auto& marketData = insInfo.marketData;
					
					bool priceUpdated = false;
					auto beforeMarketData = marketData;
					
					switch (order.longShort)
					{
					case LONG_:
						while (marketData.bids[0] && marketData.bids[0]->price >= order.orderPrice)
						{
							marketData.bids[0] = marketData.bids[1];
							marketData.bids[1] = marketData.bids[2];
							marketData.bids[2] = marketData.bids[3];
							marketData.bids[3] = marketData.bids[4];
							marketData.bids[4].reset();
							priceUpdated = true;
						}
						break;
					case SHORT_:
						while (marketData.asks[0] && marketData.asks[0]->price <= order.orderPrice)
						{
							marketData.asks[0] = marketData.asks[1];
							marketData.asks[1] = marketData.asks[2];
							marketData.asks[2] = marketData.asks[3];
							marketData.asks[3] = marketData.asks[4];
							marketData.asks[4].reset();
							priceUpdated = true;
						}
						break;
					default:
						break;
					}
					if (priceUpdated)
					{
						LOG4CPLUS_DEBUG(_logger, "MarketData before order exclude[" << ::toString(beforeMarketData) << "]");
						LOG4CPLUS_DEBUG(_logger, "MarketData after order exclude[" << ::toString(marketData) << "]");
					}
				}
			}
		}
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::onMessage(MarketData const& marketData_)
{
	if (!_marketDataQueue.try_enqueue(marketData_))
	{
		LOG4CPLUS_WARN(_logger, "Queue Full: Market Data Discarded[" << ::toString(marketData_) << "]");
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::processMarketData(MarketData const& marketData_)
{
	for (auto& insInfoPair : _instrumentBook)
	{
		bool updateFlag = false;
		auto& insInfo = insInfoPair.second;
		if (insInfo.pInstrument->instrumentId == marketData_.instrumentId)
		{
			insInfo.marketData = marketData_;
			vector<Order*> bidOrders, askOrders;
			if (insInfo.obligationOrder.bidOrder) bidOrders.push_back(insInfo.obligationOrder.bidOrder);
			if (insInfo.spreadOrder.bidOrder) bidOrders.push_back(insInfo.spreadOrder.bidOrder);
			if (insInfo.obligationOrder.askOrder) askOrders.push_back(insInfo.obligationOrder.askOrder);
			if (insInfo.spreadOrder.askOrder) askOrders.push_back(insInfo.spreadOrder.askOrder);
			if (auto pHedgeOrder = insInfo.hedgeOrder; pHedgeOrder)
			{
				switch (pHedgeOrder->longShort)
				{
				case LongShort::LONG_:
					bidOrders.push_back(pHedgeOrder);
					break;
				case LongShort::SHORT_:
					askOrders.push_back(pHedgeOrder);
					break;
				default:
					break;
				}
			}
			if (bidOrders.size())
			{
				auto bidMarketDataSize = insInfo.marketData.bids.size();
				for (auto pBidOrder : bidOrders)
				{
					if (auto bidStatus = pBidOrder->orderStatus;
						bidStatus == OrderStatus::EXCHANGE_ORDER || bidStatus == OrderStatus::PENDING_DELETE)
					{
						for(auto& bid : insInfo.marketData.bids)
						{
							if (bid) bid->volume -= pBidOrder->orderPrice == bid->price ? pBidOrder->volumeTotal : 0;
						}
					}
				}
				for (size_t i = 0; i < bidMarketDataSize; ++i)
				{
					if (insInfo.marketData.bids[i] && insInfo.marketData.bids[i]->volume <= 0)
					{
						for (size_t j = i; j < bidMarketDataSize - 1; ++j)
						{
							insInfo.marketData.bids[j] = insInfo.marketData.bids[j + 1];
						}
						insInfo.marketData.bids[bidMarketDataSize - 1] = nullopt;
					}
				}
			}
			if (askOrders.size())
			{
				auto askMarketDataSize = insInfo.marketData.asks.size();
				if (auto pAskOrder = insInfo.obligationOrder.askOrder; pAskOrder)
				{
					if (auto askStatus = pAskOrder->orderStatus;
						askStatus == OrderStatus::EXCHANGE_ORDER || askStatus == OrderStatus::PENDING_DELETE)
					{
						for (auto& ask : insInfo.marketData.asks)
						{
							if (ask) ask->volume -= pAskOrder->orderPrice == ask->price ? pAskOrder->volumeTotal : 0;
						}
					}
				}
				for (size_t i = 0; i < askMarketDataSize; ++i)
				{
					if (insInfo.marketData.asks[i] && insInfo.marketData.asks[i]->volume <= 0)
					{
						for (size_t j = i; j < askMarketDataSize - 1; ++j)
						{
							insInfo.marketData.asks[j] = insInfo.marketData.asks[j + 1];
						}
						insInfo.marketData.asks[askMarketDataSize - 1] = nullopt;
					}
				}
			}

			updateFlag = true;
		}
		if (insInfo.pBaseInstrument && insInfo.pBaseInstrument->instrumentId == marketData_.instrumentId)
		{
			insInfo.baseMarketData = marketData_;

			updateFlag = true;
		}
		if (updateFlag && insInfo.pBaseInstrument)
		{
			updateBaseOffset(insInfo);
			updateConservativePrices(insInfo);
		}
	}
}

bool FlexibleHedgeFutureMarketMakingStrategy::isInstrumentLimitedNotToQuote(Instrument* pInstrument, int level_)
{
	return pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
		|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]
		|| pInstrument->bidSideTradingFlag[_level] == 0
		|| pInstrument->askSideTradingFlag[_level] == 0
		|| pInstrument->retries[_level] >= pInstrument->maxRetries[_level];
}

bool FlexibleHedgeFutureMarketMakingStrategy::isOrderBookStable(InstrumentQuoteInfo const& orderPair_)
{
	//auto& marketData = orderPair_.marketData;
	//int askOrderBookDepth = 0, bidOrderBookDepth = 0;
	//for (int i = 0; i < 5; ++i)
	//{
	//	if (marketData.asks[i])
	//	{
	//		askOrderBookDepth += marketData.asks[i]->volume;
	//	}
	//	if (marketData.bids[i])
	//	{
	//		bidOrderBookDepth += marketData.bids[i]->volume;
	//	}
	//}

	//bool ret = askOrderBookDepth >= _orderBookStableDepth
	//	&& bidOrderBookDepth >= _orderBookStableDepth
	//	&& (double)askOrderBookDepth / bidOrderBookDepth < _orderBookStableCommittee
	//	&& (double)bidOrderBookDepth / askOrderBookDepth < _orderBookStableCommittee;
	//if (!ret)
	//{
	//	//LOG4CPLUS_DEBUG(_logger, "盘口不稳, reason: askOrderBookDepth=" << askOrderBookDepth << ", bidOrderBookDepth=" << bidOrderBookDepth);
	//}
	return true;
}

OptionalPricePair FlexibleHedgeFutureMarketMakingStrategy::getObligationSuggestedPrices(InstrumentQuoteInfo const& orderPair_)
{
	if (!_doubleLevelQuoteFlag)
	{
		// 不报双层单时义务单不受最小价差限制
		return doGetSuggestedPrices(orderPair_, _obligationJoinVolume, _obligationMinQuoteTick);
	}
	else
	{
		// 报双层单时义务单按最大价差报
		return doGetSuggestedPrices(orderPair_, _obligationJoinVolume, max(_obligationMinQuoteTick, _maxQuoteTick));
	}
}

OptionalPricePair FlexibleHedgeFutureMarketMakingStrategy::getObligationSuggestedPricesWithLimitHedge(InstrumentQuoteInfo const& insInfo_)
{
	OptionalPricePair ret;
	auto hedgeOrder = insInfo_.hedgeOrder;
	if (!hedgeOrder) return ret;

	auto pInstrument = insInfo_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

	switch (hedgeOrder->longShort)
	{
	case SHORT_:
	{
		if (abs(insInfo_.positionExposure) <= pInstrument->lots[_level] / 2 && _maxQuoteTick > 1)
		{
			ret.askPrice = hedgeOrder->orderPrice + tick;
		}
		else
		{
			ret.askPrice = hedgeOrder->orderPrice;
		}
		ret.bidPrice = *ret.askPrice - _maxQuoteTick * tick;
	}
		break;
	case LONG_:
	{
		if (abs(insInfo_.positionExposure) <= pInstrument->lots[_level] / 2 && _maxQuoteTick > 1)
		{
			ret.bidPrice = hedgeOrder->orderPrice - tick;
		}
		else
		{
			ret.bidPrice = hedgeOrder->orderPrice;
		}
		ret.askPrice = *ret.bidPrice + _maxQuoteTick * tick;
	}
		break;
	default:
		break;
	}
	return ret;
}

OptionalPricePair FlexibleHedgeFutureMarketMakingStrategy::getSpreadSuggestedPrices(InstrumentQuoteInfo const& orderPair_)
{
	return doGetSuggestedPrices(orderPair_, _spreadJoinVolume, _spreadMinQuoteTick);
}

OptionalPricePair FlexibleHedgeFutureMarketMakingStrategy::doGetSuggestedPrices(InstrumentQuoteInfo const& insInfo_, int minJoinVolume_, int minSpreadTick_)
{
	OptionalPricePair ret;

	auto pInstrument = insInfo_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

	auto bidPrice = getSuggestedBid(insInfo_, minJoinVolume_);
	auto askPrice = getSuggestedAsk(insInfo_, minJoinVolume_);

	if (_noCrossFlag)
	{
		if (auto& ask = insInfo_.marketData.asks[0];
			bidPrice && ask && ask->volume > 0)
		{
			bidPrice = min<PriceType>(*bidPrice, ask->price - tick);
		}
		if (auto& bid = insInfo_.marketData.bids[0];
			askPrice && bid && bid->volume > 0)
		{
			askPrice = max<PriceType>(*askPrice, bid->price + tick);
		}
	}

	if (!bidPrice
		|| *bidPrice > pInstrument->upperLimit - _limitProtectTicks * tick
		|| *bidPrice < pInstrument->lowerLimit + _limitProtectTicks * tick
		|| !askPrice
		|| *askPrice > pInstrument->upperLimit - _limitProtectTicks * tick
		|| *askPrice < pInstrument->lowerLimit + _limitProtectTicks * tick
		|| (_maxQuoteTick && *askPrice - *bidPrice > _maxQuoteTick*tick))
	{
		return ret;
	}

	if (int joinTicks = (*askPrice - *bidPrice) / tick; joinTicks < minSpreadTick_)
	{
		int largeSideOffset = (minSpreadTick_ - joinTicks) / 2;
		int smallSideOffset = minSpreadTick_ - joinTicks - largeSideOffset;
		auto const& marketData = insInfo_.marketData;

		VolumeType askSidePriorVolume = 0;
		for (auto& ask : marketData.asks)
		{
			if (ask->price <= *askPrice)
			{
				askSidePriorVolume += ask->volume;
			}
			else
			{
				break;
			}
		}
		VolumeType bidSidePriorVolume = 0;
		for (auto& bid : marketData.bids)
		{
			if (bid->price >= *bidPrice)
			{
				bidSidePriorVolume += bid->volume;
			}
			else
			{
				break;
			}
		}

		if (askSidePriorVolume >= bidSidePriorVolume)
		{
			*askPrice += largeSideOffset * tick;
			*bidPrice -= smallSideOffset * tick;
		}
		else
		{
			*askPrice += smallSideOffset * tick;
			*bidPrice -= largeSideOffset * tick;
		}
	}

	/*if (_afterStopLossBiasTick)
	{
		if (insInfo_.bias == BiasCondition::UP)
		{
			*askPrice += _afterStopLossBiasTick * tick;
			*bidPrice += _afterStopLossBiasTick * tick;
			if (_biasNoCrossFlag && insInfo_.marketData.asks[0])
			{
				auto newBidPrice = min(*bidPrice, insInfo_.marketData.asks[0]->price - tick);
				*askPrice += newBidPrice - *bidPrice;
				bidPrice = newBidPrice;
			}
		}
		else if (insInfo_.bias == BiasCondition::DOWN)
		{
			*askPrice -= _afterStopLossBiasTick * tick;
			*bidPrice -= _afterStopLossBiasTick * tick;
			if (_biasNoCrossFlag && insInfo_.marketData.bids[0])
			{
				auto newAskPrice = max(*askPrice, insInfo_.marketData.bids[0]->price + tick);
				*bidPrice += newAskPrice - *askPrice;
				askPrice = newAskPrice;
			}
		}
	}
*/
	ret.bidPrice = bidPrice;
	ret.askPrice = askPrice;
	return ret;
}

OptionalPrice FlexibleHedgeFutureMarketMakingStrategy::getSuggestedBid(InstrumentQuoteInfo const& orderPair_, int minJoinVolume_)
{
	auto pInstrument = orderPair_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
	auto const& marketData = orderPair_.marketData;
	auto const& baseMarketData = orderPair_.baseMarketData;

	if (!orderPair_.pBaseInstrument)
	{
		if (!marketData.bids[0]) return nullopt;

		VolumeType totalVolume = 0;
		for (size_t i = 0; i < marketData.bids.size(); ++i)
		{
			totalVolume += marketData.bids[i]->volume;
			if (totalVolume >= minJoinVolume_)
				return marketData.bids[i]->price - _backupTicks * tick;
			if (i + 1 < marketData.bids.size() && !marketData.bids[i + 1])
				return marketData.bids[i]->price - max(_backupTicks, 1) * tick;
		}
		return marketData.bids[marketData.bids.size() - 1]->price - max(_backupTicks, 1) * tick;
	}
	else if (!_aggressiveBOSFlag)
	{
		if (!marketData.bids[0] || !baseMarketData.bids[0] || !orderPair_.bidBaseOffset) return nullopt;
		int bidBaseOffset = round(*orderPair_.bidBaseOffset / tick) * tick;

		VolumeType totalVolume = 0;
		for (size_t i = 0; i < marketData.bids.size(); ++i)
		{
			totalVolume += marketData.bids[i]->volume;
			if (totalVolume >= minJoinVolume_)
			{
				return min<PriceType>(marketData.bids[i]->price - _backupTicks * tick, round(baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[i]->price - marketData.bids[0]->price));
			}
			if (i + 1 < marketData.bids.size() && !marketData.bids[i + 1])
			{
				return min<PriceType>(marketData.bids[i]->price - max(_backupTicks, 1) * tick, round(baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[i]->price - marketData.bids[0]->price));
			}
		}
		return min<PriceType>(marketData.bids[marketData.bids.size() - 1]->price - max(_backupTicks, 1) * tick, round(baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[marketData.bids.size() - 1]->price - marketData.bids[0]->price));
	}
	else
	{
		if (!orderPair_.conservativeBaseBid || !orderPair_.bidBaseOffset) return nullopt;

		return round((*orderPair_.conservativeBaseBid + *orderPair_.bidBaseOffset) / tick)*tick - _backupTicks * tick;
	}

	return nullopt;
}

OptionalPrice FlexibleHedgeFutureMarketMakingStrategy::getSuggestedAsk(InstrumentQuoteInfo const& orderPair_, int minJoinVolume_)
{
	auto pInstrument = orderPair_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
	auto const& marketData = orderPair_.marketData;
	auto const& baseMarketData = orderPair_.baseMarketData;

	if (!orderPair_.pBaseInstrument)
	{
		if (!marketData.asks[0]) return nullopt;

		VolumeType totalVolume = 0;
		for (size_t i = 0; i < marketData.asks.size(); ++i)
		{
			totalVolume += marketData.asks[i]->volume;
			if (totalVolume >= minJoinVolume_)
				return marketData.asks[i]->price + _backupTicks * tick;
			if (i + 1 < marketData.asks.size() && !marketData.asks[i + 1])
				return marketData.asks[i]->price + max(_backupTicks, 1) * tick;
		}
		return marketData.asks[marketData.asks.size() - 1]->price + max(_backupTicks, 1) * tick;
	}
	else if (!_aggressiveBOSFlag)
	{
		if (!marketData.asks[0] || !baseMarketData.asks[0] || !orderPair_.askBaseOffset) return nullopt;
		int askBaseOffset = round(*orderPair_.askBaseOffset / tick) * tick;

		VolumeType totalVolume = 0;
		for (size_t i = 0; i < marketData.asks.size(); ++i)
		{
			totalVolume += marketData.asks[i]->volume;
			if (totalVolume >= minJoinVolume_)
			{
				return max<PriceType>(marketData.asks[i]->price + _backupTicks * tick, round(baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[i]->price - marketData.asks[0]->price));
			}
			if (i + 1 < marketData.asks.size() && !marketData.asks[i + 1])
			{
				return max<PriceType>(marketData.asks[i]->price + max(_backupTicks, 1) * tick, round(baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[i]->price - marketData.asks[0]->price));
			}
		}
		return max<PriceType>(marketData.asks[marketData.asks.size() - 1]->price + max(_backupTicks, 1) * tick, round(baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[marketData.asks.size() - 1]->price - marketData.asks[0]->price));
	}
	else
	{
		if (!orderPair_.conservativeBaseAsk || !orderPair_.askBaseOffset) return nullopt;

		return round((*orderPair_.conservativeBaseAsk + *orderPair_.askBaseOffset) / tick)*tick + _backupTicks * tick;
	}

	return nullopt;
}

bool FlexibleHedgeFutureMarketMakingStrategy::isObligationNeedChange(InstrumentQuoteInfo const& orderPair_)
{
	auto oldSuggestedPrice = orderPair_.obligationOrder.getQuotePrices();
	if (!oldSuggestedPrice.bidPrice || !oldSuggestedPrice.askPrice) return true;

	if (!_doubleLevelQuoteFlag)
	{
		auto newSuggestedPrice = getObligationSuggestedPrices(orderPair_);
		if (!newSuggestedPrice.bidPrice || !newSuggestedPrice.askPrice) return true;
		
		Instrument* pInstrument = orderPair_.pInstrument;
		int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

		if (abs(*newSuggestedPrice.bidPrice - *oldSuggestedPrice.bidPrice) > _requoteTicks * tick
			|| abs(*newSuggestedPrice.askPrice - *oldSuggestedPrice.askPrice) > _requoteTicks * tick)
		{
			return true;
		}
	}
	else
	{
		auto newSuggestedPrice = doGetSuggestedPrices(orderPair_, _obligationJoinVolume, 0);
		if (!newSuggestedPrice.bidPrice || !newSuggestedPrice.askPrice) return true;
		if (*newSuggestedPrice.bidPrice < *oldSuggestedPrice.bidPrice
			|| *newSuggestedPrice.askPrice > *oldSuggestedPrice.askPrice)
		{
			return true;
		}
	}
	return false;
}

bool FlexibleHedgeFutureMarketMakingStrategy::isSpreadNeedChange(InstrumentQuoteInfo const& orderPair_)
{
	auto newSuggestedPrice = getSpreadSuggestedPrices(orderPair_);
	if (!newSuggestedPrice.bidPrice || !newSuggestedPrice.askPrice) return true;

	auto oldSuggestedPrice = orderPair_.spreadOrder.getQuotePrices();
	if (!oldSuggestedPrice.bidPrice || !oldSuggestedPrice.askPrice) return true;

	Instrument* pInstrument = orderPair_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
	if (abs(*newSuggestedPrice.bidPrice - *oldSuggestedPrice.bidPrice) > _requoteTicks * tick
		|| abs(*newSuggestedPrice.askPrice - *oldSuggestedPrice.askPrice) > _requoteTicks * tick)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool FlexibleHedgeFutureMarketMakingStrategy::isHedgeLimitNeedStopLoss(InstrumentQuoteInfo& insInfo_, Order& hedgeOrder)
{
	auto pInstrument = insInfo_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);

	if (!insInfo_.breakDownFlag)
	{
		if (steady_clock::now() - insInfo_.tradeStart > static_cast<std::chrono::milliseconds>(_smallTradeHedgeWaitTime))
		{
			return true;
		}
	}

	switch (hedgeOrder.longShort)
	{
	case LONG_:
		if (!insInfo_.marketData.bids[0]
			|| (insInfo_.marketData.bids[0]->price - hedgeOrder.orderPrice > _stopLossTick * tick && !insInfo_.bigNetPositionFlag)
			|| (insInfo_.marketData.bids[0]->price - insInfo_.averageTradeCost > _stopLossTick * tick && insInfo_.bigNetPositionFlag))
			return true;
		break;
	case SHORT_:
		if (!insInfo_.marketData.asks[0]
			|| (hedgeOrder.orderPrice - insInfo_.marketData.asks[0]->price > _stopLossTick * tick && !insInfo_.bigNetPositionFlag)
			|| (insInfo_.averageTradeCost - insInfo_.marketData.asks[0]->price > _stopLossTick * tick && insInfo_.bigNetPositionFlag))
			return true;
		break;
	default:
		break;
	}
	return false;
}

OpenClose FlexibleHedgeFutureMarketMakingStrategy::getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_)
{
	OpenClose ret;
	switch (longShort_)
	{
	case LONG_:
		if (volume_ > pInstrument_->totalShortPosition - _positionLimit)
			ret = OPEN;
		else if (volume_ <= pInstrument_->todayClosableShortPosition)
			ret = CLOSE_TODAY;
		else if (volume_ <= pInstrument_->totalClosableShortPosition - pInstrument_->todayClosableShortPosition)
			ret = CLOSE;
		else
			ret = OPEN;
		break;
	case SHORT_:
		if (volume_ > pInstrument_->totalLongPosition - _positionLimit)
			ret = OPEN;
		else if (volume_ <= pInstrument_->todayClosableLongPosition)
			ret = CLOSE_TODAY;
		else if (volume_ <= pInstrument_->totalClosableLongPosition - pInstrument_->todayClosableLongPosition)
			ret = CLOSE;
		else
			ret = OPEN;
		break;
	default:
		ret = OPEN_CLOSE_UNINITIALIZED;
		break;
	}
	if (pInstrument_->exchangeId != ExchangeId::SHFE && ret == CLOSE_TODAY)
		ret = CLOSE;

	return ret;
}

void FlexibleHedgeFutureMarketMakingStrategy::updateBaseOffset(InstrumentQuoteInfo &orderPair_)
{
	auto& marketData = orderPair_.marketData;
	auto& baseMarketData = orderPair_.baseMarketData;

	orderPair_.effectiveBid = nullopt;
	orderPair_.effectiveAsk = nullopt;
	orderPair_.effectiveBaseBid = nullopt;
	orderPair_.effectiveBaseAsk = nullopt;

	if (!_aggressiveBOSFlag)
	{
		if (marketData.bids[0])
		{
			orderPair_.effectiveBid = marketData.bids[0]->price;
		}
		if (marketData.asks[0])
		{
			orderPair_.effectiveAsk = marketData.asks[0]->price;
		}
		if (baseMarketData.bids[0])
		{
			orderPair_.effectiveBaseBid = baseMarketData.bids[0]->price;
		}
		if (baseMarketData.asks[0])
		{
			orderPair_.effectiveBaseAsk = baseMarketData.asks[0]->price;
		}
	}
	else
	{
		VolumeType effectiveVolume = _obligationJoinVolume;
		VolumeType bidVolume = effectiveVolume;
		for (auto& bid : marketData.bids)
		{
			if (bid)
			{
				bidVolume -= bid->volume;
				if (bidVolume <= 0)
				{
					orderPair_.effectiveBid = bid->price;
					break;
				}
			}
		}
		VolumeType askVolume = effectiveVolume;
		for (auto& ask : marketData.asks)
		{
			if (ask)
			{
				askVolume -= ask->volume;
				if (askVolume <= 0)
				{
					orderPair_.effectiveAsk = ask->price;
					break;
				}
			}
		}

		VolumeType baseEffectiveVolume = _obligationJoinVolume;
		VolumeType bidBaseVolume = baseEffectiveVolume;
		for (auto& bid : baseMarketData.bids)
		{
			if (bid)
			{
				bidBaseVolume -= bid->volume;
				if (bidBaseVolume <= 0)
				{
					orderPair_.effectiveBaseBid = bid->price;
					break;
				}
			}
		}
		VolumeType askBaseVolume = baseEffectiveVolume;
		for (auto& ask : baseMarketData.asks)
		{
			if (ask)
			{
				askBaseVolume -= ask->volume;
				if (askBaseVolume <= 0)
				{
					orderPair_.effectiveBaseAsk = ask->price;
					break;
				}
			}
		}
	}

	if (orderPair_.effectiveBid && orderPair_.effectiveBaseBid)
	{
		double alpha = 2. / (1 + _windowSize);
		PriceType newOffset = *orderPair_.effectiveBid - *orderPair_.effectiveBaseBid;
		orderPair_.recentBidBaseOffset = newOffset;
		orderPair_.bidBaseOffset = newOffset * alpha + orderPair_.bidBaseOffset.value_or(newOffset) * (1 - alpha);
	}
	else
	{
		orderPair_.recentBidBaseOffset = nullopt;
		orderPair_.bidBaseOffset = nullopt;
	}
	if (orderPair_.effectiveAsk && orderPair_.effectiveBaseAsk)
	{
		double alpha = 2. / (1 + _windowSize);
		PriceType newOffset = *orderPair_.effectiveAsk - *orderPair_.effectiveBaseAsk;
		orderPair_.recentAskBaseOffset = newOffset;
		orderPair_.askBaseOffset = newOffset * alpha + orderPair_.askBaseOffset.value_or(newOffset) * (1 - alpha);
	}
	else
	{
		orderPair_.recentAskBaseOffset = nullopt;
		orderPair_.askBaseOffset = nullopt;
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::updateConservativePrices(InstrumentQuoteInfo& insInfo_)
{
	if (insInfo_.effectiveBaseAsk)
	{
		if (insInfo_.conservativeBaseAsk)
		{
			if (insInfo_.conservativeBaseAsk < *insInfo_.effectiveBaseAsk)
			{
				insInfo_.conservativeBaseAsk = *insInfo_.effectiveBaseAsk;
			}
			else
			{
				double alpha = 2. / (1 + _baseWindowSize);
				insInfo_.conservativeBaseAsk = *insInfo_.effectiveBaseAsk*alpha + *insInfo_.conservativeBaseAsk*(1. - alpha);
			}
		}
		else
		{
			insInfo_.conservativeBaseAsk = *insInfo_.effectiveBaseAsk;
		}
	}
	else
	{
		insInfo_.conservativeBaseAsk = nullopt;
	}
	if (insInfo_.effectiveBaseBid)
	{
		if (insInfo_.conservativeBaseBid)
		{
			if (insInfo_.conservativeBaseBid > *insInfo_.effectiveBaseBid)
			{
				insInfo_.conservativeBaseBid = *insInfo_.effectiveBaseBid;
			}
			else
			{
				double alpha = 2. / (1 + _baseWindowSize);
				insInfo_.conservativeBaseBid = *insInfo_.effectiveBaseBid*alpha + *insInfo_.conservativeBaseBid*(1. - alpha);
			}
		}
		else
		{
			insInfo_.conservativeBaseBid = *insInfo_.effectiveBaseBid;
		}
	}
	else
	{
		insInfo_.conservativeBaseBid = nullopt;
	}
}

// 影响计算平均成本的flag要在此函数前置，订单清空要在此函数后
void FlexibleHedgeFutureMarketMakingStrategy::updateAverageTradeCost(InstrumentQuoteInfo& insInfo_)
{
	if (insInfo_.positionExposure)
	{
		auto pInstrument = insInfo_.pInstrument;
		int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
		insInfo_.averageTradeCost = round((double)abs(insInfo_.moneyExposure) / abs(insInfo_.positionExposure) / tick) * tick;
	}
	else
	{
		insInfo_.moneyExposure = 0;
		insInfo_.averageTradeCost = 0;
		insInfo_.breakDownFlag = false;
	}
}

void FlexibleHedgeFutureMarketMakingStrategy::updateInstrumentObligationStat(InstrumentQuoteInfo& insInfo_)
{
	VolumeType bidVolume = 0, askVolume = 0;
	OptionalPrice bidPrice = nullopt, askPrice = nullopt;
	switch (insInfo_.quoteMode)
	{
	case QuoteMode::STABLE_QUOTE_MODE:
	{
		auto obligationQuoteStatus = insInfo_.obligationOrder.getSyntheticQuoteStatus();
		auto spreadQuoteStatus = insInfo_.spreadOrder.getSyntheticQuoteStatus();
		if (obligationQuoteStatus == QuoteStatus::EXCHANGE_ORDER || obligationQuoteStatus == QuoteStatus::PARTIAL_FILLED)
		{
			bidVolume += insInfo_.obligationOrder.getBidTotalVolume();
			askVolume += insInfo_.obligationOrder.getAskTotalVolume();
			auto orderBidPrice = insInfo_.obligationOrder.getBidPrice();
			auto orderAskPrice = insInfo_.obligationOrder.getAskPrice();
			if (!bidPrice)
			{
				bidPrice = orderBidPrice;
			}
			else if(orderBidPrice)
			{
				bidPrice = min(*bidPrice, *orderBidPrice);
			}
			if (!askPrice)
			{
				askPrice = orderAskPrice;
			}
			else if (orderAskPrice)
			{
				askPrice = max(*askPrice, *orderAskPrice);
			}
		}
		if (spreadQuoteStatus == QuoteStatus::EXCHANGE_ORDER || obligationQuoteStatus == QuoteStatus::PARTIAL_FILLED)
		{
			bidVolume += insInfo_.spreadOrder.getBidTotalVolume();
			askVolume += insInfo_.spreadOrder.getAskTotalVolume();
			auto orderBidPrice = insInfo_.spreadOrder.getBidPrice();
			auto orderAskPrice = insInfo_.spreadOrder.getAskPrice();
			if (!bidPrice)
			{
				bidPrice = orderBidPrice;
			}
			else if (orderBidPrice)
			{
				bidPrice = min(*bidPrice, *orderBidPrice);
			}
			if (!askPrice)
			{
				askPrice = orderAskPrice;
			}
			else if (orderAskPrice)
			{
				askPrice = max(*askPrice, *orderAskPrice);
			}
		}
	}
		break;
	case QuoteMode::STABLE_HEDGE_MODE:
	{
		auto obligationQuoteStatus = insInfo_.obligationOrder.getSyntheticQuoteStatus();
		auto hedgeOrderStatus = insInfo_.hedgeOrder ? insInfo_.hedgeOrder->orderStatus : OrderStatus::READY;
		if (obligationQuoteStatus == QuoteStatus::EXCHANGE_ORDER || obligationQuoteStatus == QuoteStatus::PARTIAL_FILLED)
		{
			bidVolume += insInfo_.obligationOrder.getBidTotalVolume();
			askVolume += insInfo_.obligationOrder.getAskTotalVolume();
			auto orderBidPrice = insInfo_.obligationOrder.getBidPrice();
			auto orderAskPrice = insInfo_.obligationOrder.getAskPrice();
			if (!bidPrice)
			{
				bidPrice = orderBidPrice;
			}
			else if (orderBidPrice)
			{
				bidPrice = min(*bidPrice, *orderBidPrice);
			}
			if (!askPrice)
			{
				askPrice = orderAskPrice;
			}
			else if (orderAskPrice)
			{
				askPrice = max(*askPrice, *orderAskPrice);
			}
		}
		if (hedgeOrderStatus == OrderStatus::EXCHANGE_ORDER || hedgeOrderStatus == OrderStatus::PARTIAL_FILLED)
		{
			switch (insInfo_.hedgeOrder->longShort)
			{
			case LONG_:
				bidVolume += insInfo_.hedgeOrder->volumeTotal;
				bidPrice = bidPrice ? min(*bidPrice, insInfo_.hedgeOrder->orderPrice) : insInfo_.hedgeOrder->orderPrice;
				break;
			case SHORT_:
				askVolume += insInfo_.hedgeOrder->volumeTotal;
				askPrice = askPrice ? max(*askPrice, insInfo_.hedgeOrder->orderPrice) : insInfo_.hedgeOrder->orderPrice;
				break;
			default:
				break;
			}
		}
	}
		break;
	default:
		break;
	}

	auto pInstrument = insInfo_.pInstrument;
	int tick = round(pInstrument->minimumTick * pInstrument->minTickMultiplier);
	bool obligationFulfilFlag = false;
	VolumeType obligationVolume = pInstrument->lots[_level];
	if (!strcmp(pInstrument->underlyingId, "ag"))
	{
		obligationVolume = 15;
	}
	else if (!strcmp(pInstrument->underlyingId, "au"))
	{
		obligationVolume = 5;
	}
	else if (!strcmp(pInstrument->underlyingId, "sn"))
	{
		obligationVolume = 3;
	}
	else if (!strcmp(pInstrument->underlyingId, "hc"))
	{
		obligationVolume = 25;
	}
	if (bidVolume >= obligationVolume
		&& askVolume >= obligationVolume
		&& bidPrice && askPrice
		&& *askPrice - *bidPrice <= _maxQuoteTick * tick)
	{
		obligationFulfilFlag = true;
	}

	if (obligationFulfilFlag && !insInfo_.obligationFulfillFlag)
	{
		insInfo_.obligationFulfillFlag = true;
		insInfo_.obligationFulfillStart = steady_clock::now();
	}
	else if (!obligationFulfilFlag && insInfo_.obligationFulfillFlag)
	{
		insInfo_.obligationFulfillFlag = false;
		pInstrument->obligationFullfilCount += duration_cast<milliseconds>(chrono::steady_clock::now() - insInfo_.obligationFulfillStart).count();
	}
}

bool FlexibleHedgeFutureMarketMakingStrategy::sendQuote(SyntheticQuote& quote, Instrument* pIns, OptionalPricePair price, VolumeType volume, string comments, bool MMflag)
{
	return sendUnbalanceQuote(quote, pIns, price, volume, volume, comments, MMflag);
}

bool FlexibleHedgeFutureMarketMakingStrategy::sendUnbalanceQuote(SyntheticQuote& quote, Instrument* pIns, OptionalPricePair price, VolumeType askVolume, VolumeType bidVolume, string comments, bool MMflag)
{
	quote.bidOrder = nullptr;
	quote.askOrder = nullptr;

	if (price.bidPrice && bidVolume)
	{
		Order bidOrder;
		bidOrder.instrumentId = pIns->instrumentId;
		bidOrder.orderPrice = *price.bidPrice;
		bidOrder.volumeOriginalTotal = bidVolume;
		bidOrder.longShort = LONG_;
		bidOrder.openClose = getOpenClose(pIns, bidOrder.longShort, bidOrder.volumeOriginalTotal);
		bidOrder.orderType = LIMIT;
		bidOrder.matchCondition = GFD;
		bidOrder.exchangeId = pIns->exchangeId;
		bidOrder.basePrice = bidOrder.orderPrice;
		strcpy(bidOrder.comments, comments.c_str());
		quote.bidOrder = sendOrderWithoutInternalOrderId(bidOrder, _level, MMflag);
	}
	if (price.askPrice && askVolume)
	{
		Order askOrder;
		askOrder.instrumentId = pIns->instrumentId;
		askOrder.orderPrice = *price.askPrice;
		askOrder.volumeOriginalTotal = askVolume;
		askOrder.longShort = SHORT_;
		askOrder.openClose = getOpenClose(pIns, askOrder.longShort, askOrder.volumeOriginalTotal);
		askOrder.orderType = LIMIT;
		askOrder.matchCondition = GFD;
		askOrder.exchangeId = pIns->exchangeId;
		askOrder.basePrice = askOrder.orderPrice;
		strcpy(askOrder.comments, comments.c_str());
		quote.askOrder = sendOrderWithoutInternalOrderId(askOrder, _level, MMflag);
	}

	return quote.askOrder || quote.bidOrder;
}

bool FlexibleHedgeFutureMarketMakingStrategy::deleteQuote(SyntheticQuote& quote)
{
	bool ret = true;
	if (quote.askOrder)
	{
		ret &= deleteOrder(*quote.askOrder);
	}
	if (quote.bidOrder)
	{
		ret &= deleteOrder(*quote.bidOrder);
	}
	return ret;
}