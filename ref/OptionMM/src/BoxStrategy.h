/*************************************************************************
	> File Name: OptionMarketMakerSystem/BoxStrategy.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Wed 11 Apr 2018 03:57:24 PM CST
 ************************************************************************/

#include<iostream>
#include "../Strategy.h"

class BoxStrategy : public Strategy
{
public:
    BoxStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, StrategyTypeId strategyTypeId_, bool isAlive_,
        StrategyStatus strategyStatus_, std::string const& parameters_, std::set<int> const& appliedInstruments_, std::string const& comments_,
        int level_, bool isQuotingStrategy_, bool useQuoteService_, bool isQuoteDeleteRequired_, MessagingService* pMessagingService_ = nullptr);
    ~BoxStrategy() {}

    std::string getParameters() const override;
    void setParameters(std::string const& parameters_) override;
    void strategyMain() override;
    
    bool isOrderFinished(OrderStatus orderStatus_);
    double investedValue(Instrument const& instrument_, LongShort longShort_);
    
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
    enum class TradeStatesMachine
    {
        Ready,
        PendingAdd,
        ExchangeOrder,
        Filled,
        Deleted,
    };
    struct Leg
    {
        //std::string instrumentId;
        Instrument* instrument = nullptr;
        int price = UNINITIALIZED_INT;
        int volume = UNINITIALIZED_INT;
        LongShort longShort = LONG_SHORT_UNINITIALIZED;
        TradeStatesMachine status = TradeStatesMachine::Ready;
        int internalOrderId = -1;

        std::string toString()
        {
            std::stringstream ss;
            ss << "Instrument=" << instrument->instrumentId << "|Price=" << price << "|volume=" << volume << "|longShort=" << longShort
                << "|Status=" << static_cast<unsigned char>(status) << "|internalOrderId" << internalOrderId;
            return ss.str();
        }
    };
    struct Box
    {
        int edge = -1;
        double invested = -1;
        double timeToExpiry = -1;
        int netPositionChange = UNINITIALIZED_INT;
        std::array<Leg, 4> legs;
    };

    Box _combination;

    int _strikeDistanceAllowed = 500;
    int _entryEdgeRate = 5;
    int _mode = 0;
    int _isStopNetOpen = 0;

    TwoLegTradeStatesMachine _currentStatus = Ready;
    int _legOne, _legTwo, _legThree, _legFour, _id1, _id2, _id3, _id4;
    bool _isLong;

};

