#include <chrono>
#include <sstream>
#include <iostream>
#include <cmath>
#include <cstring>
#include <chrono>

#include "BayesianMMStrategy.h"
#include "OrderService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"
#include "RiskService.h"
#include "DatabaseManager.h"
#include "OptionPricingUtility.h"
#include "VolatilityService.h"
#include "RiskControllerManager.h"


using namespace std;
using namespace std::chrono;

static const uint64_t QUOTE_REQUEST_EXPIRY_LIMIT = 20000000000;
static const int SEND_MAXNUM_PERCYCLE = 10;

BayesianMMStrategy::BayesianMMStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, false, -1, isAffinity)
{
    setParameters(parameters_);
}

std::string BayesianMMStrategy::getParameters() const
{
    stringstream ss;
    ss << _maxOrderVolume
        << _delimeter << _cpuId
        << _delimeter << _productId;
    return ss.str();
}
void BayesianMMStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        if(!ss) return;
        if (getline(ss, value, _delimeter))
            _maxOrderVolume = stoi(value);
        if( getline(ss, value, _delimeter))
            _cpuId = stoi(value);
        if( getline(ss, value, _delimeter))
            _productId = value;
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

//注意只有atomic类型可以快捷更新
void BayesianMMStrategy::setQuickParameters(std::string const& paramStr_)
{
}

bool BayesianMMStrategy::initStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start init strategy...");
    if (_cpuId >= 0)
    {
        cpu_set_t mySet;
        CPU_ZERO(&mySet);
        CPU_SET(_cpuId, &mySet);
        if(sched_setaffinity(0, sizeof(cpu_set_t), &mySet)) 
        {
            LOG4CPLUS_WARN(_logger, "Set cpu affinity failed");
        }
    }

    clearAllQueues();
    //dev新增
    _expiryVec.clear();
    _instrumentInfoVec.clear();
    _instrumentInfoHash.clear();
    Expiry* expiries = InstrumentManager::getInstance().getExpiries();
    int numOfExpiries = InstrumentManager::getInstance().getNumOfExpiries();

    for (int i = 0; i < numOfExpiries; ++i)
    {
        Expiry* pExpiry = &expiries[i];
        if (pExpiry && !pExpiry->deleted)
        {
            if (pExpiry->productId == _productId)
            {
                ExpiryInfo& expiryInfo = _expiryVec.emplace_back();
                expiryInfo.pExpiry = pExpiry;
            }
        }
    }

    sort(_expiryVec.begin(), _expiryVec.end(), [](ExpiryInfo& left, ExpiryInfo& right){return left.pExpiry->timeToExpiry < right.pExpiry->timeToExpiry;});

    int index = 0;
    for (auto& expiryInfo : _expiryVec)
    {
        // 语法问题 先注释掉 todo
        // LOG4CPLUS_INFO(_logger, "ExpiryInitialized[ProcutId=" << expiryInfo.pExpiry->productId << "|ExpiryDate=" << expiryInfo.pExpiry->expDate << "]");

        if (auto pFuture = expiryInfo.pExpiry->pFutureInstrument; pFuture)
        {
            InstrumentInfo& futureInfo = _instrumentInfoVec.emplace_back(pFuture);
            futureInfo.pExpiryInfo = &expiryInfo;
            OMM_LOG_INFO(_logger, "Future Initialized[" << "instrumentId=" << pFuture->instrumentId << "]");
        }
        for (auto [strike, insPair] : expiryInfo.pExpiry->instrumentPairByStrike)
        {
            if (insPair.pCall && insPair.pPut)
            {
                InstrumentInfo& callInfo = _instrumentInfoVec.emplace_back(insPair.pCall);
                callInfo.pExpiryInfo = &expiryInfo;
                OMM_LOG_INFO(_logger, "CallOption Initialized[" << "instrumentId=" << callInfo.pInstrument->instrumentId << "]");
                InstrumentInfo& putInfo = _instrumentInfoVec.emplace_back(insPair.pPut);
                putInfo.pExpiryInfo = &expiryInfo;
                OMM_LOG_INFO(_logger, "PutOption Initialized[" << "instrumentId=" << putInfo.pInstrument->instrumentId << "]");
            }

        }
        expiryInfo.index = index++;
    }

    // _instrumentInfoVec 这个结构中是管理所有期限的合约信息

    for (auto& insInfo : _instrumentInfoVec)
    {
        _instrumentInfoHash[insInfo.pInstrument->instrumentId] = &insInfo;
        OMM_LOG_DEBUG(_logger, "instrumentId=" << insInfo.pInstrument->instrumentId << ", pExpiry=" << insInfo.pExpiryInfo);
    }

    // _instrumentInfoHash 这个结构中是管理所有期限的合约信息

    for (auto& expiryInfo : _expiryVec)
    {
        for (auto [strike, insPair] : expiryInfo.pExpiry->instrumentPairByStrike)
        {
            if (insPair.pCall && insPair.pPut)
            {
                OptionPair& optionPair = expiryInfo.optionPairs.emplace_back();
                optionPair.strike = strike;
                if (auto it = _instrumentInfoHash.find(insPair.pCall->instrumentId); it != _instrumentInfoHash.end())
                {
                    optionPair.pCall = it->second;
                }
                if (auto it = _instrumentInfoHash.find(insPair.pPut->instrumentId); it != _instrumentInfoHash.end())
                {
                    optionPair.pPut = it->second;
                }
            }

        }
        PriceType basePrice = expiryInfo.pExpiry->theoreticalPrice;
        auto& optionPairs = expiryInfo.optionPairs;
        // 平值优先
        sort(optionPairs.begin(), optionPairs.end(), [basePrice](OptionPair& left, OptionPair& right){return abs(left.strike - basePrice) < abs(right.strike - basePrice);});
    }

    //dev新增end

    OrderService::getInstance().registerTradeListener(this);

    //dev新增
    for (auto& insInfo : _instrumentInfoVec)
    {
        auto pInstrument = insInfo.pInstrument;
        SubscribeRfqReq req;
        strcpy(req.instrumentId, pInstrument->instrumentId);
        req.pSubscriber = this;
        OrderService::getInstance().pushMessage(req);
    }
    //dev新增end

    Feed feed;
    LOG4CPLUS_INFO(_logger, "Start querying quotes...");
    OrderService::getInstance().pushMessage(QueryActiveQuotesReq{this});
    while(true)
    {
        if(_feedQueue.try_dequeue(feed))
        {
            if (holds_alternative<Quote>(feed))
            {
                auto& quote = get<Quote>(feed);
                if(quote.internalId != UNINITIALIZED_INT)
                {
                    if (auto it = _instrumentInfoHash.find(quote.pInstrument->instrumentId); it != _instrumentInfoHash.end())
                    {
                        OMM_LOG_INFO(_logger, "Quote[" << quote << "]");
                        it->second->quote = quote;
                    }
                }
                else
                {
                    LOG4CPLUS_INFO(_logger, "End querying quotes...");
                    break;
                }
            }
        }
    }

    _marketDataReader.readLast();

    //dev新增
    _volatilityReader.readLast();
    //dev新增end

    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool BayesianMMStrategy::cleanUpStrategyJobs()
{
    _eventTriggerTime = getNowTimeNs();

    LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
    _lastStopStrategyTime = system_clock::now();
    ++_stopStrategyCount;

    bool isDeleteAll = true;
    {
        processFeed();

        for (auto& insInfo : _instrumentInfoVec)
        {
            UnsubscribeRfqReq req;
            strcpy(req.instrumentId, insInfo.pInstrument->instrumentId);
            req.pSubscriber = this;
            OrderService::getInstance().pushMessage(req);

            switch(insInfo.pInstrument->tradingStatus)
            {
                case InstrumentTradingStatus::OpenAuction:
                case InstrumentTradingStatus::CloseAuction:
                case InstrumentTradingStatus::Auction:
                    isDeleteAll = false;
                    break;
                default:
                    if (insInfo.quote)
                    {
                        if (!insInfo.quote->terminated())
                        {
                            _currentTriggerEvent = TriggerEvent::CleanUp;
                            deleteQuoteByInstrument(insInfo);
                            isDeleteAll = false;
                        }
                    }
                    if (insInfo.hasMakeVolumeOrders)
                    {
                        _currentTriggerEvent = TriggerEvent::CleanUp;
                        deleteOrderByInstrument(insInfo, LongShort::LONG_);
                        deleteOrderByInstrument(insInfo, LongShort::SHORT_);
                        isDeleteAll = false;
                    }
                    break;
            }
            // 更新合约
            DatabaseManager::getInstance().updateInstrument(*insInfo.pInstrument);
        }
    }

    if (isDeleteAll)
    {
        for (auto& insInfo : _instrumentInfoVec)
        {
            DatabaseManager::getInstance().updateInstrument(*insInfo.pInstrument);
        }

        //dev新增
        _expiryVec.clear();
        _instrumentInfoVec.clear();
        _instrumentInfoHash.clear();
        //dev新增end

        OrderService::getInstance().unregisterTradeListener(this);
        LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    }

    LOG4CPLUS_WARN(_logger, "bayes cleanUpStrategyJobs return:" << isDeleteAll);
    return isDeleteAll;
}

void BayesianMMStrategy::doStrategyJobs()
{
    while (auto marketData = _marketDataReader.read())
    {
        processMessage(marketData);
    }

    //dev新增
    if (auto pMsg = _volatilityReader.read())
    {
        processMessage(pMsg);
    }
    //dev新增end

    Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto&& arg){processMessage(arg);}, feed);
    }

    QuoteRequest rfq;
    if (_quoteRequestQueue.try_dequeue(rfq))
    {
        processMessage(rfq);
    }
}

void BayesianMMStrategy::processMessage(MarketData const* marketData_)
{
    //dev新增
    if (marketData_->pInstrument == nullptr) return;
    MarketData const* pMarketData = marketData_->pInstrument->pMarketData;
    // 使用行情的时间作为_eventTriggerTime
    //_eventTriggerTime = pMarketData->timeStamp;
    _eventTriggerTime = getNowTimeNs();
    if (pMarketData)
    {
        for (auto& expiryInfo : _expiryVec)
        {
            auto pExpiry = expiryInfo.pExpiry;
            if (pMarketData->pInstrument == pExpiry->pBaseInstrument)
            {
                onBaseMarketData(pMarketData, expiryInfo);
            }
            if (pMarketData->pInstrument == pExpiry->pFutureInstrument)
            {
                onHedgeFuturesMarketData(pMarketData, expiryInfo);
            }
            else
            {
                onOptionsMarketData(pMarketData, expiryInfo);
            }
        }
    }
    //dev新增end
}

// dev新增
void BayesianMMStrategy::processMessage(PricingFinishedMessage const* pMsg_)
{
    _eventTriggerTime = getNowTimeNs();
    _currentTriggerEvent = TriggerEvent::RePricing;
    auto pExpiry = pMsg_->pExpiry;
    if (pExpiry && pExpiry->pBaseInstrument)
    {
        for (auto& expiryInfo : _expiryVec)
        {
            if (expiryInfo.pExpiry == pExpiry)
            {
                // 收到定价信息 只有在WaitingForRequest 才会进行报价动作
                for (auto& op : expiryInfo.optionPairs)
                {
                    switch(op.pCall->rfqStatus)
                    {
                        case RfqStatus::WaitingForRequest:
                            quoteBothSideByQuoteOrder(*op.pCall);
                            break;
                        default:
                            break;
                    }
                    switch(op.pPut->rfqStatus)
                    {
                        case RfqStatus::WaitingForRequest:
                            quoteBothSideByQuoteOrder(*op.pPut);
                            break;
                        default:
                            break;
                    }
                }
            }
        }
    }
}
// dev新增end

//dev分支不处理trade信息
void BayesianMMStrategy::processMessage(Trade const& trade_)
{
    if(trade_.strategyId == _strategyId && trade_.orderMotive == OrderMotive::MakeVolume && trade_.pInstrument)
    {
        if (auto it = _instrumentInfoHash.find(trade_.pInstrument->instrumentId); it != _instrumentInfoHash.end())
        {
            OMM_LOG_DEBUG(_logger, "TradeFeed[" << trade_ << "]");
            
            auto& instrument = *trade_.pInstrument;
            instrument.makeVolumeTotalVolume += trade_.volumeTraded;
            
            int netPosition = 0;
            switch (trade_.longShort)
            {
                case LONG_:
                    instrument.makeVolumeLongPosition += trade_.volumeTraded;
                    netPosition = trade_.volumeTraded;
                    break;
                case SHORT_:
                    instrument.makeVolumeShortPosition += trade_.volumeTraded;
                    netPosition = -trade_.volumeTraded;
                    break;
                default:
                    break;
            }
            if (NULL != instrument.pMarketData && 0 != instrument.pMarketData->tradedVolume)
            {
                instrument.makeVolumeTradePercent = instrument.makeVolumeTotalVolume / instrument.pMarketData->tradedVolume;
                OMM_LOG_INFO(_logger, "instrumentId:" << instrument.instrumentId << " makeVolumeTotalVolume:" << instrument.makeVolumeTotalVolume
                        << " tradedVolume:" << instrument.pMarketData->tradedVolume << " instrument.makeVolumeTradePercent:" << instrument.makeVolumeTradePercent);

            }
            instrument.makeVolumeSpreadPnl += (trade_.theoreticalPriceTrade - trade_.tradedPrice) * netPosition * instrument.instrumentMultiplier;;
            instrument.makeVolumePenaltyPnl += trade_.penaltyTrade * netPosition * instrument.instrumentMultiplier;
        }
    }
}

