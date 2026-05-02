#pragma once
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include "EnhancedWingCurveVCSCPlot.h"
#include "RestrainedMarketImpliedCurve.h"

class RestrainedMarketImpliedCurvePlot :public EnhancedWingCurveVCSCPLot
{
	Q_OBJECT
public:
	RestrainedMarketImpliedCurvePlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<RestrainedMarketImpliedCurve> volatilityCurve_, QWidget* parent = nullptr);
	void updateFittedCurve() override;
	void initializeFittedLine() override;

private:
	std::shared_ptr<RestrainedMarketImpliedCurve> _curve;
	QwtPlotCurve* _upperBoundCurve = Q_NULLPTR;
	QwtPlotCurve* _lowerBoundCurve = Q_NULLPTR;
	QwtPlotCurve* _theoValueCurve = Q_NULLPTR;
};
