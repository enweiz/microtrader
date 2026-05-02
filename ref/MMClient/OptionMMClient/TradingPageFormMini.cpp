#include "TradingPageFormMini.h"
#include "InstrumentDataModel.h"
#include "UnderlyingProxyModel.h"
#include "CallPutParingProxyModel.h"

#include <QAction>
#include <QScrollBar>

TradingPageFormMini::TradingPageFormMini(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_, QWidget *parent)
	:TradingPageForm(parent), _exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_), _level(level_)
{
}

void TradingPageFormMini::initialize()
{
	setupUi(this);
	createExchangeFilter();
	createUnderlyingFilter();
	createActionPushButton();
	createExpiryDatePushButton();
	createLevelComboBox();
	createTable();
	createSplitter();
	createGridGroupBox();

	connect(_actionVector[static_cast<int>(ActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _optionTableView,
		&InstrumentTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(ActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _underlyingTableView,
		&InstrumentTableView::onSaveColumn);
	auto currentExchangeText = _exchangeFilterComboBox->itemText(0);
	emit _exchangeFilterComboBox->currentTextChanged(currentExchangeText);
	auto currentUnderlyingText = _underlyingFilterComboBox->itemText(0);
	emit _underlyingFilterComboBox->currentTextChanged(currentUnderlyingText);

	_exchangeFilterComboBox->hide();
	_underlyingFilterComboBox->hide();
	_expiryDateButton->hide();
	_levelComboBox->hide();
	_obligationStatisticsLabel->hide();
	_spreadRatioLabel->hide();
	_quotingRatioLabel->hide();
	_obligationStatisticsTextLabel->hide();
	_currentExchangeTimeLabel->hide();
	_spreadRatioTextLabel->hide();
	_currentTimeExchange->hide();
	_quotingRatioTextLabel->hide();

	auto& instrumentModel = InstrumentDataModel::getInstance();
	if (instrumentModel.getLevel() != _level)
	{
		instrumentModel.setLevel(_level);
	}
	auto pProxy = static_cast<TradingPageProxyModel*>(_optionTableView->model());
	pProxy->setExchangeFilter(ExchangeIdText[_exchangeId]);
	pProxy->setUnderlyingFilter(_underlyingId);
	pProxy->setExpiryDateFilter(QSet<QDate>({ _expiryDate }));
	QSet<QString> bases;
	auto& instrumentPairs = instrumentModel.getInstrumentForExpiry(_exchangeId, _underlyingId, _expiryDate);
	for (auto& pPair : instrumentPairs)
	{
		if (pPair.first->baseInstrumentId != "")
		{
			bases.insert(pPair.first->baseInstrumentId);
		}
		if (pPair.second->baseInstrumentId != "")
		{
			bases.insert(pPair.second->baseInstrumentId);
		}
	}
	static_cast<UnderlyingProxyModel*>(_underlyingTableView->model())->resetBaseInstrumentList(bases);

	_splitter->setSizes({ (int)(instrumentPairs.size() * 21.5) + 30, 30 });
	resize(1600, int(instrumentPairs.size() * 21.5) + 140);
	setWindowTitle("TradingPageMini-" + ExchangeIdText[_exchangeId] + "-" + _underlyingId + "-" + _expiryDate.toString("yyyy-MM-dd") + "-level" + QString::number(_level));

	_isInitialized = true;
}

void TradingPageFormMini::setCenter()
{
	auto scroll = _optionTableView->horizontalScrollBar();
	if (scroll)
	{
		scroll->setValue((scroll->maximum() + scroll->minimum()) / 2);
	}
	_isSetCenter = true;
}

void TradingPageFormMini::createTable()
{
	_optionTableView = new InstrumentTableView("OptionsTableMini", this);
	_optionTableView->tableStyle = TableColumnStyle::DOUBLE_COLUMNS;
	auto callPutParingProxyModel = new CallPutParingProxyModel(_optionTableView);
	auto filterProxyModel = new TradingPageProxyModel(_optionTableView);
	auto sourceModel = &InstrumentDataModel::getInstance();
	callPutParingProxyModel->setInstrumentSourceModel(sourceModel);
	filterProxyModel->setSourceModel(callPutParingProxyModel);

	_optionTableView->setModel(filterProxyModel);
	_optionTableView->setContextMenuPolicy(Qt::CustomContextMenu);

	_underlyingTableView = new InstrumentTableView("UnderlyingTableMini", this);
	_underlyingTableView->tableStyle = TableColumnStyle::SINGLE_COLUMN;
	auto underlyingProxyModel = new UnderlyingProxyModel(_underlyingTableView);
	underlyingProxyModel->setSourceModel(sourceModel);
	_underlyingTableView->setModel(underlyingProxyModel);
}

void TradingPageFormMini::pageShow()
{
	if (!_isInitialized)
	{
		initialize();
	}
	if (isMinimized())
	{
		showNormal();
	}
	show();
	activateWindow();
	raise();
	if (!_isSetCenter)
	{
		setCenter();
	}
}
