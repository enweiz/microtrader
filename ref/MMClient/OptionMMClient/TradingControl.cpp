#include "TradingControl.h"
#include "OptionPricingUtilities.h"
#include "Functions.h"
#include "MessageService.h"
#include "TradingControlParingProxyModel.h"
#include "TradingControlProxyModel.h"
#include "InstrumentDataModel.h"

#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QLineEdit>
#include <QButtonGroup>
#include <algorithm>
#include <QTableView>
#include <QHeaderView>
#include <QLabel>

using namespace::std;

TradingControl::TradingControl(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);
	createExchangeFilter();
	createUnderlyingFilter();
	createExpiryDatePushButton();
	createTable();
	createGridGroupBox();

	auto currentExchangeText = _exchangeFilterComboBox->itemText(0);
	emit _exchangeFilterComboBox->currentTextChanged(currentExchangeText);
	auto currentUnderlyingText = _underlyingFilterComboBox->itemText(0);
	emit _underlyingFilterComboBox->currentTextChanged(currentUnderlyingText);
}

void TradingControl::createExpiryDatePushButton()
{
	auto actionMenu = new QMenu(this);

	_checkAllExpiryDateAciton = new QAction("All", actionMenu);
	_checkAllExpiryDateAciton->setCheckable(true);
	_checkAllExpiryDateAciton->setChecked(true);
	actionMenu->addAction(_checkAllExpiryDateAciton);
	connect(_checkAllExpiryDateAciton, &QAction::triggered, this, &TradingControl::onExpiryTrigger);

	_checkNoneExpiryDateAciton = new QAction("None", actionMenu);
	_checkNoneExpiryDateAciton->setCheckable(true);
	actionMenu->addAction(_checkNoneExpiryDateAciton);
	connect(_checkNoneExpiryDateAciton, &QAction::triggered, this, &TradingControl::onExpiryTrigger);

	_expiryDateButton = new QPushButton("Expiry dates", this);
	_expiryDateButton->setMenu(actionMenu);
	_expiryDateButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void TradingControl::createTable()
{
	_feedCodeTableView = new QTableView();
	_feedCodeTableView->verticalHeader()->setDefaultSectionSize(20);
	_feedCodeTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

	auto sourceModel = &InstrumentDataModel::getInstance();
	auto callPutParingProxyModel = new TradingControlParingProxyModel(_feedCodeTableView);
	callPutParingProxyModel->setSourceModel(sourceModel);

	auto filterProxyModel = new TradingControlProxyModel(_feedCodeTableView);
	
	connect(this, &TradingControl::underlyingFilterChanged, filterProxyModel, &TradingControlProxyModel::setUnderlyingFilter);
	connect(this, &TradingControl::exchangeFilterChanged, filterProxyModel, &TradingControlProxyModel::setExchangeFilter);
	connect(this, &TradingControl::expiryDateFilterAdd,	filterProxyModel, &TradingControlProxyModel::addExpiryDateFilter);
	connect(this, &TradingControl::expiryDateFilterRemove, filterProxyModel, &TradingControlProxyModel::removeExpiryDateFilter);
	connect(this, &TradingControl::allExpiryDateSelected, filterProxyModel, &TradingControlProxyModel::onAllExpirySelect);
	connect(this, &TradingControl::noneExpiryDateSelected, filterProxyModel, &TradingControlProxyModel::onNoneExpirySelect);
	
	filterProxyModel->setSourceModel(callPutParingProxyModel);

	//_itemDelegate = new TradingControlDelegate(this);
	//_feedCodeTableView->setItemDelegate(_itemDelegate);

	_feedCodeTableView->setModel(filterProxyModel);

	auto nColumns = static_cast<int>(InstrumentColumnHeader::Count) * 2;
	for (int i = 0; i < nColumns; ++i)
	{
		//此处可以把设定的结果显示出来，但略显累赘
		if (static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID) != i && 
			static_cast<int>(InstrumentColumnHeader::STRIKE) != i &&/*
			static_cast<int>(InstrumentColumnHeader::OFFSET_ADJUSTMENT) != i &&
			static_cast<int>(InstrumentColumnHeader::VOLATILITY_ADJUSTMENT) != i &&*/
			(static_cast<int>(InstrumentColumnHeader::Count) + static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID)) != i) /*&&
			(static_cast<int>(InstrumentColumnHeader::Count) + static_cast<int>(InstrumentColumnHeader::OFFSET_ADJUSTMENT)) != i &&
			(static_cast<int>(InstrumentColumnHeader::Count) + static_cast<int>(InstrumentColumnHeader::VOLATILITY_ADJUSTMENT)) != i)*/
		{
			_feedCodeTableView->setColumnHidden(i, true);
		}
	}

	//目前刚打开窗口时置于vol调整位
	auto validator = new QDoubleValidator();
	_stepLineEdit = new QLineEdit();
	_stepLineEdit->setValidator(validator);
	_stepLineEdit->setText(QString::number(_volStep));
	_stepLineEdit->setFixedWidth(70);
	_stepLineEdit->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	_adjustButtonGroup = new QButtonGroup();
	_volButton = new QRadioButton(tr("Vol"));
	_offsetButton = new QRadioButton(tr("Offset"));
	_adjustButtonGroup->addButton(_volButton);
	_adjustButtonGroup->addButton(_offsetButton);
	_volButton->setChecked(true);

	connect(_stepLineEdit, SIGNAL(textChanged(const QString &)), this, SLOT(onStepChanged(const QString &)));

	connect(_volButton, SIGNAL(clicked()), this, SLOT(onVolButtonClicked()));
	connect(_offsetButton, SIGNAL(clicked()), this, SLOT(onOffsetButtonClicked()));

	_additionButton = new QPushButton("+", this);
	_additionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_additionButton->setFont(QFont("add", 80));
	connect(_additionButton, SIGNAL(clicked()), this, SLOT(onAddClicked()));

	_subtractionButton = new QPushButton("-", this);
	_subtractionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_subtractionButton->setFont(QFont("sub", 80));
	connect(_subtractionButton, SIGNAL(clicked()), this, SLOT(onSubClicked()));
}

