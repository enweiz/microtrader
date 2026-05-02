#include "OrderPanel.h"
#include "PortfolioDataModel.h"
#include "OrderDataModel.h"
#include "ExecDataModel.h"
#include "LighteningOrderPanel.h"

#include <QRadioButton>
#include <QPushButton>
#include <QSpinBox>
#include <QtGlobal>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QCompleter>

OrderPanel::OrderPanel(QWidget *parent)
	: QWidget(parent)
{
	ui.setupUi(this);
	connect(ui.buyRadioButton, &QRadioButton::toggled, this, &OrderPanel::onBuyRationButtonCheck);
	connect(ui.sellRadioButton, &QRadioButton::toggled, this, &OrderPanel::onSellRationButtonCheck);
	connect(ui.sendPushButton, &QPushButton::clicked, this, &OrderPanel::onSendOrderButtonClick);
	connect(ui.changeModePushButton, &QPushButton::clicked, this, &OrderPanel::onChangeModePushButtonClicked);
	connect(ui.orderTypeComboBox, &QComboBox::currentTextChanged, this, &OrderPanel::onOrderTypeChange);
	auto instrumentModel = &InstrumentDataModel::getInstance();
	onInstrumentsReset();
	connect(instrumentModel, &InstrumentDataModel::modelReset, this, &OrderPanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsInserted, this, &OrderPanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsRemoved, this, &OrderPanel::onInstrumentsReset);
	connect(ui.instrumentComboBox, qOverload<const QString &>(&QComboBox::currentIndexChanged), this, &OrderPanel::onInstrumentComboBoxChanged);
	connect(ui.volumeSpinBox, qOverload<int>(&QSpinBox::valueChanged), [this](int value)
	{
		switch (value)
		{
		case 0:
			ui.sendPushButton->setEnabled(false);
			break;
		default:
			ui.sendPushButton->setEnabled(true);
			break;
		}
	});
	ui.orderTypeComboBox->addItems({ "Limit", "FOK", "FAK", "行权", "弃权" });
	ui.portfolioComboBox->setModel(&PortfolioDataModel::getInstance());
	ui.portfolioComboBox->setModelColumn(1);
	ui.openCloseComboBox->addItem("AUTO");
	for (int i = 0; i < static_cast<int>(OpenClose::UNINITIALIZED); ++i)
	{
		ui.openCloseComboBox->addItem(OpenCloseText[static_cast<OpenClose>(i)]);
	}
	ui.volumeSpinBox->setMinimum(0);
	ui.volumeSpinBox->setMaximum(100);
	ui.volumeSpinBox->installEventFilter(this);
	ui.priceDoubleSpinBox->installEventFilter(this);
	ui.instrumentComboBox->installEventFilter(this);
	ui.portfolioComboBox->installEventFilter(this);
}

void OrderPanel::reset(std::shared_ptr<InstrumentData> pInstrument_, LongShort longShort_)
{
	_pInstrument = pInstrument_;
	initialize(longShort_);
}

void OrderPanel::initialize(LongShort longShort_)
{
	ui.instrumentComboBox->setCurrentText(_pInstrument->instrumentId);
	ui.priceDoubleSpinBox->setDecimals(_pInstrument->numOfDigits);
	ui.priceDoubleSpinBox->setSingleStep(_pInstrument->mintick);
	ui.priceDoubleSpinBox->setMaximum(static_cast<double>(_pInstrument->upperLimit) / _pInstrument->minTickMultiplier);
	ui.priceDoubleSpinBox->setMinimum(static_cast<double>(_pInstrument->lowerLimit) / _pInstrument->minTickMultiplier);

	ui.volumeSpinBox->setFocus();

	switch (longShort_)
	{
	case LongShort::LONG:
		ui.buyRadioButton->setChecked(true); 
		onBuyRationButtonCheck(true);
		break;
	case LongShort::SHORT:
		ui.sellRadioButton->setChecked(true);
		onSellRationButtonCheck(true);
		break;
	default:
		ui.buyRadioButton->setChecked(true);
		break;
	}

	switch (ui.volumeSpinBox->value())
	{
	case 0:
		ui.sendPushButton->setEnabled(false);
		break;
	default:
		ui.sendPushButton->setEnabled(true);
		break;
	}
}

