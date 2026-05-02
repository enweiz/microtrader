#pragma once

#include <map>
#include <unordered_map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "../Strategy.h"
#include "../MarketDataService.h"

class FutureHedgeQuotingAdjustStrategy : public Strategy
{
    public:
        FutureHedgeQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
        FutureHedgeQuotingAdjustStrategy() {}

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
		void processRisks() override;

    private:
		enum class TradingStatus
		{
			Ready,
			PendingHedge,
			Hedged,
		};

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

			TradingStatus hedgeStatus = TradingStatus::Ready;
			Order *pHedgeOrder = nullptr;
			Instrument *pHedgeInstrument = nullptr;
			bool riskUpdated = false;
			bool hedgeMarketDataUpdated = false;
			bool worryMode = false;

			MarketData hedgeMarketData;
			LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };
			void onMessage(MarketData const& marketData_) override;
			void processMarketDatas();
			log4cplus::Logger *strategyLogger = nullptr;
        };
		void doHedge(BaseInstrumentGroup &groupInfo_);
        void setOptionOffset(BaseInstrumentGroup &groupInfo_);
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
		//int _innerMaxTrendNumOfTicks = 30;//最大follow的微观趋势值，超过此值有不可预计风险
};