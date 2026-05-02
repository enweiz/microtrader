#pragma once

#include "WingCurveBase.h"
#include <array>
#include <string>

class RestrainedMarketImpliedCurve : public WingCurveBase
{
public:
	RestrainedMarketImpliedCurve(DatabaseVolatilityCurve databaseCurve_);

	//dev新增
	RestrainedMarketImpliedCurve(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

	//dev新增end

	FittingResult fitCurve() override;

	double getFitValue(double strike, CallPutType callPut_ = CALL) const override;

	double getMarketDataVolValue(double strike_, CallPutType callPut_ = CALL)
    {
        if (auto it = _fitDataHash.find(strike_); it != _fitDataHash.end())
        {
            return it->second;
        }
        return NAN;
    }

	void setParameters(std::string parameters_) override;
	std::string getParameters() const override;

	void fillInputData() override;
	bool getIsAutoFollow() { return _isAutoFollow; }
	std::string  getFollowedCurveName() { return _followedCurveName; }
	double getFollowRate() { return _followRate; }
	void   setVc(double vc) { _vc = vc; }
	double getVc() { return _vc; }
	// 曲线修改
	double getSc() { return _sc; }
	double getResidualError() {return _residualError;}
	// 曲线修改end

	void   setFollowedVc(double followedVc) { _followedVc = followedVc; }
	double getFollowedVc() { return _followedVc; }

private:
	double _relativeVCChangeLimit = 0.;//设为参数
	double _relativeSCChangeLimit = 0.;//设为参数
	double _bandWidth = 0;
	bool _successFlag = false;

	double getAi(double strike);
	double getBi(double strike);
	std::unordered_map<double, double> _fitDataHash;

	double _volatilitySpreadThreshold = 0.05;

	// 跟随相关 先不迁移
	bool        _isAutoFollow = false;
	std::string _followedCurveName;
	double      _followRate = 1.0;
	double      _followedVc = UNINITIALIZED_DOUBLE;
	// 跟随相关 先不迁移 end

	double _residualError = 0.;
	double calcResidualError();
    double _itmFitDeltaStart = 0.0;
    double _itmFitDeltaEnd = 1.0;
};
