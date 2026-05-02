#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include "FutureHedgeQuotingAdjustStrategy4M.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"
#include "../OptionPricingUtility.h"
#include "../PriceManager.h"


using namespace std;
using namespace std::chrono;

FutureHedgeQuotingAdjustStrategy4M::FutureHedgeQuotingAdjustStrategy4M(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setParameters(parameters_);
}

std::string FutureHedgeQuotingAdjustStrategy4M::getParameters() const
{
	stringstream ss;
	ss << _maxSpreadThreshold
		<< _delimeter << _deltaFadeLowerBound
		<< _delimeter << _deltaFadeUpperBound
		<< _delimeter << _maxBaseOffsetTick
		<< _delimeter << _vegaFadeLowerBound
		<< _delimeter << _vegaFadeUpperBound
		<< _delimeter << _maxVolOffset
		<< _delimeter << _targetDelta
		<< _delimeter << _targetVega
		<< _delimeter << _maxCrossPriceNumOfTicks
		//<< _delimeter << _trendConfirmableNumOfTicks
		<< _delimeter << _deltaHedgeMinThreshold
		<< _delimeter << _deltaHedgeMaxThreshold
		<< _delimeter << _futureHedgeFlag;
	return ss.str();
}

void FutureHedgeQuotingAdjustStrategy4M::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if(!ss) return;
		if(getline(ss, value, _delimeter))
			_maxSpreadThreshold = stoi(value);
		if(getline(ss, value, _delimeter))
			_deltaFadeLowerBound = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaFadeUpperBound = stod(value);
		if (getline(ss, value, _delimeter))
			_maxBaseOffsetTick = stoi(value);
		if (getline(ss, value, _delimeter))
			_vegaFadeLowerBound = stod(value);
		if (getline(ss, value, _delimeter))
			_vegaFadeUpperBound = stod(value);
		if (getline(ss, value, _delimeter))
			_maxVolOffset = stod(value);
		if (getline(ss, value, _delimeter))
			_targetDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_targetVega = stod(value);
		if (getline(ss, value, _delimeter))
			_maxCrossPriceNumOfTicks = stoi(value);
		/*if (getline(ss, value, _delimeter))
			_trendConfirmableNumOfTicks = stoi(value);*/
		if (getline(ss, value, _delimeter))
			_deltaHedgeMinThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_futureHedgeFlag = stoi(value);

		if (!_futureHedgeFlag)
		{
			for (auto &pair : _baseInstrumentGroups)
			{
				auto &baseGroupInfo = pair.second;
				if (baseGroupInfo.pHedgeInstrument)
				{
					//初始化时默认对冲开关为关，置对应期货m为0
					baseGroupInfo.pHedgeInstrument->askSideTradingFlag[_level] = 0;
					baseGroupInfo.pHedgeInstrument->bidSideTradingFlag[_level] = 0;
				}
			}
		}
		else
		{
			_targetDelta = (_deltaHedgeMinThreshold + _deltaHedgeMaxThreshold)*0.5;
		}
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

