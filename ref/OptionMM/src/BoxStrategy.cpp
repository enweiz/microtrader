/*************************************************************************
	> File Name: OptionMarketMakerSystem/BoxStrategy.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 04:19:22 PM CST
 ************************************************************************/

#include<sstream>
#include "BoxStrategy.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"
#include "OrderService.h"
#include "OptionPricingUtility.h"

#include <chrono>
#include <thread>
#include <algorithm>

using namespace std;
using namespace date;

BoxStrategy::BoxStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, StrategyTypeId strategyTypeId_, bool isAlive_,
    StrategyStatus strategyStatus_, std::string const& parameters_, std::set<int> const& appliedInstruments_, std::string const& comments_, int level_,
    bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired_, MessagingService* pMessagingService_): 
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_,
        parameters_, appliedInstruments_, comments_, level_, isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
    setParameters(parameters_);
}

std::string BoxStrategy::getParameters() const
{
    stringstream ss;
    ss << _strikeDistanceAllowed << INNER_LEVEL_1_DELIMINATOR << _mode << INNER_LEVEL_1_DELIMINATOR << _entryEdgeRate << INNER_LEVEL_1_DELIMINATOR << _isStopNetOpen;
    return ss.str();
}

void BoxStrategy::setParameters(std::string const& parameters_)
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
            _entryEdgeRate = stoi(values[2]);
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

