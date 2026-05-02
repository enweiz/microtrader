#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "DeltaHedgedQuotingStrategy.h"
#include "QuoteService.h"
#include "OrderService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"


using namespace std;
using namespace std::chrono;

DeltaHedgedQuotingStrategy::DeltaHedgedQuotingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string DeltaHedgedQuotingStrategy::getParameters() const
{
    stringstream ss;
    ss << _maxSpreadThreshold << _delimeter << _maxFuturesPositionThreshold << _delimeter << _maxDeltaThreshold
        << _delimeter << _hedgeEdgeTicks << _delimeter << _hedgeOrderVolume << _delimeter << _isAdjustOffset 
        << _delimeter << _isAdjustSpread << _delimeter << _isUsingRiskServiceGreeks;
    return ss.str();
}
void DeltaHedgedQuotingStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        if(!ss) return;
        getline(ss, value, _delimeter);
        _maxSpreadThreshold = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _maxFuturesPositionThreshold = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _maxDeltaThreshold = stod(value);
        getline(ss, value, _delimeter);
        _hedgeEdgeTicks = stoi(value);
        getline(ss, value, _delimeter);
        _hedgeOrderVolume = stoi(value);
        getline(ss, value, _delimeter);
        _isAdjustOffset = stoi(value);
        getline(ss, value, _delimeter);
        _isAdjustSpread = stoi(value);
        getline(ss, value, _delimeter);
        _isUsingRiskServiceGreeks = stoi(value);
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


