#include <QRegularExpression>
#include <limits>
#include <QMessageBox>

#include "EnhancedWingCurveVCSC.h"
#include "InstrumentDataModel.h"
#include "OptionPricingUtilities.h"
#include "AbnormalNoticeDataModel.h"

EnhancedWingCurveVCSC::EnhancedWingCurveVCSC(): WingModelCurve()
{
	_OKColor = QColor(Qt::green);
	_OKColor.setAlpha(64);
	_failColor = QColor(Qt::red);
	_failColor.setAlpha(64);

	connect(this, &EnhancedWingCurveVCSC::autoFitCurveChanged, this, &EnhancedWingCurveVCSC::onRefreshFitAbnormalCondition);
	connect(this, &EnhancedWingCurveVCSC::successFitFlagChange, this, &EnhancedWingCurveVCSC::onRefreshFitAbnormalCondition);
}

void EnhancedWingCurveVCSC::onRefreshFitAbnormalCondition(double flag_)
{
	if (isApplied)
	{
		AbnormalNoticeDataModel::getInstance().setVolatilityFitCondition(exchangeId, underlyingId, expiryDate, _successFitFlag, isAutoFitCurve);
	}
}

QString EnhancedWingCurveVCSC::getParameters() const
{
	QString returnValue;
	QTextStream ss(&returnValue);
	ss << WingModelCurve::getParameters()
		<< "relativeVCChangeLimit~" << _relativeVCChangeLimit << ";"
		<< "relativeSCChangeLimit~" << _relativeSCChangeLimit << ";"
		<< "successFitFlag~" << _successFitFlag << ";";
	return returnValue;
}

void EnhancedWingCurveVCSC::setParameters(QString paramStr_)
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
	auto relativeVCChangeLimit = parameterHash["relativeVCChangeLimit"].toDouble();
	if (relativeVCChangeLimit != _relativeVCChangeLimit)
	{
		_relativeVCChangeLimit = relativeVCChangeLimit;
		QModelIndex modelIndex = index(static_cast<int>(EnhancedWingCurveVCSCParameter::RelativeVCChangeLimit), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	auto relativeSCChangeLimit = parameterHash["relativeSCChangeLimit"].toDouble();
	if (relativeSCChangeLimit != _relativeSCChangeLimit)
	{
		_relativeSCChangeLimit = relativeSCChangeLimit;
		QModelIndex modelIndex = index(static_cast<int>(EnhancedWingCurveVCSCParameter::RelativeSCChangeLimit), 0);
		emit dataChanged(modelIndex, modelIndex);
	}
	bool successFitFlag = parameterHash["successFitFlag"].toInt();
	if (successFitFlag != _successFitFlag)
	{
		_successFitFlag = successFitFlag;
		QModelIndex upModelIndex = index(static_cast<int>(EnhancedWingCurveVCSCParameter::RelativeVCChangeLimit), 0);
		QModelIndex downModelIndex = index(static_cast<int>(EnhancedWingCurveVCSCParameter::RelativeSCChangeLimit), 0);
		emit dataChanged(upModelIndex, downModelIndex);
		emit successFitFlagChange(_successFitFlag);
	}
}

void EnhancedWingCurveVCSC::setFittingParameter(EnhancedWingCurveVCSCParameter key_, double value_)
{
	setData(index(static_cast<int>(key_), 0), value_);
}

int EnhancedWingCurveVCSC::rowCount(const QModelIndex &parent) const
{
	return int(EnhancedWingCurveVCSCParameter::COUNT);
}

QVariant EnhancedWingCurveVCSC::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	switch (role)
	{
	case Qt::DisplayRole:
		switch (static_cast<EnhancedWingCurveVCSCParameter>(index.row()))
		{
		case EnhancedWingCurveVCSCParameter::CC:
		case EnhancedWingCurveVCSCParameter::DC:
		case EnhancedWingCurveVCSCParameter::PC:
		case EnhancedWingCurveVCSCParameter::SC:
		case EnhancedWingCurveVCSCParameter::UC:
		case EnhancedWingCurveVCSCParameter::VC:
		case EnhancedWingCurveVCSCParameter::DSM:
		case EnhancedWingCurveVCSCParameter::USM:
		case EnhancedWingCurveVCSCParameter::KDOWN:
		case EnhancedWingCurveVCSCParameter::KUP:
			return WingModelCurve::data(index, role);
		case EnhancedWingCurveVCSCParameter::RelativeVCChangeLimit:
			return _relativeVCChangeLimit;
		case EnhancedWingCurveVCSCParameter::RelativeSCChangeLimit:
			return _relativeSCChangeLimit;
		default:
			return QVariant();
		}
		break;
	case Qt::BackgroundColorRole:
		switch (static_cast<EnhancedWingCurveVCSCParameter>(index.row()))
		{
		case EnhancedWingCurveVCSCParameter::VC:
		case EnhancedWingCurveVCSCParameter::SC:
			if (_successFitFlag)
			{
				return _OKColor;
			}
			else
			{
				return _failColor;
			}
			break;
		default:
			break;
		}
	default:
		break;
	}
	return QVariant();
}

