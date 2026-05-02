#include <QRegularExpression>
#include <limits>

#include "RestrainedMarketImpliedCurve.h"
#include "InstrumentDataModel.h"
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include <QComboBox>
RestrainedMarketImpliedCurveDelegate::RestrainedMarketImpliedCurveDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{
}

RestrainedMarketImpliedCurveDelegate::~RestrainedMarketImpliedCurveDelegate()
{
}

QWidget* RestrainedMarketImpliedCurveDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	if (index.row() == (int)RestrainedMarketImpliedCurveParameter::FCN)
	{ 
		auto _model = dynamic_cast<const VolatilityCurve*>(index.model());
		if (_model == Q_NULLPTR) {
			return QStyledItemDelegate::createEditor(parent, option, index);
		}
		ExchangeId exchangeId = _model->exchangeId;
		QString underlyingId = _model->underlyingId;
		QDate expiryDate = _model->expiryDate;
		QVector<QDate> expiryDates 
			= InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlyingId);
		QStringList items;
		items << "";
		for (auto& expiry: expiryDates)
		{
			if (expiry == expiryDate)
			{
				continue;
			}

			auto curves = VolatilityManagerModel::getInstance().getAllCurvesForExpiry(
				exchangeId, underlyingId, expiry);
			for (auto curve : curves)
			{ 
				if (curve->isApplied) {
					items << curve->curveName;
				}
			}  
		} 
		// instrumentid
		QComboBox* combox = new QComboBox(parent);
		combox->setFrame(false);
		combox->installEventFilter(const_cast<RestrainedMarketImpliedCurveDelegate*>(this));
		combox->addItems(items);
		combox->setEditable(false);
		QString followedCurveName = index.data(Qt::DisplayRole).toString();
		int index = 0;
		for (auto& item: items)
		{
			if (item == followedCurveName)
			{
				combox->setCurrentIndex(index);
				break;
			} 
			++index;
		} 
		return combox;
	} 
	return QStyledItemDelegate::createEditor(parent, option, index);
	 
}

void RestrainedMarketImpliedCurveDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
	if (index.row() == (int)RestrainedMarketImpliedCurveParameter::FCN)
	{
		if (QComboBox* combox = qobject_cast<QComboBox*>(editor))
		{
			QString text = index.data(Qt::DisplayRole).toString();
			int i = combox->findText(text);
			combox->setCurrentIndex(i); 
			return;
		}		 
	}
	 
	QStyledItemDelegate::setEditorData(editor, index);
	 
}
void RestrainedMarketImpliedCurveDelegate::setModelData(QWidget *editor, QAbstractItemModel *model
	, const QModelIndex &index) const {

	if (index.row() == (int)RestrainedMarketImpliedCurveParameter::FCN)
	{
		if (QComboBox* combox = qobject_cast<QComboBox*>(editor))
		{
			model->setData(index, combox->currentText()); 
			return;
		}
	}
	QStyledItemDelegate::setModelData(editor, model, index);
}
QString RestrainedMarketImpliedCurve::getParameters() const
{
	QString returnValue;
	QTextStream ss(&returnValue);
	ss << EnhancedWingCurveVCSC::getParameters()
		<< "bandWidth~" << _bandWidth << ";"
		<< "iaf~" << (_iaf?1:0) << ";"
		<< "fr~" << _fr << ";"
		<< "fcn~" << _fcn << ";";
	return returnValue;
}