bool DeltaHedgedQuotingStrategy::initStrategyJobs()
{
    OrderService::getInstance().registerTradeListener(this);
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto appliedInstruments = _appliedInstruments;
    for (auto index : appliedInstruments)
    {
        auto &instrument = instruments[index];
        if (!instrument.pBaseInstrument || instrument.pBaseInstrument == &instrument) continue;
        _appliedInstruments.insert(instrument.pBaseInstrument->instrumentIndex);
        auto &baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument]; 
        baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
        baseInstrumentGroup.hedgeOrderInternalId = -1;
        PositionSpread spread;
        spread.pInstrument = &instrument;

		baseInstrumentGroup.expiries.insert(instrument.pExpiry);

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

bool DeltaHedgedQuotingStrategy::cleanUpStrategyJobs()
{
    OrderService::getInstance().unregisterTradeListener(this);
    return Strategy::cleanUpStrategyJobs();
}

void DeltaHedgedQuotingStrategy::strategyMain()
{
    try
    {
        bool isTrade = false;
        for (auto &pair : _baseInstrumentGroups)
        {
            auto pBaseInstrument = pair.first;
            auto &baseGroupInfo = pair.second;
            auto &tradeFeeds = _tradeFeedByInstrument[pBaseInstrument->instrumentIndex];
            while (!tradeFeeds.empty())
            {
                isTrade = true;
                auto &trade = tradeFeeds.front();
                double tradedCashDelta = (trade.longShort == LONG_ ? 1 : -1) * 1 * (double)trade.tradedPrice / pBaseInstrument->minTickMultiplier * pBaseInstrument->instrumentMultiplier * trade.volumeTraded;
                LOG4CPLUS_INFO(_logger, "Trade[" << trade << "], Delta[" << tradedCashDelta << "]");
                if (baseGroupInfo.cashDelta >= 0)
                {
                    if (tradedCashDelta > 0)
                    {
                        baseGroupInfo.averageLongPrice = (trade.tradedBasePrice * tradedCashDelta + baseGroupInfo.averageLongPrice * baseGroupInfo.cashDelta) / (tradedCashDelta + baseGroupInfo.cashDelta);
                        baseGroupInfo.cashDelta += tradedCashDelta;
                    }
                    else if (tradedCashDelta + baseGroupInfo.cashDelta > 0)
                    {
                        baseGroupInfo.cashDelta += tradedCashDelta;
                    }
                    else
                    {
                        baseGroupInfo.cashDelta += tradedCashDelta;
                        baseGroupInfo.averageShortPrice =  trade.tradedBasePrice;
                    }
                }
                else if (baseGroupInfo.cashDelta < 0)
                {
                    if (tradedCashDelta < 0)
                    {
                        baseGroupInfo.averageShortPrice = (trade.tradedBasePrice * tradedCashDelta + baseGroupInfo.averageShortPrice * baseGroupInfo.cashDelta) / (tradedCashDelta + baseGroupInfo.cashDelta);
                        baseGroupInfo.cashDelta += tradedCashDelta;
                    }
                    else if (tradedCashDelta + baseGroupInfo.cashDelta < 0)
                    {
                        baseGroupInfo.cashDelta += tradedCashDelta;
                    }
                    else
                    {
                        baseGroupInfo.cashDelta += tradedCashDelta;
                        baseGroupInfo.averageLongPrice =  trade.tradedBasePrice;
                    }
                }
                tradeFeeds.pop();
            }
            for (auto &pair : baseGroupInfo.positions)
            {
                auto pInstrument = pair.first;
                auto &position = pair.second;
                auto &tradeFeeds = _tradeFeedByInstrument[position.pInstrument->instrumentIndex];
                while (!tradeFeeds.empty())
                {
                    isTrade = true;
                    auto &trade = tradeFeeds.front();
                    auto tradedCashDelta = (trade.longShort == LONG_ ? 1 : -1) * trade.delta * trade.tradedBasePrice / pBaseInstrument->minTickMultiplier / pInstrument->baseInstrumentMultiplier * pInstrument->instrumentMultiplier * trade.volumeTraded;
                    LOG4CPLUS_INFO(_logger, "Trade[" << trade << "], Delta[" << tradedCashDelta << "]");
                    if (baseGroupInfo.cashDelta >= 0)
                    {
                        if (tradedCashDelta > 0)
                        {
                            baseGroupInfo.averageLongPrice = (trade.tradedBasePrice * tradedCashDelta + baseGroupInfo.averageLongPrice * baseGroupInfo.cashDelta) / (tradedCashDelta + baseGroupInfo.cashDelta);
                            baseGroupInfo.cashDelta += tradedCashDelta;
                        }
                        else if (tradedCashDelta + baseGroupInfo.cashDelta > 0)
                        {
                            baseGroupInfo.cashDelta += tradedCashDelta;
                        }
                        else
                        {
                            baseGroupInfo.cashDelta += tradedCashDelta;
                            baseGroupInfo.averageShortPrice =  trade.tradedBasePrice;
                        }
                    }
                    else if (baseGroupInfo.cashDelta < 0)
                    {
                        if (tradedCashDelta < 0)
                        {
                            baseGroupInfo.averageShortPrice = (trade.tradedBasePrice * tradedCashDelta + baseGroupInfo.averageShortPrice * baseGroupInfo.cashDelta) / (tradedCashDelta + baseGroupInfo.cashDelta);
                            baseGroupInfo.cashDelta += tradedCashDelta;
                        }
                        else if (tradedCashDelta + baseGroupInfo.cashDelta < 0)
                        {
                            baseGroupInfo.cashDelta += tradedCashDelta;
                        }
                        else
                        {
                            baseGroupInfo.cashDelta += tradedCashDelta;
                            baseGroupInfo.averageLongPrice =  trade.tradedBasePrice;
                        }

                    }

                    tradeFeeds.pop();
                }
            }
            int baseNetPosition = pBaseInstrument->totalLongPosition - pBaseInstrument->totalShortPosition;
            if (_isUsingRiskServiceGreeks)
            {
                for (auto &pair : _baseInstrumentGroups)
                {
                    auto pBaseInstrument = pair.first;
                    auto& baseGroup = pair.second;
                    baseGroup.cashDelta = _riskMapCache[pBaseInstrument->instrumentId].skewCashDelta;
                    for (auto pair : baseGroup.positions)
                    {
                        auto pInstrument = pair.first;
                        baseGroup.cashDelta += _riskMapCache[pInstrument->instrumentId].skewCashDelta;
                    }
                } 
            }
            //计算总的Delta
            double totalDelta = baseGroupInfo.cashDelta;
            if (totalDelta < _maxDeltaThreshold && totalDelta > -_maxDeltaThreshold)
            {
                baseGroupInfo.status = RiskStatus::Neutral;
            }
            else if (totalDelta > _maxDeltaThreshold)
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
            else if(totalDelta < -_maxDeltaThreshold)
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
            int hedgeEdge =  _hedgeEdgeTicks * pBaseInstrument->minimumTick * pBaseInstrument->minTickMultiplier;
            Order order;
            auto &orderResponse = _orderFeedsByInternalOrderId[baseGroupInfo.hedgeOrderInternalId];
            switch(orderResponse.orderStatus)
            {
                case READY:
                case DELETED:
                case PARTIAL_DELETED:
                case FILLED:
                case INSERT_FAILED:
                    switch(baseGroupInfo.status)
                    {
                        case RiskStatus::Long:
                            baseGroupInfo.hedgeOrderInternalId = orderIdGenerator++;
                            order.instrumentId = pBaseInstrument->instrumentId;
                            if (_isUsingRiskServiceGreeks)
                            {
                                order.orderPrice = pBaseInstrument->bid1PriceOnMarket;
                            }
                            else
                            {
                                order.orderPrice = 
                                    pBaseInstrument->minimumTick > 1 ? (int)((baseGroupInfo.averageLongPrice + hedgeEdge) / pBaseInstrument->minimumTick) * pBaseInstrument->minimumTick : (baseGroupInfo.averageLongPrice + hedgeEdge) ;
                            }
                            order.volumeOriginalTotal = _hedgeOrderVolume;
                            order.longShort = SHORT_;
                            order.orderType = LIMIT;
                            order.matchCondition = FAK;
                            order.exchangeId = pBaseInstrument->exchangeId;
                            order.internalOrderId = baseGroupInfo.hedgeOrderInternalId;
                            order.basePrice = order.orderPrice;
                            sendOrder(order);
                            break;
                        case RiskStatus::Short:
                            baseGroupInfo.hedgeOrderInternalId = orderIdGenerator++;
                            order.instrumentId = pBaseInstrument->instrumentId;
                            if (_isUsingRiskServiceGreeks)
                            {
                                order.orderPrice = pBaseInstrument->ask1PriceOnMarket;
                            }
                            else
                            {
                                order.orderPrice = 
                                    pBaseInstrument->minimumTick > 1 ? (int)((baseGroupInfo.averageShortPrice - hedgeEdge) / pBaseInstrument->minimumTick) * pBaseInstrument->minimumTick : (baseGroupInfo.averageShortPrice - hedgeEdge) ;
                            }
                            order.volumeOriginalTotal = _hedgeOrderVolume;
                            order.longShort = LONG_;
                            order.orderType = LIMIT;
                            order.matchCondition = FAK;
                            order.exchangeId = pBaseInstrument->exchangeId;
                            order.internalOrderId = baseGroupInfo.hedgeOrderInternalId;
                            order.basePrice = order.orderPrice;
                            sendOrder(order);
                            break;
                        case RiskStatus::HedgedLong:
                            baseGroupInfo.baseOffset = min<double>(baseGroupInfo.averageLongPrice - (pBaseInstrument->bid1PriceOnMarket + pBaseInstrument->ask1PriceOnMarket) * 0.5 + hedgeEdge, 0);
                            break;
                        case RiskStatus::HedgedShort:
                            baseGroupInfo.baseOffset = max<double>(baseGroupInfo.averageShortPrice - (pBaseInstrument->bid1PriceOnMarket + pBaseInstrument->ask1PriceOnMarket) * 0.5 - hedgeEdge, 0);
                            break;
                        case RiskStatus::Neutral:
                            baseGroupInfo.baseOffset = 0;
                            break;
                        default:
                            break;
                    }
                    break;
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                default:
                    break;
            }
            if (isTrade) 
                LOG4CPLUS_INFO(_logger, "baseGroupInfo=" << baseGroupInfo.toString() << "|hedgeEdge=" << hedgeEdge);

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


int DeltaHedgedQuotingStrategy::getSpreadByBid(int bidPrice_)
{
    if (bidPrice_ < 100)
        return max((int)(bidPrice_ * 0.10), 3);
    else if (bidPrice_ < 300)
        return max((int)(bidPrice_ * 0.06), 6);
    else
        return max((int)(bidPrice_ * 0.04), 9);
}

int DeltaHedgedQuotingStrategy::getSpreadByAsk(int askPrice_)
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
void DeltaHedgedQuotingStrategy::setSpread(PositionSpread & positionSpread_)
{
    auto pInstrument = positionSpread_.pInstrument;
    int baseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];    
    int spread = pInstrument->askOffset - pInstrument->bidOffset;    
    int netPos = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
    netPos = max<int>(min<int>(netPos, _maxSpreadThreshold), -_maxSpreadThreshold);
    positionSpread_.spreadBias = (double)netPos / _maxSpreadThreshold / 2 + 0.5;
    pInstrument->baseBidSpread[_level] = -(int)(baseSpread * positionSpread_.spreadBias + 0.5);
    pInstrument->baseAskSpread[_level] = baseSpread + pInstrument->baseBidSpread[_level];
    pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
    pInstrument->askOffset = spread + pInstrument->bidOffset;
}
