#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "FutureMarketMakingStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../RiskService.h"
#include "../InstrumentManager.h"
#include "../MarketDataService.h"


using namespace std;
using namespace std::chrono;

FutureMarketMakingStrategy::FutureMarketMakingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	if (level_ != 0)
	{
		cout << "FutureMarketMakingStrategy should ONLY be applied in level 0!" << endl;
		assert(false);
	}
    setParameters(parameters_);
}

std::string FutureMarketMakingStrategy::getParameters() const
{
    stringstream ss;
	ss << _requoteTicks
		<< _delimeter << _backupTicks
		<< _delimeter << _limitProtectTicks
		<< _delimeter << _positionLimit
		<< _delimeter << _hedgeProtectionTicks
		<< _delimeter << _minJoinVolume
		<< _delimeter << _windowSize

		<< _delimeter << _timeToWaitForOneTickMoneyLoss
		<< _delimeter << _timeToWaitForNoLossTrade

		<< _delimeter << _maxQuoteTick
		<< _delimeter << _oneVolumeJoinVolume
		<< _delimeter << _oneVolumeMinSpread

		<< _delimeter << _totalPnlCheckTime.count()
		<< _delimeter << _stopLossThreshold

		<< _delimeter << _timeToAutoRequote

		<< _delimeter << _minQuoteTick

		<< _delimeter << _oneVolumeOrderFlag;

    return ss.str();
}

void FutureMarketMakingStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        getline(ss, value, _delimeter);
        if(!ss) return;
        _requoteTicks = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _backupTicks = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _limitProtectTicks = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _positionLimit = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _hedgeProtectionTicks = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _minJoinVolume = stoi(value);
        getline(ss, value, _delimeter);
        if(!ss) return;
        _windowSize = stoi(value);
		
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeToWaitForOneTickMoneyLoss = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeToWaitForNoLossTrade = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxQuoteTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_oneVolumeJoinVolume = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_oneVolumeMinSpread = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_totalPnlCheckTime = static_cast<std::chrono::seconds>(stoi(value));
		getline(ss, value, _delimeter);
		if (!ss) return;
		_stopLossThreshold = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeToAutoRequote = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_minQuoteTick = stoi(value);

		getline(ss, value, _delimeter);
		if (!ss) return;
		_oneVolumeOrderFlag = stoi(value);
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

bool FutureMarketMakingStrategy::initStrategyJobs()
{
    if (_useQuote)
    {
        QuoteService::getInstance().registerOrderListener(this);
    }
    else
    {
        OrderService::getInstance().registerOrderListener(this);
    }
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto appliedInstruments = _appliedInstruments;
	_orderBook.clear();
    for (auto index : _appliedInstruments)
    {
        Instrument* pInstrument = &instruments[index];
        MarketDataService::getInstance().subscribeMarketData(this, pInstrument->instrumentId);
        OrderPair &orderPair = _orderBook[pInstrument->instrumentId];
        orderPair.pInstrument = pInstrument;
        if (pInstrument->pBaseInstrument && pInstrument->pBaseInstrument->instrumentId != pInstrument->instrumentId)
        {
            orderPair.pBaseInstrument = pInstrument->pBaseInstrument;
            _baseInstrumentHash[pInstrument->pBaseInstrument->instrumentId] = &orderPair;
            MarketDataService::getInstance().subscribeMarketData(this, pInstrument->pBaseInstrument->instrumentId);
        }
    }

	_totalPnl = RiskService::getInstance().getNeutralTotalPnl();
	_bigLossStopFlag = false;
	if (_totalPnl)
	{
		_totalPnlCheckStart = chrono::steady_clock::now();
	}

    return true;
}

bool FutureMarketMakingStrategy::cleanUpStrategyJobs()
{
    LOG4CPLUS_DEBUG(_logger, "Start Deleting Orders...");
    while(true)
    {
        bool allOrderTerminated = true;
        for (auto &pair : _orderBook)
        {
            auto& orderPair = pair.second;
			if (orderPair.pBidOneVolumeOrder)
			{
				auto& order = *orderPair.pBidOneVolumeOrder;
				switch (order.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					allOrderTerminated = false;
					deleteOrder(order);
					break;
				default:
					break;
				}
			}
			if (orderPair.pAskOneVolumeOrder)
			{
				auto& order = *orderPair.pAskOneVolumeOrder;
				switch (order.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					allOrderTerminated = false;
					deleteOrder(order);
					break;
				default:
					break;
				}
			}
            if (orderPair.pBidOrder)
            {
                auto& order = *orderPair.pBidOrder;
                switch(order.orderStatus)
                {
                    case PENDING_ADD:
                    case PENDING_DELETE:
                        allOrderTerminated = false;
                        break;
                    case EXCHANGE_ORDER:
                    case PARTIAL_FILLED:
                        allOrderTerminated = false;
                        deleteOrder(order);
                        break;
                    default:
                        break;
                }
            }
            if (orderPair.pAskOrder)
            {
                auto& order = *orderPair.pAskOrder;
                switch(order.orderStatus)
                {
                    case PENDING_ADD:
                    case PENDING_DELETE:
                        allOrderTerminated = false;
                        break;
                    case EXCHANGE_ORDER:
                    case PARTIAL_FILLED:
                        allOrderTerminated = false;
                        deleteOrder(order);
                        break;
                    default:
                        break;
                }
            }
        }
        processOrders();
        if (allOrderTerminated) break;
    }
    _baseInstrumentHash.clear();
    _orderBook.clear();
    LOG4CPLUS_DEBUG(_logger, "Finish Clearing OrderBook...");
    _orderFeedsByInternalOrderId.clear();
    LOG4CPLUS_DEBUG(_logger, "Finish Clearing OrderMap...");
    if (_useQuote)
    {
        QuoteService::getInstance().unregisterOrderListener(this);
    }
    else
    {
        OrderService::getInstance().unregisterOrderListener(this);
    }
    LOG4CPLUS_DEBUG(_logger, "Finish Unsub OrderFeeds...");
    MarketDataService::getInstance().unsubscribeMarketData(this);
    LOG4CPLUS_DEBUG(_logger, "Finish Cleaning-up...");
    return true;
}

