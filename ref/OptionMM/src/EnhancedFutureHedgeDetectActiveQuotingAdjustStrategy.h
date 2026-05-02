#pragma once

#include <map>
#include <unordered_map>
#include <atomic>
#include <utility>
#include "../IQuoteRequestListener.h"
#include "../IQuoteListener.h"
#include "../Strategy.h"
#include "../MarketDataService.h"

class EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy : public Strategy
{
public:
	EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired_);
	EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy() {}

    std::string getParameters() const override;
	//用于参数设置
    void setParameters(std::string const& paramStr_) override;
	//用于数据库参数设置
    void setFullParameters(std::string const& paramStr_);
	//用于参数快速设置
    void setQuickParameters(std::string const& paramStr_) override;
    void strategyMain() override;

protected:
    struct instrumentIndex2Time
    {
        int instrumentIndex = UNINITIALIZED_INT;
        std::chrono::steady_clock::time_point timepoint;
    };

    bool initStrategyJobs() override;
    bool cleanUpStrategyJobs() override;
	void processRisks() override;
    void processOrders() override;
    void processOrder(Order const& order_);

private:
	enum class TradingStatus
	{
		Ready,
		PendingHedge,
		Hedged,
	};
	enum class DetectingStatus
	{
		Ready,
		PendingDetect,
		Detecting,
		Detected,
		PendingDelete,
	};
	enum class ActiveVegaStatus
	{
		Ready,
		PendingAvoid,
		Avoided,
		PendingActive,
		Actived,
	};

	class BaseInstrumentGroup;
    struct PositionSpread
    {
        Instrument *pInstrument = nullptr;
        int position = 0;
        int tradePosition = 0;
        //int spread = 2;
        int baseSpread = 2;
        int volatilitySpread = 2;
        double multiplier = 1.;
        double spreadBias = 0.5;
        double deltaBias = 0.5;
        double vegaBias = 0.5;

		BaseInstrumentGroup *pBaseGroup = nullptr;

        std::string toString()
        {
            std::stringstream ss;
            ss << "[instrumentId=" << pInstrument->instrumentId
                << "|spreadBias=" << spreadBias 
                << "|position=" << position
                //<< "|spread=" << spread
                << "|baseSpread=" << baseSpread
                << "|volatilitySpread=" << volatilitySpread
                << "|multiplier=" << multiplier
                << "]";
            return ss.str();
        }
    };
	void setOptionSpread(PositionSpread &positionSpread_, bool resetFlag_ = false);

	struct PutCallPairs
	{
		int strike;
		std::string callInstrumentId = "";
		std::string putInstrumentId = "";
	};
	typedef std::vector<PutCallPairs> PutCallPairsVector;
	static bool compareAscPutCallPairs(const PutCallPairs &value1, const PutCallPairs &value2) { return value1.strike < value2.strike; }

	enum class GammaHedgingStatus
	{
		NotHedging,
		HedgingGamma,
		HedgingTrade,
	};

    class BaseInstrumentGroup : public MessageSubscriber<MarketData>
    {
	public:
        Instrument *pBaseInstrument = nullptr;
        double cashDelta = 0;
        double tradeCashDelta = 0;
        double vega = 0;
        std::unordered_map<std::string, PositionSpread> positions;
		std::set<ExpirySetting*> expiries;
        std::string toString()
        {
            std::stringstream ss;
            ss << "BaseGroup[baseInstrumentId=" << pBaseInstrument->instrumentId << "|cashDelta=" << cashDelta << "|vega=" << vega <<"]";
            return ss.str();
        }

		PutCallPairsVector strikeVector;
		std::vector<Instrument*> activeInstruments;
		std::vector<Order*> activeOrders;
		ActiveVegaStatus activeVegaStatus = ActiveVegaStatus::Ready;
		int activeLots = 0;
		
		TradingStatus hedgeStatus = TradingStatus::Ready;
		Order *pHedgeOrder = nullptr;
		Instrument *pHedgeInstrument = nullptr;
		bool riskUpdated = false;
		bool hedgeMarketDataUpdated = false;
		bool worryMode = false;

		DetectingStatus askDetectStatus = DetectingStatus::Ready;
		DetectingStatus bidDetectStatus = DetectingStatus::Ready;
		Order *pAskDetectOrder = nullptr;
		Order *pBidDetectOrder = nullptr;
		std::optional<int> askDetectedPrice = nullopt;
		std::optional<int> bidDetectedPrice = nullopt;
		bool askDetectOrderAvoidFlag = false;
		bool bidDetectOrderAvoidFlag = false;
		bool bidDetectMarketDataUpdated = false;
		bool askDetectMarketDataUpdated = false;

		std::chrono::steady_clock::time_point askDetectStart;
		std::chrono::steady_clock::time_point bidDetectStart;

		double lastCashDelta = 0;
		double lastVega = 0;
		int panicTimes = 0;
		bool thisWindowPanic = false;
		std::chrono::steady_clock::time_point panicWindowStartTime;

		MarketData hedgeMarketData;
		LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };
		void onMessage(MarketData const& marketData_) override;
		void processMarketDatas();
		log4cplus::Logger *strategyLogger = nullptr;
		
		//目前vega中间值
		double midTargetVega = 0.0;
		//主动持有vega状态
		bool activeGetVegaFlag = false;
		//上次执行active操作时间
		std::chrono::steady_clock::time_point lastActiveTime;
		//bool _ATMVolInitFlag = false;
		//double _ATMStartVol = 0.0;

		double initDeltaToHedge = 0;// 目前仅用来标记初始对冲方向
		GammaHedgingStatus _gammaHedgeStatus = GammaHedgingStatus::NotHedging;
    };

	enum class PanicSignal
	{
		NO_PANIC,
		DELTA_CHANGE,
		DELTA_TOTAL,
		VEGA_CHANGE,
		VEGA_TOTAL,
	};

	PanicSignal isPanicMode(BaseInstrumentGroup &groupInfo_);
    void setOptionOffset(BaseInstrumentGroup &groupInfo_);
	void doSetSpread(BaseInstrumentGroup &groupInfo_, bool resetFlag_ = false);
    bool deltaHedgeNeeded(BaseInstrumentGroup &baseGroupInfo);
    void doHedge(BaseInstrumentGroup &groupInfo_);
	void doDetect(BaseInstrumentGroup &groupInfo_);
	void doActiveGetVega(BaseInstrumentGroup &groupInfo_);
	std::optional<size_t> getATMStrikeIndex(BaseInstrumentGroup &groupInfo_);
    std::unordered_map<Instrument*, BaseInstrumentGroup> _baseInstrumentGroups;

    const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	std::atomic<int> _maxSpreadThreshold = 200;
	std::atomic<double> _vegaFadeLowerBound = 10000;
	std::atomic<double> _vegaFadeUpperBound = 20000;
	std::atomic<double> _maxVolOffset = 0.005;
	std::atomic<double> _targetDelta = 0;
	std::atomic<double> _targetVega = 0;
	
	//以下区间务必大于lots手对冲期货风险，否则会来回平风险
	std::atomic<double> _deltaHedgeMinThreshold = -10000000.;//低于此delta风险用期货对冲,gamma
	std::atomic<double> _deltaHedgeMaxThreshold = 10000000.;//高于此delta风险用期货对冲,gamma
	std::atomic<int> _maxCrossPriceNumOfTicks = 3;//最大打对手价价差档位，中性情形下高于此档位的市场价差不直接打对手价

	//HedingTrading 状态开关
	bool _hedgingTradeFlag = false;
	std::atomic<double> _deltaHedgeTradeThreshold = 100000;//超出此delta风险用期货对冲,trade,非负

	bool _futureDetectFlag = false;
	std::atomic<int> _detectNumOfTicks = 5;//探测单相对市场一档tick数
	std::pair<std::optional<int>, std::optional<int>> getDetectPrices(BaseInstrumentGroup &groupInfo_);
	bool bidDetectRequoteNeeded(BaseInstrumentGroup &groupInfo_);
	bool askDetectRequoteNeeded(BaseInstrumentGroup &groupInfo_);
	
	bool _futureHedgeFlag = false;//控制期货对冲功能的开关
	std::atomic<bool> _targetHedgeFlag = false;//期货对冲到风险区间边缘还是中点
	//int _innerMaxTrendNumOfTicks = 30;//最大follow的微观趋势值，超过此值有不可预计风险
	bool _baseFadeFlag = false;//base spread fade开关
	bool _volFadeFlag = false;//vol spread fade开关

	//近邻持仓加权权重
	std::atomic<double> _selfWeight = 2.0;
	std::atomic<double> _parityWeight = 1.5;
	std::atomic<double> _otherWeight = 1.0;

	//panic mode判定时间窗口
	std::atomic<int> _panicWindow{ 100 };
	std::atomic<double> _panicModeMultiplier = 2.0;
	std::atomic<int> _maxPanicTimes = 5;
	std::atomic<double> _panicChangeDelta = 5000000;
	std::atomic<double> _panicTotalDelta = 20000000;
	std::atomic<double> _panicChangeVega = 10000;
	std::atomic<double> _panicTotalVega = 20000;

	//探测单重报周期
	unsigned int _timeToAutoRequote = 5000;//ms

	//主动持有vega操作周期
	std::atomic<unsigned int> _timeToGetVega = 3000;//s
	int _timeToGetVegaLeft = 0;//s, 为了计入数据库需要作为参数，但由程序设置
	//主动持有vega开关
	std::atomic<bool> _activeGetVegaSwitch = false;
	bool readyToStopFlag = false;
	//起始targetvega, 不是参数, 在开始主动操作时初始化
	double _startTargetVega = 0.0;
	//目标targetvega
	std::atomic<double> _endTargetVega = 0.0;
	//获取vega结束时间, 不是参数, 在设定主动操作后策略启动时初始化, 所以主动操作必须重启策略
	std::chrono::steady_clock::time_point _activeGetVegaFinishTime;
	//主动获取vega保护带
	std::atomic<double> _activeVegaProtectBand = 0.0;
	//大保护带, 基于ATM
	std::atomic<double> _activeVegaTotalProtectBandMaxThreshold = 0.0;
	std::atomic<double> _activeVegaTotalProtectBandMinThreshold = 0.0;
	//主动获取vega对象在ATM附近对数
	std::atomic<int> _activeVegaInstrumentPairNum = 3;
	//主动获取vega操作频率控制, 间隔超过此数才再次主动操作
	int _timeBetweenActives = 1000;//ms
	//隐蔽建仓开关, 开启时只打盘口最小手数减一
	std::atomic<bool> _concealmentActiveFlag = false;
    //自动调整target position开关，开启时每隔一定周期自动将target position设置为当前净持仓量
    std::atomic<bool> _autoAdjustTargetPositionFlag = false;
    //自动调整target position 周期，单位秒
    std::atomic<int> _autoAdjustTargetPositionCycle = 30;
    bool _adjustFlag = false;
    std::chrono::steady_clock::time_point _lastAdjustTargetPositionTime;

	//重新publish状态周期
	unsigned int _timeToRePublish = 1000;//ms
	std::chrono::steady_clock::time_point _lastRePublishTime;
	bool _rePublishInitFlag = false;

    std::atomic<int> _faderBaseVolume = 0;
    std::atomic<int> _parityForwardBaseVolume = 0;
	std::atomic<bool> _forwardVolumeFlag = false;// vol forward 开关
};
