#include <math.h>

#include "RestrainedMarketImpliedCurve.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"
#include "VolatilityService.h"

using namespace std;

RestrainedMarketImpliedCurve::RestrainedMarketImpliedCurve(DatabaseVolatilityCurve databaseVolCurve_) :
	VolatilityCurveBase(databaseVolCurve_),
	WingCurveBase(databaseVolCurve_)
{
	std::string log_name = "RestrainedMarketImpliedCurve_";
    log_name += databaseVolCurve_.name;
	if (!log4cplus::Logger::exists(log_name))
	{
		initializeLogger(log_name, 200 * (1 << 20), CURVE_LOG_NUM);
	}
	_logger = log4cplus::Logger::getInstance(log_name);
	_logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
	setParameters(databaseVolCurve_.parameters);
	// 曲线修改
	if (isnan(_pExpiry->theoreticalPrice))
    {
        _forwardPrice = _futureReferencePrice;
    }
    else
    {
        _forwardPrice = pow(_pExpiry->theoreticalPrice, _swimmingSkewRate) * pow(_futureReferencePrice, 1 - _swimmingSkewRate);
    }
	// 曲线修改end
}

//dev新增

RestrainedMarketImpliedCurve::RestrainedMarketImpliedCurve(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, pExpiry_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_RESTRAINED_MARKET_IMPLIED),
	WingCurveBase(name_, pExpiry_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_RESTRAINED_MARKET_IMPLIED)
{
	std::string log_name = "RestrainedMarketImpliedCurve_";
    log_name += name_;
	if (!log4cplus::Logger::exists(log_name))
	{
		initializeLogger(log_name, 200 * (1 << 20), CURVE_LOG_NUM);
	}
	_logger = log4cplus::Logger::getInstance(log_name);
	_logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
	
	if (isnan(_pExpiry->theoreticalPrice))
    {
        _forwardPrice = _futureReferencePrice;
    }
    else
    {
        _forwardPrice = pow(_pExpiry->theoreticalPrice, _swimmingSkewRate) * pow(_futureReferencePrice, 1 - _swimmingSkewRate);
    }
}
//dev新增end

double RestrainedMarketImpliedCurve::getAi(double strike)
{
	// 曲线修改
	auto lnX = log(strike / _forwardPrice);
	// 曲线修改 end
	// auto lnX = log(strike / _futureReferencePrice);
	if ((lnX <= 0.0) && (lnX > _dc))
		return lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return lnX + (-0.5 * _dc + lnX * (1.0 - 0.5 * lnX / _dc)) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return 0.5 * _dc * (2.0 + _dsm);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return lnX + (-0.5 * _uc + lnX * (1.0 - 0.5 * lnX / _uc)) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return 0.5 * _uc * (2.0 + _usm);
	return (numeric_limits<double>::min)();
}

double RestrainedMarketImpliedCurve::getBi(double strike)
{
	// 曲线修改
	auto lnX = log(strike / _forwardPrice);
	// 曲线修改 end
	// auto lnX = log(strike / _futureReferencePrice);

	if ((lnX <= 0.0) && (lnX > _dc))
		return _pc * lnX * lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return _cc * lnX * lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -_pc * _dc * _dc + 2.0 * _pc * _dc * lnX
		+ (0.5 * _dc * _kdown - _pc * _dc * _dc + lnX * (2.0 * _pc * _dc - _kdown + lnX * (0.5 * _kdown / _dc - _pc))) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return -_dc * _kdown + _kdown * lnX + _pc * _dc * _dc + _dsm * (-0.5 * _dc * _kdown + _pc * _dc * _dc);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -_cc * _uc * _uc + 2.0 * _cc * _uc * lnX
		+ (0.5 * _uc * _kup - _cc * _uc * _uc + lnX * (2.0 * _cc * _uc - _kup + lnX * (0.5 * _kup / _uc - _cc))) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return -_uc * _kup + _kup * lnX + _cc * _uc * _uc + _usm * (-0.5 * _uc * _kup + _cc * _uc * _uc);
	return (numeric_limits<double>::min)();
}

