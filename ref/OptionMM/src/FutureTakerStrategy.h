#pragma once

#include <optional>
#include <memory>
#include <array>
#include <chrono>
#include <math.h>
#include <Eigen/Core>

#include "../Strategy.h"
//#include "../MessageSubscriber.h"
#include "../MarketDataService.h"
#include "../IQuoteListener.h"
#include "FutureUtils.h"

#include "../VolatilityService.h"

using namespace FutureUtils;

class FutureTakerStrategy : public Strategy
{
public:
	enum class SimpleOrderStatus
	{
		Ready,
		PendingAdd,
		ExchangeOrder,
		PendingDelete,
		Terminated,
	};
	SimpleOrderStatus getSimpleOrderStatus(Quote* quote_)
	{
		if (!quote_)
		{
			return SimpleOrderStatus::Ready;
		}
		switch (quote_->quoteStatus)
		{
		case QuoteStatus::PENDING_ADD:
			return SimpleOrderStatus::PendingAdd;
		case QuoteStatus::EXCHANGE_ORDER:
		case QuoteStatus::PARTIAL_FILLED:
			return SimpleOrderStatus::ExchangeOrder;
		case QuoteStatus::PENDING_DELETE:
			return SimpleOrderStatus::PendingDelete;
		case QuoteStatus::FILLED:
		case QuoteStatus::DELETED:
		case QuoteStatus::INSERT_FAILED:
		case QuoteStatus::READY:
		default:
			return SimpleOrderStatus::Terminated;
		}
	}
	SimpleOrderStatus getSimpleOrderStatus(Order* order_)
	{
		if (!order_)
		{
			return SimpleOrderStatus::Ready;
		}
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
	SimpleOrderStatus getSyntheticOrderStatus(Order* askOrder_, Order* bidOrder_)
	{
		OrderStatus bidStatus = bidOrder_ ? bidOrder_->orderStatus : OrderStatus::READY;
		OrderStatus askStatus = askOrder_ ? askOrder_->orderStatus : OrderStatus::READY;

		auto isBothStatus = [=](OrderStatus status_) { return bidStatus == status_ && askStatus == status_; };
		auto isAnyStatus = [=](OrderStatus status_) { return bidStatus == status_ || askStatus == status_; };

		if (isAnyStatus(OrderStatus::PENDING_ADD))
		{
			return SimpleOrderStatus::PendingAdd;
		}
		else if (isAnyStatus(OrderStatus::PENDING_DELETE))
		{
			return SimpleOrderStatus::PendingDelete;
		}
		else if (isAnyStatus(EXCHANGE_ORDER) || isAnyStatus(PARTIAL_FILLED))
		{
			return SimpleOrderStatus::ExchangeOrder;
		}
		else if (isBothStatus(READY))
		{
			return SimpleOrderStatus::Ready;
		}
		else
		{
			return SimpleOrderStatus::Terminated;
		}
	}

	enum class RiskEventLogicChain
	{
		NoRisk,
		DoubleRisk,
		BasisRisk,
		ReferDeltaRisk,
		FAKOrderOnGoingRisk,
	};
	enum class RiskEvent
	{
		MakerMD,
		ReferMD,
		MakerTrade,
		ReferTrade,
		NoEvent,
	};


	class LoopArray {
	public:
		static constexpr int kMaxRecordNum = 200;
		double& operator[](int i) { return _values[i % kMaxRecordNum]; }

		void push(double x) { (*this)[_ibeg++] = x; }
		int ibegin() { return _ibeg; }
		int iend() { return _ibeg + kMaxRecordNum; }
		void reset() {_ibeg = 0;}

		double arithmeticLastMean(int);
	private:
		double _values[kMaxRecordNum] = {};
		int _ibeg = 0;
	};

	
	struct InstrumentParas // 记录探测配置参数
	{
		int _maxPos = 0; // 最大持仓
		int _signalWindow = 5; //Tick
		int _stopProfitTick = 1; // 止盈
		int _stopLossTick = 1; // 止损t
		int _stopLossTime = 5000; //ms
		bool _useReverseTickHedge=false;
		bool _useReverseDetectHedge=false;
		int _edge = 0;
		int _validVolume = 100;
		int _effectiveInterval = 0;
	};
	

    class InstrumentInfo
    {
    public:
		InstrumentInfo(char instrumentId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_, Instrument *pInstrument_);

        std::string toString() const;
        void setString(std::string const& str_);
        //UnderlyingParas setQuickString(std::string const& str_);
		InstrumentParas paras; // 探测配置参数
        void reset();
        char instrumentId[CHAR_SMALL_SIZE] = { 0 }; //合约名
        char dominantId[CHAR_SMALL_SIZE] = { 0 }; // 主力合约名
        Instrument* pDominant = nullptr; // 探测合约pointer
		Instrument *pInstrument = nullptr;// 合约pointer
  

        int level = 0; // 策略应用的层数
        log4cplus::Logger* pLogger = nullptr;

		FutureUtils::TransferedMarketData lastMaker;
		//LoopArray _basis_long_list;
		//LoopArray _basis_short_list;
		LoopArray _mbid_list;
		LoopArray _mask_list;

		PriceType _tickSize;
		VolumeType _maxPos;

		int _hedgeTimes;
		VolumeType _net = 0;			// 净持仓
		double _avg = 0.;				// 净持仓均价

		chrono::system_clock::time_point _positionTime;
		
		double _pnl = 0.;				// 净持仓浮动盈亏。已实现盈亏,锁仓算平仓,计入已实现
		int _lots = 0;
		int _edge = 1;
		int _deltaOnGoing = 0;

    };

	FutureTakerStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);
	FutureTakerStrategy() {}

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override final;
	void setQuickParameters(std::string const& paramStr_) override final;
	void strategyMain() override final;