void RestrainedMarketImpliedCurve::setParameters(QString paramStr_)
{
	EnhancedWingCurveVCSC::setParameters(paramStr_);
	QHash<QString, QString> parameterHash;
	for (auto keyValue : paramStr_.split(';', QString::SkipEmptyParts))
	{
		auto keyValueList = keyValue.split('~', QString::SkipEmptyParts);
		if (keyValueList.size() == 2)
		{
			parameterHash[keyValueList[0]] = keyValueList[1];
		}
	}
	auto bandWidth = parameterHash["bandWidth"].toDouble();
	if (bandWidth != _bandWidth)
	{
		_bandWidth = bandWidth;
		QModelIndex modelIndex = index(static_cast<int>(RestrainedMarketImpliedCurveParameter::BandWidth), 0);
		emit dataChanged(modelIndex, modelIndex);
	} 

	auto iaf = parameterHash["iaf"].toInt() != 0;
	if (iaf != _iaf)
	{
		_iaf = iaf;
		QModelIndex modelIndex = index(static_cast<int>(RestrainedMarketImpliedCurveParameter::IAF), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto fr = parameterHash["fr"].toDouble();
	if (fr != _fr)
	{
		_fr = fr;
		QModelIndex modelIndex = index(static_cast<int>(RestrainedMarketImpliedCurveParameter::FR), 0);
		emit dataChanged(modelIndex, modelIndex);
	}

	auto fcn = parameterHash["fcn"];
	if (fcn != _fcn)
	{
		_fcn = fcn;
		QModelIndex modelIndex = index(static_cast<int>(RestrainedMarketImpliedCurveParameter::FCN), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
}

void RestrainedMarketImpliedCurve::setFittingParameter(RestrainedMarketImpliedCurveParameter key_, double value_)
{
	setData(index(static_cast<int>(key_), 0), value_);
}

int RestrainedMarketImpliedCurve::rowCount(const QModelIndex &parent) const
{
	return int(RestrainedMarketImpliedCurveParameter::COUNT);
}

QVariant RestrainedMarketImpliedCurve::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<RestrainedMarketImpliedCurveParameter>(index.row()))
		{
		case RestrainedMarketImpliedCurveParameter::CC:
		case RestrainedMarketImpliedCurveParameter::DC:
		case RestrainedMarketImpliedCurveParameter::PC:
		case RestrainedMarketImpliedCurveParameter::SC:
		case RestrainedMarketImpliedCurveParameter::UC:
		case RestrainedMarketImpliedCurveParameter::VC:
		case RestrainedMarketImpliedCurveParameter::DSM:
		case RestrainedMarketImpliedCurveParameter::USM:
		case RestrainedMarketImpliedCurveParameter::KDOWN:
		case RestrainedMarketImpliedCurveParameter::KUP:
		case RestrainedMarketImpliedCurveParameter::RelativeVCChangeLimit:
		case RestrainedMarketImpliedCurveParameter::RelativeSCChangeLimit:
			return EnhancedWingCurveVCSC::data(index, role);
		case RestrainedMarketImpliedCurveParameter::BandWidth:
			return _bandWidth;
		case RestrainedMarketImpliedCurveParameter::IAF:
			return _iaf;
		case RestrainedMarketImpliedCurveParameter::FR:
			return _fr;
		case RestrainedMarketImpliedCurveParameter::FCN:
			return _fcn;
		default:
			return QVariant();
		}
		break;
	case Qt::BackgroundColorRole:
		return EnhancedWingCurveVCSC::data(index, role);
	default:
		break;
	}
	return QVariant();
}

QVariant RestrainedMarketImpliedCurve::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Vertical:
			switch (static_cast<RestrainedMarketImpliedCurveParameter>(section))
			{
			case RestrainedMarketImpliedCurveParameter::CC:
			case RestrainedMarketImpliedCurveParameter::DC:
			case RestrainedMarketImpliedCurveParameter::PC:
			case RestrainedMarketImpliedCurveParameter::SC:
			case RestrainedMarketImpliedCurveParameter::UC:
			case RestrainedMarketImpliedCurveParameter::VC:
			case RestrainedMarketImpliedCurveParameter::DSM:
			case RestrainedMarketImpliedCurveParameter::USM:
			case RestrainedMarketImpliedCurveParameter::KDOWN:
			case RestrainedMarketImpliedCurveParameter::KUP:
			case RestrainedMarketImpliedCurveParameter::RelativeVCChangeLimit:
			case RestrainedMarketImpliedCurveParameter::RelativeSCChangeLimit:
				return EnhancedWingCurveVCSC::headerData(section, orientation, role);
			case RestrainedMarketImpliedCurveParameter::BandWidth:
				return "Band Width";
			case RestrainedMarketImpliedCurveParameter::IAF:
				return "Is Auto Follow";
			case RestrainedMarketImpliedCurveParameter::FR:
				return "Follow Rate";
			case RestrainedMarketImpliedCurveParameter::FCN:
				return "Followed Curve";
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

bool RestrainedMarketImpliedCurve::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	switch (static_cast<RestrainedMarketImpliedCurveParameter>(index.row()))
	{
	case RestrainedMarketImpliedCurveParameter::BandWidth:
		{
			bool convertSuccess;
			double newvalue = value.toDouble(&convertSuccess);
			if (!convertSuccess) return false;
			_bandWidth = newvalue;
		}
		break;
	case RestrainedMarketImpliedCurveParameter::IAF:
	{ 

		_iaf = value.toBool();
	}
	break;
	case RestrainedMarketImpliedCurveParameter::FR:
	{
		bool convertSuccess;
		double newvalue = value.toDouble(&convertSuccess);
		if (!convertSuccess) return false;
		_fr = newvalue;
	}
	break;
	case RestrainedMarketImpliedCurveParameter::FCN:
	{ 
		_fcn = value.toString();
	}
	break;
	default:
		EnhancedWingCurveVCSC::setData(index, value, role);
		return true;
	}
	emit dataChanged(index, index);
	return true;
}

double RestrainedMarketImpliedCurve::getY(double strike_, CallPut callPut_) const
{
	auto impliedValue = InstrumentDataModel::getInstance().getImpliedVolForStrike(exchangeId, underlyingId, expiryDate, strike_);
	auto fittedValue = EnhancedWingCurveVCSC::getY(strike_, callPut_);
	if (!impliedValue)
	{
		return fittedValue;
	}
	else
	{
		return std::max(std::min(*impliedValue, fittedValue + _bandWidth), fittedValue - _bandWidth);
	}
}

double RestrainedMarketImpliedCurve::getLowerBound(double strike_, CallPut callPut_) const
{
	return EnhancedWingCurveVCSC::getY(strike_, callPut_) - _bandWidth;
}

double RestrainedMarketImpliedCurve::getUpperBound(double strike_, CallPut callPut_) const
{
	return EnhancedWingCurveVCSC::getY(strike_, callPut_) + _bandWidth;
}

QVector<double> RestrainedMarketImpliedCurve::getStrikes() const
{
	return InstrumentDataModel::getInstance().getStrikesForExpiry(exchangeId, underlyingId, expiryDate);
}