QVariant EnhancedWingCurveVCSC::headerData(int section, Qt::Orientation orientation, int role) const
{
	switch (role)
	{
	case Qt::DisplayRole:
		switch (orientation)
		{
		case Qt::Vertical:
			switch (static_cast<EnhancedWingCurveVCSCParameter>(section))
			{
			case EnhancedWingCurveVCSCParameter::CC:
			case EnhancedWingCurveVCSCParameter::DC:
			case EnhancedWingCurveVCSCParameter::PC:
			case EnhancedWingCurveVCSCParameter::SC:
			case EnhancedWingCurveVCSCParameter::UC:
			case EnhancedWingCurveVCSCParameter::VC:
			case EnhancedWingCurveVCSCParameter::DSM:
			case EnhancedWingCurveVCSCParameter::USM:
			case EnhancedWingCurveVCSCParameter::KDOWN:
			case EnhancedWingCurveVCSCParameter::KUP:
				return WingModelCurve::headerData(section, orientation, role);
			case EnhancedWingCurveVCSCParameter::RelativeVCChangeLimit:
				return "VC Rel.Chg.Limit";
			case EnhancedWingCurveVCSCParameter::RelativeSCChangeLimit:
				return "SC Ang.Chg.Limit/deg";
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

bool EnhancedWingCurveVCSC::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid()) return false;
	bool convertSuccess;
	double newvalue = value.toDouble(&convertSuccess);
	if (!convertSuccess) return false;
	switch (static_cast<EnhancedWingCurveVCSCParameter>(index.row()))
	{
	case EnhancedWingCurveVCSCParameter::RelativeVCChangeLimit:
		_relativeVCChangeLimit = newvalue;
		break;
	case EnhancedWingCurveVCSCParameter::RelativeSCChangeLimit:
		_relativeSCChangeLimit = newvalue;
		break;
	default:
		WingModelCurve::setData(index, value, role);
		if (isAutoFitCurve) preAutoFit();
		return true;
	}
	emit dataChanged(index, index);
	return true;
}

void EnhancedWingCurveVCSC::onAutoFitCurveChange(bool isAutoFitting_)
{
	VolatilityCurve::onAutoFitCurveChange(isAutoFitting_);
	if (isAutoFitCurve) preAutoFit();
}

void EnhancedWingCurveVCSC::onFutureReferenceChange(double futureReference_)
{
	VolatilityCurve::onFutureReferenceChange(futureReference_);
	if (isAutoFitCurve) preAutoFit();
}

void EnhancedWingCurveVCSC::preAutoFit()
{
	fitCurve();

	auto vcIndex = QAbstractTableModel::index(static_cast<int>(EnhancedWingCurveVCSCParameter::VC), 0);
	auto scIndex = QAbstractTableModel::index(static_cast<int>(EnhancedWingCurveVCSCParameter::SC), 0);
	emit dataChanged(vcIndex, scIndex);
}

QVector<EnhancedWingCurveVCSC::FitData> EnhancedWingCurveVCSC::getFitData()
{
	QVector<FitData> fitInputData;
	int numOfNonzeroVega = 0;

	////debug
	//QString fitStr = "";

	auto& instruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, underlyingId, expiryDate);
	for (auto& pair : instruments)
	{
		auto& callInstrument = pair.first;
		auto& putInstrument = pair.second;

		double strike;
		if (putInstrument)
		{
			strike = (double)putInstrument->strike / putInstrument->minTickMultiplier;
		}
		else if (callInstrument)
		{
			strike = (double)callInstrument->strike / callInstrument->minTickMultiplier;
		}
		else
		{
			continue;
		}

		QVector<double> sigmaVec;
		bool putValidFlag = false;
		double putBidSigma, putAskSigma;
		if (putInstrument)
		{
			if (!(putInstrument->isDeleted) && !(putInstrument->isExcludeFromCurveFitting) && !(putInstrument->isResponding))
			{
				putValidFlag = true;
				if (putInstrument->marketBidVolume == 0 || putInstrument->bidImpliedVolatility < 0.0)
				{
					putBidSigma = 0.0;
				}
				else
				{
					putBidSigma = putInstrument->bidImpliedVolatility;
				}
				sigmaVec.push_back(putBidSigma);

				if (putInstrument->marketAskVolume == 0 || putInstrument->askImpliedVolatility < 0.0)
				{
					putAskSigma = std::numeric_limits<double>::max();
				}
				else
				{
					putAskSigma = putInstrument->askImpliedVolatility;
				}
				sigmaVec.push_back(putAskSigma);
			}
		}
		bool callValidFlag = false;
		double callBidSigma, callAskSigma;
		if (callInstrument)
		{
			if (!(callInstrument->isDeleted) && !(callInstrument->isExcludeFromCurveFitting) && !(callInstrument->isResponding))
			{
				callValidFlag = true;
				if (callInstrument->marketBidVolume == 0 || callInstrument->bidImpliedVolatility < 0.0)
				{
					callBidSigma = 0.0;
				}
				else
				{
					callBidSigma = callInstrument->bidImpliedVolatility;
				}
				sigmaVec.push_back(callBidSigma);

				if (callInstrument->marketAskVolume == 0 || callInstrument->askImpliedVolatility < 0.0)
				{
					callAskSigma = std::numeric_limits<double>::max();
				}
				else
				{
					callAskSigma = callInstrument->askImpliedVolatility;
				}
				sigmaVec.push_back(callAskSigma);
			}
		}

		if (sigmaVec.empty()) continue;
		qSort(sigmaVec);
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
		if ((bidSigma == 0 && askSigma == 0)
			|| askSigma == std::numeric_limits<double>::max()
			|| bidSigma == std::numeric_limits<double>::max())
			continue;

		double volatility, vega;
		if (putValidFlag)
		{
			volatility = putInstrument->theoreticalVolatility;
			vega = volatility > 0 ? OptionPricingUtilities::getVega(*putInstrument) : 0.0;
		}
		else if(callValidFlag)
		{
			volatility = callInstrument->theoreticalVolatility;
			vega = volatility > 0 ? OptionPricingUtilities::getVega(*callInstrument) : 0.0;
		}
		else
		{
			continue;
		}

		FitData fitData;
		fitData.strike = strike;
		fitData.vega = vega;
		fitData.sigma = (bidSigma + askSigma) * 0.5;
		if (fitData.vega != 0) numOfNonzeroVega++;
		fitInputData.push_back(fitData);

		//fitStr += "strike=" + QString::number(strike) + ", vega=" + QString::number(vega) + ", sigma=" + QString::number(fitData.sigma) + ", askSigma=" + QString::number(askSigma) + ", bidSigma=" + QString::number(bidSigma) + "\n";
	}

	//auto box = new QMessageBox(QMessageBox::Warning, "fitData", fitStr, QMessageBox::Ok);
	//box->exec();

	if (numOfNonzeroVega == 0)
	{
		return QVector<FitData>();
	}
	else
	{
		return fitInputData;
	}
}

void EnhancedWingCurveVCSC::fitCurve()
{
	auto& fitInputData = getFitData();

	if (fitInputData.empty()) return;

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0;
	for (auto& data : fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBi(data.strike);

		X1 += vegaSquare * A*A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (B - data.sigma)*A;
		X5 += vegaSquare * (B - data.sigma);
	}
	if (X3 == 0) return;
	double denominator = X2 * X2 - X1 * X3;
	if (denominator == 0) return;
	double newvc = (X1*X5 - X2 * X4) / denominator;
	double newsc = (X3*X4 - X2 * X5) / denominator;

	_vc = newvc;
	_sc = newsc;
}

double EnhancedWingCurveVCSC::getAi(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return lnX + (-0.5*_dc + lnX * (1.0 - 0.5*lnX / _dc)) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return 0.5*_dc*(2.0 + _dsm);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return lnX + (-0.5*_uc + lnX * (1.0 - 0.5*lnX / _uc)) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return 0.5*_uc*(2.0 + _usm);
	return std::numeric_limits<double>::min();
}

double EnhancedWingCurveVCSC::getBi(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return _pc * lnX*lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return _cc * lnX*lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -_pc * _dc*_dc + 2.0*_pc*_dc*lnX
		+ (0.5*_dc*_kdown - _pc * _dc*_dc + lnX * (2.0*_pc*_dc - _kdown + lnX * (0.5*_kdown / _dc - _pc))) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return -_dc * _kdown + _kdown * lnX + _pc * _dc*_dc + _dsm * (-0.5*_dc*_kdown + _pc * _dc*_dc);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -_cc * _uc*_uc + 2.0*_cc*_uc*lnX
		+ (0.5*_uc*_kup - _cc * _uc*_uc + lnX * (2.0*_cc*_uc - _kup + lnX * (0.5*_kup / _uc - _cc))) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return -_uc * _kup + _kup * lnX + _cc * _uc*_uc + _usm * (-0.5*_uc*_kup + _cc * _uc*_uc);
	return std::numeric_limits<double>::min();
}

void EnhancedWingCurveVCSC::fitCCCurve(double x, double y)
{
	auto& fitInputData = getFitData();
	if (fitInputData.empty()) return;

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0, X6 = 0.0, X7 = 0.0;
	double Y1 = getAi(x), Y2 = getBiCC(x), Y3 = getCiCC(x) - y;
	for (auto& data : fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBiCC(data.strike);
		double C = getCiCC(data.strike);

		X1 += vegaSquare * A*A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (C - data.sigma)*A;
		X5 += vegaSquare * (C - data.sigma);
		X6 += vegaSquare * B*A;
		X7 += vegaSquare * B;
	}
	if (X3 == 0) return;
	double denominator = -X2 * X6 + X1 * X7 + X3 * X6*Y1 - X2 * X7*Y1 + X2 * X2*Y2 - X1 * X3*Y2;
	if (denominator == 0) return;
	double newvc = -(X5*X6*Y1 - X4 * X7*Y1 + X2 * X4*Y2 - X1 * X5*Y2 - X2 * X6*Y3 + X1 * X7*Y3) / denominator;
	double newsc = -(-X5 * X6 + X4 * X7 - X3 * X4*Y2 + X2 * X5*Y2 + X3 * X6*Y3 - X2 * X7*Y3) / denominator;
	double newcc = -(-X2*X4 + X1 * X5 + X3 * X4*Y1 - X2 * X5*Y1 + X2 * X2*Y3 - X1 * X3*Y3) / denominator;

	_vc = newvc;
	_sc = newsc;
	_cc = newcc;
}

double EnhancedWingCurveVCSC::getBiCC(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX > 0.0) && (lnX <= _uc))
		return lnX * lnX;
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return 2.0*lnX*_uc*(1.0 + 1.0 / _usm) - _uc * _uc*(1.0 + 1.0 / _usm) - lnX * lnX / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return _uc * _uc*(1.0 + _usm);
	else
		return 0.0;
}

