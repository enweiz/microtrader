#pragma once

#include "AverageOffsetCurveBase.h"
#include "WingCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>

class EnhancedWingCurveVCSC : public WingCurveBase
{
public:
	EnhancedWingCurveVCSC(DatabaseVolatilityCurve databaseCurve_);
	EnhancedWingCurveVCSC(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    FittingResult fitCurve() override;
	void fillInputData() override;

	void setParameters(std::string parameters_) override;
	std::string getParameters() const override;

private:
	double _relativeVCChangeLimit = 0.;//设为参数
	double _relativeSCChangeLimit = 0.;//设为参数
	bool _successFlag = false;

	double getAi(double strike);
	double getBi(double strike);
};