bool FutureHedgeQuotingAdjustStrategy4M::initStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start init strategy...");
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	auto appliedInstruments = _appliedInstruments;
	_baseInstrumentGroups.clear();
	for (auto index : appliedInstruments)
	{
		auto &instrument = instruments[index];
		if (instrument.instrumentType != InstrumentType::Options && instrument.instrumentType != InstrumentType::Futures)
		{
            _appliedInstruments.erase(index);
            continue;
        }
        if (!instrument.pBaseInstrument) continue;
        auto &baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument];
        baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
		if (instrument.instrumentType == InstrumentType::Futures)
		{
			baseInstrumentGroup.pHedgeInstrument = &instrument;
			if (!_futureHedgeFlag)
			{
				instrument.askSideTradingFlag[_level] = 0;
				instrument.bidSideTradingFlag[_level] = 0;
			}
		}
        PositionSpread spread;
        spread.pInstrument = &instrument;
        spread.position = instrument.totalLongPosition - instrument.totalShortPosition;
        //spread.spread = instrument.askOffset - instrument.bidOffset;
        spread.baseSpread = instrument.baseAskSpread[_level] - instrument.baseBidSpread[_level];
        spread.volatilitySpread = instrument.volatilityAskSpread[_level] - instrument.volatilityBidSpread[_level];
        spread.multiplier = abs(spread.position) / _maxSpreadThreshold + 1;

		if (instrument.instrumentType == InstrumentType::Options)
		{
			baseInstrumentGroup.expiries.insert(instrument.pExpiry);
		}

		spread.marketDataUpdated = false;
		if (instrument.instrumentType == InstrumentType::Options)
		{
			setOptionSpread(spread);
		}
        baseInstrumentGroup.positions[instrument.instrumentId] = spread;
		MarketDataService::getInstance().subscribeMarketData(&baseInstrumentGroup, instrument.instrumentId);
    }
	OrderService::getInstance().registerTradeListener(this);
	OrderService::getInstance().registerOrderListener(this);
    RiskService::getInstance().registerRiskListener(this);
    processRisks();
    for (auto pair : _riskMapCache)
    {
        LOG4CPLUS_DEBUG(_logger, ::toString(pair.second));
    }
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
		baseGroupInfo.processMarketDatas();
        for (auto &pair : baseGroupInfo.positions)
        {
            auto instrumentId = pair.first;
            auto& positionInfo = pair.second;
			auto pInstrument = positionInfo.pInstrument;
            baseGroupInfo.cashDelta += _riskMapCache[instrumentId].skewCashDelta;
            baseGroupInfo.vega += _riskMapCache[instrumentId].vega;
            LOG4CPLUS_INFO(_logger, "Instrument Initialized[" << "pInstrument=" << pInstrument->instrumentId << "|" << positionInfo.toString() << "]");
        }
        setOptionOffset(baseGroupInfo);
        LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
    }
    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool FutureHedgeQuotingAdjustStrategy4M::cleanUpStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
		if (baseGroupInfo.pHedgeInstrument)
		{
			DatabaseManager::getInstance().updateInstrument(*baseGroupInfo.pHedgeInstrument);
		}
        baseGroupInfo.cashDelta = 0;
        baseGroupInfo.vega = 0;
        for (auto &pair : baseGroupInfo.positions)
        {
            auto& positionInfo = pair.second;
            positionInfo.multiplier = 1;
			if (positionInfo.pInstrument->instrumentType == InstrumentType::Options)
			{
				setOptionSpread(positionInfo);
			}
            DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
        }
		MarketDataService::getInstance().unsubscribeMarketData(&baseGroupInfo);
    }
	OrderService::getInstance().unregisterTradeListener(this);
	OrderService::getInstance().unregisterOrderListener(this);
    RiskService::getInstance().unregisterRiskListener(this);
    LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    return true;
}

