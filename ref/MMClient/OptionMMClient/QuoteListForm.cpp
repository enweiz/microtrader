#include "QuoteListForm.h" 
#include "QuoteListTableView.h"
#include "QuoteListModel.h"
#include "QuoteListProxyModel.h" 
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QHeaderView>
#include <algorithm>

QuoteListForm::QuoteListForm(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	createActionPushButton();
	createFilterTerminatedOrderCheckBox();
	createTable();
	createGridGroupBox();

	setWindowTitle("QuoteList");
	resize(1430, 200);

	connect(_actionVector[static_cast<int>(QuoteListActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tableView,
		&QuoteListTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(QuoteListActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tableView,
		&QuoteListTableView::selectShowColumns);
}

void QuoteListForm::createActionPushButton()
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

void QuoteListForm::createTable()
{
	_tableView = new QuoteListTableView(0);
	_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
	auto orderSourceModel = &QuoteListModel::getInstance();
	auto proxyModel = new QuoteListProxyModel(0);
	//auto orderListDelegate = new QuoteListDelegate;
	proxyModel->setSourceModel(orderSourceModel);
	_tableView->setModel(proxyModel);
	//_tableView->setItemDelegate(orderListDelegate);
	_tableView->setWindowTitle(QObject::tr("QuoteList"));
	_tableView->horizontalHeader()->setSectionsMovable(true);
	//_tableView->resizeColumnsToContents();
	_tableView->verticalHeader()->setDefaultSectionSize(20);
	_tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	_tableView->horizontalHeader()->setStretchLastSection(true);
	_tableView->sortByColumn(int(QuoteColumnHeader::INTERNAL_QUOTE_ID), Qt::SortOrder::DescendingOrder);

	connect(_filterTerminatedOrderCheckBox, &QCheckBox::stateChanged, proxyModel, &QuoteListProxyModel::onFilterTerminatedOrderCheck);	
}

void QuoteListForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_filterTerminatedOrderLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(_filterTerminatedOrderCheckBox, 0, Qt::AlignLeft);
	topLayout->addStretch(); 
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	this->setLayout(mainLayout);
}


void QuoteListForm::createFilterTerminatedOrderCheckBox()
{
	_filterTerminatedOrderLabel = new QLabel("Filter out terminated order?");
	_filterTerminatedOrderCheckBox = new QCheckBox();
	_filterTerminatedOrderCheckBox->setChecked(true);
}
