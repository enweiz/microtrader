#pragma once

#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"

class DominantDetectorStrategy : public Strategy//, public MessageSubscriber<MarketData>
{
private:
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
		Stop = 0,
		Start = 1,
		Pause = 2,
	};
    enum class Typ : char
    {
        ALL = 0, // all表示报满1-5档
        GRID = 1, // grid表示1档价格+-leve挂单
        GRID2 = 2, // grid2表示1档价格和1档价格+-leve挂单
        MAXNUM = 3,
    };
    enum class SecondConfirmationFlag: char
    {
        REVERSE = -1, // 反手
        NONE = 0,   // 不二次确认
        FORWARD = 1, // 正手
    };

	struct UnderlyingParas // 记录探测配置参数
	{
		RunningStatus runningStatus = RunningStatus::Stop;
        int spread = 10; // 允许挂单价差（单位：tick）, default 10 
        int level = 1; // 挂单距离, GRID,GRID2方式时生效,level=2时，若bid1, bid1-1, bid1-2, bid1-3全没单, 则挂bid1-2
        Typ typ = Typ::GRID; // 挂单方式
        bool endHedgeFlag = false; // 休市前是否撤单
        SecondConfirmationFlag secondConfirmationFlag = SecondConfirmationFlag::NONE; // 成交二次确认, 1正手, -1反手, 0
        bool smartSecondConfirmationFlag = false; // 智能2次确认, 根据不利成交来判断正反手
        int maxPosition = 1; // 持仓限制
        int joinVolume = 1; // 档位探测挂单阈值，当volume大于等于该值时才能探测

		bool validFlag = false; // 参数是否有效

		bool operator!=(const UnderlyingParas& other_)
		{
			return runningStatus != other_.runningStatus
				|| spread != other_.spread
				|| level != other_.level
				|| typ != other_.typ
                || endHedgeFlag != other_.endHedgeFlag
                || secondConfirmationFlag != other_.secondConfirmationFlag
                || smartSecondConfirmationFlag != other_.smartSecondConfirmationFlag
                || maxPosition != other_.maxPosition
                || joinVolume != other_.joinVolume;
		}

		std::string toString()
		{
			stringstream ss;
			ss << "runningStatus=" << static_cast<int>(runningStatus)
				<< ", spread=" << spread
				<< ", level=" << level
				<< ", typ=" << static_cast<int>(typ)
                << ", endHedgeFlag=" << endHedgeFlag
                << ", secondConfirmationFlag=" << static_cast<int>(secondConfirmationFlag)
                << ", smartSecondConfirmationFlag=" << smartSecondConfirmationFlag
                << ", maxPosition=" << maxPosition 
                << ", joinVolume=" << joinVolume;
			return ss.str();
		}
	};

	class UnderlyingInfo
	{
	public:
		UnderlyingInfo(char underlyingId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_);

		void doubleToString(const double& dbNum, std::string& finalStr);
		std::string toString();
		void setString(std::string const& str_);
		UnderlyingParas setQuickString(std::string const& str_);

		void reset();
        bool canSendAskOrder();
        bool canSendBidOrder();

        bool checkNearMarketClose(ExchangeId exchangeId);
        void refreshDetectPrice(const Trade& trade_);
        void refreshDetectPrice();
    public:
        // 判断行情是否有变化
        bool checkMdChange(const MarketData& marketData)
        {
            for (int i = 0; i < MaxMarketDataLevel; i++)
            {
				if (!_pLastMarketData) return true;
                auto& bid = _pLastMarketData->bids[i];
                auto& otherBid = marketData.bids[i];
                if ((bid && !otherBid) || (!bid && otherBid))
                {
                    return true;
                }
                if (bid && otherBid && (bid->price != otherBid->price))
                {
                    return true;
                }

                auto& ask = _pLastMarketData->asks[i];
                auto& otherAsk = marketData.asks[i];
                if ((ask && !otherAsk) || (!ask && otherAsk))
                {
                    return true;
                }
                if (ask && otherAsk && (ask->price != otherAsk->price))
                {
                    return true;
                }
            }
            return false;
        }

    public:
		char underlyingId[CHAR_SMALL_SIZE] = { 0 }; // 品种名
		char dominantId[CHAR_SMALL_SIZE] = { 0 }; // 探测合约名
		Instrument* pDominant = nullptr; // 探测合约pointer
		MarketData const* _pLastMarketData{nullptr};

		UnderlyingParas paras; // 探测配置参数

		double totalDelta = 0; // 同一品种总持仓
        int maxDelCnt = 100; // 允许最大撤单次数, default 100
        double midPrice = 0; // 成交均价
        int bidVolume = 0; // bid持仓量
        int askVolume = 0; // ask持仓量
        double bidAvgPrice = 0; // bid持仓均价
        double askAvgPrice = 0; // ask持仓均价
        double pnl = 0; // 持仓成本与theoreticalPrice的差 
        int longOrderCnt = 0; // 策略long order在途单数
        int shortOrderCnt = 0; // 策略short order在途单数
        int sendLongOrderCnt = 0; // 总计发送long order单数
        int sendShortOrderCnt = 0; // 总计发送short order单数
        int deleteLongOrderCnt = 0; // 总计撤销long order单数
        int deleteShortOrderCnt = 0; // 总计撤销short order单数
		PriceType priceTick = 1;

		int level = 0; // 策略应用的层数
		log4cplus::Logger* pLogger = nullptr;

        std::unordered_map<int64_t, Order*> selfAliveOrderMap; // 本策略发送的存活order map， key：internalOrderId， value：order pointer

        std::unordered_map<int64_t, Order>  otherOrderMap; // 非本策略存活order map， key：internalOrderId， value：order pointer

	};