void FutureHedgeQuotingAdjustStrategy4M::strategyMain()
{
    try
    {
        for (auto &pair : _baseInstrumentGroups)
        {
            auto &baseGroupInfo = pair.second;
			if (baseGroupInfo.pHedgeInstrument)
			{
				auto pFuture = baseGroupInfo.pHedgeInstrument;
				if (!_futureHedgeFlag)
				{
					//非期货对冲模式不许置期货m为1
					pFuture->askSideTradingFlag[_level] = 0;
					pFuture->bidSideTradingFlag[_level] = 0;
				}
			}

            baseGroupInfo.cashDelta = 0;
            baseGroupInfo.vega = 0;
            for (auto &pair : baseGroupInfo.positions)
            {
                auto& instrumentId = pair.first;
                auto& positionInfo = pair.second;
				auto pInstrument = positionInfo.pInstrument;
                auto const& risk = _riskMapCache[instrumentId];
                positionInfo.position = risk.longPosition - risk.shortPosition;
                //auto actualSpread = (pInstrument->askOffset - pInstrument->bidOffset);
                //auto spread = min(actualSpread, max(actualSpread / positionInfo.multiplier, 1));
                //if (spread != positionInfo.spread)
                //{
                //    positionInfo.spread = spread;
                //}
                auto actualBaseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];
                auto baseSpread = min(actualBaseSpread, max(actualBaseSpread / positionInfo.multiplier, 1));
                if (baseSpread != positionInfo.baseSpread)
                {
                    positionInfo.baseSpread = baseSpread;
                }
                auto actualVolatilitySpread = pInstrument->volatilityAskSpread[_level] - pInstrument->volatilityBidSpread[_level];
                auto volatilitySpread = min(actualVolatilitySpread, max(actualVolatilitySpread / positionInfo.multiplier, 1));
                if (volatilitySpread != positionInfo.volatilitySpread)
                {
                    positionInfo.volatilitySpread = volatilitySpread;
                }
                positionInfo.multiplier = abs(positionInfo.position) / _maxSpreadThreshold + 1;
				if (pInstrument->instrumentType == InstrumentType::Options)
				{
					setOptionSpread(positionInfo);
				}
                baseGroupInfo.cashDelta += risk.skewCashDelta;
                baseGroupInfo.vega += risk.vega;
                //LOG4CPLUS_INFO(_logger, "Instrument recalc[" << positionInfo.toString() << "]");
            }
            setOptionOffset(baseGroupInfo);
			
			doMarketMaking();

			if (baseGroupInfo.pHedgeInstrument)
			{
				hedgeBaseInstrumentGroup(baseGroupInfo);
			}
        }
        this_thread::sleep_for(1us);
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
    }
    catch (char const *e)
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

void FutureHedgeQuotingAdjustStrategy4M::setOptionSpread(PositionSpread & positionSpread_)
{
    auto pInstrument = positionSpread_.pInstrument;
    //int spread = positionSpread_.spread * positionSpread_.multiplier;
    int baseSpread = positionSpread_.baseSpread * positionSpread_.multiplier;
    int volatilitySpread = positionSpread_.volatilitySpread * positionSpread_.multiplier;
    Risk &risk = _riskMapCache[pInstrument->instrumentId];
    int netPos = risk.longPosition - risk.shortPosition;
    netPos = max<int>(min<int>(netPos, _maxSpreadThreshold), -_maxSpreadThreshold);
    positionSpread_.spreadBias = (double)netPos / _maxSpreadThreshold / 2 + 0.5;
    pInstrument->baseBidSpread[_level] = -(int)(baseSpread * positionSpread_.spreadBias + 0.5);
    pInstrument->baseAskSpread[_level] = baseSpread + pInstrument->baseBidSpread[_level];
    //pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
    //pInstrument->askOffset = spread + pInstrument->bidOffset;
    pInstrument->volatilityBidSpread[_level] = -(int)(volatilitySpread * positionSpread_.spreadBias + 0.5);
    pInstrument->volatilityAskSpread[_level] = volatilitySpread + pInstrument->volatilityBidSpread[_level];
}

void FutureHedgeQuotingAdjustStrategy4M::setOptionOffset(BaseInstrumentGroup &groupInfo_)
{
	double vega = groupInfo_.vega - _targetVega;
	if (vega > -_vegaFadeLowerBound && vega < _vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = 0;
		}
	}
	else if (vega > _vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-min(vega, _vegaFadeUpperBound) + _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}
	else if (vega < -_vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-max(vega, -_vegaFadeUpperBound) - _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}
}

void FutureHedgeQuotingAdjustStrategy4M::processRisks()
{
	Risk risk;
	auto instruments = InstrumentManager::getInstance().getInstruments();
	size_t instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
	while (_riskQueue.try_dequeue(risk))
	{
		_riskMapCache[risk.instrumentId] = risk;
		size_t index = hashInstrumentId(risk.instrumentId);
		if (index < instrumentSize)
		{
			auto pInstrument = &instruments[index];
			if (_baseInstrumentGroups.find(pInstrument) != _baseInstrumentGroups.end())
			{
				_baseInstrumentGroups[pInstrument].riskUpdated = true;
				//LOG4CPLUS_DEBUG(_logger, "Risk updated: instrumentId=" << pInstrument->instrumentId);
			}
		}
	}
}

