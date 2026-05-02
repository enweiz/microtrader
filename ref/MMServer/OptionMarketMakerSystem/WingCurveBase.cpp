/*************************************************************************
	> File Name: OptionMarketMakerSystem/WingCurveBase.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "WingCurveBase.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"

using namespace std;

WingCurveBase::WingCurveBase(DatabaseVolatilityCurve databaseVolCurve_):
	VolatilityCurveBase(databaseVolCurve_)
{
    setParameters(databaseVolCurve_.parameters);
}

WingCurveBase::WingCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, curveTypeId_)
{
}

const std::array<std::string, 6> WingCurveBase::parameterNames = { "vc", "sc", "pc", "cc", "kup", "kdown" };

USRFCNXD WingCurveBase::_modelFunction = [](MKL_INT * numY_, MKL_INT * numX_, double *arg_, double *output_, void *pCurve_)
{
    WingCurveBase *pCurve = static_cast<WingCurveBase*>(pCurve_);
    double sumOfVega = 0.0;
    auto& fitData = pCurve->_fitInputData;
    for (MKL_INT i = 0; i < *numY_; i++)
    {
        double lnX = log(fitData[i].strike / pCurve->_futureReferencePrice);
        if ((lnX <= 0.0) && (lnX > pCurve->_dc))
            output_[i] = arg_[0] + arg_[1] * (lnX) + arg_[2] * (lnX) * (lnX);
        else if ((lnX > 0.0) && (lnX <= pCurve->_uc))
            output_[i] = arg_[0] + arg_[1] * (lnX) + arg_[3] * (lnX) * (lnX);
        else if ((lnX < pCurve->_dc) && (lnX > pCurve->_dc * (1.0 + pCurve->_dsm)))
            output_[i] = arg_[0] - (1.0 + 1.0 / pCurve->_dsm) * arg_[2] * pCurve->_dc * pCurve->_dc - (arg_[1] - arg_[4]) * pCurve->_dc / (2.0 * pCurve->_dsm)
                + ((1.0 + 1.0 / pCurve->_dsm) * (2.0 * arg_[2] * pCurve->_dc + arg_[1]) - arg_[4] / pCurve->_dsm)
                * (lnX) - (arg_[2] / pCurve->_dsm + (arg_[1] - arg_[4])
                        / (2.0 * pCurve->_dc * pCurve->_dsm)) * (lnX) * (lnX);
        else if (lnX <= pCurve->_dc * (1.0 + pCurve->_dsm))
            output_[i] = arg_[0] + pCurve->_dc * (2.0 + pCurve->_dsm) * (arg_[1] - arg_[4]) * 0.5
                + (1.0 + pCurve->_dsm) * arg_[2] * pCurve->_dc * pCurve->_dc + arg_[4] * (lnX);
        else if ((lnX > pCurve->_uc) && (lnX <= pCurve->_uc * (1.0 + pCurve->_usm)))
            output_[i] = arg_[0] - (1.0 + 1.0 / pCurve->_usm) * arg_[3] * pCurve->_uc * pCurve->_uc - (arg_[1] - arg_[5]) * pCurve->_uc / (2.0 * pCurve->_usm)
                + ((1.0 + 1.0 / pCurve->_usm) * (2.0 * arg_[3] * pCurve->_uc + arg_[1]) - arg_[5] / pCurve->_usm) * (lnX)
                - (arg_[3] / pCurve->_usm + (arg_[1] - arg_[5]) / (2.0 * pCurve->_uc * pCurve->_usm)) * (lnX) *(lnX);
        else if (lnX > pCurve->_uc * (1.0 + pCurve->_usm))
            output_[i] = arg_[0] + pCurve->_uc * (2.0 + pCurve->_usm) * (arg_[1] - arg_[5]) * 0.5
                + (1.0 + pCurve->_usm) * arg_[3] * pCurve->_uc * pCurve->_uc + arg_[5] * (lnX);
        output_[i] = (output_[i] - fitData[i].sigma) * (fitData[i].vega);// b * (f(arg_) - y)
        sumOfVega += fitData[i].vega;
    }
    for (MKL_INT i = 0; i < *numY_; i++) output_[i] /= sumOfVega;
};

FittingResult WingCurveBase::fitCurve() 
{
    double *pFittingValue = nullptr;
    double *pJacobiMatrix = nullptr;
    if (_futureReferencePrice == 0)
    {
        LOG4CPLUS_ERROR(_logger, "Future Reference Price is 0");
        return FittingResult::Failed;
    }
    try
    {
        auto fittingParameters = _parametersToSolve;
        // n - number of function variables
        // m - dimension of function value
        const MKL_INT nParameters = NUM_OF_WING_MODEL_PARAMETERS_TO_SOLVE;
        const MKL_INT nFittedValues = (MKL_INT)_fitInputData.size();

        int numOfValidWeights = 0;
        LOG4CPLUS_DEBUG(_logger, "开始拟合曲线" << _name);
        for (int index = 0; index < nFittedValues; index++)
        {
            if (_fitInputData[index].vega > EPSILON_FOR_EQUALITY_COMPARISON) numOfValidWeights++;
            LOG4CPLUS_DEBUG(_logger, "待拟合点#" << (index + 1) << "--->[strike:" << _fitInputData[index].strike << ", vega:" << _fitInputData[index].vega
                << ", sigma:" << _fitInputData[index].sigma << "]");
        }
        if (nFittedValues < MINIMUM_NUM_OF_FITTING_POINTS)
        {
            LOG4CPLUS_WARN(_logger, "Invalid num of fitting points");
            return FittingResult::Failed;
        }
        if (numOfValidWeights == 0)
        {
            LOG4CPLUS_WARN(_logger, "Invalid num of positive weighted points!");
            return FittingResult::Failed;
        }
        /*
        if (nFittedValues < nParameters)
        {
             for (int index = 0; index < nFittedValues; index++)
             {
                 if (abs(_fitInputData[index].strike) < EPSILON_FOR_EQUALITY_COMPARISON)
                 {
                    fittingParameters[0] = _fitInputData[index].sigma; 
                    fittingParameters[1] = 0;
                    fittingParameters[2] = 0;
                    fittingParameters[3] = 0;
                    fittingParameters[4] = 0;
                    fittingParameters[5] = 0;
                    LOG4CPLUS_WARN(_logger, "WingModel" << _name << "拟合完成，拟合点不足，用直线替代");
                    for (int index = 0; index < nParameters; index++)
                    {
                        LOG4CPLUS_DEBUG(_logger, parameterNames[index] << "-->" << fittingParameters[index]);
                    }
                    return FittingResult::FITTING_FINISHED_WITH_TRIVIAL_RESULT;
                 }
             }
        }
        */
        //{1.0e-5,,1.0e-5,1.0e-5,1.0e-5,1.0e-5,1.0e-5 };  // precisions for stop-criteria (see manual for more details)
        double stopPrecisions[6]; 
        fill_n(stopPrecisions, 6, MKL_STOP_ITERATION_EPSILON); 
        double jacobiPrecision = EPSILON_FOR_COMPUTATION_ACCURACY;        // precision of the Jacobian matrix calculation 

        // reverse communication interface parameter 
        MKL_INT solvingFeedback;      // reverse communication interface variable
        // controls of rci cycle 
        MKL_INT nIterations;
        MKL_INT numOfStopCriterion;
        double initialResiduals;
        double finalResiduals;
        _TRNSP_HANDLE_t solverHandle;
        MKL_INT parameterCheckInfo[4];

        LOG4CPLUS_DEBUG(_logger, "开始分配计算内存空间...nFittedValues=" << nFittedValues <<", nParameters=" << nParameters);
        pFittingValue = (double *)mkl_malloc(sizeof(double) * nFittedValues, 64);
        if (pFittingValue == nullptr)
            throw "Allocate pFittingValue failed. nFittedValues=" + to_string(nFittedValues);
        pJacobiMatrix = (double *)mkl_malloc(sizeof(double) * nFittedValues * nParameters, 64);
        if (pJacobiMatrix == NULL)
            throw "Allocate jacobiMatrix failed.";
        //被拟合参数x（即para）的初值使用现有值，不置零
        LOG4CPLUS_DEBUG(_logger, "分配计算内存空间成功.\n开始初始化计算内存空间...");
        fill_n(pFittingValue, nFittedValues, 0);
        fill_n(pJacobiMatrix, nFittedValues * nParameters, 0);
        LOG4CPLUS_DEBUG(_logger, "初始化计算内存空间成功.\n开始初始化计算参数...");
        auto result = dtrnlsp_init(&solverHandle, &nParameters, &nFittedValues, fittingParameters, stopPrecisions,
            &_maxIterations, &_trialStepMaxIterations, &_initialTrustRegion);
        if (result != TR_SUCCESS)
        {
            // Release internal Intel(R) MKL memory that might be used for computations.        
            // NOTE: It is important to call the routine below to avoid memory leaks   
            // unless you disable Intel(R) MKL Memory Manager                                   
            if (result == TR_INVALID_OPTION)
                throw "TR_INVALID_OPTION";
            else if(result == TR_OUT_OF_MEMORY)
                throw "TR_OUT_OF_MEMORY";
        }
        // Checks the correctness of handle and arrays containing Jacobian matrix,
        // objective function, lower and upper bounds, and stopping criteria. 
        result = dtrnlsp_check(&solverHandle, &nParameters, &nFittedValues, pJacobiMatrix, pFittingValue, stopPrecisions, parameterCheckInfo);
        if (result != TR_SUCCESS)
        {
            // Release internal Intel(R) MKL memory that might be used for computations.        
            // NOTE: It is important to call the routine below to avoid memory leaks   
            // unless you disable Intel(R) MKL Memory Manager                                   
            throw "dtrnlsp_check failed";
        }
        else
        {
            if (parameterCheckInfo[0])
                throw "Invalid solverHandle";
            else if (parameterCheckInfo[1])
                throw "Invalid jacobi matrix";
            else if (parameterCheckInfo[2])
                throw "Invalid fitting value";
            else if (parameterCheckInfo[3])
                throw "Invalid stop precision";
        }
        LOG4CPLUS_DEBUG(_logger, "初始化计算参数成功.\n开始迭代计算...");
        solvingFeedback = 0;
        bool solvingFinished = 0;
        while (solvingFinished == false)
        {
            // call tr solver
            // handle               in/out: tr solver handle
            // pFittingValue         in:     vector
            // pJacobiMatrix         in:     jacobi matrix
            // RCI_request in/out:  return number which denote next step for performing 
            if (dtrnlsp_solve(&solverHandle, pFittingValue, pJacobiMatrix, &solvingFeedback) != TR_SUCCESS)
            {
                // Release internal Intel(R) MKL memory that might be used for computations.        
                // NOTE: It is important to call the routine below to avoid memory leaks   
                // unless you disable Intel(R) MKL Memory Manager                                   
                throw "dtrnlsp_solve failed";
            }
            // according with rci_request value we do next step 
            if (solvingFeedback == -1 ||
                    solvingFeedback == -2 ||
                    solvingFeedback == -3 ||
                    solvingFeedback == -4 || solvingFeedback == -5 || solvingFeedback == -6)
                solvingFinished = true;
            else if (solvingFeedback == 1)
            {
                // reWingModelPricer function value
                // m            in:     dimension of function value
                // n            in:     number of function variables
                // x            in:     solution vector
                // pFittingValue    out:    function value f(x) 
                _modelFunction((int *)&nFittedValues, (int *)&nParameters, fittingParameters, pFittingValue, this);
            }
            else if (solvingFeedback == 2)
            {
                if (djacobix(_modelFunction, &nParameters, &nFittedValues, pJacobiMatrix, fittingParameters, &jacobiPrecision, this) != TR_SUCCESS)
                {
                    // Release internal Intel(R) MKL memory that might be used for computations.        
                    // NOTE: It is important to call the routine below to avoid memory leaks   
                    // unless you disable Intel(R) MKL Memory Manager                                   
                    throw "Get jacobi matrix failed";
                }
            }
        }
        LOG4CPLUS_DEBUG(_logger, "迭代计算成功.\n开始获取计算结果...");
        if (dtrnlsp_get(&solverHandle, &nIterations, &numOfStopCriterion, &initialResiduals, &finalResiduals) != TR_SUCCESS)
        {
            // unless you disable Intel(R) MKL Memory Manager                                   
            throw "dtrnlsp_get failed";
        }
        LOG4CPLUS_DEBUG(_logger, "获取计算结果成功.\n开始清理计算内存空间...");
        // free handle memory 
        if (dtrnlsp_delete(&solverHandle) != TR_SUCCESS)
        {
            // if function does not complete solvingFinishedly then print error message 
            //resultcode = DTRNLSP_DELETE;
            //printf("| error in dtrnlsp_delete\n");
            // Release internal Intel(R) MKL memory that might be used for computations.        
            // NOTE: It is important to call the routine below to avoid memory leaks   
            // unless you disable Intel(R) MKL Memory Manager                                   
            throw "dtrnlsp_delete failed";
        }
        LOG4CPLUS_DEBUG(_logger, "清理计算内存空间成功.");
        // if final residual less then required precision then print pass 
        if (finalResiduals < EPSILON_FOR_ITERATION_CONVERGENCE)
        {
            LOG4CPLUS_INFO(_logger, "WingModel" << _name  << "拟合完成，拟合误差[" << finalResiduals << "]在阈值范围内！");
            return FittingResult::Good;
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "WingModel" << _name << "拟合完成，拟合误差[" << finalResiduals << "]超过阈值范围！");
            for (int index = 0; index < nParameters; index++)
            {
                LOG4CPLUS_DEBUG(_logger, parameterNames[index] << "-->" << fittingParameters[index]);
            }
            return FittingResult::Bad;
        }
    }
    catch (const std::exception &e)
    {
        MKL_Free_Buffers();
        mkl_free(pJacobiMatrix);
        mkl_free(pFittingValue);
        LOG4CPLUS_ERROR(_logger, "拟合波动率曲线(" << _name  << ")失败！原因：" << e.what());
        return FittingResult::Failed;
    }
    catch (const char *e)
    {
        MKL_Free_Buffers();
        mkl_free(pJacobiMatrix);
        mkl_free(pFittingValue);
        LOG4CPLUS_ERROR(_logger, "拟合波动率曲线(" << _name  << ")失败! 错误消息：" << e);
        return FittingResult::Failed;
    }
    catch(InternalErrorCode e)
    {
        MKL_Free_Buffers();
        mkl_free(pJacobiMatrix);
        mkl_free(pFittingValue);
        LOG4CPLUS_ERROR(_logger, "拟合波动率曲线(" << _name  << ")失败！错误代码：" << std::hex << (int)e);
        return FittingResult::Failed;
    }
    catch (...)
    {
        MKL_Free_Buffers();
        mkl_free(pJacobiMatrix);
        mkl_free(pFittingValue);
        LOG4CPLUS_ERROR(_logger, "拟合波动率曲线(" << _name  << "失败！");
        return FittingResult::Failed;
    }
}

