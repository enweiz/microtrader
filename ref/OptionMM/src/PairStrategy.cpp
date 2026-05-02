/*************************************************************************
	> File Name: OptionMarketMakerSystem/PairStrategy.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 04:19:22 PM CST
 ************************************************************************/

#include<sstream>
#include "PairStrategy.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"

using namespace std;
using namespace date;
PairStrategy::PairStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, StrategyTypeId strategyTypeId_, bool isAlive_,
    StrategyStatus strategyStatus_, std::string const& parameters_, std::set<int> const& appliedInstruments_, std::string const& comments_, int level_,
    bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired_, MessagingService* pMessagingService_): 
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_,
        parameters_, appliedInstruments_, comments_, level_, isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
    setParameters(parameters_);
}

std::string PairStrategy::getParameters() const
{
    stringstream ss;
    ss << _strikeDistanceAllowed << INNER_LEVEL_1_DELIMINATOR << _mode << INNER_LEVEL_1_DELIMINATOR << _entryEdge;
    return ss.str();
}

void PairStrategy::setParameters(std::string const& parameters_)
{
    try
    {
        if (parameters_.empty()) return;
        auto values = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
        _strikeDistanceAllowed = stoi(values[0]);
        _mode = stoi(values[1]);
        _entryEdge = stoi(values[2]);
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

void PairStrategy::strategyMain()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (_mode != 0) return;
    int bestI = -1, bestJ = -1, best = -1, bestSide = -1;
    int l = _level;
    try
    {
        switch (_currentStatus)
        {
            case Ready:
                bestI = -1, bestJ = -1, best = -1, bestSide = -1;
                for (auto it1 = _appliedInstruments.begin(); it1 != _appliedInstruments.end(); it1++)
                {
                    for (auto it2 = _appliedInstruments.begin(); it2 != _appliedInstruments.end(); it2++)
                    {
                        int i = *it1, j = *it2;
                        int strikeDifference = instruments[j].strike - instruments[i].strike;
                        bool isQuoteOK1 = instruments[i].tradingStatus == InstrumentTradingStatus::Trading;
                        bool isQuoteOK2 = instruments[j].tradingStatus == InstrumentTradingStatus::Trading;
                        if (i != j && instruments[i].isCall == instruments[j].isCall && isQuoteOK1 && isQuoteOK2 &&
                            (strikeDifference < 0? -strikeDifference : strikeDifference) <= _strikeDistanceAllowed)
                        {
                            int shortPayoffI = -(int)instruments[i].theoreticalPrice + instruments[i].bid1PriceOnMarket;
                            int shortPayoffJ = - instruments[j].ask1PriceOnMarket + (int)instruments[j].theoreticalPrice;
                            int shortPayoff = shortPayoffI + shortPayoffJ;
                            int longPayoffI = (int)instruments[i].theoreticalPrice - instruments[i].ask1PriceOnMarket;
                            int longPayoffJ = instruments[j].bid1PriceOnMarket - (int)instruments[j].theoreticalPrice;
                            int longPayoff = longPayoffI + longPayoffJ;

                            if (longPayoff >= _entryEdge && longPayoff > best &&
                                instruments[i].bidSideTradesAllowed[l] > instruments[i].bidSideTraded[l] &&
                                isOrderFinished(instruments[i].bidSideStatus[l]) &&
                                instruments[j].askSideTradesAllowed[l] > instruments[j].askSideTraded[l] &&
                                isOrderFinished(instruments[j].askSideStatus[l]))
                            {
                                best = longPayoff;
                                if (longPayoffI >= longPayoffJ)
                                {
                                    bestI = i; 
                                    bestJ = j;
                                    bestSide = 0;
                                }
                                else
                                {
                                    bestI = j;
                                    bestJ = i;
                                    bestSide = 1;
                                }
                            }
                            if (shortPayoff >= _entryEdge && shortPayoff > best &&
                                instruments[j].bidSideTradesAllowed[l] > instruments[j].bidSideTraded[l] &&
                                isOrderFinished(instruments[j].bidSideStatus[l]) &&
                                instruments[i].askSideTradesAllowed[l] > instruments[i].askSideTraded[l] &&
                                isOrderFinished(instruments[i].askSideStatus[l]))
                            {
                                best = shortPayoff; 
                                if (shortPayoffI >= shortPayoffJ)
                                {
                                    bestI = i; 
                                    bestJ = j;
                                    bestSide = 1;
                                }
                                else
                                {
                                    bestI = j;
                                    bestJ = i;
                                    bestSide = 0;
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
                        << instruments[bestJ].expDate << "--> Edge[" << best << "]");
                    LOG4CPLUS_INFO(_logger, "准备开仓(1/2)：买" << instruments[bestI].instrumentId << "@" << instruments[bestI].ask1PriceOnMarket
                        << "元+卖" << instruments[bestJ].instrumentId << "@" << instruments[bestJ].bid1PriceOnMarket << "元！");
                    instruments[bestI].lots[l] = 1;
                    _isLong = true;
                    _currentStatus = IsOpeningLegOne;
                    _legOne = bestI;
                    _legTwo = bestJ;
                    OpenClose openClose = instruments[bestI].totalShortPosition >= 1 + MAX_OUTSTANDING_POSITION_THRESHOLD? CLOSE : OPEN;
                    _id1 = orderIdGenerator++;
                    sendOrder(bestI, instruments[bestI].ask1PriceOnMarket, 1, LONG_, openClose, instruments[bestI].exchangeId,
                        LIMIT, FOK, _id1);
                }
                else if (bestSide == 1)
                {
                    LOG4CPLUS_INFO(_logger, "开仓条件满足：卖" << instruments[bestI].strike << (instruments[bestI].isCall? "购" : "沽")
                        << instruments[bestI].expDate << "+买" << instruments[bestJ].strike << (instruments[bestJ].isCall? "购" : "沽")
                        << instruments[bestJ].expDate << "--> Edge[" << best << "]");
                    LOG4CPLUS_INFO(_logger, "准备开仓(1/2)：卖" << instruments[bestI].instrumentId << "@" << instruments[bestI].bid1PriceOnMarket
                        << "元+买" << instruments[bestJ].instrumentId << "@" << instruments[bestJ].ask1PriceOnMarket << "元！");
                    instruments[bestI].lots[l] = 1;
                    _isLong = false;
                    _currentStatus = IsOpeningLegOne;
                    _legOne = bestI;
                    _legTwo = bestJ;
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
                        LOG4CPLUS_INFO(_logger, "1/2FOK未成->" << order);
                        _currentStatus = Ready;
                    }
                    else if (order.orderStatus == FILLED)
                    {
                        LOG4CPLUS_INFO(_logger, "1/2FOK已成准备开仓(2/2)->" << order);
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
                if (_orderFeedsByInternalOrderId.find(_id2) != _orderFeedsByInternalOrderId.end())
                {
                    Order const& order = _orderFeedsByInternalOrderId[_id2];
                    // FOK未成会收到INSERT_FAILED
                    if (order.orderStatus == INSERT_FAILED)
                    {
                        LOG4CPLUS_INFO(_logger, "2/2FOK未成->" << order);
                        _currentStatus = LegOneFinished;
                    }
                    else if (order.orderStatus == FILLED)
                    {
                        LOG4CPLUS_INFO(_logger, "2/2FOK已成->" << order);
                        _currentStatus = Ready;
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

bool PairStrategy::isOrderFinished(OrderStatus orderStatus)
{
    return orderStatus == READY || orderStatus == FILLED || orderStatus == DELETED || orderStatus == PARTIAL_DELETED || orderStatus == INSERT_FAILED;
}
