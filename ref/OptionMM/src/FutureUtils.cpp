#include "OrderService.h"
#include "RiskService.h"
#include "InstrumentManager.h"
#include "TradingTimeManager.h"
#include "OptionPricingUtility.h"
#include "FutureUtils.h"

using namespace std;
using namespace chrono;

FutureUtils::TransferedMarketData FutureUtils::modifyMarketDataByTrade(log4cplus::Logger& logger, FutureUtils::TransferedMarketData oldMarketData, FutureUtils::MMTrade trade_)
{
    FutureUtils::TransferedMarketData ret;
    ret.instrumentId = (string)(oldMarketData.instrumentId);
    ret.pInstrument = oldMarketData.pInstrument;
    ret.volume = oldMarketData.volume;
    ret.upper_limit = oldMarketData.upper_limit;
    ret.lower_limit = oldMarketData.lower_limit;
    ret.last_price = oldMarketData.last_price;
    ret.turnover = oldMarketData.turnover;
    for (int i = 0; i < 5; i++) {
        ret.bid_price[i] = NAN;
        ret.ask_price[i] = NAN;
        ret.bid_volume[i] = 0;
        ret.ask_volume[i] = 0;
    }
    //auto volume = trade_.volume;
    auto price = trade_.price;
    int i = 0;
    switch (trade_.longShort)
    {
    case LongShort::LONG_:
        while (i < 5) {
            if (oldMarketData.bid_price[i] < price) { //先找index
                break;
            }
            i++;
        }
        for (int j = 0; j < 5 - i; j++) { //再修改orderbook
            ret.bid_price[j] = oldMarketData.bid_price[j + i];
            ret.bid_volume[j] = oldMarketData.bid_volume[j + i];
        }
        for (int k = 0; k < 5; k++) { //最后还原另外一边
            ret.ask_price[k] = oldMarketData.ask_price[k];
            ret.ask_volume[k] = oldMarketData.ask_volume[k];
        }
        break;
    case LongShort::SHORT_:
        while (i < 5) {
            if (oldMarketData.ask_price[i] > price) { //先找index
                break;
            }
            i++;
        }
        for (int j = 0; j < 5 - i; j++) { //再修改orderbook
            ret.ask_price[j] = oldMarketData.ask_price[j + i];
            ret.ask_volume[j] = oldMarketData.ask_volume[j + i];
        }
        for (int k = 0; k < 5; k++) { //最后还原另外一边
            ret.bid_price[k] = oldMarketData.bid_price[k];
            ret.bid_volume[k] = oldMarketData.bid_volume[k];
        }
        break;
    default:
        break;
    }

    // 
    STRATEGY_LOG_INFO(logger, "修改的ask行情: " << ::toString(ret.ask_price)
        << "修改的bid行情: " << ::toString(ret.bid_price));
    //_isOrderbookModified = true;
    return ret;
}

int FutureUtils::getCumulativeAskVolume(FutureUtils::TransferedMarketData marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        vol = vol + marketData.ask_volume[i];
        if (marketData.ask_price[i] >= tradedPrice) {
            break;
        }
        i++;
    }
    return vol;
}

int FutureUtils::getCumulativeBidVolume(FutureUtils::TransferedMarketData marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        vol = vol + marketData.bid_volume[i];
        if (marketData.bid_price[i] <= tradedPrice) {
            break;
        }
        i++;
    }
    return vol;
}

// vector
double FutureUtils::arithmeticLastMean(vector<double>& vec, int n)
{
    double sum = 0, am;
    for (int i = vec.size() - n; i < vec.size(); i++) {
        sum = sum + vec[i];
    }
    am = sum / n;
    return am;
}

FutureUtils::TransferedMarketData FutureUtils::transferMarketData(const MarketData* marketData_)
{
    FutureUtils::TransferedMarketData ret;
    ret.instrumentId = (std::string)(marketData_->pInstrument->instrumentId);
    ret.pInstrument = marketData_->pInstrument;
    ret.volume = marketData_->tradedVolume;
    ret.upper_limit = marketData_->pInstrument->upperLimit;
    ret.lower_limit = marketData_->pInstrument->lowerLimit;

    ret.last_price = marketData_->lastPrice;
    ret.turnover = marketData_->turnover;
    //ret.datetime = system_clock::now();
    ret.datetime = getNowTimeNs();

    for (int i = 0; i < 5; i++) {
        if (auto& bid = marketData_->bids[i]; bid && bid->volume > 0)
        {
            ret.bid_price[i] = bid->price;
            ret.bid_volume[i] = bid->volume;
        }
        else
        {
            ret.bid_price[i] = marketData_->pInstrument->lowerLimit;
            ret.bid_volume[i] = 0;
        }
    }

    for (int i = 0; i < 5; i++) {
        if (auto& ask = marketData_->asks[i]; ask && ask->volume > 0)
        {
            ret.ask_price[i] = ask->price;
            ret.ask_volume[i] = ask->volume;
        }
        else
        {
            ret.ask_price[i] = marketData_->pInstrument->upperLimit;
            ret.ask_volume[i] = 0;
        }
    }

    return ret;
}
