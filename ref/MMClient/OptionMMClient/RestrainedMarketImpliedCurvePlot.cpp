#include "RestrainedMarketImpliedCurvePlot.h"

RestrainedMarketImpliedCurvePlot::RestrainedMarketImpliedCurvePlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<RestrainedMarketImpliedCurve> volatilityCurve_, QWidget* parent):
	_curve(volatilityCurve_),
	EnhancedWingCurveVCSCPLot(exchange_, underlying_, expiryDate_, volatilityCurve_, parent)
{
}

void RestrainedMarketImpliedCurvePlot::initializeFittedLine()
{
	QColor grayColor = QColor(0, 0, 0, 80);
	QColor redColor = QColor(Qt::darkMagenta);
	redColor.setAlpha(200);

	VolatilityCurvePlot::initializeFittedLine();	
	_upperBoundCurve = new QwtPlotCurve("Lines");
	_upperBoundCurve->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_upperBoundCurve->setPen(grayColor, 1, Qt::DotLine);
	_upperBoundCurve->attach(this);
	_lowerBoundCurve = new QwtPlotCurve("Lines");
	_lowerBoundCurve->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_lowerBoundCurve->setPen(grayColor, 1, Qt::DotLine);
	_lowerBoundCurve->attach(this);
	_theoValueCurve = new QwtPlotCurve("Theo");
	_theoValueCurve->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_theoValueCurve->setPen(redColor, 2);
	_theoValueCurve->attach(this);
}

void RestrainedMarketImpliedCurvePlot::updateFittedCurve()
{
	auto xMin = axisScaleDiv(xBottom).lowerBound();
	auto xMax = axisScaleDiv(xBottom).upperBound();
	int nPoints = 200;
	double dx = (xMax - xMin) / (nPoints);
	double y;
	QPolygonF fittedPoints;
	QPolygonF lowerBoundPoints;
	QPolygonF upperBoundPoints;
	QPolygonF theoValuePoints;

	for (double x = xMin; x < xMax; x += dx)
	{
		y = _curve->EnhancedWingCurveVCSC::getY(x);
		double upperBound = _curve->getUpperBound(x);
		double lowerBound = _curve->getLowerBound(x);
		fittedPoints += QPointF(x, y);
		upperBoundPoints += QPointF(x, upperBound);
		lowerBoundPoints += QPointF(x, lowerBound);
	}
	for (auto strike : _curve->getStrikes())
	{
		double y = _curve->getY(strike);
		theoValuePoints += QPointF(strike, y);
	}
	_fittedCurve->setSamples(fittedPoints);
	_upperBoundCurve->setSamples(upperBoundPoints);
	_lowerBoundCurve->setSamples(lowerBoundPoints);
	_theoValueCurve->setSamples(theoValuePoints);

	QPolygonF fittedPointsBackUp;
	if (_showBackupCurve) 
	{
		for (double x = xMin; x < xMax; x += dx)
		{
			y = _curve->EnhancedWingCurveVCSC::getYBackUp(x);
			fittedPointsBackUp += QPointF(x, y);
		}
	}
	old_fittedCurve->setSamples(fittedPointsBackUp);

}