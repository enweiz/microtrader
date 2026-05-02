/*************************************************************************
	> File Name: OptionMarketMakerSystem/VolatilityCurveBase.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn
	> Created Time: Tue 21 Aug 2018 01:42:25 PM CST
 ************************************************************************/
#pragma once
#include <string>
#include <unordered_set>
#include <chrono>

#include "datatypes.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "MarketDataService.h"

enum class FittingResult
{
	Failed,
	Good,
	Trivial,
	Bad,
};

struct DatabaseVolatilityCurve;

class VolatilityCurveBase
{
	friend class VolatilityService;
protected:
	struct FitData
	{
		double strike;
		double vega;
		double sigma;
	};
public:
	VolatilityCurveBase(DatabaseVolatilityCurve const& databaseVolatility_);
	//dev新增
    VolatilityCurveBase(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_);

	Expiry* getExpiry() const
    {
        return _pExpiry;
    }
    bool isFitPendingConfirm() const { return _fitPendingConfirm; }

    virtual void setFitPendingConfirm(bool isPending_) {_fitPendingConfirm = isPending_;}

    virtual double getAtmVolSensi(PriceType strike_){return NAN;}
    virtual double getSkewVolSensi(PriceType strike_){return NAN;}
    virtual double getConvexVolSensi(PriceType strike_){return NAN;}
    virtual double getPslopeVolSensi(PriceType strike_){return NAN;}
    virtual double getCslopeVolSensi(PriceType strike_){return NAN;}
	// 曲线修改
	virtual double getVc(){return NAN;}
	virtual double getSc(){return NAN;}
	virtual double getResidualError(){return NAN;}
	
	// 曲线修改end
    void setTimeToExpiry();
	virtual void updateForward(){}

	//dev新增end
	virtual ~VolatilityCurveBase() = default;

	std::string getName() const { return _name; }
	CurveTypeId getCurveTypeId() const { return _curveTypeId; }

	double getFutureReferencePrice() const { return _futureReferencePrice; }
	double getMinSigma() const { return _minSigma; }
	double getMaxSigma() const { return _maxSigma; }
	double getMinSpot() const { return _minSpot; }
	double getMaxSpot() const { return _maxSpot; }
	virtual bool isJustFitted() const;

	virtual FittingResult fitCurve() = 0;
	virtual void fillInputData();

	virtual double getFitValue(double S, CallPutType callPut_ = CALL) const = 0;
	virtual double getMarketDataVolValue(double S, CallPutType callPut_ = CALL)
    {
        return NAN;
    }

    virtual double getRiskFitValue(double S, CallPutType callPut_ = CALL) const
    {
        return getFitValue(S, callPut_);
    }

	virtual double getRiskFitSlope(double S, CallPutType callPut_ = CALL, double epsilon = 0.00001) const
	{
		double dS = epsilon * S;
		return _swimmingSkewRate * (getRiskFitValue(S + dS, callPut_) - getRiskFitValue(S - dS, callPut_)) / (2 * dS);
	}

    virtual double getImpliedVolatility(double strike_) const
    {
        return 0;
    }

	virtual double getRiskCurveSlopeDeriv(double strike) const { return 0; }
	virtual void setParameters(std::string parameters_) = 0;
	virtual std::string getParameters() const = 0;

	bool shouldAutoFitCurve() const { return _shouldAutoFitCurve; }
	bool refitRequested() const { return _refitRequested; }
	bool isFutureReferencePriceFixed() const { return _isFutureReferencePriceFixed; }
	bool isApplied() const { return _isApplied; }

	virtual void setMinSigma(double minSigma_) { _minSigma = minSigma_; }
	virtual void setMaxSigma(double maxSigma_) { _maxSigma = maxSigma_; }
	virtual void setMinSpot(double minSpot_) { _minSpot = minSpot_; }
	virtual void setMaxSpot(double maxSpot_) { _maxSpot = maxSpot_; }

	void setLastFitTime(std::chrono::system_clock::time_point lastFitTime_) { _lastFitTime = lastFitTime_; }
	virtual void setFutureReferencePrice(double price_) { _futureReferencePrice = price_; }
	void setIsFutureReferencePriceFixed(bool fixed_) { _isFutureReferencePriceFixed = fixed_; }
	
	void setIsApplied(bool applied_) { _isApplied = applied_; }
	void setShouldAutoFitCurve(bool fit_) { _shouldAutoFitCurve = fit_; }
	void setRefitRequested(bool refit_) { _refitRequested = refit_; }
	void apply() { _isApplied = true; }
	void unapply() { _isApplied = false; }

	virtual DatabaseVolatilityCurve toDatabaseCurve() const;
	std::string toString() const;

	// 权益新增接口
    void saveParameters()
    {
        _parameterStrOld = getParameters();
    }

	bool excluded(double strike_)
    {
        return _excludedStrikes.find(strike_) != _excludedStrikes.end();
    }

	bool shouldAutoFitOffset() const { return _shouldAutoFitOffset; }
	void setLastPublishTime(std::chrono::system_clock::time_point lastPublishTime_) { _lastPublishTime = lastPublishTime_; }
	void setShouldAutoFitOffset(bool fit_) { _shouldAutoFitOffset = fit_; }

    void updateForwardPrice();
    bool volPanicValid();

protected:

	std::string                 _name;
	CurveTypeId                 _curveTypeId = CURVE_TYPE_UNINITIALIZED;

	// 以下可通过GUI更改
	CopyableAtomic<double>         _futureReferencePrice{0}; // 参考权益附初始值0
	// 权益新增 迁移过来 是给svicurve使用的
    std::atomic<double>         _atmPrice{0};

	CopyableAtomic<double>         _minSigma;
	CopyableAtomic<double>         _maxSigma;
	CopyableAtomic<double>         _minSpot;
	CopyableAtomic<double>         _maxSpot;

	std::unordered_set<double> _excludedStrikes;

	std::chrono::system_clock::time_point       _lastFitTime;

	// 权益新增
	std::chrono::steady_clock::time_point       _lastParamDumpTime;
	
	std::chrono::system_clock::time_point       _lastPublishTime;

	std::vector<FitData>                    _fitInputData;

	CopyableAtomic<bool> _shouldAutoFitCurve = false;
	CopyableAtomic<bool> _isFutureReferencePriceFixed;   // true表示GUI端手动设置
	CopyableAtomic<bool> _isApplied = false;
	CopyableAtomic<bool> _refitRequested = false;
	CopyableAtomic<bool> _isDeleted = false;

    double _swimmingSkewRate = 1;
	// 权益新增
    std::string _parameterStrOld;

	log4cplus::Logger _logger;
	CopyableAtomic<bool> _shouldAutoFitOffset = false;

	//dev新增
    Expiry* _pExpiry = nullptr;
    bool _fitPendingConfirm = false;
	std::string _autoFitError{""};
	//dev新增end

	// 从svi迁移到这
	double _forwardPrice = NAN;
	// 从svi迁移到这 end
};
