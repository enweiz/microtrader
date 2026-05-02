#include <QRegularExpression>

#include "EnhancedWingCurveVC.h"

QString EnhancedWingCurveVC::getParameters() const
{
	QMap<QString, double> fittingParameters;
	QString returnValue;
	QTextStream ss(&returnValue);
	ss << WingModelCurve::getParameters()
		<< "relativeChangeLimit~" << _relativeChangeLimit << ";";
	return returnValue;
}
void EnhancedWingCurveVC::setParameters(QString paramStr_)
{
	WingModelCurve::setParameters(paramStr_);
	QHash<QString, QString> parameterHash;
	for (auto keyValue : paramStr_.split(';', QString::SkipEmptyParts))
	{
		auto keyValueList = keyValue.split('~', QString::SkipEmptyParts);
		if (keyValueList.size() == 2)
		{
			parameterHash[keyValueList[0]] = keyValueList[1];
		}
	}
	auto relativeChangeLimit = parameterHash["relativeChangeLimit"].toDouble();
	if (relativeChangeLimit != _relativeChangeLimit)
	{
		_relativeChangeLimit = relativeChangeLimit;
		QModelIndex modelIndex = index(static_cast<int>(EnhancedWingCurveVCParameter::RelativeChangeLimit), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
}


void EnhancedWingCurveVC::setFittingParameter(EnhancedWingCurveVCParameter key_, double value_)
{
	setData(index(static_cast<int>(key_), 0), value_);
}


int EnhancedWingCurveVC::rowCount(const QModelIndex &parent) const
{
	return int(EnhancedWingCurveVCParameter::COUNT);
}
QVariant EnhancedWingCurveVC::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<EnhancedWingCurveVCParameter>(index.row()))
		{
		case EnhancedWingCurveVCParameter::CC:
		case EnhancedWingCurveVCParameter::DC:
		case EnhancedWingCurveVCParameter::PC:
		case EnhancedWingCurveVCParameter::SC:
		case EnhancedWingCurveVCParameter::UC:
		case EnhancedWingCurveVCParameter::VC:
		case EnhancedWingCurveVCParameter::DSM:
		case EnhancedWingCurveVCParameter::USM:
		case EnhancedWingCurveVCParameter::KDOWN:
		case EnhancedWingCurveVCParameter::KUP:
			return WingModelCurve::data(index, role);
		case EnhancedWingCurveVCParameter::RelativeChangeLimit:
			return _relativeChangeLimit;
		default:
			return QVariant();
		}
		break;
	default:
		break;
	}
	return QVariant();
}
QVariant EnhancedWingCurveVC::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Vertical:
			switch (static_cast<EnhancedWingCurveVCParameter>(section))
			{
			case EnhancedWingCurveVCParameter::CC:
			case EnhancedWingCurveVCParameter::DC:
			case EnhancedWingCurveVCParameter::PC:
			case EnhancedWingCurveVCParameter::SC:
			case EnhancedWingCurveVCParameter::UC:
			case EnhancedWingCurveVCParameter::VC:
			case EnhancedWingCurveVCParameter::DSM:
			case EnhancedWingCurveVCParameter::USM:
			case EnhancedWingCurveVCParameter::KDOWN:
			case EnhancedWingCurveVCParameter::KUP:
				return WingModelCurve::headerData(section, orientation, role);
			case EnhancedWingCurveVCParameter::RelativeChangeLimit:
				return "Rel.Chg.Limit";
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
	return WingModelCurve::headerData(section, orientation, role);
}
bool EnhancedWingCurveVC::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	bool convertSuccess;
	double newvalue = value.toDouble(&convertSuccess);
	if (!convertSuccess) return false;
	switch (static_cast<EnhancedWingCurveVCParameter>(index.row()))
	{
	case EnhancedWingCurveVCParameter::RelativeChangeLimit:
		_relativeChangeLimit = newvalue;
		break;
	default:
		return WingModelCurve::setData(index, value, role);
		break;
	}
	emit dataChanged(index, index);
	return true;
}
