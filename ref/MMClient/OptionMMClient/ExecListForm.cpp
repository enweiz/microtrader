#include "ExecListForm.h"
#include "ExecDataModel.h"
#include "OrderListProxyModel.h"
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "SelectColumnModel.h"
#include "ExecDataModel.h"
#include <QSizePolicy>
#include <QHeaderView>
#include <QSettings>
#include <algorithm>

ExecListTableView::ExecListTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	horizontalHeader()->setSectionsMovable(true);
	setSortingEnabled(true);
	QSettings execListSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto execListSettingArray = execListSetting.value("ColumnLayout/ExecList").toByteArray();
	horizontalHeader()->restoreState(execListSettingArray);
}

void ExecListTableView::onSaveColumn()
{
	auto execListSettingArray = horizontalHeader()->saveState();
	QSettings execListSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	execListSetting.setValue("ColumnLayout/ExecList", execListSettingArray);
}

void ExecListTableView::selectShowColumns()
{
	auto selectModel = new SelectColumnModel(this, 0);
	selectModel->setWindowTitle("ExecListColumns");
	for (int i = 0; i < ExecDataModel::headerText.size(); i++)
	{
		selectModel->insertListWidget(i, ExecDataModel::headerText[static_cast<ExecColumnHeader>(i)]);
	}
	selectModel->show();
}

void ExecListTableView::keyPressEvent(QKeyEvent *event_)
{
	QSet<int> deletedRows;
	switch (event_->key())
	{
	case Qt::Key_Delete:
		for (auto index : selectionModel()->selectedIndexes())
		{
			if (deletedRows.contains(index.row())) continue;
			auto exec = index.data(Qt::UserRole).value<std::shared_ptr<ExecData>>();
			switch (exec->status)
			{
			case OrderStatus::EXCHANGE_ORDER:
				ExecDataModel::getInstance().deleteExec(*exec);
				deletedRows.insert(index.row());
				break;
			default:
				break;
			}
		}
		break;
	default:
		QTableView::keyPressEvent(event_);
		break;
	}
}

ExecListForm::ExecListForm(QWidget *parent) : FramelessDialog(parent)
{
	createActionPushButton();
	createTable();
	createGridGroupBox();

	setWindowTitle("ExecList");
	resize(900, 200);

	connect(_actionVector[static_cast<int>(ExecListActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tableView,
		&ExecListTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(ExecListActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tableView,
		&ExecListTableView::selectShowColumns);
}

void ExecListForm::createActionPushButton()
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

void ExecListForm::createTable()
{
	_tableView = new ExecListTableView(this);
	_tableView->setContextMenuPolicy(Qt::CustomContextMenu);
	_tableView->setModel(&ExecDataModel::getInstance());
	_tableView->horizontalHeader()->setSectionsMovable(true);
	_tableView->verticalHeader()->setDefaultSectionSize(20);
	_tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	_tableView->horizontalHeader()->setStretchLastSection(true);
	_tableView->sortByColumn(int(ExecColumnHeader::INTERNAL_EXEC_ID), Qt::SortOrder::DescendingOrder);
}

void ExecListForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addStretch();
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	setLayout(mainLayout);
}