void OrderPanel::onOrderTypeChange(const QString &newContent_)
{
	if (newContent_ == "Limit" || newContent_ == "FOK" || newContent_ == "FAK")
	{
		ui.buyRadioButton->setEnabled(true);
		ui.sellRadioButton->setEnabled(true);
		ui.priceDoubleSpinBox->setEnabled(true);
		ui.portfolioComboBox->setEnabled(true);
		if (ui.buyRadioButton->isChecked())
		{
			ui.sendPushButton->setText("Send Bid");
		}
		else
		{
			ui.sendPushButton->setText("Send Ask");
		}
	}
	else if (newContent_ == "行权" || newContent_ == "弃权")
	{
		ui.buyRadioButton->setEnabled(false);
		ui.sellRadioButton->setEnabled(false);
		ui.priceDoubleSpinBox->setEnabled(false);
		ui.portfolioComboBox->setEnabled(false);
		ui.sendPushButton->setText(newContent_);
	}
}

void OrderPanel::onBuyRationButtonCheck(bool checked_)
{
	if (!_pInstrument) return;
	ui.priceDoubleSpinBox->setValue(static_cast<double>(_pInstrument->marketAskPrice) / _pInstrument->minTickMultiplier);
	ui.volumeSpinBox->setValue(std::min<int>(_pInstrument->marketAskVolume, _pInstrument->lots[0]));
	ui.sendPushButton->setText("Send Bid");
}

void OrderPanel::onSellRationButtonCheck(bool checked_)
{
	if (!_pInstrument) return;
	ui.priceDoubleSpinBox->setValue(static_cast<double>(_pInstrument->marketBidPrice) / _pInstrument->minTickMultiplier);
	ui.volumeSpinBox->setValue(std::min<int>(_pInstrument->marketBidVolume, _pInstrument->lots[0]));
	ui.sendPushButton->setText("Send Ask");
}

void OrderPanel::onSendOrderButtonClick()
{
	if (!_pInstrument) return;
	QString orderTypeString = ui.orderTypeComboBox->currentText();
	if (orderTypeString == "Limit" || orderTypeString == "FOK" || orderTypeString == "FAK")
	{
		OrderData order;
		order.instrumentId = ui.instrumentComboBox->currentText();
		order.exchangeId = _pInstrument->exchangeId;
		order.orderPrice = static_cast<int>(ui.priceDoubleSpinBox->value() * _pInstrument->minTickMultiplier + 0.5);
		order.volumeOriginalTotal = ui.volumeSpinBox->value();
		order.orderType = OrderType::LIMIT;

		if (orderTypeString == "Limit")
			order.matchCondition = MatchCondition::GFD;
		else if (orderTypeString == "FOK")
			order.matchCondition = MatchCondition::FOK;
		else if (orderTypeString == "FAK")
			order.matchCondition = MatchCondition::IOC;
		int openCloseTypeNum = ui.openCloseComboBox->currentIndex();
		if (openCloseTypeNum)
			order.openClose = static_cast<OpenClose>(openCloseTypeNum - 1);
		order.portfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(ui.portfolioComboBox->currentText());
		order.longShort = ui.buyRadioButton->isChecked() ? LongShort::LONG : LongShort::SHORT;
		OrderDataModel::getInstance().sendOrder(order);
		ui.volumeSpinBox->setValue(0);
		ui.volumeSpinBox->setFocus();
	}
	else if (orderTypeString == "行权" || orderTypeString == "弃权")
	{
		ExecData exec;
		exec.instrumentId = ui.instrumentComboBox->currentText();
		exec.exchangeId = _pInstrument->exchangeId;
		exec.platformId = _pInstrument->platformId;
		exec.volume = ui.volumeSpinBox->value();
		if (orderTypeString == "行权")
		{
			exec.execType = ExecType::EXEC;
		}
		else if (orderTypeString == "弃权")
		{
			exec.execType = ExecType::ABANDON;
		}
		int openCloseTypeNum = ui.openCloseComboBox->currentIndex();
		if (openCloseTypeNum)
		{
			exec.openClose = static_cast<OpenClose>(openCloseTypeNum - 1);
		}
		else
		{
			exec.openClose = OpenClose::CLOSE;
		}
		ExecDataModel::getInstance().sendExec(exec);
		ui.volumeSpinBox->setValue(0);
		ui.volumeSpinBox->setFocus();
	}
}

