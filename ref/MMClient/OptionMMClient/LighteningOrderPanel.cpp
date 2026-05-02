#include "LighteningOrderPanel.h"
#include "PortfolioDataModel.h"
#include "OrderDataModel.h"
#include "LighteningOrderPanelModel.h"


#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCompleter>
#include <QLabel>
#include <QHeaderView>
#include <QScrollBar>

LighteningOrderPanel::LighteningOrderPanel(QWidget *parent) : QDialog(parent)
{
	_orderPanelTable = new QTableView(this);
	_orderPanelTable->setModel(&LighteningOrderPanelModel::getInstance());
	_orderPanelDelegate = new LighteningOrderPanelDelegate(this);
	_orderPanelTable->setItemDelegate(_orderPanelDelegate);
	_orderPanelTable->verticalHeader()->setDefaultSectionSize(20);
	_orderPanelTable->horizontalHeader()->setStretchLastSection(true);
	_orderPanelTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	_orderPanelTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	for (int i = 0; i < LighteningOrderPanelModel::getInstance().columnCount(); ++i)
	{
		_orderPanelTable->setColumnWidth(i, 50);
	}
	_orderPanelTable->setMinimumSize(255, 250);

	auto mainLayout = new QHBoxLayout();
	auto rightLayout = new QVBoxLayout();

	_instrumentComboBox = new QComboBox(this);
	_instrumentComboBox->setEditable(true);
	_instrumentComboBox->setDuplicatesEnabled(false);
	
	auto volumeLayout = new QHBoxLayout();
	_volumeSpinBox = new QSpinBox(this);
	_volumeSpinBox->setMinimum(0);
	_volumeSpinBox->setMaximum(100);
	_volumeSpinBox->setAlignment(Qt::AlignRight);
	_volumeSpinBox->setValue(10);
	volumeLayout->addWidget(new QLabel("volume:"), 0);
	volumeLayout->addWidget(_volumeSpinBox, 1);

	_openCloseComboBox = new QComboBox(this);
	_openCloseComboBox->insertItem(0, "AUTO");
	for (int i = 0; i < static_cast<int>(OpenClose::UNINITIALIZED); ++i)
	{
		_openCloseComboBox->insertItem(i + 1, OpenCloseText[static_cast<OpenClose>(i)]);
	}

	//0: Limit, 1: FOK, 2: FAK
	_orderTypeComboBox = new QComboBox(this);
	_orderTypeComboBox->insertItem(0, "Limit");
	_orderTypeComboBox->insertItem(1, "FOK");
	_orderTypeComboBox->insertItem(2, "FAK");

	_portfolioComboBox = new QComboBox(this);
	_portfolioComboBox->setModel(&PortfolioDataModel::getInstance());
	_portfolioComboBox->setModelColumn(1);

	_lockCheckBox = new QCheckBox("交易功能锁定", this);
	_lockCheckBox->setChecked(true);
	connect(_lockCheckBox, &QCheckBox::clicked, [this]() { _orderPanelDelegate->setLockFlag(_lockCheckBox->isChecked()); });

	_keepCenterCheckBox = new QCheckBox("中间价居中", this);
	connect(_keepCenterCheckBox, &QCheckBox::clicked,
		[this]() { LighteningOrderPanelModel::getInstance().setAutoMid(_keepCenterCheckBox->isChecked()); });

	_autoDeleteOldOrderCheckBox = new QCheckBox("自动撤掉同向挂单", this);

	rightLayout->addWidget(new QLabel("InstrumentId:"));
	rightLayout->addWidget(_instrumentComboBox);
	rightLayout->addLayout(volumeLayout);
	rightLayout->addWidget(new QLabel("Openclose:"));
	rightLayout->addWidget(_openCloseComboBox);
	rightLayout->addWidget(new QLabel("OrderType:"));
	rightLayout->addWidget(_orderTypeComboBox);
	rightLayout->addWidget(new QLabel("Portfolio:"));
	rightLayout->addWidget(_portfolioComboBox);
	rightLayout->addStretch();
	rightLayout->addWidget(_lockCheckBox);
	rightLayout->addWidget(_keepCenterCheckBox);
	rightLayout->addWidget(_autoDeleteOldOrderCheckBox);

	mainLayout->addWidget(_orderPanelTable, 1);
	mainLayout->addLayout(rightLayout, 0);

	setLayout(mainLayout);

	auto instrumentModel = &InstrumentDataModel::getInstance();
	onInstrumentsReset();
	connect(instrumentModel, &InstrumentDataModel::modelReset, this, &LighteningOrderPanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsInserted, this, &LighteningOrderPanel::onInstrumentsReset);
	connect(instrumentModel, &InstrumentDataModel::rowsRemoved, this, &LighteningOrderPanel::onInstrumentsReset);
	connect(_instrumentComboBox, qOverload<const QString &>(&QComboBox::currentIndexChanged), this, &LighteningOrderPanel::onInstrumentComboBoxChanged);

	setWindowTitle("点价下单");
	
	setFixedWidth(420);

	LighteningOrderPanelModel::getInstance().noticeWindowInitialized();
}

