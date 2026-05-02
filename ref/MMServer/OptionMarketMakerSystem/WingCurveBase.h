#pragma once
/*************************************************************************
	> File Name: OptionMarketMakerSystem/WingCurveBase.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/

#include "AverageOffsetCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>

class WingCurveBase : virtual public VolatilityCurveBase
{
public:
    WingCurveBase(DatabaseVolatilityCurve databaseCurve_);
    WingCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_);

    FittingResult fitCurve() override;

    double getFitValue(double strike, CallPutType callPut = CALL) const override;
    void setParameters(std::string parameters_) override;
    std::string getParameters() const override;

protected:
    static const MKL_INT MINIMUM_NUM_OF_FITTING_POINTS = 3;
    static const MKL_INT NUM_OF_WING_MODEL_PARAMETERS_TO_SOLVE = 6;
    static const std::array<std::string, 6> parameterNames;
    static USRFCNXD _modelFunction;
    const double MKL_STOP_ITERATION_EPSILON = 1e-5;

    double _parametersToSolve[NUM_OF_WING_MODEL_PARAMETERS_TO_SOLVE] = {};//vc, sc, pc, cc, kdown, kup
    double& _vc = _parametersToSolve[0];
    double& _sc = _parametersToSolve[1];
    double& _pc = _parametersToSolve[2];
    double& _cc = _parametersToSolve[3];
    double& _kdown = _parametersToSolve[4];
    double& _kup = _parametersToSolve[5];
    double _dc = -0.1;
    double _uc = 0.1;
    double _dsm = 0.5;
    double _usm = 0.5;
    MKL_INT _maxIterations = 1000;           // iter1 - maximum number of iterations
    MKL_INT _trialStepMaxIterations = 100;            // iter2 - maximum number of iterations of calculation of trial-step 
    double _initialTrustRegion = 100;                // initial step bound 
};
