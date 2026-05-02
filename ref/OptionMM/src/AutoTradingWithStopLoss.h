/*************************************************************************
	> File Name: OptionMarketMakerSystem/AutoTradingWithStopLoss.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 03:57:24 PM CST
 ************************************************************************/

#include<iostream>

#include "../Strategy.h"

class AutoTradingWithStopLoss : public Strategy
{
public:
    AutoTradingWithStopLoss(int id_, PriceSuggestor priceSuggester_, int portfolioId_, 
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired,
            MessagingService* pMessagingService_ = nullptr);
    ~AutoTradingWithStopLoss() {}

    std::string getParameters() const override;
    void setParameters(std::string const& paramStr_) override;
    void strategyMain() override;
    
    bool isOrderComplete(OrderStatus orderStatus_);
    
private:
    struct PositionInfo
    {
        double averageLongPrice = 0;
        double averageShortPrice = 0;
        int longPosition = 0;
        int shortPosition = 0;
        int bidInternalOrderId = 0;
        int askInternalOrderId = 0;
        OrderStatus bidOrderStatus = READY;
        OrderStatus askOrderStatus = READY;
    };
    const char _delimeter = '~';
    int _edgeThreshold;
    int _takeProfit;
    int _stopLoss;
    int _tradeVolume;
    std::map<int, PositionInfo> _positions;
};
