#pragma once

#include <QWidget>
#include <QDate>
#include <QPushButton>
#include <QComboBox>
#include <QSplitter>
#include <QLabel>

#include "TradingPageProxyModel.h"
#include "InstrumentTableView.h"
#include "ui_TradingPageForm.h"

enum class ActionIndex
{
	SAVE_COLUMN_LAYOUT,
	//SET_COLUMNS_COLOR
};
class TradingPageForm : public QWidget, public Ui::TradingPageForm
{
	Q_OBJECT

public:
	TradingPageForm(QWidget *parent = Q_NULLPTR);
	virtual ~TradingPageForm() = default;
	virtual void initialize();
	QSplitter * splitter() { return _splitter; }

protected:
	void closeEvent(QCloseEvent *event) override;

	virtual void createTable();
	void createActionPushButton();
	void createExpiryDatePushButton();
	void createSplitter();
	void createGridGroupBox();
	void createUnderlyingFilter();
	void createExchangeFilter();
	void createLevelComboBox();

protected:
	InstrumentTableView *_optionTableView = Q_NULLPTR;
	InstrumentTableView *_underlyingTableView = Q_NULLPTR;
	QComboBox *_exchangeFilterComboBox = Q_NULLPTR;
	QComboBox *_underlyingFilterComboBox = Q_NULLPTR;
	QComboBox *_levelComboBox = Q_NULLPTR;

	QPushButton *_actionButton = Q_NULLPTR;
	QPushButton *_expiryDateButton = Q_NULLPTR;
	QPushButton *_checkNewsButton = Q_NULLPTR;

	QVector<QAction*> _actionVector;
	QVector<QAction*> _expiryDateToggleActionVector;

	QAction *_checkAllExpiryDateAciton = Q_NULLPTR;
	QAction *_checkNoneExpiryDateAciton = Q_NULLPTR;

	QSplitter *_splitter = Q_NULLPTR;

	QLabel* _obligationStatisticsLabel = Q_NULLPTR;
	QLabel* _obligationStatisticsTextLabel = Q_NULLPTR;
	QLabel* _spreadRatioLabel = Q_NULLPTR;
	QLabel* _spreadRatioTextLabel = Q_NULLPTR;
	QLabel* _quotingRatioLabel = Q_NULLPTR;
	QLabel* _quotingRatioTextLabel = Q_NULLPTR;
	QLabel* _currentExchangeTimeLabel = Q_NULLPTR;
	QLabel* _currentTimeExchange = Q_NULLPTR;
	QTimer* _obligationUpdateTimer = Q_NULLPTR;

	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Color"
	};
private slots:
	void onExchangeFilterCurrentChange(const QString &);
	void onUnderlyingFilterCurrentChange(const QString &);
	void onExpiryTrigger(bool checked_);
	void onCheckNews();

signals:
	void exchangeFilterChanged(const QString &filterString);
	void underlyingFilterChanged(const QString &filterString);
	void expiryDatesChanged(const QSet<QDate>& expiryDates_);
};