void BoxStrategy::strategyMain()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (_mode != 0) return;
    try
    {
        if (all_of(_combination.legs.begin(), _combination.legs.end(), [](Leg const& leg){return leg.status == TradeStatesMachine::Ready || leg.status == TradeStatesMachine::Filled;}))
        {
            for (auto & leg : _combination.legs)
            {
                leg.instrument = nullptr;
                leg.price = -1;
            }
            _combination.edge = -1;
            _combination.invested = -1;
            _combination.timeToExpiry = -1;
            for (auto it1 = _appliedInstruments.begin(); it1 != _appliedInstruments.end(); it1++)
            {
                for (auto it2 = _appliedInstruments.begin(); it2 != _appliedInstruments.end(); it2++)
                {
                    int i = *it1, k = *it2;
                    int j = instruments[instruments[i].callPutMapIndex].instrumentIndex;
                    int l = instruments[instruments[k].callPutMapIndex].instrumentIndex;
                    bool isQuoteOK1 = instruments[i].tradingStatus == InstrumentTradingStatus::Trading;
                    bool isQuoteOK2 = instruments[j].tradingStatus == InstrumentTradingStatus::Trading;
                    bool isQuoteOK3 = instruments[k].tradingStatus == InstrumentTradingStatus::Trading;
                    bool isQuoteOK4 = instruments[l].tradingStatus == InstrumentTradingStatus::Trading;
                    if (instruments[i].expDate == instruments[k].expDate
                            && instruments[i].isCall == CALL 
                            && instruments[k].isCall == CALL 
                            && instruments[i].strike < instruments[k].strike
                            && isQuoteOK1 && isQuoteOK2 && isQuoteOK3 && isQuoteOK4)
                    {
                        double timeT = OptionPricingUtility::getT(instruments[i]);
                        int shortPayoff = + instruments[i].bid1PriceOnMarket
                            - instruments[j].ask1PriceOnMarket
                            - instruments[k].ask1PriceOnMarket
                            + instruments[l].bid1PriceOnMarket
                            + instruments[i].strike
                            - instruments[k].strike; 
                        double shortInvested = investedValue(instruments[i], SHORT_)
                            + investedValue(instruments[j], LONG_)
                            + investedValue(instruments[k], LONG_)
                            + investedValue(instruments[l], SHORT_);
                        int longPayoff = - instruments[i].ask1PriceOnMarket 
                            + instruments[j].bid1PriceOnMarket
                            + instruments[k].bid1PriceOnMarket
                            - instruments[l].ask1PriceOnMarket
                            - instruments[i].strike
                            + instruments[k].strike;
                        double longInvested = investedValue(instruments[i], LONG_)
                            + investedValue(instruments[j], SHORT_)
                            + investedValue(instruments[k], SHORT_)
                            + investedValue(instruments[l], LONG_);
                        int netLongPositionChange = 0;
                        if (instruments[i].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netLongPositionChange;
                        else
                            --netLongPositionChange;
                        if (instruments[j].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netLongPositionChange;
                        else
                            --netLongPositionChange;
                        if (instruments[k].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netLongPositionChange;
                        else
                            --netLongPositionChange;
                        if (instruments[l].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netLongPositionChange;
                        else
                            --netLongPositionChange;

                        int netShortPositionChange = 0;
                        if (instruments[i].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netShortPositionChange;
                        else
                            --netShortPositionChange;
                        if (instruments[j].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netShortPositionChange;
                        else
                            --netShortPositionChange;
                        if (instruments[k].totalShortPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netShortPositionChange;
                        else
                            --netShortPositionChange;
                        if (instruments[l].totalLongPosition < MAX_OUTSTANDING_POSITION_THRESHOLD + 1)
                            ++netShortPositionChange;
                        else
                            --netShortPositionChange;

                        if (longPayoff * 1000 >= _entryEdgeRate *timeT * longInvested && 
                                longPayoff * 1000 > _combination.edge * timeT * longInvested &&
                                instruments[i].bidSideTradesAllowed[_level] > instruments[i].bidSideTraded[_level] &&
                                isOrderFinished(instruments[i].bidSideStatus[_level]) &&
                                instruments[j].askSideTradesAllowed[_level] > instruments[j].askSideTraded[_level] &&
                                isOrderFinished(instruments[i].askSideStatus[_level]) &&
                                instruments[k].askSideTradesAllowed[_level] > instruments[k].askSideTraded[_level] &&
                                isOrderFinished(instruments[k].askSideStatus[_level]) &&
                                instruments[l].bidSideTradesAllowed[_level] > instruments[l].bidSideTraded[_level] &&
                                isOrderFinished(instruments[l].bidSideStatus[_level]) &&
                                (!_isStopNetOpen || (_isStopNetOpen && netLongPositionChange <= -4)))
                        {
                            _combination.edge = (double)longPayoff * 1000 / longInvested / timeT; 
                            _combination.invested = longInvested; 
                            _combination.timeToExpiry = timeT; 
                            _combination.netPositionChange = netLongPositionChange; 
                            _combination.legs[0].instrument = &instruments[i];
                            _combination.legs[1].instrument = &instruments[j];
                            _combination.legs[2].instrument = &instruments[k];
                            _combination.legs[3].instrument = &instruments[l];
                            _combination.legs[0].longShort = LONG_;
                            _combination.legs[1].longShort = SHORT_;
                            _combination.legs[2].longShort = SHORT_;
                            _combination.legs[3].longShort = LONG_;
                            LOG4CPLUS_DEBUG(_logger, "longPayOff=" << longPayoff << ", longInvested=" << longInvested << ", T=" << _combination.timeToExpiry
                                    << ", best=" << _combination.edge << ", entryEdgeRate=" << _entryEdgeRate);
                        }
                        if (shortPayoff * 1000 >= _entryEdgeRate * timeT * shortInvested && 
                                shortPayoff * 1000 > _combination.edge * timeT * shortInvested &&
                                instruments[i].askSideTradesAllowed[_level] > instruments[i].askSideTraded[_level] &&
                                isOrderFinished(instruments[i].askSideStatus[_level]) &&
                                instruments[j].bidSideTradesAllowed[_level] > instruments[j].bidSideTraded[_level] &&
                                isOrderFinished(instruments[j].bidSideStatus[_level]) &&
                                instruments[k].bidSideTradesAllowed[_level] > instruments[k].bidSideTraded[_level] &&
                                isOrderFinished(instruments[k].bidSideStatus[_level]) &&
                                instruments[l].askSideTradesAllowed[_level] > instruments[l].askSideTraded[_level] &&
                                isOrderFinished(instruments[l].askSideStatus[_level]) &&
                                (!_isStopNetOpen || (_isStopNetOpen && netShortPositionChange <= -4)))
                        {
                            _combination.edge = (double)shortPayoff * 1000 / shortInvested / timeT; 
                            _combination.invested = shortInvested; 
                            _combination.timeToExpiry = timeT; 
                            _combination.netPositionChange = netShortPositionChange; 
                            _combination.legs[0].instrument = &instruments[i];
                            _combination.legs[1].instrument = &instruments[j];
                            _combination.legs[2].instrument = &instruments[k];
                            _combination.legs[3].instrument = &instruments[l];
                            _combination.legs[0].longShort = SHORT_;
                            _combination.legs[1].longShort = LONG_;
                            _combination.legs[2].longShort = LONG_;
                            _combination.legs[3].longShort = SHORT_;
                            LOG4CPLUS_DEBUG(_logger, "shortPayOff=" << shortPayoff << ", shortInvested=" << shortInvested << ", T=" << _combination.timeToExpiry
                                    << ", best=" << _combination.edge << ", entryEdgeRate=" << _entryEdgeRate);
                        }
                    }
                }
            }
            if (_combination.edge <= 0) return;
            else
            {
                int payoff = 0;
                int invested = 0;
                stringstream ss;
                for (auto & leg : _combination.legs)
                {
                    auto& instrument = *(leg.instrument);
                    ss << "InstrumentId=" << instrument.instrumentId << "|"; 
                    switch(leg.longShort)
                    {
                        case LONG_:
                            payoff -= instrument.ask1PriceOnMarket;
                            leg.price = instrument.ask1PriceOnMarket;
                            ss << "LongShort=L" << "|"; 
                            break;
                        case SHORT_:
                            payoff += instrument.bid1PriceOnMarket;
                            leg.price = instrument.bid1PriceOnMarket;
                            ss << "LongShort=S" << "|"; 
                            break;
                        default:
                            LOG4CPLUS_ERROR(_logger, "买卖方向未知...");
                            return;
                    }
                    ss << "Price=" << leg.price << "\n"; 
                    invested += investedValue(instrument, leg.longShort);
                }
                payoff += (_combination.legs[0].longShort == LONG_ ? -1 : 1) * 
                    (_combination.legs[0].instrument->strike - _combination.legs[2].instrument->strike);
                LOG4CPLUS_INFO(_logger, "组合信息" << ss.str());
                if (payoff * 1000 < _entryEdgeRate * _combination.timeToExpiry * invested) 
                {
                    LOG4CPLUS_INFO(_logger , "开仓条件已失效: longPayoff/(timeT * longInvested) = " << payoff/(_combination.timeToExpiry * invested) 
                            << " < entryEdgeRate/1000 = " << (double)_entryEdgeRate / 1000 << ". Payoff=" << payoff << ", Invested=" <<  invested
                            << ", T=" << _combination.timeToExpiry);
                    return;
                }
            }
            stringstream ss;
            int legNum = 0;
            for (auto &leg : _combination.legs)
            {
                if (leg.instrument->tradingStatus != InstrumentTradingStatus::Trading)
                {
                    LOG4CPLUS_INFO(_logger, "合约" << leg.instrument->instrumentId << "不在交易状态.");
                    continue;
                }

                leg.instrument->lots[_level] = 1;
                OpenClose openClose;
                int price;
                switch (leg.longShort)
                {
                    case LONG_:
                        ss << "买" << '@' << leg.instrument->ask1PriceOnMarket;
                        price = leg.instrument->ask1PriceOnMarket;
                        openClose = (leg.instrument->todayShortPosition >= (1 + MAX_OUTSTANDING_POSITION_THRESHOLD)) ? 
                            CLOSE_TODAY : (leg.instrument->totalShortPosition >= (1 + MAX_OUTSTANDING_POSITION_THRESHOLD)? CLOSE : OPEN);
                        break;
                    case SHORT_:
                        ss << "卖" << '@' << leg.instrument->bid1PriceOnMarket;
                        price = leg.instrument->bid1PriceOnMarket;
                        openClose = (leg.instrument->todayLongPosition >= (1 + MAX_OUTSTANDING_POSITION_THRESHOLD)) ? 
                            CLOSE_TODAY : (leg.instrument->totalLongPosition >= (1 + MAX_OUTSTANDING_POSITION_THRESHOLD)? CLOSE : OPEN);
                        break;
                    default:
                        LOG4CPLUS_ERROR(_logger, "策略第" <<legNum << "腿下单未指定方向...");
                        return;
                }
                ss << "Strike" << leg.instrument->strike 
                    << "ExpDate" << (leg.instrument->isCall? "购" : "沽") << leg.instrument->expDate;
                LOG4CPLUS_INFO(_logger, ss.str());
                leg.internalOrderId = orderIdGenerator++;
                sendOrder(leg.instrument->instrumentIndex, price, 1, leg.longShort, openClose, leg.instrument->exchangeId,
                        LIMIT, FOK, leg.internalOrderId);
                leg.status = TradeStatesMachine::PendingAdd;
                ++legNum;
            }
        }
        else
        {
            int legNum = 0;
            for (auto & leg : _combination.legs)
            {
                switch(leg.status)
                {
                    case TradeStatesMachine::Ready:
                    case TradeStatesMachine::Filled:
                        continue;
                    default:
                        break;
                }
                if (_orderFeedsByInternalOrderId.find(leg.internalOrderId) != _orderFeedsByInternalOrderId.end())
                {
                    Order order = _orderFeedsByInternalOrderId[leg.internalOrderId];
                    // 根网FOK未成会收到INSERT_FAILED
                    switch (order.orderStatus)
                    {
                        case INSERT_FAILED:
                            if (leg.instrument->tradingStatus != InstrumentTradingStatus::Trading)
                            {
                                LOG4CPLUS_INFO(_logger, "合约" << leg.instrument->instrumentId << "不在交易状态.");
                                return;
                            }
                            LOG4CPLUS_INFO(_logger, "Leg" << legNum << "未成->" << order);
                            //使用旧的Order发单，但必须更新内部订单号
                            if (leg.instrument->platformService->getPlatformId() == ROOTNET)
                            {
                                order.orderPrice = order.longShort == LONG_ ? 
                                    max((int64_t)order.orderPrice + 1, leg.instrument->ask1PriceOnMarket.load()) : min((int64_t)order.orderPrice - 1, leg.instrument->bid1PriceOnMarket.load());
                            }
                            order.internalOrderId = orderIdGenerator++;
                            leg.internalOrderId = order.internalOrderId;
                            sendOrder(leg.instrument->instrumentIndex, order.orderPrice, order.volumeOriginalTotal, order.longShort, order.openClose, order.exchangeId,
                                    order.orderType, order.matchCondition, order.internalOrderId);
                            break;
                        case DELETED:
                            if (leg.instrument->tradingStatus != InstrumentTradingStatus::Trading)
                            {
                                LOG4CPLUS_INFO(_logger, "合约" << leg.instrument->instrumentId << "不在交易状态.");
                                return;
                            }
                            LOG4CPLUS_INFO(_logger, "Leg" << legNum << "未成->" << order);
                            //使用旧的Order发单，但必须更新内部订单号
                            order.internalOrderId = orderIdGenerator++;
                            leg.internalOrderId = order.internalOrderId;
                            //如果未成交，better价格重新发单
                            order.orderPrice = order.longShort == LONG_ ? 
                                max((int64_t)order.orderPrice + 1, leg.instrument->ask1PriceOnMarket.load()): min((int64_t)order.orderPrice - 1, leg.instrument->bid1PriceOnMarket.load());
                            sendOrder(leg.instrument->instrumentIndex, order.orderPrice, order.volumeOriginalTotal, order.longShort, order.openClose, order.exchangeId,
                                    order.orderType, order.matchCondition, order.internalOrderId);
                            break;
                        case FILLED:
                            LOG4CPLUS_INFO(_logger, "Leg" << legNum << "已成->" << order);
                            leg.status = TradeStatesMachine::Filled;
                            break;
                        case PENDING_ADD:
                            break;
                        default:
                            LOG4CPLUS_ERROR(_logger, "Leg" << legNum << "的状态未知:" << order.orderStatus << ", Leg:" << leg.toString());
                            break;
                    }
                }
                ++legNum;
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

bool BoxStrategy::isOrderFinished(OrderStatus orderStatus)
{
    return orderStatus == READY || orderStatus == FILLED || orderStatus == DELETED || orderStatus == PARTIAL_DELETED || orderStatus == INSERT_FAILED;
}

/*double BoxStrategy::investedValue(Instrument const& instrument_, LongShort longShort_)
{
    Instrument const& underlying = InstrumentManager::getInstance().getInstruments()[hashInstrumentId(instrument_.underlyingId)];
    if (instrument_.isCall == CALL)
    {
        if (longShort_ == LONG_)
        {
            return longShort_ == LONG_ ? instrument_.ask1PriceOnMarket : instrument_.bid1PriceOnMarket;
        }
        else if (longShort_ == SHORT_)
        {
            int outOfMoney = underlying.preclosePrice * 10 > instrument_.strike ? 0 : instrument_.strike - underlying.preclosePrice * 10; 
            return instrument_.presettlePrice + max(0.12 * underlying.preclosePrice * 10 - outOfMoney, 0.07 * underlying.preclosePrice);
        }
    }
    else if (instrument_.isCall == PUT)
    {
        if (longShort_ == LONG_)
        {
            return longShort_ == LONG_ ? instrument_.ask1PriceOnMarket : instrument_.bid1PriceOnMarket;
        }
        else if (longShort_ == SHORT_)
        {
            int outOfMoney = underlying.preclosePrice * 10 < instrument_.strike ? 0 : underlying.preclosePrice * 10 - instrument_.strike; 
            return min(instrument_.presettlePrice + max(0.12 * underlying.preclosePrice * 10 - outOfMoney, 0.07 * instrument_.strike), (double)instrument_.strike);
        }
        
    }
}*/
double BoxStrategy::investedValue(Instrument const& instrument_, LongShort longShort_)
{
    Instrument const& underlying = InstrumentManager::getInstance().getInstruments()[hashInstrumentId(instrument_.underlyingId)];
    if (instrument_.isCall == CALL)
    {
        if (longShort_ == LONG_)
        {
            return longShort_ == LONG_ ? instrument_.ask1PriceOnMarket : instrument_.bid1PriceOnMarket;
        }
        else if (longShort_ == SHORT_)
        {
            int outOfMoney = max(instrument_.strike - underlying.presettlePrice, 0);
            return max(0.1 * underlying.presettlePrice - 0.5 * outOfMoney, 0.5 * 0.1 * underlying.presettlePrice);
        }
    }
    else if (instrument_.isCall == PUT)
    {
        if (longShort_ == LONG_)
        {
            return longShort_ == LONG_ ? instrument_.ask1PriceOnMarket : instrument_.bid1PriceOnMarket;
        }
        else if (longShort_ == SHORT_)
        {
            int outOfMoney = max(underlying.presettlePrice - instrument_.strike, 0);
            return max(0.1 * underlying.presettlePrice - 0.5 * outOfMoney, 0.5 * 0.1 * underlying.presettlePrice);
        }
        
    }
    return 0;
}
