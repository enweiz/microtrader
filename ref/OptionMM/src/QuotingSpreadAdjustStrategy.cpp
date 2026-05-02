#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "QuotingSpreadAdjustStrategy.h"
#include "QuoteService.h"
#include "OrderService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"


using namespace std;
using namespace std::chrono;

QuotingSpreadAdjustStrategy::QuotingSpreadAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string QuotingSpreadAdjustStrategy::getParameters() const
{
    stringstream ss;
    ss << _maxSpreadThreshold;
    return ss.str();
}
void QuotingSpreadAdjustStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        if(!ss) return;
        getline(ss, value, _delimeter);
        _maxSpreadThreshold = stoi(value);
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


bool QuotingSpreadAdjustStrategy::initStrategyJobs()
{
    OrderService::getInstance().registerTradeListener(this);
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto appliedInstruments = _appliedInstruments;
    for (auto index : appliedInstruments)
    {
        auto &instrument = instruments[index];
        if (!instrument.pBaseInstrument || instrument.pBaseInstrument == &instrument) continue;
        auto &baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument]; 
        baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
        baseInstrumentGroup.hedgeOrderInternalId = -1;
        PositionSpread spread;
        spread.pInstrument = &instrument;
        setSpread(spread);
        baseInstrumentGroup.positions[&instrument] = spread;
    }
    bool result = Strategy::initStrategyJobs();
    processRisks();
    for (auto pair : _riskMapCache)
    {
        LOG4CPLUS_DEBUG(_logger, ::toString(pair.second));
    }
    for (auto &pair : _baseInstrumentGroups)
    {
        auto pBaseInstrument = pair.first;
        auto &baseGroupInfo = pair.second;
        int netPosition = pBaseInstrument->totalLongPosition - pBaseInstrument->totalShortPosition;
        double midPrice = (pBaseInstrument->bid1PriceOnMarket + pBaseInstrument->ask1PriceOnMarket) * 0.5;
        if (_isUsingRiskServiceGreeks)
        {
            baseGroupInfo.cashDelta = _riskMapCache[pBaseInstrument->instrumentId].skewCashDelta;
        }
        else
        {
            baseGroupInfo.cashDelta = netPosition * midPrice / pBaseInstrument->minTickMultiplier * pBaseInstrument->instrumentMultiplier;
        }
        for (auto &pair : baseGroupInfo.positions)
        {
            auto pInstrument = pair.first;
            auto &position = pair.second;
            int netPosition = position.pInstrument->totalLongPosition - position.pInstrument->totalShortPosition;
            double lastPrice = pBaseInstrument->lastPriceOnMarket / (double)pBaseInstrument->minTickMultiplier / pInstrument->baseInstrumentMultiplier;
            if (_isUsingRiskServiceGreeks)
            {
                baseGroupInfo.cashDelta += _riskMapCache[pInstrument->instrumentId].skewCashDelta;
            }
            else
            {
                baseGroupInfo.cashDelta += (double)position.pInstrument->skewCashDelta / DOUBLE_MULTIPLIER 
                    * pInstrument->instrumentMultiplier * netPosition * lastPrice;
            }
        }
        int baseNetPosition = pBaseInstrument->totalLongPosition - pBaseInstrument->totalShortPosition;
        if (baseGroupInfo.cashDelta > 0 && baseGroupInfo.averageLongPrice == 0) baseGroupInfo.averageLongPrice = pBaseInstrument->bid1PriceOnMarket;
        if (baseGroupInfo.cashDelta < 0 && baseGroupInfo.averageShortPrice == 0) baseGroupInfo.averageShortPrice = pBaseInstrument->ask1PriceOnMarket;
        if (baseGroupInfo.cashDelta < _maxDeltaThreshold && baseGroupInfo.cashDelta > -_maxDeltaThreshold)
        {
            baseGroupInfo.status = RiskStatus::Neutral;
        }
        else if (baseGroupInfo.cashDelta > _maxDeltaThreshold)
        {
            if (baseNetPosition <= -_maxFuturesPositionThreshold)
            {
                baseGroupInfo.status = RiskStatus::HedgedLong;
            }
            else
            {
                baseGroupInfo.status = RiskStatus::Long;
            }
        }
        else if (baseGroupInfo.cashDelta < -_maxDeltaThreshold)
        {
            if (baseNetPosition >= _maxFuturesPositionThreshold)
            {
                baseGroupInfo.status = RiskStatus::HedgedShort;
            }
            else
            {
                baseGroupInfo.status = RiskStatus::Short;
            }
        }
        LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
    }
    auto &orderResponse = _orderFeedsByInternalOrderId[-1];
    orderResponse.orderStatus = READY;
    return result;
}

