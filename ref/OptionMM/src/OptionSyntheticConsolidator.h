#include "IInstrumentConsolidator.h"
#include "MessageSubscriber.h"
#include "MarketDataService.h"
#include "MessagePublisher.h"

#include <unordered_map>
#include <unordered_set>
#include <shared_mutex>
#include <atomic>
#include <future>
#include <log4cplus/logger.h>
#include <log4cplus/loggingmacros.h>
#include <vector>

class OptionSyntheticConsolidator : public IInstrumentConsolidator, public MessageSubscriber<MarketData>
{
public:
    using SyntheticPair = std::pair<Instrument*, Instrument*>;
    using BidOrderBook = std::map<PriceType, std::vector<std::pair<VolumeType, SyntheticPair>>, std::greater<PriceType>>;
    using AskOrderBook = std::map<PriceType, std::vector<std::pair<VolumeType, SyntheticPair>>, std::less<PriceType>>;
    struct OrderBook
    {
        InstrumentIdType instrumentId;
        BidOrderBook bid;
        AskOrderBook ask;
    };
    using OrderBookSubscriber = MessageSubscriber<OrderBook>*;

    OptionSyntheticConsolidator(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expiryDate_, Instrument* pInstrument_);
    virtual ~OptionSyntheticConsolidator();

    BidPriceBook getBidPriceBook() const override;
    AskPriceBook getAskPriceBook() const override;
    int getBestBidPrice() const override;
    int getBestAskPrice() const override;
    int getBestBidVolume() const override;
    int getBestAskVolume() const override;
    std::pair<int, int> getManipulatedBidInfo() const override;
    std::pair<int, int> getManipulatedAskInfo() const override;
    void addInstrument(std::string instrumentId_) override;
    void setChildInstrumentIds(std::vector<std::string> instrumentIds_) override;
    bool linkChildInstruments() override;
    std::vector<std::string> getChildInstrumentIds() const override;
    void rebuildPriceBook() override;
    ConsolidatorType getType() const override {return ConsolidatorType::OptionSynthetic;}
    void subscribePriceBook(PriceBookSubscriber subscriber_) override;
    void unsubscribePriceBook(PriceBookSubscriber subscriber_) override;
    void subscribeOrderBook(OrderBookSubscriber subscriber_);
    void unsubscribeOrderBook(OrderBookSubscriber subscriber_);

    void calculateOffset();

    BidOrderBook getBidOrderBook() const;
    AskOrderBook getAskOrderBook() const;

    void onMessage(MarketData const& marketData_)
    {
       if (! _marketDataQueue.try_enqueue(marketData_))
       {
           LOG4CPLUS_WARN(_logger, "Name:" << _pInstrument->instrumentId <<", MarketData discarded due to full queue:" << toString(marketData_));
       }
    }

    void excludeOwnOrder(MarketData & marketData_);

    void run();
    
private:
    std::pair<int, int> getAuctionMatchingPrice() const;
    std::vector<PriceVolume> getSyntheticBidInfo(SyntheticPair const& syntheticPair_);
    std::vector<PriceVolume> getSyntheticAskInfo(SyntheticPair const& syntheticPair_);
    void updateSyntheticInfo(MarketData const& marketData_);

    OrderBook _orderBook;
    PriceBook _priceBook;
    std::unordered_map<PriceType, SyntheticPair> _syntheticOptionPairs;
    std::vector<Instrument*> _futuresInstruments;
    std::unordered_set<std::string> _childInstrumentIds;
    ExchangeId _exchangeId;
    std::string _underlyingId;
    ExpiryDateType _expiryDate;
    std::atomic<int64_t> _auctionPrice = 0;
    std::atomic<int> _auctionVolume = 0;
    int _minTickMultiplier = 10000;
    std::atomic<int> _offset = 0;
    Instrument* _pTrueUnderlying = nullptr;
    Instrument* _pInstrument = nullptr;
    std::unordered_map<std::string, MarketData> _marketDataSnapshot;
    std::unordered_map<PriceType, std::pair<std::vector<PriceVolume>, std::vector<PriceVolume>>> _syntheticInfoByStrike;

    mutable std::shared_mutex _mutex;
    mutable std::mutex _syntheticPairMutex;
    BlockingLockFreeMPMCQueue<MarketData> _marketDataQueue{MAX_QUEUE_LENGTH};
    log4cplus::Logger _logger;
    std::future<void> _runningFuture;
    std::atomic<bool> _isRunning = false;
    MessagePublisher<PriceBook> _priceBookPublisher;
    MessagePublisher<OrderBook> _orderBookPublisher;
};

std::string toString(std::vector<PriceVolume> syntheticInfo);