FittingResult RestrainedMarketImpliedCurve::fitCurve()
{
	// 曲线修改
	if (isnan(_pExpiry->theoreticalPrice))
    {
        _forwardPrice = _futureReferencePrice;
    }
    else
    {
        _forwardPrice = pow(_pExpiry->theoreticalPrice, _swimmingSkewRate) * pow(_futureReferencePrice, 1 - _swimmingSkewRate);
    }
	// 曲线修改end

	if (_fitInputData.empty())
	{
		LOG4CPLUS_INFO(_logger, "曲线" << _name << "拟合失败, 没有数据");
		_successFlag = false;
		return FittingResult::Failed;
	}

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0;
	for (auto& data : _fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBi(data.strike);

		X1 += vegaSquare * A * A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (B - data.sigma) * A;
		X5 += vegaSquare * (B - data.sigma);
	}

	if (X3 == 0)
	{
		LOG4CPLUS_INFO(_logger, "曲线" << _name << "拟合失败, 分母为零");// , data = " << inputStr);
		_successFlag = false;
		return FittingResult::Failed;
	}
	double newvc = (X1 * X5 - X2 * X4) / (X2 * X2 - X1 * X3);
	double newsc = (X3 * X4 - X2 * X5) / (X2 * X2 - X1 * X3);

	double deltaSCAngle = (atan(newsc) - atan(_sc)) / M_PI * 180.;
	if (deltaSCAngle > 90.)
	{
		deltaSCAngle = 180. - deltaSCAngle;
	}
	else if (deltaSCAngle < -90.)
	{
		deltaSCAngle = 180. + deltaSCAngle;
	}

	if (newvc <= _vc * (1.0 + _relativeVCChangeLimit) && newvc >= _vc / (1.0 + _relativeVCChangeLimit)
		&& deltaSCAngle <= _relativeSCChangeLimit && deltaSCAngle >= -_relativeSCChangeLimit)
	{
		_vc = newvc;
		_sc = newsc;
		_successFlag = true;
		_residualError = calcResidualError();
		return FittingResult::Good;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "曲线" << _name << "拟合失败, newvc=" << newvc << ", deltaSCAngle=" << deltaSCAngle << ", _vc=" << _vc <<
                ", _sc=" << _sc << ", newsc=" << newsc << ", _relativeVCChangeLimit=" << _relativeVCChangeLimit <<
                ", _relativeSCChangeLimit=" << _relativeSCChangeLimit << ", X1=" << X1 << ", X2=" << X2 << ", X3=" << X3 << ", X4=" << X4 <<
                ", X5=" << X5);// << ", data=" << inputStr);

		_successFlag = false;
		_residualError = calcResidualError();
		return FittingResult::Failed;
	}
}

void RestrainedMarketImpliedCurve::setParameters(std::string parameters_)
{
	vector<string> params = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
	for (auto param : params)
	{
		if (param == "") continue;
		vector<string> keyValuePair = split(param, INNER_LEVEL_3_DELIMINATOR);
		auto key = keyValuePair[0];
		double value = 0;
		if (key != "fcn")
			value = stod(keyValuePair[1]);
		if (key == "dc")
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
		else if (key == "relativeVCChangeLimit")
		{
			if (value >= 0.0)
			{
				_relativeVCChangeLimit = value;
			}
		}
		else if (key == "relativeSCChangeLimit")
		{
			if (value >= 0.0)
			{
				_relativeSCChangeLimit = value;
			}
		}
		// 曲线修改 等价于 relativeVCChangeLimit
		// 作为svi嵌套曲线时，会通过这个参数进行设置
		else if (key == "relativeChangeLimit")
		{
			if (value >= 0.0)
			{
				// 复用一下这个值
				_relativeVCChangeLimit = value;
			}
		}
		else if (key == "bandWidth")
		{
			if (value >= 0.0)
			{
				_bandWidth = value;
			}
		}
		else if (key == "iaf")
		{
			_isAutoFollow = value;
		}
		else if (key == "fr")
		{
			_followRate = value;
		}
		else if (key == "fcn")
		{
			if (keyValuePair.size() < 2) {
				_followedCurveName = "";
			}
			else {
				_followedCurveName = keyValuePair[1];
			}
		}
		else if (key == "volatilitySpreadThreshold")
		{
			_volatilitySpreadThreshold = value;
        }
        else if (key == "swimmingSkewRate")
		{
			_swimmingSkewRate = value;
		}
        else if (key == "startITM")
        {
            _itmFitDeltaStart = value;
        }
        else if (key == "endITM")
        {
            _itmFitDeltaEnd = value;
        }
	}
}

