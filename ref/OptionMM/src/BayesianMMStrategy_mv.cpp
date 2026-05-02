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
                    if (insInfo.pInstrument->_insPriceSuggestor == PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME)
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
    switch (instrumentInfo_.pInstrument->_insPriceSuggestor)
    {
        // 铺单
        case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
            makeVolumeBothSideByOrder(instrumentInfo_);
            quoteBothSideByQuote(instrumentInfo_);
            break;
        
        // 正常报单
        default:
            // suggestPrice切换时清理遗留铺单order
            if (instrumentInfo_.hasMakeVolumeOrders)
            {
                deleteOrderByInstrument(instrumentInfo_, LongShort::LONG_);
                deleteOrderByInstrument(instrumentInfo_, LongShort::SHORT_);
            }
            quoteBothSideByQuote(instrumentInfo_);
            break;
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
    auto minBidSpread = max<PriceType>(instrument.minBidSpread, safeBidSpread);
    PriceType maxBidSpread = minBidSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    //适配dev修改 maxSuggestedBid
    PriceType maxSuggestedBid = round2Tick(suggestedMid - minBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType minSuggestedBid = round2Tick(suggestedMid - maxBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    //适配dev修改 maxSuggestedBid end

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break; 
    }
    switch(p)
    {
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
    auto minAskSpread = max<PriceType>(instrument.minAskSpread, safeAskSpread);
    PriceType maxAskSpread = minAskSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType minSuggestedAsk = round2Tick(suggestedMid + minAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType maxSuggestedAsk = round2Tick(suggestedMid + maxAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);

    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
    }
    switch(p)
    {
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
    }
    return true;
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
    auto minBidSpread = max<PriceType>(instrument.minBidSpread, safeBidSpread);
    PriceType maxBidSpread = minBidSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType maxSuggestedBid = round2Tick(suggestedMid - minBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType minSuggestedBid = round2Tick(suggestedMid - maxBidSpread, instrument.minimumTick, RoundPolicy::RoundDown);
    PriceType suggestedPriceBid = NAN;

    PriceSuggestor p = _priceSuggestor;
    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
    }
    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }
    switch(p)
    {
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
    auto minAskSpread = max<PriceType>(instrument.minAskSpread, safeAskSpread);
    PriceType maxAskSpread = minAskSpread * (1 + instrument.pExpiry->quoteMultiplier * instrument.spreadCoeff);
    PriceType minSuggestedAsk = round2Tick(suggestedMid + minAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType maxSuggestedAsk = round2Tick(suggestedMid + maxAskSpread, instrument.minimumTick, RoundPolicy::RoundUp);
    PriceType suggestedPriceAsk = NAN;

    PriceSuggestor p = _priceSuggestor;

    switch (instrument._insPriceSuggestor)
    {
    case PriceSuggestorSimple::INS_THEORETICAL_PRICE_MAKE_VOLUME:
        p = MAKE_VOLUME;
        break;
    default:
        break;
    }
    auto pMd = instrument.pMarketData;
    if (instrument.pMarketDataNoSelfOrder)
    {
        pMd = instrument.pMarketDataNoSelfOrder;
    }
    switch(p)
    {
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

