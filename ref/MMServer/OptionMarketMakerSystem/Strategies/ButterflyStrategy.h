/*************************************************************************
	> File Name: OptionMarketMakerSystem/ButterflyStrategy.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 03:57:24 PM CST
 ************************************************************************/

#include<iostream>
#include "../Strategy.h"


class ButterflyStrategy : public Strategy
{
public:
    ButterflyStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, StrategyTypeId strategyTypeId_, bool isAlive_,
        StrategyStatus strategyStatus_, std::string const& parameters_, std::set<int> const& appliedInstruments_, std::string const& comments_,
        int level_, bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired_, MessagingService* pMessagingService_ = nullptr);
    ~ButterflyStrategy() {}

    std::string getParameters() const override;
    void setParameters(std::string const& parameters_) override;
    void strategyMain() override;
    
    bool isOrderFinished(OrderStatus orderStatus_);
    
private:
    enum TwoLegTradeStatesMachine
    {
        Ready,
        IsOpeningLegOne,
        LegOneFinished,
        IsOpeningLegTwo,
        LegTwoFinished,
        IsOpeningLegThree,
        LegThreeFinished,
        IsOpeningLegFour,
    };
    int _strikeDistanceAllowed = 500;
    int _entryEdge = 5;
    int _mode = 0;
    int _isStopNetOpen = 0;
    TwoLegTradeStatesMachine _currentStatus = Ready;
    int _legOne, _legTwo, _legThree, _legFour, _id1, _id2, _id3, _id4;
    bool _isLong;

};