std::string RestrainedMarketImpliedCurve::getParameters() const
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
		<< "kup" << INNER_LEVEL_3_DELIMINATOR << _kup << INNER_LEVEL_1_DELIMINATOR
		<< "relativeVCChangeLimit" << INNER_LEVEL_3_DELIMINATOR << _relativeVCChangeLimit << INNER_LEVEL_1_DELIMINATOR
		<< "relativeSCChangeLimit" << INNER_LEVEL_3_DELIMINATOR << _relativeSCChangeLimit << INNER_LEVEL_1_DELIMINATOR
		<< "bandWidth" << INNER_LEVEL_3_DELIMINATOR << _bandWidth << INNER_LEVEL_1_DELIMINATOR
		<< "successFitFlag" << INNER_LEVEL_3_DELIMINATOR << (_successFlag && _shouldAutoFitCurve && !VolatilityService::getInstance().getDisableAutoFit()) << INNER_LEVEL_1_DELIMINATOR
        << "swimmingSkewRate" << INNER_LEVEL_3_DELIMINATOR << _swimmingSkewRate << INNER_LEVEL_1_DELIMINATOR
		<< "iaf" << INNER_LEVEL_3_DELIMINATOR << _isAutoFollow << INNER_LEVEL_1_DELIMINATOR
		<< "fr" << INNER_LEVEL_3_DELIMINATOR << _followRate << INNER_LEVEL_1_DELIMINATOR
		<< "fcn" << INNER_LEVEL_3_DELIMINATOR << _followedCurveName << INNER_LEVEL_1_DELIMINATOR
		<< "volatilitySpreadThreshold" << INNER_LEVEL_3_DELIMINATOR << _volatilitySpreadThreshold << INNER_LEVEL_1_DELIMINATOR
		<< "residualError" << INNER_LEVEL_3_DELIMINATOR << _residualError << INNER_LEVEL_1_DELIMINATOR
	    << "startITM" << INNER_LEVEL_3_DELIMINATOR << _itmFitDeltaStart << INNER_LEVEL_1_DELIMINATOR
        << "endITM" << INNER_LEVEL_3_DELIMINATOR << _itmFitDeltaEnd;
    return ss.str();
}

double RestrainedMarketImpliedCurve::getFitValue(double strike_, CallPutType callPut_) const
{
	auto curveValue = WingCurveBase::getFitValue(strike_, callPut_);

	if (auto it = _fitDataHash.find(strike_); it != _fitDataHash.end())
	{
		auto impliedValue = it->second;
		if(isnan(impliedValue)){
            return curveValue;
        }else{
            return max<double>(min<double>(curveValue + _bandWidth, impliedValue), curveValue - _bandWidth);
	    }
    }
	else
	{
		return curveValue;
	}
}