double EnhancedWingCurveVCSC::getCiCC(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return _pc * lnX*lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return 0.0;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -_pc * _dc*_dc + 2.0*_pc*_dc*lnX
		+ (0.5*_dc*_kdown - _pc * _dc*_dc + lnX * (2.0*_pc*_dc - _kdown + lnX * (0.5*_kdown / _dc - _pc))) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return -_dc * _kdown + _kdown * lnX + _pc * _dc*_dc + _dsm * (-0.5*_dc*_kdown + _pc * _dc*_dc);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return (0.5*_uc*_kup + lnX * (-_kup + lnX * 0.5*_kup / _uc)) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return -_uc * _kup + _kup * lnX - _usm * 0.5*_uc*_kup;
	return std::numeric_limits<double>::min();
}

void EnhancedWingCurveVCSC::fitPCCurve(double x, double y)
{
	auto& fitInputData = getFitData();
	if (fitInputData.empty()) return;

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0, X6 = 0.0, X7 = 0.0;
	double Y1 = getAi(x), Y2 = getBiPC(x), Y3 = getCiPC(x) - y;
	for (auto& data : fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBiPC(data.strike);
		double C = getCiPC(data.strike);

		X1 += vegaSquare * A*A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (C - data.sigma)*A;
		X5 += vegaSquare * (C - data.sigma);
		X6 += vegaSquare * B*A;
		X7 += vegaSquare * B;
	}
	if (X3 == 0) return;
	double denominator = -X2 * X6 + X1 * X7 + X3 * X6*Y1 - X2 * X7*Y1 + X2 * X2*Y2 - X1 * X3*Y2;
	if (denominator == 0) return;
	double newvc = -(X5*X6*Y1 - X4 * X7*Y1 + X2 * X4*Y2 - X1 * X5*Y2 - X2 * X6*Y3 + X1 * X7*Y3) / denominator;
	double newsc = -(-X5 * X6 + X4 * X7 - X3 * X4*Y2 + X2 * X5*Y2 + X3 * X6*Y3 - X2 * X7*Y3) / denominator;
	double newpc = -(-X2 * X4 + X1 * X5 + X3 * X4*Y1 - X2 * X5*Y1 + X2 * X2*Y3 - X1 * X3*Y3) / denominator;

	_vc = newvc;
	_sc = newsc;
	_pc = newpc;
}

