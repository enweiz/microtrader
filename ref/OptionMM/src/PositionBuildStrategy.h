#pragma once

#include <map>
#include <unordered_map>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "Strategy.h"

class PositionBuildStrategy : public Strategy
{
    enum class TradingStatus
    {
        Ready,
        PendingAdd,
        ExchangeOrder,
        Filled,
        PendingHedge,
        Hedged,
        RequoteNeeded,
        PendingDelete,
        Deleted,
    };
    struct OrderPair
    {
        Order *pBidOrder = nullptr;
        Order *pAskOrder = nullptr;
        Order *pBidHedgeOrder = nullptr;
        Order *pAskHedgeOrder = nullptr;
        TradingStatus bidStatus = TradingStatus::Ready;
        TradingStatus askStatus = TradingStatus::Ready;
        int bidHedgeRetries = 0;
        int askHedgeRetries = 0;
    };
public:
    PositionBuildStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired_);
    PositionBuildStrategy() {}

    std::string getParameters() const override final;
    void setParameters(std::string const& paramStr_) override final;
    void strategyMain() override final;

private:
    bool initStrategyJobs() override final;
    bool cleanUpStrategyJobs() override final;


    std::unordered_map<Instrument*, OrderPair> _orderBook;
    int _requoteTicks = 10;
    int _backupTicks = 0;
    int _limitProtectTicks = 10;
    int _positionLimit = 10000;
    char _delimeter = ';';
};
