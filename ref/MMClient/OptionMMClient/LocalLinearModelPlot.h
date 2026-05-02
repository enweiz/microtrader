#pragma once
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include "VolatilityCurvePlot.h"
#include "LocalLinearModelCurve.h"

#include <QPair>
#include <QMenu>

class LocalLinearModelPlot : public VolatilityCurvePlot
{
	Q_OBJECT
public:
	LocalLinearModelPlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<LocalLinearModelCurve> volatilityCurve_, QWidget* parent = nullptr);

	void updateFittedCurve() override;
	void initializeFittedLine() override;

private:
	std::shared_ptr<LocalLinearModelCurve> _localLinearCurve;
	QwtPlotCurve *_fittedCurveCall = Q_NULLPTR;
	QwtPlotCurve *_fittedCurvePut = Q_NULLPTR;
};