#include "WingModelPlot.h"
#include "OptionPricingUtilities.h"
#include "InstrumentDataModel.h"

#include <QEvent>
#include <QMouseEvent>
#include <QWT\qwt_plot_panner.h>
#include <algorithm>

WingModelPlot::WingModelPlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<WingModelCurve> volatilityCurve_, QWidget* parent) :  _wingCurve(volatilityCurve_),
	VolatilityCurvePlot(exchange_ ,underlying_, expiryDate_, volatilityCurve_, parent)
{
}

void WingModelPlot::updateControlPoints()
{
	QPolygonF vcPoints;
	vcPoints += QPointF(_curve->futureReference, _wingCurve->_vc);
	_vcPoint->setSamples(vcPoints);

	setInfoText("vc: " + QString::number(_wingCurve->_vc*100, 'f' ,2) + "%");

	QPolygonF scPoints;
	double sticklong = 0.07;
	scPoints += QPointF(_curve->futureReference - _curve->futureReference * sticklong, _wingCurve->_vc - sticklong * _wingCurve->_sc);
	scPoints += QPointF(_curve->futureReference + _curve->futureReference * sticklong, _wingCurve->_vc + sticklong * _wingCurve->_sc);
	_scPoint->setSamples(scPoints);

	double x;

	QPolygonF ccPoints;
	x = _curve->futureReference * exp(_wingCurve->_uc * 0.5);
	ccPoints += QPointF(x, _curve->getY(x));
	_ccPoint->setSamples(ccPoints);

	QPolygonF pcPoints;
	x = _curve->futureReference * exp(_wingCurve->_dc * 0.5);
	pcPoints += QPointF(x, _curve->getY(x));
	_pcPoint->setSamples(pcPoints);

	QPolygonF ucPoints;
	x = _curve->futureReference * exp(std::max(_wingCurve->_uc, 0.0));
	ucPoints += QPointF(x, _curve->getY(x));
	_ucPoint->setSamples(ucPoints);

	QPolygonF dcPoints;
	x = _curve->futureReference * exp(std::min(_wingCurve->_dc, 0.0));
	dcPoints += QPointF(x, _curve->getY(x));
	_dcPoint->setSamples(dcPoints);

	QPolygonF dsmPoints;
	x = _curve->futureReference * exp(_wingCurve->_dc*(1+ _wingCurve->_dsm));
	dsmPoints += QPointF(x, _curve->getY(x));
	_dsmPoint->setSamples(dsmPoints);

	QPolygonF usmPoints;
	x = _curve->futureReference * exp(_wingCurve->_uc * (1 + _wingCurve->_usm));
	usmPoints += QPointF(x, _curve->getY(x));
	_usmPoint->setSamples(usmPoints);

	QPolygonF kupPoints;
	x = _curve->futureReference * exp(_wingCurve->_uc*(1 + _wingCurve->_usm / 2));
	kupPoints += QPointF(x, _curve->getY(x));
	_kupPoint->setSamples(kupPoints);

	QPolygonF kdownPoints;
	x = _curve->futureReference * exp(_wingCurve->_dc*(1 + _wingCurve->_dsm / 2));
	kdownPoints += QPointF(x, _curve->getY(x));
	_kdownPoint->setSamples(kdownPoints);

	QPolygonF frefPoints;
	x = _curve->futureReference;
	double y = (std::max(_wingCurve->_vc, axisScaleDiv(QwtPlot::yLeft).lowerBound()) + axisScaleDiv(QwtPlot::yLeft).upperBound())*0.5;
	frefPoints += QPointF(x, y);
	_futureReferenceControlPoint->setSamples(frefPoints);
}

