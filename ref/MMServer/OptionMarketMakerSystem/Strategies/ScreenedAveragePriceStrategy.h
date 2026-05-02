#pragma once

#include <map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "Strategy.h"

class ScreenedAveragePriceStrategy : public Strategy
{
    public:
        ScreenedAveragePriceStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
        ~ScreenedAveragePriceStrategy() {}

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

    private:
        void processQuoteResponse();
        int getSpreadByBid(int bidPrice_);
        int getSpreadByAsk(int askPrice_);

        enum class Status
        {
            Ready,
            LongPosition,
            ShortPosition,

        };

        struct Position
        {
            Instrument *pInstrument = nullptr;
            Status status{Status::Ready};
            int longPosition = 0;
            int shortPosition = 0;
            double averageLongPrice = 0;
            double averageShortPrice = 0;
            double realizedProfit = 0;

            std::string toString()
            {
                std::stringstream ss;
                ss << "Position[" << "instrumentId=" << pInstrument->instrumentId << "|status=" << static_cast<int>(status)
                    << "|longPosition=" << longPosition << "|shortPosition=" << shortPosition << "|averageLongPrice=" << averageLongPrice
                    << "|averageShortPrice=" << averageShortPrice << "|realizedProfit=" << realizedProfit << "]";
                return ss.str();
            }
        };
        std::unordered_map<int, Position> _positionMap;
        const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
        int _edge = 1;
        double _spreadRatio = 0;
        int _backoff = 2;
        int _imbalanceThreshold = 50;
        int _maxSpreadThreshold = 200;
        double _alpha = 0.5;
};