void BayesianMMStrategy::processMessage(Order const& order_)
{
    _eventTriggerTime = getNowTimeNs();
    _currentTriggerEvent = TriggerEvent::OrderFeed;
    if(order_.strategyId == _strategyId && order_.pInstrument)
    {
        if (auto it = _instrumentInfoHash.find(order_.pInstrument->instrumentId); it != _instrumentInfoHash.end())
        {
            OMM_LOG_INFO(_logger, "OrderFeed[" << order_ << "]");
            auto& insInfo = *it->second;
            switch(order_.orderMotive)
            {
                case OrderMotive::Hit:
                    switch(order_.longShort)
                    {
                        case LONG_:
                            if (!insInfo.bidHitOrder.terminated() && insInfo.bidHitOrder.strategyLocalId == order_.strategyLocalId)
                            {
                                insInfo.bidHitOrder = order_;
                            }
                            break;
                        case SHORT_:
                            if (!insInfo.askHitOrder.terminated() && insInfo.askHitOrder.strategyLocalId == order_.strategyLocalId)
                            {
                                insInfo.askHitOrder = order_;
                            }
                            break;
                        default:
                            break;
                    }
                    break;
                case OrderMotive::Manual:
                case OrderMotive::Hedge:
                case OrderMotive::Dime:
                case OrderMotive::MarketMaking:
                    break;
                case OrderMotive::MakeVolume:
                {
                    auto& instrument = *insInfo.pInstrument;
                    switch(order_.longShort)
                    {
                        case LONG_:
                        {
                            auto& longOrderMap = insInfo.longOrderMap;
                            auto iter = longOrderMap.find(order_.strategyLocalId);
                            if (iter != longOrderMap.end())
                            {
                                if (order_.terminated())
                                {
                                    instrument.makeVolumeBidOrderVolume -= order_.volumeOriginalTotal - iter->second.volumeTraded;
                                    longOrderMap.erase(iter);
                                }
                                else
                                {
                                    instrument.makeVolumeBidOrderVolume -= order_.volumeTraded - iter->second.volumeTraded;
                                    iter->second = order_;
                                }
                            }
                            break;
                        }
                        case SHORT_:
                        {
                            auto& shortOrderMap = insInfo.shortOrderMap;
                            auto iter = shortOrderMap.find(order_.strategyLocalId);
                            if (iter != shortOrderMap.end())
                            {
                                if (order_.terminated())
                                {
                                    instrument.makeVolumeAskOrderVolume -= order_.volumeOriginalTotal - iter->second.volumeTraded;
                                    shortOrderMap.erase(iter);
                                }
                                else
                                {
                                    instrument.makeVolumeAskOrderVolume -= order_.volumeTraded - iter->second.volumeTraded;
                                    iter->second = order_;
                                }
                            }
                            break;
                        }
                        default:
                            break;
                    }
                    bool isLongEmpty = false;
                    if (insInfo.longOrderMap.size() == 0)
                    {
                        instrument.makeVolumeBidOrderPrice = 0;
                        instrument.makeVolumeBidOrderVolume = 0;
                        isLongEmpty = true;
                    }
                    if (insInfo.shortOrderMap.size() == 0)
                    {
                        if (isLongEmpty)
                        {
                            insInfo.hasMakeVolumeOrders = false;
                        }
                        instrument.makeVolumeAskOrderPrice = 0;
                        instrument.makeVolumeAskOrderVolume = 0;
                    }
                    if ((insInfo.pInstrument->_insPriceSuggestor == PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME)
                        && (insInfo.pInstrument->pExpiry->dimingFlag == false))
                    {
                        // 郑商所易盛柜台线上出现成交回报过晚，导致一直撤废的情况
                        if (insInfo.pInstrument->platformId == PlatformId::ESUNNY)
                        {
                            if (0 == strcmp(order_.errorMessage, "711-该委托单已经成交"))
                            {
                                break;
                            }
                        }
                        makeVolumeBothSideByOrder(insInfo);
                    }
                    break;
                }
            }
        }
    }
}

