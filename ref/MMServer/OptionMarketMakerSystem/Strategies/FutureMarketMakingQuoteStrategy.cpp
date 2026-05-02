#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "FutureMarketMakingQuoteStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../MarketDataService.h"
#include "../TradingTimeManager.h"


using namespace std;
using namespace std::chrono;

FutureMarketMakingQuoteStrategy::FutureMarketMakingQuoteStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string FutureMarketMakingQuoteStrategy::getParameters() const
{
    stringstream ss;
	ss << _requoteTicks
		<< _delimeter << _backupTicks
		<< _delimeter << _limitProtectTicks
		<< _delimeter << _positionLimit
		<< _delimeter << _hedgeProtectionTicks
		<< _delimeter << _minJoinVolume
		<< _delimeter << _windowSize
		<< _delimeter << _maxTick
		<< _delimeter << _timeToWaitForOneTickMoneyLoss
		<< _delimeter << _timeToAutoRequote;

    return ss.str();
}

void FutureMarketMakingQuoteStrategy::setParameters(std::string const& paramStr_)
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
		if (!ss) return;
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
		_maxTick = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeToWaitForOneTickMoneyLoss = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeToAutoRequote = stoi(value);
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

bool FutureMarketMakingQuoteStrategy::initStrategyJobs()
{
	//cout << "策略初始化" << endl;
    QuoteService::getInstance().registerQuoteListener(this);
	OrderService::getInstance().registerOrderListener(this);
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto appliedInstruments = _appliedInstruments;
    for (auto index : _appliedInstruments)
    {
        Instrument* pInstrument = &instruments[index];
		if (pInstrument->instrumentType != InstrumentType::Futures) continue;
        MarketDataService::getInstance().subscribeMarketData(this, pInstrument->instrumentId);
		QuoteInfo &quoteInfo = _quoteBook[pInstrument->instrumentId];
		quoteInfo.pInstrument = pInstrument;
        if (pInstrument->pBaseInstrument)
        {
			quoteInfo.pBaseInstrument = pInstrument->pBaseInstrument;
            _baseInstrumentHash[pInstrument->pBaseInstrument->instrumentId] = &quoteInfo;
            MarketDataService::getInstance().subscribeMarketData(this, pInstrument->pBaseInstrument->instrumentId);
			//cout << "应用策略在：" << quoteInfo.pInstrument->instrumentId << ", base: " << quoteInfo.pBaseInstrument->instrumentId << endl;
        }
		//else
		//{
		//	cout << "应用策略在：" << quoteInfo.pInstrument->instrumentId << endl;
		//}
    }
    return true;
}

bool FutureMarketMakingQuoteStrategy::cleanUpStrategyJobs()
{
    LOG4CPLUS_DEBUG(_logger, "Start Deleting Orders...");
    while(true)
    {
		processQuotes();
		processOrders();
        bool allQuoteTerminated = true;
        for (auto &pair : _quoteBook)
        {
            auto& quoteInfo = pair.second;
            if (quoteInfo.pQuote)
            {
                auto& quote = *quoteInfo.pQuote;
                switch(quote.quoteStatus)
                {
                case PENDING_ADD:
                case PENDING_DELETE:
					allQuoteTerminated = false;
                    break;
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
					allQuoteTerminated = false;
                    deleteQuote(quote);
                    break;
                default:
					quoteInfo.pQuote = nullptr;
                    break;
                }
            }
			if (quoteInfo.pHedgeOrder)
			{
				auto& order = *quoteInfo.pHedgeOrder;
				switch (order.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allQuoteTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					allQuoteTerminated = false;
					deleteOrder(order);
					break;
				default:
					quoteInfo.pHedgeOrder = nullptr;
					break;
				}
			}
        }
        if (allQuoteTerminated) break;
    }
    _baseInstrumentHash.clear();
    _quoteBook.clear();
    LOG4CPLUS_DEBUG(_logger, "Finish Clearing QuoteBook...");
    _orderFeedsByInternalOrderId.clear();
    LOG4CPLUS_DEBUG(_logger, "Finish Clearing OrderMap...");
	_quoteFeedsByInternalQuoteId.clear();
	LOG4CPLUS_DEBUG(_logger, "Finish Clearing QuoteMap...");
    QuoteService::getInstance().unregisterQuoteListener(this);
    LOG4CPLUS_DEBUG(_logger, "Finish Unsub QuoteFeeds...");
	OrderService::getInstance().unregisterOrderListener(this);
	LOG4CPLUS_DEBUG(_logger, "Finish Unsub OrderFeeds...");
    MarketDataService::getInstance().unsubscribeMarketData(this);
    LOG4CPLUS_DEBUG(_logger, "Finish Cleaning-up...");
    return true;
}

