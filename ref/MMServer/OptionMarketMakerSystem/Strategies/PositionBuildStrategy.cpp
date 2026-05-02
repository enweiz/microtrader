#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "PositionBuildStrategy.h"
#include "QuoteService.h"
#include "OrderService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"


using namespace std;
using namespace std::chrono;

PositionBuildStrategy::PositionBuildStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string PositionBuildStrategy::getParameters() const
{
    stringstream ss;
    ss << _requoteTicks << _delimeter << _backupTicks << _delimeter << _limitProtectTicks << _delimeter << _positionLimit;
    return ss.str();
}
void PositionBuildStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        if(!ss) return;
        getline(ss, value, _delimeter);
        _requoteTicks = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _backupTicks = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _limitProtectTicks = stoi(value);
        if(!ss) return;
        getline(ss, value, _delimeter);
        _positionLimit = stoi(value);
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


bool PositionBuildStrategy::initStrategyJobs()
{
    OrderService::getInstance().registerTradeListener(this);
    if(!Strategy::initStrategyJobs()) return false;
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto appliedInstruments = _appliedInstruments;
    for (auto index : _appliedInstruments)
    {
        Instrument* pInstrument = &instruments[index];
        OrderPair orderPair;
        _orderBook[pInstrument] = orderPair;
    }
    return true;
}

bool PositionBuildStrategy::cleanUpStrategyJobs()
{
    OrderService::getInstance().unregisterTradeListener(this);
    for (auto pair : _orderFeedsByInternalOrderId)
    {
        auto& order = pair.second;
        switch(order.orderStatus)
        {
            case EXCHANGE_ORDER:
                deleteOrder(order);
                break;
            default:
                break;
        }
    }
    return Strategy::cleanUpStrategyJobs();
}

