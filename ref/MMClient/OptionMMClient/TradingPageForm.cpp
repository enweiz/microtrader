#include "TradingPageForm.h"
#include "TradingPageProxyModel.h"
#include "UnderlyingProxyModel.h"
#include "InstrumentDataModel.h"
#include "CallPutParingProxyModel.h"
#include "TradingTimeManager.h"
#include "MultipleSelectionEditDelegate.h"
#include "OptionPricingUtilities.h"

#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QtGlobal>
#include <algorithm>
#include <QPainter>

class QCustemItemDelegate : public MultipleSelectionEditDelegate
{
public:
	QCustemItemDelegate() {}
	virtual void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
	{
		if (index.row() > 0)  //第一列
		{
			QModelIndex preIndex = index.sibling(index.row() - 1, index.column());
			std::shared_ptr<InstrumentData> rowData0 = preIndex.data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
			std::shared_ptr<InstrumentData> rowData1 = index.data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();

			if (rowData0 && rowData1 && rowData0->expiryDate != rowData1->expiryDate)
			{
				MultipleSelectionEditDelegate::paint(painter, option, index);
				painter->save();
				QPen SZpen(QColor(100, 106, 123), 2);
				painter->setPen(SZpen);
				painter->drawLine(option.rect.topLeft(), option.rect.topRight());
				painter->restore();
				return;
			}
		}
		return MultipleSelectionEditDelegate::paint(painter, option, index);
	}
};

TradingPageForm::TradingPageForm(QWidget *parent)
	: QWidget(parent)
{
}

void TradingPageForm::initialize()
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
}

