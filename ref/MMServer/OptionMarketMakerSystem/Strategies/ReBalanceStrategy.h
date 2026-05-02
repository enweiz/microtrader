#pragma once

#include<iostream>
#include<set>
#include <vector>
#include <chrono>
#include "../Strategy.h"

class ReBalanceStrategy : public Strategy
{
public:
	ReBalanceStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_, bool userQuoteService_,
		bool isQuoteDeleteRequired, MessagingService* pMessagingService_ = nullptr);
	~ReBalanceStrategy() {}

	std::string getParameters() const override;
	void setParameters(std::string const& paramStr_) override;
	void strategyMain() override;

	//配置用于平仓的合约
	bool applyRebalanceInstrument(const std::vector<int> &instrumentList_);
    bool initStrategyJobs() override;
	bool cleanUpStrategyJobs() override;

private:
    void getSOrderBook();
	struct CompareItem
	{
		int _instrumentIndex;
		OpenClose _openorclose;
		LongShort _longorshort;	//标记要打的单子的方向
		double _costperrisk;
	};
    struct OrderBook
    {
        double price = UNINITIALIZED_DOUBLE;
        int volume = UNINITIALIZED_INT;

        //for underlying instrument, these two indices are the same
        int putIndex = UNINITIALIZED_INT;
        int callIndex = UNINITIALIZED_INT;

        //from 0 to 4, for underlying instrument, these two indices are the same
        int putLevel = UNINITIALIZED_INT;
        int callLevel = UNINITIALIZED_INT;
    };
    struct OrderBooks
    {
        std::vector<OrderBook> bidOrderBook;
        std::vector<OrderBook> askOrderBook;
    };

	struct Leg
	{
		int putIndex;
		int putOrderId;
		int callIndex;
		int callOrderId;
		bool longDelta;//0:short, 1:long
		int volume;
		OpenClose putIsClose;
		OpenClose callIsClose;
		bool putFailFlag = true;
		bool callFailFlag = true;
		bool putFinishFlag = true;
		bool callFinishFlag = true;
	};

	const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
	const char _idDelimeter = INNER_LEVEL_2_DELIMINATOR;

	//200 系数的计算方法：估计delta的历史平均波动率Sig_d，估计vega的历史平均波动率Sig_v，则此因子为Sig_v/Sig_d*100
	double _deltaPenaltyFactor = 1. / 200.;   // 折算额外引入delta惩罚

	double _totalDelta = 0.0;
	double _totalVega = 0.0;

	int _maxRetries = 5;
	int _timeDelay = 0;//ms，风险超过同向阈值这个时间才触发再平衡
	int _replayDelay = 500;//ms,超过这个时间重置delta对冲序号
	int _maxAvailableVolume = 10; //单笔最大手数，不然单子下不出去
	int _maxHedgeLevel = 20;//最深对冲档位
	int splitVolume(int volume_);
	MatchCondition _defaultMatchCondition = FOK;
	double _vegaFilter = 0.0002;
	std::set<int> _reBalanceInstruments;
	double get50ETFOptionMarginTimeCost(const Instrument& ins);

	void doVegaPart();
	void doDeltaPart();

	double _vegaBaseline = 0.;
	double _vegaThreshold = 0.;
	void reBalanceVega(double vegaChangeTarget_);
	bool _lastOrderInsertedFlagVega = true;
	int _lastOrderCostNumVega = 0;
	int _lastInternalOrderIdVega;
	std::set<int> _orderIdSentVega;
	vector<CompareItem> _costPerVegaList;
	char overVega = 0;
	std::chrono::steady_clock::time_point _overVegaStartTime;

	int _expDateOfDeltaRebalance = 0;
	int retries = 0;
	double _deltaBaseline = 0.;
	double _deltaThreshold = 0.;
	void reBalanceDelta(double deltaChangeTarget_);
	int _lastOrderCostNumDelta = 0;
	OrderBooks _SOrderBooks;
	Leg _nowLeg;
	char overDelta = 0;
	std::chrono::steady_clock::time_point _overDeltaStartTime;

    Instrument* _pBaseInstrument = nullptr;
};