double EnhancedWingCurveVCSC::getBiPC(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return lnX * lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return 2.0*lnX*_dc*(1.0 + 1.0 / _dsm) - _dc * _dc*(1.0 + 1.0 / _dsm) - lnX * lnX / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return _dc * _dc*(1.0 + _dsm);
	else
		return 0.0;
}

double EnhancedWingCurveVCSC::getCiPC(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return 0.0;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return _cc * lnX*lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return (0.5*_dc*_kdown + lnX * (-_kdown + lnX * 0.5*_kdown / _dc)) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return -_dc * _kdown + _kdown * lnX - _dsm * 0.5*_dc*_kdown;
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -_cc * _uc*_uc + 2.0*_cc*_uc*lnX
		+ (0.5*_uc*_kup - _cc * _uc*_uc + lnX * (2.0*_cc*_uc - _kup + lnX * (0.5*_kup / _uc - _cc))) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return -_uc * _kup + _kup * lnX + _cc * _uc*_uc + _usm * (-0.5*_uc*_kup + _cc * _uc*_uc);
	return std::numeric_limits<double>::min();
}

void EnhancedWingCurveVCSC::fitKupCurve(double x, double y)
{
	auto& fitInputData = getFitData();
	if (fitInputData.empty()) return;

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0, X6 = 0.0, X7 = 0.0;
	double Y1 = getAi(x), Y2 = getBiKup(x), Y3 = getCiKup(x) - y;
	for (auto& data : fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBiKup(data.strike);
		double C = getCiKup(data.strike);

		X1 += vegaSquare * A*A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (C - data.sigma)*A;
		X5 += vegaSquare * (C - data.sigma);
		X6 += vegaSquare * B*A;
		X7 += vegaSquare * B;
	}
	if (X3 == 0) return;
	double denominator = -X2 * X6 + X1 * X7 + X3 * X6*Y1 - X2 * X7*Y1 + X2 * X2*Y2 - X1 * X3*Y2;
	if (denominator == 0) return;
	double newvc = -(X5*X6*Y1 - X4 * X7*Y1 + X2 * X4*Y2 - X1 * X5*Y2 - X2 * X6*Y3 + X1 * X7*Y3) / denominator;
	double newsc = -(-X5 * X6 + X4 * X7 - X3 * X4*Y2 + X2 * X5*Y2 + X3 * X6*Y3 - X2 * X7*Y3) / denominator;
	double newkup = -(-X2 * X4 + X1 * X5 + X3 * X4*Y1 - X2 * X5*Y1 + X2 * X2*Y3 - X1 * X3*Y3) / denominator;

	_vc = newvc;
	_sc = newsc;
	_kup = newkup;
}

