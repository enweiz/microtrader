/*************************************************************************
	> File Name: OptionMarketMakerSystem/OptionSyntheticConsolidator.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Fri 28 Sep 2018 11:18:52 AM CST
 ************************************************************************/
#include "OptionSyntheticConsolidator.h"
#include "OptionPricingUtility.h"
#include "Exceptions.h"

using namespace std;
OptionSyntheticConsolidator::OptionSyntheticConsolidator(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expiryDate_, Instrument* pInstrument_)
    :_exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_), _pInstrument(pInstrument_)
{
    if (!log4cplus::Logger::exists("OptionSyntheticConsolidator"s + _pInstrument->instrumentId))
    {
        initializeLogger("OptionSyntheticConsolidator"s + _pInstrument->instrumentId , 200 * (1 << 20), 10);
    }
    _logger = log4cplus::Logger::getInstance("OptionSyntheticConsolidator"s + _pInstrument->instrumentId);
    _isRunning = true;
    _runningFuture = async(launch::async, &OptionSyntheticConsolidator::run, this);
    strcpy(_priceBook.instrumentId, _pInstrument->instrumentId);
    strcpy(_orderBook.instrumentId, _pInstrument->instrumentId);
}

OptionSyntheticConsolidator::~OptionSyntheticConsolidator()
{
    _isRunning = false;
    MarketDataService::getInstance().unsubscribeMarketData(this);
    LOG4CPLUS_DEBUG(_logger, "Destructing...");
}

IInstrumentConsolidator::BidPriceBook OptionSyntheticConsolidator::getBidPriceBook() const
{
    shared_lock<shared_mutex> lck(_mutex);
    return _priceBook.bid;
}

IInstrumentConsolidator::AskPriceBook OptionSyntheticConsolidator::getAskPriceBook() const
{
    shared_lock<shared_mutex> lck(_mutex);
    return _priceBook.ask;
}

void OptionSyntheticConsolidator::addInstrument(string instrumentId_)
{
    _childInstrumentIds.insert(instrumentId_);
}

void OptionSyntheticConsolidator::setChildInstrumentIds(std::vector<std::string> instrumentIds_)
{
    for (auto const& instrumentId : instrumentIds_)
    {
        _childInstrumentIds.insert(instrumentId);
    }
}

bool OptionSyntheticConsolidator::linkChildInstruments()
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto index = hashInstrumentId(_underlyingId);
    if (index >= 0 && index < instrumentsSize)
    {
        _pTrueUnderlying = &instruments[index];
    }
    lock_guard<mutex> lck(_syntheticPairMutex);
    _syntheticOptionPairs.clear();
    for (auto instrumentId : _childInstrumentIds)
    {
        auto index = hashInstrumentId(instrumentId);
        Instrument* pInstrument = nullptr;
        if(index >=0 && index < instrumentsSize){
            pInstrument = &InstrumentManager::getInstance().getInstruments()[index];
        }else{
            continue;
        }
        if (!pInstrument) continue;
        if (pInstrument->exchangeId != _exchangeId) continue;
        if (strcmp(pInstrument->underlyingId, _underlyingId.c_str()) != 0) continue;
        switch(pInstrument->instrumentType)
        {
            case InstrumentType::Options:
                _pInstrument->instrumentMultiplier = pInstrument->instrumentMultiplier;
                switch(pInstrument->isCall)
                {
                    case CALL:
                        _syntheticOptionPairs[pInstrument->strike].first = pInstrument;
                        break;
                    case PUT:
                        _syntheticOptionPairs[pInstrument->strike].second = pInstrument;
                        break;
                    default:
                        break;
                }
                break;
            case InstrumentType::Futures:
                _futuresInstruments.push_back(pInstrument);
                break;
            default:
                continue;
        }
        MarketDataService::getInstance().subscribeMarketData(this, instrumentId);
    }
	for (auto& mapPair : _syntheticOptionPairs)
	{
		auto& putcallPair = mapPair.second;
		if (putcallPair.first == nullptr || putcallPair.second == nullptr)
		{
			LOG4CPLUS_ERROR(_logger, "Name=" << _pInstrument->instrumentId << ", 不满足putcallPair完整性，已清空");
			_syntheticOptionPairs.clear();
			return false;
		}
	}
	return true;
}
    
