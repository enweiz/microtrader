#pragma once
/*************************************************************************
	> File Name: OptionMarketMakerSystem/WingCurve.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/

#include "AverageOffsetCurveBase.h"
#include "WingCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>

class VcFittedWingCurve : public WingCurveBase
{
public:
    VcFittedWingCurve(DatabaseVolatilityCurve databaseCurve_);
    VcFittedWingCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    FittingResult fitCurve() override;
};
