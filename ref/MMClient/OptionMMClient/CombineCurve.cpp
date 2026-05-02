#include <QRegularExpression>

#include "CombineCurve.h"

double CombineCurve::getY(double x, CallPut callPut_) const
{
	double ret = 0.0;
	if (x > EPSILON_FOR_EQUALITY_COMPARISON)
	{
		double lnx = log(x / futureReference);

		if ((lnx <= 0.0) && (lnx > _dc))
			return _vc + _sc * lnx + _pc * lnx * lnx;
		else if ((lnx > 0.0) && (lnx <= _uc))
			return _vc + _sc * lnx + _cc * lnx * lnx;
		else if ((lnx <= _dc) && (lnx > _dc*(1.0 + _dsm)))
			return _vc - (1.0 + 1.0 / _dsm)* _pc * _dc*_dc - (_sc - _kdown)* _dc / (2.0*_dsm) + ((1.0 + 1.0 / _dsm)*(2.0*_pc * _dc + _sc) - _kdown / _dsm)*lnx - (_pc / _dsm + (_sc - _kdown) / (2.0*_dc*_dsm))*lnx*lnx;
		else if (lnx <= _dc * (1.0 + _dsm))
			return _vc + _dc * (2.0 + _dsm)*(_sc - _kdown)*0.5 + (1.0 + _dsm)*_pc * _dc*_dc + _kdown * lnx;
		else if ((lnx > _uc) && (lnx <= _uc * (1.0 + _usm)))
			return _vc - (1.0 + 1.0 / _usm)*_cc * _uc*_uc - (_sc - _kup) * _uc / (2.0*_usm) + ((1.0 + 1.0 / _usm)*(2.0*_cc * _uc + _sc) - _kup / _usm)*lnx - (_cc / _usm + (_sc - _kup) / (2.0*_uc*_usm))*lnx*lnx;
		else if (lnx > _uc*(1.0 + _usm))
			return _vc + _uc * (2.0 + _usm)*(_sc - _kup)*0.5 + (1.0 + _usm)*_cc * _uc*_uc + _kup * lnx;
	}
	
	return ret;
}

QString CombineCurve::getParameters() const
{
	QString returnValue;
	QTextStream ss(&returnValue);
	ss << "cc~" << _cc << ";"
		<< "dc~" << _dc << ";"
		<< "pc~" << _pc << ";"
		<< "sc~" << _sc << ";"
		<< "uc~" << _uc << ";"
		<< "vc~" << _vc << ";"
		<< "dsm~" << _dsm << ";"
		<< "usm~" << _usm << ";"
		<< "kup~" << _kup << ";"
		<< "kdown~" << _kdown << ";"
		<< "freq~" << _freq << ";"
		<< "ma~" << _ma << ";"
		<< "spotcalculationmethod~" << _spotCalculationMethod << ";"
		<< "basechoice~" << _baseChoice << ";"
		<< "recentBOS~" << _recentBOS << ";"
		<< "MABOS~" << _MABOS << ";";
	return returnValue;
}

