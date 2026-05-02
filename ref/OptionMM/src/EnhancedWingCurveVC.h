#pragma once

#include "AverageOffsetCurveBase.h"
#include "WingCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>

class EnhancedWingCurveVC : public WingCurveBase
{
public:
	EnhancedWingCurveVC(DatabaseVolatilityCurve databaseCurve_);
	EnhancedWingCurveVC(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    FittingResult fitCurve() override;

	void setParameters(std::string parameters_) override;
	std::string getParameters() const override;

private:
	double _relativeChangeLimit = 0.;//设为参数
};
