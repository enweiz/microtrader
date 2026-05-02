#include "EnhancedWingCurveVCSCPlot.h"
#include "AbnormalNoticeDataModel.h"

EnhancedWingCurveVCSCPLot::EnhancedWingCurveVCSCPLot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<EnhancedWingCurveVCSC> volatilityCurve_, QWidget* parent) : _enhancedWingCurveVCSC(volatilityCurve_),
	WingModelPlot(exchange_, underlying_, expiryDate_, volatilityCurve_, parent)
{
	if (_enhancedWingCurveVCSC->_successFitFlag)
	{
		setTitleBackgroundColor(_enhancedWingCurveVCSC->_OKColor);
	}
	else
	{
		setTitleBackgroundColor(_enhancedWingCurveVCSC->_failColor);
	}
	connect(_enhancedWingCurveVCSC.get(), &EnhancedWingCurveVCSC::successFitFlagChange, this, &EnhancedWingCurveVCSCPLot::onSuccessFitFlagChange);
}

void EnhancedWingCurveVCSCPLot::onSuccessFitFlagChange(bool successFitFlag)
{
	if (successFitFlag)
	{
		setTitleBackgroundColor(_enhancedWingCurveVCSC->_OKColor);
	}
	else
	{
		setTitleBackgroundColor(_enhancedWingCurveVCSC->_failColor);
	}
}

