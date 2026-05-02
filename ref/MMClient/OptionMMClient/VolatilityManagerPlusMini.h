#pragma once
#include "VolatilityManagerPlus.h"

class VolatilityManagerPlusMini : public VolatilityManagerPlus
{
	Q_OBJECT

public:
	VolatilityManagerPlusMini(ExchangeId exchange_, QString underlying_, QWidget *parent = Q_NULLPTR);
	virtual ~VolatilityManagerPlusMini() = default;

	bool autoForceRefit(QDate expiryDate_);

private:
	ExchangeId _exchangeId;
	QString _underlyingId;
};