void RestrainedMarketImpliedCurve::fillInputData()
{
	if (!InstrumentManager::getInstance().isReady())
	{
		LOG4CPLUS_ERROR(_logger, "不拟合曲线！Instrument Manager is not Ready!");
		return;
	}
	if (_pExpiry == nullptr) return;
	if (_pExpiry->instrumentPairByStrike.size() < 1) return;
	_fitInputData.clear();
	_fitDataHash.clear();
	int numOfNonzeroVega = 0;

	for (auto& [strike, insPair] : _pExpiry->instrumentPairByStrike)
    {
        if (insPair.pCall == nullptr || insPair.pPut == nullptr || insPair.pCall->isDeleted || insPair.pPut->isDeleted)
        {
            continue;
        }
		bool putValidFlag = false;
		bool callValidFlag = false;
		bool putResponseValidFlag = false;
		bool callResponseValidFlag = false;
		Instrument& putInstrument = *insPair.pPut;
		double putX = OptionPricingUtility::getX(putInstrument);
		double putBidSigma, putAskSigma, callBidSigma, callAskSigma;
		vector<double> sigmaVec;
		vector<double> responseSigmaVec;

		if (!putInstrument.isDeleted && !putInstrument.excludedFromVolatilityFit)
		{
			if ((putInstrument.pMarketData && putInstrument.pMarketData->bids[0]->volume == 0) || putInstrument.bidImpliedVolatility < 0.0)
			{
				putBidSigma = 0;
			}
			else
			{
				putBidSigma = putInstrument.bidImpliedVolatility;
			}
			if ((putInstrument.pMarketData && putInstrument.pMarketData->asks[0]->volume == 0) || putInstrument.askImpliedVolatility < 0.0)
			{
				putAskSigma = numeric_limits<double>::max();
			}
			else
			{
				putAskSigma = putInstrument.askImpliedVolatility;
			}

			if (putAskSigma - putBidSigma < _volatilitySpreadThreshold
				&& putAskSigma - putBidSigma > 0 && insPair.pCall->delta > _itmFitDeltaStart)
			{
				if (!putInstrument.isOnlyResponding)
				{
					putValidFlag = true;
					sigmaVec.push_back(putBidSigma);
					sigmaVec.push_back(putAskSigma);
				}
				else
				{
					putResponseValidFlag = true;
					responseSigmaVec.push_back(putBidSigma);
					responseSigmaVec.push_back(putAskSigma);
				}
			}
		}
		if (putInstrument.pPairInstrument)
		{
			Instrument& callInstrument = *(putInstrument.pPairInstrument);
			if (!callInstrument.isDeleted && !callInstrument.excludedFromVolatilityFit)
			{
				if ((callInstrument.pMarketData && callInstrument.pMarketData->bids[0]->volume == 0) || callInstrument.bidImpliedVolatility < 0.0)
				{
					callBidSigma = 0;
				}
				else
				{
					callBidSigma = callInstrument.bidImpliedVolatility;
				}
				if ((callInstrument.pMarketData && callInstrument.pMarketData->asks[0]->volume == 0) || callInstrument.askImpliedVolatility < 0.0)
				{
					callAskSigma = numeric_limits<double>::max();
				}
				else
				{
					callAskSigma = callInstrument.askImpliedVolatility;
				}

				if (callAskSigma - callBidSigma < _volatilitySpreadThreshold
					&& callAskSigma - callBidSigma > 0 && insPair.pCall->delta < _itmFitDeltaEnd)
				{
					if (!callInstrument.isOnlyResponding)
					{
						callValidFlag = true;
						sigmaVec.push_back(callBidSigma);
						sigmaVec.push_back(callAskSigma);
					}
					else
					{
						callResponseValidFlag = true;
						responseSigmaVec.push_back(callBidSigma);
						responseSigmaVec.push_back(callAskSigma);
					}
				}
			}
		}

		if (!sigmaVec.empty())
		{
			std::sort(sigmaVec.begin(), sigmaVec.end());
			double bidSigma, askSigma;
			if (putValidFlag && callValidFlag)
			{
				bidSigma = sigmaVec[1];
				askSigma = sigmaVec[2];
			}
			else
			{
				bidSigma = sigmaVec[0];
				askSigma = sigmaVec[1];
			}

			//此处可加入根据挂单量加权的逻辑
			if (!(bidSigma == 0 && askSigma == 0)
				&& askSigma != numeric_limits<double>::max()
				&& bidSigma != numeric_limits<double>::max())
			{
				//到这里，两个flag至少有一个为true
				double volatility, vega;
				if (putValidFlag)
				{
					volatility = putInstrument.theoreticalVolatility;
					vega = volatility > 0 ? OptionPricingUtility::getVega(putInstrument) : 0.0;
				}
				else if (callValidFlag)
				{
					Instrument& callInstrument = *(putInstrument.pPairInstrument);
					volatility = callInstrument.theoreticalVolatility;
					vega = volatility > 0 ? OptionPricingUtility::getVega(callInstrument) : 0.0;
				}
				else
				{
					continue;
				}
				VolatilityCurveBase::FitData fitData;
				fitData.strike = putX;
				fitData.vega = vega;
				fitData.sigma = (bidSigma + askSigma) * 0.5;
				if (fitData.vega != 0) numOfNonzeroVega++;
				_fitInputData.push_back(fitData);
				_fitDataHash[fitData.strike] = fitData.sigma;
			}
		}

		if (!responseSigmaVec.empty())
		{
			if (!putValidFlag && !callValidFlag)
			{
				std::sort(responseSigmaVec.begin(), responseSigmaVec.end());
				double bidSigma, askSigma;
				if (putResponseValidFlag && callResponseValidFlag)
				{
					bidSigma = responseSigmaVec[1];
					askSigma = responseSigmaVec[2];
				}
				else
				{
					bidSigma = responseSigmaVec[0];
					askSigma = responseSigmaVec[1];
				}
				//此处可加入根据挂单量加权的逻辑
				if (!(bidSigma == 0 && askSigma == 0)
					&& askSigma != numeric_limits<double>::max()
					&& bidSigma != numeric_limits<double>::max())
				{
					_fitDataHash[putX] = (bidSigma + askSigma) * 0.5;
				}
			}
		}
	}
	if (numOfNonzeroVega == 0)
	{
		for (auto& data : _fitInputData) data.vega = 1;
		/*LOG4CPLUS_INFO(_logger, "曲线" << _name << "权重都为0，改为等权重！");*/
	}
}

double RestrainedMarketImpliedCurve::calcResidualError()
{
	double residualError = 0;
	for (auto& data : _fitInputData)
	{
		auto error = WingCurveBase::getFitValue(data.strike) - data.sigma;
		residualError += error * error * data.vega * data.vega;
	}
	return residualError;
}