//调用者保证指针非空
void LighteningOrderPanel::reset(std::shared_ptr<InstrumentData> pInstrument_)
{
	_pInstrument = pInstrument_;
	LighteningOrderPanelModel::getInstance().setInstrument(_pInstrument);
}

void LighteningOrderPanel::onInstrumentComboBoxChanged(const QString &newInstrumentId_)
{
	auto newpInstrument = InstrumentDataModel::getInstance().getInstrumentById(newInstrumentId_);
	if (newpInstrument != _pInstrument && newpInstrument)
	{
		reset(newpInstrument);
		_volumeSpinBox->setValue(newpInstrument->lots[0]);
	}
}

void LighteningOrderPanel::onInstrumentsReset()
{
	_instrumentComboBox->clear();
	auto const& instruments = InstrumentDataModel::getInstance().data();
	if (!instruments.size()) return;
	QList<QString> instrumentIdList;
	for (auto pInstrument : instruments)
	{
		_instrumentComboBox->addItem(pInstrument->instrumentId);
		instrumentIdList += pInstrument->instrumentId;
	}
	auto completer = new QCompleter(instrumentIdList, this);
	_instrumentComboBox->setCompleter(completer);
	_pInstrument = instruments[0];
	LighteningOrderPanelModel::getInstance().setInstrument(_pInstrument);
}

void LighteningOrderPanel::sendOrder(int price_, LongShort longShort_)
{
	if (_autoDeleteOldOrderCheckBox->isChecked())
	{
		OrderDataModel::getInstance().deleteOrderByInstrument(_pInstrument->instrumentId, longShort_);
	}

	OrderData order;
	order.instrumentId = _pInstrument->instrumentId;
	order.exchangeId = _pInstrument->exchangeId;
	order.orderPrice = price_;
	order.volumeOriginalTotal = _volumeSpinBox->value();
	order.orderType = OrderType::LIMIT;
	auto orderTypeString = _orderTypeComboBox->currentText();
	if (orderTypeString == "Limit")
		order.matchCondition = MatchCondition::GFD;
	else if (orderTypeString == "FOK")
		order.matchCondition = MatchCondition::FOK;
	else if (orderTypeString == "FAK")
		order.matchCondition = MatchCondition::IOC;
	int openCloseTypeNum = _openCloseComboBox->currentIndex();
	if (openCloseTypeNum)
		order.openClose = static_cast<OpenClose>(openCloseTypeNum - 1);
	order.portfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(_portfolioComboBox->currentText());
	order.longShort = longShort_;
	OrderDataModel::getInstance().sendOrder(order);
}

void LighteningOrderPanel::deleteOrder(int price_, LongShort longShort_)
{
	OrderDataModel::getInstance().deleteOrderByInstrumentAndPrice(_pInstrument->instrumentId, longShort_, price_);
}

int LighteningOrderPanel::getTableHeight()
{
	if (_orderPanelTable)
	{
		return _orderPanelTable->height();
	}
	else
	{
		return 0;
	}
}

void LighteningOrderPanel::setOrderProfile(QString instrumentId_, QString portfolioId_, MatchCondition orderType_, int volume_, OpenClose openClose_)
{
	auto pIns = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
	if (pIns)
	{
		reset(pIns);
		_instrumentComboBox->setCurrentText(instrumentId_);
		_portfolioComboBox->setCurrentText(portfolioId_);
		if (orderType_ == MatchCondition::GFD)
		{
			_orderTypeComboBox->setCurrentIndex(0);
		}
		else if (orderType_ == MatchCondition::FOK)
		{
			_orderTypeComboBox->setCurrentIndex(1);
		}
		else if (orderType_ == MatchCondition::IOC)
		{
			_orderTypeComboBox->setCurrentIndex(2);
		}
		_volumeSpinBox->setValue(volume_);
		if (openClose_ != OpenClose::UNINITIALIZED)
		{
			_openCloseComboBox->setCurrentIndex(static_cast<int>(openClose_) + 1);
		}
	}
}
void LighteningOrderPanel::setPortfolioAndInstrument(const QString& portfolioName, const QString& instrumentId) {
	_instrumentComboBox->setCurrentText(instrumentId);
	_portfolioComboBox->setCurrentText(portfolioName);
	onInstrumentComboBoxChanged(instrumentId);

}