double EnhancedWingCurveVCSC::getBiKup(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -lnX / _usm + lnX * lnX / (2.0*_uc*_usm) + _uc / (2.0*_usm);
	else if (lnX > _uc * (1.0 + _usm))
		return lnX - 0.5*_uc*(2.0 + _usm);
	else
		return 0.0;
}

double EnhancedWingCurveVCSC::getCiKup(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return _pc * lnX*lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return _cc * lnX*lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -_pc * _dc*_dc + 2.0*_pc*_dc*lnX
		+ (0.5*_dc*_kdown - _pc * _dc*_dc + lnX * (2.0*_pc*_dc - _kdown + lnX * (0.5*_kdown / _dc - _pc))) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return -_dc * _kdown + _kdown * lnX + _pc * _dc*_dc + _dsm * (-0.5*_dc*_kdown + _pc * _dc*_dc);
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -_cc * _uc*_uc + 2.0*_cc*_uc*lnX
		+ (-_cc * _uc*_uc + lnX * (2.0*_cc*_uc - lnX * _cc)) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return _cc * _uc*_uc + _usm * _cc * _uc*_uc;
	return std::numeric_limits<double>::min();
}

void EnhancedWingCurveVCSC::fitKdownCurve(double x, double y)
{
	auto& fitInputData = getFitData();
	if (fitInputData.empty()) return;

	double X1 = 0.0, X2 = 0.0, X3 = 0.0, X4 = 0.0, X5 = 0.0, X6 = 0.0, X7 = 0.0;
	double Y1 = getAi(x), Y2 = getBiKdown(x), Y3 = getCiKdown(x) - y;
	for (auto& data : fitInputData)
	{
		double vegaSquare = data.vega * data.vega;
		double A = getAi(data.strike);
		double B = getBiKdown(data.strike);
		double C = getCiKdown(data.strike);

		X1 += vegaSquare * A*A;
		X2 += vegaSquare * A;
		X3 += vegaSquare;
		X4 += vegaSquare * (C - data.sigma)*A;
		X5 += vegaSquare * (C - data.sigma);
		X6 += vegaSquare * B*A;
		X7 += vegaSquare * B;
	}
	if (X3 == 0) return;
	double denominator = -X2 * X6 + X1 * X7 + X3 * X6*Y1 - X2 * X7*Y1 + X2 * X2*Y2 - X1 * X3*Y2;
	if (denominator == 0) return;
	double newvc = -(X5*X6*Y1 - X4 * X7*Y1 + X2 * X4*Y2 - X1 * X5*Y2 - X2 * X6*Y3 + X1 * X7*Y3) / denominator;
	double newsc = -(-X5 * X6 + X4 * X7 - X3 * X4*Y2 + X2 * X5*Y2 + X3 * X6*Y3 - X2 * X7*Y3) / denominator;
	double newkdown = -(-X2 * X4 + X1 * X5 + X3 * X4*Y1 - X2 * X5*Y1 + X2 * X2*Y3 - X1 * X3*Y3) / denominator;

	_vc = newvc;
	_sc = newsc;
	_kdown = newkdown;
}