	void onOrder(Order const& order_) override;
	void onQuote(Quote const& quote_) override;
	void onTrade(Trade const& trade_) override;
	//void onRisk(Risk const& risk_) override;

	bool doCancelAll();

    void onTime();

	//void onRecordBasis(FutureUtils::TransferedMarketData, bool);
	void onTickRefer(FutureUtils::TransferedMarketData);
	void onTickMaker(FutureUtils::TransferedMarketData);

	
	//void riskEventLogicChain(RiskEvent);

	std::vector<InstrumentInfo> _instrumentList;
	std::unordered_map<Instrument*, InstrumentInfo*> _instrumentMap;
	//std::unordered_map<Instrument*, InstrumentInfo> _dominantMap;
	void setInstrumentParas(std::string const& str_);
	std::string getInstrumentParas() const;

private:
	bool initStrategyJobs() override final;
	bool cleanUpStrategyJobs() override final;

	std::unordered_map<int64_t, Quote> _quoteFeedsByInternalQuoteId;

	void processMarketDatas();

	void processOtherPortfolioTrades();

    void processMessage(Trade const& trade_);
    void processMessage(Order const& order_);
    void processMessage(Quote const& quote_);
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}
	void processMessage(PricingFinishedMessage const* pMsg_);

	FutureUtils::PriceVolume getBid5(FutureUtils::TransferedMarketData quote, VolumeType bid_volume, double away_price);
	FutureUtils::PriceVolume getAsk5(FutureUtils::TransferedMarketData quote, VolumeType ask_volume, double away_price);
	FutureUtils::FadeVolume getFadeVolume(VolumeType net, double gamma);
	void onMMTrade(FutureUtils::MMTrade trade);
	void onReferTrade(const FutureUtils::ReferTrade);
	void onReferOrderReverse(const FutureUtils::ReferTrade);
	void makerFilter(FutureUtils::TransferedMarketData);
	void referFilter(FutureUtils::TransferedMarketData);

	bool sendMonoOrder(Instrument* , double , LongShort , int , MatchCondition , string );
	bool easySendOrder(Order& order_);
	void taking(PriceType, PriceType, Instrument*);

	LockFreeSPSCQueue<Feed> _tradeFeedQueueOtherPortfolio{ 4096 };
	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();


	//const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	static const char _delimeter = INNER_LEVEL_1_DELIMINATOR; // ;
	static const char _instrumentDelimeter = INNER_LEVEL_2_DELIMINATOR; // ^
	static const char _innerInstrumentDelimeter = INNER_LEVEL_3_DELIMINATOR; // ~
	string parameters_;

	//Instrument* _pInstrument = nullptr;
	Instrument* _pBaseInstrument = nullptr;
	Quote* _pPreQuote = nullptr;

	//PriceType _tick = 0;
	//PriceType _mu = 0;
	//VolumeType _net = 0;			// 净持仓
	VolumeType _netRefer = 0;
	double _avgRefer = 0.;
	double _referTickSize;


	//double _cumPnl = 0.;			// 累计盈亏
	//double _realPnl = 0.;			// 实现盈亏
	//double _maxLoss = _loss;		// 初始亏损额度
	//double _newPnl = 0.;			// 跟踪最大损失 ，用于回调止盈止损

	bool _isQuoting = false;
	int _pauseCount = -1;

	//参数列表
	//VolumeType _maxPos = 0;
	//int _signalWindow = 5;
	//int _stopProfitTick = 1;
	//int _stopLossTick = 2;
	//int _stopLossTime = 5000;
	

	PriceType _loss = 0.0;
	PriceType _fair = 0.;
	PriceType _fair_refer = 0.;
	PriceType _basis = NAN;
	PriceType _basis_short = NAN;
	PriceType _basis_long = NAN;
	VolumeType _volumeTradingOnMaker = 0;
	VolumeType _volumeTradingOnRefer = 0;

	int _hedgeTimes = 0;

	FutureUtils::TransferedMarketData lastRefer;
	FutureUtils::TransferedMarketData maker, refer;
	std::unordered_map<Instrument*, FutureUtils::TransferedMarketData> makers;

	//std::vector<PriceType> _basis_long_list;
	//std::vector<PriceType> _basis_short_list;
	//std::vector<PriceType> _mbid_list;
	//std::vector<PriceType> _mask_list;

	chrono::system_clock::time_point makerMDTime;  //真实行情来的时间
	chrono::system_clock::time_point referMDTime;  //真实行情来的时间
	chrono::system_clock::time_point cardMDTime;  //网卡行情来的时间
	chrono::system_clock::time_point cancelByTime;
	chrono::system_clock::time_point estimatedCardTime;  //按照250ms一个切片预估的网卡时间，初始值为系统当前时间（兼容无行情case）
	//chrono::system_clock::time_point _positionTime; //放入map中每个合约单独计算开仓时间
	
	int _rCount = 0;
	bool _fair_refer_on_trade_flag = false;
	bool _refer_trade_after_firstPack = false;
	bool _tradedInTick = false;
	bool _isReferChanging = false;
	bool _isOrderbookModified = false;

	RiskEventLogicChain _riskTradingStatus = RiskEventLogicChain::NoRisk;
	VolatilityService::Reader _volatilityReader = VolatilityService::getInstance().getReader();
	
};

