#pragma once
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include "VolatilityCurvePlot.h"
#include "CombineCurve.h"

#include <QPair>
#include <QMenu>

class CombinePlot : public VolatilityCurvePlot
{
	Q_OBJECT
public:
	CombinePlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<CombineCurve> volatilityCurve_, QWidget* parent = nullptr);

	void updateControlPoints() override;
	void initializeControlPoints() override;
	void handlePointsMoved(const QPoint &pos) override;

private:
	std::shared_ptr<CombineCurve> _wingCurve;

	QwtPlotCurve* _vcPoint = Q_NULLPTR;
	QwtPlotCurve* _scPoint = Q_NULLPTR;
	QwtPlotCurve* _ccPoint = Q_NULLPTR;
	QwtPlotCurve* _pcPoint = Q_NULLPTR;
	QwtPlotCurve* _dcPoint = Q_NULLPTR;
	QwtPlotCurve* _ucPoint = Q_NULLPTR;
	QwtPlotCurve* _dsmPoint = Q_NULLPTR;
	QwtPlotCurve* _usmPoint = Q_NULLPTR;
	QwtPlotCurve* _kdownPoint = Q_NULLPTR;
	QwtPlotCurve* _kupPoint = Q_NULLPTR;
	QwtPlotCurve* _futureReferenceControlPoint = Q_NULLPTR;
};