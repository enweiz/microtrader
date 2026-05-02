/*************************************************************************
	> File Name: OptionMarketMakerSystem/WeightedAverageCurve.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Thu 10 Jan 2019 02:52:58 PM CST
 ************************************************************************/

#include<iostream>

#include "WeightedAverageCurve.h"
#include "functions.h"
#include "DatabaseManager.h"

using namespace std;

WeightedAverageCurve::WeightedAverageCurve(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists("WeightedAverageCurve"))
    {
        initializeLogger("WeightedAverageCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("WeightedAverageCurve");
}

WeightedAverageCurve::WeightedAverageCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_WEIGHTED_AVERAGE)
{
    if (!log4cplus::Logger::exists("WeightedAverageCurve"))
    {
        initializeLogger("WeightedAverageCurve", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("WeightedAverageCurve");
}

FittingResult WeightedAverageCurve::fitCurve()
{
    _impliedVolByStrike.clear();
    sort(_fitInputData.begin(), _fitInputData.end(), [](FitData const& left, FitData const& right){return left.strike < right.strike;});
    for (decltype(_fitInputData)::size_type i = 0; i < _fitInputData.size(); ++i)
    {
        if (i == 0 || i == _fitInputData.size() - 1)
        {
            auto& fitData = _fitInputData[i];
            _impliedVolByStrike[fitData.strike] = fitData.sigma;
        }
        else
        {
            auto& left = _fitInputData[i - 1];
            auto& right = _fitInputData[i + 1];
            auto& mid = _fitInputData[i];
            _impliedVolByStrike[mid.strike] = (left.sigma * left.vega + mid.sigma * mid.vega + right.sigma * right.vega) / (left.vega + mid.vega + right.vega);
        }
    }

    return FittingResult::Good;
}

double WeightedAverageCurve::getFitValue(double strike, CallPutType callPut) const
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
void WeightedAverageCurve::setParameters(std::string parameters_)
{
}
std::string WeightedAverageCurve::getParameters() const
{
    stringstream ss;
    for (auto [strike, vol] : _impliedVolByStrike)
    {
        ss << strike << '=' << vol << '|';
    }
    return ss.str();
}
