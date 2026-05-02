#pragma once

#include <map>
#include <optional>
#include <unordered_map>
//#include <deque>
#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"

using OptionalPrice = std::optional<PriceType>;
struct OptionalPricePair
{
	OptionalPrice bidPrice = nullopt;
	OptionalPrice askPrice = nullopt;

	bool compareIntegrity(OptionalPricePair const& rhs) const;
};

//class TraversalibleMarketDataRecordQueue
//{
//public:
//	void setRollingWindow(int second_);
//	void insertData(PriceType newPrice_);
//	void clear();
//	OptionalPrice getInterval();
//
//private:
//	struct MarketDataRecord
//	{
//		std::chrono::steady_clock::time_point freshTime;
//		PriceType lastPriceOnMarket;
//	};
//
//	std::chrono::seconds _recordTime{ 0 };
//	std::deque<MarketDataRecord> _data;
//};

class FlexibleHedgeFutureMarketMakingStrategy : public Strategy, public MessageSubscriber<MarketData>
{
private:
	enum class QuoteMode
	{
		STABLE_QUOTE_MODE,
		STABLE_HEDGE_MODE,
		QUICK_HEDGE_MODE,
		CLEAN_UP_MODE,
	};

	class SyntheticQuote
	{
	public:
		Order* bidOrder = nullptr;
		Order* askOrder = nullptr;

		void clear();
		bool isTraded() const;
		OptionalPricePair getQuotePrices() const;
		QuoteStatus getSyntheticQuoteStatus();
		int getTradedPositionExposure() const;
		PriceType getTradedMoneyExposure() const;
		
		VolumeType getBidOriginalVolume() const;
		VolumeType getBidTotalVolume() const;
		VolumeType getBidResidueVolume() const;
		OptionalPrice getBidPrice() const;
		VolumeType getAskOriginalVolume() const;
		VolumeType getAskTotalVolume() const;
		VolumeType getAskResidueVolume() const;
		OptionalPrice getAskPrice() const;
	};

	//enum class BiasCondition
	//{
	//	NEUTRAL,
	//	UP,
	//	DOWN,
	//};

	struct InstrumentQuoteInfo
	{
		Instrument* pInstrument = nullptr;
		Instrument* pBaseInstrument = nullptr;

		QuoteMode quoteMode = QuoteMode::STABLE_QUOTE_MODE;
		SyntheticQuote obligationOrder, spreadOrder;
		Order* hedgeOrder;

		bool stopLossFlag = false;
		bool limitObligationOrderTradedFlag = false;

		std::optional<double> bidBaseOffset;
		std::optional<double> askBaseOffset;
		std::optional<double> recentBidBaseOffset;
		std::optional<double> recentAskBaseOffset;
		MarketData marketData, baseMarketData;
		std::optional<double> conservativeBaseBid = nullopt, conservativeBaseAsk = nullopt;
		std::optional<double> effectiveBaseBid = nullopt, effectiveBaseAsk = nullopt;
		std::optional<double> effectiveBid = nullopt, effectiveAsk = nullopt;

		int hedgeRetries = 0;
		int positionExposure = 0;
		PriceType moneyExposure = 0; //整数化cost
		PriceType averageTradeCost = 0; //整数化cost，保守取整

		bool obligationFulfillFlag = false;
		std::chrono::steady_clock::time_point obligationFulfillStart;

		bool bigNetPositionFlag = false;
		std::chrono::steady_clock::time_point stableHedgeShiftStart;

		bool breakDownFlag = false;
		std::chrono::steady_clock::time_point tradeStart;

		//BiasCondition bias = BiasCondition::NEUTRAL;

		//TraversalibleMarketDataRecordQueue marketDataRecordQueue;
	};

public:
	FlexibleHedgeFutureMarketMakingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_);
	FlexibleHedgeFutureMarketMakingStrategy() {}

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override final;
	void strategyMain() override final;

	void onMessage(MarketData const& marketData_);
	void processMarketData(MarketData const& marketData_);

	void processOrders() override;

