/*************************************************************************
	> File Name: OptionMarketMakerSystem/WingCurve.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "WingCurve.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"

using namespace std;

WingCurve::WingCurve(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_),
    WingCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists("WingCurve"))
    {
        initializeLogger("WingCurve", 20 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("WingCurve");
}

WingCurve::WingCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_WING_CURVE),
	WingCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_WING_CURVE)
{
    if (!log4cplus::Logger::exists("WingCurve"))
    {
        initializeLogger("WingCurve", 20 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("WingCurve");
}
