#include "StrategyForm.h"
#include "AddStrategyDialog.h"
#include "StrategyDataModel.h"
#include "StrategyTableDelegate.h"
#include "StrategyFormProxyModel.h"
#include "InstrumentDataModel.h"
#include "SelectColumnModel.h"

#include <QMenu>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDialog>
#include <QFormLayout>
#include <QComboBox>
#include <QDir>
#include <QHeaderView>
#include <QSettings>

StrategyForm::StrategyForm(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	createMenuButton();
	createButtons();
	createStrategyTable();
	createLayout();
	resize(1200, 300);
}

void StrategyForm::createMenuButton()
{
	_menuButton = new QPushButton("Action");
	auto menu = new QMenu();
	_menuButton->setMenu(menu);
	for (auto name : _actionNames)
	{
		_actionWidgets[name] = new QAction(name);
		menu->addAction(_actionWidgets[name]);
	}
	connect(_actionWidgets["Save Column Layout"], &QAction::triggered, this, &StrategyForm::onSaveColumn);
	connect(_actionWidgets["Select Columns"], &QAction::triggered, this, &StrategyForm::onSelectShowColumns);
	connect(_actionWidgets["Add Strategy"], &QAction::triggered, this, &StrategyForm::onAddStrategyActionTigger);
}

void StrategyForm::createButtons()
{
	_startButton = new QPushButton("Start");
	_stopButton = new QPushButton("Stop");
	auto onStartButtonClicked = [=]()
	{
		auto selectedIndexes = _strategyTable->selectionModel()->selectedIndexes();
		emit strategiesStarted(selectedIndexes);
	};
	auto onStopButtonClicked = [=]()
	{
		auto selectedIndexes = _strategyTable->selectionModel()->selectedIndexes();
		emit strategiesStopped(selectedIndexes);
	};
	connect(_startButton, &QPushButton::clicked, onStartButtonClicked);
	connect(_stopButton, &QPushButton::clicked, onStopButtonClicked);
}

void StrategyForm::createStrategyTable()
{
	_filterUnaliveStrategyCheckBox = new QCheckBox("Filter out unalive strategy?", this);
	_filterUnaliveStrategyCheckBox->setChecked(true);

	_strategyTable = new QTableView();
	auto model = &StrategyDataModel::getInstance();
	auto proxyModel = new StrategyFormProxyModel(0);
	proxyModel->setSourceModel(model);
	auto editDelegate = new StrategyTableDelegate(this);
	_strategyTable->setModel(proxyModel);
	_strategyTable->setItemDelegate(editDelegate);
	QList<int> columnsNeedResize{ 0,1,2,3,4,7,8,9,10,11 };
	for (auto columnIndex : columnsNeedResize)
	{
		_strategyTable->resizeColumnToContents(columnIndex);
	}
	_strategyTable->verticalHeader()->setDefaultSectionSize(25);
	_strategyTable->horizontalHeader()->setStretchLastSection(true);
	_strategyTable->horizontalHeader()->setSectionsMovable(true);
	_strategyTable->setSortingEnabled(true);

	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto riskEditSettingArray = riskEditSetting.value("ColumnLayout/StrategyForm").toByteArray();
	_strategyTable->horizontalHeader()->restoreState(riskEditSettingArray);

	connect(this, &StrategyForm::strategiesStarted, model, &StrategyDataModel::startStrategies);
	connect(this, &StrategyForm::strategiesStopped, model, &StrategyDataModel::stopStrategies);
	connect(_filterUnaliveStrategyCheckBox, &QCheckBox::stateChanged, proxyModel, &StrategyFormProxyModel::onFilterUnaliveStrategyCheck);
	
	_autoApplyFutureButton = new QPushButton("Auto Apply(期货)");
	auto onAutoApplyFutureButtonClicked = [&]()
	{
		auto instruments = InstrumentDataModel::getInstance().data();
		auto strategies = StrategyDataModel::getInstance().data();
		for (auto strategy : strategies)
		{
			if (strategy->isAlive)
			{
				QVector<QString> instrumentIds;
				auto commentInstruments = strategy->comments.split("/");
				for (auto instrumentId : commentInstruments)
				{
					if (InstrumentDataModel::getInstance().getInstrumentById(instrumentId))
					{
						instrumentIds << instrumentId;
					}
				}
				StrategyDataModel::getInstance().applyToInstruments(instrumentIds, strategy->strategyId);
			}
		}
	};
	connect(_autoApplyFutureButton, &QPushButton::clicked, onAutoApplyFutureButtonClicked);

	_autoApplyButton = new QPushButton("Auto Apply(期权)");
	auto onAutoApplyButtonClicked = [&]()
	{
		auto instruments = InstrumentDataModel::getInstance().data();
		auto strategies = StrategyDataModel::getInstance().data();
		for (auto strategy : strategies)
		{
			if (strategy->isAlive)
			{
				auto commentInstruments = strategy->comments.split("/");
				for (auto instrumentId : commentInstruments)
				{
					if (InstrumentDataModel::getInstance().getInstrumentById(instrumentId))
					{
						QVector<QString> instrumentIds;
						for (auto pInstrument : instruments)
						{
							if (pInstrument->baseInstrumentId == instrumentId)
							{
								instrumentIds << pInstrument->instrumentId;
							}
						}
						StrategyDataModel::getInstance().applyToInstruments(instrumentIds, strategy->strategyId);
					}
				}
			}
		}
	};
	connect(_autoApplyButton, &QPushButton::clicked, onAutoApplyButtonClicked);
}

void StrategyForm::createLayout()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_menuButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_startButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_stopButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_filterUnaliveStrategyCheckBox, 0, Qt::AlignLeft);
	topLayout->addStretch();
	topLayout->addWidget(_autoApplyFutureButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_autoApplyButton, 0, Qt::AlignLeft);
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_strategyTable);
	this->setLayout(mainLayout);
}

void StrategyForm::onAddStrategyActionTigger()
{
	auto addStrategyDialog = new AddStrategyDialog(this);
	if (addStrategyDialog->exec() == QDialog::Accepted)
		StrategyDataModel::getInstance().initializeData();
}

void StrategyForm::onSaveColumn()
{
	auto riskEditSettingArray = _strategyTable->horizontalHeader()->saveState();
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskEditSetting.setValue("ColumnLayout/StrategyForm", riskEditSettingArray);
}

void StrategyForm::onSelectShowColumns()
{
	auto selectModel = new SelectColumnModel(_strategyTable, 0);
	selectModel->setWindowTitle("StrategyColumns");
	auto& headers = StrategyDataModel::getInstance().getColumnHeaders();
	for (int i = 0; i < headers.size(); i++)
	{
		selectModel->insertListWidget(i, headers[i]);
	}
	selectModel->show();
}
