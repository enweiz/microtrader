#pragma once

#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"

#include "../VolatilityService.h"

class DominantHedgerStrategy : public Strategy
{
public:
	DominantHedgerStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override final;
	void setQuickParameters(std::string const& paramStr_) override final;

	void onOrder(Order const& order_) override;
	void onTrade(Trade const& trade_) override;

private:
	void doStrategyJobs() override final;
	bool initStrategyJobs() override final;
	bool cleanUpStrategyJobs() override final;

	void processMarketDatas();
	void doProcessMarketData(const MarketData& marketData_);

    void processMessage(Trade const& trade_);
    void processMessage(Order const& order_);
    void processMessage(Quote const & quote_) {}
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}
	void processMessage(PricingFinishedMessage const* pMsg_);

	void processMessages();
	void handleTimes();

	static const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	static const char _underlyingDelimeter = INNER_LEVEL_2_DELIMINATOR;
	static const char _innerUnderlyingDelimeter = INNER_LEVEL_3_DELIMINATOR;

	enum class SimpleOrderStatus : unsigned char
	{
		Ready,
		PendingAdd,
		ExchangeOrder,
		PendingDelete,
		Terminated,
	};
	inline SimpleOrderStatus getSimpleOrderStatus(Order* order_)
	{
		if (!order_) return SimpleOrderStatus::Ready;
		switch (order_->orderStatus)
		{
		case OrderStatus::PENDING_ADD:
			return SimpleOrderStatus::PendingAdd;
		case OrderStatus::EXCHANGE_ORDER:
		case OrderStatus::PARTIAL_FILLED:
			return SimpleOrderStatus::ExchangeOrder;
		case OrderStatus::PENDING_DELETE:
			return SimpleOrderStatus::PendingDelete;
		case OrderStatus::FILLED:
		case OrderStatus::DELETED:
		case OrderStatus::INSERT_FAILED:
		case OrderStatus::READY:
		default:
			return SimpleOrderStatus::Terminated;
		}
	}
	enum class RunningStatus : char
	{
		Stop,
		Start,
		Pause,
	};
	struct UnderlyingParas
	{
		RunningStatus runningStatus = RunningStatus::Stop;
		int creditTick = 1;
		int maxLots = 5;
		double interval = 2;//s
		int minDelta = 2;
		int maxDelta = 5;
		int targetDelta = 0;

		bool validFlag = false;

		bool clearFlag = false;

		bool operator!=(const UnderlyingParas& other_)
		{
			return runningStatus != other_.runningStatus
				|| creditTick != other_.creditTick
				|| maxLots != other_.maxLots
				|| interval != other_.interval
				|| minDelta != other_.minDelta
				|| maxDelta != other_.maxDelta
				|| targetDelta != other_.targetDelta
				|| clearFlag != other_.clearFlag;
		}
		std::string toString()
		{
			stringstream ss;
			ss << "runningStatus=" << static_cast<int>(runningStatus)
				<< ", creditTick=" << creditTick
				<< ", maxLots=" << maxLots
				<< ", interval=" << interval
				<< ", minDelta=" << minDelta
				<< ", maxDelta=" << maxDelta
				<< ", targetDelta=" << targetDelta
				<< ", clearFlag=" << clearFlag;
			return ss.str();
		}
	};
	class UnderlyingInfo
	{
	public:
		UnderlyingInfo(char underlyingId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_);

		char underlyingId[CHAR_SMALL_SIZE] = { 0 };
		char dominantId[CHAR_SMALL_SIZE] = { 0 };
		Instrument* pDominant = nullptr;

		UnderlyingParas paras;

		int orderCount = 0;
		int orderLimit = 100;
		int deltaCount = 0;
		int deltaLimit = 100;

		double avgPrice = 0;
		double totalDelta = 0;
		int toHedgeDelta = 0;

		PriceType priceTick = 1;
		MarketData lastMarketData;
		std::optional<PriceType> midPrice = std::nullopt;
		std::optional<PriceType> bestAskPrice = std::nullopt;
		std::optional<PriceType> bestBidPrice = std::nullopt;

		int level = 0;
		log4cplus::Logger* pLogger = nullptr;

		std::string doubleToString(const double& dbNum);
		std::string toString();
		void setString(std::string const& str_);
		UnderlyingParas setQuickString(std::string const& str_);

		Order* pOrder = nullptr;

		std::optional<PriceType> hedgePrice = std::nullopt;
		int hedgeVolume = 0;
		bool deleteFlag = false;
		uint64_t lastHeartBeatTime;
		enum class HedgerStatus : unsigned char
		{
			Moderate,
			Aggressive,
		}hedgerStatus = HedgerStatus::Moderate;
		HedgerStatus actualOrderStatus = HedgerStatus::Moderate;

		void reset();
		void refreshHedgePrice(double tradedDelta_);// part 1
		void refreshHedgeStatus();//part 2
		bool canSendOrder();
		bool reHedgeNeeded();
	};
	bool sendHedgeOrder(UnderlyingInfo& underInfo_);
	void renewOrder(UnderlyingInfo& underInfo_);
	void doDeleteOrder(UnderlyingInfo& underInfo_);

	std::vector<UnderlyingInfo> _underlyingList;
	std::unordered_map<std::string, UnderlyingInfo*> _underlyingMap;
	std::unordered_map<Instrument*, UnderlyingInfo*> _dominantMap;
	void setUnderlyingParas(std::string const& str_);
	void setQuickUnderlyingParas(std::string const& str_);
	std::string getUnderlyingParas() const;

	struct ParaSetMessage
	{
		UnderlyingInfo* underInfo_ = nullptr;
		UnderlyingParas newParas;
		//bool countResetFlag = false;
	};
	LockFreeSPSCQueue<ParaSetMessage> _paraSetQueue{ 4096 };

	uint64_t _lastPublishTime = 0;

	bool easySendOrder(Order& order_);
	bool easyDeleteOrder(Order& order_);

	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();

	std::optional<PriceType> getMidPrice(const MarketData& marketData_);
	VolatilityService::Reader _volatilityReader = VolatilityService::getInstance().getReader();
};
