/*************************************************************************
	> File Name: OptionMarketMakerSystem/WingCurve.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "VcFittedWingCurve.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"

using namespace std;

VcFittedWingCurve::VcFittedWingCurve(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_),
    WingCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists("VcFittedWingCurve"))
    {
        initializeLogger("VcFittedWingCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("VcFittedWingCurve");
}

VcFittedWingCurve::VcFittedWingCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_VC_FITTED_WING),
	WingCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_VC_FITTED_WING)
{
    if (!log4cplus::Logger::exists("VcFittedWingCurve"))
    {
        initializeLogger("VcFittedWingCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("VcFittedWingCurve");
}

FittingResult VcFittedWingCurve::fitCurve()
{
    if (_fitInputData.empty())
    {
        return FittingResult::Failed;
    }
    if (_futureReferencePrice <= _fitInputData.begin()->strike)
    {
        _vc = _fitInputData.begin()->sigma;
        return FittingResult::Good;
    }
    if (_futureReferencePrice >= _fitInputData.rbegin()->strike)
    {
        _vc = _fitInputData.rbegin()->sigma;
        return FittingResult::Good;
    }
    for (auto it = _fitInputData.begin(); it != _fitInputData.end(); ++it)
    {
        auto nextIt = it + 1;
        if (it->strike <= _futureReferencePrice && nextIt->strike > _futureReferencePrice)
        {
            auto x1 = it->strike;
            auto x2 = nextIt->strike;
            auto y1 = it->sigma;
            auto y2 = nextIt->sigma;
            double slope = (y2 - y1) / (x2 - x1);
            _vc = y1 + slope * (_futureReferencePrice - x1);
            return FittingResult::Good;
        }
    }
    return FittingResult::Failed;
}



