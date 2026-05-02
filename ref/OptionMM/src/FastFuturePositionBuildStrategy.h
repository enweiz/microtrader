#pragma once

#include <chrono>

#include "../Strategy.h"
#include "../MarketDataService.h"

class FastFuturePositionBuildStrategy : public Strategy
{
public:
	FastFuturePositionBuildStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);
	FastFuturePositionBuildStrategy() {}

	std::string getParameters() const override;
	void setParameters(std::string const& paramStr_) override;
	//void setQuickParameters(std::string const& paramStr_) override final;
	void doStrategyJobs() override;

	void onOrder(Order const& order_) override;

private:
	bool initStrategyJobs() override;
	bool cleanUpStrategyJobs() override;
	void strategyMain() override;

	const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	Instrument* _pInstrument = nullptr;
	Order* _pLimitOrder = nullptr;
	Order* _pFAKOrder = nullptr;

	MarketData _marketData;
	chrono::steady_clock::time_point _marketDataGotTime;
	bool _tradeChanceFlag = false;
	bool _newMarketDataFlag = false;
	chrono::steady_clock::time_point _lastSelfTradeTime;

	void excludeUnwantedOrder(Order const& order_);
	int getTradedVolume(Order* order_);
	int getOriginalVolume(Order* order_);
	OpenClose getOpenClose(LongShort longShort_, int volume_);

	void processMessage(Order const& order_);
    void processMessage(Trade const & trade_) {}
    void processMessage(Quote const & quote_) {}
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}
	void processMarketDatas();

	int _selfTradeCount = 0;
	int _netVolumeTraded = 0;
	PriceType _selfTradePrice = 0;
	PriceType _tick;
	int _selfTradeVolume = 0;
	std::optional<VolumeType> _initMarketVolume = std::nullopt;

	int _tartgetPosition = 0;
	int _minTradeSpread = 1;
	int _maxSelfTradeTimes = 3;
	int _limitProtectTicks = 10;
	int _waitMilliSeconds = 50;
	int _hedgeProtectionTicks = 5;
	int _selfTradeIntervalMilliSeconds = 2000;
	int _selfTradeOnMarketVolumeRatioPercent = 0;
	bool _limitHedgeFlag = false;

	enum class SimpleOrderStatus : unsigned char
	{
		Ready,
		PendingAdd,
		ExchangeOrder,
		PendingDelete,
		Terminated,
	};
	SimpleOrderStatus getSimpleOrderStatus(Order* order_);

	enum class SelfTradeLogicChain : unsigned char
	{
		Ready,
		StrategicWait,
		SelfTrade,
		WaitForFAK,
		WaitForLimit,
		Hedge,
		LimitHedge,
	}_selfTradeLogicChain = SelfTradeLogicChain::Ready;
	bool selfTradeLogicChain();

	bool doSelfTrade();
	bool doHedge();
	bool doLimitHedge();
	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();
};
