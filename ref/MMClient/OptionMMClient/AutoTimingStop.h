#pragma once

#include <Qdialog>
#include <QTimer>
#include <QDateTime>
#include <QLabel>
#include <QCloseEvent>

#include "DataTypes.h"

class AutoTimingStopSwitchDialog : public QDialog
{
	Q_OBJECT

public:
	AutoTimingStopSwitchDialog(QWidget *parent = Q_NULLPTR);
	virtual ~AutoTimingStopSwitchDialog() = default;
};

class StrategyAutoStopCountDownDialog : public QDialog
{
	Q_OBJECT

public:
	StrategyAutoStopCountDownDialog(QWidget *parent = Q_NULLPTR);
	virtual ~StrategyAutoStopCountDownDialog() = default;

	virtual int exec() override;
	void setEndTime(QTime endtime_) { _endTime = endtime_; }
	void setExchange(ExchangeId exchange_) { _exchange = exchange_; }

private:
	QTime _endTime;
	ExchangeId _exchange;

	QLabel* _exchangeTimeLabel = Q_NULLPTR;
	QLabel* _countdownLabel = Q_NULLPTR;
	QTimer* _countdownTimer = Q_NULLPTR;

	void closeEvent(QCloseEvent *event_) override;

private slots:
	void doCountDown();
};

class AutoTimingService : public QObject
{
	Q_OBJECT

public:
	static AutoTimingService& getInstance()
	{
		static AutoTimingService instance;
		return instance;
	}
	virtual ~AutoTimingService() = default;

	bool start();
	void setStrategyStopSwitch(bool flag_);
	bool getStrategyStopCond() { return _isStrategyAutoTimingStop; }

signals:
	void autoStop();

private:
	AutoTimingService(QObject *parent = Q_NULLPTR);
	AutoTimingService(AutoTimingService const& other_) = delete;
	AutoTimingService(AutoTimingService& other_) = delete;
	AutoTimingService& operator=(AutoTimingService const& rhs_) = delete;

	bool _isStrategyAutoTimingStop = false;
	bool _hintFlag = false;
	bool _todayLogFlag = false;

	QTimer* _checkTimer = Q_NULLPTR;
	void doTimingSchedule();
};