void TradingControl::onVolButtonClicked()
{
	_stepLineEdit->setText(QString::number(_volStep));
}

void TradingControl::onOffsetButtonClicked()
{
	_stepLineEdit->setText(QString::number(_bosStep));
}

void TradingControl::createExchangeFilter()
{
	auto exchanges = InstrumentDataModel::getInstance().getExchanges();
	_exchangeFilterComboBox = new QComboBox();
	_exchangeFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	for (auto exchange : exchanges)
		_exchangeFilterComboBox->addItem(ExchangeIdText[exchange]);
	_exchangeFilterComboBox->setEditable(false);
	connect(_exchangeFilterComboBox, &QComboBox::currentTextChanged, this, &TradingControl::onExchangeFilterCurrentChange);
}

void TradingControl::createUnderlyingFilter()
{
	QStringList underlyings;
	_underlyingFilterComboBox = new QComboBox();
	connect(_underlyingFilterComboBox, &QComboBox::currentTextChanged, this, &TradingControl::onUnderlyingFilterCurrentChange);
	_underlyingFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingFilterComboBox->addItems(underlyings);
	_underlyingFilterComboBox->setEditable(false);
	if (_exchangeFilterComboBox != nullptr)
	{
		ExchangeId exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
		underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	}
}

void TradingControl::createGridGroupBox()
{
	auto mainLayout = new QGridLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_exchangeFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_underlyingFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_expiryDateButton, 0, Qt::AlignLeft);
	topLayout->addStretch();

	auto rightLayout = new QGridLayout();
	rightLayout->addWidget(new QLabel("Adjust: "), 0, 1);
	rightLayout->addWidget(_volButton, 0, 2);
	rightLayout->addWidget(_offsetButton, 1, 2);
	rightLayout->addWidget(new QLabel("StepSize: "), 2, 1);
	rightLayout->addWidget(_stepLineEdit, 2, 2);
	rightLayout->addWidget(_additionButton, 3, 2);
	rightLayout->addWidget(_subtractionButton, 4, 2);
	rightLayout->setSizeConstraint(QLayout::SetFixedSize);
	rightLayout->setRowStretch(5, 1);

	mainLayout->addLayout(topLayout, 0, 0);
	mainLayout->addWidget(_feedCodeTableView, 1, 0);
	mainLayout->addLayout(rightLayout, 1, 1);

	setLayout(mainLayout);
}

void TradingControl::onExchangeFilterCurrentChange(const QString &currentText_)
{
	emit exchangeFilterChanged(currentText_);
	ExchangeId exchangeId = ExchangeIdText.key(currentText_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	if (_underlyingFilterComboBox != nullptr)
	{
		_underlyingFilterComboBox->clear();
		_underlyingFilterComboBox->addItems(underlyings);
	}
}

void TradingControl::onUnderlyingFilterCurrentChange(const QString &currentText_)
{
	// 通知Proxy model关于filter的变化
	emit underlyingFilterChanged(currentText_);
	auto expiryDateMenu = _expiryDateButton->menu();

	// 从expiryDate menu中删除之前的日期选择按钮
	for (auto action : _expiryDateToggleActionVector)
	{
		expiryDateMenu->removeAction(action);
	}
	_expiryDateToggleActionVector.clear();

	// 从数据中取得新的underlying的到期日序列并排序
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, currentText_);
	std::sort(expiryDates.begin(), expiryDates.end());

	// 添加新的日期选择按钮
	for (auto date : expiryDates)
	{
		auto action = new QAction(date.toString("yyyy-MM-dd"), expiryDateMenu);
		action->setCheckable(true);
		_expiryDateToggleActionVector.push_back(action);
		expiryDateMenu->addAction(action);
		connect(action, &QAction::triggered, this, &TradingControl::onExpiryTrigger);
	}

	if (expiryDates.size() > 0)
	{
		auto instruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, currentText_, expiryDates[0]);
		if (instruments.size() > 0)
		{
			auto instrument = instruments[0].first;
			auto baseInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrument->baseInstrumentId);
			if (baseInstrument)
			{
				_bosStep = baseInstrument->mintick;
			}
		}
	}
}

