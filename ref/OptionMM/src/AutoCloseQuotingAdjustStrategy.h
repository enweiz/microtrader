#pragma once

#include <map>
#include <unordered_map>
#include "../IQuoteRequestListener.h"
#include "../IQuoteListener.h"
#include "../Strategy.h"
#include "../MarketDataService.h"
#include "../VolatilityCurveBase.h"

class AutoCloseQuotingAdjustStrategy : public Strategy, public IQuoteRequestListener
{
public:
	AutoCloseQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_);
	AutoCloseQuotingAdjustStrategy() {}

	std::string getParameters() const override;
	void setParameters(std::string const& paramStr_) override;
	void strategyMain() override;

	enum class SimpleOrderStatus
	{
		Ready,
		PendingAdd,
		ExchangeOrder,
		PendingDelete,
		Terminated,
	};
	SimpleOrderStatus getSimpleOrderStatus(Quote* quote_);
	SimpleOrderStatus getSimpleOrderStatus(Order* order_);

	enum class QuoteRequestEventLogicChain
	{
		Ready,
		StrategicWaitForMarketPrice,
		QuoteResponse,
		ResponseFilled,
		TimeExpired,
	};
	enum class AutoCloseEventLogicChain
	{
		Ready,
		AutoClose,
		AutoCloseExpired,
	};

protected:
	void doStrategyJobs() override;
	bool initStrategyJobs() override;
	bool cleanUpStrategyJobs() override;

private:
	struct InstrumentInfo
	{
		InstrumentInfo(Instrument* pInstrument_, int level_ = 0);

		Instrument* pInstrument;
		int level;
		MarketData marketData;
		QuoteRequest recentQuoteRequest;

		int position = 0;
		int multiplier = 1;
		double spreadBias = 0.5;
		double deltaBias = 0.5;
		double vegaBias = 0.5;

		bool quoteRequestOccuredFlag = false;
		QuoteRequestEventLogicChain quoteResponseStatus = QuoteRequestEventLogicChain::Ready;
		std::chrono::steady_clock::time_point responseWaitExpiryTime;
		std::chrono::steady_clock::time_point responseLatestStartTime;
		std::chrono::steady_clock::time_point responseExpiryTime;
		std::chrono::milliseconds responseRemainingMilliSec{ 20000 };
		std::chrono::milliseconds responseValidMilliSec{ 0 };
		std::optional<std::chrono::steady_clock::time_point> quoteStartTime = nullopt;

		bool tradeEventFlag = false;// Quote和preQuote的某一方向发生成交后触发,在autoclose逻辑链中不重复触发
		AutoCloseEventLogicChain autoCloseStatus = AutoCloseEventLogicChain::Ready;

		void setOptionSpread(int maxSpreadThreshold_, bool cleanUp_ = false);

		Quote* pPreQuote = nullptr;
		Quote* pQuote = nullptr;
		Order* pCloseOrder = nullptr;
		bool doReset();
		bool doCounterReset();

		double tradedPrice = 0.0;//无论PriceType为int还是double，这里都是一个加权平均的double
		int totalTradedVolumeFromOrderQuote = 0;
		int totalTradedVolumeFromTrade = 0;
		void statisticTrade(Trade& trade_);

		std::set<int> internalOrderIds;
		std::set<int> internalQuoteIds;
		bool checkTraded();
		bool checkNeedDelete();
		bool checkCanSend();
		bool checkDCESingleQuote();
		bool checkCanClose(int autoCloseMaxTick_);

		int secondMandateCount = 0;
		int minuteMandateCount = 0;
	    float positionFader = 0;
        PriceType minimumTick = NAN;
    };

	struct BaseInstrumentGroup
	{
		Instrument* pBaseInstrument = nullptr;
		double cashDelta = 0;
		double vega = 0;

		bool pureExpiry = true;

		std::vector<InstrumentInfo*> positions;
		std::set<ExpirySetting*> expiries;
		std::shared_ptr<VolatilityCurveBase> pCurve = nullptr;
	};
	void setOptionOffset(BaseInstrumentGroup& groupInfo_);
	
	std::vector<InstrumentInfo> _positionList;
	std::unordered_map<std::string_view, InstrumentInfo*> _positionMap;
	std::unordered_map<std::string_view, BaseInstrumentGroup> _baseInstrumentGroups;

	const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	int _maxSpreadThreshold = 200;
	double _deltaFadeLowerBound = 5000000;
	double _deltaFadeUpperBound = 20000000;
	int _maxBaseOffsetTick = 100;
	double _vegaFadeLowerBound = 10000;
	double _vegaFadeUpperBound = 20000;
	double _maxVolOffset = 0.005;
	double _targetDelta = 0;
	double _targetVega = 0;

	int _autoCloseMaxTick = 0;//最大退让平仓tick数
	bool _autoCloseFlag = false;//控制自动平仓功能的开关

	int _responseLatestStartTime = 20;//最晚响应时间s
	int _responseDelaySec = 7;//回应等待时间s
	int _responseKeepSec = 12;//回应持续时间s
	int _obligationSec = 10;//义务判定时间s
    std::atomic<VolumeType> _faderBaseVolume = 20;

	void onTrade(Trade const& trade_) override;

	LockFreeMPMCQueue<QuoteRequest> _quoteRequestQueue{ MAX_QUEUE_LENGTH };
	void onQuoteRequest(const QuoteRequest& quoteRequest_);

	std::unordered_map<int64_t, Quote> _quoteFeedsByInternalQuoteId;
	void onQuote(Quote const& quote_) override;

	void processQuoteRequests();
	void processMarketDatas();

    void processMessage(Trade const& trade_);
    void processMessage(Order const& order_);
    void processMessage(Quote const& quote_);
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}
	
	bool sendQuote(Quote& quote_);
	bool doSendQuote(InstrumentInfo& insInfo_);
	bool deleteQuote(Quote& quote_);
	bool doCancelAllQuote(InstrumentInfo& insInfo_);

	bool sendOrder(Order& order_);
	bool doSendCloseOrder(InstrumentInfo& insInfo_);

	OpenClose getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_);

	void updateSpread();
	bool quoteRequestEventLogicChain(InstrumentInfo& insInfo_);
	bool autoCloseEventLogicChain(InstrumentInfo& insInfo_);

	void quote();
    void fadePosition(InstrumentInfo& insInfo_);

	// 流控
	void autoCheckMandateSpeed();
	std::chrono::steady_clock::time_point _lastClearSecondMandateCountTime;
	std::chrono::steady_clock::time_point _lastClearMinuteMandateCountTime;
	int _secondMandateSpeedLimit = 10;
	int _minuteMandateSpeedLimit = 300;

	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();
};