public:
	DominantDetectorStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
		bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);

	std::string getParameters() const override final;
	void setParameters(std::string const& paramStr_) override final;
	void setQuickParameters(std::string const& paramStr_) override final;

	void onOrder(Order const& order_) override;
	void onTrade(Trade const& trade_) override;
	// void onMessage(MarketData const& marketData_) override;

    bool deleteAllOrder();

private:
	void doStrategyJobs() override final;
	bool initStrategyJobs() override final;
	bool cleanUpStrategyJobs() override final;

	void processMarketDatas();

    void processMessage(Trade const& trade_);
    void processMessage(Order const& order_);
    void processMessage(Quote const & quote_) {}
    void processMessage(CreateQuoteResponse const & rsp_) {}
    void processMessage(CancelQuoteResponse const & rsp_) {}

	void processMessages();
	void handleTimes();

	int getCumulativeAskVolume(const MarketData* marketData, PriceType tradedPrice);
	int getCumulativeBidVolume(const MarketData* marketData, PriceType tradedPrice);


	static const char _delimeter = INNER_LEVEL_1_DELIMINATOR; // ;
	static const char _underlyingDelimeter = INNER_LEVEL_2_DELIMINATOR; // ^
	static const char _innerUnderlyingDelimeter = INNER_LEVEL_3_DELIMINATOR; // ~

	bool sendDetectOrder(UnderlyingInfo& underInfo_, double orderPrice, LongShort longShort, int volume, MatchCondition mc = GFD, string comments = "RefDec");
	void detectOrder(UnderlyingInfo& underInfo_);
	void doDeleteOrder(UnderlyingInfo& underInfo_);
    void updateTotalDelta(UnderlyingInfo& underInfo_);

    bool checkNearMarketClose(ExchangeId exchangeId);

	std::vector<UnderlyingInfo> _underlyingList;
	std::set<UnderlyingInfo*> _waitForDeleteAllSet;
	std::unordered_map<std::string, UnderlyingInfo*> _underlyingMap;
	std::unordered_map<Instrument*, UnderlyingInfo*> _dominantMap;
	void setUnderlyingParas(std::string const& str_);
	void setQuickUnderlyingParas(std::string const& str_);
	std::string getUnderlyingParas() const;

	struct ParaSetMessage
	{
		UnderlyingInfo* underInfo_ = nullptr;
		UnderlyingParas newParas;
	};
	LockFreeSPSCQueue<ParaSetMessage> _paraSetQueue{ 4096 };

	uint64_t _lastPublishTime = 0;
	uint64_t _lastCheckNearCloseTime = 0;
    bool _isNearClose = true;

	bool easySendOrder(Order& order_);
	bool easyDeleteOrder(Order& order_);

	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();
};
