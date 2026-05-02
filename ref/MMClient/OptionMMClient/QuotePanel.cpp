#include "QuotePanel.h" 
#include "PortfolioDataModel.h"
#include "QuoteListModel.h"  

#include <QRadioButton>
#include <QPushButton>
#include <QSpinBox>
#include <QtGlobal>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QCompleter>
 
QuotePanel::QuotePanel(QWidget *parent)
	: QWidget(parent)
{
	ui.setupUi(this);
	connect(ui.sendPushButton, &QPushButton::clicked, this, &QuotePanel::onSendOrderButtonClick);
	auto instrumentModel = &InstrumentDataModel::getInstance();
	onInstrumentsReset();
	connect(instrumentModel, &InstrumentDataModel::modelReset, this, &QuotePanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsInserted, this, &QuotePanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsRemoved, this, &QuotePanel::onInstrumentsReset);
	connect(ui.instrumentComboBox, qOverload<const QString &>(&QComboBox::currentIndexChanged), this, &QuotePanel::onInstrumentComboBoxChanged);
	connect(ui.buyVolumeSpinBox, qOverload<int>(&QSpinBox::valueChanged), [this](int )
	{
		ui.sendPushButton->setEnabled(ui.buyVolumeSpinBox->value()!=0|| ui.sellVolumeSpinBox->value() != 0);
	});
	connect(ui.sellVolumeSpinBox, qOverload<int>(&QSpinBox::valueChanged), [this](int )
	{
		ui.sendPushButton->setEnabled(ui.buyVolumeSpinBox->value() != 0 || ui.sellVolumeSpinBox->value() != 0);
	});

	ui.portfolioComboBox->setModel(&PortfolioDataModel::getInstance());
	ui.portfolioComboBox->setModelColumn(1);
	ui.buyOpenCloseComboBox->addItem("AUTO");
	for (int i = 0; i < static_cast<int>(OpenClose::UNINITIALIZED); ++i)
	{
		ui.buyOpenCloseComboBox->addItem(OpenCloseText[static_cast<OpenClose>(i)]);
	}
	ui.buyVolumeSpinBox->setMinimum(0);
	ui.buyVolumeSpinBox->setMaximum(100);
	ui.buyVolumeSpinBox->installEventFilter(this);
	ui.buyPriceDoubleSpinBox->installEventFilter(this);

	ui.sellOpenCloseComboBox->addItem("AUTO");
	for (int i = 0; i < static_cast<int>(OpenClose::UNINITIALIZED); ++i)
	{
		ui.sellOpenCloseComboBox->addItem(OpenCloseText[static_cast<OpenClose>(i)]);
	}
	ui.sellVolumeSpinBox->setMinimum(0);
	ui.sellVolumeSpinBox->setMaximum(100);
	ui.sellVolumeSpinBox->installEventFilter(this);
	ui.sellPriceDoubleSpinBox->installEventFilter(this);
	ui.instrumentComboBox->installEventFilter(this);
	ui.portfolioComboBox->installEventFilter(this);
}

void QuotePanel::reset(std::shared_ptr<InstrumentData> pInstrument_)
{
	_pInstrument = pInstrument_;
	initialize();
}

void QuotePanel::initialize()
{
	ui.instrumentComboBox->setCurrentText(_pInstrument->instrumentId);
	ui.buyPriceDoubleSpinBox->setDecimals(_pInstrument->numOfDigits);
	ui.buyPriceDoubleSpinBox->setSingleStep(_pInstrument->mintick);
	ui.buyPriceDoubleSpinBox->setMaximum(static_cast<double>(_pInstrument->upperLimit) / _pInstrument->minTickMultiplier);
	ui.buyPriceDoubleSpinBox->setMinimum(static_cast<double>(_pInstrument->lowerLimit) / _pInstrument->minTickMultiplier);
	ui.sellPriceDoubleSpinBox->setDecimals(_pInstrument->numOfDigits);
	ui.sellPriceDoubleSpinBox->setSingleStep(_pInstrument->mintick);
	ui.sellPriceDoubleSpinBox->setMaximum(static_cast<double>(_pInstrument->upperLimit) / _pInstrument->minTickMultiplier);
	ui.sellPriceDoubleSpinBox->setMinimum(static_cast<double>(_pInstrument->lowerLimit) / _pInstrument->minTickMultiplier);

	ui.buyVolumeSpinBox->setFocus();

	ui.buyPriceDoubleSpinBox->setValue(static_cast<double>(_pInstrument->lowerLimit) / _pInstrument->minTickMultiplier);
	ui.buyVolumeSpinBox->setValue( _pInstrument->lots[0]);
	ui.sellPriceDoubleSpinBox->setValue(static_cast<double>(_pInstrument->upperLimit) / _pInstrument->minTickMultiplier);
	ui.sellVolumeSpinBox->setValue(_pInstrument->lots[0]);
 
	ui.sendPushButton->setEnabled(ui.buyVolumeSpinBox->value() != 0 || ui.sellVolumeSpinBox->value());
}
 
void QuotePanel::onSendOrderButtonClick()
{
	if (!_pInstrument) return;
 
	QuoteData order;
	order.instrumentId = ui.instrumentComboBox->currentText();
	order.exchangeId = _pInstrument->exchangeId;

	int buyOpenCloseTypeNum = ui.buyOpenCloseComboBox->currentIndex();
	if (buyOpenCloseTypeNum)
		order.bidOpenClose = static_cast<OpenClose>(buyOpenCloseTypeNum - 1);
	order.bidOrderPrice = static_cast<int>(ui.buyPriceDoubleSpinBox->value() * _pInstrument->minTickMultiplier + 0.5);
	order.bidVolumeOriginalTotal = ui.buyVolumeSpinBox->value();

	int sellOpenCloseTypeNum = ui.sellOpenCloseComboBox->currentIndex();
	if (sellOpenCloseTypeNum)
		order.askOpenClose = static_cast<OpenClose>(sellOpenCloseTypeNum - 1);
	order.askOrderPrice = static_cast<int>(ui.sellPriceDoubleSpinBox->value() * _pInstrument->minTickMultiplier + 0.5);
	order.askVolumeOriginalTotal = ui.sellVolumeSpinBox->value();

	order.portfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(ui.portfolioComboBox->currentText());  
	QuoteListModel::getInstance().sendQuote(order);
	ui.buyVolumeSpinBox->setValue(_pInstrument->lots[0]);
	ui.sellVolumeSpinBox->setValue(_pInstrument->lots[0]);

	ui.buyVolumeSpinBox->setFocus();
	 
}

void QuotePanel::onInstrumentComboBoxChanged(const QString &newInstrumentId_)
{
	auto newpInstrument = InstrumentDataModel::getInstance().getInstrumentById(newInstrumentId_);
	if (newpInstrument != _pInstrument && newpInstrument)
	{ 
		reset(newpInstrument);
	}
}

bool QuotePanel::eventFilter(QObject *obj_, QEvent *event_)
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

void QuotePanel::onInstrumentsReset()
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
	reset(_pInstrument);
}
 