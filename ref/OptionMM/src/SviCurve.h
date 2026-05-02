#pragma once
/*************************************************************************
	> File Name: OptionMarketMakerSystem/SviCurve.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/

#include <array>
#include <string>
#include <unordered_set>
#include "VolatilityCurveBase.h"
#include "RestrainedMarketImpliedCurve.h"

struct SviParamRawForm
{
    double a = NAN;
    double b = NAN;
    double rho = NAN;
    double m = NAN;
    double sigma = NAN;
};

struct SviParamQForm
{
    double atmVol = NAN;
    double skew = NAN;
    double convex = NAN;
    double pslope = NAN;
    double cslope = NAN;
    double confidence = 0;
};

struct SviFitInputData
{
    PriceType strike = NAN;
    double fairVol = NAN;
    double information = 0;
    double callDelta = NAN;
    double vega = NAN;
    double atmVolSensi = NAN;
    double skewSensi = NAN;
    double convexSensi = NAN;
    double pslopeSensi = NAN;
    double cslopeSensi = NAN;
};

class SviCurve : public VolatilityCurveBase
{
public:
    SviCurve(DatabaseVolatilityCurve databaseCurve_);
    SviCurve(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);

    void fillInputData() override;
    void fillSviInputData();
    FittingResult fitCurve() override;
    void fitRiskCurve();

    double getFitValue(double strike, CallPutType callPut = CALL) const override;
    double getWingFitValue(double strike, CallPutType callPut = CALL) const;
    double getRiskCurveSlopeDeriv(double strike) const override;
    void setParameters(std::string parameters_) override;
    std::string getParameters() const override;
    void setFitPendingConfirm(bool isPending_) override;

    double marketConfidence();
    double errorFunction(SviParamQForm const& param_);
    double errorFunctionNoPenalty(SviParamQForm const& param_);
    double getY(SviParamQForm param_, double strike_) const;
    double getY(SviParamRawForm param_, double strike_) const;

    static SviParamQForm convertRaw2QForm(double t, SviParamRawForm param_);
    static SviParamRawForm convertQForm2Raw(double t, SviParamQForm param_);

    void optimize();

    double getAtmVolSensi(PriceType strike_) override;
    double getSkewVolSensi(PriceType strike_) override;
    double getConvexVolSensi(PriceType strike_) override;
    double getPslopeVolSensi(PriceType strike_) override;
    double getCslopeVolSensi(PriceType strike_) override;

    void setAtmPenalty(double penalty_)
    {
        _atmPenalty = penalty_;
    }
    void setSkewPenalty(double penalty_)
    {
        _skewPenalty = penalty_;
    }
    void setConvexPenalty(double penalty_)
    {
        _convexPenalty = penalty_;
    }
    void setPslopePenalty(double penalty_)
    {
        _pslopePenalty = penalty_;
    }
    void setCslopePenalty(double penalty_)
    {
        _cslopePenalty = penalty_;
    }

    double getFitValueWithPenalty(PriceType strike_) const;

    void setMinSigma(double minSigma_) override {
        _minSigma = minSigma_;
        if (_useRestrainCurve && pRefCurve)
        {
            pRefCurve->setMinSigma(minSigma_);
        }
    }
	void setMaxSigma(double maxSigma_) override {
        _maxSigma = maxSigma_;
        if (_useRestrainCurve && pRefCurve)
        {
            pRefCurve->setMaxSigma(maxSigma_);
        }
    }
	void setMinSpot(double minSpot_) override {
        _minSpot = minSpot_;
        if (_useRestrainCurve && pRefCurve)
        {
            pRefCurve->setMinSpot(minSpot_);
        }
    }
	void setMaxSpot(double maxSpot_) override {
        _maxSpot = maxSpot_;
        if (_useRestrainCurve && pRefCurve)
        {
            pRefCurve->setMaxSpot(maxSpot_);
        }
    }
    void setFutureReferencePrice(double price_) override {
        _futureReferencePrice = price_;
        if (_useRestrainCurve && pRefCurve)
        {
            pRefCurve->setFutureReferencePrice(price_);
        }
    }

    // follow功能实现
    double getFollowedATMVol() { return _followedATMVol; }
    void setFollowedATMVol(double vol) { _followedATMVol = vol; }
    bool getIsAutoFollow() { return _isAutoFollow; }
    std::string getFollowedCurveName() { return _followedCurveName; }

    double getATMVol() {
        return _currentParam.atmVol;
    }
    double getVolChgEqsilon() {
        return _volChgEqsilon;
    }
    void setATMVol(double vol) { _currentParam.atmVol = vol; }
    double getFollowRate() { return _followRate; }

    // follow功能实现 end

private:
    double _vc = 0;
    double _sc = 0;
    double _pc = 0;
    double _cc = 0;
    double _kdown = 0;
    double _kup = 0;
    double _dc = -0.1;
    double _uc = 0.1;
    double _dsm = 0.5;
    double _usm = 0.5;

    double _baseVolatilityBand = 0.005;
    double _volatilityBandSlope = 0;

	double _relativeChangeLimit = 0;

    // double _forwardPrice = 0;
    double _rigidity = 0;
    double _autoFitVC = true;

    //new svi param
    double _fitDeltaStart = 0.05;
    double _fitDeltaEnd = 0.95;
    double _itmFitDeltaStart = 0.4;
    double _itmFitDeltaEnd = 0.6;
    double _validVolSpread = 0.008;
    double _minInfo = 0.3;
    double _maxInfo = 0.8;
    double _atmVolChgTol = 0.3 * 0.01;
    double _skewChgTol = 4 * 0.01;
    double _convexChgTol = 4 * 0.01;
    double _slopeChgTol = 3 * 0.01;
    double _pricePercentChgTol = 0.001;
    double _atmVolFricMultiplier = 1;
    double _skewFricMultiplier = 2;
    double _convexFricMultiplier = 2;
    double _slopeFricMultiplier = 4;

    static constexpr double _convexDownBound = 0.2;
    static constexpr double _convexUpBound = 1;
    static constexpr double _skewDownBound = -1;
    static constexpr double _skewUpBound = 1;
    static constexpr double _cslopeDownBound = 0.0002;
    static constexpr double _cslopeUpBound = 0.8;
    static constexpr double _pslopeDownBound = -0.8;
    static constexpr double _pslopeUpBound = -0.0002;
    static constexpr double _rhoDownBound = -0.75;
    static constexpr double _rhoUpBound = 0.75;
    static constexpr double _minSigmaSvi = 0.02;
    static constexpr double _minA = 0.0001;
    static constexpr double _minB = 0.001;
    static constexpr double _maxX = 0.90;
    static constexpr double _minConvex = 0.02;
    static constexpr double _cpSlopeDiffBound = 0.1;
    static constexpr double _minCslope = 0.001;
    static constexpr double _maxPslope = -0.001;
    static constexpr double _minCksi = 0.005;
    static constexpr double _minPksi = 0.005;

    std::vector<SviFitInputData> _sviFitInputData;

    SviParamQForm _currentParam;
    SviParamQForm _bestParam;

    double _atmPenalty = 0;
    double _skewPenalty = 0;
    double _convexPenalty = 0;
    double _pslopePenalty = 0;
    double _cslopePenalty = 0;

    // 过度阶段 曲线方案
    // 使用RestrainedMarketImpliedCurve曲线拟合
    bool _success_flag = false;
    double _bandWidth = 0;
    double _relativeSCChangeLimit = 0;
    double _volatilitySpreadThreshold = 0.05;
	double _residualError = 0.;
    
    shared_ptr<VolatilityCurveBase> pRefCurve;

	// 目前这个还是一个硬开关 需要和交易员确认restrian后面的使用计划
    bool _useRestrainCurve{true};
    // 过度阶段 曲线方案end

    // 跟随相关
    bool        _isAutoFollow = false;
    std::string _followedCurveName{""};
    double      _followRate = 1.0;
    double      _followedATMVol = UNINITIALIZED_DOUBLE;
    double      _volChgEqsilon = 0.0001;
    // 跟随相关 end
};