void PositionBuildStrategy::strategyMain()
{
    try
    {
        for (auto & pair : _orderBook)
        {
            Instrument* pInstrument = pair.first;
            int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;
            OrderPair& orderPair = pair.second;
            switch (orderPair.bidStatus)
            {
                case TradingStatus::Ready:
                    {
                        if (pInstrument->bid1PriceOnMarket <= pInstrument->lowerLimit + _limitProtectTicks * multiplier) break;
                        if (pInstrument->totalLongPosition + pInstrument->totalShortPosition > _positionLimit) break;
                        int64_t internalOrderId = orderIdGenerator++;
                        Order &order = _orderFeedsByInternalOrderId[internalOrderId];
                        order.instrumentId = pInstrument->instrumentId;
                        order.orderPrice = pInstrument->bid1PriceOnMarket - _backupTicks * multiplier;
                        order.volumeOriginalTotal = 1;
                        order.longShort = LONG_;
                        order.orderType = LIMIT;
                        order.matchCondition = GFD;
                        order.exchangeId = pInstrument->exchangeId;
                        order.internalOrderId = internalOrderId;
                        order.basePrice = order.orderPrice;
                        orderPair.pBidOrder = &order;
                        sendOrder(order);
                        orderPair.bidStatus = TradingStatus::PendingAdd;
                    }
                    break;
                case TradingStatus::PendingAdd:
                    switch(orderPair.pBidOrder->orderStatus)
                    {
                        case EXCHANGE_ORDER:
                            orderPair.bidStatus = TradingStatus::ExchangeOrder;
                            LOG4CPLUS_INFO(_logger, "Bid ExchangeOrder:" << *orderPair.pBidOrder);
                            break;
                        case INSERT_FAILED:
                            orderPair.bidStatus = TradingStatus::Ready;
                            LOG4CPLUS_INFO(_logger, "Bid InsertFailed:" << *orderPair.pBidOrder);
                            break;
                        default:
                            break;
                    }
                    break;
                case TradingStatus::ExchangeOrder:
                    switch(orderPair.pBidOrder->orderStatus)
                    {
                        case FILLED:
                            orderPair.bidStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Bid Filled:" << *orderPair.pBidOrder);
                            break;
                        case EXCHANGE_ORDER:
                            if (orderPair.pBidOrder->orderPrice + _requoteTicks * multiplier < pInstrument->bid1PriceOnMarket)
                            {
                                orderPair.bidStatus = TradingStatus::RequoteNeeded;
                                LOG4CPLUS_INFO(_logger, "Bid RequoteNeeded. OrderPrice=" << orderPair.pBidOrder->orderPrice << "|MarketPrice=" << pInstrument->bid1PriceOnMarket);
                            }
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Filled:
                    {
                        int64_t internalOrderId = orderIdGenerator++;
                        Order &order = _orderFeedsByInternalOrderId[internalOrderId];
                        order.instrumentId = pInstrument->instrumentId;
                        order.orderPrice = max(pInstrument->lowerLimit.load(), min<long>(orderPair.pBidOrder->orderPrice - orderPair.bidHedgeRetries, pInstrument->bid1PriceOnMarket.load()));
                        order.volumeOriginalTotal = 1;
                        order.longShort = SHORT_;
                        order.orderType = LIMIT;
                        order.matchCondition = FAK;
                        order.exchangeId = pInstrument->exchangeId;
                        order.internalOrderId = internalOrderId;
                        order.basePrice = order.orderPrice;
                        orderPair.pBidHedgeOrder = &order;
                        sendOrder(order);
                        orderPair.bidStatus = TradingStatus::PendingHedge;
                    }
                    break;
                case TradingStatus::PendingHedge:
                    assert(orderPair.pBidHedgeOrder != nullptr);
                    switch(orderPair.pBidHedgeOrder->orderStatus)
                    {
                        case PENDING_ADD:
                            break;
                        case DELETED:
                            orderPair.bidStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Bid Hedge Deleted:" << *orderPair.pBidHedgeOrder << "|MarketBid1=" << pInstrument->bid1PriceOnMarket << "|MarketAsk1=" << pInstrument->ask1PriceOnMarket);
                            ++orderPair.bidHedgeRetries;
                            break;
                        case INSERT_FAILED:
                            orderPair.bidStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Bid Hedge Failed:" << *orderPair.pBidHedgeOrder << "|MarketBid1=" << pInstrument->bid1PriceOnMarket << "|MarketAsk1=" << pInstrument->ask1PriceOnMarket);
                            break;
                        case FILLED:
                            orderPair.bidStatus = TradingStatus::Hedged;
                            LOG4CPLUS_INFO(_logger, "Bid Hedged:" << *orderPair.pBidHedgeOrder << "|MarketBid1=" << pInstrument->bid1PriceOnMarket << "|MarketAsk1=" << pInstrument->ask1PriceOnMarket);
                            break;
                        case EXCHANGE_ORDER:
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Hedged:
                    orderPair.bidHedgeRetries = 0;
                    orderPair.bidStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Bid Ready");
                    break;
                case TradingStatus::RequoteNeeded:
                    deleteOrder(*(orderPair.pBidOrder));
                    orderPair.bidStatus = TradingStatus::PendingDelete;
                    break;
                case TradingStatus::PendingDelete:
                    switch(orderPair.pBidOrder->orderStatus)
                    {
                        case PENDING_DELETE:
                            break;
                        case DELETE_FAILED:
                            orderPair.bidStatus = TradingStatus::RequoteNeeded;
                            LOG4CPLUS_INFO(_logger, "Bid Delete Failed:" << *orderPair.pBidOrder);
                            break;
                        case DELETED:
                            orderPair.bidStatus = TradingStatus::Deleted;
                            LOG4CPLUS_INFO(_logger, "Bid Deleted:" << *orderPair.pBidOrder);
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Deleted:
                    orderPair.bidStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Bid Ready");
                    break;
                default:
                    assert(false);
                    break;
            }
            switch (orderPair.askStatus)
            {
                case TradingStatus::Ready:
                    {
                        if (pInstrument->totalLongPosition + pInstrument->totalShortPosition > _positionLimit) break;
                        if (pInstrument->ask1PriceOnMarket >= pInstrument->upperLimit - _limitProtectTicks * multiplier) break;
                        int64_t internalOrderId = orderIdGenerator++;
                        Order &order = _orderFeedsByInternalOrderId[internalOrderId];
                        order.instrumentId = pInstrument->instrumentId;
                        order.orderPrice = pInstrument->ask1PriceOnMarket + _backupTicks * multiplier;
                        order.volumeOriginalTotal = 1;
                        order.longShort = SHORT_;
                        order.orderType = LIMIT;
                        order.matchCondition = GFD;
                        order.exchangeId = pInstrument->exchangeId;
                        order.internalOrderId = internalOrderId;
                        order.basePrice = order.orderPrice;
                        orderPair.pAskOrder = &order;
                        sendOrder(order);
                        orderPair.askStatus = TradingStatus::PendingAdd;
                    }
                    break;
                case TradingStatus::PendingAdd:
                    switch(orderPair.pAskOrder->orderStatus)
                    {
                        case EXCHANGE_ORDER:
                            orderPair.askStatus = TradingStatus::ExchangeOrder;
                            LOG4CPLUS_INFO(_logger, "Ask ExchangeOrder:" << *orderPair.pAskOrder);
                            break;
                        case INSERT_FAILED:
                            orderPair.askStatus = TradingStatus::Ready;
                            LOG4CPLUS_INFO(_logger, "Ask InsertFailed:" << *orderPair.pAskOrder);
                            break;
                        default:
                            break;
                    }
                    break;
                case TradingStatus::ExchangeOrder:
                    switch(orderPair.pAskOrder->orderStatus)
                    {
                        case FILLED:
                            orderPair.askStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Ask Filled:" << *orderPair.pAskOrder);
                            break;
                        case EXCHANGE_ORDER:
                            if (orderPair.pAskOrder->orderPrice - _requoteTicks * multiplier > pInstrument->ask1PriceOnMarket)
                            {
                                orderPair.askStatus = TradingStatus::RequoteNeeded;
                                LOG4CPLUS_INFO(_logger, "Ask Requote Needed. OrderPrice=" << orderPair.pAskOrder->orderPrice << "|MarketPrice=" << pInstrument->bid1PriceOnMarket);
                            }
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Filled:
                    {
                        int64_t internalOrderId = orderIdGenerator++;
                        Order &order = _orderFeedsByInternalOrderId[internalOrderId];
                        order.instrumentId = pInstrument->instrumentId;
                        order.orderPrice = min(pInstrument->upperLimit.load(), max<long>(orderPair.pAskOrder->orderPrice + orderPair.askHedgeRetries, pInstrument->ask1PriceOnMarket.load()));
                        order.volumeOriginalTotal = 1;
                        order.longShort = LONG_;
                        order.orderType = LIMIT;
                        order.matchCondition = FAK;
                        order.exchangeId = pInstrument->exchangeId;
                        order.internalOrderId = internalOrderId;
                        order.basePrice = order.orderPrice;
                        orderPair.pAskHedgeOrder = &order;
                        sendOrder(order);
                        orderPair.askStatus = TradingStatus::PendingHedge;
                    }
                    break;
                case TradingStatus::PendingHedge:
                    assert(orderPair.pAskHedgeOrder != nullptr);
                    switch(orderPair.pAskHedgeOrder->orderStatus)
                    {
                        case PENDING_ADD:
                            break;
                        case DELETED:
                            orderPair.askStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Ask Hedge Deleted:" << *orderPair.pAskHedgeOrder << "|MarketBid1=" << pInstrument->bid1PriceOnMarket << "|MarketAsk1=" << pInstrument->ask1PriceOnMarket);
                            ++orderPair.askHedgeRetries;
                            break;
                        case INSERT_FAILED:
                            orderPair.askStatus = TradingStatus::Filled;
                            LOG4CPLUS_INFO(_logger, "Ask Hedge Failed:" << *orderPair.pAskHedgeOrder << "|MarketBid1=" << pInstrument->bid1PriceOnMarket << "|MarketAsk1=" << pInstrument->ask1PriceOnMarket);
                            break;
                        case FILLED:
                            orderPair.askStatus = TradingStatus::Hedged;
                            LOG4CPLUS_INFO(_logger, "Ask Hedged:" << *orderPair.pAskHedgeOrder);
                            break;
                        case EXCHANGE_ORDER:
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Hedged:
                    orderPair.askHedgeRetries = 0;
                    orderPair.askStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Ask Ready");
                    break;
                case TradingStatus::RequoteNeeded:
                    deleteOrder(*(orderPair.pAskOrder));
                    orderPair.askStatus = TradingStatus::PendingDelete;
                    break;
                case TradingStatus::PendingDelete:
                    switch(orderPair.pAskOrder->orderStatus)
                    {
                        case PENDING_DELETE:
                            break;
                        case DELETE_FAILED:
                            orderPair.askStatus = TradingStatus::RequoteNeeded;
                            LOG4CPLUS_INFO(_logger, "Ask Delete Failed:" << *orderPair.pAskOrder);
                            break;
                        case DELETED:
                            orderPair.askStatus = TradingStatus::Deleted;
                            LOG4CPLUS_INFO(_logger, "Ask Deleted:" << *orderPair.pAskOrder);
                            break;
                        default:
                            assert(false);
                            break;
                    }
                    break;
                case TradingStatus::Deleted:
                    orderPair.askStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Ask Ready");
                    break;
                default:
                    assert(false);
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