private:
	bool initStrategyJobs() override final;
	bool cleanUpStrategyJobs() override final;

	std::unordered_map<std::string_view, InstrumentQuoteInfo> _instrumentBook;
	LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };

	int _requoteTicks = 0;
	int _backupTicks = 0;
	int _limitProtectTicks = 10;
	int _positionLimit = 10000;
	int _hedgeProtectionTicks = 5;
	int _maxQuoteTick = 0;
	int _windowSize = 20;
	VolumeType _obligationJoinVolume = 10;
	int _obligationMinQuoteTick = 0;
	VolumeType _spreadJoinVolume = 0;
	int _spreadMinQuoteTick = 0;
	int _tolerablePositionExposure = 1;
	int _orderBookStableDepth = 10;
	double _orderBookStableCommittee = 2.0;
	int _limitHedgeProfitTick = -1;//可正可负
	int _stopLossTick = 1;
	bool _doubleLevelQuoteFlag = false;
	bool _finishQuickHedgeFlag = false;
	int _samePlaceHedgeThreshold = 10;
	int _stableHedgeShiftingTime = 60;//s
	int _smallTradeHedgeWaitTime = 10000;//ms

	bool _aggressiveBOSFlag = false;
	bool _noCrossFlag = false;

	int _baseWindowSize = 2;

	//int _maxStopLossTick = 3;
	//int _volatilityTimeRollingWindow = 60;//s

	//int _afterStopLossBiasTick = 1;
	//bool _biasNoCrossFlag = true;

	const std::chrono::seconds _noNewTickAutoRefreshTime{ 5 };

	OptionalPrice getSuggestedBid(InstrumentQuoteInfo const& orderPair_, int minJoinVolume_);
	OptionalPrice getSuggestedAsk(InstrumentQuoteInfo const& orderPair_, int minJoinVolume_);
	OptionalPricePair doGetSuggestedPrices(InstrumentQuoteInfo const& orderPair_, int minJoinVolume_, int minSpreadTick_ = 0);
	OptionalPricePair getObligationSuggestedPrices(InstrumentQuoteInfo const& orderPair_);
	OptionalPricePair getObligationSuggestedPricesWithLimitHedge(InstrumentQuoteInfo const& orderPair_);
	OptionalPricePair getSpreadSuggestedPrices(InstrumentQuoteInfo const& orderPair_);
	bool isObligationNeedChange(InstrumentQuoteInfo const& orderPair_);
	bool isSpreadNeedChange(InstrumentQuoteInfo const& orderPair_);
	bool isHedgeLimitNeedStopLoss(InstrumentQuoteInfo& orderPair_, Order& hedgeOrder);
	bool isInstrumentLimitedNotToQuote(Instrument* ins_, int level_ = 0);
	bool isOrderBookStable(InstrumentQuoteInfo const& orderPair_);
	OpenClose getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_);
	void updateBaseOffset(InstrumentQuoteInfo& orderPair_);
	void updateConservativePrices(InstrumentQuoteInfo& orderPair_);
	void updateAverageTradeCost(InstrumentQuoteInfo& orderPair_);
	void updateInstrumentObligationStat(InstrumentQuoteInfo& orderPair_);
	
	bool sendQuote(SyntheticQuote& quote, Instrument* pIns, OptionalPricePair price, VolumeType volume, std::string comments = "", bool MMflag = true);
	bool sendUnbalanceQuote(SyntheticQuote& quote, Instrument* pIns, OptionalPricePair price, VolumeType askVolume, VolumeType bidVolume, std::string comments = "", bool MMflag = true);
	bool deleteQuote(SyntheticQuote& quote);

	void doQuote(InstrumentQuoteInfo& insInfo_);
	void doQuickHedge(InstrumentQuoteInfo& insInfo_);
};