std::vector<std::string> OptionSyntheticConsolidator::getChildInstrumentIds() const
{
    vector<string> ret;
    for (auto &instrumentId : _childInstrumentIds)
    {
        ret.push_back(instrumentId);
    }
    return ret;
}

void OptionSyntheticConsolidator::rebuildPriceBook()
{
    lock_guard<mutex> syntheticPairLock(_syntheticPairMutex);
    unique_lock<shared_mutex> lck(_mutex);
    BidOrderBook bidOrderBook;
    AskOrderBook askOrderBook;
    for (auto const& pair : _syntheticOptionPairs)
    {
        auto const &syntheticPair = pair.second;
        if (!syntheticPair.first || !syntheticPair.second) continue;
        if (syntheticPair.first->isDeleted || syntheticPair.second->isDeleted) continue;
        auto strike = syntheticPair.first->strike;
        
        for (auto priceVolume : _syntheticInfoByStrike[strike].first)
            bidOrderBook[priceVolume.price].push_back({priceVolume.volume, syntheticPair});
        for (auto priceVolume : _syntheticInfoByStrike[strike].second)
            askOrderBook[priceVolume.price].push_back({priceVolume.volume, syntheticPair});
    }
    for (auto pFutures : _futuresInstruments)
    {
        if (!pFutures || pFutures->isDeleted) continue;
        double priceMultiplier = static_cast<double>(_pInstrument->minTickMultiplier) / pFutures->minTickMultiplier;
        double volumeMultiplier = static_cast<double>(pFutures->instrumentMultiplier) / _pInstrument->instrumentMultiplier;
        int bidPrice = pFutures->bid1PriceOnMarket * priceMultiplier;
        int bidVolume = pFutures->bid1VolumeOnMarket * volumeMultiplier;
        int askPrice = pFutures->ask1PriceOnMarket * priceMultiplier;
        int askVolume = pFutures->ask1VolumeOnMarket * volumeMultiplier;
        if (bidVolume != 0)
            bidOrderBook[bidPrice].push_back({bidVolume, make_pair(pFutures, pFutures)});
        if (askVolume != 0)
            askOrderBook[askPrice].push_back({askVolume, make_pair(pFutures, pFutures)});
    }
    _orderBook.bid = bidOrderBook;
    _orderBook.ask = askOrderBook;
    _priceBook.ask.clear();
    AskPriceBook::iterator askIt = _priceBook.ask.begin();
    for (auto const& pair : _orderBook.ask)
    {
        auto askPrice = pair.first;
        int askVolume = 0;
        for (auto const& setPair : pair.second)
        {
            askVolume += setPair.first;
        }
        askIt = _priceBook.ask.insert(askIt, {askPrice, askVolume});
        LOG4CPLUS_DEBUG(_logger, "Name=" << _pInstrument->instrumentId << ", Ask: Price=" << askPrice << ", Volume=" << askVolume);
    }
    _priceBook.bid.clear();
    BidPriceBook::iterator bidIt = _priceBook.bid.begin();
    for (auto const& pair : _orderBook.bid)
    {
        auto bidPrice = pair.first;
        int bidVolume = 0;
        for (auto const& setPair : pair.second)
        {
            bidVolume += setPair.first;
        }
        bidIt = _priceBook.bid.insert(bidIt, {bidPrice, bidVolume});
        LOG4CPLUS_DEBUG(_logger, "Name=" << _pInstrument->instrumentId << ", Bid: Price=" << bidPrice << ", Volume=" << bidVolume);
    }
    _priceBookPublisher.setSnapshot(_priceBook);
    _priceBookPublisher.publish(_priceBook);
    _orderBookPublisher.setSnapshot(_orderBook);
    _orderBookPublisher.publish(_orderBook);
    tie(_auctionPrice, _auctionVolume) = getAuctionMatchingPrice();
    LOG4CPLUS_DEBUG(_logger, "Name=" << _pInstrument->instrumentId << ", AuctionPrice=" << _auctionPrice << ", AuctionVolume=" << _auctionVolume);
    calculateOffset();
}