void FutureMarketMakingQuoteStrategy::strategyMain()
{
    try
    {
		processQuotes();
		processMarketDatas();
        for (auto & pair : _quoteBook)
        {
			QuoteInfo& quoteInfo = pair.second;
			Instrument* pInstrument = quoteInfo.pInstrument;

			if (pInstrument->bidSideTradingFlag[_level] == 0 || pInstrument->askSideTradingFlag[_level] == 0)
			{
				if (quoteInfo.pQuote)
				{
					auto& quote = *quoteInfo.pQuote;
					switch (quote.quoteStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						deleteQuote(quote);
						break;
					default:
						quoteInfo.pQuote = nullptr;
						break;
					}
				}
				if (quoteInfo.pHedgeOrder)
				{
					auto& order = *quoteInfo.pHedgeOrder;
					switch (order.orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						deleteOrder(order);
						break;
					default:
						quoteInfo.pHedgeOrder = nullptr;
						break;
					}
				}
				if (!quoteInfo.pQuote && !quoteInfo.pHedgeOrder)
				{
					quoteInfo.quoteStatus = TradingStatus::Ready;
				}
				continue;
			}

			int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
            MarketData const& marketData = quoteInfo.marketData;
            switch (quoteInfo.quoteStatus)
            {
			case TradingStatus::LossWait:
			{
				auto nowTime = chrono::steady_clock::now();
				if (nowTime > quoteInfo.waitStart + quoteInfo.lossWaitTime)
				{
					quoteInfo.quoteStatus = TradingStatus::Ready;
				}
			}
			break;
            case TradingStatus::Ready:
            {
				if (!quoteInfo.marketDataUpdated)
				{
					if (quoteInfo.autoRequoteFlag)
					{
						quoteInfo.autoRequoteFlag = false;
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
                if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;

				if (quoteInfo.volumeToHedge)
				{
					int multiplier = quoteInfo.pInstrument->minTickMultiplier;
					if (quoteInfo.volumeToHedge > 0)
					{
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->askOrderPrice / multiplier * quoteInfo.volumeToHedge;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
					else
					{
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->bidOrderPrice / multiplier * quoteInfo.volumeToHedge;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
					quoteInfo.quoteStatus = TradingStatus::Filled;
					break;
				}
				else
				{
					quoteInfo.passiveTradeCostMoney = 0.0;
					/*LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);*/
				}

                auto suggestedBidPrice = getSuggestedBid(quoteInfo);
				auto suggestedAskPrice = getSuggestedAsk(quoteInfo);
				/*LOG4CPLUS_DEBUG(_logger, "suggestedBidPrice: " << *suggestedBidPrice << ", suggestedAskPrice: " << *suggestedAskPrice);
				cout << "suggestedBidPrice: " << *suggestedBidPrice << ", suggestedAskPrice: " << *suggestedAskPrice << endl;*/
				if (!suggestedBidPrice || !suggestedAskPrice)
				{
					break;
				}
				if (*suggestedAskPrice - *suggestedBidPrice > _maxTick * multiplier)
				{
					break;
				}
				int64_t internalQuoteId = (orderIdGenerator += 3) - 3;
				int64_t askInternalOrderId = internalQuoteId + 1;
				int64_t bidInternalOrderId = internalQuoteId + 2;

				Quote &quote = _quoteFeedsByInternalQuoteId[internalQuoteId];
				quote.quoteStatus = PENDING_ADD;
				quote.bidOrderPrice = *suggestedBidPrice;
				quote.askOrderPrice = *suggestedAskPrice;
				if (quote.bidOrderPrice < pInstrument->lowerLimit)
				{
					quote.bidVolumeOriginalTotal = 0;
					quote.bidOrderStatus = READY;
				}
				else
				{
					quote.bidVolumeOriginalTotal = pInstrument->lots[_level];
					quote.bidOrderStatus = PENDING_ADD;
				}
				if (quote.askOrderPrice > pInstrument->upperLimit)
				{
					quote.askVolumeOriginalTotal = 0;
					quote.askOrderStatus = READY;
				}
				else
				{
					quote.askVolumeOriginalTotal = pInstrument->lots[_level];
					quote.askOrderStatus = PENDING_ADD;
				}

				OpenClose ocBid = getOpenClose(pInstrument, LONG_);
				if (ocBid == CLOSE)
				{
					pInstrument->totalClosableShortPosition -= quote.bidVolumeOriginalTotal;
				}
				OpenClose ocAsk = getOpenClose(pInstrument, SHORT_);
				if (ocAsk == CLOSE)
				{
					pInstrument->totalClosableLongPosition -= quote.askVolumeOriginalTotal;
				}
				quote.bidOpenClose = ocBid;
				quote.askOpenClose = ocAsk;
				//cout << "ocBid: " << OPEN_CLOSE_NAMES[ocBid] << ", ocAsk: " << OPEN_CLOSE_NAMES[ocAsk] << endl;

				quote.bidVolumeTotal = quote.bidVolumeOriginalTotal;
				quote.askVolumeTotal = quote.askVolumeOriginalTotal;
				quote.bidVolumeTraded = 0;
				quote.askVolumeTraded = 0;
				quote.instrumentId = pInstrument->instrumentId;
				quote.level = _level;
				quote.strategyId = getId();
				quote.portfolioId = getPortfolioId();
				quote.platformId = pInstrument->platformService->getPlatformId();
				quote.sourceId = SOURCE_MMSYSTEM;
				quote.internalQuoteId = internalQuoteId;
				quote.askInternalOrderId = askInternalOrderId;
				quote.bidInternalOrderId = bidInternalOrderId;
				quote.exchangeId = pInstrument->exchangeId;
				STRCPY(quote.quoteRequestId, "");
				strcpy(quote.comments, "MM");
				switch (pInstrument->quoteStatus[_level])
				{
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					quote.prevInternalQuoteId = pInstrument->internalQuoteId[_level];
					break;
				default:
					quote.prevInternalQuoteId = -1;
					break;
				}

				if (sendQuote(quote))
				{
					quoteInfo.pPrevQuote = quoteInfo.pQuote;
					quoteInfo.pQuote = &quote;
					quoteInfo.quoteStatus = TradingStatus::PendingAdd;
					
					//LOG4CPLUS_DEBUG(_logger, "下quote单： " << quote);
					//cout << "下quote单： " << quote << endl;
				}
            }
                break;
            case TradingStatus::PendingAdd:
                switch(quoteInfo.pQuote->quoteStatus)
                {
                case PENDING_ADD:
                    break;
                case PARTIAL_FILLED:
                case EXCHANGE_ORDER:
					quoteInfo.quoteStatus = TradingStatus::ExchangeOrder;
					quoteInfo.sendStart = chrono::steady_clock::now();
					quoteInfo.marketDataUpdated = false;
					quoteInfo.baseMarketDataUpdated = false;
                    LOG4CPLUS_INFO(_logger, "Quote ExchangeOrder:" << *(quoteInfo.pQuote));
					//LOG4CPLUS_DEBUG(_logger, "报单->已报");
					//cout << "报单->已报" << endl;
                    break;
                case FILLED:
					quoteInfo.volumeToHedge += quoteInfo.pQuote->askVolumeTraded - quoteInfo.pQuote->bidVolumeTraded;
					if (quoteInfo.volumeToHedge)
					{
						int multiplier = quoteInfo.pInstrument->minTickMultiplier;
						if (quoteInfo.volumeToHedge > 0)
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->askOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						else
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->bidOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						quoteInfo.marketDataUpdated = false;
						quoteInfo.baseMarketDataUpdated = false;
						quoteInfo.quoteStatus = TradingStatus::Filled;
						//LOG4CPLUS_DEBUG(_logger, "报单->已成，要对冲");
						//cout << "报单->已成，要对冲" << endl;
					}
					else
					{
						quoteInfo.marketDataUpdated = false;
						quoteInfo.baseMarketDataUpdated = false;
						quoteInfo.quoteStatus = TradingStatus::Ready;
						//LOG4CPLUS_DEBUG(_logger, "报单->已成，回预备");
						//cout << "报单->已成，回预备" << endl;
					}
                    LOG4CPLUS_INFO(_logger, "Quote Filled:" << *(quoteInfo.pQuote));
                    break;
                case INSERT_FAILED:
                case DELETED:
				case READY:
					quoteInfo.quoteStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Quote InsertFailed:" << *(quoteInfo.pQuote));
					//cout << "报单->报废、已撤，完结" << endl;
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus);
					cout << "FATAL: Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::ExchangeOrder:
                switch(quoteInfo.pQuote->quoteStatus)
                {
				case DELETED:
                case FILLED:
					quoteInfo.volumeToHedge += quoteInfo.pQuote->askVolumeTraded - quoteInfo.pQuote->bidVolumeTraded;
					if (quoteInfo.volumeToHedge)
					{
						int multiplier = quoteInfo.pInstrument->minTickMultiplier;
						if (quoteInfo.volumeToHedge > 0)
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->askOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						else
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->bidOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						quoteInfo.quoteStatus = TradingStatus::Filled;
						//cout << "已报->已成，要对冲" << endl;
					}
					else
					{
						quoteInfo.quoteStatus = TradingStatus::Ready;
						//cout << "已报->已成，回预备" << endl;
					}
                    LOG4CPLUS_INFO(_logger, "Quote Filled:" << *(quoteInfo.pQuote));
                    break;
                case PARTIAL_FILLED:
                case EXCHANGE_ORDER:
					if (quoteInfo.pQuote->bidVolumeTraded > 0 || quoteInfo.pQuote->askVolumeTraded > 0)
                    {
						deleteQuote(*(quoteInfo.pQuote));
                        quoteInfo.quoteStatus = TradingStatus::PendingDelete;
                        LOG4CPLUS_INFO(_logger, "Quote Partial Filled:" << *(quoteInfo.pQuote));
						//cout << "撤quote单： " << *(quoteInfo.pQuote) << endl;
                    }
                    else if((quoteInfo.marketDataUpdated || quoteInfo.baseMarketDataUpdated) && requoteNeeded(quoteInfo))
                    {
						deleteQuote(*(quoteInfo.pQuote));
						quoteInfo.quoteStatus = TradingStatus::PendingDelete;
						LOG4CPLUS_INFO(_logger, "Requote Needed. AskOrderPrice=" << quoteInfo.pQuote->askOrderPrice
							<< ", BidOrderPrice=" << quoteInfo.pQuote->bidOrderPrice
							<< "|MarketData=" << ::toString(marketData));
						//cout << "撤quote单： " << *(quoteInfo.pQuote) << endl;
                    }
                    else if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level] 
                            || pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
                    {
						deleteQuote(*(quoteInfo.pQuote));
						quoteInfo.quoteStatus = TradingStatus::PendingDelete;
						LOG4CPLUS_INFO(_logger, "Traded Full. Deleting Order.");
						//cout << "撤quote单： " << *(quoteInfo.pQuote) << endl;
                    }
                    else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
                    {
						deleteQuote(*(quoteInfo.pQuote));
						quoteInfo.quoteStatus = TradingStatus::PendingDelete;
						LOG4CPLUS_INFO(_logger, "Retries Full. Deleting Order.");
						//cout << "撤quote单： " << *(quoteInfo.pQuote) << endl;
                    }
					else if (quoteInfo.volumeToHedge)
					{
						deleteQuote(*(quoteInfo.pQuote));
						quoteInfo.quoteStatus = TradingStatus::PendingDelete;
						LOG4CPLUS_INFO(_logger, "Need hedge for some reasons. Deleting Order.");
					}
					else
					{
						auto nowTime = chrono::steady_clock::now();
						if (nowTime > quoteInfo.sendStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
						{
							deleteQuote(*(quoteInfo.pQuote));
							quoteInfo.quoteStatus = TradingStatus::PendingDelete;
							quoteInfo.autoRequoteFlag = true;
							LOG4CPLUS_INFO(_logger, "Auto Re-quote. Deleting Order.");
						}
					}
                    break;
                case INSERT_FAILED:
					quoteInfo.quoteStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Quote InsertFailed After ExchangeOrder:" << *(quoteInfo.pQuote));
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus);
					cout << "FATAL: Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Filled:
                {
                    if ((pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level] && quoteInfo.volumeToHedge < 0)
						|| (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level] && quoteInfo.volumeToHedge > 0))
                    {
                        break;
                    }
                    if (!marketData.bids[0] || !marketData.asks[0])
                    {
                        break;
                    }
                    if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]) break;
					if (!(quoteInfo.pQuote)) break;

                    int64_t internalOrderId = orderIdGenerator++;
                    Order &order = _orderFeedsByInternalOrderId[internalOrderId];
					order.instrumentId = pInstrument->instrumentId;
					if (quoteInfo.volumeToHedge < 0)
					{
						order.orderPrice = max<PriceType>(min<PriceType>(quoteInfo.pQuote->bidOrderPrice - quoteInfo.bidHedgeRetries * multiplier, marketData.bids[0]->price), marketData.asks[0].value_or(PriceVolume{ quoteInfo.pQuote->bidOrderPrice, 0 }).price - _hedgeProtectionTicks * multiplier);
						order.volumeOriginalTotal = -quoteInfo.volumeToHedge;
						order.longShort = SHORT_;
					}
					else if (quoteInfo.volumeToHedge > 0)
					{
						order.orderPrice = min<PriceType>(max<PriceType>(quoteInfo.pQuote->askOrderPrice + quoteInfo.askHedgeRetries * multiplier, marketData.asks[0]->price), marketData.bids[0].value_or(PriceVolume{ quoteInfo.pQuote->askOrderPrice, 0 }).price + _hedgeProtectionTicks * multiplier);
						order.volumeOriginalTotal = quoteInfo.volumeToHedge;
						order.longShort = LONG_;
					}
					else
					{
						quoteInfo.quoteStatus = TradingStatus::Ready;
						break;
					}
                    order.openClose = getOpenClose(pInstrument, order.longShort);
					//cout << "ocOrder: " << OPEN_CLOSE_NAMES[order.openClose] << endl;
                    order.orderType = LIMIT;
                    order.matchCondition = FAK;
                    order.exchangeId = pInstrument->exchangeId;
                    order.internalOrderId = internalOrderId;
                    order.basePrice = order.orderPrice;
					strcpy(order.comments, "Hedge");
                    quoteInfo.pHedgeOrder = &order;
					if (sendOrder(order))
					{
						quoteInfo.quoteStatus = TradingStatus::PendingHedge;
						LOG4CPLUS_DEBUG(_logger, "下order单： " << order);
						//cout << "下order单： " << order << endl;
					}
                }
                break;
            case TradingStatus::PendingHedge:
                assert(quoteInfo.pHedgeOrder != nullptr);
                switch(quoteInfo.pHedgeOrder->orderStatus)
                {
                case PENDING_ADD:
                    break;
                case DELETED:
				{
					LOG4CPLUS_INFO(_logger, "Hedge Deleted:" << *quoteInfo.pHedgeOrder << "|MarketData=" << ::toString(marketData));
					quoteInfo.quoteStatus = TradingStatus::Filled;
					//cout << "order已撤->回已成" << endl;
					int multiplier = quoteInfo.pInstrument->minTickMultiplier;
					if (quoteInfo.pHedgeOrder->longShort == SHORT_)
					{
						quoteInfo.volumeToHedge += quoteInfo.pHedgeOrder->volumeTraded;
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pHedgeOrder->orderPrice / multiplier * quoteInfo.pHedgeOrder->volumeTraded;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						++quoteInfo.bidHedgeRetries;
					}
					else
					{
						quoteInfo.volumeToHedge -= quoteInfo.pHedgeOrder->volumeTraded;
						quoteInfo.passiveTradeCostMoney += (double)quoteInfo.pHedgeOrder->orderPrice / multiplier * quoteInfo.pHedgeOrder->volumeTraded;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						++quoteInfo.askHedgeRetries;
					}
				}
                    break;
                case INSERT_FAILED:
                    LOG4CPLUS_INFO(_logger, "Hedge Failed:" << *quoteInfo.pHedgeOrder << "|MarketData=" << ::toString(marketData));
					quoteInfo.quoteStatus = TradingStatus::Filled;
					//cout << "order报废->回已成" << endl;
                    break;
                case FILLED:
				{
					LOG4CPLUS_INFO(_logger, "Hedged:" << *quoteInfo.pHedgeOrder << "|MarketData=" << ::toString(marketData));
					quoteInfo.quoteStatus = TradingStatus::Hedged;
					//cout << "order已成->已对冲" << endl;
					int multiplier = quoteInfo.pInstrument->minTickMultiplier;
					if (quoteInfo.pHedgeOrder->longShort == SHORT_)
					{
						quoteInfo.volumeToHedge += quoteInfo.pHedgeOrder->volumeTraded;
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pHedgeOrder->orderPrice / multiplier * quoteInfo.pHedgeOrder->volumeTraded;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
					else
					{
						quoteInfo.volumeToHedge -= quoteInfo.pHedgeOrder->volumeTraded;
						quoteInfo.passiveTradeCostMoney += (double)quoteInfo.pHedgeOrder->orderPrice / multiplier * quoteInfo.pHedgeOrder->volumeTraded;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
				}
                    break;
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << quoteInfo.pHedgeOrder->orderStatus);
					cout << "FATAL: Unknown Order Status:" << quoteInfo.pHedgeOrder->orderStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Hedged:
				quoteInfo.bidHedgeRetries = 0;
				quoteInfo.askHedgeRetries = 0;
				if (quoteInfo.passiveTradeCostMoney > 0 && _timeToWaitForOneTickMoneyLoss)
				{
					double lossTicks = quoteInfo.passiveTradeCostMoney / quoteInfo.pInstrument->minimumTick;
					quoteInfo.waitStart = chrono::steady_clock::now();
					unsigned int timeToWait;
					if (lossTicks)
					{
						timeToWait = int(lossTicks*_timeToWaitForOneTickMoneyLoss + 0.5);
					}
					else
					{
						timeToWait = _timeToWaitForNoLossTrade;
					}
					quoteInfo.lossWaitTime = static_cast<std::chrono::milliseconds>(timeToWait);
					quoteInfo.quoteStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Hedged loss to wait: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", lossTicks=" << lossTicks << ", wait(ms)=" << timeToWait);
				}
				else
				{
					quoteInfo.waitStart = chrono::steady_clock::now();
					quoteInfo.lossWaitTime = static_cast<std::chrono::milliseconds>(_timeToWaitForNoLossTrade);
					quoteInfo.quoteStatus = TradingStatus::LossWait;
					LOG4CPLUS_INFO(_logger, "Trade Wait: instrumentId=" << quoteInfo.pInstrument->instrumentId << ",  wait(ms)=" << _timeToWaitForNoLossTrade);
				}
                break;
            case TradingStatus::PendingDelete:
                switch(quoteInfo.pQuote->quoteStatus)
                {
                case PENDING_DELETE:
                    break;
                case DELETE_FAILED:
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
					deleteQuote(*(quoteInfo.pQuote));
					quoteInfo.quoteStatus = TradingStatus::PendingDelete;
                    LOG4CPLUS_INFO(_logger, "Quote Delete Failed:" << *(quoteInfo.pQuote));
					//cout << "撤quote单： " << *(quoteInfo.pQuote) << endl;
                    break;
                case DELETED:
                    quoteInfo.quoteStatus = TradingStatus::Deleted;
                    LOG4CPLUS_INFO(_logger, pInstrument->instrumentId << " Quote Deleted: " << *(quoteInfo.pQuote));
					//cout << "撤单已撤" << endl;
                    break;
                case FILLED:
					quoteInfo.volumeToHedge += quoteInfo.pQuote->askVolumeTraded - quoteInfo.pQuote->bidVolumeTraded;
					if (quoteInfo.volumeToHedge)
					{
						int multiplier = quoteInfo.pInstrument->minTickMultiplier;
						if (quoteInfo.volumeToHedge > 0)
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->askOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						else
						{
							quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->bidOrderPrice / multiplier * quoteInfo.volumeToHedge;
							LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
						}
						quoteInfo.quoteStatus = TradingStatus::Filled;
						//cout << "撤单已成->要对冲" << endl;
					}
					else
					{
						quoteInfo.quoteStatus = TradingStatus::Ready;
						//cout << "撤单已成->回预备" << endl;
					}
                    LOG4CPLUS_INFO(_logger, "Quote Filled:" << *(quoteInfo.pQuote));
                    break;
                default:
                    LOG4CPLUS_FATAL(_logger, "Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus);
					cout << "FATAL: Unknown Quote Status:" << quoteInfo.pQuote->quoteStatus << endl;
                    assert(false);
                    break;
                }
                break;
            case TradingStatus::Deleted:
				quoteInfo.volumeToHedge += quoteInfo.pQuote->askVolumeTraded - quoteInfo.pQuote->bidVolumeTraded;
                if (quoteInfo.volumeToHedge)
                {
					int multiplier = quoteInfo.pInstrument->minTickMultiplier;
					if (quoteInfo.volumeToHedge > 0)
					{
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->askOrderPrice / multiplier * quoteInfo.volumeToHedge;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
					else
					{
						quoteInfo.passiveTradeCostMoney += -(double)quoteInfo.pQuote->bidOrderPrice / multiplier * quoteInfo.volumeToHedge;
						LOG4CPLUS_DEBUG(_logger, "passiveTradeCostMoney: instrumentId=" << quoteInfo.pInstrument->instrumentId << ", passiveTradeCostMoney=" << quoteInfo.passiveTradeCostMoney);
					}
                    quoteInfo.quoteStatus = TradingStatus::Filled;
                    LOG4CPLUS_INFO(_logger, "Quote Traded[" << *(quoteInfo.pQuote) << "]");
					//cout << "已撤->要对冲" << endl;
                }
                else
                {
					quoteInfo.quoteStatus = TradingStatus::Ready;
                    LOG4CPLUS_INFO(_logger, "Quote Ready");
					//cout << "已撤->回预备" << endl;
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

inline
std::optional<PriceType> FutureMarketMakingQuoteStrategy::getSuggestedBid(QuoteInfo const& quoteInfo_)
{
    auto pInstrument = quoteInfo_.pInstrument;
	int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
    auto const& marketData = quoteInfo_.marketData;
    auto const& baseMarketData = quoteInfo_.baseMarketData;
	std::optional<PriceType> price = nullopt;
    if (!quoteInfo_.pBaseInstrument)
    {
        if (!marketData.bids[0]) return nullopt;
        VolumeType ownVolumeAtBest = quoteInfo_.pQuote && quoteInfo_.pQuote->bidOrderPrice == marketData.bids[0]->price ? quoteInfo_.pQuote->bidVolumeTotal : 0;
        if (marketData.bids[0]->volume - ownVolumeAtBest < _minJoinVolume)
			price = marketData.bids[0]->price - max(_backupTicks, 1) * multiplier;
        else
			price = marketData.bids[0]->price - _backupTicks * multiplier;
    }
    else
    {
        if (!marketData.bids[0] || !baseMarketData.bids[0] || !quoteInfo_.bidBaseOffset) return nullopt;
        VolumeType ownVolumeAtBest = quoteInfo_.pQuote && quoteInfo_.pQuote->bidOrderPrice == marketData.bids[0]->price ? quoteInfo_.pQuote->bidVolumeTotal : 0;
		PriceType tickizedBidBaseOffset = PriceType(*quoteInfo_.bidBaseOffset / multiplier + 0.5)*multiplier;
        if (marketData.bids[0]->volume - ownVolumeAtBest < _minJoinVolume)
			price = min<PriceType>(marketData.bids[0]->price - max(_backupTicks, 1) * multiplier, baseMarketData.bids[0]->price + tickizedBidBaseOffset);
        else
			price = min<PriceType>(marketData.bids[0]->price - _backupTicks * multiplier, baseMarketData.bids[0]->price + tickizedBidBaseOffset);
    }

	if (!price
		|| *price > pInstrument->upperLimit - _limitProtectTicks * multiplier
		|| *price < pInstrument->lowerLimit + _limitProtectTicks * multiplier)
	{
		price = nullopt;
	}

    return price;
}

inline
std::optional<PriceType> FutureMarketMakingQuoteStrategy::getSuggestedAsk(QuoteInfo const& quoteInfo_)
{
    auto pInstrument = quoteInfo_.pInstrument;
	int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
    auto const& marketData = quoteInfo_.marketData;
    auto const& baseMarketData = quoteInfo_.baseMarketData;
	std::optional<PriceType> price = nullopt;
    if (!quoteInfo_.pBaseInstrument)
    {
        if (!marketData.asks[0]) return nullopt;
        VolumeType ownVolumeAtBest = quoteInfo_.pQuote && quoteInfo_.pQuote->askOrderPrice == marketData.asks[0]->price ? quoteInfo_.pQuote->askVolumeTotal : 0;
		if (marketData.asks[0]->volume - ownVolumeAtBest < _minJoinVolume)
			price = marketData.asks[0]->price + max(_backupTicks, 1) * multiplier;
        else
			price = marketData.asks[0]->price + _backupTicks * multiplier;
    }
    else
    {
        if (!marketData.asks[0] || !baseMarketData.asks[0] || !quoteInfo_.askBaseOffset) return nullopt;
        VolumeType ownVolumeAtBest = quoteInfo_.pQuote && quoteInfo_.pQuote->askOrderPrice == marketData.asks[0]->price ? quoteInfo_.pQuote->askVolumeTotal : 0;
		PriceType tickizedAskBaseOffset = PriceType(*quoteInfo_.askBaseOffset / multiplier + 0.5)*multiplier;
		if (marketData.asks[0]->volume - ownVolumeAtBest < _minJoinVolume)
			price = max<PriceType>(marketData.asks[0]->price + max(_backupTicks, 1) * multiplier, baseMarketData.asks[0]->price + tickizedAskBaseOffset);
        else
			price = max<PriceType>(marketData.asks[0]->price + _backupTicks * multiplier, baseMarketData.asks[0]->price + tickizedAskBaseOffset);
    }

	if (!price
		|| *price > pInstrument->upperLimit - _limitProtectTicks * multiplier
		|| *price < pInstrument->lowerLimit + _limitProtectTicks * multiplier)
	{
		price = nullopt;
	}

	return price;
}

inline
bool FutureMarketMakingQuoteStrategy::requoteNeeded(QuoteInfo const& quoteInfo_)
{
	if (!quoteInfo_.pQuote) return false;
	Instrument* pInstrument = quoteInfo_.pInstrument;
	int multiplier = pInstrument->minimumTick * pInstrument->minTickMultiplier;

    auto suggestedBid = getSuggestedBid(quoteInfo_);
    auto suggestedAsk = getSuggestedAsk(quoteInfo_);
	if (suggestedBid)
	{
		if (abs(quoteInfo_.pQuote->bidOrderPrice - *suggestedBid) >= _requoteTicks * multiplier)
			return true;
	}
	if (suggestedAsk)
	{
		if (abs(quoteInfo_.pQuote->askOrderPrice - *suggestedAsk) >= _requoteTicks * multiplier)
			return true;
	}
    return false;
}

inline
OpenClose FutureMarketMakingQuoteStrategy::getOpenClose(Instrument* pInstrument_, LongShort longShort_)
{
    switch(longShort_)
    {
        case LONG_:
            //if (pInstrument_->lots[_level] > pInstrument_->totalShortPosition - _positionLimit)
            //{
            //    return OPEN;
            //}
            //else if (pInstrument_->lots[_level] <= pInstrument_->todayClosableShortPosition)
            //{
            //    return CLOSE_TODAY;
            //}
            //else if (pInstrument_->lots[_level] <= pInstrument_->totalClosableShortPosition - pInstrument_->todayClosableShortPosition)
            //{
            //    return CLOSE;
            //}
            //else
            //{
            //    return OPEN;
            //}
			return (pInstrument_->lots[_level] <= pInstrument_->totalClosableShortPosition - _positionLimit) ? CLOSE : OPEN;
            break;
        case SHORT_:
            //if (pInstrument_->lots[_level] > pInstrument_->totalLongPosition - _positionLimit)
            //{
            //    return OPEN;
            //}
            //else if (pInstrument_->lots[_level] <= pInstrument_->todayClosableLongPosition)
            //{
            //    return CLOSE_TODAY;
            //}
            //else if (pInstrument_->lots[_level] <= pInstrument_->totalClosableLongPosition - pInstrument_->todayClosableLongPosition)
            //{
            //    return CLOSE;
            //}
            //else
            //{
            //    return OPEN;
            //}
			return (pInstrument_->lots[_level] <= pInstrument_->totalClosableLongPosition - _positionLimit) ? CLOSE : OPEN;
            break;
        default:
            return OPEN_CLOSE_UNINITIALIZED;
    }
}

inline 
void FutureMarketMakingQuoteStrategy::updateBaseOffset(QuoteInfo& quoteInfo_)
{
    auto &marketData = quoteInfo_.marketData;
    auto &baseMarketData = quoteInfo_.baseMarketData;
    if (marketData.bids[0] && baseMarketData.bids[0])
    {
        double alpha = 2. / (1 + _windowSize);
        PriceType newOffset = marketData.bids[0]->price - baseMarketData.bids[0]->price;
		quoteInfo_.bidBaseOffset = newOffset * alpha + quoteInfo_.bidBaseOffset.value_or(newOffset) * (1 - alpha);
        //LOG4CPLUS_DEBUG(_logger, "Current Bid Offset:" << newOffset << ", averageOffset:" << *quoteInfo_.bidBaseOffset);
    }
    if (marketData.asks[0] && baseMarketData.asks[0])
    {
        double alpha = 2. / (1 + _windowSize);
        PriceType newOffset = marketData.asks[0]->price - baseMarketData.asks[0]->price;
		quoteInfo_.askBaseOffset = newOffset * alpha + quoteInfo_.askBaseOffset.value_or(newOffset) * (1 - alpha);
        //LOG4CPLUS_DEBUG(_logger, "Current Ask Offset:" << newOffset << ", averageOffset:" << *quoteInfo_.askBaseOffset);
    }
}

bool FutureMarketMakingQuoteStrategy::sendQuote(Quote &quote_)
{
	return QuoteService::getInstance().pushSendQuote(quote_);
}

bool FutureMarketMakingQuoteStrategy::deleteQuote(Quote &quote_)
{
	quote_.quoteStatus = PENDING_DELETE;
	return QuoteService::getInstance().pushDeleteQuote(quote_);
}

void FutureMarketMakingQuoteStrategy::onMessage(MarketData const& marketData_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_marketDataQueue.try_enqueue(marketData_));
		if (retries >= MAX_SEND_RETRIES)
			LOG4CPLUS_ERROR(_logger, "将MarketData(" << ::toString(marketData_) << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将MarketData推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将MarketData推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void FutureMarketMakingQuoteStrategy::onQuote(const Quote& quote_)
{
	try
	{
		if (quote_.strategyId != _strategyId)
			return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_quoteFeedQueue.try_enqueue(quote_));
		if (retries >= MAX_SEND_RETRIES)
			LOG4CPLUS_ERROR(_logger, "将Quote(" << quote_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");

	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将Quote推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将Quote推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void FutureMarketMakingQuoteStrategy::processMarketDatas()
{
	MarketData marketData;
	while (_marketDataQueue.try_dequeue(marketData))
	{
		if (auto it = _quoteBook.find(marketData.instrumentId); it != _quoteBook.end())
		{
			it->second.marketData = marketData;
			it->second.marketDataUpdated = true;
			updateBaseOffset(it->second);
		}
		if (auto it = _baseInstrumentHash.find(marketData.instrumentId); it != _baseInstrumentHash.end())
		{
			it->second->baseMarketData = marketData;
			it->second->baseMarketDataUpdated = true;
			updateBaseOffset(*it->second);
		}
		//cout << "行情： " << ::toString(marketData) << endl;
	}
}

void FutureMarketMakingQuoteStrategy::processQuotes()
{
	Quote quote;
	while (_quoteFeedQueue.try_dequeue(quote))
	{
		for (auto & pair : _quoteBook)
		{
			QuoteInfo& quoteInfo = pair.second;
			if (quoteInfo.pQuote)
			{
				if (quoteInfo.pQuote->internalQuoteId == quote.internalQuoteId)
				{
					auto& oldQuote = *(quoteInfo.pQuote);
					if (oldQuote.quoteStatus == DELETED && quote.quoteStatus == DELETED)
					{
						if (quote.askVolumeTraded > oldQuote.askVolumeTraded || quote.bidVolumeTraded > oldQuote.bidVolumeTraded)
						{
							quoteInfo.volumeToHedge += quote.askVolumeTraded - quote.bidVolumeTraded - (oldQuote.askVolumeTraded - oldQuote.bidVolumeTraded);
						}
					}
					*(quoteInfo.pQuote) = quote;
					break;
				}
				else if (quoteInfo.pPrevQuote->internalQuoteId == quote.internalQuoteId)
				{
					auto& oldQuote = *(quoteInfo.pPrevQuote);
					if (oldQuote.quoteStatus == DELETED && quote.quoteStatus == DELETED)
					{
						if (quote.askVolumeTraded > oldQuote.askVolumeTraded || quote.bidVolumeTraded > oldQuote.bidVolumeTraded)
						{
							quoteInfo.volumeToHedge += quote.askVolumeTraded - quote.bidVolumeTraded - (oldQuote.askVolumeTraded - oldQuote.bidVolumeTraded);
						}
					}
					*(quoteInfo.pPrevQuote) = quote;
					break;
				}
			}
		}
		LOG4CPLUS_DEBUG(_logger, "quote回报： " << quote);
	}
}

void FutureMarketMakingQuoteStrategy::processOrders()
{
	Order order;
	while (_orderFeedQueue.try_dequeue(order))
	{
		for (auto & pair : _quoteBook)
		{
			QuoteInfo& quoteInfo = pair.second;
			if (quoteInfo.pHedgeOrder->internalOrderId == order.internalOrderId)
			{
				*(quoteInfo.pHedgeOrder) = order;
				break;
			}
		}
		LOG4CPLUS_DEBUG(_logger, "order回报： " << order);
	}
}