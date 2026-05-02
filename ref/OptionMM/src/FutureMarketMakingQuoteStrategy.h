#pragma once

#include <map>
#include <unordered_map>
#include <optional>
#include <chrono>
#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"
#include "../IQuoteListener.h"

class FutureMarketMakingQuoteStrategy : public Strategy, public MessageSubscriber<MarketData>, public IQuoteListener
{
    enum class TradingStatus
    {
		LossWait,
        Ready,
        PendingAdd,
        ExchangeOrder,
        Filled,
        PendingHedge,
        Hedged,
        PendingDelete,
        Deleted,
    };
    struct QuoteInfo
    {
        Instrument* pInstrument = nullptr;
        Instrument* pBaseInstrument = nullptr;
		Quote *pQuote = nullptr;
		Quote *pPrevQuote = nullptr;
        Order *pHedgeOrder = nullptr;
        VolumeType volumeToHedge = 0;//正数需long，负数需short
        TradingStatus quoteStatus = TradingStatus::Ready;
        MarketData marketData;
        bool marketDataUpdated = false;
        MarketData baseMarketData;
        bool baseMarketDataUpdated = false;
        int bidHedgeRetries = 0;
        int askHedgeRetries = 0;
        std::optional<double> bidBaseOffset;
        std::optional<double> askBaseOffset;
		bool timeExpiredFlag = false;
		double passiveTradeCostMoney = 0.0;
		std::chrono::milliseconds lossWaitTime{ 0 };
		std::chrono::steady_clock::time_point waitStart;
		std::chrono::steady_clock::time_point sendStart;
		bool autoRequoteFlag = false;
    };
public:
    FutureMarketMakingQuoteStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired_);
    FutureMarketMakingQuoteStrategy() {}

    std::string getParameters() const override final;
    void setParameters(std::string const& paramStr_) override final;
    void strategyMain() override final;

	void onQuote(Quote const& quote_) override;
	void onMessage(MarketData const& marketData_) override;

	bool sendQuote(Quote &quote_);
	bool deleteQuote(Quote &quote_);

private:
    bool initStrategyJobs() override final;
    bool cleanUpStrategyJobs() override final;
    std::optional<PriceType> getSuggestedBid(QuoteInfo const& quoteInfo_);
    std::optional<PriceType> getSuggestedAsk(QuoteInfo const& quoteInfo_);
    bool requoteNeeded(QuoteInfo const& quoteInfo_);
    OpenClose getOpenClose(Instrument* pInstrument_, LongShort quoteInfo_);
    void updateBaseOffset(QuoteInfo& quoteInfo_);

    int _requoteTicks = 1;
    int _backupTicks = 0;
    int _limitProtectTicks = 10;
    int _positionLimit = 10000;
    int _hedgeProtectionTicks = 5;
    VolumeType _minJoinVolume = 10;
	int _maxTick = 5;
    int _windowSize = 20;
    char _delimeter = ';';
	unsigned int _timeToWaitForOneTickMoneyLoss = 1000;//ms
	unsigned int _timeToWaitForNoLossTrade = 500;//ms
	unsigned int _timeToAutoRequote = 5000;//ms

	std::unordered_map<std::string_view, QuoteInfo> _quoteBook;
	std::unordered_map<std::string_view, QuoteInfo*> _baseInstrumentHash;
	LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };
	LockFreeMPMCQueue<Quote> _quoteFeedQueue{ MAX_QUEUE_LENGTH };
	std::unordered_map<int64_t, Quote> _quoteFeedsByInternalQuoteId;

	void processMarketDatas();
	void processQuotes();
	void processOrders() override;
};
