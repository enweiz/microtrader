#include "TradeListForm.h"
#include "TradeListTableView.h"
#include "TradeDataModel.h"
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QHeaderView>
#include <QSortFilterProxyModel>
#include <algorithm>

TradeListForm::TradeListForm(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	createActionPushButton(); 
	createTable();
	createGridGroupBox();

	setWindowTitle("TradeList");
	resize(600, 300);
	adjustSize();

	connect(_actionVector[static_cast<int>(TradeListActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tableView,
		&TradeListTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(TradeListActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tableView,
		&TradeListTableView::selectShowColumns);
}

void TradeListForm::createActionPushButton()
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

void TradeListForm::createTable()
{
	_tableView = new TradeListTableView(0);
	_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
	auto sourceModel = &TradeDataModel::getInstance();
	QSortFilterProxyModel* proxyModel = new QSortFilterProxyModel(0);
	proxyModel->setDynamicSortFilter(true);
	proxyModel->setSourceModel(sourceModel);
	_tableView->setModel(proxyModel);
	_tableView->setWindowTitle(QObject::tr("TradeList"));
	_tableView->horizontalHeader()->setSectionsMovable(true);
	//_tableView->resizeColumnsToContents();
	_tableView->verticalHeader()->setDefaultSectionSize(20);
	_tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	_tableView->horizontalHeader()->setStretchLastSection(true);
	_tableView->sortByColumn(int(TradeColumnHeader::TRADE_TIME), Qt::SortOrder::DescendingOrder);
}

void TradeListForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addStretch();
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	this->setLayout(mainLayout);
}
