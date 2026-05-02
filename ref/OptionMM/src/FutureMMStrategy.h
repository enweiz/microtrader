#pragma once

#include <optional>
#include <memory>
#include <array>
#include <vector>
#include <chrono>
#include <math.h>
#include <Eigen/Core>

#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"
#include "../IQuoteListener.h"

#define FUTURE_MM_NAN (sqrt(-1))

namespace FutureMM
{
	struct PriceVolume
	{
		double price = 0.;
		VolumeType volume = 0;
	};
	struct FadeVolume
	{
		VolumeType bidFade = 0.;
		VolumeType askFade = 0.;
	};
	struct MMTrade
	{
		double price = 0.;
		VolumeType volume = 0;
		LongShort longShort = LongShort::LONG_SHORT_UNINITIALIZED;
        TriggerEvent triggerEvent = TriggerEvent::None;
		int strategyLocalId = 0;
	};
	struct TransferedMarketData
	{
		std::array<PriceType, 5> bid_price{ REPEAT(5, NAN) };
		std::array<PriceType, 5> ask_price{ REPEAT(5, NAN) };
		std::array<VolumeType, 5> bid_volume { REPEAT(5, 0) };
		std::array<VolumeType, 5> ask_volume { REPEAT(5, 0) };

		VolumeType volume; // 市场成交量
		PriceType last_price;
		CashType turnover;

        uint64_t datetime;

        void clear()
        {
            for (int i = 0; i < 5; i++)
            {
                bid_price[i] = NAN;
                ask_price[i] = NAN;
                bid_volume[i] = 0;
                ask_volume[i] = 0;
            }
            volume = 0;
            last_price = 0;
            turnover = 0;
        }
	};
	struct LastPoint
	{
		VolumeType net = 0;
		TransferedMarketData tick;
		chrono::steady_clock::time_point timepoint;
	};

	class SVMPredictor
	{
	public:
		bool initialize(string paraFilename_);
		int getNFeatures() { return _nFeatures; }
		int predict(Eigen::Matrix<double, Eigen::Dynamic, 1> features_);

	private:
		enum class SVMKernelType : unsigned char
		{
			L,
			P,
			R,
			S,
			UNKNOWN,
		};

		int _nFeatures;
		int _nClasses;
		int _nVectors;
		int _nRows;
		int _nCoefficients;
		int _nIntercepts;
		SVMKernelType _kernelType = SVMKernelType::UNKNOWN;
		double _kernelGamma;
		double _kernelCoef;
		int _kernelDegree;

		Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic> _vectors;
		Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic> _coefficients;
		Eigen::Matrix<double, 1, Eigen::Dynamic> _intercepts;
		Eigen::Matrix<double, Eigen::Dynamic, 1> _featureMeans;
		Eigen::Matrix<double, Eigen::Dynamic, 1> _featureVars;
		Eigen::Matrix<double, Eigen::Dynamic, 1> _featureStds;
		Eigen::Matrix<int, Eigen::Dynamic, 1> _weights;
		Eigen::Matrix<int, Eigen::Dynamic, 1> _starts;
		Eigen::Matrix<int, Eigen::Dynamic, 1> _ends;
	};

	class MACDCalculator
	{
	public:
		bool initialize(int fastPeriod_, int slowPeriod_);

		void clear();
		double update(double newData_);

	private:
		int _fastPeriod;
		int _slowPeriod;

		double _fastA = 1.;
		double _slowA = 1.;

		double _fastEMA = 0.;
		double _slowEMA = 0.;

		double _DIF = 0.;
	};
}

