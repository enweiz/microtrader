/*************************************************************************
	> File Name: OptionMarketMakerSystem/MarketImpliedCurve.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Thu 10 Jan 2019 02:52:58 PM CST
 ************************************************************************/

#include<iostream>

#include "MarketImpliedCurve.h"
#include "functions.h"
#include "DatabaseManager.h"

using namespace std;

MarketImpliedCurve::MarketImpliedCurve(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists("MarketImpliedCurve"))
    {
        initializeLogger("MarketImpliedCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("MarketImpliedCurve");
}

MarketImpliedCurve::MarketImpliedCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_MARKET_IMPLIED)
{
    if (!log4cplus::Logger::exists("MarketImpliedCurve"))
    {
        initializeLogger("MarketImpliedCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("MarketImpliedCurve");
}

FittingResult MarketImpliedCurve::fitCurve()
{
    _impliedVolByStrike.clear();
   for (auto const& fitData : _fitInputData)
   {
       _impliedVolByStrike[fitData.strike] = fitData.sigma;
   }
   return FittingResult::Good;
}

double MarketImpliedCurve::getFitValue(double strike, CallPutType callPut) const
{
    if (_impliedVolByStrike.empty()) return 0;
    if (strike <= _impliedVolByStrike.begin()->first)
    {
        return _impliedVolByStrike.begin()->second;
    }
    else if (strike >= _impliedVolByStrike.rbegin()->first)
    {
        return _impliedVolByStrike.rbegin()->second;
    }
    else
    {
        auto upperBound = _impliedVolByStrike.upper_bound(strike);
        auto lowerBound = --_impliedVolByStrike.upper_bound(strike);
        auto x1 = lowerBound->first;
        auto y1 = lowerBound->second;
        auto x2 = upperBound->first;
        auto y2 = upperBound->second;
        return y1 + (y2 - y1) / (x2 - x1)*(strike - x1);
    }
}
void MarketImpliedCurve::setParameters(std::string parameters_)
{
}
std::string MarketImpliedCurve::getParameters() const
{
    stringstream ss;
    for (auto [strike, vol] : _impliedVolByStrike)
    {
        ss << strike << '=' << vol << '|';
    }
    return ss.str();
}