void FutureHedgeQuotingAdjustStrategy4M::hedgeBaseInstrumentGroup(BaseInstrumentGroup &baseGroupInfo)
{
	auto delta = baseGroupInfo.cashDelta;
	auto pInstrument = baseGroupInfo.pHedgeInstrument;
	if (!pInstrument) return;
	switch (baseGroupInfo.hedgeStatus)
	{
	case TradingStatus::Ready:
	{
		if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
		{
			break;
		}
		if (delta < _deltaHedgeMinThreshold)
		{
			if (pInstrument->bidSideTradingFlag[_level] == 0)
			{
				break;
			}
			if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level])
			{
				break;
			}
			auto askMarketPrice = pInstrument->ask1PriceOnMarket;
			auto bidMarketPrice = pInstrument->bid1PriceOnMarket;
			if (askMarketPrice == numeric_limits<int64_t>::lowest() || bidMarketPrice == numeric_limits<int64_t>::lowest())
			{
				break;
			}
			int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
			if (askMarketPrice > bidMarketPrice + _maxCrossPriceNumOfTicks * tick)
			{
				break;
			}
			double oneFutureDelta = pInstrument->instrumentMultiplier*OptionPricingUtility::getNarrowS0(*pInstrument);
			int overRiskFutureNum = (_deltaHedgeMinThreshold - delta) / oneFutureDelta + 1.0;
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			order.longShort = LONG_;
			order.orderPrice = askMarketPrice;
			order.openClose = CLOSE_SELF;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = order.orderPrice;
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", deltaHedgeMinThreshold=" << _deltaHedgeMinThreshold << ", delta=" << delta << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
		else if (delta > _deltaHedgeMaxThreshold)
		{
			if (pInstrument->askSideTradingFlag[_level] == 0)
			{
				break;
			}
			if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
			{
				break;
			}
			auto askMarketPrice = pInstrument->ask1PriceOnMarket;
			auto bidMarketPrice = pInstrument->bid1PriceOnMarket;
			if (askMarketPrice == numeric_limits<int64_t>::lowest() || bidMarketPrice == numeric_limits<int64_t>::lowest())
			{
				break;
			}
			int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
			if (bidMarketPrice < askMarketPrice - _maxCrossPriceNumOfTicks * tick)
			{
				break;
			}
			double oneFutureDelta = pInstrument->instrumentMultiplier*OptionPricingUtility::getNarrowS0(*pInstrument);
			int overRiskFutureNum = (delta - _deltaHedgeMaxThreshold) / oneFutureDelta + 1.0;
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			order.longShort = SHORT_;
			order.orderPrice = bidMarketPrice;
			order.openClose = CLOSE_SELF;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = order.orderPrice;
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", deltaHedgeMaxThreshold=" << _deltaHedgeMaxThreshold << ", delta=" << delta << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
	}
	break;
	case TradingStatus::PendingHedge:
		if (!baseGroupInfo.pHedgeOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Order: instrumentId=" << pInstrument->instrumentId);
			cout << "FATAL: Unknown Order: instrumentId=" << pInstrument->instrumentId << endl;
			assert(false);
		}
		switch (baseGroupInfo.pHedgeOrder->orderStatus)
		{
		case PENDING_ADD:
		case EXCHANGE_ORDER:
		case PARTIAL_FILLED:
		case PENDING_DELETE:
			break;
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Hedge Deleted:" << *baseGroupInfo.pHedgeOrder);
			baseGroupInfo.hedgeStatus = TradingStatus::Hedged;
			baseGroupInfo.riskUpdated = false;
			break;
		case INSERT_FAILED:
			LOG4CPLUS_INFO(_logger, "Hedge Insert Failed:" << *baseGroupInfo.pHedgeOrder);
			baseGroupInfo.hedgeStatus = TradingStatus::Ready;
			break;
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Hedge Filled:" << *baseGroupInfo.pHedgeOrder);
			baseGroupInfo.hedgeStatus = TradingStatus::Hedged;
			baseGroupInfo.riskUpdated = false;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << baseGroupInfo.pHedgeOrder->orderStatus);
			cout << "FATAL: Unknown Order Status:" << baseGroupInfo.pHedgeOrder->orderStatus << endl;
			assert(false);
			break;
		}
		break;
	case TradingStatus::Hedged:
		if (baseGroupInfo.riskUpdated)
		{
			LOG4CPLUS_INFO(_logger, "Go Ready: instrumentId=" << pInstrument->instrumentId);
			baseGroupInfo.hedgeStatus = TradingStatus::Ready;
		}
		break;
	default:
		break;
	}
}

