#pragma once

#include <map>
#include <unordered_map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "../Strategy.h"
#include "../MarketDataService.h"

class SpikeDetectionStrategy : public Strategy
{
    public:
		SpikeDetectionStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
		SpikeDetectionStrategy() {}

        std::string getParameters() const override;
        void setParameters(std::string const& paramStr_) override;
        void strategyMain() override;

    protected:
        struct instrumentIndex2Time
        {
            int instrumentIndex = UNINITIALIZED_INT;
            std::chrono::steady_clock::time_point timepoint;
        };


        bool initStrategyJobs() override;
        bool cleanUpStrategyJobs() override;

    private:
		class BaseInstrumentGroup;
        struct PositionSpread
        {
            Instrument *pInstrument = nullptr;
            int position = 0;
            int spread = 2;
            int baseSpread = 2;
            int volatilitySpread = 2;
            int multiplier = 1;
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
                    << "|spread=" << spread
                    << "|baseSpread=" << baseSpread
                    << "|volatilitySpread=" << volatilitySpread
                    << "|multiplier=" << multiplier
                    << "]";
                return ss.str();
            }
        };
        void setOptionSpread(PositionSpread &positionSpread_);

        class BaseInstrumentGroup : public MessageSubscriber<MarketData>
        {
		public:
            Instrument *pBaseInstrument = nullptr;
            double cashDelta = 0;
            double vega = 0;
            std::unordered_map<Instrument*, PositionSpread> positions;
			std::set<ExpirySetting*> expiries;
            std::string toString()
            {
                std::stringstream ss;
                ss << "BaseGroup[baseInstrumentId=" << pBaseInstrument->instrumentId << "|cashDelta=" << cashDelta << "|vega=" << vega <<"]";
                return ss.str();
            }

			void onMessage(MarketData const& marketData_) { _marketDataQueue.try_enqueue(marketData_); }

			Instrument *pHedgeInstrument = nullptr;
			//int _hedgeFlag = 0;//用来表示期货对冲方向，1为富余多头寸，-1为富余空头寸，0为风险中性
			//int _hedgeOffset = 0;//为了对冲的额外价差偏移修正
			int _lastFutureQuoteBid = 0;
			int _lastFutureQuoteAsk = numeric_limits<int>::max();
			bool _upDefendFlag = false;//用来表示上涨方向防守
			bool _downDefendFlag = false;//用来表示下跌方向防守
			int _upDefendDoubler = 1;//上涨方向防守价差加倍系数，基础倍率为1，同方向翻番
			int _downDefendDoubler = 1;//下跌方向防守价差加倍系数，基础倍率为1，同方向翻番
			int _lastOptionsBoaskAdjust = 0;//上次调整的期权基差，用于还原，正数
			int _lastOptionsBobidAdjust = 0;//上次调整的期权基差，用于还原，正数
			//用来接收行情的队列
			LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };
        };
        void setOptionOffset(BaseInstrumentGroup &groupInfo_);
        void setFutureOffset(BaseInstrumentGroup &groupInfo_);
        std::unordered_map<Instrument*, BaseInstrumentGroup> _baseInstrumentGroups;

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
		
		//以下区间务必大于lots手对冲期货风险，否则会来回平风险
		double _deltaHedgeMinThreshold = -10000000.;//低于此delta风险用期货对冲
		double _deltaHedgeMaxThreshold = 10000000.;//高于此delta风险用期货对冲
		int _maxCrossPriceNumOfTicks = 3;//最大打对手价价差档位，中性情形下高于此档位的市场价差不直接打对手价
		int _trendConfirmableNumOfTicks = 5;//平时挂单的基本单侧价差tick数
		bool _futureHedgeFlag = false;//控制期货对冲功能的开关
		bool _defendFlag = false;//主动防御开关
		//int _innerMaxTrendNumOfTicks = 30;//最大follow的微观趋势值，超过此值有不可预计风险
};