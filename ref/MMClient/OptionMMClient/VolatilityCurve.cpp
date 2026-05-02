#include "VolatilityCurve.h"
#include <QRegularExpression>

QHash<QString, double> VolatilityCurve::parseParameterString(QString paramStr_)
{
	QHash<QString, double> paramMap;
	auto paramList = paramStr_.split(QRegularExpression("[;~]"), QString::SkipEmptyParts);
	for (int i = 0; i < paramList.size() / 2; ++i)
	{
		paramMap[paramList[i * 2]] = paramList[i * 2 + 1].toDouble();
	}
	return paramMap;
}

void VolatilityCurve::onAutoFitCurveChange(bool isAutoFitting_)
{
	isAutoFitCurve = isAutoFitting_;
}

void VolatilityCurve::onAutoFitOffsetChange(bool isAutoFitting_)
{
	isAutoFitOffset = isAutoFitting_;
}

void VolatilityCurve::onFutureReferenceFixedChange(bool isFutureReferenceFixed_)
{
	isFutureReferenceFixed = isFutureReferenceFixed_;
}

void VolatilityCurve::onRefitRequestedChange(bool refitRequested_)
{
	refitRequested = refitRequested_;
}
void VolatilityCurve::onMinSpotChange(double minSpot_)
{
	minSpot = minSpot_;
}

void VolatilityCurve::onMaxSpotChange(double maxSpot_)
{
	maxSpot = maxSpot_;
}

void VolatilityCurve::onMinSigmaChange(double minSigma_)
{
	minSigma = minSigma_;
}

void VolatilityCurve::onMaxSigmaChange(double maxSigma_)
{
	maxSigma = maxSigma_;
}

void VolatilityCurve::onFutureReferenceChange(double futureReference_)
{
	futureReference = futureReference_;
}
