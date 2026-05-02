#pragma once

#include <QDialog>
#include <QComboBox>
#include <QTabWidget>
#include <QTableView>
#include <QGroupBox>
#include <QGridLayout>
#include <QPushButton>
#include <QCheckBox>
#include <QRadioButton>
#include "ui_TradingControl.h"
#include "TradingControlDelegate.h"

class TradingControl : public QDialog, public Ui::TradingControl
{
	Q_OBJECT

public:
	TradingControl(QWidget *parent = Q_NULLPTR);
	virtual ~TradingControl() = default;

private:
	void createTable();
	void createExpiryDatePushButton();
	void createGridGroupBox();
	void createUnderlyingFilter();
	void createExchangeFilter();

	QComboBox *_exchangeFilterComboBox = Q_NULLPTR;
	QComboBox *_underlyingFilterComboBox = Q_NULLPTR;
	QButtonGroup *_adjustButtonGroup = Q_NULLPTR;
	QRadioButton *_volButton = Q_NULLPTR;
	QRadioButton *_offsetButton = Q_NULLPTR;

	QPushButton *_expiryDateButton = Q_NULLPTR;
	QPushButton *_additionButton = Q_NULLPTR;
	QPushButton *_subtractionButton = Q_NULLPTR;

	QVector<QAction*> _expiryDateToggleActionVector;

	QAction *_checkAllExpiryDateAciton = Q_NULLPTR;
	QAction *_checkNoneExpiryDateAciton = Q_NULLPTR;

	QTableView *_feedCodeTableView = Q_NULLPTR;
	QLineEdit* _stepLineEdit = Q_NULLPTR;

	TradingControlDelegate *_itemDelegate = Q_NULLPTR;

	double _volStep = 0.01;
	double _bosStep = 0.0001;

private slots:
	void onExchangeFilterCurrentChange(const QString &);
	void onUnderlyingFilterCurrentChange(const QString &);
	void onExpiryTrigger(bool checked_);
	void onAddClicked();
	void onSubClicked();
	void onVolButtonClicked();
	void onOffsetButtonClicked();
	void onStepChanged(const QString &);

signals:
	void exchangeFilterChanged(const QString &filterString);
	void underlyingFilterChanged(const QString &filterString);
	void allExpiryDateSelected();
	void noneExpiryDateSelected();
	void expiryDateFilterAdd(const QDate &date_);
	void expiryDateFilterRemove(const QDate &date_);
};