void WingModelPlot::handlePointsMoved(const QPoint &pos)
{
	if (!_isEditMode) return;

	if (_selectedCurve == Q_NULLPTR)
		return;

	double xValue = invTransform(_selectedCurve->xAxis(), pos.x());
	double yValue = invTransform(_selectedCurve->yAxis(), pos.y());

	if (_selectedCurve == _vcPoint)
	{
		QPolygonF points;
		points += QPointF(_scPoint->sample(0).x(), _scPoint->sample(0).y() + yValue - _wingCurve->_vc);
		points += QPointF(_scPoint->sample(1).x(), _scPoint->sample(1).y() + yValue - _wingCurve->_vc);
		_scPoint->setSamples(points);

		_wingCurve->_vc = yValue;
		_wingCurve->setFittingParameter(WingModelCurveParameter::VC, _wingCurve->_vc);
	}
	else if (_selectedCurve == _scPoint)
	{
		_wingCurve->_sc = (yValue - _wingCurve->_vc) / (xValue - _curve->futureReference) * _curve->futureReference;
		_wingCurve->setFittingParameter(WingModelCurveParameter::SC, _wingCurve->_sc);

		QPolygonF points;
		double x2 = 2.0*_curve->futureReference - xValue;
		double y2 = 2.0*_wingCurve->_vc - yValue;
		//这里保证Point0是左边那个，Point1是右边那个
		if (_selectedPoint == 0)
		{
			if (yValue<_curve->maxSigma && yValue>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
				points += QPointF(xValue, yValue);

			if (y2<_curve->maxSigma && y2>_curve->minSigma && x2<_curve->maxSpot && x2>_curve->minSpot)
				points += QPointF(x2, y2);
		}
		else if (_selectedPoint == 1)
		{
			if (y2<_curve->maxSigma && y2>_curve->minSigma && x2<_curve->maxSpot && x2>_curve->minSpot)
				points += QPointF(x2, y2);

			if (yValue<_curve->maxSigma && yValue>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
				points += QPointF(xValue, yValue);
		}
		_scPoint->setSamples(points);
	}
	else if (_selectedCurve == _ccPoint)
	{
		double logX = log(xValue / _curve->futureReference);
		_wingCurve->_cc = (yValue - _wingCurve->_vc - _wingCurve->_sc * logX) / (logX * logX);
		_wingCurve->setFittingParameter(WingModelCurveParameter::CC, _wingCurve->_cc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_ccPoint->setSamples(points);
	}
	else if (_selectedCurve == _pcPoint)
	{
		double logX = log(xValue / _curve->futureReference);
		_wingCurve->_pc = (yValue - _wingCurve->_vc - _wingCurve->_sc * logX) / (logX * logX);
		_wingCurve->setFittingParameter(WingModelCurveParameter::PC, _wingCurve->_pc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_pcPoint->setSamples(points);
	}
	else if (_selectedCurve == _dcPoint)
	{
		_wingCurve->_dc = std::min(log(xValue / _curve->futureReference), 0.0);
		_wingCurve->setFittingParameter(WingModelCurveParameter::DC, _wingCurve->_dc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_dcPoint->setSamples(points);
	}
	else if (_selectedCurve == _ucPoint)
	{
		_wingCurve->_uc = std::max(log(xValue / _curve->futureReference), 0.0);
		_wingCurve->setFittingParameter(WingModelCurveParameter::UC, _wingCurve->_uc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_ucPoint->setSamples(points);
	}
	else if (_selectedCurve == _usmPoint)
	{
		_wingCurve->_usm = std::max(log(xValue / _curve->futureReference) / _wingCurve->_uc - 1.0, 0.0);
		_wingCurve->setFittingParameter(WingModelCurveParameter::USM, _wingCurve->_usm);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_usmPoint->setSamples(points);
	}
	else if (_selectedCurve == _dsmPoint)
	{
		_wingCurve->_dsm = std::max(log(xValue / _curve->futureReference) / _wingCurve->_dc - 1.0, 0.0);
		_wingCurve->setFittingParameter(WingModelCurveParameter::DSM, _wingCurve->_dsm);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_dsmPoint->setSamples(points);
	}
	else if (_selectedCurve == _kupPoint)
	{
		_wingCurve->_kup = (yValue - _wingCurve->getY(exp(_wingCurve->_uc) * _wingCurve->futureReference)) / (xValue - exp(_wingCurve->_uc) * _wingCurve->futureReference) * _wingCurve->futureReference;
		_wingCurve->setFittingParameter(WingModelCurveParameter::KUP, _wingCurve->_kup);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_kupPoint->setSamples(points);
	}
	else if (_selectedCurve == _kdownPoint)
	{
		_wingCurve->_kdown = (yValue - _wingCurve->getY(exp(_wingCurve->_dc) * _wingCurve->futureReference)) / (xValue - exp(_wingCurve->_dc) * _wingCurve->futureReference) * _wingCurve->futureReference;
		_wingCurve->setFittingParameter(WingModelCurveParameter::KDOWN, _wingCurve->_kdown);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_kdownPoint->setSamples(points);
	}
	else if (_selectedCurve == _futureReferenceControlPoint)
	{
		double y = (std::max(_wingCurve->_vc, axisScaleDiv(QwtPlot::yLeft).lowerBound()) + axisScaleDiv(QwtPlot::yLeft).upperBound())*0.5;
		QPolygonF points;
		points += QPointF(xValue, y);
		_futureReferenceControlPoint->setSamples(points);
		_futureReferenceMarker->setValue(xValue, 0.0);

		_curve->futureReference = xValue;
	}

	/*
	Enable QwtPlotCanvas::ImmediatePaint, so that the canvas has been
	updated before we paint the cursor on it.
	*/
	QwtPlotCanvas *plotCanvas = qobject_cast<QwtPlotCanvas *>(this->canvas());

	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, true);
	updateFittedCurve();
	updateControlPoints();
	replot();
	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, false);

	showCursor(true);
}

void WingModelPlot::initializeControlPoints()
{
	_vcPoint = new QwtPlotCurve("vc");
	_controlPoints.push_back(_vcPoint);
	_vcPoint->setStyle(QwtPlotCurve::Lines);
	_vcPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(255, 0, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_vcPoint->attach(this);

	_scPoint = new QwtPlotCurve("sc");
	_controlPoints.push_back(_scPoint);
	_scPoint->setStyle(QwtPlotCurve::Lines);
	_scPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 0, 255, 128), QColor(Qt::black), QSize(8, 8)));
	_scPoint->attach(this);

	_ccPoint = new QwtPlotCurve("cc");
	_controlPoints.push_back(_ccPoint);
	_ccPoint->setStyle(QwtPlotCurve::Lines);
	_ccPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(255, 0, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_ccPoint->attach(this);

	_pcPoint = new QwtPlotCurve("pc");
	_controlPoints.push_back(_pcPoint);
	_pcPoint->setStyle(QwtPlotCurve::Lines);
	_pcPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(255, 0, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_pcPoint->attach(this);

	_dcPoint = new QwtPlotCurve("dc");
	_controlPoints.push_back(_dcPoint);
	_dcPoint->setStyle(QwtPlotCurve::Lines);
	_dcPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 255, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_dcPoint->attach(this);

	_ucPoint = new QwtPlotCurve("uc");
	_controlPoints.push_back(_ucPoint);
	_ucPoint->setStyle(QwtPlotCurve::Lines);
	_ucPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 255, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_ucPoint->attach(this);

	_dsmPoint = new QwtPlotCurve("dsm");
	_controlPoints.push_back(_dsmPoint);
	_dsmPoint->setStyle(QwtPlotCurve::Lines);
	_dsmPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 255, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_dsmPoint->attach(this);

	_usmPoint = new QwtPlotCurve("usm");
	_controlPoints.push_back(_usmPoint);
	_usmPoint->setStyle(QwtPlotCurve::Lines);
	_usmPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 255, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_usmPoint->attach(this);

	_kdownPoint = new QwtPlotCurve("kdown");
	_controlPoints.push_back(_kdownPoint);
	_kdownPoint->setStyle(QwtPlotCurve::Lines);
	_kdownPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(255, 0, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_kdownPoint->attach(this);

	_kupPoint = new QwtPlotCurve("kup");
	_controlPoints.push_back(_kupPoint);
	_kupPoint->setStyle(QwtPlotCurve::Lines);
	_kupPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(255, 0, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_kupPoint->attach(this);

	_futureReferenceControlPoint = new QwtPlotCurve("FrefControlPoint");
	_controlPoints.push_back(_futureReferenceControlPoint);
	_futureReferenceControlPoint->setStyle(QwtPlotCurve::Lines);
	_futureReferenceControlPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QColor(0, 255, 0, 128), QColor(Qt::black), QSize(8, 8)));
	_futureReferenceControlPoint->attach(this);
}