#include "AutoTimingStop.h"
#include "InstrumentDataModel.h"
#include "TradingTimeManager.h"
#include "StrategyDataModel.h"
#include "OrderDataModel.h"
#include "SoundService.h"
#include "Functions.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QPushButton>
#include <QSettings>

AutoTimingStopSwitchDialog::AutoTimingStopSwitchDialog(QWidget *parent) : QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();

	auto infoLabel = new QLabel("Auto Timing Stop功能会自动\n"
								"在倒数75s时出现提示,无操作\n"
								"则自动在倒数60s时停策略撤单.");
	auto switchCheckBox = new QCheckBox("Auto Stop Switch");
	switchCheckBox->setChecked(AutoTimingService::getInstance().getStrategyStopCond());

	auto buttonLayout = new QHBoxLayout();
	auto OKButton = new QPushButton("OK");
	auto cancelButton = new QPushButton("cancel");
	buttonLayout->addWidget(OKButton);
	buttonLayout->addWidget(cancelButton);

	mainLayout->addWidget(infoLabel);
	mainLayout->addWidget(switchCheckBox);
	mainLayout->addStretch(true);
	mainLayout->addLayout(buttonLayout);
	setLayout(mainLayout);

	setWindowTitle("Auto Timing Stop Switch");
	adjustSize();

	connect(OKButton, &QPushButton::clicked, this, [=]()
	{
		AutoTimingService::getInstance().setStrategyStopSwitch(switchCheckBox->isChecked());
		accept();
	});
	connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
}

StrategyAutoStopCountDownDialog::StrategyAutoStopCountDownDialog(QWidget *parent) : QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();

	_exchangeTimeLabel = new QLabel();
	_countdownLabel = new QLabel();

	auto rightNowButton = new QPushButton("现在就停!");
	auto cancelButton = new QPushButton("不停了");
	auto buttonLayout = new QHBoxLayout();
	buttonLayout->addWidget(rightNowButton);
	buttonLayout->addWidget(cancelButton);

	connect(rightNowButton, &QPushButton::clicked, this, [&]()
	{
		_countdownTimer->stop();
		StrategyDataModel::getInstance().stopAllStrategies();
		OrderDataModel::getInstance().deleteAllOrders();
		accept();
	});
	connect(cancelButton, &QPushButton::clicked, this, [&]()
	{
		_countdownTimer->stop();
		reject();
	});

	mainLayout->addWidget(_exchangeTimeLabel);
	mainLayout->addWidget(_countdownLabel);
	mainLayout->addStretch();
	mainLayout->addLayout(buttonLayout);
	setLayout(mainLayout);
	setWindowTitle("Auto Stop Count Down");
	adjustSize();

	_countdownTimer = new QTimer(this);
	_countdownTimer->setInterval(20);

	connect(_countdownTimer, &QTimer::timeout, this, &StrategyAutoStopCountDownDialog::doCountDown);
}

void StrategyAutoStopCountDownDialog::closeEvent(QCloseEvent *event_)
{
	_countdownTimer->stop();

	event_->accept();
}

int StrategyAutoStopCountDownDialog::exec()
{
	_countdownTimer->start();

	show();
	raise();
	return QDialog::exec();
}

void StrategyAutoStopCountDownDialog::doCountDown()
{
	auto datetime = TradingTimeManager::getInstance().getExchangeTime(_exchange);
	auto timeString = ExchangeIdText[_exchange] + " Time: " + datetime.toString("yyyy-MM-dd hh:mm:ss");
	_exchangeTimeLabel->setText(timeString);
	auto msToEnd = datetime.time().msecsTo(_endTime);
	if (msToEnd > 0)
	{
		_countdownLabel->setText("自动关闭倒计时: " + QString::number(msToEnd / 1000) + "s " + QString::number(msToEnd % 1000) + "ms");
	}
	else
	{
		_countdownLabel->setText("执行自动关闭...");
		_countdownTimer->stop();
		StrategyDataModel::getInstance().stopAllStrategies();
		OrderDataModel::getInstance().deleteAllOrders();
		accept();
	}
}

AutoTimingService::AutoTimingService(QObject *parent) : QObject(parent)
{
	_checkTimer = new QTimer(this);
	_checkTimer->setInterval(1000);

	connect(_checkTimer, &QTimer::timeout, this, &AutoTimingService::doTimingSchedule);
}

bool AutoTimingService::start()
{
	QSettings systemModes(CONFIG_FILE_PATH, QSettings::IniFormat);
	_isStrategyAutoTimingStop = systemModes.value("GlobalSetting/AutoStrategyStop").toBool();

	_checkTimer->start();
	return true;
}

void AutoTimingService::setStrategyStopSwitch(bool flag_)
{
	_isStrategyAutoTimingStop = flag_;

	QSettings systemModes(CONFIG_FILE_PATH, QSettings::IniFormat);
	systemModes.setValue("GlobalSetting/AutoStrategyStop", _isStrategyAutoTimingStop);
}

void AutoTimingService::doTimingSchedule()
{
	if (_isStrategyAutoTimingStop)
	{
		auto exchanges = InstrumentDataModel::getInstance().getExchanges();
		if (!exchanges.size())
		{
			auto ins = InstrumentDataModel::getInstance().data();
			if (ins.size())
			{
				exchanges << ins[0]->exchangeId;
			}
		}
		for (auto exchange : exchanges)
		{
			auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(exchange).time();
			auto endTime = QTime();
			if (exchangeTime > QTime(10, 13, 45) && exchangeTime < QTime(10, 15))
			{
				endTime = QTime(10, 14);
			}
			else if (exchangeTime > QTime(11, 28, 45) && exchangeTime < QTime(11, 30))
			{
				endTime = QTime(11, 29);
			}
			else if (exchangeTime > QTime(14, 58, 45) && exchangeTime < QTime(15, 0))
			{
				endTime = QTime(14, 59);
			}
			else if (exchangeTime > QTime(22, 58, 45) && exchangeTime < QTime(23, 0))
			{
				endTime = QTime(22, 59);
			}

			if (exchangeTime > QTime(15, 3) && exchangeTime < QTime(15, 4) && !_todayLogFlag)
			{
				_todayLogFlag = true;
				outputClientMMLog();
			}

			if(endTime != QTime())
			{
				if (!_hintFlag)
				{
					_hintFlag = true;

					auto countdownDialog = new StrategyAutoStopCountDownDialog();
					countdownDialog->setEndTime(endTime);
					countdownDialog->setExchange(exchange);

					emit autoStop();

					countdownDialog->exec();
				}
			}
			else
			{
				_hintFlag = false;
			}
		}
	}
}