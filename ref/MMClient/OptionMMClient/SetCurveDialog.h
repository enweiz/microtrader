#pragma once

#include <QDialog>
#include "ui_SetCurveDialog.h"
#include "DataTypes.h"

class SetCurveDialog : public QDialog
{
	Q_OBJECT

public:
	SetCurveDialog(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QWidget *parent = Q_NULLPTR);
	~SetCurveDialog();

	void initialize();
	void accept() override;
private:
	Ui::SetCurveDialog ui;

	ExchangeId _exchangeId;
	QString _underlyingId;
	QDate _expiryDate;
};
