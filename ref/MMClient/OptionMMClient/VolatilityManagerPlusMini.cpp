#include "VolatilityManagerPlusMini.h"

VolatilityManagerPlusMini::VolatilityManagerPlusMini(ExchangeId exchange_, QString underlying_, QWidget *parent)
	: VolatilityManagerPlus(parent), _exchangeId(exchange_), _underlyingId(underlying_)
{
	_exchangeComboBox->setCurrentText(ExchangeIdText[exchange_]);
	_underlyingComboBox->setCurrentText(underlying_);

	_exchangeComboBox->hide();
	_underlyingComboBox->hide();

	// 解决autoForceRefit回应询价曲线不显示 [7/7/2020 liujl5]
	_onlyContinuousAction->setChecked(false);
	emit _onlyContinuousAction->triggered(false);
}

bool VolatilityManagerPlusMini::autoForceRefit(QDate expiryDate_)
{
	return _currentSurfaceWidget->autoForceRefit(expiryDate_);
}