void TradingPageForm::createActionPushButton()
{
	auto actionMenu = new QMenu(this);
	for (auto actionName : _actionNames)
	{
		auto action = new QAction(actionName, actionMenu);
		_actionVector.push_back(action);
		actionMenu->addAction(action);
	}
	_actionButton = new QPushButton("Actions", this);
	_actionButton->setMenu(actionMenu);
	_actionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void TradingPageForm::createExpiryDatePushButton()
{
	auto actionMenu = new QMenu(this);

	_checkAllExpiryDateAciton = new QAction("All", actionMenu);
	_checkAllExpiryDateAciton->setCheckable(true);
	_checkAllExpiryDateAciton->setChecked(true);
	actionMenu->addAction(_checkAllExpiryDateAciton);
	connect(_checkAllExpiryDateAciton, &QAction::triggered,
		this, &TradingPageForm::onExpiryTrigger);


	_checkNoneExpiryDateAciton = new QAction("None", actionMenu);
	_checkNoneExpiryDateAciton->setCheckable(true);
	actionMenu->addAction(_checkNoneExpiryDateAciton);
	connect(_checkNoneExpiryDateAciton, &QAction::triggered,
		this, &TradingPageForm::onExpiryTrigger);

	_expiryDateButton = new QPushButton("Expiry dates", this);
	_expiryDateButton->setMenu(actionMenu);
	_expiryDateButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	_checkNewsButton = new QPushButton("Check News", this);
	connect(_checkNewsButton, SIGNAL(released()), this, SLOT(onCheckNews()));

	
}

void TradingPageForm::createTable()
{
	_optionTableView = new InstrumentTableView("OptionsTable", this);
	_optionTableView->tableStyle = TableColumnStyle::DOUBLE_COLUMNS;
	auto callPutParingProxyModel = new CallPutParingProxyModel(_optionTableView);
	auto filterProxyModel = new TradingPageProxyModel(_optionTableView);
	auto sourceModel = &InstrumentDataModel::getInstance();
	connect(this, &TradingPageForm::underlyingFilterChanged, filterProxyModel, &TradingPageProxyModel::setUnderlyingFilter);
	connect(this, &TradingPageForm::exchangeFilterChanged, filterProxyModel, &TradingPageProxyModel::setExchangeFilter);
	callPutParingProxyModel->setInstrumentSourceModel(sourceModel);
	filterProxyModel->setSourceModel(callPutParingProxyModel);

	connect(this, &TradingPageForm::expiryDatesChanged,
		filterProxyModel, &TradingPageProxyModel::setExpiryDateFilter);
	_optionTableView->setModel(filterProxyModel);
	_optionTableView->setContextMenuPolicy(Qt::CustomContextMenu);

	_underlyingTableView = new InstrumentTableView("UnderlyingTable", this);
	_underlyingTableView->tableStyle = TableColumnStyle::SINGLE_COLUMN;
	auto underlyingProxyModel = new UnderlyingProxyModel(_underlyingTableView);
	connect(this, &TradingPageForm::underlyingFilterChanged, underlyingProxyModel, &UnderlyingProxyModel::setUnderlyingFilter);
	connect(this, &TradingPageForm::exchangeFilterChanged, underlyingProxyModel, &UnderlyingProxyModel::setExchangeFilter);
	_optionTableView->setItemDelegate(new QCustemItemDelegate());
	underlyingProxyModel->setSourceModel(sourceModel);
	_underlyingTableView->setModel(underlyingProxyModel);
	connect(filterProxyModel, &TradingPageProxyModel::baseInstrumentsChanged, underlyingProxyModel, &UnderlyingProxyModel::resetBaseInstrumentList);

	auto resetExchange = [this]()
	{
		_exchangeFilterComboBox->clear();
		for (auto exchange : InstrumentDataModel::getInstance().getExchanges())
			_exchangeFilterComboBox->addItem(ExchangeIdText[exchange]);
	};
	connect(filterProxyModel, &QSortFilterProxyModel::modelReset, resetExchange);
}

void TradingPageForm::createExchangeFilter()
{
	auto exchanges = InstrumentDataModel::getInstance().getExchanges();
	_exchangeFilterComboBox = new QComboBox();
	_exchangeFilterComboBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	//_exchangeFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	for (auto exchange : exchanges)
		_exchangeFilterComboBox->addItem(ExchangeIdText[exchange]);
	_exchangeFilterComboBox->setEditable(false);
	connect(_exchangeFilterComboBox, &QComboBox::currentTextChanged, this, &TradingPageForm::onExchangeFilterCurrentChange);
}

void TradingPageForm::createUnderlyingFilter()
{
	QStringList underlyings;
	_underlyingFilterComboBox = new QComboBox();
	connect(_underlyingFilterComboBox, &QComboBox::currentTextChanged, this, &TradingPageForm::onUnderlyingFilterCurrentChange);
	_underlyingFilterComboBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	//_underlyingFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingFilterComboBox->addItems(underlyings);
	_underlyingFilterComboBox->setEditable(false);
	if (_exchangeFilterComboBox != nullptr)
	{
		ExchangeId exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
		underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	}
}

void TradingPageForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	_obligationStatisticsTextLabel = new QLabel("Obligation Percent.:");
	_obligationStatisticsLabel = new QLabel("0.00%");
	_spreadRatioTextLabel = new QLabel("Spread Ratio:");
	_spreadRatioLabel = new QLabel("0.00%");
	_quotingRatioTextLabel = new QLabel("Quoting Ratio:");
	_quotingRatioLabel = new QLabel("0.00%");
	topLayout->addWidget(_exchangeFilterComboBox, 0, Qt::AlignLeft);
	//_underlyingFilterComboBox->setMinimumWidth(50);
	topLayout->addWidget(_underlyingFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_expiryDateButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_levelComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_obligationStatisticsTextLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_obligationStatisticsLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_spreadRatioTextLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_spreadRatioLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_quotingRatioTextLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_quotingRatioLabel, 0, Qt::AlignLeft);
	
	_currentExchangeTimeLabel = new QLabel(_exchangeFilterComboBox->currentText() + " Time:", this);
	topLayout->addWidget(_currentExchangeTimeLabel, 0, Qt::AlignLeft);
	_currentTimeExchange = new QLabel(this);
	topLayout->addWidget(_currentTimeExchange, 0, Qt::AlignLeft);
	topLayout->addStretch();
	topLayout->addWidget(_checkNewsButton, 0, Qt::AlignRight); 
	

	mainLayout->addLayout(topLayout);
	_splitter->addWidget(_optionTableView);
	_splitter->addWidget(_underlyingTableView);
	_splitter->setStretchFactor(0, 1);
	mainLayout->addWidget(_splitter);
	this->setLayout(mainLayout);

	QSettings tradingPageSetting(QSettings::IniFormat, QSettings::UserScope, "TradingPage/splitter");
	auto splitterStateArray = tradingPageSetting.value("position").toByteArray();
	_splitter->restoreState(splitterStateArray);

	_obligationUpdateTimer = new QTimer();
	_obligationUpdateTimer->setInterval(1000);

	connect(_obligationUpdateTimer, &QTimer::timeout, [this]()
	{
		int numOfObligatedContracts = 0;
		int numOfSpreadCalcContracts = 0;
		int numOfSatisfiedContracts = 0;
		int numOfQuotingContracts = 0;
		double spreadRatioSum = 0.0;
		auto& instruments = InstrumentDataModel::getInstance().data();
		int level = _levelComboBox->currentIndex();
		QString underlying = _underlyingFilterComboBox->currentText();
		for (auto pInstrument : instruments)
		{
			if (pInstrument->instrumentType != InstrumentType::Futures && pInstrument->instrumentType != InstrumentType::Options)
			{
				continue;
			}
			if (pInstrument->underlyingId == underlying)
			{
				if (pInstrument->isContinuousBidding)
				{
					++numOfObligatedContracts;
					if (!pInstrument->isResponding)
					{
						++numOfQuotingContracts;
						if (OptionPricingUtilities::obligationChecker(pInstrument, level))
						{
							++numOfSatisfiedContracts;
							if (pInstrument->ownBidVolume[level] != 0 && pInstrument->ownAskVolume[level] != 0)
							{
								++numOfSpreadCalcContracts;
								spreadRatioSum += OptionPricingUtilities::spreadRatio(pInstrument, true, level);
							}
						}
					}
				}
			}
		}
		if (numOfObligatedContracts == 0)
		{
			_quotingRatioLabel->setText("NaN");
		}
		else if (numOfQuotingContracts == 0)
		{
			_obligationStatisticsLabel->setText("NaN");
			_spreadRatioLabel->setText("NaN");
		}
		else
		{
			double quotingPercentage = static_cast<double>(numOfQuotingContracts) / numOfObligatedContracts;
			double obligationPercentage = static_cast<double>(numOfSatisfiedContracts) / numOfQuotingContracts;
			double spreadRatioPercentage = spreadRatioSum / numOfSpreadCalcContracts;
			_quotingRatioLabel->setText(QString("%1%").arg(QString::number(quotingPercentage * 100, 'f', 2)));
			_obligationStatisticsLabel->setText(QString("%1%").arg(QString::number(obligationPercentage * 100, 'f', 2)));
			_spreadRatioLabel->setText(QString("%1%").arg(QString::number(spreadRatioPercentage * 100, 'f', 2)));
		}
	});
	connect(_obligationUpdateTimer, &QTimer::timeout, [this]()
	{
		ExchangeId exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText(), ExchangeId::UNKNOWN_EXCHANGE);
		auto timeString = TradingTimeManager::getInstance().getExchangeTime(exchangeId).toString("yyyy-MM-dd hh:mm:ss");
		_currentTimeExchange->setText(timeString);
	});
	_obligationUpdateTimer->start();
}