void OptionSyntheticConsolidator::calculateOffset()
{
    if (_pTrueUnderlying && !_priceBook.ask.empty() && !_priceBook.bid.empty()) 
    {
        auto consolidateMid = _auctionPrice / static_cast<double>(_pInstrument->minTickMultiplier);
        auto underlyingMid = (_pTrueUnderlying->bid1PriceOnMarket + _pTrueUnderlying->ask1PriceOnMarket) / 2 / static_cast<double>(_pTrueUnderlying->minTickMultiplier);
        _pInstrument->offsetAdjustment = (consolidateMid - underlyingMid) * _pInstrument->minTickMultiplier;
    }
}

std::vector<PriceVolume> OptionSyntheticConsolidator::getSyntheticBidInfo(SyntheticPair const& syntheticPair_)
{
    Instrument* pCallInstrument = syntheticPair_.first;
    Instrument* pPutInstrument = syntheticPair_.second;
    std::vector<PriceVolume> returnValue;
    auto callIt = _marketDataSnapshot.find(pCallInstrument->instrumentId);
    if (callIt == _marketDataSnapshot.end()) return returnValue;
    auto putIt = _marketDataSnapshot.find(pPutInstrument->instrumentId);
    if (putIt == _marketDataSnapshot.end()) return returnValue;
    auto r = OptionPricingUtility::getR(*pCallInstrument);
    auto T = OptionPricingUtility::getT(*pCallInstrument);
    auto pricingModel = pCallInstrument->optionPricingModel;
    auto strike = pCallInstrument->strike;
    auto callMarketData = callIt->second;
    auto putMarketData = putIt->second;
    for (auto &callBid : callMarketData.bids)
    {
        if (callBid)
        {
            for (auto &putAsk : putMarketData.asks)
            {
                if (putAsk && putAsk->volume != 0)
                {
                    PriceVolume priceVolume;
                    priceVolume.volume = min(callBid->volume, putAsk->volume);
                    priceVolume.price = floor(OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, putAsk->price, callBid->price, pricingModel) / pCallInstrument->minTickMultiplier * _pInstrument->minTickMultiplier);
                    returnValue.emplace_back(priceVolume);
                    callBid->volume -= priceVolume.volume;
                    putAsk->volume -= priceVolume.volume;
                    if (callBid->volume == 0) break;
                }
            }
        }
        else
        {
            return returnValue;
        }
    }
    return returnValue;
}