void BayesianMMStrategy::processMessage(Quote const& quote_)
{
    _eventTriggerTime = getNowTimeNs();
    _currentTriggerEvent = TriggerEvent::OrderFeed;
    // dev对齐 增加条件 quote_.pInstrument
    if(quote_.strategyId == _strategyId && quote_.pInstrument)
    {
        if (auto it = _instrumentInfoHash.find(quote_.pInstrument->instrumentId); it != _instrumentInfoHash.end())
        {
            OMM_LOG_DEBUG(_logger, "QuoteFeed[" << quote_ << "]");
            // auto& position = it->second;
            auto& position = *it->second;
            if (position.quote && position.quote->strategyLocalId == quote_.strategyLocalId)
            {
                position.quote = quote_;
                switch(position.rfqStatus)
                {
                    case RfqStatus::WaitingForRequest:
                        if (quote_.terminated())
                        {
                            if (quote_.bidSide.orderStatus == INSERT_FAILED || quote_.askSide.orderStatus == INSERT_FAILED)
                            {
                                if (position.prevQuote && !position.prevQuote->terminated())
                                {
                                    position.quote = *position.prevQuote;
                                    deleteQuoteByInstrument(position);
                                }
                            }
                            quoteBothSideByQuoteOrder(position);
                        }
                        break;
                    case RfqStatus::QuotePendingAdd:
                        if (quote_.onMarket())
                        {
                            deleteQuoteByInstrument(position);
                        }
                        else if (quote_.terminated())
                        {
                            respondBothSideByQuote(position);
                        }
                        break;
                    case RfqStatus::QuotePendingDelete:
                        if (quote_.bidSide.orderStatus == DELETE_FAILED || quote_.askSide.orderStatus == DELETE_FAILED)
                        {
                            deleteQuoteByInstrument(position);
                        }
                        else if (quote_.terminated())
                        {
                            respondBothSideByQuote(position);
                        }
                        break;
                    case RfqStatus::ResponsePendingAdd:
                        if ((quote_.pInstrument->exchangeId != ExchangeId::CZCE && (quote_.bidSide.volumeTraded > 0 || quote_.askSide.volumeTraded > 0 )) || (quote_.pInstrument->exchangeId == ExchangeId::CZCE && (quote_.bidSide.volumeTraded >= quote_.bidSide.volumeOriginalTotal || quote_.askSide.volumeTraded >= quote_.askSide.volumeOriginalTotal)))
                        {
                            deleteQuoteByInstrument(position);
                            position.rfqStatus = RfqStatus::ResponsePendingDelete;
                            // 商品特有
                            QuoteRequest quoteRequest;
                            quoteRequest.receiveTime = position.quoteRequestGetTime;
                            STRCPY(quoteRequest.quoteRequestId,position.quoteRequestId);
                            STRCPY(quoteRequest.internalQuoteRequestId, position.internalQuoteRequestId);
                            STRCPY(quoteRequest.instrumentId,position.pInstrument->instrumentId);
                            if(position.isExceedMaxSpread == false)
                            {
                                quoteRequest.responsedFlag = true;
			                    OrderService::getInstance().pushMessage(quoteRequest);
                                OMM_LOG_INFO(_logger, "Rfq: Responding Trade Success: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                            }
                            else
                            {
                                quoteRequest.responsedFlag = false;
                                OrderService::getInstance().pushMessage(quoteRequest);
                                OMM_LOG_INFO(_logger, "Rfq: Responding Trade ExceedMaxSpread: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                            }
                            // 商品特有end
                        }
                        else
                        {
                            if (quote_.onMarket())
                            {
                                position.rfqStatus = RfqStatus::ResponseOnMarket;
                                position.responseExpiryTime = _eventTriggerTime + position.responseRemainingNanosec;
                            }
                            else if (quote_.terminated())
                            {
                                respondBothSideByQuote(position);
                            }
                        }
                        break;
                    case RfqStatus::ResponseOnMarket:
                        if (quote_.bidSide.volumeTraded > 0 || quote_.askSide.volumeTraded > 0)
                        {
                            deleteQuoteByInstrument(position);
                            position.rfqStatus = RfqStatus::ResponsePendingDelete;
                            // 商品特有
			                QuoteRequest quoteRequest;
                            quoteRequest.receiveTime = position.quoteRequestGetTime;
                            STRCPY(quoteRequest.quoteRequestId,position.quoteRequestId);
                            STRCPY(quoteRequest.internalQuoteRequestId, position.internalQuoteRequestId);
                            STRCPY(quoteRequest.instrumentId,position.pInstrument->instrumentId);
                            if(position.isExceedMaxSpread == false)
                            {
                                quoteRequest.responsedFlag = true;
			                    OrderService::getInstance().pushMessage(quoteRequest);
                                OMM_LOG_INFO(_logger, "Rfq: Responding Trade Success: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                            }
                            else
                            {
                                quoteRequest.responsedFlag = false;
                                OrderService::getInstance().pushMessage(quoteRequest);
                                OMM_LOG_INFO(_logger, "Rfq: Responding Trade ExceedMaxSpread: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                            }
                            // 商品特有end
                        }
                        break;
                    case RfqStatus::ResponsePendingDelete:
                        if (quote_.terminated())
                        {
                            position.rfqStatus = RfqStatus::WaitingForRequest;
                        }
                        else if(quote_.bidSide.orderStatus == DELETE_FAILED || quote_.askSide.orderStatus == DELETE_FAILED)
                        {
                            deleteQuoteByInstrument(position);
                        }
                        break;
                    default:
                        break;
                }
                OMM_LOG_DEBUG(_logger, "PositionInfo[" << position.toString() << "]");
            }
            else if (position.prevQuote && position.prevQuote->strategyLocalId == quote_.strategyLocalId)
            {
                position.prevQuote = quote_;
            }
        }
    }
}

void BayesianMMStrategy::processMessage(QuoteRequest const& rfq_)
{
    _eventTriggerTime = getNowTimeNs();
    _currentTriggerEvent = TriggerEvent::Rfq;
    OMM_LOG_INFO(_logger, "Rfq:" << rfq_);
    if (auto it = _instrumentInfoHash.find(rfq_.instrumentId); it != _instrumentInfoHash.end())
    {
        auto& info = *it->second;
        // dev新增
        // 可以关闭某个期限回应询价的功能
        if (info.pExpiryInfo->pExpiry && !info.pExpiryInfo->pExpiry->respondFlag) 
        {
            OMM_LOG_INFO(_logger, "invalid respondFlag =" << info.pExpiryInfo->pExpiry->respondFlag);
            return;
        }

        // dev新增 end
        switch(info.pInstrument->instrumentType)
        {
            case InstrumentType::Options:
                if (strcmp(info.quoteRequestId, rfq_.quoteRequestId) != 0)
                {
                    switch(info.rfqStatus)
                    {
                        case RfqStatus::WaitingForRequest:
                            // 时间都是一个精度值
                            info.quoteRequestGetTime = rfq_.receiveTime;
                            strcpy(info.quoteRequestId, rfq_.quoteRequestId);
                            strcpy(info.internalQuoteRequestId, rfq_.internalQuoteRequestId);
                            if (getNowTimeNs() - info.quoteRequestGetTime > QUOTE_REQUEST_EXPIRY_LIMIT) // > 20s
                            {
                                info.rfqStatus = RfqStatus::WaitingForRequest;
                                OMM_LOG_INFO(_logger,"Quote Request Time Out!");
                                break;
                            }
                            if (info.quote && info.quote->bidSide.orderStatus == PENDING_ADD)
                            {
                                info.rfqStatus = RfqStatus::QuotePendingAdd;
                                OMM_LOG_INFO(_logger, "Leftover Quote, PendingAdd: " << info.pInstrument->instrumentId << ", requestId=" << info.quoteRequestId);
                            }
                            else if (info.quote && info.quote->onMarket())
                            {
                                info.rfqStatus = RfqStatus::QuotePendingDelete;
                                deleteQuoteByInstrument(info);
                                OMM_LOG_INFO(_logger, "Leftover Quote, Deleting: " << info.pInstrument->instrumentId << ", requestId=" << info.quoteRequestId);
                            }
                            else
                            {
                                info.responseBeginTime = info.quoteRequestGetTime + (uint64_t)(info.pInstrument->pExpiry->responseDelaySec) * SECOND_TO_NANOSECOND; // nanosecond
                                info.rfqStatus = RfqStatus::WaitingForQuote;
                                OMM_LOG_INFO(_logger, "Rfq: WaitingForQuote: " << info.pInstrument->instrumentId << ", requestId=" << info.quoteRequestId);
                            }
                            break;
                        default:
                            break;
                    }
                }
                break;
            default:
                break;
        }
    }
}

// dev新增
void BayesianMMStrategy::onBaseMarketData(MarketData const* pMarketData_, ExpiryInfo& expiryInfo_)
{
    _currentTriggerEvent = TriggerEvent::BaseMarketData;
    MarketData const& marketData_ = *pMarketData_;
    // 不同的期限 可能base不同 但是希望同一波行情 相同的base只打印一次
    //OMM_LOG_INFO(_logger, "BaseMarketData[" << ::toString(marketData_) << "]");
    if (marketData_.bids[0]->volume != 0 && marketData_.asks[0]->volume != 0)
    {
        auto pBaseInfo = expiryInfo_.pExpiry->pBaseInstrument->pBaseInfo;
        PriceType baseChg = (pBaseInfo->dynamicBasePrice - pBaseInfo->prevDynamicBasePrice) / expiryInfo_.pExpiry->baseInstrumentMultiplier;
        if (isfinite(expiryInfo_.pExpiry->suggestedMidPrice))
        {
            expiryInfo_.pExpiry->suggestedMidPrice += baseChg;
            expiryInfo_.pExpiry->theoreticalPrice += baseChg;
        }
        else
        {
            expiryInfo_.pExpiry->suggestedMidPrice = NAN;
        }
        if (expiryInfo_.pExpiry->pFutureInstrument)
        {
            expiryInfo_.pExpiry->pFutureInstrument->suggestedMidPrice = expiryInfo_.pExpiry->suggestedMidPrice;
            expiryInfo_.pExpiry->pFutureInstrument->theoreticalPrice = expiryInfo_.pExpiry->theoreticalPrice;
        }
        for (auto& optionPair : expiryInfo_.optionPairs)
        {
            auto pCall = optionPair.pCall->pInstrument;

            auto pPut = optionPair.pPut->pInstrument;
            
            auto gammaChg = 0.5*baseChg*baseChg*pCall->gamma;
            auto callChg = baseChg*pCall->delta + gammaChg;
            auto putChg =  baseChg*pPut->delta + gammaChg;
            pCall->suggestedMidPrice += callChg;
            pPut->suggestedMidPrice += putChg;
            pCall->theoreticalPrice += callChg;
            pPut->theoreticalPrice += putChg;
        }
    }
    else
    {
        expiryInfo_.pExpiry->suggestedMidPrice = NAN;
    }

    quoteByQuote(expiryInfo_);

    for (auto& insInfo : _instrumentInfoVec)
    {
        switch(insInfo.rfqStatus)
        {
            // 适配dev 商品新增逻辑
            case RfqStatus::WaitingForQuote:
                if (_eventTriggerTime > insInfo.responseBeginTime && getNowTimeNs() - insInfo.quoteRequestGetTime <= QUOTE_REQUEST_EXPIRY_LIMIT)
                {
                    respondBothSideByQuote(insInfo);
                }
                else if (getNowTimeNs() - insInfo.quoteRequestGetTime > QUOTE_REQUEST_EXPIRY_LIMIT)
                {
                    insInfo.rfqStatus = RfqStatus::WaitingForRequest;
                    OMM_LOG_INFO(_logger, "Rfq: Responding  Time Out: " << insInfo.pInstrument->instrumentId << ", requestId=" << insInfo.quoteRequestId);
                }
                break;
            // 适配dev 商品新增逻辑end

            case RfqStatus::ResponseOnMarket:
                if (_eventTriggerTime > insInfo.responseExpiryTime)
                {
                    deleteQuoteByInstrument(insInfo);
                    insInfo.rfqStatus = RfqStatus::ResponsePendingDelete;

                    // 适配dev 商品新增逻辑
                    QuoteRequest quoteRequest;
                    quoteRequest.receiveTime = insInfo.quoteRequestGetTime;
                    STRCPY(quoteRequest.quoteRequestId,insInfo.quoteRequestId);
                    STRCPY(quoteRequest.internalQuoteRequestId, insInfo.internalQuoteRequestId);
                    STRCPY(quoteRequest.instrumentId,insInfo.pInstrument->instrumentId);
                    if(insInfo.isExceedMaxSpread == false)
                    {
                        quoteRequest.responsedFlag = true;
			            OrderService::getInstance().pushMessage(quoteRequest);
                        OMM_LOG_INFO(_logger, "Rfq: Responding  Time Success: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                    }
                    else
                    {
                        quoteRequest.responsedFlag = false;
                        OrderService::getInstance().pushMessage(quoteRequest);
                        OMM_LOG_INFO(_logger, "Rfq: Responding  Time Success ExceedMaxSpread: " << quoteRequest.instrumentId << ", requestId=" << quoteRequest.quoteRequestId);
                    }
                    // 适配dev 商品新增逻辑end
                }
                break;
            default:
                break;
        }
    }
}

void BayesianMMStrategy::onHedgeFuturesMarketData(MarketData const* marketData_, ExpiryInfo& expiryInfo_)
{
    _currentTriggerEvent = TriggerEvent::MarketData;
    auto pExpiry = expiryInfo_.pExpiry;
    if (pExpiry && pExpiry->futureHedgeFlag)
    {
        OMM_LOG_INFO(_logger, "HedgeFuturesMarketData[" << ::toString(*marketData_) << "]");
    }
    // 只在这个点位进行对冲
    activeFutureHedge(expiryInfo_.pExpiry->cashDelta, expiryInfo_);
}

void BayesianMMStrategy::activeFutureHedge(double remainingDelta_, ExpiryInfo& expiryInfo_)
{
    auto pExpiry = expiryInfo_.pExpiry;
    // 适配权益修改
    if (pExpiry && pExpiry->futureHedgeFlag)
    {
        // 主力期限不允许小基差对冲
        if (pExpiry && 
             pExpiry->pFutureInstrument &&
              pExpiry->pFutureInstrument != pExpiry->pBaseInstrument &&
               pExpiry->pBaseInstrument &&
                pExpiry->pBaseInstrument->pBaseInfo
              )
        {
            int maxOrderVolume = _maxOrderVolume;
            PriceType S = expiryInfo_.pExpiry->suggestedMidPrice;
            switch(expiryInfo_.pExpiry->pFutureInstrument->tradingStatus)
            {
                case InstrumentTradingStatus::Trading:
                    break;
                default:
                    return;
            }
            PriceType suggestedBid = S;
            PriceType suggestedAsk = S;

            PriceType S0 = expiryInfo_.pExpiry->suggestedMidPrice;
            double deltaHedgeLowerBound = S0 * expiryInfo_.pExpiry->pFutureInstrument->instrumentMultiplier;
            double timeToMaturity = expiryInfo_.pExpiry->daysToExpiry / 365.;
            auto pInstrument = expiryInfo_.pExpiry->pFutureInstrument;
            // portfolioPosition 需要排查的一个字段
            auto position = pInstrument->portfolioPosition[_portfolioId];
            if (remainingDelta_ > deltaHedgeLowerBound)
            {
                if (!isfinite(suggestedAsk))
                {
                    // LOG4CPLUS_WARN(_logger, "Invalid suggested ask, active hedge abort");
                    return;
                }

                for (auto const& entry : expiryInfo_.pExpiry->pFutureInstrument->pMarketData->bids)
                {
                    if (entry->volume == 0) break;
                    PriceType price = entry->price;
                    VolumeType volume = entry->volume;
                    if (S0 * pInstrument->instrumentMultiplier > abs(remainingDelta_))
                    {
                        continue;
                    }
                    if (auto it = _instrumentInfoHash.find(pInstrument->instrumentId); it != _instrumentInfoHash.end())
                    {
                        [[maybe_unused]] auto& insInfo = *it->second;
                        if (position > -expiryInfo_.pExpiry->futureHedgeMaxPosition)
                        {
                            PriceType intercept = max(expiryInfo_.pExpiry->futureHedgeMargin * expiryInfo_.pExpiry->futureHedgeIntercept * timeToMaturity / pInstrument->instrumentMultiplier, expiryInfo_.pExpiry->futureHedgeMinIntercept);

                            PriceType slope = expiryInfo_.pExpiry->futureHedgeMargin * expiryInfo_.pExpiry->futureHedgeSlope * abs(position) / 100 * timeToMaturity / pInstrument->instrumentMultiplier;

                            PriceType basisToOpen = intercept + slope;
                            PriceType basisToClose = slope;

                            if (price - basisToOpen > suggestedAsk
                                    || (position > 0 && price + basisToClose > suggestedAsk))
                            {
                                OMM_LOG_INFO(_logger, "FutureShortOpenBasis:" << basisToOpen << ". FutureShortCloseBasis:" << basisToClose);
                                auto unitDelta = S0 * pInstrument->instrumentMultiplier;
                                while(volume != 0)
                                {
                                    if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
                                    {
                                        OMM_LOG_INFO(_logger, "Futures ask allowed exceeded:" << pInstrument->instrumentId);
                                        break;
                                    }
                                    auto delta = unitDelta * volume;
                                    int hedgeVolume = min<int>(floor(min(delta, abs(remainingDelta_)) / unitDelta), maxOrderVolume);
                                    if (hedgeVolume <= 0)
                                    {
                                        return;
                                    }
                                    if (price != 0)
                                    {
                                        auto strategyLocalId = orderIdGenerator++;
                                        Order order;
                                        STRCPY(order.instrumentId, pInstrument->instrumentId);
                                        order.pInstrument = pInstrument;
                                        order.price = price;
                                        order.volumeOriginalTotal = hedgeVolume;
                                        order.longShort = SHORT_;
                                        order.orderType = LIMIT;
                                        order.matchCondition = FAK;
                                        order.openClose = AUTO_OPEN_CLOSE;
                                        order.exchangeId = pInstrument->exchangeId;
                                        order.strategyLocalId = strategyLocalId;
                                        remainingDelta_ -= (unitDelta * hedgeVolume) * abs(pInstrument->delta);
                                        order.orderMotive = OrderMotive::Hedge;
                                        strcpy(order.comments, "Hedge");
                                        sendOrder(order);
                                        OMM_LOG_INFO(_logger, "FuturePositionInfo[" << insInfo.toString() << "]");
                                        OMM_LOG_INFO(_logger, "ActiveFutureOrder[Future:" << order << "]");
                                        volume -= hedgeVolume;
                                    }
                                }
                            }
                        }
                        else
                        {
                            LOG4CPLUS_WARN(_logger, "Future position reached limit[" << "position=" << position << ", futureHedgemaxPosition=" << expiryInfo_.pExpiry->futureHedgeMaxPosition << "]");
                        }
                    }
                }
            }
            else if (remainingDelta_ < -deltaHedgeLowerBound)
            {
                if (!isfinite(suggestedBid))
                {
                    // LOG4CPLUS_WARN(_logger, "Invalid suggested bid, active hedge abort");
                    return;
                }
                for (auto const& entry : expiryInfo_.pExpiry->pFutureInstrument->pMarketData->asks)
                {
                    if (entry->volume == 0) break;
                    PriceType price = entry->price;
                    VolumeType volume = entry->volume;
                    if (S0 * pInstrument->instrumentMultiplier > abs(remainingDelta_))
                    {
                        continue;
                    }
                    if (auto it = _instrumentInfoHash.find(pInstrument->instrumentId); it != _instrumentInfoHash.end())
                    {
                        [[maybe_unused]] auto& insInfo = *it->second;
                        if (position < expiryInfo_.pExpiry->futureHedgeMaxPosition)
                        {
                            PriceType intercept = max(expiryInfo_.pExpiry->futureHedgeMargin * expiryInfo_.pExpiry->futureHedgeIntercept * timeToMaturity / pInstrument->instrumentMultiplier, expiryInfo_.pExpiry->futureHedgeMinIntercept);
                            PriceType slope = expiryInfo_.pExpiry->futureHedgeMargin * expiryInfo_.pExpiry->futureHedgeSlope * abs(position) / 100 * timeToMaturity / pInstrument->instrumentMultiplier;
                            PriceType basisToOpen = intercept + slope;
                            PriceType basisToClose = slope;
                            if (price + basisToOpen < suggestedBid
                                    || (position < 0 && price - basisToClose < suggestedBid))
                            {
                                OMM_LOG_INFO(_logger, "FutureLongOpenBasis:" << basisToOpen << ". FutureLongCloseBasis:" << basisToClose);
                                auto unitDelta = S0 * pInstrument->instrumentMultiplier;
                                while(volume != 0)
                                {
                                    if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level])
                                    {
                                        LOG4CPLUS_WARN(_logger, "Futures bid allowed exceeded:" << pInstrument->instrumentId);
                                        break;
                                    }
                                    auto delta = unitDelta * volume;
                                    int hedgeVolume = min<int>(floor(min(delta, abs(remainingDelta_)) / unitDelta), maxOrderVolume);
                                    if (hedgeVolume <= 0)
                                    {
                                        return;
                                    }
                                    if (price != 0)
                                    {
                                        auto strategyLocalId = orderIdGenerator++;
                                        Order order;
                                        STRCPY(order.instrumentId, pInstrument->instrumentId);
                                        order.pInstrument = pInstrument;
                                        order.price = price;
                                        order.volumeOriginalTotal = hedgeVolume;
                                        order.longShort = LONG_;
                                        order.orderType = LIMIT;
                                        order.matchCondition = FAK;
                                        order.openClose = AUTO_OPEN_CLOSE;
                                        order.exchangeId = pInstrument->exchangeId;
                                        order.strategyLocalId = strategyLocalId;
                                        order.orderMotive = OrderMotive::Hedge;
                                        strcpy(order.comments, "Hedge");
                                        remainingDelta_ += (unitDelta * hedgeVolume) * abs(pInstrument->delta);
                                        sendOrder(order);
                                        OMM_LOG_INFO(_logger, "FuturePositionInfo[" << insInfo.toString() << "]");
                                        OMM_LOG_INFO(_logger, "ActiveFutureHedgeOrder[Future:" << order << "]");
                                        volume -= hedgeVolume;
                                    }

                                }
                            }
                        }
                        else
                        {
                            LOG4CPLUS_WARN(_logger, "Future position reached limit[" << "position=" << position << ", futureHedgemaxPosition=" << expiryInfo_.pExpiry->futureHedgeMaxPosition << "]");
                        }
                    }
                }
            }
        }
    }
}


// dev新增end

BayesianMMStrategy::InstrumentInfo::InstrumentInfo(Instrument* pInstrument_) : 
    pInstrument(pInstrument_),
    minimumTick(pInstrument_->minimumTick),
    upperLimit(pInstrument->upperLimit.load()),
    lowerLimit(pInstrument->lowerLimit.load())
{
}

// dev新增
void BayesianMMStrategy::quoteByQuote(ExpiryInfo& expiryInfo_)
{
    for (auto& optionPair : expiryInfo_.optionPairs)
    {
        auto quoteInstrument = [this, &expiryInfo_](InstrumentInfo& instrumentInfo)
        {
            instrumentInfo.sendNumPerCycle = 0;
            auto& instrument = *instrumentInfo.pInstrument;
            // dev新增点位 和商品目前结构不同
            if (expiryInfo_.pExpiry->hitFlag)
            {
                sendHitOrders(instrumentInfo);
            }
            switch(instrument.instrumentType)
            {
                case InstrumentType::Options:
                    switch(instrumentInfo.rfqStatus)
                    {
                        case RfqStatus::WaitingForRequest:
                            quoteBothSideByQuoteOrder(instrumentInfo);
                            break;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
        };
        quoteInstrument(*optionPair.pCall);
        quoteInstrument(*optionPair.pPut);
    }
}
// dev新增end

void BayesianMMStrategy::quoteBothSideByQuoteOrder(InstrumentInfo& instrumentInfo_)
{
    if (!instrumentInfo_.pInstrument || !instrumentInfo_.pInstrument->pExpiry) return;

    // makevolume适配代码 todo 需要考虑位置合理性

    if ((instrumentInfo_.pInstrument->_insPriceSuggestor == PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME)
        && (instrumentInfo_.pInstrument->pExpiry->dimingFlag == false))
    {
        quoteBothSideByQuote(instrumentInfo_);
        makeVolumeBothSideByOrder(instrumentInfo_);
    }
    else
    {
        // suggestPrice切换时清理遗留铺单order
        if (instrumentInfo_.hasMakeVolumeOrders)
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
            deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
        }
        quoteBothSideByQuote(instrumentInfo_);
    }
}

void BayesianMMStrategy::makeVolumeBothSideByOrder(InstrumentInfo& instrumentInfo_)
{
    auto& instrument = *instrumentInfo_.pInstrument;
    // retries打满后，不做order铺单报撤单操作
    if (instrument.retries[_level] <= instrument.maxRetries[_level])
    {
        // 连续报价改为询价时，撤铺单
        if (instrument.isOnlyResponding || !instrument.pExpiry->quoteFlag)
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
            deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
            return;
        }
        if (instrumentInfo_.orderSpreadRatio != instrument.orderSpreadRatio
            || instrumentInfo_.orderLots != instrument.orderLots)
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
            deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
            instrumentInfo_.orderSpreadRatio = instrument.orderSpreadRatio;
            instrumentInfo_.orderLots = instrument.orderLots;
        }

        PriceType halfTick = instrumentInfo_.minimumTick * 0.5;
        auto suggestedMid = instrument.suggestedMidPrice;
        PriceType newOrderBidPrice; 
        PriceType newOrderAskPrice; 
        tie(newOrderBidPrice, newOrderAskPrice) = suggestMakeVolumeOrderPrice(instrumentInfo_);
        if (isnan(newOrderBidPrice) || isnan(newOrderAskPrice) || newOrderBidPrice < instrument.lowerLimit - halfTick || newOrderAskPrice > instrument.upperLimit + halfTick)
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
            deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
            return;
        }

        if (instrument.bidSideTradingFlag[_level])
        {
            if (instrumentInfo_.longOrderMap.size() == 0)
            {   // 没有order报单，直接报单
                if (instrument.bidSideTraded[_level] < instrument.bidSideTradesAllowed[_level])
                {
                    sendOrderByInstrument(instrumentInfo_, LongShort::LONG_, newOrderBidPrice);
                }
            }
            else
            {
                bool isHasDelete = false;
                // 买单价格>suggested mid + nearThresh * minspread
                auto const& oldOrderBidPrice = instrumentInfo_.makeVolumeOrderBidPrice;
                if (oldOrderBidPrice > suggestedMid + instrument.nearThresh * instrument.minBidSpread)
                {
                    if (newOrderBidPrice < oldOrderBidPrice - halfTick)
                    {   // 只做撤单，下一个触发周期报单
                        deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
                        isHasDelete = true;
                        OMM_LOG_INFO(_logger, "delete order, newOrderBidPrice:" << newOrderBidPrice << " oldOrderBidPrice:" << oldOrderBidPrice);
                    }
                }
                // instrument.nearThresh可取任意值，故不使用else if
                if (!isHasDelete && oldOrderBidPrice < suggestedMid - instrument.farThresh * instrument.minimumTick - instrument.orderSpreadRatio * instrument.minBidSpread)
                {
                    if (newOrderBidPrice > oldOrderBidPrice + halfTick)
                    {   // 只做撤单，一个触发周期报单
                        deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
                        isHasDelete = true;
                        OMM_LOG_INFO(_logger, "delete order, newOrderBidPrice:" << newOrderBidPrice << " oldOrderBidPrice:" << oldOrderBidPrice);
                    }
                }

                if (!isHasDelete)
                {
                    int volumeTotal = 0;
                    for (auto const& item : instrumentInfo_.longOrderMap)
                    {
                        volumeTotal += item.second.volumeTotal; 
                    }
                    if (volumeTotal < instrument.orderMinLots)
                    {
                        deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
                    }
                }
            }
        }
        else
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
        }

        if (instrument.askSideTradingFlag[_level])
        {
            if (instrumentInfo_.shortOrderMap.size() == 0)
            {   // 没有order报单，直接报单
                if (instrument.askSideTraded[_level] < instrument.askSideTradesAllowed[_level])
                {
                    sendOrderByInstrument(instrumentInfo_, LongShort::SHORT_, newOrderAskPrice);
                }
            }
            else
            {   // 有order报单
                bool isHasDelete = false;
                // 卖单价格<suggested mid – nearThresh * minAskSpread
                auto const& oldOrderAskPrice = instrumentInfo_.makeVolumeOrderAskPrice;
                if (oldOrderAskPrice < suggestedMid - instrument.nearThresh * instrument.minAskSpread)
                {
                    if (newOrderAskPrice > oldOrderAskPrice + halfTick)
                    {
                        deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
                        isHasDelete = true;
                        OMM_LOG_INFO(_logger, "delete order, newOrderAskPrice:" << newOrderAskPrice << " oldOrderAskPrice:" << oldOrderAskPrice);
                    }
                }
                if (!isHasDelete && oldOrderAskPrice > suggestedMid + instrument.farThresh * instrument.minimumTick + instrument.orderSpreadRatio * instrument.minAskSpread)
                {
                    if (newOrderAskPrice < oldOrderAskPrice - halfTick)
                    {
                        deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
                        isHasDelete = true;
                        OMM_LOG_INFO(_logger, "delete order, newOrderAskPrice:" << newOrderAskPrice << " oldOrderAskPrice:" << oldOrderAskPrice);
                    }
                }

                if (!isHasDelete)
                {
                    int volumeTotal = 0;
                    for (auto const& item : instrumentInfo_.shortOrderMap)
                    {
                        volumeTotal += item.second.volumeTotal; 
                    }
                    if (volumeTotal < instrument.orderMinLots)
                    {
                        deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
                    }
                }
            }
        }
        else
        {
            deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
        }
    }
}

bool BayesianMMStrategy::sendOrderByInstrument(InstrumentInfo& instrumentInfo_, LongShort longShort, PriceType price)
{
    switch(instrumentInfo_.pInstrument->tradingStatus)
    {
        case InstrumentTradingStatus::Trading:
            break;
        default:
            return false;
    }
    if (instrumentInfo_.sendNumPerCycle > SEND_MAXNUM_PERCYCLE)
    {
        return false;
    }
    auto& instrument = *instrumentInfo_.pInstrument;
    auto const& orderLots = instrument.orderLots;
    auto const& orderMinLots = instrument.orderMinLots;
    PriceType halfTick = instrumentInfo_.minimumTick * 0.5;
    if (orderLots <= 0 || orderMinLots > orderLots || !isfinite(price) || price < instrument.lowerLimit - halfTick || price > instrument.upperLimit + halfTick)
    {
        LOG4CPLUS_ERROR(_logger, "[invalid price or lots]" << instrument.instrumentId << " orderLots:" << orderLots << " orderMinLots:" << orderMinLots);
        return false;
    }
    auto const& riskParam = RiskControllerManager::getInstance().getRiskControlParameters(instrument.instrumentId);
    uint32_t volumeLimit = riskParam.volumeLimit;

    int residue = orderLots;
    bool isSendOk = false;
    int sendVolume = 0;
    while (residue > 0)
    {
        sendVolume = 0;
        if (residue >= volumeLimit)
        {
            sendVolume = volumeLimit;
            residue -= volumeLimit;
        }
        else
        {
            sendVolume = residue;
            residue = 0;
        }

        auto strategyLocalId = orderIdGenerator++;
        Order order;
        STRCPY(order.instrumentId, instrument.instrumentId);
        order.pInstrument = instrumentInfo_.pInstrument;
        order.price = price;
        order.volumeOriginalTotal = sendVolume;
        order.longShort = longShort;
        order.orderType = LIMIT;
        order.matchCondition = GFD;
        order.openClose = AUTO_OPEN_CLOSE;
        order.exchangeId = instrument.exchangeId;
        order.strategyLocalId = strategyLocalId;
        order.orderMotive = OrderMotive::MakeVolume;
        order.sender = this;
        strcpy(order.comments, "makeVolume");

        if (sendOrder(order))
        {
            instrumentInfo_.hasMakeVolumeOrders = true;

            if (LongShort::LONG_ == longShort)
            {
                instrumentInfo_.makeVolumeOrderBidPrice = price;
                instrument.makeVolumeBidOrderPrice = price;
                instrument.makeVolumeBidOrderVolume += sendVolume;
                instrumentInfo_.longOrderMap.emplace(strategyLocalId, order);
            }
            else if (LongShort::SHORT_ == longShort)
            {
                instrumentInfo_.makeVolumeOrderAskPrice = price;
                instrument.makeVolumeAskOrderPrice = price;
                instrument.makeVolumeAskOrderVolume += sendVolume;
                instrumentInfo_.shortOrderMap.emplace(strategyLocalId, order);
            }
            isSendOk = true;
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "SendOrder Error");
        }
    }

    if (isSendOk)
    {
        instrumentInfo_.sendNumPerCycle += 1;
    }

    return true;
}

// 删除铺单order单
void BayesianMMStrategy::deleteOrderByInstrument(InstrumentInfo & instrumentInfo_, LongShort longShort)
{
    if (LongShort::LONG_ == longShort && instrumentInfo_.longOrderMap.size() == 0)
    {
        return;
    }
    if (LongShort::SHORT_ == longShort && instrumentInfo_.shortOrderMap.size() == 0)
    {
        return;
    }
    auto& instrument = *instrumentInfo_.pInstrument;
    if (instrument.retries[_level] <= instrument.maxRetries[_level])
    {
        switch(instrumentInfo_.pInstrument->tradingStatus)
        {
            case InstrumentTradingStatus::PreStart:
            case InstrumentTradingStatus::MidBreak:
            case InstrumentTradingStatus::Close:
            case InstrumentTradingStatus::OpenAuction:
            case InstrumentTradingStatus::CloseAuction:
            case InstrumentTradingStatus::Auction:
            case InstrumentTradingStatus::Unknown:
                break;
            default:
            {
                if (LongShort::LONG_ == longShort)
                {
                    for (auto& item : instrumentInfo_.longOrderMap)
                    {
                        auto& order = item.second;
                        switch (order.orderStatus)
                        {
                            case OrderStatus::EXCHANGE_ORDER:
                            case OrderStatus::PARTIAL_FILLED:
                                deleteOrder(order);
                                break;
                            default:
                                break;
                        }
                    }
                }
                else if (LongShort::SHORT_ == longShort)
                {
                    for (auto& item : instrumentInfo_.shortOrderMap)
                    {
                        auto& order = item.second;
                        switch (order.orderStatus)
                        {
                            case OrderStatus::EXCHANGE_ORDER:
                            case OrderStatus::PARTIAL_FILLED:
                                deleteOrder(order);
                                break;
                            default:
                                break;
                        }
                    }
                }

                break;
            }
        }
    }
}

void BayesianMMStrategy::quoteBothSideByQuote(InstrumentInfo& instrumentInfo_)
{
    auto& instrument = *instrumentInfo_.pInstrument;
    if (instrument.retries[_level] <= instrument.maxRetries[_level])
    {
        if (!instrumentInfo_.quote || instrumentInfo_.quote->terminated())
        {
            if (instrument.bidSideTradingFlag[_level]
                 && instrument.askSideTradingFlag[_level]
                  && !instrument.isOnlyResponding
                   && instrument.pExpiry->quoteFlag )
                    // 这个地方不需要pExpiry->respondFlag
            {
                switch(instrument.tradingStatus)
                {
                    case InstrumentTradingStatus::Trading:
                    case InstrumentTradingStatus::OpenAuction:
                    case InstrumentTradingStatus::CloseAuction:
                    case InstrumentTradingStatus::Auction:
                    case InstrumentTradingStatus::SupervisedStop:
                        if (instrument.bidSideTraded[_level] < instrument.bidSideTradesAllowed[_level]
                             && instrument.askSideTraded[_level] < instrument.askSideTradesAllowed[_level])
                        {
                            tie(instrumentInfo_.suggestedBid, instrumentInfo_.suggestedAsk) = suggestPrice(instrumentInfo_, false);
                            sendQuoteByInstrument(instrumentInfo_);
                        }
                        break;
                    default:
                        break;
                }
            }
        }
        else if (instrumentInfo_.quote->onMarket())
        {
            if (isAuction(instrument))
            {
                return;
            }
            if (instrument.bidSideTradingFlag[_level] && 
                 instrument.askSideTradingFlag[_level] && 
                  !instrument.isOnlyResponding && 
                   instrument.pExpiry->quoteFlag)
                    // 这个地方不需要 pExpiry->respondFlag
            {
                if (instrument.bidSideTraded[_level] < instrument.bidSideTradesAllowed[_level]
                        && instrument.askSideTraded[_level] < instrument.askSideTradesAllowed[_level])
                {
                    tie(instrumentInfo_.suggestedBid, instrumentInfo_.suggestedAsk) = suggestPrice(instrumentInfo_, false);
                    if (requoteNeeded(instrumentInfo_))
                    {
                        if (isQuoteDeleteRequired())
                        {
                            deleteQuoteByInstrument(instrumentInfo_);
                        }
                        else if (!isfinite(instrumentInfo_.suggestedBid)
                                || !isfinite(instrumentInfo_.suggestedAsk)
                                || instrumentInfo_.suggestedBid < instrument.lowerLimit
                                || instrumentInfo_.suggestedAsk > instrument.upperLimit
                                || instrumentInfo_.quote->bidSide.volumeOriginalTotal == 0
                                )
                        {
                            // LOG4CPLUS_WARN(_logger, "Deleting quote due to invalid suggest price,Bid:" << instrumentInfo_.suggestedBid << " Ask:" << instrumentInfo_.suggestedAsk << " " << instrumentInfo_.pInstrument->instrumentId << " lowerLimit:" << instrument.lowerLimit << " upperLimit:" << instrument.upperLimit );
                            deleteQuoteByInstrument(instrumentInfo_);
                        }
                        else
                        {
                            sendQuoteByInstrument(instrumentInfo_);
                        }
                    }
                }
                // 有差异
                else if (instrumentInfo_.quote->bidSide.volumeTotal > 0 && instrumentInfo_.quote->askSide.volumeTotal > 0)
                {
                    deleteQuoteByInstrument(instrumentInfo_);
                }else if (instrumentInfo_.quote->bidSide.volumeTotal > 0 && bidRequoteNeeded(instrumentInfo_))
                {
                    deleteQuoteByInstrument(instrumentInfo_);
                }else if (instrumentInfo_.quote->askSide.volumeTotal > 0 && askRequoteNeeded(instrumentInfo_))
                {
                    deleteQuoteByInstrument(instrumentInfo_);
                }
            }
            else
            {
                deleteQuoteByInstrument(instrumentInfo_);
            }
        }
    }
}

void BayesianMMStrategy::respondBothSideByQuote(InstrumentInfo& instrumentInfo_)
{
    Instrument& instrument = *instrumentInfo_.pInstrument;
    if (
            instrument.bidSideTradingFlag[_level]
             && instrument.askSideTradingFlag[_level]
              && instrument.bidSideTraded[_level] < instrument.bidSideTradesAllowed[_level]
               && instrument.askSideTraded[_level] < instrument.askSideTradesAllowed[_level]
                && instrument.retries[_level] < instrument.maxRetries[_level]
       )
    {
        instrumentInfo_.responseRemainingNanosec = instrument.pExpiry->obligatedResponseSec.count() * SECOND_TO_NANOSECOND;
        tie(instrumentInfo_.suggestedBid, instrumentInfo_.suggestedAsk) = suggestPrice(instrumentInfo_, true);

        instrumentInfo_.rfqStatus = RfqStatus::ResponsePendingAdd;
        if (sendQuoteByInstrument(instrumentInfo_,true))
        {
            OMM_LOG_INFO(_logger, "Start Responding: " << instrument.instrumentId << ", requestId=" << instrumentInfo_.quoteRequestId);
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "Rfq: Responding Fail:" << instrument.instrumentId << ", requestId=" << instrumentInfo_.quoteRequestId);
            instrumentInfo_.rfqStatus = RfqStatus::WaitingForRequest;
        }
    }
    else
    {
        instrumentInfo_.rfqStatus = RfqStatus::WaitingForRequest;
        LOG4CPLUS_WARN(_logger, "Rfq: Responding Fail: " << instrument.instrumentId << ", requestId=" << instrumentInfo_.quoteRequestId);
    }
}

bool BayesianMMStrategy::sendQuoteByInstrument(InstrumentInfo & instrumentInfo_, bool isResponse)
{
    PriceType halfTick = instrumentInfo_.minimumTick * 0.5;
    auto& instrument = *instrumentInfo_.pInstrument;
    Quote quote;
    quote.bidSide.orderStatus = PENDING_ADD;
    quote.askSide.orderStatus = PENDING_ADD;
    strcpy(quote.instrumentId, instrument.instrumentId);
    quote.pInstrument = instrumentInfo_.pInstrument;
    quote.exchangeId = instrument.exchangeId;
    if (!isfinite(instrumentInfo_.suggestedAsk))
    {
        //LOG4CPLUS_WARN(_logger, "[invalid price]suggestedAsk is nan, " << instrument.instrumentId);
        instrument.errorId[_level] = ERROR_ID_INVALID_PRICE;
        return false;
    }
    quote.askSide.price = instrumentInfo_.suggestedAsk; 
    if (isAuction(instrument))
    {
        quote.askSide.volumeOriginalTotal = 1;
        PriceType tick = instrumentInfo_.minimumTick;
        quote.askSide.price = max<PriceType>(min<PriceType>(quote.askSide.price, instrument.upperLimit), instrument.lowerLimit + tick);
    }
    else
    {
        if(isResponse)
        {
	        STRCPY(quote.quoteRequestId, instrumentInfo_.quoteRequestId);
            quote.askSide.volumeOriginalTotal = instrument.pExpiry->obligationLots;
        }
        else
        {
            quote.askSide.volumeOriginalTotal = instrument.lots[_level];
        }
    }
    if (instrumentInfo_.suggestedAsk > instrument.upperLimit + halfTick)
    {
        quote.askSide.volumeOriginalTotal = 0;
        //LOG4CPLUS_ERROR(_logger, "[invalid price]suggestedAsk > upperLimit, " << instrument.instrumentId << " instrumentInfo_.suggestedAsk:" << instrumentInfo_.suggestedAsk << " instrument.upperLimit:" << instrument.upperLimit);
        instrument.errorId[_level] = ERROR_ID_INVALID_PRICE;
        return false;
    }
    quote.askSide.volumeTotal = quote.askSide.volumeOriginalTotal;

    if (!isfinite(instrumentInfo_.suggestedBid)) 
    {
        //LOG4CPLUS_ERROR(_logger, "[invalid price]suggestedBid is nan, " << instrument.instrumentId);
        instrument.errorId[_level] = ERROR_ID_INVALID_PRICE;
        return false;
    }
    quote.bidSide.price = instrumentInfo_.suggestedBid;
    if (isAuction(instrument))
    {
        quote.bidSide.volumeOriginalTotal = 1;
        PriceType tick = instrumentInfo_.minimumTick;
        quote.bidSide.price = min<PriceType>(max<PriceType>(quote.bidSide.price, instrument.lowerLimit), instrument.upperLimit  - tick);
    }
    else
    {
        if(isResponse)
            quote.bidSide.volumeOriginalTotal = instrument.pExpiry->obligationLots;
        else
            quote.bidSide.volumeOriginalTotal = instrument.lots[_level];
    }

    if (instrumentInfo_.suggestedBid < instrument.lowerLimit - halfTick)
    {
        quote.bidSide.volumeOriginalTotal = 0;
        //LOG4CPLUS_ERROR(_logger, "[invalid price]suggestedBid < lowerLimit, " << instrument.instrumentId << " instrumentInfo_.suggestedBid:" << instrumentInfo_.suggestedBid << " instrument.lowerLimit:" << instrument.lowerLimit);
        if(instrument.exchangeId != ExchangeId::DCE)
        {
            instrument.errorId[_level] = ERROR_ID_INVALID_PRICE;
            return false;
        }
        else
        {
            quote.bidSide.price = 0;
        }
    }
    quote.bidSide.volumeTotal = quote.bidSide.volumeOriginalTotal;

    if (quote.bidSide.volumeOriginalTotal == 0
        && quote.askSide.volumeOriginalTotal == 0) 
    {
        instrument.errorId[_level] = ERROR_ID_INVALID_QUOTE;
        return false;
    }

    if (quote.bidSide.volumeOriginalTotal < 0
        || quote.askSide.volumeOriginalTotal < 0)
    {
        instrument.errorId[_level] = ERROR_ID_INVALID_QUOTE;
        return false;
    }

    quote.strategyLocalId = orderIdGenerator++;

    quote.bidSide.openClose = OpenClose::AUTO_OPEN_CLOSE;
    quote.askSide.openClose = OpenClose::AUTO_OPEN_CLOSE;

    if (instrumentInfo_.quote && !instrumentInfo_.quote->terminated())
    {
        instrumentInfo_.prevQuote = *instrumentInfo_.quote;
        quote.prevInternalId = instrumentInfo_.prevQuote->internalId; 
    }
    quote.sender = this;
    instrumentInfo_.quote = quote;
    strcpy(quote.comments, "MM");

    quote.createTriggerEvent = _currentTriggerEvent;
    quote.createTriggerTime = _eventTriggerTime;

    quote.basePrice = OptionPricingUtility::getS0(instrument);
    if (auto pExpiry = instrument.pExpiry; pExpiry)
    {
        quote.baseOffset = pExpiry->baseOffset;
        if (pExpiry->pBaseInstrument && pExpiry->pBaseInstrument->pBaseInfo)
        {
            auto pBaseInfo = pExpiry->pBaseInstrument->pBaseInfo;
            quote.dynamicBasePrice = pBaseInfo->dynamicBasePrice / pExpiry->baseInstrumentMultiplier;
        }
        quote.basePenalty = pExpiry->basePenalty;
    }
    quote.suggestedMidPrice = instrument.suggestedMidPrice;
    quote.minBidSpread = instrument.minBidSpread;
    quote.minAskSpread = instrument.minAskSpread;

    quote.vega = instrument.vega;
    quote.delta = instrument.shadowDelta;

    sendQuote(quote);
    instrument.errorId[_level] = ERROR_ID_NO_ERROR; 
    return true;
}

inline
void BayesianMMStrategy::deleteQuoteByInstrument(InstrumentInfo & instrumentInfo_)
{
    switch(instrumentInfo_.pInstrument->tradingStatus)
    {
        case InstrumentTradingStatus::PreStart:
        case InstrumentTradingStatus::MidBreak:
        case InstrumentTradingStatus::Close:
        case InstrumentTradingStatus::OpenAuction:
        case InstrumentTradingStatus::CloseAuction:
        case InstrumentTradingStatus::Auction:
        case InstrumentTradingStatus::Unknown:
            break;
        default:
            if (instrumentInfo_.quote)
            {
                auto& quote = *instrumentInfo_.quote;
                quote.cancelTriggerEvent = _currentTriggerEvent;
                quote.cancelTriggerTime = _eventTriggerTime;
                deleteQuote(quote.internalId, quote);
            }
            break;
    }
}
inline
bool BayesianMMStrategy::isAuction(Instrument const& instrument_)
{
    switch(instrument_.tradingStatus)
    {
        case InstrumentTradingStatus::OpenAuction:
        case InstrumentTradingStatus::SupervisedStop:
        case InstrumentTradingStatus::CloseAuction:
        case InstrumentTradingStatus::Auction:
            return true;
        default:
            return false;
    }
}

inline
bool BayesianMMStrategy::requoteNeeded(InstrumentInfo const& instrumentInfo_)
{
    return bidRequoteNeeded(instrumentInfo_) || askRequoteNeeded(instrumentInfo_);
}

inline
bool BayesianMMStrategy::bidRequoteNeeded(InstrumentInfo const& instrumentInfo_)
{
    //dev新增
    auto& instrument = *instrumentInfo_.pInstrument;
    auto pExpiry = instrument.pExpiry;
    auto pBaseInfo = pExpiry->pBaseInstrument->pBaseInfo;
    auto suggestedMid = instrument.suggestedMidPrice;
    //dev新增end

    // auto suggestedMid = instrumentInfo_.suggestedMid;
    if (isnan(suggestedMid))
    {
        return true;
    }
    // auto& instrument = *instrumentInfo_.pInstrument;
    PriceType halfTickSize = instrument.minimumTick / 2;
    PriceType currentPrice = NAN;
    VolumeType currentVolume = 0;
    VolumeType currentOriginalVolume = 0;//商品特有
    if (instrumentInfo_.quote)
    {
        currentPrice = instrumentInfo_.quote->bidSide.price;
        currentVolume = instrumentInfo_.quote->bidSide.volumeTotal;
        currentOriginalVolume = instrumentInfo_.quote->bidSide.volumeOriginalTotal;
    }
    if(instrument.exchangeId != ExchangeId::DCE)
    {
        if (currentVolume < instrument.minVolume)
        {
            return true;
        }
    }
    else
    {
        if(currentOriginalVolume != 0 && currentVolume < instrument.minVolume)
        {
            return true;
        }
        else if(currentOriginalVolume == 0)
        {
            if (instrumentInfo_.suggestedBid < instrument.lowerLimit - instrumentInfo_.minimumTick * 0.5)
            {
                return false;
            }
            else
            {
                return true;
            }
        }
    }
    if (!isfinite(currentPrice))
    {
        return true;
    }

    PriceType safeBidSpread = 0;
    switch(instrument.isCall)
    {
        case CALL:
            safeBidSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        case PUT:
            safeBidSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        default:
            break;
    }

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_JOIN:
        p = THEORETICAL_PRICE_WITH_JOIN;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_DIMING:
        p = THEORETICAL_PRICE_WITH_DIMING;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_FOLLOW_MARKET:
        p = FOLLOW_THE_MARKET;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break; 
    case PriceSuggestorSimple::INS_BS_JOIN:
        p = BS_JOIN;
        break;
    default:
        break;
    }

    if (pExpiry->dimingFlag)
    {
        p = THEORETICAL_PRICE_WITH_DIMING;
    }

    double minBidSpread = NAN;
    if (p == THEORETICAL_PRICE_WITH_DIMING)
    {
        minBidSpread = max<PriceType>(instrument.minBidSpread * instrument.pExpiry->dimingMultiplier, safeBidSpread);
    }
    else
    {
        minBidSpread = max<PriceType>(instrument.minBidSpread, safeBidSpread);
    }
    PriceType maxBidSpread = minBidSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType maxSuggestedBid = round2Tick(suggestedMid - minBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType minSuggestedBid = round2Tick(suggestedMid - maxBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }

    switch(p)
    {
        case BLACK_SCHOLES:
            if (currentPrice < maxSuggestedBid + halfTickSize
                    && currentPrice > minSuggestedBid - halfTickSize)
            {
                return false;
            }
            else
            {
                return true;
            }
            break;
        case THEORETICAL_PRICE_WITH_DIMING:
            if (!pMd) return false;

            if (currentPrice < maxSuggestedBid + halfTickSize
                    && currentPrice > minSuggestedBid - halfTickSize)
            {
                return false;
            }
            else if (currentPrice < minSuggestedBid - halfTickSize)
            {
                if (pMd->bids[0]->volume == 0)
                {
                    if ((currentPrice - (instrument.lowerLimit + instrument.minimumTick)) < halfTickSize)
                    {
                        return false;
                    }
                    else
                    {
                        return true;
                    }
                }
                else if (currentPrice < pMd->bids[0]->price + halfTickSize)
                {
                    return true;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                return true;
            }
            break;
        case FOLLOW_THE_MARKET:
            if (!pMd) return false;
            return false;
            break;
        case THEORETICAL_PRICE_WITH_JOIN:
        {
            if (!pMd) return false;

            if (currentPrice < maxSuggestedBid + halfTickSize
                    && currentPrice > minSuggestedBid - halfTickSize)
            {
                if (pMd->bids[0]->price >= (currentPrice - halfTickSize)) 
                {
                    return false;
                }
                else if (pMd->bids[0]->volume == 0 && abs(currentPrice - pMd->pInstrument->lowerLimit) < halfTickSize)
                {
                    return false;
                }
                else
                {
                    return true;
                }
            }
            else
            {
                if (abs(currentPrice - pMd->bids[0]->price) < halfTickSize
                    && pMd->bids[0]->price <= minSuggestedBid - halfTickSize)
                {
                    return false;
                }
                else if (pMd->bids[0]->volume == 0 && abs(currentPrice - pMd->pInstrument->lowerLimit) < halfTickSize)
                {
                    return false;
                }
                else
                {
                    return true;
                }
            }
            break;
        }
        case MAKE_VOLUME:
        {
            if (currentPrice > suggestedMid + instrument.nearThresh * instrument.minBidSpread)
            {
                if (instrumentInfo_.suggestedBid < currentPrice - halfTickSize)
                {
                    return true;
                }
            }
            if (currentPrice < suggestedMid - instrument.minBidSpread - instrument.farThresh * instrument.minimumTick)
            {
                PriceType currentAskPrice = NAN;
                if (instrumentInfo_.quote)
                {
                    currentAskPrice = instrumentInfo_.quote->askSide.price;
                }
                if (!isfinite(currentAskPrice))
                {
                    return true;
                }
                if (instrumentInfo_.suggestedBid > currentPrice + halfTickSize 
                    && instrumentInfo_.suggestedAsk < currentAskPrice - halfTickSize)
                {
                    return true;
                }
            }
            return false;
            break;
        }
        case BS_JOIN:
            if (!pMd) return false;
            //区间2
            if (currentPrice < maxSuggestedBid + halfTickSize && currentPrice > minSuggestedBid - halfTickSize)
            {
                return false;
            }
            //区间1(我们的买价格太低了，别人上去了，我们跟)
            else if (currentPrice < minSuggestedBid - halfTickSize)
            {
                if (pMd->bids[0]->volume == 0)
                {
                    if (currentPrice - instrument.lowerLimit < halfTickSize) //这里跟diming不一样，跟lowerlimit比，而不是跟lowerlimit+tick比
                    {
                        return false;
                    }
                    else
                    {
                        return true;
                    }
                }
                else if(currentPrice < pMd->bids[0]->price - halfTickSize)//这里跟diming不一样, +halfTickSize改成-halfTickSize
                {
                    return true;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                return true;
            }
            break;
        default:
            break;
    }
    return true;
}

inline
bool BayesianMMStrategy::askRequoteNeeded(InstrumentInfo const& instrumentInfo_)
{
    auto& instrument = *instrumentInfo_.pInstrument;
    auto pExpiry = instrument.pExpiry;
    auto pBaseInfo = pExpiry->pBaseInstrument->pBaseInfo;
    auto suggestedMid = instrument.suggestedMidPrice;
    
    if (isnan(suggestedMid))
    {
        return true;
    }
    PriceType halfTickSize = instrument.minimumTick / 2;
    PriceType currentPrice = NAN;
    VolumeType currentVolume = 0;
    if (instrumentInfo_.quote)
    {
        currentPrice = instrumentInfo_.quote->askSide.price;
        currentVolume = instrumentInfo_.quote->askSide.volumeTotal;
    }
    if (currentVolume < instrument.minVolume)
    {
        return true;
    }
    if (!isfinite(currentPrice))
    {
        return true;
    }

    PriceType safeAskSpread = 0;
    switch(instrument.isCall)
    {
        case CALL:
            safeAskSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        case PUT:
            safeAskSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        default:
            break;
    }

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_JOIN:
        p = THEORETICAL_PRICE_WITH_JOIN;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_DIMING:
        p = THEORETICAL_PRICE_WITH_DIMING;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_FOLLOW_MARKET:
        p = FOLLOW_THE_MARKET;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break; 
    case PriceSuggestorSimple::INS_BS_JOIN:
        p = BS_JOIN;
        break;
    default:
        break;
    }
    
    if (pExpiry->dimingFlag)
    {
        p = THEORETICAL_PRICE_WITH_DIMING;
    }

    double minAskSpread = NAN;
    if (p == THEORETICAL_PRICE_WITH_DIMING)
    {
        minAskSpread = max<PriceType>(instrument.minAskSpread * instrument.pExpiry->dimingMultiplier, safeAskSpread);
    }
    else
    {
        minAskSpread = max<PriceType>(instrument.minAskSpread, safeAskSpread);
    }

    PriceType maxAskSpread = minAskSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType minSuggestedAsk = round2Tick(suggestedMid + minAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType maxSuggestedAsk = round2Tick(suggestedMid + maxAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }
    
    switch(p)
    {
        case BLACK_SCHOLES:
            if (currentPrice > minSuggestedAsk - halfTickSize
                    && currentPrice < maxSuggestedAsk + halfTickSize)
            {
                return false;
            }
            else
            {
                return true;
            }
            break;
        case THEORETICAL_PRICE_WITH_DIMING:
            if (!pMd) return false;
            if (currentPrice > minSuggestedAsk - halfTickSize
                    && currentPrice < maxSuggestedAsk + halfTickSize)
            {
                return false;
            }
            else if (currentPrice > maxSuggestedAsk + halfTickSize)
            {
                if (pMd->asks[0]->volume == 0)
                {
                    if ((currentPrice - (instrument.upperLimit - instrument.minimumTick)) < halfTickSize)
                    {
                        return false;
                    }
                    else
                    {
                        return true;
                    }
                }
                else if (currentPrice > pMd->asks[0]->price - halfTickSize)
                {
                    return true;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                return true;
            }
            break;
        case FOLLOW_THE_MARKET:
            if (!pMd) return false;
            return false;
            break;
        case THEORETICAL_PRICE_WITH_JOIN:
        {
            if (!pMd) return false;
            if (currentPrice > minSuggestedAsk - halfTickSize
                    && currentPrice < maxSuggestedAsk + halfTickSize)
            {
                if (pMd->asks[0]->price <= (currentPrice + halfTickSize))
                {
                    return false;
                }
                else
                {
                    return true;
                }
            }
            else
            {
                if (abs(currentPrice - pMd->asks[0]->price) < halfTickSize
                    && pMd->asks[0]->price >= (maxSuggestedAsk + halfTickSize))
                {
                    return false;
                }
                else
                {
                    return true;
                }
                
            }
            break;
        }
        case MAKE_VOLUME:
        {
            if (currentPrice < suggestedMid - instrument.nearThresh * instrument.minAskSpread)
            {
                if (instrumentInfo_.suggestedAsk > currentPrice + halfTickSize)
                {
                    return true;
                }
            }
            if (currentPrice > suggestedMid + instrument.minAskSpread + instrument.farThresh * instrument.minimumTick)
            { 
                PriceType currentBidPrice = NAN;
                if (instrumentInfo_.quote)
                {
                    currentBidPrice = instrumentInfo_.quote->bidSide.price;
                }
                if (!isfinite(currentBidPrice))
                {
                    return true;
                }
                if (instrumentInfo_.suggestedAsk < currentPrice - halfTickSize
                    && instrumentInfo_.suggestedBid > currentBidPrice + halfTickSize)
                {
                    return true;
                }
            }
            return false;
            break;
        }
        case BS_JOIN:
            if (!pMd) return false;
            if (currentPrice > minSuggestedAsk - halfTickSize && currentPrice < maxSuggestedAsk + halfTickSize)
            {
                return false;
            }
            else if (currentPrice > maxSuggestedAsk + halfTickSize)
            {
                if (pMd->asks[0]->volume == 0)
                {
                    if (instrument.upperLimit - currentPrice < halfTickSize) //currentPrice >= upperlimit, 这个地方比较diming有大的改动
                    {
                        return false;
                    }
                    else
                    {
                        return true;
                    }
                }
                else if(currentPrice > pMd->asks[0]->price + halfTickSize)
                {
                    return true;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                return true;
            }
            break;
        default:
            break;
    }
    return true;
}

inline
std::pair<PriceType, PriceType> BayesianMMStrategy::suggestRespondPrice(InstrumentInfo& instrumentInfo_)
{
    Instrument& instrument = *instrumentInfo_.pInstrument;
    // 回应询价
    if(isnan(instrument.suggestedMidPrice))
    {
        return make_pair(NAN,NAN);
    }

    auto worstBid = getWorstObligationBid(instrument, instrument.suggestedMidPrice);
    auto worstAsk = getWorstObligationAsk(instrument, instrument.suggestedMidPrice);

    // 最大义务价差
    auto maxobligationspread = worstAsk - worstBid;
    
    // alpha调整价差 maxSpreadAlpha等于1的情况下 该值就等于最大义务价差
    auto alphaSpread = maxobligationspread * instrument.pExpiry->maxSpreadAlpha;
    auto bidPrice = instrument.suggestedMidPrice - 0.5 * alphaSpread;
    auto askPrice = instrument.suggestedMidPrice + 0.5 * alphaSpread;

    PriceType tick = instrumentInfo_.minimumTick;
    PriceType halfTick = tick / 2;

    auto suggestedBid = suggestBidPrice(instrumentInfo_);
    auto suggestedAsk = suggestAskPrice(instrumentInfo_);
    if (alphaSpread < suggestedAsk - suggestedBid)
    {
        bidPrice = suggestedBid;
        askPrice = suggestedAsk;
    }

    // 报价价差
    auto quotespread = askPrice - bidPrice;

    double bid = NAN;
    double ask = NAN;
    double marketSpread = NAN;
    auto pMd = instrument.pMarketData;
    if (pMd)
    {
        if (pMd->bids[0]->volume == 0)
        {
            bid = 0.;
        }
        else
        {
            bid = pMd->bids[0]->price;
        }

        if (pMd->asks[0]->volume == 0)
        {
            ask = std::numeric_limits<double>::max();
        }
        else
        {
            ask = pMd->asks[0]->price;
        }

        marketSpread = ask - bid;
        LOG4CPLUS_WARN(_logger, "[responding] infos:" 
                << ",quotespread=" << quotespread
                << ",askPrice=" << askPrice
                << ",bidPrice=" << bidPrice
                << ",bid=" << bid
                << ",ask=" << ask
                );
        if (marketSpread <= quotespread) // 市场价差小于等于quotespread
        // if (marketSpread <= maxobligationspread)
        {
            if (askPrice < ask + halfTick && bidPrice < bid + halfTick)
            {
                auto maxAskPrice = instrument.suggestedMidPrice + quotespread;
                askPrice = min(maxAskPrice, ask + tick);
                bidPrice = askPrice - quotespread;
            }
            else if (askPrice > ask - halfTick && bidPrice > bid - halfTick)
            {
                auto minBidPrice = instrument.suggestedMidPrice - quotespread;
                bidPrice = max(minBidPrice, bid - tick);
                askPrice = bidPrice + quotespread;
            }
        }
    }

    if (askPrice > instrument.upperLimit + halfTick)
    {
        return make_pair(NAN,NAN);
    }

    if (bidPrice < halfTick * -1.0)
    {
        bidPrice = 0.;
    }
    bidPrice = round2Tick(bidPrice, tick, RoundPolicy::RoundUp);
    askPrice = round2Tick(askPrice, tick, RoundPolicy::RoundDown);

    // 报价价差 更新
    quotespread = askPrice - bidPrice;

    // 是否满足义务判断
    if (quotespread <= maxobligationspread)
    {
        instrumentInfo_.isExceedMaxSpread = false;
    }
    else
    {
        instrumentInfo_.isExceedMaxSpread = true;
    }
    // 是否满足义务判断 end

    // 超交易所价宽报价判断
    if (instrumentInfo_.isExceedMaxSpread && !instrument.pExpiry->quoteAllowExcMaxFlag)
    {
        return make_pair(NAN,NAN);
    }
    // 市场行情不有效报价判断
    else if ((isnan(marketSpread) || marketSpread > maxobligationspread) && !instrument.pExpiry->quoteAloneFlag)
    {
        return make_pair(NAN,NAN);
    }
    else
    {
        return make_pair(bidPrice, askPrice);
    }
}

inline
std::pair<PriceType, PriceType> BayesianMMStrategy::suggestPrice(InstrumentInfo& instrumentInfo_, bool isResponding_)
{
    Instrument& instrument = *instrumentInfo_.pInstrument;
    if (!isResponding_)
    {
        auto suggestedBid = suggestBidPrice(instrumentInfo_);
        auto suggestedAsk = suggestAskPrice(instrumentInfo_);
        switch(instrument.tradingStatus)
        {
            case InstrumentTradingStatus::OpenAuction:
            case InstrumentTradingStatus::CloseAuction:
            case InstrumentTradingStatus::Auction:
            case InstrumentTradingStatus::SupervisedStop:
                {
                    if(isnan(instrument.suggestedMidPrice))
                    {
                        return make_pair(NAN,NAN);
                    }
                    auto midPrice = instrument.suggestedMidPrice;
                    auto worstBid = getWorstObligationBid(instrument, midPrice);
                    auto worstAsk = getWorstObligationAsk(instrument, midPrice);
                    auto bidPrice = round2Tick(max<PriceType>(worstBid, instrument.lowerLimit), instrumentInfo_.minimumTick, RoundPolicy::RoundUp);
                    auto askPrice = round2Tick(min<PriceType>(worstAsk, instrument.upperLimit), instrumentInfo_.minimumTick, RoundPolicy::RoundDown);
                    return make_pair(bidPrice, askPrice);
                }
                break;
            case InstrumentTradingStatus::Trading:
                return make_pair(suggestedBid, suggestedAsk);
            default:
                break;
        }
    }
    else
    {
        return suggestRespondPrice(instrumentInfo_);
        // 原有逻辑 先保留
        // 回应询价
        if(isnan(instrument.suggestedMidPrice))
        {
            return make_pair(NAN,NAN);
        }
        auto suggestedBid = suggestBidPrice(instrumentInfo_);
        auto suggestedAsk = suggestAskPrice(instrumentInfo_);

        auto worstBid = getWorstObligationBid(instrument, instrument.suggestedMidPrice);
        auto worstAsk = getWorstObligationAsk(instrument, instrument.suggestedMidPrice);

        auto maxobligationspread = worstAsk - worstBid;
        
        auto currentSpread = maxobligationspread * instrument.pExpiry->maxSpreadAlpha;
        worstBid = instrument.suggestedMidPrice - 0.5 * currentSpread;
        worstAsk = instrument.suggestedMidPrice + 0.5 * currentSpread;

        PriceType tick = instrumentInfo_.minimumTick;
        PriceType halfTick = tick / 2;

        auto bidPrice = round2Tick(min<PriceType>(instrument.upperLimit - tick, max<PriceType>(worstBid, instrument.lowerLimit )), tick, RoundPolicy::RoundUp);

        auto askPrice = round2Tick(max<PriceType>(instrument.lowerLimit + tick, min<PriceType>(worstAsk, instrument.upperLimit)), tick, RoundPolicy::RoundDown);

        if (currentSpread < (suggestedAsk - suggestedBid))
        {
            bidPrice = suggestedBid;
            askPrice = suggestedAsk;
        }

        auto quotespread = askPrice - bidPrice;

        // 是否满足义务判断
        if (quotespread <= maxobligationspread)
        {
            instrumentInfo_.isExceedMaxSpread = false;
        }
        else
        {
            instrumentInfo_.isExceedMaxSpread = true;
        }
        // 是否满足义务判断 end

        double _bid = NAN;
        double _ask = NAN;
        auto pMd = instrument.pMarketData;
        if (pMd)
        {
            if (pMd->bids[0]->volume == 0)
            {
                _bid = 0.;
            }
            else
            {
                _bid = pMd->bids[0]->price;
            }

            if (pMd->asks[0]->volume == 0)
            {
                _ask = std::numeric_limits<double>::max();;
            }
            else
            {
                _ask = pMd->asks[0]->price;
            }
            
            OMM_LOG_INFO(_logger, "[responding] pMarketData:" 
                    << ",_bid=" << _bid
                    << ",_ask=" << _ask
                    );
        }

        //1.如果报价价宽超过交易所义务，且没有勾选QuoteExceedingMaxFlag
        if (instrumentInfo_.isExceedMaxSpread && !instrument.pExpiry->quoteAllowExcMaxFlag)
        {
            return make_pair(NAN, NAN);
        }

        //2. 如果报价本身就比盘口宽，不做调整,只有优于盘口才调整
        else if (bidPrice <= _bid + halfTick && askPrice >= _ask - halfTick)
        {
            return make_pair(bidPrice, askPrice);
        }

        //3. 报价比市场盘口窄, 但市场盘口没有参考意义(超过交易所价宽)，不参考市场盘口计算的中价
        else if (_ask - _bid > maxobligationspread)
        {
            // quoteAloneFlag true 允许在市场没有报价的时候进行报价
            if (instrument.pExpiry->quoteAloneFlag)
            {
                OMM_LOG_INFO(_logger, "[responding] quoteAloneFlag:" 
                    << ",bidPrice=" << bidPrice
                    << ",askPrice=" << askPrice
                    );
                return make_pair(bidPrice, askPrice);
            }
            else
            {
                // quoteAloneFlag false 不允许在市场没有报价的时候进行报价
                return make_pair(NAN, NAN);
            }
        }

        //4. 市场有一定流动性，跟随市场做一定“band_width"的调整，但是不能亏钱去报价
        else
        {
            auto _mid = 0.5 * (_bid + _ask); //市场中价
            auto fade = min(abs(_mid - instrument.suggestedMidPrice), 0.5 * quotespread);//最多进退一半的当前spread(宽度不变)
            if (_mid > instrument.suggestedMidPrice)//向上偏移
            {
                bidPrice += fade;
                askPrice += fade;
            }
            else //向下偏移
            {
                bidPrice -= fade;
                askPrice -= fade;
            }
            OMM_LOG_INFO(_logger, "[responding] band_width:" 
                    << ",bidPrice=" << bidPrice
                    << ",askPrice=" << askPrice
                    << ",instrument.suggestedMidPrice=" << instrument.suggestedMidPrice
                    );
            return make_pair(bidPrice, askPrice);
        }
    }
    return make_pair(NAN, NAN);
}

PriceType BayesianMMStrategy::getWorstObligationBid(Instrument const& instrument_, PriceType midPrice_)
{
    switch(instrument_.exchangeId)
    {
        case CZCE:
        case DCE:
        case SHFE:
        case INE:
        case GFEX:
            {
                auto [bidSuggestedPrice, askSuggestedPrice] = OptionPricingUtility::getMaxSpreadPrice(instrument_, _level);
                return *bidSuggestedPrice;
            }
            break;
        default:
            return NAN;
    }
}

PriceType BayesianMMStrategy::getWorstObligationAsk(Instrument const& instrument_, PriceType midPrice_)
{
    switch(instrument_.exchangeId)
    {
        case DCE:
        case CZCE:
        case SHFE:
        case INE:
        case GFEX:
            {
                auto [bidSuggestedPrice, askSuggestedPrice] = OptionPricingUtility::getMaxSpreadPrice(instrument_, _level);
                return *askSuggestedPrice;
            }
            break;
        default:
            return NAN;
    }
}

inline
float BayesianMMStrategy::suggestBidPrice(InstrumentInfo const& instrumentInfo_)
{
    auto& instrument = *instrumentInfo_.pInstrument;
    auto pExpiry = instrument.pExpiry;
    auto pBaseInfo = pExpiry->pBaseInstrument->pBaseInfo;
    auto suggestedMid = instrument.suggestedMidPrice;
    if (isnan(suggestedMid))
    {
        return NAN;
    }
    PriceType halfTickSize = instrument.minimumTick / 2;

    PriceType safeBidSpread = 0;
    switch(instrument.isCall)
    {
        case CALL:
            safeBidSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        case PUT:
            safeBidSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        default:
            break;
    }

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_JOIN:
        p = THEORETICAL_PRICE_WITH_JOIN;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_DIMING:
        p = THEORETICAL_PRICE_WITH_DIMING;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_FOLLOW_MARKET:
        p = FOLLOW_THE_MARKET;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break;
    case PriceSuggestorSimple::INS_BS_JOIN:
        p = BS_JOIN;
        break;
    default:
        break;
    }

    if (pExpiry->dimingFlag)
    {
        p = THEORETICAL_PRICE_WITH_DIMING;
    }
    double minBidSpread = NAN;
    if (p == THEORETICAL_PRICE_WITH_DIMING)
    {
        minBidSpread = max<PriceType>(instrument.minBidSpread * instrument.pExpiry->dimingMultiplier, safeBidSpread);
    }
    else
    {
        minBidSpread = max<PriceType>(instrument.minBidSpread, safeBidSpread);
    }

    PriceType maxBidSpread = minBidSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType maxSuggestedBid = round2Tick(suggestedMid - minBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType minSuggestedBid = round2Tick(suggestedMid - maxBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType suggestedPriceBid = NAN;
    PriceType suggestedPrice = (minSuggestedBid + maxSuggestedBid) * 0.5;

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }
    switch(p)
    {
        case BLACK_SCHOLES:
            suggestedPriceBid = suggestedPrice;
            break;
        case THEORETICAL_PRICE_WITH_DIMING:
            if (!pMd) return NAN;
            {
                double dimingPrice = NAN;
                if (pMd->bids[0]->volume == 0)
                {
                    dimingPrice = instrument.lowerLimit;
                }
                else
                {
                    dimingPrice = pMd->bids[0]->price;
                }
                if (dimingPrice + halfTickSize < suggestedPrice)
                {
                    suggestedPriceBid = dimingPrice + instrument.minimumTick;
                }
                else
                {
                    suggestedPriceBid = suggestedPrice;
                }
            }

            break;
        case FOLLOW_THE_MARKET:
            if (!pMd) return NAN;
            if (pMd->bids[0]->volume == 0)
            {
                return 0;
            }
            else
            {
                suggestedPriceBid = pMd->bids[0]->price; //报买盘口
            }
            break;
        case THEORETICAL_PRICE_WITH_JOIN:
        case BS_JOIN:
            if (!pMd) return NAN;
            if (pMd->bids[0]->volume == 0)
            {
                return max<PriceType>(min<PriceType>(instrument.lowerLimit, suggestedPrice),0);
            }
            else
            {
                if (pMd->bids[0]->price < maxSuggestedBid + halfTickSize)
                {
                    return pMd->bids[0]->price;
                }
                else
                {
                    suggestedPriceBid = suggestedPrice;
                }
            }
            break;
        case MAKE_VOLUME:
        {
            auto pOriMd = instrument.pMarketData;
            if (!pOriMd) return NAN;
            if (pOriMd->bids[0]->volume == 0)
            {
                return 0;
            }
            else
            {
                return min<PriceType>(round2Tick(suggestedMid - instrument.minBidSpread, instrument.minimumTick, RoundPolicy::RoundDown), pOriMd->bids[0]->price);
            }
            break;
        }
        default:
            break;
    }
    return round2Tick(suggestedPriceBid, instrument.minimumTick);
}

inline
float BayesianMMStrategy::suggestAskPrice(InstrumentInfo const& instrumentInfo_)
{
    auto& instrument = *instrumentInfo_.pInstrument;
    auto pExpiry = instrument.pExpiry;
    auto pBaseInfo = pExpiry->pBaseInstrument->pBaseInfo;
    auto suggestedMid = instrument.suggestedMidPrice;
    if (isnan(suggestedMid))
    {
        return NAN;
    }
    PriceType halfTickSize = instrument.minimumTick / 2;

    PriceType safeAskSpread = 0;
    switch(instrument.isCall)
    {
        case CALL:
            safeAskSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        case PUT:
            safeAskSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(instrument.delta);
            break;
        default:
            break;
    }

    PriceSuggestor p = _priceSuggestor;

    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_JOIN:
        p = THEORETICAL_PRICE_WITH_JOIN;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_WITH_DIMING:
        p = THEORETICAL_PRICE_WITH_DIMING;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_FOLLOW_MARKET:
        p = FOLLOW_THE_MARKET;
        break;
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break;
    case PriceSuggestorSimple::INS_BS_JOIN:
        p = BS_JOIN;
        break;
    default:
        break;
    }

    if (pExpiry->dimingFlag)
    {
        p = THEORETICAL_PRICE_WITH_DIMING;
    }
    double minAskSpread = NAN;
    if (p == THEORETICAL_PRICE_WITH_DIMING)
    {
        minAskSpread = max<PriceType>(instrument.minAskSpread * instrument.pExpiry->dimingMultiplier, safeAskSpread);
    }
    else
    {
        minAskSpread = max<PriceType>(instrument.minAskSpread, safeAskSpread);
    }

    PriceType maxAskSpread = minAskSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType minSuggestedAsk = round2Tick(suggestedMid + minAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType maxSuggestedAsk = round2Tick(suggestedMid + maxAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType suggestedPriceAsk = NAN;
    PriceType suggestedPrice = (minSuggestedAsk + maxSuggestedAsk) * 0.5;

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }
    switch(p)
    {
        case BLACK_SCHOLES:
            suggestedPriceAsk = suggestedPrice;
            break;
        case THEORETICAL_PRICE_WITH_DIMING:
            if (!pMd) return NAN;
            {
                double dimingPrice = NAN;
                if (pMd->asks[0]->volume == 0)
                {
                    dimingPrice = instrument.upperLimit;
                }
                else
                {
                    dimingPrice = pMd->asks[0]->price;
                }
                if (dimingPrice > suggestedPrice + halfTickSize)
                {
                    suggestedPriceAsk = dimingPrice - instrument.minimumTick;
                }
                else
                {
                    suggestedPriceAsk = suggestedPrice;
                }
            }
            break;
        case FOLLOW_THE_MARKET:
            if (!pMd) return NAN;
            if (pMd->asks[0]->volume == 0)
            {
                return NAN;
            }   
            return pMd->asks[0]->price;//报卖盘口
        case THEORETICAL_PRICE_WITH_JOIN:
        case BS_JOIN:
            if (!pMd) return NAN;
            if (pMd->asks[0]->volume == 0)
            {
                return max<PriceType>(instrument.upperLimit, suggestedPrice);
            }
            else
            {
                if (pMd->asks[0]->price > minSuggestedAsk - halfTickSize)
                {
                    return pMd->asks[0]->price;
                }
                else
                {
                    suggestedPriceAsk = suggestedPrice;
                }
            }
            break;
        case MAKE_VOLUME:
        {
            auto pOriMd = instrument.pMarketData;
            if (!pOriMd) return NAN;
            if (pOriMd->asks[0]->volume == 0)
            {
                return 0;
            }
            else
            {
                return max<PriceType>(round2Tick(suggestedMid + instrument.minAskSpread, instrument.minimumTick, RoundPolicy::RoundUp), pOriMd->asks[0]->price);
            }
            break;
        }
        default:
            break;
    }
    return round2Tick(suggestedPriceAsk, instrument.minimumTick);
}

void BayesianMMStrategy::clearAllQueues()
{
    Feed feed;
    while (_feedQueue.try_dequeue(feed));

    QuoteRequest rfq;
    while (_quoteRequestQueue.try_dequeue(rfq));
}

//dev新增

void BayesianMMStrategy::onOptionsMarketData(MarketData const* marketData_, ExpiryInfo& expiryInfo_)
{
    _currentTriggerEvent = TriggerEvent::MarketData;
    //To do:option md triggered hit
}

void BayesianMMStrategy::sendHitOrders(InstrumentInfo& insInfo_)
{
    Instrument* pInstrument = insInfo_.pInstrument;
    auto pExpiry = pInstrument->pExpiry;
    auto pBaseInfo = pInstrument->pExpiry->pBaseInstrument->pBaseInfo;
    if (pInstrument->pMarketData)
    {
        PriceType halfTick = insInfo_.minimumTick * 0.5; 
        auto const& marketData = *pInstrument->pMarketData;
        switch(insInfo_.pInstrument->instrumentType)
        {
            case InstrumentType::Options:
                switch(pInstrument->tradingStatus)
                {
                    // hitFlag有两个层次的设置,一个是期限层次,一个是合约层次
                    case InstrumentTradingStatus::Trading:
                        if (insInfo_.pInstrument->hitFlag
                                && pInstrument->retries[_level] < pInstrument->maxRetries[_level])
                        {
                            PriceType safeBidSpread = 0;
                            PriceType safeAskSpread = 0;
                            switch(pInstrument->isCall)
                            {
                                case CALL:
                                    safeBidSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(pInstrument->delta);
                                    safeAskSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(pInstrument->delta);
                                    break;
                                case PUT:
                                    safeBidSpread = pBaseInfo->dynamicBaseAskSpread / pExpiry->baseInstrumentMultiplier * abs(pInstrument->delta);
                                    safeAskSpread = pBaseInfo->dynamicBaseBidSpread / pExpiry->baseInstrumentMultiplier * abs(pInstrument->delta);
                                    break;
                                default:
                                    break;
                            }
                            auto minBidSpread = max<PriceType>(pInstrument->minBidSpread * pInstrument->pExpiry->hitMultiplier, safeBidSpread);
                            auto minAskSpread = max<PriceType>(pInstrument->minAskSpread * pInstrument->pExpiry->hitMultiplier, safeAskSpread);

                            PriceType suggestedBid = round2Tick(pInstrument->suggestedMidPrice - minBidSpread, pInstrument->minimumTick, RoundPolicy::RoundDown);
                            PriceType suggestedAsk = round2Tick(pInstrument->suggestedMidPrice + minAskSpread, pInstrument->minimumTick, RoundPolicy::RoundUp);

                            if (marketData.asks[0]->volume != 0
                                    && isfinite(suggestedBid)
                                    && suggestedBid > marketData.asks[0]->price - halfTick
                                    && pInstrument->bidSideTraded[_level] < pInstrument->bidSideTradesAllowed[_level])
                            {
                                if (insInfo_.bidHitOrder.terminated())
                                {
                                    Order order;
                                    auto strategyLocalId = orderIdGenerator++;
                                    STRCPY(order.instrumentId, pInstrument->instrumentId);
                                    order.pInstrument = pInstrument;
                                    order.price = min<PriceType>(suggestedBid, marketData.asks[0]->price + insInfo_.minimumTick);
                                    order.volumeOriginalTotal = pInstrument->hitLots;
                                    order.longShort = LONG_;
                                    order.orderType = LIMIT;
                                    order.matchCondition = FAK;
                                    order.openClose = AUTO_OPEN_CLOSE;
                                    order.exchangeId = pInstrument->exchangeId;
                                    order.strategyLocalId = strategyLocalId;
                                    order.orderMotive = OrderMotive::Hit;
                                    strcpy(order.comments, "Hit");
                                    sendOrder(order);
                                    
                                    OMM_LOG_INFO(_logger, "HitOrder[" << order << "]");
                                    insInfo_.bidHitOrder = order;
                                }
                            }
                            else if (marketData.bids[0]->volume != 0
                                    && isfinite(suggestedAsk)
                                    && suggestedAsk < marketData.bids[0]->price + halfTick
                                    && pInstrument->askSideTraded[_level] < pInstrument->askSideTradesAllowed[_level])
                            {
                                if (insInfo_.askHitOrder.terminated())
                                {
                                    Order order;
                                    auto strategyLocalId = orderIdGenerator++;
                                    STRCPY(order.instrumentId, pInstrument->instrumentId);
                                    order.pInstrument = pInstrument;
                                    order.price = max<PriceType>(suggestedAsk, marketData.bids[0]->price - insInfo_.minimumTick);
                                    order.volumeOriginalTotal = pInstrument->hitLots;
                                    order.longShort = SHORT_;
                                    order.orderType = LIMIT;
                                    order.matchCondition = FAK;
                                    order.openClose = AUTO_OPEN_CLOSE;
                                    order.exchangeId = pInstrument->exchangeId;
                                    order.strategyLocalId = strategyLocalId;
                                    order.orderMotive = OrderMotive::Hit;
                                    strcpy(order.comments, "Hit");
                                    sendOrder(order);
                                    OMM_LOG_INFO(_logger, "HitOrder[" << order << "]");
                                    insInfo_.askHitOrder = order;
                                }
                            }
                        }
                    default:
                        break;
                }
            default:
                break;
        }
    }
}
//dev新增end


void BayesianMMStrategy::processFeed() {
    Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        if (holds_alternative<Order>(feed))
        {
            Order& order = get<Order>(feed);
            processOrderFeed(order);
        }
        else if (holds_alternative<Quote>(feed))
        {
            Quote& quote = get<Quote>(feed);
            processQuoteFeed(quote);
        }
    }
}

void BayesianMMStrategy::processQuoteFeed(Quote const& quote_)
{
    {
        if(quote_.strategyId == _strategyId)
        {
            if (!quote_.pInstrument) return;
            if (auto it = _instrumentInfoHash.find(quote_.pInstrument->instrumentId); it != _instrumentInfoHash.end())
            {
                OMM_LOG_INFO(_logger, "QuoteFeed[" << quote_ << "]");
                auto& position = *it->second;
                if (position.quote && position.quote->strategyLocalId == quote_.strategyLocalId)
                {
                    position.quote = quote_;
                }
            }
        }
    }
}

void BayesianMMStrategy::processOrderFeed(Order const& order_)
{
    {
        if(order_.strategyId == _strategyId)
        {
            if (!order_.pInstrument) return;
            if (auto it = _instrumentInfoHash.find(order_.pInstrument->instrumentId); it != _instrumentInfoHash.end())
            {
                OMM_LOG_INFO(_logger, "OrderFeed[" << order_ << "]");
                auto& insInfo = *it->second;
                switch(order_.orderMotive)
                {
                    case OrderMotive::MakeVolume:
                    {
                        auto& instrument = *insInfo.pInstrument;
                        switch(order_.longShort)
                        {
                            case LONG_:
                            {
                                auto& longOrderMap = insInfo.longOrderMap;
                                auto iter = longOrderMap.find(order_.strategyLocalId);
                                if (iter != longOrderMap.end())
                                {
                                    if (order_.terminated())
                                    {
                                        instrument.makeVolumeBidOrderVolume -= order_.volumeOriginalTotal - iter->second.volumeTraded;
                                        longOrderMap.erase(iter);
                                    }
                                    else
                                    {
                                        instrument.makeVolumeBidOrderVolume -= order_.volumeTraded - iter->second.volumeTraded;
                                        iter->second = order_;
                                    }
                                }
                                break;
                            }
                            case SHORT_:
                            {
                                auto& shortOrderMap = insInfo.shortOrderMap;
                                auto iter = shortOrderMap.find(order_.strategyLocalId);
                                if (iter != shortOrderMap.end())
                                {
                                    if (order_.terminated())
                                    {
                                        instrument.makeVolumeAskOrderVolume -= order_.volumeOriginalTotal - iter->second.volumeTraded;
                                        shortOrderMap.erase(iter);
                                    }
                                    else
                                    {
                                        instrument.makeVolumeAskOrderVolume -= order_.volumeTraded - iter->second.volumeTraded;
                                        iter->second = order_;
                                    }
                                }
                                break;
                            }
                            default:
                                break;
                        }
                        bool isLongEmpty = false;
                        if (insInfo.longOrderMap.size() == 0)
                        {
                            instrument.makeVolumeBidOrderPrice = 0;
                            instrument.makeVolumeBidOrderVolume = 0;
                            //LOG4CPLUS_WARN(_logger, "insid:" << instrument.instrumentId << " set 0");
                            isLongEmpty = true;
                        }
                        if (insInfo.shortOrderMap.size() == 0)
                        {
                            if (isLongEmpty)
                            {
                                insInfo.hasMakeVolumeOrders = false;
                            }
                            instrument.makeVolumeAskOrderPrice = 0;
                            instrument.makeVolumeAskOrderVolume = 0;
                        }
                        //quoteBothSideByQuoteOrder(insInfo);
                        break;
                    }
                    // todo 需要增加 hit单 hedge单的处理
                    default:
                        break;
                }
            }
        }
    }
}

// 铺单order价格
inline
std::pair<PriceType, PriceType> BayesianMMStrategy::suggestMakeVolumeOrderPrice(InstrumentInfo& instrumentInfo_)
{
    Instrument& instrument = *instrumentInfo_.pInstrument;
    if (!instrument.isOnlyResponding)
    {
        switch(instrument.tradingStatus)
        {
            case InstrumentTradingStatus::Trading:
            {
                MarketData const* pMarketData = instrument.pMarketData;
                if (NULL == pMarketData ||
                    isnan(instrument.suggestedMidPrice) ||
                    isnan(instrument.minBidSpread) ||
                    isnan(instrument.minAskSpread) ||
                    0 == pMarketData->bids[0]->volume ||
                    0 == pMarketData->asks[0]->volume)
                {
                    return make_pair(NAN,NAN);
                }
                auto midPrice = instrument.suggestedMidPrice;
                auto bidOrderSpread = instrument.minBidSpread * instrument.orderSpreadRatio;
                auto askOrderSpread = instrument.minAskSpread * instrument.orderSpreadRatio;
                PriceType suggestedBid = min<PriceType>(round2Tick(midPrice - bidOrderSpread, instrument.minimumTick, RoundPolicy::RoundDown), pMarketData->bids[0]->price);
                PriceType suggestedAsk = max<PriceType>(round2Tick(midPrice + askOrderSpread, instrument.minimumTick, RoundPolicy::RoundUp), pMarketData->asks[0]->price);
                OMM_LOG_INFO(_logger, "insid:" << instrument.instrumentId << " midPrice:" << midPrice
                    << " minBidSpread:" << instrument.minBidSpread 
                    << " minAskSpread:" << instrument.minAskSpread
                    << " orderSpreadRatio:" << instrument.orderSpreadRatio
                    << " bidOrderSpread:" << bidOrderSpread
                    << " askOrderSpread:" << askOrderSpread
                    << " bids[0].price:" << pMarketData->bids[0]->price
                    << " asks[0].price:" << pMarketData->asks[0]->price
                    << " suggestedBid:" << suggestedBid
                    << " suggestedAsk:" << suggestedAsk);
                return make_pair(suggestedBid, suggestedAsk);
            }
            default:
                break;
        }
    }
    return make_pair(NAN, NAN);
}

