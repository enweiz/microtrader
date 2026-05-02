#pragma once

#include <map>
#include <optional>
#include <unordered_map>
#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"

class FutureMarketMakingStrategy : public Strategy, public MessageSubscriber<MarketData>
{
	enum class NeedRequoteCondition
	{
		NO_NEED,
		CONDITIONAL_NEED,
		JUST_NEED,
	};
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
    struct OrderPair
    {
        Instrument* pInstrument = nullptr;
        Instrument* pBaseInstrument = nullptr;
        Order *pBidOrder = nullptr;
        Order *pAskOrder = nullptr;
		Order *pBidOneVolumeOrder = nullptr;
		Order *pAskOneVolumeOrder = nullptr;
        Order *pBidHedgeOrder = nullptr;
        Order *pAskHedgeOrder = nullptr;
        VolumeType bidVolumeToHedge = 0;
        VolumeType askVolumeToHedge = 0;
        TradingStatus bidStatus = TradingStatus::Ready;
        TradingStatus askStatus = TradingStatus::Ready;
		TradingStatus bidOneVolumeStatus = TradingStatus::Ready;
		TradingStatus askOneVolumeStatus = TradingStatus::Ready;
        MarketData marketData;
        bool marketDataUpdatedBidFlag = false;
        bool marketDataUpdatedAskFlag = false;
		bool marketDataUpdatedBidOneVolumeFlag = false;
		bool marketDataUpdatedAskOneVolumeFlag = false;
		bool autoRequoteBidFlag = false;
		bool autoRequoteAskFlag = false;
		bool autoRequoteBidOneVolumeFlag = false;
		bool autoRequoteAskOneVolumeFlag = false;
		bool bidHedgeFlag = false;
		bool askHedgeFlag = false;
		bool bidOneVolumeHedgeFlag = false;
		bool askOneVolumeHedgeFlag = false;
        MarketData baseMarketData;
        bool baseMarketDataUpdatedBidFlag = false;
        bool baseMarketDataUpdatedAskFlag = false;
		bool baseMarketDataUpdatedBidOneVolumeFlag = false;
		bool baseMarketDataUpdatedAskOneVolumeFlag = false;
        int bidHedgeRetries = 0;
        int askHedgeRetries = 0;
        std::optional<double> bidBaseOffset;
        std::optional<double> askBaseOffset;

		double bidPassiveTradeCostMoney = 0.0;
		double askPassiveTradeCostMoney = 0.0;
		std::chrono::milliseconds bidLossWaitTime{ 0 };
		std::chrono::milliseconds askLossWaitTime{ 0 };
		std::chrono::steady_clock::time_point bidWaitStart;
		std::chrono::steady_clock::time_point askWaitStart;

		std::chrono::steady_clock::time_point askSendStart;
		std::chrono::steady_clock::time_point bidSendStart;
		std::chrono::steady_clock::time_point askOneVolumeSendStart;
		std::chrono::steady_clock::time_point bidOneVolumeSendStart;
    };
public:
    FutureMarketMakingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired_);
    FutureMarketMakingStrategy() {}

    std::string getParameters() const override final;
    void setParameters(std::string const& paramStr_) override final;
    void strategyMain() override final;

    void onMessage(MarketData const& marketData_)
    {
        if (!_marketDataQueue.try_enqueue(marketData_))
        {
            LOG4CPLUS_WARN(_logger, "Queue Full:Market Data Discarded[" << ::toString(marketData_) << "]");
        }
    }

    void onMarketData(MarketData const& marketData_);

private:
    bool initStrategyJobs() override final;
    bool cleanUpStrategyJobs() override final;
    std::optional<PriceType> getSuggestedBid(OrderPair const& orderPair_, int minJoinVolume_);
    std::optional<PriceType> getSuggestedAsk(OrderPair const& orderPair_, int minJoinVolume_);

	std::pair<std::optional<PriceType>, std::optional<PriceType>> getSuggestedPrices(OrderPair const& orderPair_);
	std::pair<std::optional<PriceType>, std::optional<PriceType>> getOneVolumeSuggestedPrices(OrderPair const& orderPair_);
    std::pair<std::optional<PriceType>, std::optional<PriceType>> doGetSuggestedPrices(OrderPair const& orderPair_, int minJoinVolume_, int minSpreadTick_ = 0);

	NeedRequoteCondition bidRequoteNeeded(OrderPair const& orderPair_);
	NeedRequoteCondition askRequoteNeeded(OrderPair const& orderPair_);
	NeedRequoteCondition bidOneVolumeRequoteNeeded(OrderPair const& orderPair_);
	NeedRequoteCondition askOneVolumeRequoteNeeded(OrderPair const& orderPair_);

    OpenClose getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_);
    void updateBaseOffset(OrderPair& orderPair_);

    std::unordered_map<std::string_view, OrderPair> _orderBook;
	std::unordered_map<std::string_view, OrderPair*> _baseInstrumentHash;
	char _delimeter = ';';

    int _requoteTicks = 0;
    int _backupTicks = 0;
    int _limitProtectTicks = 10;
    int _positionLimit = 10000;
    int _hedgeProtectionTicks = 5;
    VolumeType _minJoinVolume = 10;
    int _windowSize = 20;
	int _timeToWaitForOneTickMoneyLoss = 10000;//ms
	int _timeToWaitForNoLossTrade = 500;//ms
	int _maxQuoteTick = 0;
	int _minQuoteTick = 0;
	int _oneVolumeJoinVolume = 0;
	int _oneVolumeMinSpread = 0;

	bool _oneVolumeOrderFlag = false;
	
	unsigned int _timeToAutoRequote = 5000;//ms

	unsigned int _stopLossThreshold = 500;
	std::chrono::seconds _totalPnlCheckTime{ 60 };
	std::chrono::steady_clock::time_point _totalPnlCheckStart;
	std::optional<double> _totalPnl = nullopt;
	bool _bigLossStopFlag = false;

    LockFreeMPMCQueue<MarketData> _marketDataQueue{MAX_QUEUE_LENGTH};
};