class FutureMMStrategy : public Strategy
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

	enum class MakerEventLogicChain
	{
		Ready,
		CheckHedge,
		CancelQuoteForHedging,
		Hedging,
		Quoting,
		FAK,
		Finish,
	};
	enum class ReferEventLogicChain
	{
		Ready,
		SVMProcess,
		Filter,
		Finish,
	};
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
    };

	FutureMMStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);

	FutureMMStrategy() {}

	void doStrategyJobs() override;

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override final;
	void setQuickParameters(std::string const& paramStr_) override final;
	void strategyMain() override final;

	void onOrder(Order const& order_) override;
	void onQuote(Quote const& quote_) override;
	void onTrade(Trade const& trade_) override;

	bool sendQuote(Quote& quote_);
	bool deleteQuote(Quote& quote_);

    void onTime();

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

	FutureMM::PriceVolume getBid5(FutureMM::TransferedMarketData quote, VolumeType bid_volume, double away_price);
	FutureMM::PriceVolume getAsk5(FutureMM::TransferedMarketData quote, VolumeType ask_volume, double away_price);
	FutureMM::FadeVolume getFadeVolume(VolumeType net, double gamma);
	double getFairPrice(double lastP, double askP, double bidP, double edgeP);

	inline void transferMarketData(const MarketData* marketData_, FutureMM::TransferedMarketData&);
	void modifyMarketDataByTrade(FutureMM::TransferedMarketData& oldMarketData, const FutureMM::MMTrade& trade_);
	void onMMTrade(FutureMM::MMTrade trade);
	void onReferTrade(const Trade& trade);
	
	bool checkNearMarketClose();
	void updateAutoCloseMode();
	void makerFilter();
	void refreshPrice();
	void onTheoPricing();
	OpenClose getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_);
	bool checkHedge();
	bool doSendHedge();
	bool doCancelAll();
	bool doCancelAllQuote();
	bool doCancelAllOrder();
	bool doSend();
	bool doSendQuote();
	bool doSendOrder();
	void doReset();
	bool doCounterReset();
	SimpleOrderStatus getSimpleMMOrderStatus();
	bool checkNeedDelete();
	bool checkCanSend();
	bool checkForBetter(PriceType, PriceType);
	bool makerEventLogicChain();

	void SVMProcess();
	void referFilter();
	bool referEventLogicChain();

	int getObligationTicks();
	void updateObligation();
	void updateObligationWithTradeStatus();

    void processQuoting();

    void riskEventLogicChain(RiskEvent eventType);

	const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	Instrument* _pInstrument = nullptr;
	Instrument* _pBaseInstrument = nullptr;
	Quote* _pPreQuote = nullptr;
	Quote* _pQuote = nullptr;
	Order* _pHedgeOrder = nullptr;
	Order* _pBidOrder = nullptr;
	Order* _pAskOrder = nullptr;
	FutureMM::TransferedMarketData maker, refer;

	// 策略内部变量
	// super parameters
	std::atomic<double> _loss = 3000;			// max loss per cycle
	std::atomic<double> _edge = 5;					// 最大有效价宽 tick数（ask-bid）
	std::atomic<VolumeType> _maxPos = 5;			// 最大单边 or 跨期持仓量
	std::atomic<VolumeType> _validVolume = 5;
	std::atomic<VolumeType> _safeVolume = 15;
	std::atomic<double> _gamma = 5.;
	std::atomic<double> _eta = 0.8;
	std::atomic<bool> _isBetter = false;
	std::atomic<VolumeType> _maxV = 5; // 单笔最大下单数量 （因为交易所规定超过maxV，手续费不返还）
	std::atomic<int> _minEdge = 5; // 报价最小价宽  （有些合约只考核时间义务，报窄了没有意义, 输入数值大于1，起作用, 取值要小于最大有效价宽）
	std::atomic<bool> _useReverseOrder = false;
	std::atomic<int> _reverseExceedTicks = 0;
	std::atomic<int> _reverseLastPeriods = 0;
	//std::atomic<bool> _isLevel1Mode = false;
	std::atomic<bool> _useTakerMode = false;

	// Basis
	std::atomic<VolumeType> _hold = 2;			// 最小持仓量 （单边， 成交量义务）

	//var
	class Buffer
	{
	private:
		static const int size = 35000;
		std::array<double, size> buffer;
		std::atomic<int> count = 0;
	public:
		int getCount()
		{
			return count;
		}
		void reset()
		{
			buffer.fill(0);
			count = 0;
		}
		void insert(const double newValue)
		{
			if (count < size)
			{
				buffer[count++] = newValue;
			}
		}
		double getLastMin(int num_)
		{
			int i = count;
			if (i >= num_ && num_ > 0)
			{
				int lowerBound = i - num_;
				double ret = buffer[--i];
				while (--i >= lowerBound)
				{
					double item = buffer[i];
					ret = item < ret ? item : ret;
				}
				return ret;
			}
			else
			{
				return FUTURE_MM_NAN;
			}
		}
		double getLastMax(int num_)
		{
			int i = count;
			if (i >= num_ && num_ > 0)
			{
				int lowerBound = i - num_;
				double ret = buffer[--i];
				while (--i >= lowerBound)
				{
					double item = buffer[i];
					ret = item > ret ? item : ret;
				}
				return ret;
			}
			else
			{
				return FUTURE_MM_NAN;
			}
		}
		double getLast()
		{
			int i = count;
			if (i > 0)
			{
				return buffer[i - 1];
			}
			else
			{
				return FUTURE_MM_NAN;
			}
		}
		double getLastStd(int num_)
		{
			int totalNum = count;
			if (totalNum >= num_ && num_ > 1)
			{
				int lowerBound = totalNum - num_;
				double sum = 0.;
				int i = totalNum;
				while (--i >= lowerBound)
				{
					sum += buffer[i];
				}
				double mean = sum / num_;
				i = totalNum;
				double residual = 0.;
				while (--i >= lowerBound)
				{
					double error = buffer[i] - mean;
					residual += error * error;
				}
				return sqrt(residual / (num_ - 1));
			}
			else
			{
				return FUTURE_MM_NAN;
			}
		}
	};
	Buffer _mFair, _mBid, _mAsk;
	int _rCount = 0;
	int _pauseCount = 0;
	bool _isQuoting = true;
	double _adjust = 1.;			// 价差自动调整系数
	double _stdRange = 1.;			// 价格波动范围

	// position & PNL
	VolumeType _net = 0;			// 净持仓
	double _avg = 0.;				// 净持仓均价
	double _pnl = 0.;				// 净持仓浮动盈亏。已实现盈亏,锁仓算平仓,计入已实现
	double _stop = 0.;
	double _cumPnl = 0.;			// 累计盈亏
	double _realPnl = 0.;			// 实现盈亏
	double _maxLoss = _loss;		// 初始亏损额度
	double _newPnl = 0.;			// 跟踪最大损失 ，用于回调止盈止损
	double _fair = 0;
	PriceType _bidP = 0;
	PriceType _askP = 0;
	double _spread = 0;
	int _lots = 0;
	int _stdEdge = 0;

	// Delay
	int _mdDelayLimit = 30;			// ms
	int _tdDelayLimit = 30;			// ms
	int _mdDelay = 0;
	int _tdDelay = 0;
	bool _isBestDeal = true;		// 最新一笔是否最优订单成交, False 则是 成交价格不在最优买卖价格中间（包含）

	MakerEventLogicChain _makerTradingStatus = MakerEventLogicChain::Ready;
	ReferEventLogicChain _referTradingStatus = ReferEventLogicChain::Ready;
	bool _isMakerChanging = false;
	bool _isReferChanging = false;

	bool _reverseOrderModeFlag = false;
	bool _isReverseOrderSent = false;
	PriceType _revBidP, _revAskP;
	VolumeType _revBidV, _revAskV;
	LongShort _reverseSide;
	int _reverseLastPeriodsCount = 0;

	PriceType _tick = 0;
	PriceType _mu = 0;
	FutureMM::LastPoint lastMaker, lastRefer;

	// P统计
	static const int _maxStatTicks = 6;
	std::array<int, _maxStatTicks> _obligationArray;
	int _obligationTicks = 0;
	chrono::steady_clock::time_point _obligationStartTime;
	
	std::atomic<bool> _useObligationStat = true;
	std::atomic<int> _maxObligationTicks = 5;

	// 持仓初始化
	bool _isAvgInitialized = true;
	bool initializeAvg();

	// 暂停参数
	std::atomic<int> _referLiquidityPauseTick = 6;
	std::atomic<int> _referLiquidityPausePeriod = 3;

	// 止损系数
	std::atomic<double> _stopFactor = 3.;

	// 自动平仓
	std::atomic<bool> _useAutoCloseFlag = false;
	bool _isAutoCloseMode = false;
	std::atomic<int> _autoCloseSpreadTicks = 2;

	// 手动成交处理
	std::atomic<bool> _handleManualTrade = true;

	// 反手单targetposition控制
	std::atomic<bool> _useReverseOrderTargetPosition = false;
	std::atomic<int> _reverseOrderTargetPosition = 0;

	// SVM
	bool _useSVMSignal = false;
	std::string _askSVMConfigFilename = "";
	std::string _bidSVMConfigFilename = "";
	int _fastMACDPeriod = 2;
	int _slowMACDPeriod = 30;
	int _SVMJoinVolume = 300;

	int _SVMSignal = 0;
	bool _isSVMSignalChanging = false;
	FutureMM::SVMPredictor _askPredictor, _bidPredictor;
	Eigen::Matrix<double, Eigen::Dynamic, 1> _askFeatures, _bidFeatures;
	FutureMM::MACDCalculator _bidMACD, _askMACD;
	PriceType getJoinAsk(FutureMM::TransferedMarketData md_, int joinVolume_);
	PriceType getJoinBid(FutureMM::TransferedMarketData md_, int joinVolume_);

	// 切片间连续处理
	bool _tradedInTick = false;
	bool _newEventFlag = false;

	//invisible
	bool _useInvisibleOrder = false;
	bool _useInvisibleOrder2 = false;   //预留开关
	int _timeOutWithOutMD = 270; //超时补网卡的行情
	int _waitTimeWithMD = 40; 
	int _autoCancelTime = 245;
	bool _predict_refer_trend = false; // 预测开关
	int _autoCancelTime2; //预留项
    int _refer_trend_volume = 0;
    
	uint64_t makerMDTime{0};  //真实行情来的时间
    uint64_t referMDTime{0};  //真实行情来的时间
    uint64_t cardMDTime{0};  //网卡行情来的时间
    uint64_t cancelByTime{0};

    //chrono::system_clock::time_point estimatedCardTime;  //按照250ms一个切片预估的网卡时间，初始值为系统当前时间（兼容无行情case）
    uint64_t estimatedCardTime;  //按照250ms一个切片预估的网卡时间，初始值为系统当前时间（兼容无行情case）
	bool cancelByTimeFlag = false;
	bool cancelByTimeChangeFlag = false;

	// trade modify orderbook
	bool _isOrderbookModified = false;

	//ReferPricing
	//refer&basis
	double _basis = FUTURE_MM_NAN;
	bool _onTheoPrice = false;

	bool _useReferPricing = true;
	double _alpha = 0.01; //basis平滑alpha
	int _deltaLimit = 999; //delta risk control
	double _faderTick = 0.5; //posAdjust fader
	double _fair_refer{NAN};
	double _ewma = NAN; //平滑后的基差
	double _theto = 0.0; //理论价格
	bool validTick(FutureMM::TransferedMarketData);
	int _ewmaCount = 0;

    bool _use_refer_trade_info = false;
    bool _fair_refer_on_trade_flag = false;
    bool _fair_refer_trade_4quoting = false;

	int _fair_refer_calculator = 0;
	bool _refer_trade_after_firstPack = false;
	int _edgeType = 0;

	string _comments = "MM";
	int _predict_direction{-1};

	bool easySendOrder(Order& order_);
	bool sendMonoOrder(Instrument* , double , LongShort , int , MatchCondition , string );

	double _pos_adjust_bid = 0.0;
	double _pos_adjust_ask = 0.0;

	PriceType _basis_short = 0.0;
	PriceType _basis_long = 0.0;

	int getCumulativeAskVolume(FutureMM::TransferedMarketData, PriceType);
	int getCumulativeBidVolume(FutureMM::TransferedMarketData, PriceType);

	// LockFreeSPSCQueue<Trade> _tradeFeedQueueOtherPortfolio{ 4096 };
	LockFreeSPSCQueue<Feed> _tradeFeedQueueOtherPortfolio{ 4096 };
	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();

	void onEWMA(FutureMM::TransferedMarketData, bool);
	void onFairRefer();
	void onFairMaker();

    int _request_byEvent_count = 0;
    int _volumeTradingOnMaker = 0;
    int _volumeTradingOnRefer = 0;
    int _netRefer = 0;  // 本portfolio主力净持仓
	double _avgRefer = 0.;				// 本portfolio主力净持仓均价
    RiskEventLogicChain _riskTradingStatus = RiskEventLogicChain::NoRisk;

	bool _useAutoHedge = false;   //1.5倍自动对冲开关

	void checkConditionalReverse(FutureMM::MMTrade trade_);
	
	void getBidQueueRank(FutureMM::TransferedMarketData oldMarketData, FutureMM::TransferedMarketData newMarketData, Quote* quote_, Order* , int& , int&);
	void getAskQueueRank(FutureMM::TransferedMarketData oldMarketData, FutureMM::TransferedMarketData newMarketData, Quote* quote_, Order* , int& , int&);
	
	// 增加默认值设置
	int _pQuoteBidQueueItem{-1};
	int _pQuoteAskQueueItem{-1};
	int _pQuoteBidQueueCum{-1};
	int _pQuoteAskQueueCum{-1};

	int _lastDeletingStrategyLocalId{-1};
	int _lastDeletingStrategyLocalBidId{-1};
	int _lastDeletingStrategyLocalAskId{-1};
	// 增加默认值设置 end
    std::vector<Order> _reverseOrderList;
    
	bool _useConditionalReverse = false;   //预留开关
	bool _postOnly = false;   //no taker
	bool _aggressiveFader = false; //超过1倍maxPos fader

    bool _isTradingStatus = true;
    int64_t _lastUpdateObligationWithTradeStatusTime = 0;

	void sendAlarmMessage(std::string const&);
	void sanityCheck(); //参数合理性检验

	int _deltaProtect = 0;//delta 报价补偿

	// 增加 maker & refer 涨跌停信息
	bool _isLimitInitialized = false;
	bool initializeLimit() {
		_makerUpperLimit = _pInstrument->upperLimit;
		_makerLowerLimit = _pInstrument->lowerLimit;

		if (NULL != _pBaseInstrument)
        {
            _referUpperLimit = _pBaseInstrument->upperLimit;
            _referLowerLimit = _pBaseInstrument->lowerLimit;
        }
		return (!isnan(_makerUpperLimit)
                && !isnan(_makerLowerLimit)
                && !isnan(_referUpperLimit)
                && !isnan(_referLowerLimit)
                && _makerUpperLimit > 0 && _makerLowerLimit > 0
			    && _referUpperLimit > 0 && _referLowerLimit > 0);
	}

	PriceType _makerUpperLimit = NAN;
	PriceType _makerLowerLimit = NAN;
	PriceType _referUpperLimit = NAN;
	PriceType _referLowerLimit = NAN;
};


inline void FutureMMStrategy::transferMarketData(const MarketData* marketData_, FutureMM::TransferedMarketData& ret)
{
	ret.volume = marketData_->tradedVolume;

	ret.last_price = marketData_->lastPrice;
	ret.turnover = marketData_->turnover;
	ret.datetime = marketData_->timeStamp; //从dev行情中直接读取timeStamp
	for (int i=0;i<5;i++)
	{
		if (auto& bid = marketData_->bids[i]; bid && bid->volume > 0)
		{
			ret.bid_price[i] = bid->price;
			ret.bid_volume[i] = bid->volume;
		}
		else
		{
			ret.bid_price[i] = _pInstrument->lowerLimit;
			ret.bid_volume[i] = 0;
		}
	}

	for (int i = 0; i < 5; i++)
	{
		if (auto& ask = marketData_->asks[i]; ask && ask->volume > 0)
		{
			ret.ask_price[i] = ask->price;
			ret.ask_volume[i] = ask->volume;
		}
		else
		{
			ret.ask_price[i] = _pInstrument->upperLimit;
			ret.ask_volume[i] = 0;
		}
	}
}