bool QuotingSpreadAdjustStrategy::cleanUpStrategyJobs()
{
    OrderService::getInstance().unregisterTradeListener(this);
    return Strategy::cleanUpStrategyJobs();
}

void QuotingSpreadAdjustStrategy::strategyMain()
{
    try
    {
        for (auto &pair : _baseInstrumentGroups)
        {
            auto pBaseInstrument = pair.first;
            auto &baseGroupInfo = pair.second;
            for (auto &pair : baseGroupInfo.positions)
            {
                auto pInstrument = pair.first;
                if (_isAdjustOffset && pInstrument->instrumentType == InstrumentType::Options) pInstrument->pExpiry->baseOffset = baseGroupInfo.baseOffset / pBaseInstrument->minTickMultiplier / pInstrument->baseInstrumentMultiplier * pInstrument->minTickMultiplier;
                setSpread(pair.second);
            }
        }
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


int QuotingSpreadAdjustStrategy::getSpreadByBid(int bidPrice_)
{
    if (bidPrice_ < 100)
        return max((int)(bidPrice_ * 0.10), 3);
    else if (bidPrice_ < 300)
        return max((int)(bidPrice_ * 0.06), 6);
    else
        return max((int)(bidPrice_ * 0.04), 9);
}

int QuotingSpreadAdjustStrategy::getSpreadByAsk(int askPrice_)
{
    int bidPrice_;
    if (askPrice_ < 110)
        bidPrice_ = askPrice_ / 1.1 + 0.5;
    else if (askPrice_ < 318)
        bidPrice_ = askPrice_ / 1.06 + 0.5;
    else
        bidPrice_ = askPrice_ / 1.04 + 0.5;
    return getSpreadByBid(bidPrice_);
}
void QuotingSpreadAdjustStrategy::setSpread(PositionSpread & positionSpread_)
{
    auto pInstrument = positionSpread_.pInstrument;
    int baseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];    
    int spread = pInstrument->askOffset - pInstrument->bidOffset;    
    int volatilitySpread = pInstrument->volatilityAskSpread[_level] - pInstrument->volatilityBidSpread[_level];    
    Risk &risk = _riskMapCache[pInstrument->instrumentId];
    int netPos = risk.longPosition - risk.shortPosition;
    netPos = max<int>(min<int>(netPos, _maxSpreadThreshold), -_maxSpreadThreshold);
    positionSpread_.spreadBias = (double)netPos / _maxSpreadThreshold / 2 + 0.5;
    pInstrument->baseBidSpread[_level] = -(int)(baseSpread * positionSpread_.spreadBias + 0.5);
    pInstrument->baseAskSpread[_level] = baseSpread + pInstrument->baseBidSpread[_level];
    pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
    pInstrument->askOffset = spread + pInstrument->bidOffset;
    pInstrument->volatilityBidSpread[_level] = -(int)(volatilitySpread * positionSpread_.spreadBias + 0.5);
    pInstrument->volatilityAskSpread[_level] = volatilitySpread + pInstrument->volatilityBidSpread[_level];
}