double WingCurveBase::getFitValue(double strike, CallPutType callPut_) const 
{
    auto lnX = log(strike / _futureReferencePrice);
    if ((lnX <= 0.0) && (lnX > _dc))
        return _vc + _sc * lnX + _pc * lnX * lnX;
    else if ((lnX > 0.0) && (lnX <= _uc))
        return _vc + _sc * lnX + _cc * lnX * lnX;
    else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
        return _vc - (1.0 + 1.0 / _dsm) * _pc * _dc * _dc - (_sc - _kdown) * _dc / (2.0 * _dsm)
            + ((1.0 + 1.0 / _dsm) * (2.0 * _pc * _dc + _sc) - _kdown / _dsm) * lnX - (_pc / _dsm + (_sc - _kdown) / (2.0 * _dc * _dsm)) * lnX * lnX;
    else if (lnX <= _dc * (1.0 + _dsm))
        return _vc + _dc * (2.0 + _dsm) * (_sc - _kdown) * 0.5 + (1.0 + _dsm) * _pc * _dc * _dc + _kdown * lnX;
    else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
        return _vc - (1.0 + 1.0 / _usm) * _cc * _uc * _uc - (_sc - _kup) * _uc / (2.0 * _usm)
            + ((1.0 + 1.0 / _usm) * (2.0 * _cc * _uc + _sc) - _kup / _usm) * lnX - (_cc / _usm + (_sc - _kup) / (2.0 * _uc * _usm)) * lnX * lnX;
    else if (lnX > _uc * (1.0 + _usm))
        return _vc + _uc * (2.0 + _usm) * (_sc - _kup) * 0.5 + (1.0 + _usm) * _cc * _uc * _uc + _kup * lnX;
    return (numeric_limits<double>::min)();
}