void CombineCurve::setParameters(QString paramStr_)
{
	auto paramList = paramStr_.split(QRegularExpression("[;~]"), QString::SkipEmptyParts);
	int i = 0;
	auto dc = paramList[2 * (i++) + 1].toDouble();
	if (dc != _dc)
	{
		_dc = dc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::DC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto uc = paramList[2 * (i++) + 1].toDouble();
	if (uc != _uc)
	{
		_uc = uc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::UC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto dsm = paramList[2 * (i++) + 1].toDouble();
	if (dsm != _dsm)
	{
		_dsm = dsm;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::DSM), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto usm = paramList[2 * (i++) + 1].toDouble();
	if (usm != _usm)
	{
		_usm = usm;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::USM), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto vc = paramList[2 * (i++) + 1].toDouble();
	if (vc != _vc)
	{
		_vc = vc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::VC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto sc = paramList[2 * (i++) + 1].toDouble();
	if (sc != _sc)
	{
		_sc = sc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::SC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto pc = paramList[2 * (i++) + 1].toDouble();
	if (pc != _pc)
	{
		_pc = pc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::PC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto cc = paramList[2 * (i++) + 1].toDouble();
	if (cc != _cc)
	{
		_cc = cc;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::CC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto kdown = paramList[2 * (i++) + 1].toDouble();
	if (kdown != _kdown)
	{
		_kdown = kdown;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::KDOWN), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto kup = paramList[2 * (i++) + 1].toDouble();
	if (kup != _kup)
	{
		_kup = kup;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::KUP), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto freq = paramList[2 * (i++) + 1].toInt();
	if (freq != _freq)
	{
		_freq = freq;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::FREQ), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto ma = paramList[2 * (i++) + 1].toInt();
	if (ma != _ma)
	{
		_ma = ma;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::MA), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto spotCalculationMethod = paramList[2 * (i++) + 1].toInt();
	if (spotCalculationMethod != _spotCalculationMethod)
	{
		_spotCalculationMethod = spotCalculationMethod;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::SPOT_CALC_METHOD), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto baseChoice = paramList[2 * (i++) + 1].toInt();
	if (baseChoice != _baseChoice)
	{
		_baseChoice = baseChoice;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::BASE_CHOICE), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto recentBOS = paramList[2 * (i++) + 1].toDouble();
	if (recentBOS != _recentBOS)
	{
		_recentBOS = recentBOS;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::RECENT_BOS), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto MABOS = paramList[2 * (i++) + 1].toDouble();
	if (MABOS != _MABOS)
	{
		_MABOS = MABOS;
		QModelIndex modelIndex = index(static_cast<int>(CombineCurveParameter::MA_BOS), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
}

void CombineCurve::setFittingParameter(CombineCurveParameter key_, double value_)
{
	setData(index(static_cast<int>(key_), 0), value_);
}

int CombineCurve::rowCount(const QModelIndex &parent) const
{
	return int(CombineCurveParameter::COLUMN_NUMBER);
}

int CombineCurve::columnCount(const QModelIndex &parent) const
{
	return 1;
}

QVariant CombineCurve::data(const QModelIndex &index, int role) const
{
	QString SpotCalculationMethodText[] = { "EqualWeight", "QuoteVolumeWeight", "TradePrice", "TradePriceWithVolumeWeight" };
	QString BaseChoiceText[] = { "UnderlyingActuals", "CorrespondFutures" };

	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<CombineCurveParameter>(index.row()))
		{
		case CombineCurveParameter::CC:
			return _cc;
		case CombineCurveParameter::DC:
			return _dc;
		case CombineCurveParameter::PC:
			return _pc;
		case CombineCurveParameter::SC:
			return _sc;
		case CombineCurveParameter::UC:
			return _uc;
		case CombineCurveParameter::VC:
			return _vc;
		case CombineCurveParameter::DSM:
			return _dsm;
		case CombineCurveParameter::USM:
			return _usm;
		case CombineCurveParameter::KUP:
			return _kup;
		case CombineCurveParameter::KDOWN:
			return _kdown;
		case CombineCurveParameter::FREQ:
			return _freq;
		case CombineCurveParameter::MA:
			return _ma;
		case CombineCurveParameter::SPOT_CALC_METHOD:
			return SpotCalculationMethodText[_spotCalculationMethod];
		case CombineCurveParameter::BASE_CHOICE:
			return BaseChoiceText[_baseChoice];
		case CombineCurveParameter::RECENT_BOS:
			return _recentBOS;
		case CombineCurveParameter::MA_BOS:
			return _MABOS;
		default:
			return QVariant();
		}
		break;
	default:
		break;
	}
	return QVariant();
}

QVariant CombineCurve::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Horizontal:
			switch (section)
			{
			case 0:
				return "Value";
			default:
				return QVariant();
			}
			break;
		case Qt::Vertical:
			switch (static_cast<CombineCurveParameter>(section))
			{
			case CombineCurveParameter::CC:
				return "cc";
			case CombineCurveParameter::DC:
				return "dc";
			case CombineCurveParameter::PC:
				return "pc";
			case CombineCurveParameter::SC:
				return "sc";
			case CombineCurveParameter::UC:
				return "uc";
			case CombineCurveParameter::VC:
				return "vc";
			case CombineCurveParameter::DSM:
				return "dsm";
			case CombineCurveParameter::USM:
				return "usm";
			case CombineCurveParameter::KUP:
				return "kup";
			case CombineCurveParameter::KDOWN:
				return "kdown";
			case CombineCurveParameter::FREQ:
				return "freq";
			case CombineCurveParameter::MA:
				return "MA";
			case CombineCurveParameter::SPOT_CALC_METHOD:
				return "SPOT_METHOD";
			case CombineCurveParameter::BASE_CHOICE:
				return "BASE_CHOICE";
			case CombineCurveParameter::RECENT_BOS:
				return "RECENT BOS";
			case CombineCurveParameter::MA_BOS:
				return "MA BOS";
			default:
				return QVariant();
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

bool CombineCurve::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	switch (static_cast<CombineCurveParameter>(index.row()))
	{
	case CombineCurveParameter::CC:
		_cc = value.toDouble();
		break;
	case CombineCurveParameter::DC:
		_dc = value.toDouble();
		break;
	case CombineCurveParameter::PC:
		_pc = value.toDouble();
		break;
	case CombineCurveParameter::SC:
		_sc = value.toDouble();
		break;
	case CombineCurveParameter::UC:
		_uc = value.toDouble();
		break;
	case CombineCurveParameter::VC:
		_vc = value.toDouble();
		break;
	case CombineCurveParameter::DSM:
		_dsm = value.toDouble();
		break;
	case CombineCurveParameter::USM:
		_usm = value.toDouble();
		break;
	case CombineCurveParameter::KUP:
		_kup = value.toDouble();
		break;
	case CombineCurveParameter::KDOWN:
		_kdown = value.toDouble();
		break;
	case CombineCurveParameter::FREQ:
		_freq = value.toInt();
		break;
	case CombineCurveParameter::MA:
		_ma = value.toInt();
		break;
	case CombineCurveParameter::SPOT_CALC_METHOD:
		_spotCalculationMethod = value.toInt();
		break;
	case CombineCurveParameter::BASE_CHOICE:
		_baseChoice = value.toInt();
		break;
	default:
		break;
	}
	emit dataChanged(index, index);
	return true;
}

Qt::ItemFlags CombineCurve::flags(const QModelIndex &index) const
{
	auto row = static_cast<CombineCurveParameter>(index.row());
	if (row == CombineCurveParameter::RECENT_BOS || row == CombineCurveParameter::MA_BOS)
	{
		return QAbstractTableModel::flags(index);
	}
	else
	{
		return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
	}
}