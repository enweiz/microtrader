#include "OrderListForm.h"
#include "OrderListTableView.h"
#include "OrderDataModel.h"
#include "OrderListProxyModel.h"
#include "OrderListDelegate.h"
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QHeaderView>
#include <algorithm>

OrderListForm::OrderListForm(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	createActionPushButton(); 
	createFilterTerminatedOrderCheckBox();
	createDelteCountLabel();
	createTable();
	createGridGroupBox();

	setWindowTitle("OrderList");
	resize(1430, 200);

	connect(_actionVector[static_cast<int>(OrderListActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tableView,
		&OrderListTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(OrderListActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tableView,
		&OrderListTableView::selectShowColumns);
}

void OrderListForm::createActionPushButton()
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

void OrderListForm::createTable()
{
	_tableView = new OrderListTableView(0);
	_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
	auto orderSourceModel = &OrderDataModel::getInstance();
	auto proxyModel = new OrderListProxyModel(0);
	//auto orderListDelegate = new OrderListDelegate;
	proxyModel->setSourceModel(orderSourceModel);
	_tableView->setModel(proxyModel);
	//_tableView->setItemDelegate(orderListDelegate);
	_tableView->setWindowTitle(QObject::tr("OrderList"));
	_tableView->horizontalHeader()->setSectionsMovable(true);
	//_tableView->resizeColumnsToContents();
	_tableView->verticalHeader()->setDefaultSectionSize(20);
	_tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	_tableView->horizontalHeader()->setStretchLastSection(true);
	_tableView->sortByColumn(int(OrderColumnHeader::INTERNAL_ORDER_ID), Qt::SortOrder::DescendingOrder);

	connect(_filterTerminatedOrderCheckBox, &QCheckBox::stateChanged, proxyModel, &OrderListProxyModel::onFilterTerminatedOrderCheck);
	connect(orderSourceModel, &OrderDataModel::deleteCountUpdated, this, &OrderListForm::onDeleteCountUpdate, Qt::QueuedConnection);
}

void OrderListForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_filterTerminatedOrderLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_filterTerminatedOrderCheckBox, 0, Qt::AlignLeft);
	topLayout->addStretch();
	topLayout->addWidget(_deleteCountNameLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_deleteCountLabel, 0, Qt::AlignLeft);
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	this->setLayout(mainLayout);
}


void OrderListForm::createFilterTerminatedOrderCheckBox()
{
	_filterTerminatedOrderLabel = new QLabel("Filter out terminated order?");
	_filterTerminatedOrderCheckBox = new QCheckBox();
	_filterTerminatedOrderCheckBox->setChecked(true);
}

void OrderListForm::createDelteCountLabel()
{
	_deleteCountNameLabel = new QLabel(this);
	_deleteCountNameLabel->setText("510050 Delete Count:");
	_deleteCountLabel = new QLabel(QString::number(OrderDataModel::getInstance().getDeleteCount("510050")), this);
}

void OrderListForm::onDeleteCountUpdate(int deleteCount_)
{
	_deleteCountLabel->setText(QString::number(deleteCount_));
}