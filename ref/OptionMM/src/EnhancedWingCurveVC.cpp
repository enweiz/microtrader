#include "EnhancedWingCurveVC.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"

using namespace std;

EnhancedWingCurveVC::EnhancedWingCurveVC(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_),
	WingCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists("EnhancedWingCurveVC"))
    {
        initializeLogger("EnhancedWingCurveVC", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("EnhancedWingCurveVC");
	setParameters(databaseVolCurve_.parameters);
}

EnhancedWingCurveVC::EnhancedWingCurveVC(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_ENHANCED_WING_CURVE_VC),
	WingCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_ENHANCED_WING_CURVE_VC)
{
    if (!log4cplus::Logger::exists("EnhancedWingCurveVC"))
    {
        initializeLogger("EnhancedWingCurveVC", 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("EnhancedWingCurveVC");
}

FittingResult EnhancedWingCurveVC::fitCurve()
{
    if (_fitInputData.empty())
    {
        return FittingResult::Failed;
    }

	auto cmpStrike = [](const VolatilityCurveBase::FitData &a, const VolatilityCurveBase::FitData &b)
	{
		return a.strike <= b.strike;
	};
	sort(_fitInputData.begin(), _fitInputData.end(), cmpStrike);

	double vcNew = _vc;
	if (_futureReferencePrice <= _fitInputData.begin()->strike)
	{
		vcNew = _fitInputData.begin()->sigma;
	}
	else if (_futureReferencePrice >= _fitInputData.rbegin()->strike)
	{
		vcNew = _fitInputData.rbegin()->sigma;
	}
	else
	{
		for (auto it = _fitInputData.begin(); it != _fitInputData.end() - 1; ++it)
		{
			auto nextIt = it + 1;
			if (it->strike <= _futureReferencePrice && nextIt->strike > _futureReferencePrice)
			{
				vector<vector<VolatilityCurveBase::FitData>::iterator> validData;
				validData.push_back(it);
				validData.push_back(it + 1);
				if (it + 2 != _fitInputData.end())
				{
					validData.push_back(it + 2);
				}
				if (it != _fitInputData.begin())
				{
					validData.push_back(it - 1);
				}
				double sumOfVegaSquare = 0.0;
				double sumOfVegaWeightedResidual = 0.0;
				for (auto validIt : validData)
				{
					double vegaSquare = validIt->vega * validIt->vega;
					sumOfVegaSquare += vegaSquare;
					auto theoVol = getFitValue(validIt->strike);
					sumOfVegaWeightedResidual += vegaSquare * (validIt->sigma - theoVol);
					LOG4CPLUS_INFO(_logger, "CurveName:" << _name
						<< "Fitting Candidate: strike=" << validIt->strike
						<< ", vol=" << validIt->sigma
						<< ", theoVol=" << theoVol
						<< ", vega=" << validIt->vega);
				}
				if (sumOfVegaSquare <= EPSILON_FOR_EQUALITY_COMPARISON)
				{
					return FittingResult::Failed;
				}
				double deltavc = sumOfVegaWeightedResidual / sumOfVegaSquare;
				vcNew = _vc + deltavc;
			}
		}
	}
	if (vcNew <= _vc * (1 + _relativeChangeLimit) && vcNew >= _vc / (1 + _relativeChangeLimit))
	{
		_vc = vcNew;
		return FittingResult::Good;
	}
    return FittingResult::Failed;
}

void EnhancedWingCurveVC::setParameters(std::string parameters_)
{
	vector<string> params = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
	for (auto param : params)
	{
		vector<string> keyValuePair = split(param, INNER_LEVEL_3_DELIMINATOR);
		auto key = keyValuePair[0];
		auto value = stod(keyValuePair[1]);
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
		else if (key == "relativeChangeLimit")
		{
			if (value >= 0.0)
			{
				_relativeChangeLimit = value;
			}
		}
	}
}

std::string EnhancedWingCurveVC::getParameters() const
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
		<< "relativeChangeLimit" << INNER_LEVEL_3_DELIMINATOR << _relativeChangeLimit;
	return ss.str();
}