void OrderPanel::onInstrumentComboBoxChanged(const QString &newInstrumentId_)
{
	auto newpInstrument = InstrumentDataModel::getInstance().getInstrumentById(newInstrumentId_);
	if (newpInstrument != _pInstrument && newpInstrument)
	{
		auto longShort = ui.buyRadioButton->isChecked() ? LongShort::LONG : LongShort::SHORT;
		reset(newpInstrument, longShort);
	}
}

bool OrderPanel::eventFilter(QObject *obj_, QEvent *event_)
{
	if (event_->type() == QEvent::KeyPress)
	{
		QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event_);
		switch (keyEvent->key())
		{
		case Qt::Key_Enter:
		case Qt::Key_Return:
			ui.sendPushButton->click();
			return true;
		default:
			return QObject::eventFilter(obj_, event_);
		}
	}
	else
	{
		return QObject::eventFilter(obj_, event_);
	}
}

void OrderPanel::onInstrumentsReset()
{
	ui.instrumentComboBox->clear();
	auto const& instruments = InstrumentDataModel::getInstance().data();
	if (!instruments.size()) return;
	QList<QString> instrumentIdList;
	for (auto pInstrument : instruments)
	{
		ui.instrumentComboBox->addItem(pInstrument->instrumentId);
		instrumentIdList += pInstrument->instrumentId;
	}
	auto completer = new QCompleter(instrumentIdList, this);
	ui.instrumentComboBox->setCompleter(completer);
	_pInstrument = instruments[0];
	ui.buyRadioButton->setChecked(true);
	onBuyRationButtonCheck(true);
}

void OrderPanel::onChangeModePushButtonClicked()
{
	auto& lighteningOrderPanel = LighteningOrderPanel::getInstance();

	auto instrumentId = ui.instrumentComboBox->currentText();
	auto portfolioId = ui.portfolioComboBox->currentText();

	QString orderTypeString = ui.orderTypeComboBox->currentText();
	MatchCondition orderType;
	if (orderTypeString == "Limit")
		orderType = MatchCondition::GFD;
	else if (orderTypeString == "FOK")
		orderType = MatchCondition::FOK;
	else if (orderTypeString == "FAK")
		orderType = MatchCondition::IOC;

	int volume = ui.volumeSpinBox->value();

	auto openCloseTypeNum = ui.openCloseComboBox->currentIndex();
	if (openCloseTypeNum)
	{
		lighteningOrderPanel.setOrderProfile(instrumentId, portfolioId, orderType, volume, static_cast<OpenClose>(openCloseTypeNum - 1));
	}
	else
	{
		lighteningOrderPanel.setOrderProfile(instrumentId, portfolioId, orderType, volume, OpenClose::UNINITIALIZED);
	}
	
	if (lighteningOrderPanel.isMinimized())
	{
		lighteningOrderPanel.showNormal();
	}
	lighteningOrderPanel.show();
	lighteningOrderPanel.activateWindow();
	lighteningOrderPanel.raise();

	close();
}