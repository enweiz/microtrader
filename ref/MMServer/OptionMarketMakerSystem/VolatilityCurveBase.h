/*************************************************************************
	> File Name: OptionMarketMakerSystem/VolatilityCurveBase.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 21 Aug 2018 01:42:25 PM CST
 ************************************************************************/
#pragma once
#include <string>
#include <chrono>

#include "datatypes.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

enum class FittingResult
{
    Failed,
    Good,
    Trivial,
    Bad,
};

struct DatabaseVolatilityCurve;

struct StrikeMultiplierCompare
{
    bool operator()(Instrument* lhs_, Instrument* rhs_) const
    {
        return lhs_->strike < rhs_->strike || lhs_->instrumentMultiplier < rhs_->instrumentMultiplier;
    }
};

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
    VolatilityCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_);
	virtual ~VolatilityCurveBase() = default;

    std::string getName() const { return _name; }
    CurveTypeId getCurveTypeId() const { return _curveTypeId; }
    std::string getUnderlyingId() const { return _underlyingId; }
    ExchangeId getExchangeId() const { return _exchangeId; }
    ExpiryDateType getExpDate() const { return _expDate; }

    double getFutureReferencePrice() const { return _futureReferencePrice; }
    double getMinSigma() const { return _minSigma; }
    double getMaxSigma() const { return _maxSigma; }
    double getMinSpot() const {return _minSpot; }
    double getMaxSpot() const {return _maxSpot; }
    virtual bool isJustFitted() const;

    virtual FittingResult fitOffset();
    virtual FittingResult fitCurve() = 0;
    virtual void fillInputData();

    virtual double getFitValue(double S, CallPutType callPut_ = CALL) const = 0;
    virtual void setParameters(std::string parameters_) = 0;
    virtual std::string getParameters() const = 0;
    virtual void insertInstrument(Instrument* pInstrument_);

    bool shouldAutoFitCurve() const {return _shouldAutoFitCurve; }
    bool shouldAutoFitOffset() const {return _shouldAutoFitOffset; }
    bool isFutureReferencePriceFixed() const { return _isFutureReferencePriceFixed; }
    bool isApplied() const { return _isApplied; }

    void setMinSigma(double minSigma_) { _minSigma = minSigma_; }
    void setMaxSigma(double maxSigma_) { _maxSigma = maxSigma_; }
    void setMinSpot(double minSpot_) { _minSpot = minSpot_; }
    void setMaxSpot(double maxSpot_) { _maxSpot = maxSpot_; }
    void setLastFitTime(std::chrono::system_clock::time_point lastFitTime_) { _lastFitTime = lastFitTime_; }
    void setLastPublishTime(std::chrono::system_clock::time_point lastPublishTime_) { _lastPublishTime = lastPublishTime_; }
    void setFutureReferencePrice(double price_) { _futureReferencePrice = price_; }
    void setIsFutureReferencePriceFixed(bool fixed_) { _isFutureReferencePriceFixed = fixed_; }
    void setIsApplied(bool applied_) { _isApplied = applied_; }
    void setShouldAutoFitCurve(bool fit_) { _shouldAutoFitCurve = fit_; }
    void setShouldAutoFitOffset(bool fit_) { _shouldAutoFitOffset = fit_; }
    void apply() {_isApplied = true; }
    void unapply() { _isApplied = false; }

    virtual DatabaseVolatilityCurve toDatabaseCurve() const;
    std::string toString() const;

protected:
    virtual void setBaseOffset(double S);

protected:
    std::string                 _name;
    CurveTypeId                 _curveTypeId = CURVE_TYPE_UNINITIALIZED;
    // 以下三个组合唯一决定Curve
    ExchangeId                  _exchangeId;
    std::string                 _underlyingId;
    ExpiryDateType              _expDate;

    // 以下可通过GUI更改
    std::atomic<double>         _futureReferencePrice;
    std::atomic<double>         _minSigma;
    std::atomic<double>         _maxSigma;
    std::atomic<double>         _minSpot;
    std::atomic<double>         _maxSpot;
    std::chrono::system_clock::time_point       _lastFitTime;
    std::chrono::system_clock::time_point       _lastPublishTime;

    std::vector<FitData>                    _fitInputData;
    std::set<Instrument*, StrikeMultiplierCompare>    _callInstruments;
    std::set<Instrument*, StrikeMultiplierCompare>    _putInstruments;

    CopyableAtomic<bool> _shouldAutoFitCurve = false;
    CopyableAtomic<bool> _shouldAutoFitOffset = false;
    CopyableAtomic<bool> _isFutureReferencePriceFixed;   // true表示GUI端手动设置
    CopyableAtomic<bool> _isApplied = false;
    CopyableAtomic<bool> _refitRequested = false;

    log4cplus::Logger _logger;
};