void WingCurveBase::setParameters(std::string parameters_) 
{
    vector<string> params = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
    for (auto param : params)
    {
        vector<string> keyValuePair = split(param, INNER_LEVEL_3_DELIMINATOR);
        auto key = keyValuePair[0];
        if (key == "dc")
        {
            _dc = stod(keyValuePair[1]);
        }
        else if (key == "uc")
        {
            _uc = stod(keyValuePair[1]);
        }
        else if (key == "dsm")
        {
            _dsm = stod(keyValuePair[1]);
        }
        else if (key == "usm")
        {
            _usm = stod(keyValuePair[1]);
        }
        else if (key == "vc")
        {
            _vc = stod(keyValuePair[1]);
        }
        else if (key == "sc")
        {
            _sc = stod(keyValuePair[1]);
        }
        else if (key == "pc")
        {
            _pc = stod(keyValuePair[1]);
        }
        else if (key == "cc")
        {
            _cc = stod(keyValuePair[1]);
        }
        else if (key == "kdown")
        {
            _kdown = stod(keyValuePair[1]);
        }
        else if (key == "kup")
        {
            _kup = stod(keyValuePair[1]);
        }
    }
}

std::string WingCurveBase::getParameters() const 
{
    stringstream ss;
    ss << "dc" << INNER_LEVEL_3_DELIMINATOR << _dc << INNER_LEVEL_1_DELIMINATOR
        << "uc" << INNER_LEVEL_3_DELIMINATOR << _uc << INNER_LEVEL_1_DELIMINATOR
        << "dsm" << INNER_LEVEL_3_DELIMINATOR << _dsm << INNER_LEVEL_1_DELIMINATOR
        << "usm" << INNER_LEVEL_3_DELIMINATOR << _usm << INNER_LEVEL_1_DELIMINATOR
        << "vc" << INNER_LEVEL_3_DELIMINATOR << _vc << INNER_LEVEL_1_DELIMINATOR
        << "sc" << INNER_LEVEL_3_DELIMINATOR << _sc << INNER_LEVEL_1_DELIMINATOR
        << "pc" << INNER_LEVEL_3_DELIMINATOR << _pc << INNER_LEVEL_1_DELIMINATOR
        << "cc" << INNER_LEVEL_3_DELIMINATOR << _cc << INNER_LEVEL_1_DELIMINATOR
        << "kdown" << INNER_LEVEL_3_DELIMINATOR << _kdown << INNER_LEVEL_1_DELIMINATOR
        << "kup" << INNER_LEVEL_3_DELIMINATOR << _kup;
    return ss.str();
}
