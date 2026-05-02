/*************************************************************************
	> File Name: OptionMarketMakerSystem/ButterflyStrategy.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 04:19:22 PM CST
 ************************************************************************/

#include<sstream>
#include <chrono>
#include <thread>
#include "ButterflyStrategy.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"

using namespace std;
using namespace date;

ButterflyStrategy::ButterflyStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, StrategyTypeId strategyTypeId_, bool isAlive_,
    StrategyStatus strategyStatus_, std::string const& parameters_, std::set<int> const& appliedInstruments_, std::string const& comments_, int level_,
    bool isQuoting_, bool useQuoteService_, bool isQuoteDeleteRequired_, MessagingService* pMessagingService_): Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_,
        parameters_, appliedInstruments_, comments_, level_, isQuoting_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
    setParameters(parameters_);
}

std::string ButterflyStrategy::getParameters() const
{
    stringstream ss;
    ss << _strikeDistanceAllowed << INNER_LEVEL_1_DELIMINATOR << _mode << INNER_LEVEL_1_DELIMINATOR << _entryEdge << INNER_LEVEL_1_DELIMINATOR << _isStopNetOpen;
    return ss.str();
}

void ButterflyStrategy::setParameters(std::string const& parameters_)
{
    try
    {
        if (parameters_.empty()) return;
        auto values = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
        if (values.size() > 0) 
            _strikeDistanceAllowed = stoi(values[0]);
        else
            LOG4CPLUS_WARN(_logger, "参数数量不足，只有0个参数, 其余参数使用默认值。Parameter String: " << parameters_);
        if (values.size() > 1) 
            _mode = stoi(values[1]);
        else
            LOG4CPLUS_WARN(_logger, "参数数量不足，只有1个参数, 其余参数使用默认值。Parameter String: " << parameters_);
        if (values.size() > 2) 
            _entryEdge = stoi(values[2]);
        else
            LOG4CPLUS_WARN(_logger, "参数数量不足，只有2个参数, 其余参数使用默认值。Parameter String: " << parameters_);
        if (values.size() > 3) 
            _isStopNetOpen = stoi(values[3]);
        else
            LOG4CPLUS_WARN(_logger, "参数数量不足，只有3个参数, 其余参数使用默认值。Parameter String: " << parameters_);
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

void ButterflyStrategy::strategyMain()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (_mode != 0) return;
    int bestI = -1, bestJ = -1, bestK = -1, best = -1, bestSide = -1;
    int l = _level;
    try
    {
        while (true)
        {
            switch (_currentStatus)
            {
                case Ready:
                    bestI = -1, bestJ = -1, bestK = -1, best = -1, bestSide = -1;
                    for (auto it1 = _appliedInstruments.begin(); it1 != _appliedInstruments.end(); it1++)
                    {
                        for (auto it2 = _appliedInstruments.begin(); it2 != _appliedInstruments.end(); it2++)
                        {
                            for (auto it3 = _appliedInstruments.begin(); it3 != _appliedInstruments.end(); it3++)
                            {
                                int i = *it1, j = *it2, k = *it3;
                                int strikeDifference1 = instruments[j].strike - instruments[i].strike;
                                int strikeDifference2 = instruments[k].strike - instruments[j].strike;
                                bool isQuoteOK1 = instruments[i].tradingStatus == InstrumentTradingStatus::Trading;
                                bool isQuoteOK2 = instruments[j].tradingStatus == InstrumentTradingStatus::Trading;
                                bool isQuoteOK3 = instruments[k].tradingStatus == InstrumentTradingStatus::Trading;
                                if (instruments[i].expDate == instruments[j].expDate && instruments[j].expDate == instruments[k].expDate
                                        && instruments[i].isCall == instruments[j].isCall && instruments[j].isCall == instruments[k].isCall 
                                        && isQuoteOK1 && isQuoteOK2 && isQuoteOK3 && strikeDifference1 == strikeDifference2
                                        && strikeDifference1 > 0  &&  strikeDifference1 <= _strikeDistanceAllowed)
                                {
                                    int shortPayoff = + instruments[i].bid1PriceOnMarket - (int)instruments[i].theoreticalPrice 
                                        - instruments[j].ask1PriceOnMarket + (int)instruments[j].theoreticalPrice
                                        - instruments[j].ask1PriceOnMarket + (int)instruments[j].theoreticalPrice
                                        + instruments[k].bid1PriceOnMarket - (int)instruments[k].theoreticalPrice; 
                                    int longPayoff = - instruments[i].ask1PriceOnMarket + (int)instruments[i].theoreticalPrice 
                                        + instruments[j].bid1PriceOnMarket - (int)instruments[j].theoreticalPrice
                                        + instruments[j].bid1PriceOnMarket - (int)instruments[j].theoreticalPrice
                                        - instruments[k].ask1PriceOnMarket + (int)instruments[k].theoreticalPrice;
                                    int netLongPositionChange = 0;

                                    if (instruments[i].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                                        ++netLongPositionChange;
                                    else
                                        --netLongPositionChange;
                                    if (instruments[j].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 2)
                                        netLongPositionChange += 2;
                                    else
                                        netLongPositionChange -= 2;
                                    if (instruments[k].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                                        ++netLongPositionChange;
                                    else
                                        --netLongPositionChange;

                                    int netShortPositionChange = 0;
                                    if (instruments[i].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                                        ++netShortPositionChange;
                                    else
                                        --netShortPositionChange;
                                    if (instruments[j].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 2)
                                        netShortPositionChange += 2;
                                    else
                                        netShortPositionChange -= 2;
                                    if (instruments[k].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                                        ++netShortPositionChange;
                                    else
                                        --netShortPositionChange;

                                    if (longPayoff >= _entryEdge && longPayoff > best &&
                                            instruments[i].bidSideTradesAllowed[l] > instruments[i].bidSideTraded[l] &&
                                            isOrderFinished(instruments[i].bidSideStatus[l]) &&
                                            instruments[j].askSideTradesAllowed[l] > instruments[j].askSideTraded[l] &&
                                            isOrderFinished(instruments[j].askSideStatus[l]) &&
                                            instruments[k].bidSideTradesAllowed[l] > instruments[k].bidSideTraded[l] &&
                                            isOrderFinished(instruments[k].bidSideStatus[l]) &&
                                            (!_isStopNetOpen || (_isStopNetOpen && netLongPositionChange <= 0)))
                                    {
                                        best = longPayoff;
                                        bestI = i; 
                                        bestJ = j;
                                        bestK = k;
                                        bestSide = 0;
                                    }
                                    if (shortPayoff >= _entryEdge && shortPayoff > best &&
                                            instruments[i].askSideTradesAllowed[l] > instruments[i].askSideTraded[l] &&
                                            isOrderFinished(instruments[j].askSideStatus[l]) &&
                                            instruments[j].bidSideTradesAllowed[l] > instruments[j].bidSideTraded[l] &&
                                            isOrderFinished(instruments[j].bidSideStatus[l]) &&
                                            instruments[k].askSideTradesAllowed[l] > instruments[k].askSideTraded[l] &&
                                            isOrderFinished(instruments[i].askSideStatus[l]) &&
                                            (!_isStopNetOpen || (_isStopNetOpen && netShortPositionChange <= 0)))
                                    {
                                        best = shortPayoff; 
                                        bestI = i; 
                                        bestJ = j;
                                        bestK = k;
                                        bestSide = 1;
                                    }
                                }
                            }
                        }
                    }
                    if (best <= 0) return;
                    if (bestSide == 0)
                    {
                        LOG4CPLUS_INFO(_logger, "开仓条件满足：买" << instruments[bestI].strike << (instruments[bestI].isCall? "购" : "沽")
                                << instruments[bestI].expDate << "+卖" << instruments[bestJ].strike << (instruments[bestJ].isCall? "购" : "沽")
                                << instruments[bestJ].expDate << "+买" << instruments[bestK].strike << (instruments[bestK].isCall? "购" : "沽")
                                << instruments[bestK].expDate << "--> Edge[" << best << "]");
                        LOG4CPLUS_INFO(_logger, "准备开仓(1/4)：买" << instruments[bestI].instrumentId << "@" << instruments[bestI].ask1PriceOnMarket
                                << "元+卖" << instruments[bestJ].instrumentId << "@" << instruments[bestJ].bid1PriceOnMarket
                                << "元+买" << instruments[bestK].instrumentId << "@" << instruments[bestK].ask1PriceOnMarket << "元！");
                        instruments[bestI].lots[l] = 1;
                        _isLong = true;
                        _currentStatus = IsOpeningLegOne;
                        _legOne = bestI;
                        _legTwo = bestJ;
                        _legThree = bestJ;
                        _legFour = bestK;
                        OpenClose openClose = instruments[bestI].totalShortPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                        _id1 = orderIdGenerator++;
                        sendOrder(bestI, instruments[bestI].ask1PriceOnMarket, 1, LONG_, openClose, instruments[bestI].exchangeId,
                                LIMIT, FOK, _id1);
                    }
                    else if (bestSide == 1)
                    {
                        LOG4CPLUS_INFO(_logger, "开仓条件满足：卖" << instruments[bestI].strike << (instruments[bestI].isCall? "购" : "沽")
                                << instruments[bestI].expDate << "+买2x" << instruments[bestJ].strike << (instruments[bestJ].isCall? "购" : "沽")
                                << instruments[bestI].expDate << "+卖" << instruments[bestK].strike << (instruments[bestK].isCall? "购" : "沽")
                                << instruments[bestJ].expDate << "--> Edge[" << best << "]");
                        LOG4CPLUS_INFO(_logger, "准备开仓(1/4)：卖" << instruments[bestI].instrumentId << "@" << instruments[bestI].bid1PriceOnMarket
                                << "元+买" << instruments[bestJ].instrumentId << "@" << instruments[bestJ].ask1PriceOnMarket
                                << "元+卖" << instruments[bestK].instrumentId << "@" << instruments[bestJ].bid1PriceOnMarket << "元！");
                        instruments[bestI].lots[l] = 1;
                        _isLong = false;
                        _currentStatus = IsOpeningLegOne;
                        _legOne = bestI;
                        _legTwo = bestJ;
                        _legThree = bestJ;
                        _legFour = bestK;
                        OpenClose openClose = instruments[bestI].totalLongPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                        _id1 = orderIdGenerator++;
                        sendOrder(bestI, instruments[bestI].bid1PriceOnMarket, 1, SHORT_, openClose, instruments[bestI].exchangeId,
                                LIMIT, FOK, _id1);
                    }
                    else
                    {
                        LOG4CPLUS_ERROR(_logger, "FATAL ERROR!");
                    }
                    break;
                case LegOneFinished:
                case IsOpeningLegOne:
                    if (_orderFeedsByInternalOrderId.find(_id1) != _orderFeedsByInternalOrderId.end())
                    {
                        Order const& order = _orderFeedsByInternalOrderId[_id1];
                        // FOK未成会收到INSERT_FAILED
                        if (order.orderStatus == INSERT_FAILED)
                        {
                            LOG4CPLUS_INFO(_logger, "1/4FOK未成->" << order);
                            _currentStatus = Ready;
                        }
                        else if (order.orderStatus == FILLED)
                        {
                            LOG4CPLUS_INFO(_logger, "1/4FOK已成准备开仓(2/4)->" << order);
                            if (_isLong)
                            {
                                OpenClose openClose = instruments[_legTwo].totalLongPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id2 = orderIdGenerator++;
                                sendOrder(_legTwo, instruments[_legTwo].bid1PriceOnMarket, 1, SHORT_, openClose, instruments[_legTwo].exchangeId,
                                        LIMIT, FOK, _id2);
                                _currentStatus = IsOpeningLegTwo;
                            }
                            else
                            {
                                OpenClose openClose = instruments[_legTwo].totalShortPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id2 = orderIdGenerator++;
                                sendOrder(_legTwo, instruments[_legTwo].ask1PriceOnMarket, 1, LONG_, openClose, instruments[_legTwo].exchangeId,
                                        LIMIT, FOK, _id2);
                                _currentStatus = IsOpeningLegTwo;
                            }
                        }
                        else
                        {
                            // TODO: 是否出错？
                            LOG4CPLUS_ERROR(_logger, "忽略回报：" << order);
                        }
                    }
                    break;
                case IsOpeningLegTwo:
                case LegTwoFinished:
                    if (_orderFeedsByInternalOrderId.find(_id2) != _orderFeedsByInternalOrderId.end())
                    {
                        Order const& order = _orderFeedsByInternalOrderId[_id2];
                        // FOK未成会收到INSERT_FAILED
                        if (order.orderStatus == INSERT_FAILED)
                        {
                            LOG4CPLUS_INFO(_logger, "2/4FOK未成->" << order);
                            _currentStatus = LegOneFinished;
                        }
                        else if (order.orderStatus == FILLED)
                        {
                            LOG4CPLUS_INFO(_logger, "2/4FOK已成准备开仓(3/4)->" << order);
                            if (_isLong)
                            {
                                OpenClose openClose = instruments[_legThree].totalLongPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id3 = orderIdGenerator++;
                                sendOrder(_legThree, instruments[_legThree].bid1PriceOnMarket, 1, SHORT_, openClose, instruments[_legThree].exchangeId,
                                        LIMIT, FOK, _id3);
                                _currentStatus = IsOpeningLegThree;
                            }
                            else
                            {
                                OpenClose openClose = instruments[_legThree].totalShortPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id3 = orderIdGenerator++;
                                sendOrder(_legThree, instruments[_legThree].ask1PriceOnMarket, 1, LONG_, openClose, instruments[_legThree].exchangeId,
                                        LIMIT, FOK, _id3);
                                _currentStatus = IsOpeningLegThree;
                            }
                        }
                        else
                        {
                            // TODO：是否出错？
                            LOG4CPLUS_ERROR(_logger, "忽略回报：" << order);
                        }
                    }
                    break;
                case IsOpeningLegThree:
                case LegThreeFinished:
                    if (_orderFeedsByInternalOrderId.find(_id3) != _orderFeedsByInternalOrderId.end())
                    {
                        Order const& order = _orderFeedsByInternalOrderId[_id3];
                        // FOK未成会收到INSERT_FAILED
                        if (order.orderStatus == INSERT_FAILED)
                        {
                            LOG4CPLUS_INFO(_logger, "3/4FOK未成->" << order);
                            _currentStatus = LegTwoFinished;
                        }
                        else if (order.orderStatus == FILLED)
                        {
                            LOG4CPLUS_INFO(_logger, "3/4FOK已成准备开仓(4/4)->" << order);
                            if (_isLong)
                            {
                                OpenClose openClose = instruments[_legFour].totalLongPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id4 = orderIdGenerator++;
                                sendOrder(_legFour, instruments[_legFour].ask1PriceOnMarket, 1, LONG_, openClose, instruments[_legFour].exchangeId,
                                        LIMIT, FOK, _id4);
                                _currentStatus = IsOpeningLegFour;
                            }
                            else
                            {
                                OpenClose openClose = instruments[_legFour].totalShortPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                                _id4 = orderIdGenerator++;
                                sendOrder(_legFour, instruments[_legFour].bid1PriceOnMarket, 1, SHORT_, openClose, instruments[_legFour].exchangeId,
                                        LIMIT, FOK, _id4);
                                _currentStatus = IsOpeningLegFour;
                            }
                        }
                        else
                        {
                            // TODO：是否出错？
                            LOG4CPLUS_ERROR(_logger, "忽略回报：" << order);
                        }
                    }
                    break;
                case IsOpeningLegFour:
                    if (_orderFeedsByInternalOrderId.find(_id4) != _orderFeedsByInternalOrderId.end())
                    {
                        Order const& order = _orderFeedsByInternalOrderId[_id4];
                        // FOK未成会收到INSERT_FAILED
                        if (order.orderStatus == INSERT_FAILED)
                        {
                            LOG4CPLUS_INFO(_logger, "4/4FOK未成->" << order);
                            _currentStatus = LegThreeFinished;
                        }
                        else if (order.orderStatus == FILLED)
                        {
                            LOG4CPLUS_INFO(_logger, "4/4FOK已成->" << order);
                            _currentStatus = Ready;
                            return;
                        }
                        else
                        {
                            // TODO：是否出错？
                            LOG4CPLUS_ERROR(_logger, "忽略回报：" << order);
                        }
                    }
                    break;
                default:
                    break;
            }
            this_thread::sleep_for(chrono::microseconds(100));
            processOrders();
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

bool ButterflyStrategy::isOrderFinished(OrderStatus orderStatus)
{
    return orderStatus == READY || orderStatus == FILLED || orderStatus == DELETED || orderStatus == PARTIAL_DELETED || orderStatus == INSERT_FAILED;
}
