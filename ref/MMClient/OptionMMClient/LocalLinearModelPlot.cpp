#include "LocalLinearModelPlot.h"
#include "OptionPricingUtilities.h"
#include "InstrumentDataModel.h"

#include <QEvent>
#include <QMouseEvent>
#include <QWT\qwt_plot_panner.h>
#include <algorithm>

LocalLinearModelPlot::LocalLinearModelPlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<LocalLinearModelCurve> volatilityCurve_, QWidget* parent) : _localLinearCurve(volatilityCurve_),
VolatilityCurvePlot(exchange_, underlying_, expiryDate_, volatilityCurve_, parent)
{

}

void LocalLinearModelPlot::updateFittedCurve()
{
	QPolygonF callPoints;
	QPolygonF putPoints;
	auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(_exchangeId, _underlyingId, _expiryDate);
	for (auto instrumentPair : pPairInstruments)
	{
		double strike;
		if (instrumentPair.first) strike = static_cast<double>(instrumentPair.first->strike) / instrumentPair.first->minTickMultiplier;
		else if (instrumentPair.second) strike = static_cast<double>(instrumentPair.second->strike) / instrumentPair.second->minTickMultiplier;
		double callSigma = _curve->getY(strike, CallPut::CALL);
		double putSigma = _curve->getY(strike, CallPut::PUT);
		callPoints += QPointF(strike, callSigma);
		putPoints += QPointF(strike, putSigma);
	}
	_fittedCurveCall->setSamples(callPoints);
	_fittedCurvePut->setSamples(putPoints);
}
void LocalLinearModelPlot::initializeFittedLine()
{
	_fittedCurveCall = new QwtPlotCurve("Lines");
	_fittedCurveCall->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_fittedCurveCall->setPen(QColor(124, 64, 3), 3);
	_fittedCurveCall->attach(this);

	_fittedCurvePut = new QwtPlotCurve("Lines");
	_fittedCurvePut->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_fittedCurvePut->setPen(QColor(3, 64, 124), 3);
	_fittedCurvePut->attach(this);
}