void EnhancedWingCurveVCSCPLot::handlePointsMoved(const QPoint &pos)
{
	if (!_isEditMode) return;

	if (_selectedCurve == Q_NULLPTR)
		return;

	double xValue = invTransform(_selectedCurve->xAxis(), pos.x());
	double yValue = invTransform(_selectedCurve->yAxis(), pos.y());

	if (_selectedCurve == _vcPoint)
	{
		if (_enhancedWingCurveVCSC->isAutoFitCurve) return;

		QPolygonF points;
		points += QPointF(_scPoint->sample(0).x(), _scPoint->sample(0).y() + yValue - _enhancedWingCurveVCSC->_vc);
		points += QPointF(_scPoint->sample(1).x(), _scPoint->sample(1).y() + yValue - _enhancedWingCurveVCSC->_vc);
		_scPoint->setSamples(points);

		_enhancedWingCurveVCSC->_vc = yValue;
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::VC, _enhancedWingCurveVCSC->_vc);
	}
	else if (_selectedCurve == _scPoint)
	{
		if (_enhancedWingCurveVCSC->isAutoFitCurve) return;

		_enhancedWingCurveVCSC->_sc = (yValue - _enhancedWingCurveVCSC->_vc) / (xValue - _curve->futureReference) * _curve->futureReference;
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::SC, _enhancedWingCurveVCSC->_sc);

		QPolygonF points;
		double x2 = 2.0*_curve->futureReference - xValue;
		double y2 = 2.0*_enhancedWingCurveVCSC->_vc - yValue;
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
		if (_enhancedWingCurveVCSC->isAutoFitCurve)
		{
			_enhancedWingCurveVCSC->fitCCCurve(xValue, yValue);
		}
		else
		{
			_enhancedWingCurveVCSC->_cc = (yValue - _enhancedWingCurveVCSC->_vc - _enhancedWingCurveVCSC->_sc * logX) / (logX * logX);
		}
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::CC, _enhancedWingCurveVCSC->_cc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_ccPoint->setSamples(points);
	}
	else if (_selectedCurve == _pcPoint)
	{
		double logX = log(xValue / _curve->futureReference);
		if (_enhancedWingCurveVCSC->isAutoFitCurve)
		{
			_enhancedWingCurveVCSC->fitPCCurve(xValue, yValue);
		}
		else
		{
			_enhancedWingCurveVCSC->_pc = (yValue - _enhancedWingCurveVCSC->_vc - _enhancedWingCurveVCSC->_sc * logX) / (logX * logX);
		}
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::PC, _enhancedWingCurveVCSC->_pc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_pcPoint->setSamples(points);
	}
	else if (_selectedCurve == _dcPoint)
	{
		_enhancedWingCurveVCSC->_dc = std::min(log(xValue / _curve->futureReference), 0.0);
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::DC, _enhancedWingCurveVCSC->_dc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_dcPoint->setSamples(points);
	}
	else if (_selectedCurve == _ucPoint)
	{
		_enhancedWingCurveVCSC->_uc = std::max(log(xValue / _curve->futureReference), 0.0);
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::UC, _enhancedWingCurveVCSC->_uc);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_ucPoint->setSamples(points);
	}
	else if (_selectedCurve == _usmPoint)
	{
		_enhancedWingCurveVCSC->_usm = std::max(log(xValue / _curve->futureReference) / _enhancedWingCurveVCSC->_uc - 1.0, 0.0);
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::USM, _enhancedWingCurveVCSC->_usm);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_usmPoint->setSamples(points);
	}
	else if (_selectedCurve == _dsmPoint)
	{
		_enhancedWingCurveVCSC->_dsm = std::max(log(xValue / _curve->futureReference) / _enhancedWingCurveVCSC->_dc - 1.0, 0.0);
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::DSM, _enhancedWingCurveVCSC->_dsm);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_dsmPoint->setSamples(points);
	}
	else if (_selectedCurve == _kupPoint)
	{
		if (_enhancedWingCurveVCSC->isAutoFitCurve)
		{
			_enhancedWingCurveVCSC->fitKupCurve(xValue, yValue);
		}
		else
		{
			_enhancedWingCurveVCSC->_kup = (yValue - _enhancedWingCurveVCSC->getY(exp(_enhancedWingCurveVCSC->_uc) * _enhancedWingCurveVCSC->futureReference)) / (xValue - exp(_enhancedWingCurveVCSC->_uc) * _enhancedWingCurveVCSC->futureReference) * _enhancedWingCurveVCSC->futureReference;
		}
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::KUP, _enhancedWingCurveVCSC->_kup);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_kupPoint->setSamples(points);
	}
	else if (_selectedCurve == _kdownPoint)
	{
		if (_enhancedWingCurveVCSC->isAutoFitCurve)
		{
			_enhancedWingCurveVCSC->fitKdownCurve(xValue, yValue);
		}
		else
		{
			_enhancedWingCurveVCSC->_kdown = (yValue - _enhancedWingCurveVCSC->getY(exp(_enhancedWingCurveVCSC->_dc) * _enhancedWingCurveVCSC->futureReference)) / (xValue - exp(_enhancedWingCurveVCSC->_dc) * _enhancedWingCurveVCSC->futureReference) * _enhancedWingCurveVCSC->futureReference;
		}
		_enhancedWingCurveVCSC->setFittingParameter(EnhancedWingCurveVCSCParameter::KDOWN, _enhancedWingCurveVCSC->_kdown);

		QPolygonF points;
		double y = _curve->getY(xValue);
		if (y<_curve->maxSigma && y>_curve->minSigma && xValue<_curve->maxSpot && xValue>_curve->minSpot)
			points += QPointF(xValue, y);
		_kdownPoint->setSamples(points);
	}
	else if (_selectedCurve == _futureReferenceControlPoint)
	{
		double y = (std::max(_enhancedWingCurveVCSC->_vc, axisScaleDiv(QwtPlot::yLeft).lowerBound()) + axisScaleDiv(QwtPlot::yLeft).upperBound())*0.5;
		QPolygonF points;
		points += QPointF(xValue, y);
		_futureReferenceControlPoint->setSamples(points);
		_futureReferenceMarker->setValue(xValue, 0.0);

		emit _curve->futureReferenceChanged(xValue);
		//_curve->futureReference = xValue;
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

void EnhancedWingCurveVCSCPLot::refit()
{
	_enhancedWingCurveVCSC->preAutoFit();

	QwtPlotCanvas *plotCanvas = qobject_cast<QwtPlotCanvas *>(this->canvas());

	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, true);
	updateFittedCurve();
	updateControlPoints();
	replot();
	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, false);
}