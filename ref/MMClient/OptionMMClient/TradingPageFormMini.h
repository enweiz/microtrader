#pragma once

#include "DataTypes.h"
#include "TradingPageForm.h"

class TradingPageFormMini : public TradingPageForm
{
public:
	TradingPageFormMini(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_ = 0, QWidget *parent = Q_NULLPTR);
	virtual ~TradingPageFormMini() = default;
	
	void initialize() override;
	void setCenter();
	void pageShow();

protected:
	void createTable() override;

private:
	ExchangeId _exchangeId;
	QString _underlyingId;
	QDate _expiryDate;
	int _level;

	bool _isInitialized = false;
	bool _isSetCenter = false;
};
