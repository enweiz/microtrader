#pragma once

#include <map>
#include <unordered_map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "Strategy.h"

class DeltaHedgedQuotingStrategy : public Strategy
{
    public:
        DeltaHedgedQuotingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
        DeltaHedgedQuotingStrategy() {}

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
            Hedging,
            Hedged,
            HedgedLong,
            HedgedShort,
        };
        struct PositionSpread
        {
            Instrument *pInstrument = nullptr;
            double spreadBias = 0.5;

            std::string toString()
            {
                std::stringstream ss;
                ss << "[instrumentId=" << pInstrument->instrumentId << "|spreadBias=" << spreadBias << "]";
                return ss.str();
            }
        };
        void setSpread(PositionSpread &spread);

        struct BaseInstrumentGroup
        {
            Instrument *pBaseInstrument = nullptr;
            double cashDelta = 0;
            int averageLongPrice = 0;
            int averageShortPrice = 0;
            std::unordered_map<Instrument*, PositionSpread> positions;
			std::set<ExpirySetting*> expiries;
            int hedgeOrderInternalId = -1;
            int baseOffset = 0;
            RiskStatus status{RiskStatus::Neutral};
            std::string toString()
            {
                std::stringstream ss;
                ss << "BaseGroup[baseInstrumentId=" << pBaseInstrument->instrumentId << "|baseBidPrice=" << pBaseInstrument->bid1PriceOnMarket << "|baseAskPrice=" << pBaseInstrument->ask1PriceOnMarket
                    << "|status=" << static_cast<int>(status) << "|cashDelta=" << cashDelta << "|averageLongPrice=" << averageLongPrice << "|averageShortPrice=" << averageShortPrice 
                    << "|hedgeOrderInternalId=" << hedgeOrderInternalId << "|baseOffset=" << baseOffset << "]";
                return ss.str();
            }
        };
        std::unordered_map<Instrument*, BaseInstrumentGroup> _baseInstrumentGroups;

        bool _checkSpreadLimit = false;
        const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
        int _maxSpreadThreshold = 200;
        int _maxFuturesPositionThreshold = 200;
        double _maxDeltaThreshold = 20000000;
        int _hedgeEdgeTicks = 2;
        unsigned int _hedgeOrderVolume = 1;
        bool _isAdjustOffset = false;
        bool _isAdjustSpread = false;
        bool _isUsingRiskServiceGreeks = false;
};
