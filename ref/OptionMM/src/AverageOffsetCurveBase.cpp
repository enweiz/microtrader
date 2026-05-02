/*************************************************************************
	> File Name: OptionMarketMakerSystem/AverageOffsetCurveBase.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "AverageOffsetCurveBase.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"

using namespace std;

AverageOffsetCurveBase::AverageOffsetCurveBase(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_)
{
}

AverageOffsetCurveBase::AverageOffsetCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, int expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_) :
    VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, curveTypeId_)
{
}

FittingResult AverageOffsetCurveBase::fitOffset() 
{
    if (!InstrumentManager::getInstance().isReady())
    {
        LOG4CPLUS_INFO(_logger, "不拟合基差！Instrument Manager is not Ready!");
        return FittingResult::Failed;
    }
    if (_callInstruments.size() < 1)
    {
        LOG4CPLUS_INFO(_logger, "不拟合基差！因为没有数据点！");
        return FittingResult::Failed;
    }
    double T = OptionPricingUtility::getT(**(_callInstruments.begin()));
    double r = OptionPricingUtility::getR(**(_callInstruments.begin()));
    LOG4CPLUS_DEBUG(_logger, "Fit offset(" << _name << "), T=" << T << ",r=" << r);

    double currentS = 0.0;
    std::vector<pair<double, double>> ss;    // 自动初始化为0.0

    vector<pair<Instrument, Instrument>> callPutInstruments;
    for (auto pPutInstrument : _putInstruments)
    {
        Instrument &putInstrument = *pPutInstrument;
        if (putInstrument.pPairInstrument == nullptr)
            continue;
        Instrument &callInstrument = *putInstrument.pPairInstrument;
        InstrumentTradingStatus callStatus = callInstrument.tradingStatus;
        InstrumentTradingStatus putStatus = putInstrument.tradingStatus;
        if (callStatus != InstrumentTradingStatus::Trading || putStatus != InstrumentTradingStatus::Trading)
        {
            LOG4CPLUS_DEBUG(_logger, "Call[" << callInstrument.instrumentId << "]或Put[" << putInstrument.instrumentId << "]行情["
                    << static_cast<int>(callStatus) << "," << static_cast<int>(putStatus) << "]不对，忽略！");
            continue;
        }
        callPutInstruments.push_back(make_pair(putInstrument, callInstrument));
    }
    LOG4CPLUS_DEBUG(_logger, "Finished copying instruments...");


    for (auto instrumentPair : callPutInstruments)
    {
        Instrument putInstrument = instrumentPair.first;
        double X = OptionPricingUtility::getX(putInstrument) * putInstrument.minTickMultiplier;

        Instrument callInstrument = instrumentPair.second;
        double putBid = putInstrument.bid1PriceOnMarket;
        double putAsk = putInstrument.ask1PriceOnMarket;
        double callBid = callInstrument.bid1PriceOnMarket;
        double callAsk = callInstrument.ask1PriceOnMarket;
        if (putBid == numeric_limits<double>::min() || putAsk == numeric_limits<double>::min() || callBid == numeric_limits<double>::min() || callBid == numeric_limits<double>::min()) continue;
        double impliedSpotBid = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putAsk, callBid, putInstrument.optionPricingModel);
        double impliedSpotAsk = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putBid, callAsk, putInstrument.optionPricingModel);
        double singleS = (impliedSpotBid + impliedSpotAsk) * 0.5 / putInstrument.minTickMultiplier;
        double spread = impliedSpotAsk - impliedSpotBid;
        LOG4CPLUS_DEBUG(_logger, "拟合基差：CallBid[" << callBid << "],CallAsk[" << callAsk << "],PutBid[" << putBid << "],PutAsk[" << putAsk 
                << "],X[" << X << "],r[" << r << "]->ImpliedBid=" << impliedSpotBid << ", ImpliedAsk=" << impliedSpotAsk);
        if (singleS >= _minSpot && _maxSpot >= singleS && spread != 0)
        {
            ss.push_back(make_pair(singleS, spread));
        }
    }
    //去掉最大的10%和最小的10%
    int trimNum = round((double)ss.size() * 0.1);
    //int trimNum = 1;
    if (trimNum != 0)
    {
        sort(ss.begin(), ss.end(), [](pair<double,double> &a, pair<double, double> &b){return a.first < b.first;});
        for (int i = 0; i < trimNum; ++i)
        {
            ss.erase(ss.begin());
            ss.erase(ss.end() - 1);
        }
    }

    //极端情况没有一个有效点，直接返回
    if (ss.size() == 0)
    {
        LOG4CPLUS_ERROR(_logger, "无法拟合基差，因为无有效点！");
        return FittingResult::Failed;
    }
    double sumOfS = 0.0, sumOfInverseSpread = 0.0;
    for (size_t k = 0; k < ss.size(); k++)
    {
        sumOfInverseSpread += 1 / ss[k].second;
        sumOfS += 1 / ss[k].second * ss[k].first;
    }

    //极端情况下有可能所有vega为零
    if (abs(sumOfInverseSpread) > EPSILON_FOR_EQUALITY_COMPARISON)
    {
        currentS = sumOfS / sumOfInverseSpread;
        LOG4CPLUS_INFO(_logger, "拟合基差-->" << currentS);
        setBaseOffset(currentS);
    }
    
    return FittingResult::Good;
}
