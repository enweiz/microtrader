#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "DeltaAdjustedAveragePriceStrategy.h"
#include "QuoteService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"


using namespace std;
using namespace std::chrono;

DeltaAdjustedAveragePriceStrategy::DeltaAdjustedAveragePriceStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string DeltaAdjustedAveragePriceStrategy::getParameters() const
{
    stringstream ss;
    ss << _edge << _delimeter << _spreadRatio << _delimeter << _backoff << _delimeter << _imbalanceThreshold << _delimeter << _maxSpreadThreshold
        << _delimeter << _offsetRevertMilliseconds << _delimeter << _offsetRatio;
    return ss.str();
}

bool DeltaAdjustedAveragePriceStrategy::initStrategyJobs()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    for (auto index : _appliedInstruments)
    {
        Position position;
        auto &instrument = instruments[index];
        auto &baseInstrument = instruments[hashInstrumentId(instrument.baseInstrumentId)];
        position.pInstrument = &instrument;
        int netPosition = instrument.totalLongPosition - instrument.totalShortPosition;
        position.longPosition = netPosition > 0 ? netPosition : 0;
        position.shortPosition = netPosition < 0 ? -netPosition : 0;
        position.averageLongPrice = netPosition > 0 ? instrument.bid1PriceOnMarket.load() : 0;
        position.averageShortPrice = netPosition < 0 ? instrument.ask1PriceOnMarket.load() : 0;
        _positionMap[index] = position;
        position.pInstrument->suggestedBidPrice[_level] =  position.pInstrument->bid1PriceOnMarket - _edge / 2;
        position.pInstrument->suggestedAskPrice[_level] =  position.pInstrument->ask1PriceOnMarket + _edge / 2;
        position.lastUnderlyingPrice = baseInstrument.lastPriceOnMarket;
        
    }
    return Strategy::initStrategyJobs();
}

void DeltaAdjustedAveragePriceStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        if(!ss) return;
        getline(ss, value, _delimeter);
        _edge = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _spreadRatio = stod(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _backoff = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _imbalanceThreshold = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _maxSpreadThreshold = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _offsetRevertMilliseconds = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _offsetRatio = stod(value);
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

void DeltaAdjustedAveragePriceStrategy::strategyMain()
{
    try
    {
        for (auto index : _appliedInstruments)
        {
            auto& position = _positionMap[index];
            auto& instrument = *(position.pInstrument);
            auto& tradeFeeds = _tradeFeedByInstrument[index];
            bool isTrade = false;
            while (!tradeFeeds.empty())
            {
                isTrade = true;
                Trade& trade = tradeFeeds.front();
                LOG4CPLUS_INFO(_logger, "TradeFeed[" << trade << "]");
                switch(trade.longShort)
                {
                    case LONG_:
                        if (position.shortPosition == 0)
                        {
                                //position.averageLongPrice = (position.averageLongPrice * position.longPosition + trade.tradedPrice * trade.volumeTraded) / (position.longPosition + trade.volumeTraded);
                                position.averageLongPrice = trade.tradedPrice;
                                position.longPosition += trade.volumeTraded;
                        }
                        else if (position.shortPosition >= trade.volumeTraded)
                        {
                                position.realizedProfit += (position.averageShortPrice - trade.tradedPrice) * trade.volumeTraded;
                                position.shortPosition -= trade.volumeTraded;
                                if (position.shortPosition == 0) position.averageShortPrice = 0;
                        }
                        else if (position.shortPosition > 0 && position.shortPosition < trade.volumeTraded)
                        {
                                int volumeLeft = trade.volumeTraded - position.shortPosition;
                                position.realizedProfit += (position.averageShortPrice - trade.tradedPrice) * position.shortPosition;
                                position.averageShortPrice = 0;
                                position.shortPosition = 0;

                                //position.averageLongPrice = (position.averageLongPrice * position.longPosition + trade.tradedPrice * volumeLeft) / (position.longPosition + volumeLeft);
                                position.averageLongPrice = trade.tradedPrice;
                                position.longPosition += volumeLeft;
                        }
                        else
                        {
                            LOG4CPLUS_ERROR(_logger, "Position can't be less than 0.");
                        }
                        break;
                    case SHORT_:
                        if (position.longPosition == 0)
                        {
                                //position.averageShortPrice = (position.averageShortPrice * position.shortPosition + trade.tradedPrice * trade.volumeTraded) / (position.shortPosition + trade.volumeTraded);
                                position.averageShortPrice = trade.tradedPrice;
                                position.shortPosition += trade.volumeTraded;
                        }
                        else if (position.longPosition >= trade.volumeTraded)
                        {
                                position.realizedProfit += (trade.tradedPrice - position.averageLongPrice) * trade.volumeTraded;
                                position.longPosition -= trade.volumeTraded;
                                if (position.longPosition == 0) position.averageLongPrice = 0;
                        }
                        else if (position.longPosition > 0 && position.longPosition < trade.volumeTraded)
                        {
                                int volumeLeft = trade.volumeTraded - position.longPosition;
                                position.realizedProfit += (trade.tradedPrice - position.averageLongPrice) * position.longPosition;
                                position.averageLongPrice = 0;
                                position.longPosition = 0;

                                //position.averageShortPrice = (position.averageShortPrice * position.shortPosition + trade.tradedPrice * volumeLeft) / (position.shortPosition + volumeLeft);
                                position.averageShortPrice = trade.tradedPrice;
                                position.shortPosition += volumeLeft;
                        }
                        else
                        {
                            LOG4CPLUS_ERROR(_logger, "Position can't be less than 0.");
                        }
                        break;
                    default:
                        break;
                }
                tradeFeeds.pop();
            }
            if (position.longPosition >=  position.shortPosition + _imbalanceThreshold)
                position.status = Status::LongPosition;
            else if (position.shortPosition >=  position.longPosition + _imbalanceThreshold)
                position.status = Status::ShortPosition;
            else
                position.status = Status::Ready;
            if (isTrade) LOG4CPLUS_INFO(_logger, position.toString());
            int64_t bidPrice = 0;
            int64_t askPrice = 0;
            int64_t spread;
            double volatilityAdjustment = instrument.volatilityAdjustment / (double)DOUBLE_MULTIPLIER; 
            double vega = instrument.vega / (double)DOUBLE_MULTIPLIER; 
            int64_t priceAdjustment = volatilityAdjustment * vega * 100 + 0.5;
            switch(position.status)
            {
                case Status::Ready:
                    spread = getSpreadByBid(instrument.bid1PriceOnMarket);
                    bidPrice = max<int64_t>((instrument.bid1PriceOnMarket - spread * _spreadRatio / 2 + priceAdjustment ), instrument.lowerLimit.load());
                    askPrice = min<int64_t>((instrument.ask1PriceOnMarket + spread * _spreadRatio / 2 + priceAdjustment), instrument.upperLimit.load());
                    instrument.suggestedBidPrice[_level] = bidPrice;
                    instrument.suggestedAskPrice[_level] = askPrice;
                    if (isTrade) LOG4CPLUS_INFO(_logger, "InstrumentId=" << instrument.instrumentId << ", SuggestedBid=" << bidPrice << ", SuggestedAsk=" << askPrice
                            << ", MarketBid=" << instrument.bid1PriceOnMarket << ", MarketAsk=" << instrument.ask1PriceOnMarket
                                << ", priceAdjustment=" << priceAdjustment);
                    break;
                case Status::LongPosition:
                    if (position.longPosition <= position.shortPosition + _maxSpreadThreshold)
                    {
                        askPrice = min<int64_t>(position.averageLongPrice + _edge + priceAdjustment, instrument.upperLimit.load());
                        spread = max<int64_t>(getSpreadByAsk(askPrice) * _spreadRatio, _backoff);
                        bidPrice = max<int64_t>(askPrice - spread, instrument.lowerLimit.load());
                        instrument.suggestedBidPrice[_level] = bidPrice;
                        instrument.suggestedAskPrice[_level] = askPrice;
                        if (isTrade) LOG4CPLUS_INFO(_logger, "InstrumentId=" << instrument.instrumentId << ", SuggestedBid=" << bidPrice << ", SuggestedAsk=" << askPrice
                                << ", MarketBid=" << instrument.bid1PriceOnMarket << ", MarketAsk=" << instrument.ask1PriceOnMarket
                                << ", priceAdjustment=" << priceAdjustment);
                    }
                    else
                    {
                        askPrice = min<int64_t>(position.averageLongPrice + _edge + priceAdjustment, instrument.upperLimit.load());
                        spread = max<int64_t>(getSpreadByAsk(askPrice), _backoff);
                        bidPrice = max<int64_t>(askPrice - spread, instrument.lowerLimit.load());
                        instrument.suggestedBidPrice[_level] = bidPrice;
                        instrument.suggestedAskPrice[_level] = askPrice;
                        if (isTrade) LOG4CPLUS_INFO(_logger, "InstrumentId=" << instrument.instrumentId << ", SuggestedBid=" << bidPrice << ", SuggestedAsk=" << askPrice
                                << ", MarketBid=" << instrument.bid1PriceOnMarket << ", MarketAsk=" << instrument.ask1PriceOnMarket 
                                << ", priceAdjustment=" << priceAdjustment);
                    }
                    break;
                case Status::ShortPosition:
                    if (position.shortPosition <= position.longPosition + _maxSpreadThreshold)
                    {
                        bidPrice = max((int64_t)(position.averageShortPrice - _edge + priceAdjustment), instrument.lowerLimit.load());
                        spread = max<int64_t>(getSpreadByBid(bidPrice) * _spreadRatio, _backoff);
                        askPrice = min<int64_t>(bidPrice + spread, instrument.upperLimit.load());
                        instrument.suggestedBidPrice[_level] = bidPrice;
                        instrument.suggestedAskPrice[_level] = askPrice;
                        if (isTrade) LOG4CPLUS_INFO(_logger, "InstrumentId=" << instrument.instrumentId << ", SuggestedBid=" << bidPrice << ", SuggestedAsk=" << askPrice
                                << ", MarketBid=" << instrument.bid1PriceOnMarket << ", MarketAsk=" << instrument.ask1PriceOnMarket
                                << ", priceAdjustment=" << priceAdjustment);
                    }
                    else
                    {
                        bidPrice = max((int64_t)(position.averageShortPrice - _edge + priceAdjustment), instrument.lowerLimit.load());
                        spread = max<int64_t>(getSpreadByBid(bidPrice), _backoff);
                        askPrice = min(bidPrice + spread, instrument.upperLimit.load());
                        instrument.suggestedBidPrice[_level] = bidPrice;
                        instrument.suggestedAskPrice[_level] = askPrice;
                        if (isTrade) LOG4CPLUS_INFO(_logger, "InstrumentId=" << instrument.instrumentId << ", SuggestedBid=" << bidPrice << ", SuggestedAsk=" << askPrice
                                << ", MarketBid=" << instrument.bid1PriceOnMarket << ", MarketAsk=" << instrument.ask1PriceOnMarket
                                << ", priceAdjustment=" << priceAdjustment);
                    }
                    break;
                default:
                    break;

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


int DeltaAdjustedAveragePriceStrategy::getSpreadByBid(int bidPrice_)
{
    if (bidPrice_ < 100)
        return max((int)(bidPrice_ * 0.10), 3);
    else if (bidPrice_ < 300)
        return max((int)(bidPrice_ * 0.06), 6);
    else
        return max((int)(bidPrice_ * 0.04), 9);
}

int DeltaAdjustedAveragePriceStrategy::getSpreadByAsk(int askPrice_)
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