std::vector<PriceVolume> OptionSyntheticConsolidator::getSyntheticAskInfo(SyntheticPair const& syntheticPair_)
{
    Instrument* pCallInstrument = syntheticPair_.first;
    Instrument* pPutInstrument = syntheticPair_.second;
    std::vector<PriceVolume> returnValue;
    auto callIt = _marketDataSnapshot.find(pCallInstrument->instrumentId);
    if (callIt == _marketDataSnapshot.end()) return returnValue;
    auto putIt = _marketDataSnapshot.find(pPutInstrument->instrumentId);
    if (putIt == _marketDataSnapshot.end()) return returnValue;
    auto r = OptionPricingUtility::getR(*pCallInstrument);
    auto T = OptionPricingUtility::getT(*pCallInstrument);
    auto pricingModel = pCallInstrument->optionPricingModel;
    auto strike = pCallInstrument->strike;
    auto callMarketData = callIt->second;
    auto putMarketData = putIt->second;
    for (auto &callAsk : callMarketData.asks)
    {
        if (callAsk)
        {
            for (auto &putBid : putMarketData.bids)
            {
                if (putBid && putBid->volume != 0)
                {
                    PriceVolume priceVolume;
                    priceVolume.volume = min(callAsk->volume, putBid->volume);
                    priceVolume.price = ceil(OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, putBid->price, callAsk->price, pricingModel) / pCallInstrument->minTickMultiplier * _pInstrument->minTickMultiplier);
                    returnValue.emplace_back(priceVolume);
                    callAsk->volume -= priceVolume.volume;
                    putBid->volume -= priceVolume.volume;
                    if (callAsk->volume == 0) break;
                }
            }
        }
        else
        {
            return returnValue;
        }
    }
    return returnValue;
}
int OptionSyntheticConsolidator::getBestBidPrice() const
{
    if (_priceBook.bid.empty()) return 0;
    return _priceBook.bid.begin()->first;
}
int OptionSyntheticConsolidator::getBestAskPrice() const
{
    if (_priceBook.ask.empty()) return 0;
    return _priceBook.ask.begin()->first;
}
int OptionSyntheticConsolidator::getBestBidVolume() const
{
    if (_priceBook.bid.empty()) return 0;
    return _priceBook.bid.begin()->second;
}
int OptionSyntheticConsolidator::getBestAskVolume() const
{
    if (_priceBook.ask.empty()) return 0;
    return _priceBook.ask.begin()->second;
}

pair<int, int> OptionSyntheticConsolidator::getManipulatedBidInfo() const
{
    if (_priceBook.bid.empty() || _priceBook.ask.empty()) 
    {
        if (!_pTrueUnderlying)
            return make_pair(0, 0);
        else
            return {_pTrueUnderlying->bid1PriceOnMarket / static_cast<double>(_pTrueUnderlying->minTickMultiplier) * _pInstrument->minTickMultiplier + _pInstrument->offsetAdjustment, _pTrueUnderlying->bid1VolumeOnMarket};
    }
    int remainVolume = _pInstrument->lots[0];
    if (_pInstrument->bidSideTradingFlag[0])
    {
        if (!_priceBook.ask.empty() && _priceBook.bid.rbegin()->first > _priceBook.ask.rbegin()->first) 
        {
            if (!_pTrueUnderlying)
                return make_pair(0, 0);
            else
                return {_pTrueUnderlying->bid1PriceOnMarket / static_cast<double>(_pTrueUnderlying->minTickMultiplier) * _pInstrument->minTickMultiplier + _pInstrument->offsetAdjustment, _pTrueUnderlying->bid1VolumeOnMarket};
        }
        for (auto it = _priceBook.bid.begin(); it != _priceBook.bid.end(); ++it)
        {
            if (remainVolume <= it->second && (it->first < _priceBook.ask.begin()->first))
                return make_pair(it->first, _pInstrument->lots[0] - remainVolume + it->second);
            else
                remainVolume -= it->second;
        }
    }
    else
    {
        if (_pInstrument->lots[0] <= _auctionVolume) return {_auctionPrice, max<int>(_auctionVolume, 1)};
        for (auto it = _priceBook.bid.begin(); it != _priceBook.bid.end(); ++it)
        {
            if (it->first <= _auctionPrice)
            {
                if (remainVolume <= it->second)
                    return make_pair(it->first, _pInstrument->lots[0] - remainVolume + it->second);
                else
                    remainVolume -= it->second;
            }
        }
    }
    return make_pair(_priceBook.bid.rbegin()->first, _pInstrument->lots[0] - remainVolume);
}

