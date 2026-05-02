#pragma once

#include <map>
#include <unordered_map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "../Strategy.h"

class QuotingAdjustStrategy : public Strategy
{
    public:
        QuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
        QuotingAdjustStrategy() {}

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
        int getSpreadByBid(int bidPrice_);
        int getSpreadByAsk(int askPrice_);

        enum class RiskStatus
        {
            Neutral,
            Long,
            Short,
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
        void setSpread(PositionSpread &spread);

        struct BaseInstrumentGroup
        {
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
        };
        void setOffset(BaseInstrumentGroup &groupInfo_);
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
};
