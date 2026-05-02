#pragma once

#include <QWidget>
#include <memory>
#include "ui_VolatilitySurfaceWidget.h"
#include "VolatilityParametersWidget.h"
#include "VolatilityCurvePlot.h"
#include "VolatilityCurve.h"
#include "DataTypes.h"

class VolatilitySurfaceWidget : public QWidget
{
	Q_OBJECT

public:
	VolatilitySurfaceWidget(ExchangeId exchangeId_, QString underlyingId_, bool onlyContinuous_ =false, QWidget *parent = Q_NULLPTR);
	virtual ~VolatilitySurfaceWidget() = default;

	void initialize();
	void hideTab();
	void showTab();

	bool autoForceRefit(QDate expiryDate_);
	QList<QString> getEditingCurveNames();
	QString getUnderlying() { return _underlyingId; }
	ExchangeId getExchangeId() { return _exchangeId; }
	bool getOnlyContinuous();

signals: 
	void showBackupCurveToggled(bool checked_);
private:
	Ui::VolatilitySurfaceWidget ui;

	ExchangeId _exchangeId;
	QString _underlyingId;
	QMap<QDate, int> _expiry2IndexMap;
	QMap<QDate, QPair<VolatilityParametersWidget*, VolatilityCurvePlot*>> _widgetsForExpiry;
	
	int _expiryCount = 0;
	bool _hideTabStatus = false;
	bool _zoomInStatus = false;

	void addExpiry(QDate const& expiry_);

	int _graphNumInLine;

	//  [6/8/2020 liujl5]
	bool _onlyContinuous;

public slots:
	void onCurrentCurveChanged(ExchangeId exchangeId_, QString const& underlyingId_, QDate const& expiryDate_, std::shared_ptr<VolatilityCurve> curve_);
	void onNewInstrument(std::shared_ptr<InstrumentData> pInstrument_);
	void onCanvasClicked(QDate expiryDate_);
	void onCanvasDoubleClicked(QDate expiryDate_);
	void onGlobalEditClicked();
	void onGlobalSaveClicked();
	void onGlobalDiscardClicked();
	void onRescaleAllClicked();
	void onRepoted();
};