pair<int, int> OptionSyntheticConsolidator::getManipulatedAskInfo() const
{
    if (_priceBook.ask.empty() || _priceBook.bid.empty())
    {
        if (!_pTrueUnderlying)
            return make_pair(0, 0);
        else
            return {_pTrueUnderlying->ask1PriceOnMarket / static_cast<double>(_pTrueUnderlying->minTickMultiplier) * _pInstrument->minTickMultiplier + _pInstrument->offsetAdjustment, _pTrueUnderlying->ask1VolumeOnMarket};
    }
    int remainVolume = _pInstrument->lots[0];

    if (_pInstrument->bidSideTradingFlag[0])
    {
        if (!_priceBook.bid.empty() && _priceBook.ask.rbegin()->first < _priceBook.bid.rbegin()->first)
        {
            if (!_pTrueUnderlying)
                return make_pair(0, 0);
            else
                return {_pTrueUnderlying->ask1PriceOnMarket / static_cast<double>(_pTrueUnderlying->minTickMultiplier) * _pInstrument->minTickMultiplier + _pInstrument->offsetAdjustment, _pTrueUnderlying->ask1VolumeOnMarket};
        }
        for (auto it = _priceBook.ask.begin(); it != _priceBook.ask.end(); ++it)
        {
            if (remainVolume <= it->second && (it->first > _priceBook.bid.begin()->first))
                return make_pair(it->first, _pInstrument->lots[0] - remainVolume + it->second);
            else
                remainVolume -= it->second;
        }
    }
    else
    {
        if (_pInstrument->lots[0] <= _auctionVolume) return {_auctionPrice, max<int>(_auctionVolume, 1)};
        for (auto it = _priceBook.ask.begin();it != _priceBook.ask.end(); ++it)
        {
            if (it->first >= _auctionPrice)
            {
                if (remainVolume <= it->second)
                    return make_pair(it->first, _pInstrument->lots[0] - remainVolume + it->second);
                else
                    remainVolume -= it->second;
            }
        }
    }
    return make_pair(_priceBook.ask.rbegin()->first, _pInstrument->lots[0] - remainVolume);
}

OptionSyntheticConsolidator::BidOrderBook OptionSyntheticConsolidator::getBidOrderBook() const
{
    return _orderBook.bid;
}

OptionSyntheticConsolidator::AskOrderBook OptionSyntheticConsolidator::getAskOrderBook() const
{
    return _orderBook.ask;
}

pair<int, int> OptionSyntheticConsolidator::getAuctionMatchingPrice() const
{
    if (_priceBook.bid.empty() || _priceBook.ask.empty()) return {0, 0};
    auto bestBid = _priceBook.bid.begin()->first;
    auto bestAsk = _priceBook.ask.begin()->first;
    if (bestBid < bestAsk) return {(bestBid + bestAsk) / 2, 0};
    map<int, pair<int, int>> matchingMap;
    for (auto [price, volume] : _priceBook.bid)
    {
        matchingMap[price] = make_pair(volume, 0);
    }
    for (auto [price, volume] : _priceBook.ask)
    {
        auto it = matchingMap.find(price);
        if (it == matchingMap.end())
        {
            matchingMap[price] = make_pair(0, volume);
        }
        else
        {
            it->second.second = volume;
        }
    }
    int bidAccum = 0;
    for (auto it = matchingMap.rbegin(); it != matchingMap.rend(); ++it)
    {
        bidAccum += it->second.first;
        it->second.first = bidAccum;
    }
    int askAccum = 0;
    for (auto it = matchingMap.begin(); it != matchingMap.end(); ++it)
    {
        askAccum += it->second.second;
        it->second.second = askAccum;
    }
    int matchingPrice = 0;
    int maxMatchingVolume = 0;
    int minDistFromPrev = numeric_limits<int>::max();
    for (auto [price, volumePair] : matchingMap)
    {
        LOG4CPLUS_DEBUG(_logger, "Price=" << price << ", bidVolume=" << volumePair.first << ", askVolume=" << volumePair.second);
        int matchingVolume = min(volumePair.first, volumePair.second);
        if (matchingVolume > maxMatchingVolume)
        {
            minDistFromPrev = numeric_limits<int>::max();
            matchingPrice = price;
            maxMatchingVolume = matchingVolume;
        }
        else if (matchingVolume == maxMatchingVolume)
        {
            int distFromPrev = abs(price - _auctionPrice);
            if (distFromPrev < minDistFromPrev)
            {
                minDistFromPrev = distFromPrev;
                matchingPrice = price;
                maxMatchingVolume = matchingVolume;
            }
        }
    }
    return {matchingPrice, maxMatchingVolume};
}

