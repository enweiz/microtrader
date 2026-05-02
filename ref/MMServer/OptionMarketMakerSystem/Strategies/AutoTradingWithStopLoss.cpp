/*************************************************************************
	> File Name: OptionMarketMakerSystem/AutoTradingWithStopLoss.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 04:19:22 PM CST
 ************************************************************************/

#include<sstream>

#include "AutoTradingWithStopLoss.h"
#include "../InstrumentManager.h"

using namespace std;

AutoTradingWithStopLoss::AutoTradingWithStopLoss(int id_, PriceSuggestor priceSuggester_, int portfolioId_, 
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired_,
        MessagingService* pMessagingService_ ):
            Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_, isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_) 
{
    setParameters(parameters_);
}

std::string AutoTradingWithStopLoss::getParameters() const
{
    stringstream ss;
    ss << _edgeThreshold << _delimeter
        << _stopLoss << _delimeter
        << _takeProfit << _delimeter
        << _stopLoss << _delimeter
        << _tradeVolume;
    return ss.str();

}
void AutoTradingWithStopLoss::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        getline(ss, value, _delimeter);
        _edgeThreshold = stoi(value);
        getline(ss, value, _delimeter);
        _stopLoss = stoi(value);
        getline(ss, value, _delimeter);
        _takeProfit = stoi(value);
        getline(ss, value, _delimeter);
        _tradeVolume = stoi(value);
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "读取参数(" << paramStr_  << ")时出错:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "读取参数时出错:无");
    }

    
    
}
void AutoTradingWithStopLoss::strategyMain()
{
    try
    {
        for (auto instrumentIndex : _appliedInstruments)
        {
            Instrument &instrument_ = InstrumentManager::getInstance().getInstruments()[instrumentIndex];
            auto trades = _tradeFeedByInstrument[instrumentIndex];
            auto &position = _positions[instrumentIndex];
            if (_orderFeedsByInternalOrderId.find(position.bidInternalOrderId) != _orderFeedsByInternalOrderId.end()) 
                position.bidOrderStatus = _orderFeedsByInternalOrderId[position.bidInternalOrderId].orderStatus;
            if (_orderFeedsByInternalOrderId.find(position.askInternalOrderId) != _orderFeedsByInternalOrderId.end()) 
                position.askOrderStatus = _orderFeedsByInternalOrderId[position.askInternalOrderId].orderStatus;
            while (!trades.empty())
            {
                Trade &trade = trades.front();
                if (trade.longShort == LONG_)
                {
                    position.averageLongPrice = (double)(trade.tradedPrice * trade.volumeTraded + position.averageLongPrice * position.longPosition) / (position.longPosition + trade.volumeTraded);
                    position.longPosition += trade.volumeTraded;
                    LOG4CPLUS_DEBUG(_logger, "New Long Trades, InstrumentId=" << instrument_.instrumentId << ",TradedPrice=" << trade.tradedPrice << ",TradedVolume=" << trade.volumeTraded << ",AverageLongPrice=" << position.averageLongPrice << ",longPosition=" << position.longPosition);
                }
                else if (trade.longShort == SHORT_)
                {
                    position.averageShortPrice = (double)(trade.tradedPrice * trade.volumeTraded + position.averageShortPrice * position.shortPosition) / (position.shortPosition + trade.volumeTraded);
                    position.shortPosition += trade.volumeTraded;
                    LOG4CPLUS_DEBUG(_logger, "New Short Trades, InstrumentId=" << instrument_.instrumentId << ",TradedPrice=" << trade.tradedPrice << ",TradedVolume=" << trade.volumeTraded << ",AverageShortPrice=" << position.averageShortPrice << ",shortPosition=" << position.shortPosition);
                }
                trades.pop();
            }

            // 如果有还未终结的订单，跳过本次循环
            if (!(isOrderComplete(position.bidOrderStatus) && isOrderComplete(position.askOrderStatus)))
                return;

            // 如果该合约没有仓位
            if (position.longPosition == position.shortPosition )
            {
                if (instrument_.bid1PriceOnMarket  >=  instrument_.theoreticalPrice + _edgeThreshold)
                {
                    int internalOrderId = orderIdGenerator++;
                    int orderPrice = instrument_.bid1PriceOnMarket;
                    if (sendOrder(instrumentIndex, instrument_.bid1PriceOnMarket, 1, SHORT_, OPEN, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.askInternalOrderId = internalOrderId;
                        position.askOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Open Short Order, Instrument ID=" << instrument_.instrumentId  
                                << ", Theoretical Price=" << instrument_.theoreticalPrice 
                                << ", Market Bid Price=" << instrument_.bid1PriceOnMarket << ", Own Suggested Ask=" << orderPrice);
                    }
                }
                else if (instrument_.ask1PriceOnMarket < instrument_.theoreticalPrice - _edgeThreshold)
                {
                    int internalOrderId = orderIdGenerator++;
                    int orderPrice = instrument_.ask1PriceOnMarket;
                    if (sendOrder(instrumentIndex, instrument_.ask1PriceOnMarket, 1, LONG_, OPEN, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.bidInternalOrderId = internalOrderId;
                        position.bidOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Open Long Order, Instrument ID=" <<instrument_.instrumentId 
                                << ", Theoretical Price=" << instrument_.theoreticalPrice <<", Market Ask Price=" 
                                << instrument_.ask1PriceOnMarket << ", Own Suggested Bid=" << orderPrice);
                    }
                }
                else
                {
                    // Do Nothing
                }
            }
            else if (position.longPosition > position.shortPosition)
            {
                if (instrument_.bid1PriceOnMarket >= _takeProfit + position.averageLongPrice)
                {
                    int internalOrderId = orderIdGenerator++;
                    int orderPrice = instrument_.bid1PriceOnMarket;
                    if (sendOrder(instrumentIndex, instrument_.bid1PriceOnMarket, 1, SHORT_, CLOSE, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.askInternalOrderId = internalOrderId;
                        position.askOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Take Profit, Instrument ID=" << instrument_.instrumentId 
                                << ", Theoretical Price=" << instrument_.theoreticalPrice << ", Market Bid Price="
                                << instrument_.bid1PriceOnMarket << ", Own Suggested Ask=" << orderPrice << ", averageLongPrice=" << position.averageLongPrice);
                    }
                }
                else if (instrument_.lastPriceOnMarket <= position.averageLongPrice - _stopLoss)
                {
                    int internalOrderId = orderIdGenerator++;
                    int orderPrice = instrument_.bid1PriceOnMarket;
                    if (sendOrder(instrumentIndex, instrument_.bid1PriceOnMarket, 1, SHORT_, CLOSE, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.askInternalOrderId = internalOrderId;
                        position.askOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Stop Loss, Instrument ID=" << instrument_.instrumentId  
                                << ", theoreticalPrice=" << instrument_.theoreticalPrice << ", marketBidPrice=" 
                                << instrument_.bid1PriceOnMarket << ", ownSuggestedAsk=" << orderPrice
                                << ", averageLongPrice=" << position.averageLongPrice << ", lastPrice=" << instrument_.lastPriceOnMarket);
                    }
                }
                else if (position.longPosition - position.shortPosition < _tradeVolume)
                {
                    if (instrument_.ask1PriceOnMarket  <=  instrument_.theoreticalPrice - _edgeThreshold)
                    {
                        int internalOrderId = orderIdGenerator++;
                        int orderPrice = instrument_.ask1PriceOnMarket;
                        if (sendOrder(instrumentIndex, instrument_.ask1PriceOnMarket, 1, LONG_, OPEN, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                        {
                            position.bidInternalOrderId = internalOrderId;
                            position.bidOrderStatus = PENDING_ADD;
                        }
                        LOG4CPLUS_DEBUG(_logger, "Open Long Order, Instrument ID=" << instrument_.instrumentId  
                                << ", Theoretical Price=" << instrument_.theoreticalPrice << ", Market Ask Price=" << instrument_.ask1PriceOnMarket 
                                << ", Own Suggested Bid=" << orderPrice);
                    }

                }
            }
            else if (position.longPosition < position.shortPosition)
            {
                if (instrument_.ask1PriceOnMarket <-_takeProfit + position.averageShortPrice)
                {
                    int internalOrderId = orderIdGenerator++;
                    if (sendOrder(instrumentIndex, instrument_.ask1PriceOnMarket, 1, LONG_, CLOSE, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.bidInternalOrderId = internalOrderId;
                        position.bidOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Take Profit, Instrument ID=" << instrument_.instrumentId  
                                << ", Theoretical Price=" << instrument_.theoreticalPrice << ", Market Ask Price=" 
                                << instrument_.ask1PriceOnMarket << ", Own Suggested Bid=" << instrument_.suggestedBidPrice[_level].value_or(-1)
                                << ", averageShortPrice=" << position.averageShortPrice);
                    }
                }
                else if (instrument_.lastPriceOnMarket >= position.averageShortPrice + _stopLoss)
                {
                    int internalOrderId = orderIdGenerator++;
                    if (sendOrder(instrumentIndex, instrument_.ask1PriceOnMarket, 1, LONG_, CLOSE, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                    {
                        position.bidInternalOrderId = internalOrderId;
                        position.bidOrderStatus = PENDING_ADD;
                        LOG4CPLUS_DEBUG(_logger, "Stop Loss, Instrument ID=" << instrument_.instrumentId 
                                << ", Theoretical Price=" << instrument_.theoreticalPrice 
                                << ", Market Ask Price=" << instrument_.ask1PriceOnMarket 
                                << ", Own Suggested Bid=" << instrument_.ask1PriceOnMarket 
                                << ", averageShortPrice=" << position.averageShortPrice << ", lastPrice=" << instrument_.lastPriceOnMarket);
                    }
                }
                else if (position.shortPosition - position.longPosition < _tradeVolume)
                {
                    if (instrument_.bid1PriceOnMarket  >=  instrument_.theoreticalPrice + _edgeThreshold)
                    {
                        int internalOrderId = orderIdGenerator++;
                        if (sendOrder(instrumentIndex, instrument_.ask1PriceOnMarket, 1, SHORT_, OPEN, instrument_.exchangeId, LIMIT,FOK, internalOrderId))
                        {
                            position.askInternalOrderId = internalOrderId;
                            position.askOrderStatus = PENDING_ADD;
                            LOG4CPLUS_DEBUG(_logger, "Open Short Order, Instrument ID=" << instrument_.instrumentId  
                                    << ", Theoretical Price=" << instrument_.theoreticalPrice 
                                    << ", Market Bid Price=" << instrument_.bid1PriceOnMarket << ", Own Suggested Ask=" << instrument_.suggestedAskPrice[_level].value_or(-1));
                        }
                    }
                }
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


bool AutoTradingWithStopLoss::isOrderComplete(OrderStatus orderStatus_)
{
    return (orderStatus_ == READY || orderStatus_ == FILLED || orderStatus_ == DELETED || orderStatus_ == PARTIAL_DELETED || orderStatus_ == INSERT_FAILED);
}
