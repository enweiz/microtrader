#pragma once

#include "WingCurveBase.h"
#include <array>
#include <string>

class RestrainedMarketImpliedCurve : public WingCurveBase
{
public:
	RestrainedMarketImpliedCurve(DatabaseVolatilityCurve databaseCurve_);
	RestrainedMarketImpliedCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    FittingResult fitCurve() override;
	void fillInputData() override;

    double getFitValue(double strike, CallPutType callPut_ = CALL) const override;

	void setParameters(std::string parameters_) override;
	std::string getParameters() const override;

    bool getIsAutoFollow() { return _isAutoFollow; }
    std::string  getFollowedCurveName() { return _followedCurveName; }
    double getFollowRate() { return _followRate; }
    void   setVc(double vc) { _vc = vc; }
    double getVc() { return _vc; }

    void   setFollowedVc(double followedVc) { _followedVc = followedVc;}
    double getFollowedVc() { return _followedVc;}

private:
	double _relativeVCChangeLimit = 0.;//设为参数
	double _relativeSCChangeLimit = 0.;//设为参数
    double _bandWidth = 0;
	bool _successFlag = false;

	double getAi(double strike);
	double getBi(double strike);
    std::unordered_map<double, double> _fitDataHash;

    bool        _isAutoFollow = false;
    std::string _followedCurveName;
    double      _followRate = 1.0;
    double      _followedVc = UNINITIALIZED_DOUBLE;
};
