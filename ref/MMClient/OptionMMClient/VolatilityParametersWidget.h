#pragma once

#include <QWidget>
#include "ui_VolatilityParametersWidget.h"
#include "VolatilityManagerModel.h"

#include <QTableWidgetItem>

class VolatilityParametersWidget : public QWidget
{
	Q_OBJECT

public:
	VolatilityParametersWidget(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QWidget *parent = Q_NULLPTR);
	virtual ~VolatilityParametersWidget() = default;

	void setCurrentCurve(std::shared_ptr<VolatilityCurve> curve_);
private:
	Ui::VolatilityParametersWidget ui;

	ExchangeId _exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	QString _underlyingId;
	QDate _expiryDate;

	QMap<QString, QTableWidgetItem*> _itemsMap;
	QVector<QMetaObject::Connection> _connections;

	bool _oldAutoFitCurve = false;
	bool _oldAutoFitOffset = false;
	bool _oldReferenceFixed = false;
	double _oldMinFitStrike = 0.0;
	double _oldMaxFitStrike = 0.0;
	double _oldMinFitSigma = 0.0;
	double _oldMaxFitSigma = 0.0;
	double _oldFutureReference = 0.0;

public slots:
	void onParameterChange(QString key, double value);
	void onEditClick();
	void onSaveClick();
	void onRevertClick();
	void onRefitClick();
	void onRifitRequestedChange(bool);
signals:
	void fittingParameterChanged(QString key_, double value_);
	void edited(QString const& curveName_);
	void saved(QString const& curveName_);
	void reverted(QString const& curveName_);
	void refited(QString const& curveName_);
};
