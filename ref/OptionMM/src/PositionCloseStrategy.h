#pragma once

#include "../Strategy.h"
#include "../MarketDataService.h"

class PositionCloseStrategy : public Strategy
{
public:
	PositionCloseStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_);
	PositionCloseStrategy() {}

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override;
	void setQuickParameters(std::string const& paramStr_) override final;
	void strategyMain() override;

private:
	void doStrategyJobs() override;
	bool initStrategyJobs() override;
	bool cleanUpStrategyJobs() override;

	void processMarketDatas();

	void processMessage(Order const& order_);
    void processMessage(Trade const& trade_) {}
    void processMessage(Quote const& quote_) {}
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}
	struct InstrumentInfo
	{
		InstrumentInfo(Instrument* pInstrument_, PositionCloseStrategy* pStrategy_, int level_ = 0);

		Instrument* pInstrument;
		PositionCloseStrategy* pStrategy;
		int level;
		int longPosition = 0;
		int shortPosition = 0;
		double tick = 0.0;
		Order* pHitOrder = nullptr;
		Order* pDimeAskOrder = nullptr;
		Order* pDimeBidOrder = nullptr;
		bool lastBidHitterFlag = false;
		bool lastAskHitterFlag = false;
		bool lastBidDimerFlag = false;
		bool lastAskDimerFlag = false;

		PriceType lastTheoPrice = UNINITIALIZED_DOUBLE;
		MarketData marketData;

		void refreshTheoreticalPrices();

		enum class HitterLogicChain : unsigned char
		{
			Ready,
			Hit,
			Finish,
		}_hitterLogicChain = HitterLogicChain::Ready;
		bool recheckHitFlag = false;
		bool checkHit();
		bool doSendHitOrder();
		bool hitterLogicChain();
		int hitVolume = 0;
		optional<PriceType> hitPrice = std::nullopt;
		LongShort hitLongShort = LongShort::LONG_SHORT_UNINITIALIZED;

		enum class DimerLogicChain : unsigned char
		{
			Ready,
			Diming,
		};
		DimerLogicChain _bidDimerLogicChain = DimerLogicChain::Ready;
		bool bidDimerLogicChain();
		DimerLogicChain _askDimerLogicChain = DimerLogicChain::Ready;
		bool askDimerLogicChain();
		void refreshDime();
		bool doSendDimeOrder(LongShort longShort_);
		
		std::optional<PriceType> bidDimePrice = std::nullopt;
		std::optional<PriceType> askDimePrice = std::nullopt;

		// 辅助函数
		enum class SimpleOrderStatus : unsigned char
		{
			Ready,
			PendingAdd,
			ExchangeOrder,
			PendingDelete,
			Terminated,
		};
		SimpleOrderStatus getSimpleOrderStatus(Order* order_);

		bool checkCanSend(LongShort longShort_);
		OpenClose getOpenClose(LongShort longShort_, int volume_);
		int getClosableVolume(LongShort longShort_);
	};
	std::vector<InstrumentInfo> _positionList;
	std::unordered_map<std::string_view, InstrumentInfo*> _positionMap;

	std::shared_ptr<VolatilityCurveBase> _pCurve = nullptr;
	ExpirySetting* _pExpiry = nullptr;

	const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	std::atomic<bool> _closeMode = true;	
	std::atomic<int> _hitCredit = 0;
	std::atomic<int> _hitVolume = 5;
	std::atomic<int> _dimeCredit = 0;
	std::atomic<int> _dimeVolume = 1;

	// 发单量限制
	int _sendOrderCheckNum = 5000;
	int _sendOrderCheckCount = 0;
	bool sendOrder(Order& order_);
	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();
};