void TradingPageForm::onExchangeFilterCurrentChange(const QString &currentText_)
{
	emit exchangeFilterChanged(currentText_);
	ExchangeId exchangeId = ExchangeIdText.key(currentText_, ExchangeId::UNKNOWN_EXCHANGE);
	_currentExchangeTimeLabel->setText(currentText_ + " Time:");
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	if (_underlyingFilterComboBox != nullptr)
	{
		_underlyingFilterComboBox->clear();
		_underlyingFilterComboBox->addItems(underlyings);
	}
}

void TradingPageForm::onUnderlyingFilterCurrentChange(const QString &currentText_)
{
	emit underlyingFilterChanged(currentText_);
	auto expiryDateMenu = _expiryDateButton->menu();

	for (auto action : _expiryDateToggleActionVector)
	{
		expiryDateMenu->removeAction(action);
	}
	_expiryDateToggleActionVector.clear();

	ExchangeId exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, currentText_);
	std::sort(expiryDates.begin(), expiryDates.end());

	QSet<QDate> expiryDatesSet;
	for (auto date : expiryDates)
	{
		auto action = new QAction(date.toString("yyyy-MM-dd"), expiryDateMenu);
		action->setCheckable(true);
		_expiryDateToggleActionVector.push_back(action);
		expiryDateMenu->addAction(action);
		connect(action, &QAction::triggered, this, &TradingPageForm::onExpiryTrigger);
		expiryDatesSet.insert(date);
	}
	emit expiryDatesChanged(expiryDatesSet);
}

