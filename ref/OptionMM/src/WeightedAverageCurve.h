#pragma once
/*************************************************************************
	> File Name: OptionMarketMakerSystem/WeightedAverageCurve.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/

#include "VolatilityCurveBase.h"
#include <map>

class WeightedAverageCurve : virtual public VolatilityCurveBase
{
public:
    WeightedAverageCurve(DatabaseVolatilityCurve databaseCurve_);
    WeightedAverageCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    FittingResult fitCurve() override;

    double getFitValue(double strike, CallPutType callPut = CALL) const override;
    void setParameters(std::string parameters_) override;
    std::string getParameters() const override;

protected:
    std::map<double, double> _impliedVolByStrike;
};
