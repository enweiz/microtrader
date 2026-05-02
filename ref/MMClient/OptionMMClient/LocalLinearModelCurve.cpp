#include <QRegularExpression>
#include <QSet>
#include <cassert>
#include <sstream>
#include <future>

#include "LocalLinearModelCurve.h"
#include "OptionPricingUtilities.h"
#include "InstrumentDataModel.h"

double LocalLinearModelCurve::getY(double strike_, CallPut callPut_) const
{
	auto instruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, underlyingId, expiryDate);
	if (_paramsByStrike.empty()) return 0;
	auto it = _paramsByStrike.find(strike_);
	if (it == _paramsByStrike.end())
	{
		return 0;
	}
	double ret = 0;
	auto &params = _paramsByStrike.value(strike_);
	QSet<double> strikeVisited;
	for (auto pInstrumentPair : instruments)
	{
		auto callInstrument = pInstrumentPair.first;
		auto putInstrument = pInstrumentPair.second;
		if (!callInstrument || !putInstrument) continue;
		double strike = static_cast<double>(callInstrument->strike) / callInstrument->minTickMultiplier;
		if (strikeVisited.contains(strike)) continue;
		strikeVisited.insert(strike);
		if (!_paramsByStrike.contains(strike)) continue;
		if (!params.betas.contains(strike)) continue;
		std::vector<double> vols{ callInstrument->bidImpliedVolatility, callInstrument->askImpliedVolatility, putInstrument->bidImpliedVolatility, putInstrument->askImpliedVolatility };
		std::sort(vols.begin(), vols.end());
		auto sigma = (vols[1] + vols[2]) / 2;
		ret += (sigma - _paramsByStrike[strike].mean) / _paramsByStrike[strike].sd * params.betas[strike];
	}
	return ret * params.sd + params.mean;
}

QString LocalLinearModelCurve::getParameters() const
{
	QString returnValue;
	QTextStream ss(&returnValue);
	ss << _lambda << ";";
	ss << _trainingDataSize << ";";
	ss << _trainingLag << ";";
	ss << static_cast<int>(_isVegaWeighted) << ";";
	for (auto strike : _paramsByStrike.keys())
	{
		ss << strike << "@";
		auto params = _paramsByStrike.value(strike);
		auto betas = _paramsByStrike.value(strike).betas;
		QString delimeter = "";
		for (auto strike : betas.keys())
		{
			ss << delimeter << strike << ':' << betas[strike];
			delimeter = ",";
		}
		ss << "|" << params.mean;
		ss << "|" << params.sd;
		ss << "$";

	}
	return returnValue;
}
void LocalLinearModelCurve::setParameters(QString paramStr_)
{
	beginResetModel();
	_paramsByStrike.clear();
	auto instruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, underlyingId, expiryDate);
	auto paramList = paramStr_.split(';', QString::SkipEmptyParts);
	if (paramList.size() >= 1)
		_lambda = paramList[0].toDouble();
	if (paramList.size() >= 2)
		_trainingDataSize = paramList[1].toInt();
	if (paramList.size() >= 3)
		_trainingLag = paramList[2].toInt();
	if (paramList.size() >= 4)
		_isVegaWeighted = paramList[3].toInt();
	if (paramList.size() >= 5)
	{
		for (auto strikeParam : paramList[4].split('$', QString::SkipEmptyParts))
		{
			auto strikeParamList = strikeParam.split('@', QString::SkipEmptyParts);
			assert(strikeParamList.size() == 2);
			auto strike = strikeParamList[0].toDouble();
			auto &params = _paramsByStrike[strike];
			auto paramsForStrike = strikeParamList[1].split('|');
			for (auto strikeBeta : paramsForStrike[0].split(',', QString::SkipEmptyParts))
			{
				auto tokens = strikeBeta.split(':');
				if (tokens.size() != 2) continue;
				double strike = tokens[0].toDouble();
				double beta = tokens[1].toDouble();
				params.betas[strike] = beta;
			}
			params.mean = paramsForStrike[1].toDouble();
			params.sd = paramsForStrike[2].toDouble();
		}
	}
	endResetModel();
}


int LocalLinearModelCurve::rowCount(const QModelIndex &parent) const
{
	return 5;
}
int LocalLinearModelCurve::columnCount(const QModelIndex &parent) const
{
	return 1;
}
QVariant LocalLinearModelCurve::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
	{
		switch (index.row())
		{
		case 0:
			return _lambda;
		case 1:
			return _trainingDataSize;
		case 2:
			return _trainingLag;
		case 3:
			return _isVegaWeighted;
		default:
			return "";
		}
	}
	break;
	case Qt::UserRole:
		return QVariant::fromValue(_paramsByStrike);
	break;
	default:
		break;
	}
	return QVariant();
}
QVariant LocalLinearModelCurve::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Horizontal:
			return "Value";
			break;
		case Qt::Vertical:
			switch (section)
			{
			case 0:
				return "lambda";
			case 1:
				return "Training Size";
			case 2:
				return "Training Lag";
			case 3:
				return "Vega Weighed?";
			case 4:
				return "Beta Matrix";
			default:
				break;
			}
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
	return QVariant();
}
bool LocalLinearModelCurve::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	switch (index.row())
	{
	case 0:
		_lambda = value.toDouble();
		break;
	case 1:
		_trainingDataSize = value.toInt();
		break;
	case 2:
		_trainingLag = value.toInt();
		break;
	case 3:
		_isVegaWeighted = value.toBool();
		break;
	default:
		break;
	}
	emit dataChanged(index, index);
	return true;
}
Qt::ItemFlags LocalLinearModelCurve::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
}