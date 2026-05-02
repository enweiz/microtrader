#pragma once

#include <QWidget>
#include <QComboBox>
#include <QTabWidget>
#include <QTableView>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QPushButton>
#include <QCheckBox>
#include <QMap>
#include <map>
#include "ui_VolatilityHis.h"
#include "VolatilityHisModelPlot.h"
#include "FramelessDialog.h"

class VolatilityHis : public FramelessDialog
{
	Q_OBJECT

public:
	VolatilityHis(QWidget *parent = nullptr);
	virtual ~VolatilityHis() = default;

	void createRiskClassComboBox();
	void createPortfolioComboBox();
	void createExchangeComboBox();
	void createUnderlyingComboBox();
	void createExpiryComboBox();
	void createStrikeComboBox();
	void createCallPutComboBox();
	void createTypeComboBox();
	void createPlotsGroupBox();
	void createLayout();

public:
	static const QMap<MarketDataHisType, QString> typeText;

private:
	Ui::VolatilityHis ui;

	QComboBox* _riskClassComboBox = nullptr;
	QComboBox* _portfolioComboBox = nullptr;
	QComboBox* _exchangeComboBox = nullptr;
	QComboBox* _underlyingComboBox = nullptr;
	QComboBox* _expiryComboBox = nullptr;
	QComboBox* _strikeComboBox = nullptr;
	QComboBox* _callPutComboBox = nullptr;
	QComboBox* _typeComboBox = nullptr;
	QGroupBox* _curveGroupBox = nullptr;
	QVBoxLayout* _mainLayout = nullptr;
	QMap<QString, double> _strikeMap;
	QPushButton* _rescaleButton = nullptr;

	VolatilityHisModelPlot* _modelPlot = nullptr;

private slots:
	void onRiskClassChange(const QString& riskClass_);
	void onPortfolioChange(const QString& portfolio_);
	void onExchangeChange(const QString& exchange_);
	void onUnderlyingChange(const QString& underlying_);
	void onExpiryChange(const QString& expiry_);
	void onStrikeChange(const QString& strike_);
	void onCallPutChange(const QString& callPut_);
	void onTypeChange(const QString& type_);
};
