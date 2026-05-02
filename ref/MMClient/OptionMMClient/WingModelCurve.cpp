#include <QRegularExpression>

#include "WingModelCurve.h"

double WingModelCurve::getY(double x, CallPut callPut_) const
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
	return 0.0;
}


double WingModelCurve::getYBackUp(double x, CallPut callPut_) const
{

	double lnx = log(x / old_futureReference);

	if ((lnx <= 0.0) && (lnx > old_dc))
		return old_vc + old_sc * lnx + old_pc * lnx * lnx;
	else if ((lnx > 0.0) && (lnx <= old_uc))
		return old_vc + old_sc * lnx + old_cc * lnx * lnx;
	else if ((lnx <= old_dc) && (lnx > old_dc*(1.0 + old_dsm)))
		return old_vc - (1.0 + 1.0 / old_dsm)* old_pc * old_dc*old_dc - (old_sc - old_kdown)* old_dc / (2.0*old_dsm) + ((1.0 + 1.0 / old_dsm)*(2.0*old_pc * old_dc + old_sc) - old_kdown / old_dsm)*lnx - (old_pc / old_dsm + (old_sc - old_kdown) / (2.0*old_dc*old_dsm))*lnx*lnx;
	else if (lnx <= old_dc * (1.0 + old_dsm))
		return old_vc + old_dc * (2.0 + old_dsm)*(old_sc - old_kdown)*0.5 + (1.0 + old_dsm)*old_pc * old_dc*old_dc + old_kdown * lnx;
	else if ((lnx > old_uc) && (lnx <= old_uc * (1.0 + old_usm)))
		return old_vc - (1.0 + 1.0 / old_usm)*old_cc * old_uc*old_uc - (old_sc - old_kup) * old_uc / (2.0*old_usm) + ((1.0 + 1.0 / old_usm)*(2.0*old_cc * old_uc + old_sc) - old_kup / old_usm)*lnx - (old_cc / old_usm + (old_sc - old_kup) / (2.0*old_uc*old_usm))*lnx*lnx;
	else if (lnx > old_uc*(1.0 + old_usm))
		return old_vc + old_uc * (2.0 + old_usm)*(old_sc - old_kup)*0.5 + (1.0 + old_usm)*old_cc * old_uc*old_uc + old_kup * lnx;
	return 0.0;
}
QString WingModelCurve::getParameters() const
{
	QString returnValue;
	QTextStream ss(&returnValue);
	ss	<< "dc~" << _dc << ";"
		<< "uc~" << _uc << ";"
		<< "dsm~" << _dsm << ";"
		<< "usm~" << _usm << ";"
		<< "vc~" << _vc << ";"
		<< "sc~" << _sc << ";"
		<< "pc~" << _pc << ";"
		<< "cc~" << _cc << ";"
		<< "kdown~" << _kdown << ";"
		<< "kup~" << _kup << ";";
	return returnValue;
}
void WingModelCurve::setParameters(QString paramStr_)
{
	QHash<QString, QString> parameterHash;
	for (auto keyValue : paramStr_.split(';', QString::SkipEmptyParts))
	{
		auto keyValueList = keyValue.split('~', QString::SkipEmptyParts);
		if (keyValueList.size() == 2)
		{
			parameterHash[keyValueList[0]] = keyValueList[1];
		}
	}
	auto dc = parameterHash["dc"].toDouble();
	if (dc != _dc)
	{
		_dc = dc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::DC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto uc = parameterHash["uc"].toDouble();
	if (uc != _uc)
	{
		_uc = uc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::UC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto dsm = parameterHash["dsm"].toDouble();
	if (dsm != _dsm)
	{
		_dsm = dsm;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::DSM), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto usm = parameterHash["usm"].toDouble();
	if (usm != _usm)
	{
		_usm = usm;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::USM), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto vc = parameterHash["vc"].toDouble();
	if (vc != _vc)
	{
		_vc = vc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::VC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto sc = parameterHash["sc"].toDouble();
	if (sc != _sc)
	{
		_sc = sc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::SC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto pc = parameterHash["pc"].toDouble();
	if (pc != _pc)
	{
		_pc = pc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::PC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto cc = parameterHash["cc"].toDouble();
	if (cc != _cc)
	{
		_cc = cc;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::CC), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto kdown = parameterHash["kdown"].toDouble();
	if (kdown != _kdown)
	{
		_kdown = kdown;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::KDOWN), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto kup = parameterHash["kup"].toDouble();
	if (kup != _kup)
	{
		_kup = kup;
		QModelIndex modelIndex = index(static_cast<int>(WingModelCurveParameter::KUP), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
}

void WingModelCurve::setParametersBackUp(const QString& paramStr_)
{ 
	__super::setParametersBackUp(paramStr_);
	QHash<QString, QString> parameterHash;
	for (auto keyValue : paramStr_.split(';', QString::SkipEmptyParts))
	{
		auto keyValueList = keyValue.split('~', QString::SkipEmptyParts);
		if (keyValueList.size() == 2)
		{
			parameterHash[keyValueList[0]] = keyValueList[1];
		}
	}
	auto dc = parameterHash["dc"].toDouble();
	if (dc != old_dc)
	{
		old_dc = dc;
	}
	auto uc = parameterHash["uc"].toDouble();
	if (uc != old_uc)
	{
		old_uc = uc;
	}
	auto dsm = parameterHash["dsm"].toDouble();
	if (dsm != old_dsm)
	{
		old_dsm = dsm;
	}
	auto usm = parameterHash["usm"].toDouble();
	if (usm != old_usm)
	{
		old_usm = usm;
	}
	auto vc = parameterHash["vc"].toDouble();
	if (vc != old_vc)
	{
		old_vc = vc;
	}
	auto sc = parameterHash["sc"].toDouble();
	if (sc != old_sc)
	{
		old_sc = sc;
	}
	auto pc = parameterHash["pc"].toDouble();
	if (pc != old_pc)
	{
		old_pc = pc;
	}
	auto cc = parameterHash["cc"].toDouble();
	if (cc != old_cc)
	{
		old_cc = cc;
	}
	auto kdown = parameterHash["kdown"].toDouble();
	if (kdown != old_kdown)
	{
		old_kdown = kdown; 
	}
	auto kup = parameterHash["kup"].toDouble();
	if (kup != old_kup)
	{
		old_kup = kup; 
	}
}


void WingModelCurve::setFittingParameter(WingModelCurveParameter key_, double value_)
{
	setData(index(static_cast<int>(key_), 0), value_);
}


int WingModelCurve::rowCount(const QModelIndex &parent) const
{
	return 10;
}
int WingModelCurve::columnCount(const QModelIndex &parent) const
{
	return 1;
}
QVariant WingModelCurve::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<WingModelCurveParameter>(index.row()))
		{
		case WingModelCurveParameter::CC:
			return _cc;
		case WingModelCurveParameter::DC:
			return _dc;
		case WingModelCurveParameter::PC:
			return _pc;
		case WingModelCurveParameter::SC:
			return _sc;
		case WingModelCurveParameter::UC:
			return _uc;
		case WingModelCurveParameter::VC:
			return _vc;
		case WingModelCurveParameter::DSM:
			return _dsm;
		case WingModelCurveParameter::USM:
			return _usm;
		case WingModelCurveParameter::KUP:
			return _kup;
		case WingModelCurveParameter::KDOWN:
			return _kdown;
		default:
			return QVariant();
		}
		break;
	default:
		break;
	}
	return QVariant();
}
QVariant WingModelCurve::headerData(int section, Qt::Orientation orientation, int role) const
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
			switch (static_cast<WingModelCurveParameter>(section))
			{
			case WingModelCurveParameter::CC:
				return "cc";
			case WingModelCurveParameter::DC:
				return "dc";
			case WingModelCurveParameter::PC:
				return "pc";
			case WingModelCurveParameter::SC:
				return "sc";
			case WingModelCurveParameter::UC:
				return "uc";
			case WingModelCurveParameter::VC:
				return "vc";
			case WingModelCurveParameter::DSM:
				return "dsm";
			case WingModelCurveParameter::USM:
				return "usm";
			case WingModelCurveParameter::KUP:
				return "kup";
			case WingModelCurveParameter::KDOWN:
				return "kdown";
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
bool WingModelCurve::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	switch (static_cast<WingModelCurveParameter>(index.row()))
	{
	case WingModelCurveParameter::CC:
		_cc = value.toDouble();
		break;
	case WingModelCurveParameter::DC:
		_dc = value.toDouble();
		break;
	case WingModelCurveParameter::PC:
		_pc = value.toDouble();
		break;
	case WingModelCurveParameter::SC:
		_sc = value.toDouble();
		break;
	case WingModelCurveParameter::UC:
		_uc = value.toDouble();
		break;
	case WingModelCurveParameter::VC:
		_vc = value.toDouble();
		break;
	case WingModelCurveParameter::DSM:
		_dsm = value.toDouble();
		break;
	case WingModelCurveParameter::USM:
		_usm = value.toDouble();
		break;
	case WingModelCurveParameter::KUP:
		_kup = value.toDouble();
		break;
	case WingModelCurveParameter::KDOWN:
		_kdown = value.toDouble();
		break;
	default:
		break;
	}
	emit dataChanged(index, index);
	return true;
}
Qt::ItemFlags WingModelCurve::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
}