void OptionSyntheticConsolidator::run()
{
    MarketData marketData;
    std::pair<int, int> bidInfo;
    std::pair<int, int> askInfo;
    while(_isRunning && _pInstrument && !_pInstrument->isDeleted)
    {
        try
        {
            if (_marketDataQueue.wait_dequeue_timed(marketData, 1ms))
            {
                if (_childInstrumentIds.find(marketData.instrumentId) != _childInstrumentIds.end())
                {
                    LOG4CPLUS_INFO(_logger, "MarketData Get[" << toString(marketData) << "]");
                    excludeOwnOrder(marketData);
                    LOG4CPLUS_INFO(_logger, "MarketData No Own Orders[" << toString(marketData) << "]");
                    if (!(_pInstrument->isResponding && !marketData.bids[0] && !marketData.asks[0]))
                    {
                        switch(marketData.tradingStatus)
                        {
                            case InstrumentTradingStatus::Trading:
                            case InstrumentTradingStatus::SupervisedStop:
                            case InstrumentTradingStatus::MidBreak:
                            case InstrumentTradingStatus::Close:
                                _marketDataSnapshot[marketData.instrumentId] = marketData;
                                updateSyntheticInfo(marketData);
                                rebuildPriceBook();
                                bidInfo = getManipulatedBidInfo();
                                askInfo = getManipulatedAskInfo();
                                _pInstrument->bid1PriceOnMarket = bidInfo.first;
                                _pInstrument->ask1PriceOnMarket = askInfo.first;
                                _pInstrument->bid1VolumeOnMarket = bidInfo.second;
                                _pInstrument->ask1VolumeOnMarket = askInfo.second;
								_pInstrument->followMarketDataRefreshFlag = true;
                                DatabaseManager::getInstance().updateInstrument(*_pInstrument);
                                break;
                            default:
                                break;
                        }
                    }
                    _pInstrument->tradingStatus = marketData.tradingStatus;
                }
                else if (_pTrueUnderlying && strcmp(_pTrueUnderlying->instrumentId, marketData.instrumentId.c_str()))
                {
                    switch(marketData.tradingStatus)
                    {
                        case InstrumentTradingStatus::Trading:
                        case InstrumentTradingStatus::SupervisedStop:
                        case InstrumentTradingStatus::MidBreak:
                        case InstrumentTradingStatus::Close:
                            calculateOffset();
                            bidInfo = getManipulatedBidInfo();
                            askInfo = getManipulatedAskInfo();
                            _pInstrument->bid1PriceOnMarket = bidInfo.first;
                            _pInstrument->ask1PriceOnMarket = askInfo.first;
                            _pInstrument->bid1VolumeOnMarket = bidInfo.second;
                            _pInstrument->ask1VolumeOnMarket = askInfo.second;
							_pInstrument->followMarketDataRefreshFlag = true;
                            DatabaseManager::getInstance().updateInstrument(*_pInstrument);
                            break;
                        default:
                            break;
                    }
                }
            }
        }
        catch(NoSuchInstrumentError const& e)
        {
            LOG4CPLUS_ERROR(_logger, "Unknown instrument while updating consolidator:" << e.what());
        }
        catch(std::exception const& e)
        {
            LOG4CPLUS_ERROR(_logger, "Exception happened while updating consolidator:" << e.what());
        }
        catch(...)
        {
            LOG4CPLUS_ERROR(_logger, "Exception happened while updating consolidator.");
        }

    }
}

