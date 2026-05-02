/*************************************************************************
	> File Name: OptionMarketMakerSystem/AverageOffsetCurveBase.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/
#pragma once
#include "VolatilityCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>

class AverageOffsetCurveBase : virtual public VolatilityCurveBase
{
public:
    AverageOffsetCurveBase(DatabaseVolatilityCurve databaseCurve_);
    AverageOffsetCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, int expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_);
    virtual FittingResult fitOffset() override;
};