double EnhancedWingCurveVCSC::getBiKdown(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -lnX / _dsm + lnX * lnX / (2.0*_dc*_dsm) + _dc / (2.0*_dsm);
	else if (lnX <= _dc * (1.0 + _dsm))
		return lnX - 0.5*_dc*(2.0 + _dsm);
	else
		return 0.0;
}

double EnhancedWingCurveVCSC::getCiKdown(double strike)
{
	auto lnX = log(strike / futureReference);
	if ((lnX <= 0.0) && (lnX > _dc))
		return _pc * lnX*lnX;
	else if ((lnX > 0.0) && (lnX <= _uc))
		return _cc * lnX*lnX;
	else if ((lnX <= _dc) && (lnX > _dc * (1.0 + _dsm)))
		return -_pc * _dc*_dc + 2.0*_pc*_dc*lnX
		+ (-_pc * _dc*_dc + lnX * (2.0*_pc*_dc - lnX * _pc)) / _dsm;
	else if (lnX <= _dc * (1.0 + _dsm))
		return _pc * _dc*_dc + _dsm * _pc * _dc*_dc;
	else if ((lnX > _uc) && (lnX <= _uc * (1.0 + _usm)))
		return -_cc * _uc*_uc + 2.0*_cc*_uc*lnX
		+ (0.5*_uc*_kup - _cc * _uc*_uc + lnX * (2.0*_cc*_uc - _kup + lnX * (0.5*_kup / _uc - _cc))) / _usm;
	else if (lnX > _uc * (1.0 + _usm))
		return -_uc * _kup + _kup * lnX + _cc * _uc*_uc + _usm * (-0.5*_uc*_kup + _cc * _uc*_uc);
	return std::numeric_limits<double>::min();
}