/*************************************************************************
	> File Name: OptionMarketMakerSystem/SviCurve.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "SviCurve.h"
#include "OptionPricingUtility.h"
#include "optimizer.h"
#include "nelder_mead.h"
#include "VolatilityService.h"

using namespace std;
using namespace date;

SviCurve::SviCurve(DatabaseVolatilityCurve databaseVolCurve_):
	VolatilityCurveBase(databaseVolCurve_)
{
    std::string log_name = "SviCurve_";
    log_name += databaseVolCurve_.name;
    if (!log4cplus::Logger::exists(log_name))
    {
        initializeLogger(log_name, 200 * (1 << 20), CURVE_LOG_NUM);
    }
    _logger = log4cplus::Logger::getInstance(log_name);
    // 级别控制
    _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);

    // 曲线修改
    if (_useRestrainCurve)
    {
        pRefCurve = make_shared<RestrainedMarketImpliedCurve>(databaseVolCurve_);
    }
    // 曲线修改end

    setParameters(databaseVolCurve_.parameters);
    
    updateForwardPrice();
}

SviCurve::SviCurve(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, pExpiry_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_SVI)
{
    std::string log_name = "SviCurve_";
    log_name += name_;
    if (!log4cplus::Logger::exists(log_name))
    {
        initializeLogger(log_name, 200 * (1 << 20), CURVE_LOG_NUM);
    }
    _logger = log4cplus::Logger::getInstance(log_name);
    // 级别控制
    _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);

    // 曲线修改
    if (_useRestrainCurve)
    {
        pRefCurve = make_shared<RestrainedMarketImpliedCurve>(name_, pExpiry_, minSigma_, maxSigma_, minSpot_, maxSpot_);
    }
    // 曲线修改end
    updateForwardPrice();
}

void SviCurve::fillInputData()
{
    if (_pExpiry->instrumentPairByStrike.empty())
    {
        LOG4CPLUS_ERROR(_logger, "不拟合曲线！因为没有数据！");
        return;
    }
    fillSviInputData();

    // 曲线修改
    if (_useRestrainCurve && pRefCurve)
    {
        pRefCurve->fillInputData();
    }
    // 曲线修改end
}

FittingResult SviCurve::fitCurve()
{
    if (_autoFitVC)
    {
        // 曲线修改
        if (_useRestrainCurve && pRefCurve)
        {
            // 使用参考曲线进行拟合
            FittingResult result = pRefCurve->fitCurve();
            if (result == FittingResult::Good)
            {
                _success_flag = true;
                _vc = pRefCurve->getVc();
                _sc = pRefCurve->getSc();
                // 是否需要刷新数据库 待定
                // DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve->toDatabaseCurve());

                LOG4CPLUS_INFO(_logger, "CurveName:" << _name
                 << " Success Fit Result: _vc=" << _vc
                  << ", _sc=" << _sc
                   << ", _relativeChangeLimit=" << _relativeChangeLimit);

                // 需要加入超出限制的判断逻辑
            }
            else
            {
                _success_flag = false;
                if (result == FittingResult::Bad)
                {
                    LOG4CPLUS_INFO(_logger, "拟合" << _name << "结束，但结果不收敛！");
                }
                else if (result == FittingResult::Trivial)
                {
                    LOG4CPLUS_INFO(_logger, "拟合" << _name << "结束，但拟合点不足，用直线替代！");
                }
                if (result == FittingResult::Failed)
                {
                    LOG4CPLUS_ERROR(_logger, "拟合" << _name << "失败！");
                }
            }

            _residualError = pRefCurve->getResidualError();
        }
        // 曲线修改 end
        else
        {
            fitRiskCurve();
        }
    }
    optimize();
    return FittingResult::Good;
}

void SviCurve::fitRiskCurve() 
{
	if (_sviFitInputData.empty())
	{
		return;
	}

	auto cmpStrike = [](const SviFitInputData &a, const SviFitInputData &b)
	{
		return a.strike <= b.strike;
	};
	sort(_sviFitInputData.begin(), _sviFitInputData.end(), cmpStrike);

	double vcNew = _vc;
	if (_forwardPrice <= _sviFitInputData.begin()->strike)
	{
		vcNew = _sviFitInputData.begin()->fairVol;
	}
	else if (_forwardPrice >= _sviFitInputData.rbegin()->strike)
	{
		vcNew = _sviFitInputData.rbegin()->fairVol;
	}
	else
	{
		for (auto it = _sviFitInputData.begin(); it != _sviFitInputData.end() - 1; ++it)
		{
			auto nextIt = it + 1;
			if (it->strike <= _forwardPrice && nextIt->strike > _forwardPrice)
			{
				vector<vector<SviFitInputData>::iterator> validData;
				validData.push_back(it);
				validData.push_back(it + 1);
				if (it + 2 != _sviFitInputData.end())
				{
					validData.push_back(it + 2);
				}
				if (it != _sviFitInputData.begin())
				{
					validData.push_back(it - 1);
				}
				double sumOfVegaSquare = 0.0;
				double sumOfVegaWeightedResidual = 0.0;
                int numOfValidStrikes = 0;
				for (auto validIt : validData)
				{
                    double vegaSquare = validIt->vega * validIt->vega;
                    sumOfVegaSquare += vegaSquare;
                    auto theoVol = getWingFitValue(validIt->strike);
                    sumOfVegaWeightedResidual += vegaSquare * (validIt->fairVol - theoVol);
                    ++numOfValidStrikes;
                    LOG4CPLUS_INFO(_logger, "CurveName:" << _name
                            << " Fitting Candidate: strike=" << validIt->strike
                            << ", vol=" << validIt->fairVol
                            << ", theoVol=" << theoVol
                            << ", vega=" << validIt->vega);
				}
                if (numOfValidStrikes < 3)
                {
                    LOG4CPLUS_INFO(_logger, "Insufficient valid strikes[" << numOfValidStrikes << "]");
                    return;
                }
				if (sumOfVegaSquare <= EPSILON_FOR_EQUALITY_COMPARISON)
				{
					return;
				}
				double deltavc = sumOfVegaWeightedResidual / sumOfVegaSquare;
				vcNew = _vc + deltavc;
			}
		}
	}
	if (vcNew <= _vc * (1 + _relativeChangeLimit) && vcNew >= _vc / (1 + _relativeChangeLimit))
	{
		_vc = vcNew;
		LOG4CPLUS_INFO(_logger, "CurveName:" << _name
			<< " Success Fit Result: vcNew=" << vcNew
			<< ", _vc=" << _vc
			<< ", _relativeChangeLimit=" << _relativeChangeLimit);
	}
}

double SviCurve::getFitValue(double strike_, CallPutType callPut_) const
{
    double sviVol = getY(_currentParam, strike_);

    // 曲线修改
    double riskVol = NAN;
    // 如果使用嵌套曲线 那么从嵌套曲线取值
    if (_useRestrainCurve  && pRefCurve)
    {
        riskVol = pRefCurve->getFitValue(strike_);
    }
    else
    {
        riskVol = getWingFitValue(strike_);
    }

    // 曲线修改 end
    if (_rigidity == 1)
    {
        return riskVol;
    }

    if (_rigidity == 0)
    {
        return sviVol;
    }

    return riskVol * _rigidity + sviVol * (1- _rigidity);
}

double SviCurve::getFitValueWithPenalty(PriceType strike_) const
{
    auto sviParam = _currentParam;
    sviParam.atmVol += _atmPenalty;
    sviParam.skew += _skewPenalty;
    sviParam.convex += _convexPenalty;
    sviParam.pslope += _pslopePenalty;
    sviParam.cslope += _cslopePenalty;

    double sviVol = getY(sviParam, strike_);

    // 曲线修改
    double riskVol = NAN;
    // 如果使用嵌套曲线 那么从嵌套曲线取值
    if (_useRestrainCurve && pRefCurve)
    {
        riskVol = pRefCurve->getFitValue(strike_);
    }
    else
    {
        riskVol = getWingFitValue(strike_);
    }

    // 曲线修改 end
    
    return riskVol * _rigidity + sviVol * (1- _rigidity);
}

double SviCurve::getWingFitValue(double strike, CallPutType callPut_) const
{
    auto lnX = log(strike / _forwardPrice);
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
    return NAN;
}

double SviCurve::getRiskCurveSlopeDeriv(double strike) const 
{
    auto lnX = log(strike / _forwardPrice);
    if ((lnX <= _uc) && (lnX > _dc))
        return lnX;
    else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
        return -_dc / (2.0 * _dsm) + (1.0 + 1.0 / _dsm) * lnX - 1 / (2.0 * _dc * _dsm) * lnX * lnX;
    else if (lnX <= _dc * (1.0 + _dsm))
        return _dc * (2.0 + _dsm) * 0.5;
    else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
        return -_uc / (2.0 * _usm) + (1.0 + 1.0 / _usm) * lnX - 1 / (2.0 * _uc * _usm) * lnX * lnX;
    else if (lnX > _uc * (1.0 + _usm))
        return _uc * (2.0 + _usm) * 0.5;
    return (numeric_limits<double>::min)();
}

void SviCurve::setParameters(std::string parameters_) 
{
    // 曲线修改
    if (_useRestrainCurve && pRefCurve)
    {
        pRefCurve->setParameters(parameters_);
    }
    // 曲线修改end

    vector<string> params = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
    for (auto param : params)
    {
        vector<string> keyValuePair = split(param, INNER_LEVEL_3_DELIMINATOR);
        try
        {
            auto key = keyValuePair[0];
            double value = 0;
            // 曲线名字类型是字符串
            if (key != "fcn")
                value = stod(keyValuePair[1]);

            if (key == "baseVolBand")
            {
                _baseVolatilityBand = value;
            }
            else if (key == "volBandSlope")
            {
                _volatilityBandSlope = value;
            }
            else if (key == "dc")
            {
                _dc = value;
            }
            else if (key == "uc")
            {
                _uc = value;
            }
            else if (key == "dsm")
            {
                _dsm = value;
            }
            else if (key == "usm")
            {
                _usm = value;
            }
            else if (key == "vc")
            {
                _vc = value;
            }
            else if (key == "sc")
            {
                _sc = value;
            }
            else if (key == "pc")
            {
                _pc = value;
            }
            else if (key == "cc")
            {
                _cc = value;
            }
            else if (key == "kdown")
            {
                _kdown = value;
            }
            else if (key == "kup")
            {
                _kup = value;
            }
            else if (key == "relativeChangeLimit")
            {
                // RestrainedMarketImpliedCurve中的参数是 relativeVCChangeLimit
                _relativeChangeLimit = value;
            }
            // 曲线修改
            else if (key == "bandWidth")
            {
                if (value >= 0.0)
                {
                    _bandWidth = value;
                }
            }
            // follow功能
            else if (key == "iaf") // 是否follow曲线
            {
                _isAutoFollow = value;
            }
            else if (key == "fr") // follow比例
            {
                _followRate = value;
            }
            else if (key == "volChgEqsilon") // vol变化阈值
            {
                _volChgEqsilon = value;
            }
            else if (key == "fcn") // follow曲线的名字
            {
                if (keyValuePair.size() < 2) {
                    _followedCurveName = "";
                }
                else {
                    _followedCurveName = keyValuePair[1];
                }
            }
            // follow功能 end
            else if (key == "relativeSCChangeLimit")
            {
                if (value >= 0.0)
                {
                    _relativeSCChangeLimit = value;
                }
            }
            else if (key == "volatilitySpreadThreshold")
            {
                _volatilitySpreadThreshold = value;
            }
            // 曲线修改end
            else if (key == "swimmingSkewRate")
            {
                _swimmingSkewRate = value;
            }
            else if (key == "rigidity")
            {
                _rigidity = value;
            }
            else if (key == "autoFitVC")
            {
                _autoFitVC = stoi(keyValuePair[1]);
            }
            else if (key == "startD")
            {
                _fitDeltaStart = value;
            }
            else if (key == "endD")
            {
                _fitDeltaEnd = value;
            }
            else if (key == "startITM")
            {
                _itmFitDeltaStart = value;
            }
            else if (key == "endITM")
            {
                _itmFitDeltaEnd = value;
            }
            else if (key == "validVolSpd")
            {
                _validVolSpread = value;
            }
            else if (key == "minInfo")
            {
                _minInfo = value;
            }
            else if (key == "maxInfo")
            {
                _maxInfo = value;
            }
            else if (key == "atmFric")
            {
                _atmVolFricMultiplier = value;
            }
            else if (key == "skewFric")
            {
                _skewFricMultiplier = value;
            }
            else if (key == "convexFric")
            {
                _convexFricMultiplier = value;
            }
            else if (key == "slopeFric")
            {
                _slopeFricMultiplier = value;
            }
            else if (key == "atmChgTol")
            {
                _atmVolChgTol = value;
            }
            else if (key == "skewChgTol")
            {
                _skewChgTol = value;
            }
            else if (key == "convexChgTol")
            {
                _convexChgTol = value;
            }
            else if (key == "slopeChgTol")
            {
                _slopeChgTol = value;
            }
            // dev 最新新增
            else if (key == "pricePercentChgTol")
            {
                _pricePercentChgTol = value;
            }
            // dev 最新新增 end
            else if (key == "currentAtmVol")
            {
                _currentParam.atmVol = value;
            }
            else if (key == "currentSkew")
            {
                _currentParam.skew = value;
            }
            else if (key == "currentConvex")
            {
                _currentParam.convex = value;
            }
            else if (key == "currentPslope")
            {
                _currentParam.pslope = value;
            }
            else if (key == "currentCslope")
            {
                _currentParam.cslope = value;
            }
            else if (key == "bestAtmVol")
            {
                _bestParam.atmVol = value;
            }
            else if (key == "bestSkew")
            {
                _bestParam.skew = value;
            }
            else if (key == "bestConvex")
            {
                _bestParam.convex = value;
            }
            else if (key == "bestPslope")
            {
                _bestParam.pslope = value;
            }
            else if (key == "bestCslope")
            {
                _bestParam.cslope = value;
            }
        }
        catch(exception const& e)
        {
            LOG4CPLUS_ERROR(_logger, "Parse param failed. Key:" << keyValuePair[0] << ", value:" << keyValuePair[1] << ", reason:" << e.what());
        }
    }
    
}

std::string SviCurve::getParameters() const 
{
    stringstream ss;
    ss << "baseVolBand" << INNER_LEVEL_3_DELIMINATOR << _baseVolatilityBand << INNER_LEVEL_1_DELIMINATOR
        << "volBandSlope" << INNER_LEVEL_3_DELIMINATOR << _volatilityBandSlope << INNER_LEVEL_1_DELIMINATOR
        << "dc" << INNER_LEVEL_3_DELIMINATOR << _dc << INNER_LEVEL_1_DELIMINATOR
        << "uc" << INNER_LEVEL_3_DELIMINATOR << _uc << INNER_LEVEL_1_DELIMINATOR
        << "dsm" << INNER_LEVEL_3_DELIMINATOR << _dsm << INNER_LEVEL_1_DELIMINATOR
        << "usm" << INNER_LEVEL_3_DELIMINATOR << _usm << INNER_LEVEL_1_DELIMINATOR
        << "vc" << INNER_LEVEL_3_DELIMINATOR << _vc << INNER_LEVEL_1_DELIMINATOR
        << "sc" << INNER_LEVEL_3_DELIMINATOR << _sc << INNER_LEVEL_1_DELIMINATOR
        << "pc" << INNER_LEVEL_3_DELIMINATOR << _pc << INNER_LEVEL_1_DELIMINATOR
        << "cc" << INNER_LEVEL_3_DELIMINATOR << _cc << INNER_LEVEL_1_DELIMINATOR
        << "kdown" << INNER_LEVEL_3_DELIMINATOR << _kdown << INNER_LEVEL_1_DELIMINATOR
        << "kup" << INNER_LEVEL_3_DELIMINATOR << _kup << INNER_LEVEL_1_DELIMINATOR
        << "relativeChangeLimit" << INNER_LEVEL_3_DELIMINATOR << _relativeChangeLimit << INNER_LEVEL_1_DELIMINATOR
        // 曲线修改
        << "relativeSCChangeLimit" << INNER_LEVEL_3_DELIMINATOR << _relativeSCChangeLimit << INNER_LEVEL_1_DELIMINATOR
		<< "bandWidth" << INNER_LEVEL_3_DELIMINATOR << _bandWidth << INNER_LEVEL_1_DELIMINATOR
        << "successFitFlag" << INNER_LEVEL_3_DELIMINATOR << (_success_flag && _shouldAutoFitCurve && !VolatilityService::getInstance().getDisableAutoFit()) << INNER_LEVEL_1_DELIMINATOR
		<< "volatilitySpreadThreshold" << INNER_LEVEL_3_DELIMINATOR << _volatilitySpreadThreshold << INNER_LEVEL_1_DELIMINATOR
		<< "residualError" << INNER_LEVEL_3_DELIMINATOR << _residualError << INNER_LEVEL_1_DELIMINATOR
        // 曲线修改end
        << "futureReference" << INNER_LEVEL_3_DELIMINATOR << _futureReferencePrice << INNER_LEVEL_1_DELIMINATOR
        << "swimmingSkewRate" << INNER_LEVEL_3_DELIMINATOR << _swimmingSkewRate << INNER_LEVEL_1_DELIMINATOR
        // follow功能
		<< "iaf" << INNER_LEVEL_3_DELIMINATOR << _isAutoFollow << INNER_LEVEL_1_DELIMINATOR
		<< "fr" << INNER_LEVEL_3_DELIMINATOR << _followRate << INNER_LEVEL_1_DELIMINATOR
		<< "fcn" << INNER_LEVEL_3_DELIMINATOR << _followedCurveName << INNER_LEVEL_1_DELIMINATOR
		<< "volChgEqsilon" << INNER_LEVEL_3_DELIMINATOR << _volChgEqsilon << INNER_LEVEL_1_DELIMINATOR
        // follow功能 end
        << "rigidity" << INNER_LEVEL_3_DELIMINATOR << _rigidity << INNER_LEVEL_1_DELIMINATOR
        << "autoFitVC" << INNER_LEVEL_3_DELIMINATOR << _autoFitVC << INNER_LEVEL_1_DELIMINATOR
        << "timeToExpiry" << INNER_LEVEL_3_DELIMINATOR << _pExpiry->timeToExpiry << INNER_LEVEL_1_DELIMINATOR
        << "startD" << INNER_LEVEL_3_DELIMINATOR << _fitDeltaStart << INNER_LEVEL_1_DELIMINATOR
        << "endD" << INNER_LEVEL_3_DELIMINATOR << _fitDeltaEnd << INNER_LEVEL_1_DELIMINATOR
        << "startITM" << INNER_LEVEL_3_DELIMINATOR << _itmFitDeltaStart << INNER_LEVEL_1_DELIMINATOR
        << "endITM" << INNER_LEVEL_3_DELIMINATOR << _itmFitDeltaEnd << INNER_LEVEL_1_DELIMINATOR
        << "validVolSpd" << INNER_LEVEL_3_DELIMINATOR << _validVolSpread << INNER_LEVEL_1_DELIMINATOR
        << "minInfo" << INNER_LEVEL_3_DELIMINATOR << _minInfo << INNER_LEVEL_1_DELIMINATOR
        << "maxInfo" << INNER_LEVEL_3_DELIMINATOR << _maxInfo << INNER_LEVEL_1_DELIMINATOR
        << "atmFric" << INNER_LEVEL_3_DELIMINATOR << _atmVolFricMultiplier << INNER_LEVEL_1_DELIMINATOR
        << "skewFric" << INNER_LEVEL_3_DELIMINATOR << _skewFricMultiplier << INNER_LEVEL_1_DELIMINATOR
        << "convexFric" << INNER_LEVEL_3_DELIMINATOR << _convexFricMultiplier << INNER_LEVEL_1_DELIMINATOR
        << "slopeFric" << INNER_LEVEL_3_DELIMINATOR << _slopeFricMultiplier << INNER_LEVEL_1_DELIMINATOR
        << "atmChgTol" << INNER_LEVEL_3_DELIMINATOR << _atmVolChgTol << INNER_LEVEL_1_DELIMINATOR
        << "skewChgTol" << INNER_LEVEL_3_DELIMINATOR << _skewChgTol << INNER_LEVEL_1_DELIMINATOR
        << "convexChgTol" << INNER_LEVEL_3_DELIMINATOR << _convexChgTol << INNER_LEVEL_1_DELIMINATOR
        << "slopeChgTol" << INNER_LEVEL_3_DELIMINATOR << _slopeChgTol << INNER_LEVEL_1_DELIMINATOR
        << "pricePercentChgTol" << INNER_LEVEL_3_DELIMINATOR << _pricePercentChgTol << INNER_LEVEL_1_DELIMINATOR
        << "currentAtmVol" << INNER_LEVEL_3_DELIMINATOR << _currentParam.atmVol << INNER_LEVEL_1_DELIMINATOR
        << "currentSkew" << INNER_LEVEL_3_DELIMINATOR << _currentParam.skew << INNER_LEVEL_1_DELIMINATOR
        << "currentConvex" << INNER_LEVEL_3_DELIMINATOR << _currentParam.convex << INNER_LEVEL_1_DELIMINATOR
        << "currentPslope" << INNER_LEVEL_3_DELIMINATOR << _currentParam.pslope << INNER_LEVEL_1_DELIMINATOR
        << "currentCslope" << INNER_LEVEL_3_DELIMINATOR << _currentParam.cslope << INNER_LEVEL_1_DELIMINATOR
        << "bestAtmVol" << INNER_LEVEL_3_DELIMINATOR << _bestParam.atmVol << INNER_LEVEL_1_DELIMINATOR
        << "bestSkew" << INNER_LEVEL_3_DELIMINATOR << _bestParam.skew << INNER_LEVEL_1_DELIMINATOR
        << "bestConvex" << INNER_LEVEL_3_DELIMINATOR << _bestParam.convex << INNER_LEVEL_1_DELIMINATOR
        << "bestPslope" << INNER_LEVEL_3_DELIMINATOR << _bestParam.pslope << INNER_LEVEL_1_DELIMINATOR
        << "bestCslope" << INNER_LEVEL_3_DELIMINATOR << _bestParam.cslope << INNER_LEVEL_1_DELIMINATOR
        << "atmPenalty" << INNER_LEVEL_3_DELIMINATOR << _atmPenalty << INNER_LEVEL_1_DELIMINATOR
        << "skewPenalty" << INNER_LEVEL_3_DELIMINATOR << _skewPenalty << INNER_LEVEL_1_DELIMINATOR
        << "convexPenalty" << INNER_LEVEL_3_DELIMINATOR << _convexPenalty << INNER_LEVEL_1_DELIMINATOR
        << "pslopePenalty" << INNER_LEVEL_3_DELIMINATOR << _pslopePenalty << INNER_LEVEL_1_DELIMINATOR
        << "cslopePenalty" << INNER_LEVEL_3_DELIMINATOR << _cslopePenalty << INNER_LEVEL_1_DELIMINATOR
        ;
    return ss.str();
}

void SviCurve::fillSviInputData()
{
    _sviFitInputData.clear();
    if (!isfinite(_pExpiry->theoreticalPrice))
    {
        return;
    }
    for (auto& [strike, insPair] : _pExpiry->instrumentPairByStrike)
    {
        auto pCall = insPair.pCall;
        auto pPut = insPair.pPut;

        // 过滤删除的合约和不参与拟合的合约
        if (pCall->isDeleted || pCall->excludedFromVolatilityFit
            || pPut->isDeleted || pPut->excludedFromVolatilityFit)
        {
            continue;
        }

        if (pCall && pPut)
        {
            SviFitInputData data;
            data.strike = strike;
            if (pCall->pExpiry->optionPricingModel == OptionPricingModel::AMERICAN)
            {
                if (pCall->vega < EPSILON_FOR_ITERATION_CONVERGENCE)
                {
                    data.vega = pPut->vega;
                }
                else
                {
                    data.vega = pCall->vega;
                }
            }
            else
            {
                data.vega = pCall->vega;
            }
            data.callDelta = pCall->delta;
            data.atmVolSensi = getAtmVolSensi(strike) * (data.vega);
            data.skewSensi = getSkewVolSensi(strike) * (data.vega);
            data.convexSensi = getConvexVolSensi(strike) * (data.vega);
            data.pslopeSensi = getPslopeVolSensi(strike) * (data.vega);
            data.cslopeSensi = getCslopeVolSensi(strike) * (data.vega);

            auto theoVol = getY(_currentParam, strike);

            double bidImpliedVol = -INFINITY;
            double askImpliedVol = INFINITY;

            if (pCall->delta < _itmFitDeltaStart)
            {
                if (isfinite(pCall->bidImpliedVolatility))
                {
                    bidImpliedVol = pCall->bidImpliedVolatility;
                }
                if (isfinite(pCall->askImpliedVolatility))
                {
                    askImpliedVol = pCall->askImpliedVolatility;
                }
            }
            else if (pCall->delta > _itmFitDeltaEnd)
            {
                if (isfinite(pPut->bidImpliedVolatility))
                {
                    bidImpliedVol = pPut->bidImpliedVolatility;
                }
                if (isfinite(pPut->askImpliedVolatility))
                {
                    askImpliedVol = pPut->askImpliedVolatility;
                }
            }
            else
            {
                double callBidVol = pCall->bidImpliedVolatility;
                double callAskVol = pCall->askImpliedVolatility;
                double putBidVol = pPut->bidImpliedVolatility;
                double putAskVol = pPut->askImpliedVolatility;
                if (isnan(callBidVol)) callBidVol = -INFINITY;
                if (isnan(callAskVol)) callAskVol = INFINITY;
                if (isnan(putBidVol)) putBidVol = -INFINITY;
                if (isnan(putAskVol)) putAskVol = INFINITY;
                std::array<double, 4> volArray;
                volArray[0] = callBidVol;
                volArray[1] = callAskVol;
                volArray[2] = putBidVol;
                volArray[3] = putAskVol;
                sort(volArray.begin(), volArray.end());
                bidImpliedVol = volArray[1];
                askImpliedVol = volArray[2];
            }
            if (askImpliedVol - bidImpliedVol < _validVolSpread)
            {
                data.fairVol = (bidImpliedVol + askImpliedVol) * 0.5;
                data.information = 1;
            }
            else 
            {
                auto lowerBound = bidImpliedVol + _validVolSpread * 0.25;
                auto upperBound = askImpliedVol - _validVolSpread * 0.25;
                data.fairVol = min(upperBound, max(lowerBound, theoVol));
                data.information = (data.fairVol != theoVol);
            }
            _sviFitInputData.push_back(data);
        }
    }
}
double SviCurve::marketConfidence()
{
    double totalW = 0;
    double validW = 0;
    for (auto const& inputData : _sviFitInputData)
    {
        totalW += inputData.vega;
        validW += inputData.vega * inputData.information;
    }
    double confidence = 1;
    if (totalW > 0) confidence = validW / totalW;
    if (confidence < _minInfo)
    {
        confidence = 0;
    }
    else if (confidence > _maxInfo)
    {
        confidence = 1;
    }
    else
    {
        confidence = (confidence - _minInfo) / (_maxInfo - _minInfo);
    }
    return confidence;
}

double SviCurve::errorFunction(SviParamQForm const& param_)
{
    double errorSum = 0;
    double T = _pExpiry->timeToExpiry;

    double maxAbsAtmVolSensi = 0;
    double maxAbsSkewSensi = 0;
    double maxAbsConvexSensi = 0;
    double maxAbsPslopeSensi = 0;
    double maxAbsCslopeSensi = 0;

    SviParamRawForm ret = convertQForm2Raw(_pExpiry->timeToExpiry, param_);
    if (isnan(ret.a) || isnan(ret.b) || isnan(ret.rho) || isnan(ret.m) || isnan(ret.sigma))
    {
        return INFINITY;
    }
    // svi迭代 end

    for (auto const& inputData : _sviFitInputData)
    {
        if (isfinite(inputData.fairVol))
        {
            double theoVol = getY(param_, inputData.strike);
            errorSum += pow((inputData.fairVol - theoVol) * inputData.vega, 2);
            maxAbsAtmVolSensi = max(maxAbsAtmVolSensi, abs(inputData.atmVolSensi));
            maxAbsSkewSensi = max(maxAbsSkewSensi, abs(inputData.skewSensi));
            maxAbsConvexSensi = max(maxAbsConvexSensi, abs(inputData.convexSensi));
            maxAbsPslopeSensi = max(maxAbsPslopeSensi, abs(inputData.pslopeSensi));
            maxAbsCslopeSensi = max(maxAbsCslopeSensi, abs(inputData.cslopeSensi));
        }
    }
    double skewDiff = (std::max(_skewUpBound, param_.skew) - _skewUpBound) + (_skewDownBound - std::min(_skewDownBound, param_.skew));
    errorSum *= std::exp(skewDiff);
    double convexDiff = (std::max(_convexUpBound, abs(param_.convex)) - _convexUpBound) + (_convexDownBound - std::min(_convexDownBound, abs(param_.convex)));
    errorSum *= std::exp(convexDiff);

    double pksi = param_.pslope;
    double cksi = param_.cslope;
    double alpha = T * param_.atmVol * param_.skew;
    double a = T * pow(param_.atmVol, 2) - 4 * pksi * cksi / param_.convex * (alpha * (pksi - cksi) + cksi * pksi) / pow(cksi + pksi, 2);
    double b = (cksi + pksi) / 2;
    double sigma = 4 / param_.convex * pow(cksi * pksi, 1.5) / pow(cksi + pksi, 2);

    auto cslope = cksi + 2 * T * param_.atmVol * param_.skew;
    auto pslope = 2 * T * param_.atmVol * param_.skew - pksi;

    auto cslopeUpBoundT = _cslopeUpBound / T;
    auto cslopeDownBoundT = _cslopeDownBound / T;
    double cslopeDiff = (std::max(cslopeUpBoundT, cslope) - cslopeUpBoundT) + (cslopeDownBoundT - std::min(cslopeDownBoundT, cslope));
    errorSum *= 1 + cslopeDiff + 0.5 * cslopeDiff * cslopeDiff;

    auto pslopeUpBoundT = _pslopeUpBound / T;
    auto pslopeDownBoundT = _pslopeDownBound / T;
    double pslopeDiff = (std::max(pslopeUpBoundT, pslope) - pslopeUpBoundT) + (pslopeDownBoundT - std::min(pslopeDownBoundT, pslope));
    errorSum *= 1 + pslopeDiff + 0.5 * pslopeDiff * pslopeDiff;

    auto aDiff = _minA - std::min(_minA, a);
    errorSum *= 1 + aDiff + 0.5 * aDiff * aDiff;

    auto bDiff = _minB - std::min(_minB, b);
    errorSum *= 1 + bDiff + 0.5 * bDiff * bDiff;

    auto pcksidiff = max(max(pksi / cksi, cksi / pksi), 1.0);
    errorSum *= 1 + std::log10(pcksidiff);

    auto minConvexDiff = _minConvex - std::min(_minConvex, param_.convex);
    errorSum += minConvexDiff;
    // avoid qformG2 parameters wrong domain, which cannot convert to rawfrom.
    auto minCksiDiff = _minCksi - std::min(_minCksi, cksi);
    errorSum += minCksiDiff;
    auto minPksiDiff = _minPksi - std::min(_minPksi, pksi);
    errorSum += minPksiDiff;
    
    auto sigmaT = sigma / T;
    auto sigmaDiff = _minSigmaSvi - std::min(_minSigmaSvi, sigmaT);
    errorSum += sigmaDiff;

    // 添加了对于svi最低点的加法约束
    auto rho = (cksi - pksi + 4 * alpha) / (cksi + pksi);
    auto minTotalVarianceT = (a + b * sigma * sqrt(1 - rho * rho)) / T;
    auto minTotalVarianceDiff = 0.01 * 0.01 - std::min(0.01 * 0.01, minTotalVarianceT);
    errorSum += sqrt(minTotalVarianceDiff);
    // 添加了对于svi最低点的加法约束 end

    double paramDiffFromLast = 0;
    if (isnan(_currentParam.atmVol) || isnan(_currentParam.skew) || isnan(_currentParam.convex) || isnan(_currentParam.pslope) || isnan(_currentParam.cslope))
    {
        paramDiffFromLast = 0;
    }
    else
    {
        double atmVolDampAmplitude = maxAbsAtmVolSensi * _atmVolFricMultiplier;
        double skewDampAmplitude = maxAbsSkewSensi * _skewFricMultiplier;
        double convexDampAmplitude = maxAbsConvexSensi * _convexFricMultiplier;
        double pslopeDampAmplitude = maxAbsPslopeSensi * _slopeFricMultiplier;
        double cslopeDampAmplitude = maxAbsCslopeSensi * _slopeFricMultiplier;

        paramDiffFromLast += pow(std::max(abs(param_.atmVol - _currentParam.atmVol) - _atmVolChgTol / 100.0, 0.0) * atmVolDampAmplitude, 2);
        paramDiffFromLast += pow(std::max(abs(param_.skew - _currentParam.skew) - _skewChgTol / 100.0, 0.0) * skewDampAmplitude, 2);
        paramDiffFromLast += pow(std::max(abs(param_.convex - _currentParam.convex) - _convexChgTol / 100.0, 0.0) * convexDampAmplitude, 2);
        paramDiffFromLast += pow(std::max(abs(param_.cslope - _currentParam.cslope) - _slopeChgTol / 100.0, 0.0) * cslopeDampAmplitude, 2);
        paramDiffFromLast += pow(std::max(abs(param_.pslope - _currentParam.pslope) - _slopeChgTol / 100.0, 0.0) * pslopeDampAmplitude, 2);
    }
    errorSum += paramDiffFromLast;
    if (isnan(errorSum))
    {
        return INFINITY;
    }
    else
    {
        return errorSum;
    }
}
double SviCurve::errorFunctionNoPenalty(SviParamQForm const& param_)
{
    double errorSum = 0;

    for (auto const& inputData : _sviFitInputData)
    {
        if (isfinite(inputData.fairVol))
        {
            double theoVol = getY(param_, inputData.strike);
            errorSum += pow((inputData.fairVol - theoVol) * inputData.vega, 2);
        }
    }
    if (isnan(errorSum))
    {
        return INFINITY;
    }
    else
    {
        return errorSum;
    }
}
double SviCurve::getY(SviParamRawForm param_, double strike_) const
{
    double& a = param_.a;
    double& b = param_.b;
    double& rho = param_.rho;
    double& m = param_.m;
    double& sigma = param_.sigma;
    if (strike_ < 0) return NAN;
    double Xi = log(strike_ / _forwardPrice);
    double X = Xi - m;
    if (_pExpiry->timeToExpiry != 0)
    {
        return sqrt((a + b * (rho * X + sqrt(X * X + sigma * sigma))) / _pExpiry->timeToExpiry);
    }
    else
    {
        return 0;
    }
}
double SviCurve::getY(SviParamQForm param_, double strike_) const
{
    auto rawParams = convertQForm2Raw(_pExpiry->timeToExpiry, param_);
    // svi迭代
    if (isnan(rawParams.a) || isnan(rawParams.b) || isnan(rawParams.rho) || isnan(rawParams.m) || isnan(rawParams.sigma))
    {
        return NAN;
    }
    // svi迭代 end
    return getY(rawParams, strike_);
}


SviParamQForm SviCurve::convertRaw2QForm(double t, SviParamRawForm param_)
{
    double& a = param_.a;
    double& b = param_.b;
    double& rho = param_.rho;
    double& m = param_.m;
    double& sigma = param_.sigma;
    SviParamQForm qForm;
    auto tempdeno = sqrt(pow(m, 2) + pow(sigma, 2));
    double atmVar = (a + b * (-rho * m + tempdeno));
    double atmVol = sqrt(atmVar / t);
    double skew = 0.5 / (t * atmVol) * b * (rho - m / tempdeno);  //qck mark: vol对x的一阶导数, x = log(K/F)
    double convex = b * sigma * sigma / pow(m * m + sigma * sigma, 1.5); //qck mark: total variance对x的二阶导数。即(t*vol^2)对x的二阶导数
    double pslope = b * (rho - 1);
    double cslope = b * (rho + 1);
    // 新增
    double cksi = cslope - 2 * t * atmVol * skew;
    double pksi = 2 * t * atmVol * skew - pslope;
    // 新增 end
    qForm.atmVol = atmVol;
    qForm.skew = skew;
    if (isnan(convex))
    {
        qForm.convex = 0;
    }
    else
    {
        qForm.convex = convex;
    }
    qForm.pslope = pksi;
    qForm.cslope = cksi;
    return qForm;
}

// QForm转化为raw
SviParamRawForm SviCurve::convertQForm2Raw(double t, SviParamQForm param_)
{
    double&  atmVol = param_.atmVol;
    double&  skew = param_.skew;
    double&  convex = param_.convex;
    double&  pslope = param_.pslope;
    double&  cslope = param_.cslope;

    if (atmVol < 0 || convex < 0 || pslope < 0 || cslope < 0)
    return SviParamRawForm(); // 默认值即为NAN

    SviParamRawForm rawForm;
    auto pksi = pslope;
    auto cksi = cslope;
    auto alpha = t * atmVol * skew;
    rawForm.a = t * pow(atmVol, 2) - 4 * pksi * cksi / convex * (alpha * (pksi - cksi) + cksi * pksi) / pow(cksi + pksi, 2);
    rawForm.b = (cksi + pksi) / 2;
    rawForm.m = 2 / convex * (cksi * pksi * (cksi - pksi)) / pow(cksi + pksi, 2);
    rawForm.rho = (cksi - pksi + 4 * alpha) / (cksi + pksi);
    rawForm.sigma = 4 / convex * pow(cksi * pksi, 1.5) / pow(cksi + pksi, 2);

    return rawForm;
}

void SviCurve::optimize()
{
    _autoFitError.clear();
    for (auto& inputData : _sviFitInputData)
    {
        LOG4CPLUS_INFO(_logger, "InputData[Strike=" << inputData.strike << "|fairVol=" << inputData.fairVol << "|callDelta=" << inputData.callDelta << "|fairVol=" << inputData.fairVol << "|information=" << inputData.information << "]");
    }
    auto confidence = marketConfidence();
    if (confidence == 0)
    {
        LOG4CPLUS_INFO(_logger, "Not enough info. Fitting abort.");
        _autoFitError = "Not enough info. Fitting abort.";
        return;
    }
    double atmVol = _currentParam.atmVol;
    double skew = _currentParam.skew;
    double convex = _currentParam.convex;
    double pslope = _currentParam.pslope;
    double cslope = _currentParam.cslope;

    SviParamRawForm ret = convertQForm2Raw(_pExpiry->timeToExpiry, _currentParam);
    if (isnan(ret.a) || isnan(ret.b) || isnan(ret.rho) || isnan(ret.m) || isnan(ret.sigma))
    {
        return;
    }
    
    if (isnan(atmVol) || isnan(skew) || isnan(convex) || isnan(pslope) || isnan(cslope))
    {
        atmVol = 0.2;
        skew = 0;
        convex = 0.2;
        pslope = -0.02;
        cslope = 0.02;
    }
    double stopDistY = 1e-6;
    double stopDistX = 1e-5;
    array<double, 5> start{atmVol, skew, convex, pslope, cslope};
    array<double, 5> step{
        max<double>(0.05 * atmVol, 0.00025),
        max<double>(0.05 * skew, 0.00025),
        max<double>(0.05 * convex, 0.00025),
        max<double>(0.05 * pslope, 0.00025),
        max<double>(0.05 * cslope, 0.00025)
    };

    auto objFunc = [this](array<double, 5> const& x)
    {
        SviParamQForm param;
        param.atmVol = x[0];
        param.skew = x[1];
        param.convex = x[2];
        param.pslope = x[3];
        param.cslope = x[4];
        return errorFunction(param);
    };
    
    auto result = nelder_mead<double,5>(
            objFunc,
            start,
            stopDistY, // the terminating limit for the variance of function values
            stopDistX,
            step,
            1,
            1000
            );

    auto& v = result.xmin;
    SviParamQForm qForm;
    qForm.atmVol = v[0];
    qForm.skew = v[1];
    qForm.convex = v[2];
    qForm.pslope = v[3];
    qForm.cslope = v[4];
    
    LOG4CPLUS_INFO(_logger, "Finished[name=" <<_name << "|atmVol=" << v[0] << "|skew=" << v[1] <<"|convex=" << v[2] << "|pslope=" << v[3] << "|cslope=" << v[4] << "|iter=" << result.icount << "|score=" << result.ynewlo << "|SSE=" << errorFunctionNoPenalty(qForm) << "|confidence=" << confidence << ']');

    auto rawForm = convertQForm2Raw(_pExpiry->timeToExpiry, qForm);
    LOG4CPLUS_INFO(_logger, "RawForm[name=" <<_name << "|a=" << rawForm.a << "|b=" << rawForm.b <<"|rho=" << rawForm.rho << "|m=" << rawForm.m << "|sigma=" << rawForm.sigma << ']');

    if (isnan(v[0]) || isnan(v[1]) || isnan(v[2]) || isnan(v[3]) || isnan(v[4]))
    {
        LOG4CPLUS_WARN(_logger, "NAN in best param. Discarded.");
        return;
    }
    auto atmVolDiff = _currentParam.atmVol - v[0];
    auto skewDiff = _currentParam.skew - v[1];
    auto convexDiff = _currentParam.convex - v[2];
    auto pslopeDiff = _currentParam.pslope - v[3];
    auto cslopeDiff = _currentParam.cslope - v[4];
    if (sqrt(atmVolDiff * atmVolDiff + skewDiff * skewDiff + convexDiff * convexDiff + pslopeDiff * pslopeDiff + cslopeDiff * cslopeDiff) < stopDistX)
    {
        LOG4CPLUS_INFO(_logger, "Change too small. Use old value");
        return;
    }
    _bestParam.atmVol = v[0];
    _bestParam.skew = v[1];
    _bestParam.convex = v[2];
    _bestParam.pslope = v[3];
    _bestParam.cslope = v[4];
    _bestParam.confidence = confidence;
    bool tolExceeded = false;
    if (isnan(_currentParam.atmVol) || isnan(_currentParam.skew) || isnan(_currentParam.convex) || isnan(_currentParam.pslope) || isnan(_currentParam.cslope))
    {
        tolExceeded = true;
    }

    if (abs(_bestParam.atmVol - _currentParam.atmVol) > _atmVolChgTol)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=atmVol|newValue=" << _bestParam.atmVol << "|oldValue=" << _currentParam.atmVol);
        tolExceeded = true;
    }
    if (abs(_bestParam.skew - _currentParam.skew) > _skewChgTol)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=skew|newValue=" << _bestParam.skew << "|oldValue=" << _currentParam.skew);
        tolExceeded = true;
    }
    if (abs(_bestParam.convex - _currentParam.convex) > _convexChgTol)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=convex|newValue=" << _bestParam.convex << "|oldValue=" << _currentParam.convex);
        tolExceeded = true;
    }
    if (abs(_bestParam.pslope - _currentParam.pslope) > _slopeChgTol)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=pslope|newValue=" << _bestParam.pslope << "|oldValue=" << _currentParam.pslope);
        tolExceeded = true;
    }
    if (abs(_bestParam.cslope - _currentParam.cslope) > _slopeChgTol)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=cslope|newValue=" << _bestParam.cslope << "|oldValue=" << _currentParam.cslope);
        tolExceeded = true;
    }
    // dev最新新增
    PriceType maxPriceChg = 0;
    PriceType maxPriceChgStrike = NAN;
    for (auto const& inputData : _sviFitInputData)
    {
        auto currentVol = getY(_currentParam, inputData.strike);
        auto bestVol = getY(_bestParam, inputData.strike);
        auto priceChg = abs(currentVol - bestVol) * 100 * inputData.vega;
        if (priceChg > maxPriceChg)
        {
            maxPriceChgStrike = inputData.strike;
            maxPriceChg = priceChg;
        }
    }
    if (maxPriceChg > _pricePercentChgTol * _pExpiry->theoreticalPrice)
    {
        LOG4CPLUS_WARN(_logger, "TolExceeded[name=priceChg|strike=" << maxPriceChgStrike << "|value=" << maxPriceChg);
        tolExceeded = true;
    }
    // dev最新新增 end
    if (!tolExceeded)
    {
        auto confidence = _bestParam.confidence;
        _currentParam.atmVol = _bestParam.atmVol * confidence + _currentParam.atmVol * (1 - confidence);
        _currentParam.skew = _bestParam.skew * confidence + _currentParam.skew * (1 - confidence);
        _currentParam.convex = _bestParam.convex * confidence + _currentParam.convex * (1 - confidence);
        _currentParam.pslope = _bestParam.pslope * confidence + _currentParam.pslope * (1 - confidence);
        _currentParam.cslope = _bestParam.cslope * confidence + _currentParam.cslope * (1 - confidence);
        _fitPendingConfirm = false;
    }
    else
    {
        _fitPendingConfirm = true;
    }
}

double SviCurve::getAtmVolSensi(PriceType strike_)
{
    double minOffset = 0.00001;
    double offsetCoef = 0.01;
    double offset = max(abs(_currentParam.atmVol) * offsetCoef, minOffset);
    SviParamQForm param1 = _currentParam;
    param1.atmVol += offset;
    SviParamQForm param2 = _currentParam;
    param2.atmVol -= offset;
    double vol0 = getY(param1, strike_);
    double vol1 = getY(param2, strike_);
    double atmVolSensi = (vol0 - vol1) / (2 * offset);
    if (isnan(atmVolSensi))
    {
        if (isnan(vol0) && isnan(vol1))
        {
            atmVolSensi = 0;
        }
        else if (isnan(vol0))
        {
            auto volbar = getY(_currentParam, strike_);
            atmVolSensi = (volbar - vol1) / offset;
        }
        else if (isnan(vol1))
        {
            auto volbar = getY(_currentParam, strike_);
            atmVolSensi = (vol0 - volbar) / offset;
        }
    }
    return atmVolSensi;
}
double SviCurve::getSkewVolSensi(PriceType strike_)
{
    double minOffset = 0.00001;
    double offsetCoef = 0.01;
    double offset = max(abs(_currentParam.skew) * offsetCoef, minOffset);
    SviParamQForm param1 = _currentParam;
    param1.skew += offset;
    SviParamQForm param2 = _currentParam;
    param2.skew -= offset;
    double vol0 = getY(param1, strike_);
    double vol1 = getY(param2, strike_);
    double skewSensi = (vol0 - vol1) / (2 * offset);
    if (isnan(skewSensi))
    {
        if (isnan(vol0) && isnan(vol1))
        {
            skewSensi = 0;
        }
        else if (isnan(vol0))
        {
            auto volbar = getY(_currentParam, strike_);
            skewSensi = (volbar - vol1) / offset;
        }
        else if (isnan(vol1))
        {
            auto volbar = getY(_currentParam, strike_);
            skewSensi = (vol0 - volbar) / offset;
        }
    }
    return skewSensi;
}
double SviCurve::getConvexVolSensi(PriceType strike_)
{
    double minOffset = 0.00001;
    double offsetCoef = 0.01;
    double offset = max(abs(_currentParam.convex) * offsetCoef, minOffset);
    SviParamQForm param1 = _currentParam;
    param1.convex += offset;
    SviParamQForm param2 = _currentParam;
    param2.convex -= offset;
    double vol0 = getY(param1, strike_);
    double vol1 = getY(param2, strike_);
    double convexSensi = (vol0 - vol1) / (2 * offset);
    if (isnan(convexSensi))
    {
        if (isnan(vol0) && isnan(vol1))
        {
            convexSensi = 0;
        }
        else if (isnan(vol0))
        {
            auto volbar = getY(_currentParam, strike_);
            convexSensi = (volbar - vol1) / offset;
        }
        else if (isnan(vol1))
        {
            auto volbar = getY(_currentParam, strike_);
            convexSensi = (vol0 - volbar) / offset;
        }
    }
    return convexSensi;
}
double SviCurve::getPslopeVolSensi(PriceType strike_)
{
    double minOffset = 0.00001;
    double offsetCoef = 0.01;
    double offset = min(max(abs(_currentParam.pslope) * offsetCoef, minOffset), 0.01);
    SviParamQForm param1 = _currentParam;
    param1.pslope += offset;
    SviParamQForm param2 = _currentParam;
    param2.pslope -= offset;
    double vol0 = getY(param1, strike_);
    double vol1 = getY(param2, strike_);
    double pslopeSensi = (vol0 - vol1) / (2 * offset);
    if (isnan(pslopeSensi))
    {
        if (isnan(vol0) && isnan(vol1))
        {
            pslopeSensi = 0;
        }
        else if (isnan(vol0))
        {
            auto volbar = getY(_currentParam, strike_);
            pslopeSensi = (volbar - vol1) / offset;
        }
        else if (isnan(vol1))
        {
            auto volbar = getY(_currentParam, strike_);
            pslopeSensi = (vol0 - volbar) / offset;
        }
    }
    return pslopeSensi;
}
double SviCurve::getCslopeVolSensi(PriceType strike_)
{
    double minOffset = 0.00001;
    double offsetCoef = 0.01;
    double offset = min(max(abs(_currentParam.cslope) * offsetCoef, minOffset), 0.01);
    SviParamQForm param1 = _currentParam;
    param1.cslope += offset;
    SviParamQForm param2 = _currentParam;
    param2.cslope -= offset;
    double vol0 = getY(param1, strike_);
    double vol1 = getY(param2, strike_);
    double cslopeSensi = (vol0 - vol1) / (2 * offset);
    if (isnan(cslopeSensi))
    {
        if (isnan(vol0) && isnan(vol1))
        {
            cslopeSensi = 0;
        }
        else if (isnan(vol0))
        {
            auto volbar = getY(_currentParam, strike_);
            cslopeSensi = (volbar - vol1) / offset;
        }
        else if (isnan(vol1))
        {
            auto volbar = getY(_currentParam, strike_);
            cslopeSensi = (vol0 - volbar) / offset;
        }
    }
    return cslopeSensi;
}
void SviCurve::setFitPendingConfirm(bool isPending_)
{
    if (_fitPendingConfirm && !isPending_)
    {
        _currentParam = _bestParam;
        _fitPendingConfirm = false;
    }
}