void TradingControl::onExpiryTrigger(bool checked_)
{
	auto action = static_cast<QAction*>(sender());
	if (action->iconText() == "All")
	{
		if (!checked_)
		{
			action->setChecked(true);
		}
		else
		{
			_checkNoneExpiryDateAciton->setChecked(false);
			for (auto act : _expiryDateToggleActionVector)
				act->setChecked(false);
			emit allExpiryDateSelected();
		}
	}
	else if (action->iconText() == "None")
	{
		if (!checked_)
		{
			action->setChecked(true);
		}
		else
		{
			_checkAllExpiryDateAciton->setChecked(false);
			for (auto act : _expiryDateToggleActionVector)
				act->setChecked(false);
			emit noneExpiryDateSelected();
		}
	}
	else
	{
		auto expiryDate = QDate::fromString(action->iconText(), "yyyy-MM-dd");
		if (checked_)
		{
			emit expiryDateFilterAdd(expiryDate);
			if (_checkAllExpiryDateAciton->isChecked())
			{
				_checkAllExpiryDateAciton->setChecked(false);
			}
			if (_checkNoneExpiryDateAciton->isChecked())
			{
				_checkNoneExpiryDateAciton->setChecked(false);
			}
		}
		else
		{
			emit expiryDateFilterRemove(expiryDate);
			bool allUnchecked = true;
			for (auto act : _expiryDateToggleActionVector)
			{
				if (act->isChecked())
					allUnchecked = false;
			}
			if (allUnchecked)
				_checkNoneExpiryDateAciton->setChecked(true);
		}
	}
}

void TradingControl::onAddClicked()
{
	QItemSelectionModel *selections = _feedCodeTableView->selectionModel();
	QModelIndexList selected = selections->selectedIndexes();

	int fieldCol = 0;
	if (_volButton->isChecked())
	{
		fieldCol = static_cast<int>(InstrumentColumnHeader::VOLATILITY_ADJUSTMENT) - static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID);
	}
	else if (_offsetButton->isChecked())
	{
		fieldCol = static_cast<int>(InstrumentColumnHeader::OFFSET_ADJUSTMENT) - static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID);
	}
	else
	{
		return;
	}

	for (auto indx : selected)
	{
		if (static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID) != indx.column() &&
			(static_cast<int>(InstrumentColumnHeader::Count) + static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID)) != indx.column())
		{
			continue;
		}
			
		QModelIndex oldAdjustIndex = _feedCodeTableView->model()->index(indx.row(), indx.column() + fieldCol);
		double oldAdjust = _feedCodeTableView->model()->data(oldAdjustIndex).toDouble();
		double newAdjust = oldAdjust + _stepLineEdit->text().toDouble();
		_feedCodeTableView->model()->setData(oldAdjustIndex, newAdjust);
	}
}

void TradingControl::onSubClicked()
{
	QItemSelectionModel *selections = _feedCodeTableView->selectionModel();
	QModelIndexList selected = selections->selectedIndexes();

	int fieldCol = 0;
	if (_volButton->isChecked())
	{
		fieldCol = static_cast<int>(InstrumentColumnHeader::VOLATILITY_ADJUSTMENT) - static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID);
	}
	else if (_offsetButton->isChecked())
	{
		fieldCol = static_cast<int>(InstrumentColumnHeader::OFFSET_ADJUSTMENT) - static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID);
	}
	else
	{
		return;
	}

	for (auto indx : selected)
	{
		if (static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID) != indx.column() &&
			(static_cast<int>(InstrumentColumnHeader::Count) + static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID)) != indx.column())
		{
			continue;
		}

		QModelIndex oldAdjustIndex = _feedCodeTableView->model()->index(indx.row(), indx.column() + fieldCol);
		double oldAdjust = _feedCodeTableView->model()->data(oldAdjustIndex).toDouble();
		double newAdjust = oldAdjust - _stepLineEdit->text().toDouble();
		_feedCodeTableView->model()->setData(oldAdjustIndex, newAdjust);
	}
}

void TradingControl::onStepChanged(const QString &newStep)
{
	if (_volButton->isChecked())
	{
		_volStep = newStep.toDouble();
	}
	else if (_offsetButton->isChecked())
	{
		_bosStep = newStep.toDouble();
	}
}