void OptionSyntheticConsolidator::excludeOwnOrder(MarketData & marketData_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto index = hashInstrumentId(marketData_.instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        throw NoSuchInstrumentError(marketData_.instrumentId);
    }
    auto& instrument = instruments[index];
    for (int level = 0; level < MAX_LEVEL; ++level)
    {
        if (marketData_.bids[0])
        {
            int bidPrice = instrument.bidOrderPrice[level];
            int bidVolume = instrument.bidVolume[level];
            if (bidPrice == marketData_.bids[0]->price)
            {
                marketData_.bids[0]->volume -= bidVolume;
            }
            if (marketData_.bids[0]->volume <= 0)
            {
                marketData_.bids[0] = marketData_.bids[1];
                marketData_.bids[1] = marketData_.bids[2];
                marketData_.bids[2] = marketData_.bids[3];
                marketData_.bids[3] = marketData_.bids[4];
                marketData_.bids[4].reset();
            }
        }
        if (marketData_.asks[0])
        {
            int askPrice = instrument.askOrderPrice[level];
            int askVolume = instrument.askVolume[level];
            if (askPrice == marketData_.asks[0]->price)
            {
                marketData_.asks[0]->volume -= askVolume;
            }
            if (marketData_.asks[0]->volume <= 0)
            {
                marketData_.asks[0] = marketData_.asks[1];
                marketData_.asks[1] = marketData_.asks[2];
                marketData_.asks[2] = marketData_.asks[3];
                marketData_.asks[3] = marketData_.asks[4];
                marketData_.asks[4].reset();
            }
        }
    }
}
void OptionSyntheticConsolidator::updateSyntheticInfo(MarketData const& marketData_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto index = hashInstrumentId(marketData_.instrumentId);
    if (index < 0 || index >= instrumentsSize)
    {
        throw NoSuchInstrumentError(marketData_.instrumentId);
    }
    PriceType strike = instruments[index].strike;
    unique_lock<mutex> lck(_syntheticPairMutex);
    auto it = _syntheticOptionPairs.find(strike);
    if (it == _syntheticOptionPairs.end()) return;
    auto syntheticPair = it->second;
    lck.unlock();
    auto bidInfo = getSyntheticBidInfo(syntheticPair);
    auto askInfo = getSyntheticAskInfo(syntheticPair);
    LOG4CPLUS_DEBUG(_logger, "------------------Bid Info------------------\n" << toString(bidInfo));
    LOG4CPLUS_DEBUG(_logger, "------------------Ask Info------------------\n" << toString(askInfo));
    _syntheticInfoByStrike[strike] = {bidInfo, askInfo};
}

void OptionSyntheticConsolidator::subscribePriceBook(PriceBookSubscriber subscriber_)
{
    if (!subscriber_) return;
    _priceBookPublisher.addSubscriber(subscriber_);
    subscriber_->onMessage(_priceBookPublisher.getSnapshot());
}

void OptionSyntheticConsolidator::unsubscribePriceBook(PriceBookSubscriber subscriber_)
{
    if (!subscriber_) return;
    _priceBookPublisher.removeSubscriber(subscriber_);
}

void OptionSyntheticConsolidator::subscribeOrderBook(OrderBookSubscriber subscriber_)
{
    if (!subscriber_) return;
    _orderBookPublisher.addSubscriber(subscriber_);
    subscriber_->onMessage(_orderBookPublisher.getSnapshot());
}

void OptionSyntheticConsolidator::unsubscribeOrderBook(OrderBookSubscriber subscriber_)
{
    if (!subscriber_) return;
    _orderBookPublisher.removeSubscriber(subscriber_);
}

std::string toString(std::vector<PriceVolume> syntheticInfo)
{
    stringstream ss;
    for (auto priceVolume : syntheticInfo)
    {
        ss << "Price: " << priceVolume.price << '\t' << "Volume: " << priceVolume.volume << '\n';
    }
    return ss.str();
}