void TradingPageForm::onExpiryTrigger(bool checked_)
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
			QSet<QDate> expiryDates;
			for (auto act : _expiryDateToggleActionVector)
			{
				act->setChecked(false);
				expiryDates.insert(QDate::fromString(act->iconText(), "yyyy-MM-dd"));
			}
			emit expiryDatesChanged(expiryDates);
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
		}
		QSet<QDate> expiryDates;
		emit expiryDatesChanged(expiryDates);
	}
	else
	{
		bool isAllChecked = true;
		bool isNoneChecked = true;
		QSet<QDate> expiryDates;
		for (auto act : _expiryDateToggleActionVector)
		{
			if (act->isChecked())
			{
				isNoneChecked = false;
				expiryDates.insert(QDate::fromString(act->iconText(), "yyyy-MM-dd"));
			}
			else
			{
				isAllChecked = false;
			}
		}
		emit expiryDatesChanged(expiryDates);
		if (isNoneChecked)
		{
			_checkNoneExpiryDateAciton->setChecked(true);
		}
		else
		{
			_checkNoneExpiryDateAciton->setChecked(false);
		}
		if (isAllChecked)
		{
			for (auto act : _expiryDateToggleActionVector)
			{
				act->setChecked(false);
			}
			_checkAllExpiryDateAciton->setChecked(true);
		}
		else
		{
			_checkAllExpiryDateAciton->setChecked(false);
		}
	}
}

void TradingPageForm::createSplitter()
{
	_splitter = new QSplitter(this);
	_splitter->setOrientation(Qt::Vertical);
}

void TradingPageForm::closeEvent(QCloseEvent *event)
{
	auto splitterState = _splitter->saveState();
	QSettings tradingPageSetting(QSettings::IniFormat, QSettings::UserScope, "TradingPage/splitter");
	tradingPageSetting.setValue("position", splitterState);
}

void TradingPageForm::createLevelComboBox()
{
	_levelComboBox = new QComboBox(this);
	for (int i = 0; i < MAX_LEVEL; ++i)
	{
		_levelComboBox->addItem(QString::number(i));
	}
	connect(_levelComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &InstrumentDataModel::getInstance(), &InstrumentDataModel::setLevel);
}
void TradingPageForm::onCheckNews() {
	auto tablemodel = _optionTableView->model();
	int row_count = tablemodel->rowCount();
	QMap<QString
		, QMap<qint32
		, QPair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>
		> >  oldInstruments, newInstruments;

	QList<QPair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>> replace_pairs;
	for (int i = 0; i < row_count;++i) {
		std::shared_ptr<InstrumentData> instrumentC = tablemodel->index(i, 0).data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
		std::shared_ptr<InstrumentData> instrumentP = tablemodel->index(i, static_cast<int>(InstrumentColumnHeader::Count)).data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
		if (instrumentC && instrumentP)
		{
			QString name = instrumentC->instrumentName;
			int index = name.lastIndexOf("-");
			int val = 0;
			if (index != -1)
			{
				val = name.right(name.length() - index-1).toInt();
				name = name.left(index);
			}
			if (instrumentC->maxRetries[instrumentC->currentLevel] == 0)
			{
				newInstruments[name][val]
					= qMakePair(instrumentC, instrumentP);
			}
			else {
				oldInstruments[name][val]
					= qMakePair(instrumentC, instrumentP);
			}
		}
	}

	if (!newInstruments.empty())
	{
		for (auto& name : newInstruments.keys())
		{
			if (oldInstruments.contains(name))
			{
				auto& oldValMap = oldInstruments[name];
				auto& newValMap = newInstruments[name];
				auto  valist = oldValMap.keys();
				if (valist.empty())
				{
					continue;
				}
				for (auto& val: newValMap.keys())
				{
					int linear = 0;
					for (int i=0;i< valist.size();++i)
					{
						if (i==0)
						{
							linear = valist[i];
						}
						else {
							if (qAbs(val - valist[i])<qAbs(val- linear))
							{
								linear = valist[i];
							} 
						} 
					} 

					auto old_pair = oldValMap[linear];
					auto new_pair = newValMap[val];

					replace_pairs.append(qMakePair(new_pair.first, old_pair.first));
					replace_pairs.append(qMakePair(new_pair.second, old_pair.second));
				}  
			} 
		} 
	}

	for (auto& _pair: replace_pairs)
	{
		auto left = _pair.first;
		auto right = _pair.second;
		 
		InstrumentDataModel::getInstance().updateNewInstrumentLinear(left, right); 
	} 
}