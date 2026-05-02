#include "ObligationStaterDialog.h"
#include "SelectColumnTreeModel.h"
#include "InstrumentDataModel.h"
#include "TradingTimeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QSettings>
#include <QColorDialog>
#include <QCheckBox>

ObligationStaterTreeView::ObligationStaterTreeView(QWidget *parent) : QTreeView(parent)
{
	QSettings obligationStaterSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto obligationStaterColumnArray = obligationStaterSetting.value("ObligationForm/obligation_stat_table/column").toByteArray();
	header()->restoreState(obligationStaterColumnArray);

	header()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(header(), &QHeaderView::customContextMenuRequested, this, &ObligationStaterTreeView::onCustomTableContextMenuRequest);
}

void ObligationStaterTreeView::onSaveColumn()
{
	auto obligationStaterColumnArray = header()->saveState();
	QSettings obligationStaterSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	obligationStaterSetting.setValue("ObligationForm/obligation_stat_table/column", obligationStaterColumnArray);
}

void ObligationStaterTreeView::selectShowColumns()
{
	auto selectModel = new SelectColumnTreeModel(this, 0);
	selectModel->setWindowTitle("ObligationColumns");
	int i = 0;
	for (auto header : ObligationStaterModel::getInstance().getColumnHeaders())
	{
		selectModel->insertListWidget(i++, header);
	}
	selectModel->show();
}

void ObligationStaterTreeView::onCustomTableContextMenuRequest(QPoint pos_)
{
	QMenu *menu = new QMenu(this);
	auto *setColumnTextColorAction = menu->addAction("Set Column Text Color");
	auto *setColumnBackgroundColorAction = menu->addAction("Set Column Background Color");
	auto logicalIndex = header()->logicalIndexAt(pos_);

	auto onSelectTextColorActionTrigger = [this, logicalIndex]
	{
		ModifiableColumnColorModel* model = &ObligationStaterModel::getInstance();
		QColor currentColor = model->getTextColorByColumn(logicalIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setTextColorByColumn(logicalIndex, colorDialog->currentColor());
		}
	};
	auto onSelectBackgroundColorActionTrigger = [this, logicalIndex]
	{
		ModifiableColumnColorModel* model = &ObligationStaterModel::getInstance();
		QColor currentColor = model->getBackgroundColorByColumn(logicalIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setBackgroundColorByColumn(logicalIndex, colorDialog->currentColor());
		}
	};
	connect(setColumnTextColorAction, &QAction::triggered, onSelectTextColorActionTrigger);
	connect(setColumnBackgroundColorAction, &QAction::triggered, onSelectBackgroundColorActionTrigger);
	menu->popup(header()->viewport()->mapToGlobal(pos_));
}

ObligationStaterDialog::ObligationStaterDialog(QWidget *parent) : FramelessDialog(parent)
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();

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

	auto detailInfoCheckBox = new QCheckBox("Detail Information", this);
	detailInfoCheckBox->setChecked(false);

	auto futureModeCheckBox = new QCheckBox("Futures Mode", this);
	futureModeCheckBox->setChecked(false);

	for (auto exchange : InstrumentDataModel::getInstance().getExchanges())
	{
		_currentExchangeTimes[exchange] = new QLabel(ExchangeIdText[exchange] + " Time:", this);
	}

	_tree = new ObligationStaterTreeView(this);
	auto& obligationStatModel = ObligationStaterModel::getInstance();
	_tree->setModel(&obligationStatModel);
	_tree->expandAll();
	_tree->header()->setSectionResizeMode(QHeaderView::ResizeMode::ResizeToContents);
	_tree->header()->setSectionResizeMode(QHeaderView::ResizeMode::Interactive);
	connect(detailInfoCheckBox, &QCheckBox::clicked, &obligationStatModel, &ObligationStaterModel::setDetailMode);
	connect(futureModeCheckBox, &QCheckBox::clicked, &obligationStatModel, &ObligationStaterModel::setFutureMode);

	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addWidget(detailInfoCheckBox);
	topLayout->addWidget(futureModeCheckBox);
	topLayout->addStretch();
	mainLayout->addLayout(topLayout);

	for (auto label : _currentExchangeTimes.values())
	{
		auto topLayout2 = new QHBoxLayout();
		topLayout2->addWidget(label, 0, Qt::AlignLeft);
		mainLayout->addLayout(topLayout2);
	}
	
	mainLayout->addWidget(_tree);
	setLayout(mainLayout);

	setWindowTitle("Statistics");
	resize(800, 600);

	connect(_actionVector[static_cast<int>(ObligationStaterActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tree,
		&ObligationStaterTreeView::onSaveColumn);
	connect(_actionVector[static_cast<int>(ObligationStaterActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tree,
		&ObligationStaterTreeView::selectShowColumns);

	exchangeTimer = new QTimer(this);
	exchangeTimer->setInterval(1000);
	exchangeTimer->start();

	connect(exchangeTimer, &QTimer::timeout, [this]()
	{
		for (auto exchange : _currentExchangeTimes.keys())
		{
			auto timeString = TradingTimeManager::getInstance().getExchangeTime(exchange).toString("yyyy-MM-dd hh:mm:ss");
			_currentExchangeTimes[exchange]->setText(ExchangeIdText[exchange] + " Time:" + timeString);
		}
	});
}