void FutureMarketMakingStrategy::strategyMain()
{
    try
    {
		if (_bigLossStopFlag)
		{
			bool allStopFlag = true;
			for (auto & pair : _orderBook)
			{
				auto& orderPair = pair.second;
				if (orderPair.bidOneVolumeStatus == TradingStatus::Ready && orderPair.bidStatus == TradingStatus::Ready
					&& orderPair.askOneVolumeStatus == TradingStatus::Ready && orderPair.askStatus == TradingStatus::Ready)
				{
					Instrument* pInstrument = pair.second.pInstrument;
					if (pInstrument->bidSideTradingFlag[_level] || pInstrument->askSideTradingFlag[_level])
					{
						pInstrument->bidSideTradingFlag[_level] = 0;
						pInstrument->askSideTradingFlag[_level] = 0;
						LOG4CPLUS_INFO(_logger, "合约进入止损模式: instrumentId=" << pInstrument->instrumentId);
					}
				}
				else
				{
					allStopFlag = false;
				}
			}
			if (allStopFlag)
			{
				//还原状态
				_bigLossStopFlag = false;
				LOG4CPLUS_INFO(_logger, "全部合约进入止损模式");
			}
		}
		if (!_totalPnl)
		{
			_totalPnl = RiskService::getInstance().getNeutralTotalPnl();
			if (_totalPnl)
			{
				_totalPnlCheckStart = chrono::steady_clock::now();
				LOG4CPLUS_DEBUG(_logger, "计算损失: _totalPnl=" << *_totalPnl);
			}
			else
			{
				LOG4CPLUS_DEBUG(_logger, "计算不到损失！");
			}
		}
		else if(!_bigLossStopFlag)
		{
			auto newTotalPnl = RiskService::getInstance().getNeutralTotalPnl();
			if (*_totalPnl - *newTotalPnl >= _stopLossThreshold)
			{
				_bigLossStopFlag = true;
				_totalPnl = nullopt;
				LOG4CPLUS_INFO(_logger, "触发止损模式: totalPnl=" << *_totalPnl << ", newTotalPnl=" << *newTotalPnl << ", stopLossThreshold=" << _stopLossThreshold);
			}
			auto nowTime = chrono::steady_clock::now();
			if (nowTime > _totalPnlCheckStart + _totalPnlCheckTime)
			{
				LOG4CPLUS_DEBUG(_logger, "止损模式记录: totalPnl=" << *_totalPnl << ", newTotalPnl=" << *newTotalPnl << ", stopLossThreshold=" << _stopLossThreshold);
				_totalPnl = newTotalPnl;
				_totalPnlCheckStart = nowTime;
			}
			//LOG4CPLUS_DEBUG(_logger, "计算损失: newTotalPnl=" << *newTotalPnl);
		}

        MarketData marketData;
        while (_marketDataQueue.try_dequeue(marketData))
        {
            onMarketData(marketData);
        }
        for (auto & pair : _orderBook)
        {
            Instrument* pInstrument = pair.second.pInstrument;
            int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;
            OrderPair& orderPair = pair.second;
            MarketData const& marketData = orderPair.marketData;
			if (_oneVolumeOrderFlag)
			{
				switch (orderPair.bidOneVolumeStatus)
				{
				case TradingStatus::Ready:
				{
					if (!orderPair.marketDataUpdatedBidOneVolumeFlag)
					{
						if (orderPair.autoRequoteBidOneVolumeFlag)
						{
							orderPair.autoRequoteBidOneVolumeFlag = false;
						}
						else
						{
							break;
						}
					}
					if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
						|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
					{
						break;
					}
					if (pInstrument->bidSideTradingFlag[_level] == 0 || pInstrument->askSideTradingFlag[_level] == 0) break;
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag) break;
					if (_bigLossStopFlag) break;

					auto suggestedPrices = getOneVolumeSuggestedPrices(orderPair);
					auto suggestedBid = suggestedPrices.first;
					if (!suggestedBid) break;
					/*int64_t internalOrderId = orderIdGenerator++;
					Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
					Order order;
					order.instrumentId = pInstrument->instrumentId;
					order.orderPrice = *suggestedBid;
					order.volumeOriginalTotal = 1;
					order.longShort = LONG_;
					order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
					order.orderType = LIMIT;
					order.matchCondition = GFD;
					order.exchangeId = pInstrument->exchangeId;
					//order.internalOrderId = internalOrderId;
					order.basePrice = order.orderPrice;
					//orderPair.pBidOneVolumeOrder = &order;
					//sendOrder(order, _level + 1);
					strcpy(order.comments, "OneVolumeMM");
					auto ret = sendOrderWithoutInternalOrderId(order, _level + 1);
					if (ret)
					{
						orderPair.pBidOneVolumeOrder = ret;
						orderPair.bidOneVolumeStatus = TradingStatus::PendingAdd;
						orderPair.marketDataUpdatedBidOneVolumeFlag = false;
						orderPair.baseMarketDataUpdatedBidOneVolumeFlag = false;
					}
				}
				break;
				case TradingStatus::PendingAdd:
					switch (orderPair.pBidOneVolumeOrder->orderStatus)
					{
					case PENDING_ADD:
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
						{
							deleteOrder(*(orderPair.pBidOneVolumeOrder));
							orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
							break;
						}
						orderPair.bidOneVolumeStatus = TradingStatus::ExchangeOrder;
						orderPair.bidOneVolumeSendStart = chrono::steady_clock::now();
						LOG4CPLUS_INFO(_logger, "Bid One Volume ExchangeOrder:" << *orderPair.pBidOneVolumeOrder);
						break;
					case FILLED:
						orderPair.bidOneVolumeStatus = TradingStatus::Filled;
						orderPair.bidVolumeToHedge += orderPair.pBidOneVolumeOrder->volumeTraded;
						orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOneVolumeOrder->orderPrice * orderPair.pBidOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Bid One Volume Filled:" << *orderPair.pBidOneVolumeOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
						break;
					case INSERT_FAILED:
					case DELETED:
						orderPair.bidOneVolumeStatus = TradingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid One Volume InsertFailed:" << *orderPair.pBidOneVolumeOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus);
						cout << "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::ExchangeOrder:
					switch (orderPair.pBidOneVolumeOrder->orderStatus)
					{
					case DELETED:
					case FILLED:
						orderPair.bidOneVolumeStatus = TradingStatus::Filled;
						orderPair.bidVolumeToHedge += orderPair.pBidOneVolumeOrder->volumeTraded;
						orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOneVolumeOrder->orderPrice * orderPair.pBidOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Bid One Volume Filled:" << *orderPair.pBidOneVolumeOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (auto needRequote = bidOneVolumeRequoteNeeded(orderPair);
							needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED || 
							((orderPair.marketDataUpdatedBidOneVolumeFlag || orderPair.baseMarketDataUpdatedBidOneVolumeFlag)
								&& needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED))
						{
							auto suggestedPrices = getOneVolumeSuggestedPrices(orderPair);
							LOG4CPLUS_DEBUG(_logger, "Bid One Volume RequoteNeeded. needRequote=" << int(needRequote)
								<< ", marketDataUpdatedBidOneVolumeFlag=" << orderPair.marketDataUpdatedBidOneVolumeFlag
								<< ", baseMarketDataUpdatedBidOneVolumeFlag=" << orderPair.baseMarketDataUpdatedBidOneVolumeFlag
								<< ", bidPrice=" << *suggestedPrices.first
								<< ", askPrice=" << *suggestedPrices.second);

							LOG4CPLUS_INFO(_logger, "Bid One Volume RequoteNeeded. OrderPrice=" << *orderPair.pBidOneVolumeOrder
								<< "|MarketData=" << ::toString(marketData));
							deleteOrder(*(orderPair.pBidOneVolumeOrder));
							orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
							|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
						{
							LOG4CPLUS_INFO(_logger, "Bid One Volume Traded Full. Deleting Order.");
							deleteOrder(*(orderPair.pBidOneVolumeOrder));
							orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
						{
							LOG4CPLUS_INFO(_logger, "Bid One Volume Retries Full. Deleting Order.");
							deleteOrder(*(orderPair.pBidOneVolumeOrder));
							orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
						{
							deleteOrder(*(orderPair.pBidOneVolumeOrder));
							orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else
						{
							auto nowTime = chrono::steady_clock::now();
							if (nowTime > orderPair.bidOneVolumeSendStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
							{
								deleteOrder(*(orderPair.pBidOneVolumeOrder));
								orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
								orderPair.autoRequoteBidOneVolumeFlag = true;
								LOG4CPLUS_INFO(_logger, "Auto Re-quote. Deleting Bid One Volume Order.");
							}
						}
						break;
					//case INSERT_FAILED:
					//	orderPair.bidOneVolumeStatus = TradingStatus::Ready;
					//	LOG4CPLUS_INFO(_logger, "Bid One Volume InsertFailed After ExchangeOrder:" << *orderPair.pBidOneVolumeOrder);
					//	break;
					default:
						LOG4CPLUS_FATAL(_logger, "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus);
						cout << "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::Filled:
				{
					orderPair.bidOneVolumeHedgeFlag = true;
					orderPair.bidOneVolumeStatus = TradingStatus::Ready;
				}
				break;
				case TradingStatus::PendingDelete:
					switch (orderPair.pBidOneVolumeOrder->orderStatus)
					{
					case PENDING_DELETE:
						break;
					case DELETE_FAILED:
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						LOG4CPLUS_INFO(_logger, "Bid One Volume Delete Failed:" << *orderPair.pBidOneVolumeOrder);
						deleteOrder(*(orderPair.pBidOneVolumeOrder));
						//orderPair.bidOneVolumeStatus = TradingStatus::PendingDelete;
						break;
					case DELETED:
					case INSERT_FAILED:
						orderPair.bidOneVolumeStatus = TradingStatus::Deleted;
						LOG4CPLUS_INFO(_logger, pInstrument->instrumentId << " Bid One Volume Deleted: " << *orderPair.pBidOneVolumeOrder);
						break;
					case FILLED:
						orderPair.bidOneVolumeStatus = TradingStatus::Filled;
						orderPair.bidVolumeToHedge += orderPair.pBidOneVolumeOrder->volumeTraded;
						orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOneVolumeOrder->orderPrice * orderPair.pBidOneVolumeOrder->volumeTraded;
						if (orderPair.autoRequoteBidOneVolumeFlag)
						{
							orderPair.autoRequoteBidOneVolumeFlag = false;
						}
						LOG4CPLUS_INFO(_logger, "Bid One Volume Filled:" << *orderPair.pBidOneVolumeOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus);
						cout << "Bid One Volume Unknown Order Status:" << orderPair.pBidOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::Deleted:
					if (orderPair.pBidOneVolumeOrder->volumeTraded > 0)
					{
						orderPair.bidOneVolumeStatus = TradingStatus::Filled;
						orderPair.bidVolumeToHedge += orderPair.pBidOneVolumeOrder->volumeTraded;
						orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOneVolumeOrder->orderPrice * orderPair.pBidOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Bid One Volume Traded[" << *orderPair.pBidOneVolumeOrder << "]" << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
					}
					else
					{
						orderPair.bidOneVolumeStatus = TradingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid One Volume Ready");
					}
					break;
				default:
					break;
				}
			}
            switch (orderPair.bidStatus)
            {
			case TradingStatus::LossWait:
				{
					//if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
					//{
					//	orderPair.bidStatus = TradingStatus::Filled;
					//	break;
					//}
					auto nowTime = chrono::steady_clock::now();
					if (nowTime > orderPair.bidWaitStart + orderPair.bidLossWaitTime)
					{
						orderPair.bidHedgeFlag = false;
						orderPair.bidOneVolumeHedgeFlag = false;
						orderPair.bidStatus = TradingStatus::Ready;
					}
				}
				break;
            case TradingStatus::Ready:
                {
					if (!orderPair.marketDataUpdatedBidFlag)
					{
						if (orderPair.autoRequoteBidFlag)
						{
							orderPair.autoRequoteBidFlag = false;
						}
						else
						{
							break;
						}
					}
					if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
						|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
					{
						break;
					}
					if (pInstrument->bidSideTradingFlag[_level] == 0 || pInstrument->askSideTradingFlag[_level] == 0) break;
                    if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (_bigLossStopFlag) break;
					if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
					{
						orderPair.bidStatus = TradingStatus::Filled;
						break;
					}
						
					auto suggestedPrices = getSuggestedPrices(orderPair);
					auto suggestedBid = suggestedPrices.first;
                    if (!suggestedBid) break;
                    /*int64_t internalOrderId = orderIdGenerator++;
                    Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
					Order order;
                    order.instrumentId = pInstrument->instrumentId;
                    order.orderPrice = *suggestedBid;
                    order.volumeOriginalTotal = pInstrument->lots[_level];
                    order.longShort = LONG_;
                    order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
                    order.orderType = LIMIT;
                    order.matchCondition = GFD;
                    order.exchangeId = pInstrument->exchangeId;
                    //order.internalOrderId = internalOrderId;
                    order.basePrice = order.orderPrice;
                    //orderPair.pBidOrder = &order;
                    //sendOrder(order);
					strcpy(order.comments, "MM");
					auto ret = sendOrderWithoutInternalOrderId(order, _level);
					if (ret)
					{
						orderPair.pBidOrder = ret;
						orderPair.bidStatus = TradingStatus::PendingAdd;
						orderPair.marketDataUpdatedBidFlag = false;
						orderPair.baseMarketDataUpdatedBidFlag = false;
					}
                }
                break;
            case TradingStatus::PendingAdd:
                switch(orderPair.pBidOrder->orderStatus)
                {
                case PENDING_ADD:
                    break;
                case PARTIAL_FILLED:
                case EXCHANGE_ORDER:
					if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
					{
						deleteOrder(*(orderPair.pBidOrder));
						orderPair.bidStatus = TradingStatus::PendingDelete;
						break;
					}
                    orderPair.bidStatus = TradingStatus::ExchangeOrder;
					orderPair.bidSendStart = chrono::steady_clock::now();
                    LOG4CPLUS_INFO(_logger, "Bid ExchangeOrder:" << *orderPair.pBidOrder);
                    break;
                case FILLED:
                    orderPair.bidStatus = TradingStatus::Filled;
                    orderPair.bidVolumeToHedge += orderPair.pBidOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOrder->orderPrice * orderPair.pBidOrder->volumeTraded;
                    LOG4CPLUS_INFO(_logger, "Bid Filled:" << *orderPair.pBidOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                    break;
                case INSERT_FAILED:
                case DELETED:
					if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
					{
						orderPair.bidStatus = TradingStatus::Filled;
						break;
					}
                    orderPair.bidStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Bid InsertFailed:" << *orderPair.pBidOrder);
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Bid Unknown Order Status:" << orderPair.pBidOrder->orderStatus);
					cout << "Bid Unknown Order Status:" << orderPair.pBidOrder->orderStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::ExchangeOrder:
                switch(orderPair.pBidOrder->orderStatus)
                {
				case DELETED:
                case FILLED:
                    orderPair.bidStatus = TradingStatus::Filled;
                    orderPair.bidVolumeToHedge += orderPair.pBidOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOrder->orderPrice * orderPair.pBidOrder->volumeTraded;
                    LOG4CPLUS_INFO(_logger, "Bid Filled:" << *orderPair.pBidOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                    break;
                case PARTIAL_FILLED:
                case EXCHANGE_ORDER:
                    if (orderPair.pBidOrder->volumeTraded > 0)
                    {
                        deleteOrder(*(orderPair.pBidOrder));
                        orderPair.bidStatus = TradingStatus::PendingDelete;
                        LOG4CPLUS_INFO(_logger, "Bid Partial Filled:" << *orderPair.pBidOrder);
                    }
                    else if (auto needRequote = bidRequoteNeeded(orderPair);
						needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED ||
						((orderPair.marketDataUpdatedBidFlag || orderPair.baseMarketDataUpdatedBidFlag)
							&& needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED))
                    {
						auto suggestedPrices = getSuggestedPrices(orderPair);
						LOG4CPLUS_DEBUG(_logger, "Bid RequoteNeeded. needRequote=" << int(needRequote)
							<< ", marketDataUpdatedBidFlag=" << orderPair.marketDataUpdatedBidFlag
							<< ", baseMarketDataUpdatedBidFlag=" << orderPair.baseMarketDataUpdatedBidFlag
							<< ", bidPrice=" << *suggestedPrices.first
							<< ", askPrice=" << *suggestedPrices.second);

                        LOG4CPLUS_INFO(_logger, "Bid RequoteNeeded. OrderPrice=" << *orderPair.pBidOrder
                                << "|MarketData=" << ::toString(marketData));
                        deleteOrder(*(orderPair.pBidOrder));
                        orderPair.bidStatus = TradingStatus::PendingDelete;
                    }
                    else if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level] 
                            || pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
                    {
                        LOG4CPLUS_INFO(_logger, "Traded Full. Deleting Order.");
                        deleteOrder(*(orderPair.pBidOrder));
                        orderPair.bidStatus = TradingStatus::PendingDelete;
                    }
                    else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
                    {
                        LOG4CPLUS_INFO(_logger, "Retries Full. Deleting Order.");
                        deleteOrder(*(orderPair.pBidOrder));
                        orderPair.bidStatus = TradingStatus::PendingDelete;
                    }
					else if (orderPair.bidOneVolumeHedgeFlag || orderPair.bidHedgeFlag)
					{
						deleteOrder(*(orderPair.pBidOrder));
						orderPair.bidStatus = TradingStatus::PendingDelete;
					}
					else
					{
						auto nowTime = chrono::steady_clock::now();
						if (nowTime > orderPair.bidSendStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
						{
							deleteOrder(*(orderPair.pBidOrder));
							orderPair.bidStatus = TradingStatus::PendingDelete;
							orderPair.autoRequoteBidFlag = true;
							LOG4CPLUS_INFO(_logger, "Auto Re-quote. Deleting Bid Order.");
						}
					}
                    break;
//                 case INSERT_FAILED:
//                     orderPair.bidStatus = TradingStatus::Ready;
//                     LOG4CPLUS_INFO(_logger, "Bid InsertFailed After ExchangeOrder:" << *orderPair.pBidOrder);
//                     break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pBidOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pBidOrder->orderStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Filled:
                {
					orderPair.bidHedgeFlag = true;
					if (orderPair.bidOneVolumeStatus != TradingStatus::Ready) break;
                    if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]) break;
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
                    if (!marketData.bids[0]) break;
					if (orderPair.bidVolumeToHedge == 0)
					{
						orderPair.bidStatus = TradingStatus::Hedged;
						break;
					}

                    /*int64_t internalOrderId = orderIdGenerator++;
                    Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
					Order order;
                    order.instrumentId = pInstrument->instrumentId;
					auto bidMaxOrderPrice = orderPair.bidOneVolumeHedgeFlag ? orderPair.pBidOneVolumeOrder->orderPrice : orderPair.pBidOrder->orderPrice;
                    order.orderPrice = max<PriceType>(min<PriceType>(bidMaxOrderPrice - orderPair.bidHedgeRetries * multiplier, marketData.bids[0]->price), marketData.asks[0].value_or(PriceVolume{ bidMaxOrderPrice, 0}).price - _hedgeProtectionTicks * multiplier);
                    order.volumeOriginalTotal = orderPair.bidVolumeToHedge;
                    order.longShort = SHORT_;
                    order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
                    order.orderType = LIMIT;
                    order.matchCondition = FAK;
                    order.exchangeId = pInstrument->exchangeId;
                    //order.internalOrderId = internalOrderId;
                    order.basePrice = order.orderPrice;
                    //orderPair.pBidHedgeOrder = &order;
                    //sendOrder(order);
					strcpy(order.comments, "Hedge");
					auto ret = sendOrderWithoutInternalOrderId(order, _level);
					if (ret)
					{
						orderPair.pBidHedgeOrder = ret;
						orderPair.bidStatus = TradingStatus::PendingHedge;
					}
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
                    orderPair.bidVolumeToHedge -= orderPair.pBidHedgeOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney -= (double)orderPair.pBidHedgeOrder->orderPrice * orderPair.pBidHedgeOrder->volumeTraded;
                    ++orderPair.bidHedgeRetries;
					LOG4CPLUS_INFO(_logger, "Bid Hedge Deleted:" << *orderPair.pBidHedgeOrder << "|MarketData=" << ::toString(marketData) << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                    break;
                case INSERT_FAILED:
                    LOG4CPLUS_INFO(_logger, "Bid Hedge Failed:" << *orderPair.pBidHedgeOrder << "|MarketData=" << ::toString(marketData));
                    orderPair.bidStatus = TradingStatus::Filled;
                    break;
                case FILLED:
                    orderPair.bidStatus = TradingStatus::Filled;
                    orderPair.bidVolumeToHedge -= orderPair.pBidHedgeOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney -= (double)orderPair.pBidHedgeOrder->orderPrice * orderPair.pBidHedgeOrder->volumeTraded;
					LOG4CPLUS_INFO(_logger, "Bid Hedged:" << *orderPair.pBidHedgeOrder << "|MarketData=" << ::toString(marketData) << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                    break;
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pBidOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pBidOrder->orderStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Hedged:
				if (orderPair.bidPassiveTradeCostMoney > 0 && _timeToWaitForOneTickMoneyLoss && pInstrument->lots[_level])
				{
					int lossTicks = int(orderPair.bidPassiveTradeCostMoney / pInstrument->lots[_level] + 1.0);
					orderPair.bidWaitStart = chrono::steady_clock::now();
					unsigned int timeToWait;
					if (lossTicks)
					{
						timeToWait = int(lossTicks*_timeToWaitForOneTickMoneyLoss + 0.5);
					}
					else
					{
						timeToWait = _timeToWaitForNoLossTrade;
					}
					orderPair.bidLossWaitTime = static_cast<std::chrono::milliseconds>(timeToWait);
					orderPair.bidStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Bid Hedged loss to wait: lossTicks=" << lossTicks << ", wait(ms)=" << timeToWait);
				}
				else
				{
					orderPair.bidWaitStart = chrono::steady_clock::now();
					orderPair.bidLossWaitTime = static_cast<std::chrono::milliseconds>(_timeToWaitForNoLossTrade);
					orderPair.bidStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Bid Hedged loss to wait: wait(ms)=" << _timeToWaitForNoLossTrade);
				}
				orderPair.bidHedgeRetries = 0;
				orderPair.bidPassiveTradeCostMoney = 0.0;
                break;
            case TradingStatus::PendingDelete:
                switch(orderPair.pBidOrder->orderStatus)
                {
                case PENDING_DELETE:
                    break;
                case DELETE_FAILED:
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                    LOG4CPLUS_INFO(_logger, "Bid Delete Failed:" << *orderPair.pBidOrder);
                    deleteOrder(*(orderPair.pBidOrder));
                    orderPair.bidStatus = TradingStatus::PendingDelete;
                    break;
                case DELETED:
				case INSERT_FAILED:
                    orderPair.bidStatus = TradingStatus::Deleted;
                    LOG4CPLUS_INFO(_logger, pInstrument->instrumentId << " Bid Deleted: " << *orderPair.pBidOrder);
                    break;
                case FILLED:
                    orderPair.bidStatus = TradingStatus::Filled;
                    orderPair.bidVolumeToHedge += orderPair.pBidOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOrder->orderPrice * orderPair.pBidOrder->volumeTraded;
					if (orderPair.autoRequoteBidFlag)
					{
						orderPair.autoRequoteBidFlag = false;
					}
					LOG4CPLUS_INFO(_logger, "Bid Filled:" << *orderPair.pBidOrder << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pBidOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pBidOrder->orderStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Deleted:
                if (orderPair.pBidOrder->volumeTraded > 0)
                {
                    orderPair.bidStatus = TradingStatus::Filled;
                    orderPair.bidVolumeToHedge += orderPair.pBidOrder->volumeTraded;
					orderPair.bidPassiveTradeCostMoney += (double)orderPair.pBidOrder->orderPrice * orderPair.pBidOrder->volumeTraded;
                    LOG4CPLUS_INFO(_logger, "Bid Traded[" << *orderPair.pBidOrder << "]" << ", bidPassiveTradeCostMoney=" << orderPair.bidPassiveTradeCostMoney);
                }
                else
                {
                    orderPair.bidStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Bid Ready");
                }
                break;
            default:
                assert(false);
                break;
            }
			if (_oneVolumeOrderFlag)
			{
				switch (orderPair.askOneVolumeStatus)
				{
				case TradingStatus::Ready:
				{
					if (!orderPair.marketDataUpdatedAskOneVolumeFlag)
					{
						if (orderPair.autoRequoteAskOneVolumeFlag)
						{
							orderPair.autoRequoteAskOneVolumeFlag = false;
						}
						else
						{
							break;
						}
					}
					if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
						|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
					{
						break;
					}
					if (pInstrument->bidSideTradingFlag[_level] == 0 || pInstrument->askSideTradingFlag[_level] == 0) break;
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag) break;
					if (_bigLossStopFlag) break;

					auto suggestedPrices = getOneVolumeSuggestedPrices(orderPair);
					auto suggestedAsk = suggestedPrices.second;
					if (!suggestedAsk) break;
					/*int64_t internalOrderId = orderIdGenerator++;
					Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
					Order order;
					order.instrumentId = pInstrument->instrumentId;
					order.orderPrice = *suggestedAsk;
					order.volumeOriginalTotal = 1;
					order.longShort = SHORT_;
					order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
					order.orderType = LIMIT;
					order.matchCondition = GFD;
					order.exchangeId = pInstrument->exchangeId;
					//order.internalOrderId = internalOrderId;
					order.basePrice = order.orderPrice;
					//orderPair.pAskOneVolumeOrder = &order;
					//sendOrder(order, _level + 1);
					strcpy(order.comments, "OneVolumeMM");
					auto ret = sendOrderWithoutInternalOrderId(order, _level + 1);
					if (ret)
					{
						orderPair.pAskOneVolumeOrder = ret;
						orderPair.askOneVolumeStatus = TradingStatus::PendingAdd;
						orderPair.marketDataUpdatedAskOneVolumeFlag = false;
						orderPair.baseMarketDataUpdatedAskOneVolumeFlag = false;
					}
				}
				break;
				case TradingStatus::PendingAdd:
					switch (orderPair.pAskOneVolumeOrder->orderStatus)
					{
					case PENDING_ADD:
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
						{
							deleteOrder(*(orderPair.pAskOneVolumeOrder));
							orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
							break;
						}
						orderPair.askOneVolumeStatus = TradingStatus::ExchangeOrder;
						orderPair.askOneVolumeSendStart = chrono::steady_clock::now();
						LOG4CPLUS_INFO(_logger, "Ask One Volume ExchangeOrder:" << *orderPair.pAskOneVolumeOrder);
						break;
					case FILLED:
						orderPair.askOneVolumeStatus = TradingStatus::Filled;
						orderPair.askVolumeToHedge += orderPair.pAskOneVolumeOrder->volumeTraded;
						orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOneVolumeOrder->orderPrice * orderPair.pAskOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Ask One Volume Filled:" << *orderPair.pAskOneVolumeOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
						break;
					case INSERT_FAILED:
					case DELETED:
						orderPair.askOneVolumeStatus = TradingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask One Volume InsertFailed:" << *orderPair.pAskOneVolumeOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus);
						cout << "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::ExchangeOrder:
					switch (orderPair.pAskOneVolumeOrder->orderStatus)
					{
					case DELETED:
					case FILLED:
						orderPair.askOneVolumeStatus = TradingStatus::Filled;
						orderPair.askVolumeToHedge += orderPair.pAskOneVolumeOrder->volumeTraded;
						orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOneVolumeOrder->orderPrice * orderPair.pAskOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Ask One Volume Filled:" << *orderPair.pAskOneVolumeOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (auto needRequote = askOneVolumeRequoteNeeded(orderPair);
							needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED ||
							((orderPair.marketDataUpdatedAskOneVolumeFlag || orderPair.baseMarketDataUpdatedAskOneVolumeFlag)
								&& needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED))
						{
							auto suggestedPrices = getOneVolumeSuggestedPrices(orderPair);
							LOG4CPLUS_DEBUG(_logger, "Ask One Volume RequoteNeeded. needRequote=" << int(needRequote)
								<< ", marketDataUpdatedAskOneVolumeFlag=" << orderPair.marketDataUpdatedAskOneVolumeFlag
								<< ", baseMarketDataUpdatedAskOneVolumeFlag=" << orderPair.baseMarketDataUpdatedAskOneVolumeFlag
								<< ", bidPrice=" << *suggestedPrices.first
								<< ", askPrice=" << *suggestedPrices.second);

							LOG4CPLUS_INFO(_logger, "Ask One Volume RequoteNeeded. OrderPrice=" << *orderPair.pAskOneVolumeOrder
								<< "|MarketData=" << ::toString(marketData));
							deleteOrder(*(orderPair.pAskOneVolumeOrder));
							orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]
							|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
						{
							LOG4CPLUS_INFO(_logger, "Ask One Volume Traded Full. Deleting Order.");
							deleteOrder(*(orderPair.pAskOneVolumeOrder));
							orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
						{
							LOG4CPLUS_INFO(_logger, "Ask One Volume Retries Full. Deleting Order.");
							deleteOrder(*(orderPair.pAskOneVolumeOrder));
							orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
						{
							deleteOrder(*(orderPair.pAskOneVolumeOrder));
							orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
						}
						else
						{
							auto nowTime = chrono::steady_clock::now();
							if (nowTime > orderPair.askOneVolumeSendStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
							{
								deleteOrder(*(orderPair.pAskOneVolumeOrder));
								orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
								orderPair.autoRequoteAskOneVolumeFlag = true;
								LOG4CPLUS_INFO(_logger, "Auto Re-quote. Deleting Ask One Volume Order.");
							}
						}
						break;
					//case INSERT_FAILED:
					//	orderPair.askOneVolumeStatus = TradingStatus::Ready;
					//	LOG4CPLUS_INFO(_logger, "Ask One Volume InsertFailed After ExchangeOrder:" << *orderPair.pAskOneVolumeOrder);
					//	break;
					default:
						LOG4CPLUS_FATAL(_logger, "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus);
						cout << "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::Filled:
				{
					orderPair.askOneVolumeHedgeFlag = true;
					orderPair.askOneVolumeStatus = TradingStatus::Ready;
				}
				break;
				case TradingStatus::PendingDelete:
					switch (orderPair.pAskOneVolumeOrder->orderStatus)
					{
					case PENDING_DELETE:
						break;
					case DELETE_FAILED:
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						LOG4CPLUS_INFO(_logger, "Ask One Volume Delete Failed:" << *orderPair.pAskOneVolumeOrder);
						deleteOrder(*(orderPair.pAskOneVolumeOrder));
						//orderPair.askOneVolumeStatus = TradingStatus::PendingDelete;
						break;
					case DELETED:
					case INSERT_FAILED:
						orderPair.askOneVolumeStatus = TradingStatus::Deleted;
						LOG4CPLUS_INFO(_logger, pInstrument->instrumentId << " Ask One Volume Deleted: " << *orderPair.pAskOneVolumeOrder);
						break;
					case FILLED:
						orderPair.askOneVolumeStatus = TradingStatus::Filled;
						orderPair.askVolumeToHedge += orderPair.pAskOneVolumeOrder->volumeTraded;
						orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOneVolumeOrder->orderPrice * orderPair.pAskOneVolumeOrder->volumeTraded;
						if (orderPair.autoRequoteAskOneVolumeFlag)
						{
							orderPair.autoRequoteAskOneVolumeFlag = false;
						}
						LOG4CPLUS_INFO(_logger, "Ask One Volume Filled:" << *orderPair.pAskOneVolumeOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus);
						cout << "Ask One Volume Unknown Order Status:" << orderPair.pAskOneVolumeOrder->orderStatus << endl;
						assert(false);
						break;
					}
					break;
				case TradingStatus::Deleted:
					if (orderPair.pAskOneVolumeOrder->volumeTraded > 0)
					{
						orderPair.askOneVolumeStatus = TradingStatus::Filled;
						orderPair.askVolumeToHedge += orderPair.pAskOneVolumeOrder->volumeTraded;
						orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOneVolumeOrder->orderPrice * orderPair.pAskOneVolumeOrder->volumeTraded;
						LOG4CPLUS_INFO(_logger, "Ask One Volume Traded[" << *orderPair.pAskOneVolumeOrder << "]" << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					}
					else
					{
						orderPair.askOneVolumeStatus = TradingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask One Volume Ready");
					}
					break;
				default:
					break;
				}
			}
			switch (orderPair.askStatus)
			{
			case TradingStatus::LossWait:
			{
				//if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
				//{
				//	orderPair.askStatus = TradingStatus::Filled;
				//	break;
				//}
				auto nowTime = chrono::steady_clock::now();
				if (nowTime > orderPair.askWaitStart + orderPair.askLossWaitTime)
				{
					orderPair.askHedgeFlag = false;
					orderPair.askOneVolumeHedgeFlag = false;
					orderPair.askStatus = TradingStatus::Ready;
				}
			}
			break;
			case TradingStatus::Ready:
			{
				if (!orderPair.marketDataUpdatedAskFlag)
				{
					if (orderPair.autoRequoteAskFlag)
					{
						orderPair.autoRequoteAskFlag = false;
					}
					else
					{
						break;
					}
				}
				if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
					|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
				{
					break;
				}
				if (pInstrument->bidSideTradingFlag[_level] == 0 || pInstrument->askSideTradingFlag[_level] == 0) break;
				if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
				if (_bigLossStopFlag) break;
				if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
				{
					orderPair.askStatus = TradingStatus::Filled;
					break;
				}

				auto suggestedPrices = getSuggestedPrices(orderPair);
				auto suggestedAsk = suggestedPrices.second;
				if (!suggestedAsk) break;
				/*int64_t internalOrderId = orderIdGenerator++;
				Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
				Order order;
				order.instrumentId = pInstrument->instrumentId;
				order.orderPrice = *suggestedAsk;
				order.volumeOriginalTotal = pInstrument->lots[_level];
				order.longShort = SHORT_;
				order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
				order.orderType = LIMIT;
				order.matchCondition = GFD;
				order.exchangeId = pInstrument->exchangeId;
				//order.internalOrderId = internalOrderId;
				order.basePrice = order.orderPrice;
				//orderPair.pAskOrder = &order;
				//sendOrder(order);
				strcpy(order.comments, "MM");
				auto ret = sendOrderWithoutInternalOrderId(order, _level);
				if (ret)
				{
					orderPair.pAskOrder = ret;
					orderPair.askStatus = TradingStatus::PendingAdd;
					orderPair.marketDataUpdatedAskFlag = false;
					orderPair.baseMarketDataUpdatedAskFlag = false;
				}
			}
			break;
			case TradingStatus::PendingAdd:
				switch (orderPair.pAskOrder->orderStatus)
				{
				case PENDING_ADD:
					break;
				case PARTIAL_FILLED:
				case EXCHANGE_ORDER:
					if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
					{
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
						break;
					}
					orderPair.askStatus = TradingStatus::ExchangeOrder;
					orderPair.askSendStart = chrono::steady_clock::now();
					LOG4CPLUS_INFO(_logger, "Ask ExchangeOrder:" << *orderPair.pAskOrder);
					break;
				case FILLED:
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge += orderPair.pAskOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOrder->orderPrice * orderPair.pAskOrder->volumeTraded;
					LOG4CPLUS_INFO(_logger, "Ask Filled:" << *orderPair.pAskOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					break;
				case INSERT_FAILED:
				case DELETED:
					if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
					{
						orderPair.askStatus = TradingStatus::Filled;
						break;
					}
					orderPair.askStatus = TradingStatus::Ready;
					LOG4CPLUS_INFO(_logger, "Ask InsertFailed:" << *orderPair.pAskOrder);
					break;
				default:
					LOG4CPLUS_FATAL(_logger, "Ask Unknown Order Status:" << orderPair.pAskOrder->orderStatus);
					cout << "Ask Unknown Order Status:" << orderPair.pAskOrder->orderStatus << endl;
					assert(false);
					break;
				}
				break;
			case TradingStatus::ExchangeOrder:
				switch (orderPair.pAskOrder->orderStatus)
				{
				case FILLED:
				case DELETED:
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge += orderPair.pAskOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOrder->orderPrice * orderPair.pAskOrder->volumeTraded;
					LOG4CPLUS_INFO(_logger, "Ask Filled:" << *orderPair.pAskOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					break;
				case PARTIAL_FILLED:
				case EXCHANGE_ORDER:
					if (orderPair.pAskOrder->volumeTraded > 0)
					{
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
						LOG4CPLUS_INFO(_logger, "Ask Partial Filled:" << *orderPair.pAskOrder);
					}
					else if (auto needRequote = askRequoteNeeded(orderPair);
						needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED ||
						((orderPair.marketDataUpdatedAskFlag || orderPair.baseMarketDataUpdatedAskFlag)
							&& needRequote == FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED))
					{
						auto suggestedPrices = getSuggestedPrices(orderPair);
						LOG4CPLUS_DEBUG(_logger, "Ask RequoteNeeded. needRequote=" << int(needRequote)
							<< ", marketDataUpdatedAskFlag=" << orderPair.marketDataUpdatedAskFlag
							<< ", baseMarketDataUpdatedAskFlag=" << orderPair.baseMarketDataUpdatedAskFlag
							<< ", bidPrice=" << *suggestedPrices.first
							<< ", askPrice=" << *suggestedPrices.second);

						LOG4CPLUS_INFO(_logger, "Ask RequoteNeeded. OrderPrice=" << *orderPair.pAskOrder
							<< "|MarketData=" << ::toString(marketData));
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
					}
					else if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]
						|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
					{
						LOG4CPLUS_INFO(_logger, "Traded Full. Deleting Order.");
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
					}
					else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
					{
						LOG4CPLUS_INFO(_logger, "Retries Full. Deleting Order.");
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
					}
					else if (orderPair.askOneVolumeHedgeFlag || orderPair.askHedgeFlag)
					{
						deleteOrder(*(orderPair.pAskOrder));
						orderPair.askStatus = TradingStatus::PendingDelete;
					}
					else
					{
						auto nowTime = chrono::steady_clock::now();
						if (nowTime > orderPair.askSendStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
						{
							deleteOrder(*(orderPair.pAskOrder));
							orderPair.askStatus = TradingStatus::PendingDelete;
							orderPair.autoRequoteAskFlag = true;
							LOG4CPLUS_INFO(_logger, "Auto Re-quote. Deleting Ask Order.");
						}
					}
					break;
				//case INSERT_FAILED:
				//	orderPair.askStatus = TradingStatus::Ready;
				//	LOG4CPLUS_INFO(_logger, "Ask InsertFailed After ExchangeOrder:" << *orderPair.pAskOrder);
				//	break;
				default:
					LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pAskOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pAskOrder->orderStatus << endl;
					assert(false);
					break;
				}
				break;
			case TradingStatus::Filled:
			{
				orderPair.askHedgeFlag = true;
				if (orderPair.askOneVolumeStatus != TradingStatus::Ready) break;
				if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]) break;
				if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
				if (!marketData.asks[0]) break;
				if (orderPair.askVolumeToHedge == 0)
				{
					orderPair.askStatus = TradingStatus::Hedged;
					break;
				}

				/*int64_t internalOrderId = orderIdGenerator++;
				Order &order = _orderFeedsByInternalOrderId[internalOrderId];*/
				Order order;
				order.instrumentId = pInstrument->instrumentId;
				auto askMinOrderPrice = orderPair.askOneVolumeHedgeFlag ? orderPair.pAskOneVolumeOrder->orderPrice : orderPair.pAskOrder->orderPrice;
				order.orderPrice = min<PriceType>(max<PriceType>(askMinOrderPrice + orderPair.askHedgeRetries * multiplier, marketData.asks[0]->price), marketData.asks[0].value_or(PriceVolume{ askMinOrderPrice, 0 }).price + _hedgeProtectionTicks * multiplier);
				order.volumeOriginalTotal = orderPair.askVolumeToHedge;
				order.longShort = LONG_;
				order.openClose = getOpenClose(pInstrument, order.longShort, order.volumeOriginalTotal);
				order.orderType = LIMIT;
				order.matchCondition = FAK;
				order.exchangeId = pInstrument->exchangeId;
				//order.internalOrderId = internalOrderId;
				order.basePrice = order.orderPrice;
				//orderPair.pAskHedgeOrder = &order;
				//sendOrder(order);
				strcpy(order.comments, "Hedge");
				auto ret = sendOrderWithoutInternalOrderId(order, _level);
				if (ret)
				{
					orderPair.pAskHedgeOrder = ret;
					orderPair.askStatus = TradingStatus::PendingHedge;
				}
			}
			break;
			case TradingStatus::PendingHedge:
				assert(orderPair.pAskHedgeOrder != nullptr);
				switch (orderPair.pAskHedgeOrder->orderStatus)
				{
				case PENDING_ADD:
					break;
				case DELETED:
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge -= orderPair.pAskHedgeOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney -= (double)orderPair.pAskHedgeOrder->orderPrice * orderPair.pAskHedgeOrder->volumeTraded;
					++orderPair.askHedgeRetries;
					LOG4CPLUS_INFO(_logger, "Ask Hedge Deleted:" << *orderPair.pAskHedgeOrder << "|MarketData=" << ::toString(marketData) << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					break;
				case INSERT_FAILED:
					LOG4CPLUS_INFO(_logger, "Ask Hedge Failed:" << *orderPair.pAskHedgeOrder << "|MarketData=" << ::toString(marketData));
					orderPair.askStatus = TradingStatus::Filled;
					break;
				case FILLED:
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge -= orderPair.pAskHedgeOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney -= (double)orderPair.pAskHedgeOrder->orderPrice * orderPair.pAskHedgeOrder->volumeTraded;
					LOG4CPLUS_INFO(_logger, "Ask Hedged:" << *orderPair.pAskHedgeOrder << "|MarketData=" << ::toString(marketData) << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					break;
				default:
					LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pAskOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pAskOrder->orderStatus << endl;
					assert(false);
					break;
				}
				break;
			case TradingStatus::Hedged:
				if (orderPair.askPassiveTradeCostMoney < 0 && _timeToWaitForOneTickMoneyLoss && pInstrument->lots[_level])
				{
					int lossTicks = int(-orderPair.askPassiveTradeCostMoney / pInstrument->lots[_level] + 1.0);
					orderPair.askWaitStart = chrono::steady_clock::now();
					unsigned int timeToWait;
					if (lossTicks)
					{
						timeToWait = int(lossTicks*_timeToWaitForOneTickMoneyLoss + 0.5);
					}
					else
					{
						timeToWait = _timeToWaitForNoLossTrade;
					}
					orderPair.askLossWaitTime = static_cast<std::chrono::milliseconds>(timeToWait);
					orderPair.askStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Ask Hedged loss to wait: lossTicks=" << lossTicks << ", wait(ms)=" << timeToWait);
				}
				else
				{
					orderPair.askWaitStart = chrono::steady_clock::now();
					orderPair.askLossWaitTime = static_cast<std::chrono::milliseconds>(_timeToWaitForNoLossTrade);
					orderPair.askStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Ask Hedged loss to wait: wait(ms)=" << _timeToWaitForNoLossTrade);
				}
				orderPair.askHedgeRetries = 0;
				orderPair.askPassiveTradeCostMoney = 0.0;
				break;
			case TradingStatus::PendingDelete:
				switch (orderPair.pAskOrder->orderStatus)
				{
				case PENDING_DELETE:
					break;
				case DELETE_FAILED:
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					LOG4CPLUS_INFO(_logger, "Ask Delete Failed:" << *orderPair.pAskOrder);
					deleteOrder(*(orderPair.pAskOrder));
					orderPair.askStatus = TradingStatus::PendingDelete;
					break;
				case DELETED:
				case INSERT_FAILED:
					orderPair.askStatus = TradingStatus::Deleted;
					LOG4CPLUS_INFO(_logger, pInstrument->instrumentId << " Ask Deleted: " << *orderPair.pAskOrder);
					break;
				case FILLED:
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge += orderPair.pAskOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOrder->orderPrice * orderPair.pAskOrder->volumeTraded;
					if (orderPair.autoRequoteAskFlag)
					{
						orderPair.autoRequoteAskFlag = false;
					}
					LOG4CPLUS_INFO(_logger, "Ask Filled:" << *orderPair.pAskOrder << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
					break;
				default:
					LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << orderPair.pAskOrder->orderStatus);
					cout << "Unknown Order Status:" << orderPair.pAskOrder->orderStatus << endl;
					assert(false);
					break;
				}
				break;
			case TradingStatus::Deleted:
				if (orderPair.pAskOrder->volumeTraded > 0)
				{
					orderPair.askStatus = TradingStatus::Filled;
					orderPair.askVolumeToHedge += orderPair.pAskOrder->volumeTraded;
					orderPair.askPassiveTradeCostMoney += (double)orderPair.pAskOrder->orderPrice * orderPair.pAskOrder->volumeTraded;
					LOG4CPLUS_INFO(_logger, "Ask Traded[" << *orderPair.pAskOrder << "]" << ", askPassiveTradeCostMoney=" << orderPair.askPassiveTradeCostMoney);
				}
				else
				{
					orderPair.askStatus = TradingStatus::Ready;
					LOG4CPLUS_INFO(_logger, "Ask Ready");
				}
				break;
			default:
				assert(false);
				break;
			}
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

void FutureMarketMakingStrategy::onMarketData(MarketData const& marketData_)
{
    if (auto it = _orderBook.find(marketData_.instrumentId); it != _orderBook.end())
    {
        it->second.marketData = marketData_;
        it->second.marketDataUpdatedBidFlag = true;
        it->second.marketDataUpdatedAskFlag = true;
		it->second.marketDataUpdatedBidOneVolumeFlag = true;
		it->second.marketDataUpdatedAskOneVolumeFlag = true;
        updateBaseOffset(it->second);
        return;
    }
    if (auto it = _baseInstrumentHash.find(marketData_.instrumentId); it != _baseInstrumentHash.end())
    {
        it->second->baseMarketData = marketData_;
        it->second->baseMarketDataUpdatedBidFlag = true;
        it->second->baseMarketDataUpdatedAskFlag = true;
		it->second->baseMarketDataUpdatedBidOneVolumeFlag = true;
		it->second->baseMarketDataUpdatedAskOneVolumeFlag = true;
        updateBaseOffset(*it->second);
        return;
    }

    LOG4CPLUS_ERROR(_logger, "Unknown Instrument[" << ::toString(marketData_) << "]");
}

inline
std::pair<std::optional<PriceType>, std::optional<PriceType>> FutureMarketMakingStrategy::getSuggestedPrices(OrderPair const& orderPair_)
{
	if (_oneVolumeOrderFlag)
	{
		return doGetSuggestedPrices(orderPair_, _minJoinVolume, _maxQuoteTick);
	}
	else
	{
		return doGetSuggestedPrices(orderPair_, _minJoinVolume, 0);
	}
}

inline
std::pair<std::optional<PriceType>, std::optional<PriceType>> FutureMarketMakingStrategy::getOneVolumeSuggestedPrices(OrderPair const& orderPair_)
{
	return doGetSuggestedPrices(orderPair_, _oneVolumeJoinVolume, _oneVolumeMinSpread);
}

inline
std::pair<std::optional<PriceType>, std::optional<PriceType>> FutureMarketMakingStrategy::doGetSuggestedPrices(OrderPair const& orderPair_, int minJoinVolume_, int minSpreadTick_)
{
	auto pInstrument = orderPair_.pInstrument;
	int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier;

	auto bidPrice = getSuggestedBid(orderPair_, minJoinVolume_);
	auto askPrice = getSuggestedAsk(orderPair_, minJoinVolume_);
	if (!bidPrice
		|| *bidPrice > pInstrument->upperLimit - _limitProtectTicks * tick
		|| *bidPrice < pInstrument->lowerLimit + _limitProtectTicks * tick
		|| !askPrice
		|| *askPrice > pInstrument->upperLimit - _limitProtectTicks * tick
		|| *askPrice < pInstrument->lowerLimit + _limitProtectTicks * tick)
	{
		return { nullopt, nullopt };
	}

	if (orderPair_.bidStatus == TradingStatus::LossWait
		|| orderPair_.askStatus == TradingStatus::LossWait
		|| orderPair_.bidOneVolumeStatus == TradingStatus::LossWait
		|| orderPair_.askOneVolumeStatus == TradingStatus::LossWait)
	{
		return { nullopt, nullopt };
	}

	if (_maxQuoteTick && *askPrice - *bidPrice > _maxQuoteTick*tick)
	{
		return { nullopt, nullopt };
	}
	
	auto minSpreadTick = _minQuoteTick < minSpreadTick_ ? minSpreadTick_ : _minQuoteTick;
	if (int joinTicks = (*askPrice - *bidPrice) / tick; joinTicks < minSpreadTick)
	{
		int largeSideOffset = (minSpreadTick - joinTicks) / 2;
		int smallSideOffset = minSpreadTick - joinTicks - largeSideOffset;
		auto const& marketData = orderPair_.marketData;
		if (marketData.asks[0]->volume >= marketData.bids[0]->volume)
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

	return { bidPrice, askPrice };
}

inline
std::optional<PriceType> FutureMarketMakingStrategy::getSuggestedBid(OrderPair const& orderPair_, int minJoinVolume_)
{
    auto pInstrument = orderPair_.pInstrument;
    int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;
    auto const& marketData = orderPair_.marketData;
    auto const& baseMarketData = orderPair_.baseMarketData;

	VolumeType ownVolumeAtBest0 = 0;
	VolumeType ownVolumeAtBest1 = 0;
	VolumeType ownVolumeAtBest2 = 0;
	VolumeType ownVolumeAtBest3 = 0;
	VolumeType ownVolumeAtBest4 = 0;
	if (orderPair_.bidStatus == TradingStatus::ExchangeOrder || orderPair_.bidStatus == TradingStatus::PendingDelete)
	{
		ownVolumeAtBest0 += orderPair_.pBidOrder->orderPrice == marketData.bids[0]->price ? orderPair_.pBidOrder->volumeTotal : 0;
		ownVolumeAtBest1 += orderPair_.pBidOrder->orderPrice == marketData.bids[1]->price ? orderPair_.pBidOrder->volumeTotal : 0;
		ownVolumeAtBest2 += orderPair_.pBidOrder->orderPrice == marketData.bids[2]->price ? orderPair_.pBidOrder->volumeTotal : 0;
		ownVolumeAtBest3 += orderPair_.pBidOrder->orderPrice == marketData.bids[3]->price ? orderPair_.pBidOrder->volumeTotal : 0;
		ownVolumeAtBest4 += orderPair_.pBidOrder->orderPrice == marketData.bids[4]->price ? orderPair_.pBidOrder->volumeTotal : 0;
	}
	if (orderPair_.bidOneVolumeStatus == TradingStatus::ExchangeOrder || orderPair_.bidOneVolumeStatus == TradingStatus::PendingDelete)
	{
		ownVolumeAtBest0 += orderPair_.pBidOneVolumeOrder->orderPrice == marketData.bids[0]->price ? orderPair_.pBidOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest1 += orderPair_.pBidOneVolumeOrder->orderPrice == marketData.bids[1]->price ? orderPair_.pBidOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest2 += orderPair_.pBidOneVolumeOrder->orderPrice == marketData.bids[2]->price ? orderPair_.pBidOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest3 += orderPair_.pBidOneVolumeOrder->orderPrice == marketData.bids[3]->price ? orderPair_.pBidOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest4 += orderPair_.pBidOneVolumeOrder->orderPrice == marketData.bids[4]->price ? orderPair_.pBidOneVolumeOrder->volumeTotal : 0;
	}

    if (!orderPair_.pBaseInstrument)
    {
        if (!marketData.bids[0]) return nullopt;

		VolumeType totalVolume = marketData.bids[0]->volume - ownVolumeAtBest0;
        if (totalVolume >= minJoinVolume_)
			return marketData.bids[0]->price - _backupTicks * multiplier;
		if(!marketData.bids[1])
			return marketData.bids[0]->price - max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.bids[1]->volume - ownVolumeAtBest1;
		if (totalVolume >= minJoinVolume_)
			return marketData.bids[1]->price - _backupTicks * multiplier;
		if (!marketData.bids[2])
			return marketData.bids[1]->price - max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.bids[2]->volume - ownVolumeAtBest2;
		if (totalVolume >= minJoinVolume_)
			return marketData.bids[2]->price - _backupTicks * multiplier;
		if (!marketData.bids[3])
			return marketData.bids[2]->price - max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.bids[3]->volume - ownVolumeAtBest3;
		if (totalVolume >= minJoinVolume_)
			return marketData.bids[3]->price - _backupTicks * multiplier;
		if (!marketData.bids[4])
			return marketData.bids[3]->price - max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.bids[4]->volume - ownVolumeAtBest4;
		if (totalVolume >= minJoinVolume_)
			return marketData.bids[4]->price - _backupTicks * multiplier;
		else
			return marketData.bids[4]->price - max(_backupTicks, 1) * multiplier;
    }
    else
    {
        if (!marketData.bids[0] || !baseMarketData.bids[0] || !orderPair_.bidBaseOffset) return nullopt;
		int bidBaseOffset = (int)(*orderPair_.bidBaseOffset / multiplier + 0.5) * multiplier;

		VolumeType totalVolume = marketData.bids[0]->volume - ownVolumeAtBest0;
		if (totalVolume >= minJoinVolume_)
			return min<PriceType>(marketData.bids[0]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + 0.5);
		if (!marketData.bids[1])
			return min<PriceType>(marketData.bids[0]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + 0.5);

		totalVolume += marketData.bids[1]->volume - ownVolumeAtBest1;
		if (totalVolume >= minJoinVolume_)
			return min<PriceType>(marketData.bids[1]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[1]->price - marketData.bids[0]->price + 0.5);
		if (!marketData.bids[2])
			return min<PriceType>(marketData.bids[1]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[1]->price - marketData.bids[0]->price + 0.5);

		totalVolume += marketData.bids[2]->volume - ownVolumeAtBest2;
		if (totalVolume >= minJoinVolume_)
			return min<PriceType>(marketData.bids[2]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[2]->price - marketData.bids[0]->price + 0.5);
		if (!marketData.bids[3])
			return min<PriceType>(marketData.bids[2]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[2]->price - marketData.bids[0]->price + 0.5);

		totalVolume += marketData.bids[3]->volume - ownVolumeAtBest3;
		if (totalVolume >= minJoinVolume_)
			return min<PriceType>(marketData.bids[3]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[3]->price - marketData.bids[0]->price + 0.5);
		if (!marketData.bids[4])
			return min<PriceType>(marketData.bids[3]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[3]->price - marketData.bids[0]->price + 0.5);

		totalVolume += marketData.bids[4]->volume - ownVolumeAtBest4;
		if (totalVolume >= minJoinVolume_)
			return min<PriceType>(marketData.bids[4]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[4]->price - marketData.bids[0]->price + 0.5);
		else
			return min<PriceType>(marketData.bids[4]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + bidBaseOffset + marketData.bids[4]->price - marketData.bids[0]->price + 0.5);
    }

    return nullopt;
}

inline
std::optional<PriceType> FutureMarketMakingStrategy::getSuggestedAsk(OrderPair const& orderPair_, int minJoinVolume_)
{
    auto pInstrument = orderPair_.pInstrument;
    int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;
    auto const& marketData = orderPair_.marketData;
    auto const& baseMarketData = orderPair_.baseMarketData;

	VolumeType ownVolumeAtBest0 = 0;
	VolumeType ownVolumeAtBest1 = 0;
	VolumeType ownVolumeAtBest2 = 0;
	VolumeType ownVolumeAtBest3 = 0;
	VolumeType ownVolumeAtBest4 = 0;
	if (orderPair_.askStatus == TradingStatus::ExchangeOrder || orderPair_.askStatus == TradingStatus::PendingDelete)
	{
		ownVolumeAtBest0 += orderPair_.pAskOrder->orderPrice == marketData.asks[0]->price ? orderPair_.pAskOrder->volumeTotal : 0;
		ownVolumeAtBest1 += orderPair_.pAskOrder->orderPrice == marketData.asks[1]->price ? orderPair_.pAskOrder->volumeTotal : 0;
		ownVolumeAtBest2 += orderPair_.pAskOrder->orderPrice == marketData.asks[2]->price ? orderPair_.pAskOrder->volumeTotal : 0;
		ownVolumeAtBest3 += orderPair_.pAskOrder->orderPrice == marketData.asks[3]->price ? orderPair_.pAskOrder->volumeTotal : 0;
		ownVolumeAtBest4 += orderPair_.pAskOrder->orderPrice == marketData.asks[4]->price ? orderPair_.pAskOrder->volumeTotal : 0;
	}
	if (orderPair_.askOneVolumeStatus == TradingStatus::ExchangeOrder || orderPair_.askOneVolumeStatus == TradingStatus::PendingDelete)
	{
		ownVolumeAtBest0 += orderPair_.pAskOneVolumeOrder->orderPrice == marketData.asks[0]->price ? orderPair_.pAskOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest1 += orderPair_.pAskOneVolumeOrder->orderPrice == marketData.asks[1]->price ? orderPair_.pAskOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest2 += orderPair_.pAskOneVolumeOrder->orderPrice == marketData.asks[2]->price ? orderPair_.pAskOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest3 += orderPair_.pAskOneVolumeOrder->orderPrice == marketData.asks[3]->price ? orderPair_.pAskOneVolumeOrder->volumeTotal : 0;
		ownVolumeAtBest4 += orderPair_.pAskOneVolumeOrder->orderPrice == marketData.asks[4]->price ? orderPair_.pAskOneVolumeOrder->volumeTotal : 0;
	}

    if (!orderPair_.pBaseInstrument)
    {
        if (!marketData.asks[0]) return nullopt;

		VolumeType totalVolume = marketData.asks[0]->volume - ownVolumeAtBest0;
        if (totalVolume >= minJoinVolume_)
			return marketData.asks[0]->price + _backupTicks * multiplier;
		if(!marketData.asks[1])
			return marketData.asks[0]->price + max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.asks[1]->volume - ownVolumeAtBest1;
		if (totalVolume >= minJoinVolume_)
			return marketData.asks[1]->price + _backupTicks * multiplier;
		if (!marketData.asks[2])
			return marketData.asks[1]->price + max(_backupTicks, 1) * multiplier;
           
		totalVolume += marketData.asks[2]->volume - ownVolumeAtBest2;
		if (totalVolume >= minJoinVolume_)
			return marketData.asks[2]->price + _backupTicks * multiplier;
		if (!marketData.asks[3])
			return marketData.asks[2]->price + max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.asks[3]->volume - ownVolumeAtBest3;
		if (totalVolume >= minJoinVolume_)
			return marketData.asks[3]->price + _backupTicks * multiplier;
		if (!marketData.asks[4])
			return marketData.asks[3]->price + max(_backupTicks, 1) * multiplier;

		totalVolume += marketData.asks[4]->volume - ownVolumeAtBest4;
		if (totalVolume >= minJoinVolume_)
			return marketData.asks[4]->price + _backupTicks * multiplier;
		else
			return marketData.asks[4]->price + max(_backupTicks, 1) * multiplier;
    }
    else
    {
        if (!marketData.asks[0] || !baseMarketData.asks[0] || !orderPair_.askBaseOffset) return nullopt;
		int askBaseOffset = (int)(*orderPair_.askBaseOffset / multiplier + 0.5) * multiplier;
        
		VolumeType totalVolume = marketData.asks[0]->volume - ownVolumeAtBest0;
        if (totalVolume >= minJoinVolume_)
			return max<PriceType>(marketData.asks[0]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + askBaseOffset + 0.5);
		if(!marketData.asks[1])
			return max<PriceType>(marketData.asks[0]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + askBaseOffset + 0.5);
        
		totalVolume += marketData.asks[1]->volume - ownVolumeAtBest1;
		if (totalVolume >= minJoinVolume_)
			return max<PriceType>(marketData.asks[1]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[1]->price - marketData.asks[0]->price + 0.5);
		if (!marketData.asks[2])
			return max<PriceType>(marketData.asks[1]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[1]->price - marketData.asks[0]->price + 0.5);

		totalVolume += marketData.asks[2]->volume - ownVolumeAtBest2;
		if (totalVolume >= minJoinVolume_)
			return max<PriceType>(marketData.asks[2]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[2]->price - marketData.asks[0]->price + 0.5);
		if (!marketData.asks[3])
			return max<PriceType>(marketData.asks[2]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[2]->price - marketData.asks[0]->price + 0.5);

		totalVolume += marketData.asks[3]->volume - ownVolumeAtBest3;
		if (totalVolume >= minJoinVolume_)
			return max<PriceType>(marketData.asks[3]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[3]->price - marketData.asks[0]->price + 0.5);
		if (!marketData.asks[4])
			return max<PriceType>(marketData.asks[3]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[3]->price - marketData.asks[0]->price + 0.5);

		totalVolume += marketData.asks[4]->volume - ownVolumeAtBest4;
		if (totalVolume >= minJoinVolume_)
			return max<PriceType>(marketData.asks[4]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[4]->price - marketData.asks[0]->price + 0.5);
		else
			return max<PriceType>(marketData.asks[4]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + askBaseOffset + marketData.asks[4]->price - marketData.asks[0]->price + 0.5);
    }

	return nullopt;
}

inline
FutureMarketMakingStrategy::NeedRequoteCondition FutureMarketMakingStrategy::bidRequoteNeeded(OrderPair const& orderPair_)
{
	if (_bigLossStopFlag) return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	if (orderPair_.bidStatus == TradingStatus::LossWait
		|| orderPair_.askStatus == TradingStatus::LossWait
		|| orderPair_.bidOneVolumeStatus == TradingStatus::LossWait
		|| orderPair_.askOneVolumeStatus == TradingStatus::LossWait)
	{
		return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	}

	auto suggestedBid = getSuggestedPrices(orderPair_).first;
    Instrument* pInstrument = orderPair_.pInstrument;
    int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;

    if (!suggestedBid) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;
	if (!orderPair_.pBidOrder) return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
	if (abs(orderPair_.pBidOrder->orderPrice - *suggestedBid) > _requoteTicks * multiplier) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;

    return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
}

inline
FutureMarketMakingStrategy::NeedRequoteCondition FutureMarketMakingStrategy::bidOneVolumeRequoteNeeded(OrderPair const& orderPair_)
{
	if (_bigLossStopFlag) return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	if (orderPair_.bidStatus == TradingStatus::LossWait
		|| orderPair_.askStatus == TradingStatus::LossWait
		|| orderPair_.bidOneVolumeStatus == TradingStatus::LossWait
		|| orderPair_.askOneVolumeStatus == TradingStatus::LossWait)
	{
		return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	}

	auto suggestedBid = getOneVolumeSuggestedPrices(orderPair_).first;
	Instrument* pInstrument = orderPair_.pInstrument;
	int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;

	if (!suggestedBid) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;
	if (!orderPair_.pBidOneVolumeOrder) return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
	if (abs(orderPair_.pBidOneVolumeOrder->orderPrice - *suggestedBid) > _requoteTicks * multiplier) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;

	return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
}

inline
FutureMarketMakingStrategy::NeedRequoteCondition FutureMarketMakingStrategy::askRequoteNeeded(OrderPair const& orderPair_)
{
	if (_bigLossStopFlag) return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	if (orderPair_.bidStatus == TradingStatus::LossWait
		|| orderPair_.askStatus == TradingStatus::LossWait
		|| orderPair_.bidOneVolumeStatus == TradingStatus::LossWait
		|| orderPair_.askOneVolumeStatus == TradingStatus::LossWait)
	{
		return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	}

	auto suggestedAsk = getSuggestedPrices(orderPair_).second;
    Instrument* pInstrument = orderPair_.pInstrument;
    int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;

    if (!suggestedAsk) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;
	if (!orderPair_.pAskOrder) return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
	if (abs(orderPair_.pAskOrder->orderPrice - *suggestedAsk) > _requoteTicks * multiplier) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;

    return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
}

inline
FutureMarketMakingStrategy::NeedRequoteCondition FutureMarketMakingStrategy::askOneVolumeRequoteNeeded(OrderPair const& orderPair_)
{
	if (_bigLossStopFlag) return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	if (orderPair_.bidStatus == TradingStatus::LossWait
		|| orderPair_.askStatus == TradingStatus::LossWait
		|| orderPair_.bidOneVolumeStatus == TradingStatus::LossWait
		|| orderPair_.askOneVolumeStatus == TradingStatus::LossWait)
	{
		return FutureMarketMakingStrategy::NeedRequoteCondition::JUST_NEED;
	}

	auto suggestedAsk = getSuggestedPrices(orderPair_).second;
	Instrument* pInstrument = orderPair_.pInstrument;
	int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;

	if (!suggestedAsk) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;
	if (!orderPair_.pAskOneVolumeOrder) return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
	if (abs(orderPair_.pAskOneVolumeOrder->orderPrice - *suggestedAsk) > _requoteTicks * multiplier) return FutureMarketMakingStrategy::NeedRequoteCondition::CONDITIONAL_NEED;

	return FutureMarketMakingStrategy::NeedRequoteCondition::NO_NEED;
}

inline
OpenClose FutureMarketMakingStrategy::getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_)
{
	OpenClose ret;
    switch(longShort_)
    {
        case LONG_:
            if (volume_ > pInstrument_->totalShortPosition - _positionLimit)
            {
				ret = OPEN;
            }
            else if (volume_ <= pInstrument_->todayClosableShortPosition)
            {
				ret = CLOSE_TODAY;
            }
            else if (volume_ <= pInstrument_->totalClosableShortPosition - pInstrument_->todayClosableShortPosition)
            {
				ret = CLOSE;
            }
            else
            {
				ret = OPEN;
            }
            break;
        case SHORT_:
            if (volume_ > pInstrument_->totalLongPosition - _positionLimit)
            {
				ret = OPEN;
            }
            else if (volume_ <= pInstrument_->todayClosableLongPosition)
            {
				ret = CLOSE_TODAY;
            }
            else if (volume_ <= pInstrument_->totalClosableLongPosition - pInstrument_->todayClosableLongPosition)
            {
				ret = CLOSE;
            }
            else
            {
				ret = OPEN;
            }
            break;
        default:
			ret = OPEN_CLOSE_UNINITIALIZED;
			break;
    }

	if (pInstrument_->exchangeId != ExchangeId::SHFE && ret == CLOSE_TODAY)
	{
		ret = CLOSE;
	}

	return ret;
}

inline 
void FutureMarketMakingStrategy::updateBaseOffset(OrderPair &orderPair_)
{
    auto &marketData = orderPair_.marketData;
    auto &baseMarketData = orderPair_.baseMarketData;
    if (marketData.bids[0] && baseMarketData.bids[0])
    {
        double alpha = 2. / (1 + _windowSize);
        PriceType newOffset = marketData.bids[0]->price - baseMarketData.bids[0]->price;
        orderPair_.bidBaseOffset = newOffset * alpha + orderPair_.bidBaseOffset.value_or(newOffset) * (1 - alpha);
        //LOG4CPLUS_DEBUG(_logger, "Current Bid Offset:" << newOffset << ", averageOffset:" << *orderPair_.bidBaseOffset);
    }
    if (marketData.asks[0] && baseMarketData.asks[0])
    {
        double alpha = 2. / (1 + _windowSize);
        PriceType newOffset = marketData.asks[0]->price - baseMarketData.asks[0]->price;
        orderPair_.askBaseOffset = newOffset * alpha + orderPair_.askBaseOffset.value_or(newOffset) * (1 - alpha);
        //LOG4CPLUS_DEBUG(_logger, "Current Ask Offset:" << newOffset << ", averageOffset:" << *orderPair_.askBaseOffset);
    }
}
