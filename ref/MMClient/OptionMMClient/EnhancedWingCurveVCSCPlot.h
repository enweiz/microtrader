#pragma once
#include "OptionPricingUtilities.h"
#include "VolatilityManagerModel.h"
#include "WingModelPlot.h"
#include "EnhancedWingCurveVCSC.h"

class EnhancedWingCurveVCSCPLot :public WingModelPlot
{
	Q_OBJECT
public:
	EnhancedWingCurveVCSCPLot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<EnhancedWingCurveVCSC> volatilityCurve_, QWidget* parent = nullptr);

	void handlePointsMoved(const QPoint &pos) override;
	virtual void refit() override;

public slots:
	void onSuccessFitFlagChange(bool);

private:
	std::shared_ptr<EnhancedWingCurveVCSC> _enhancedWingCurveVCSC;
};