void FutureHedgeQuotingAdjustStrategy4M::doMarketMaking()
{
	auto &priceManager = PriceManager::getInstance();
	for (auto &pair : _baseInstrumentGroups)
	{
		auto &baseGroupInfo = pair.second;
		baseGroupInfo.processMarketDatas();

		for (auto &pair : baseGroupInfo.positions)
		{
			auto& position = pair.second;
			auto pInstrument = position.pInstrument;
			auto& marketData = position.marketData;
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				switch (position.bidMarketMakingStatus)
				{
				case MarketMakingStatus::Ready:
				{
					auto suggestedBidPrice = priceManager.calcPrice(*pInstrument, _level, LongShort::LONG_);
					pInstrument->suggestedBidPrice[_level] = suggestedBidPrice;
					if (!pInstrument->bidSideTradingFlag[_level]) break;
					if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]) break;
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (!marketData.asks[0]) break;
					if (!suggestedBidPrice) break;
					if (position.askOrder && position.askMarketMakingStatus == MarketMakingStatus::PendingQuote && position.askOrder->orderPrice <= *suggestedBidPrice) break;
					if (!position.marketDataUpdated) break;
					if (marketData.asks[0]->price <= *suggestedBidPrice)
					{
						int64_t internalOrderId = orderIdGenerator++;
						Order &order = _orderFeedsByInternalOrderId[internalOrderId];
						order.instrumentId = pInstrument->instrumentId;
						order.orderPrice = *suggestedBidPrice;
						order.volumeOriginalTotal = pInstrument->lots[_level];
						order.longShort = LONG_;
						order.openClose = CLOSE_SELF;
						order.orderType = LIMIT;
						order.matchCondition = FAK;
						order.exchangeId = pInstrument->exchangeId;
						order.internalOrderId = internalOrderId;
						if (pInstrument->pBaseInstrument)
						{
							if (pInstrument->isCall)
							{
								order.basePrice = pInstrument->pBaseInstrument->bid1PriceOnMarket;
							}
							else
							{
								order.basePrice = pInstrument->pBaseInstrument->ask1PriceOnMarket;
							}
						}
						position.bidOrder = &order;
						if (sendOrder(order))
						{
							LOG4CPLUS_DEBUG(_logger, "Pending FAK Quote: instrumentId=" << pInstrument->instrumentId << ", order=" << order);
							position.bidMarketMakingStatus = MarketMakingStatus::PendingQuote;
							position.marketDataUpdated = false;
						}
					}
				}
					break;
				case MarketMakingStatus::PendingQuote:
					assert(position.bidOrder != nullptr);
					switch (position.bidOrder->orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						break;
					case INSERT_FAILED:
						LOG4CPLUS_INFO(_logger, "Bid Order Failed:" << *position.bidOrder << "|MarketData=" << ::toString(marketData));
						position.bidMarketMakingStatus = MarketMakingStatus::Ready;
						break;
					case DELETED:
						LOG4CPLUS_INFO(_logger, "Bid Order Deleted:" << *position.bidOrder << "|MarketData=" << ::toString(marketData));
						position.bidMarketMakingStatus = MarketMakingStatus::Quoted;
						break;
					case FILLED:
						LOG4CPLUS_INFO(_logger, "Bid Order Filled:" << *position.bidOrder << "|MarketData=" << ::toString(marketData));
						position.bidMarketMakingStatus = MarketMakingStatus::Ready;
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Bid Order Status:" << position.bidOrder->orderStatus << "|Order=" << *position.bidOrder);
						assert(false);
						break;
					}
					break;
				case MarketMakingStatus::Quoted:
					if (position.marketDataUpdated)
					{
						LOG4CPLUS_INFO(_logger, "MarketDataUpdated Bid go to Ready: instrumentId=" << pInstrument->instrumentId);
						position.bidMarketMakingStatus = MarketMakingStatus::Ready;
					}
					break;
				default:
					break;
				}

				switch (position.askMarketMakingStatus)
				{
				case MarketMakingStatus::Ready:
				{
					auto suggestedAskPrice = priceManager.calcPrice(*pInstrument, _level, LongShort::SHORT_);
					pInstrument->suggestedAskPrice[_level] = suggestedAskPrice;
					if (!pInstrument->askSideTradingFlag[_level]) break;
					if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]) break;
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (!marketData.bids[0]) break;
					if (!suggestedAskPrice) break;
					if (position.bidOrder && position.bidMarketMakingStatus == MarketMakingStatus::PendingQuote && position.bidOrder->orderPrice >= *suggestedAskPrice) break;
					if (!position.marketDataUpdated) break;
					if (marketData.bids[0]->price >= *suggestedAskPrice)
					{
						int64_t internalOrderId = orderIdGenerator++;
						Order &order = _orderFeedsByInternalOrderId[internalOrderId];
						order.instrumentId = pInstrument->instrumentId;
						order.orderPrice = *suggestedAskPrice;
						order.volumeOriginalTotal = pInstrument->lots[_level];
						order.longShort = SHORT_;
						order.openClose = CLOSE_SELF;
						order.orderType = LIMIT;
						order.matchCondition = FAK;
						order.exchangeId = pInstrument->exchangeId;
						order.internalOrderId = internalOrderId;
						if (pInstrument->pBaseInstrument)
						{
							if (pInstrument->isCall)
							{
								order.basePrice = pInstrument->pBaseInstrument->ask1PriceOnMarket;
							}
							else
							{
								order.basePrice = pInstrument->pBaseInstrument->bid1PriceOnMarket;
							}
						}
						position.askOrder = &order;
						if (sendOrder(order))
						{
							LOG4CPLUS_DEBUG(_logger, "Pending FAK Quote: instrumentId=" << pInstrument->instrumentId << ", order=" << order);
							position.askMarketMakingStatus = MarketMakingStatus::PendingQuote;
							position.marketDataUpdated = false;
						}
					}
				}
				break;
				case MarketMakingStatus::PendingQuote:
					assert(position.askOrder != nullptr);
					switch (position.askOrder->orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						break;
					case INSERT_FAILED:
						LOG4CPLUS_INFO(_logger, "Ask Order Failed:" << *position.askOrder << "|MarketData=" << ::toString(marketData));
						position.askMarketMakingStatus = MarketMakingStatus::Ready;
						break;
					case DELETED:
						LOG4CPLUS_INFO(_logger, "Ask Order Deleted:" << *position.askOrder << "|MarketData=" << ::toString(marketData));
						position.askMarketMakingStatus = MarketMakingStatus::Quoted;
						break;
					case FILLED:
						LOG4CPLUS_INFO(_logger, "Ask Order Filled:" << *position.askOrder << "|MarketData=" << ::toString(marketData));
						position.askMarketMakingStatus = MarketMakingStatus::Ready;
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Ask Order Status:" << position.askOrder->orderStatus << "|Order=" << *position.askOrder);
						assert(false);
						break;
					}
					break;
				case MarketMakingStatus::Quoted:
					if (position.marketDataUpdated)
					{
						LOG4CPLUS_INFO(_logger, "MarketDataUpdated Ask go to Ready: instrumentId=" << pInstrument->instrumentId);
						position.askMarketMakingStatus = MarketMakingStatus::Ready;
					}
					break;
				default:
					break;
				}
			}
		}
	}
}