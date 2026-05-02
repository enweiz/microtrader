#include "AbnormalNoticeWindow.h"
#include "AbnormalNoticeDataModel.h"
#include "AbnormalNoticeProxyModel.h"
#include "AbnormalNoticeDelegate.h"
#include "SelectColumnModel.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QMenu>
#include <QLabel>
#include <QSettings>

AbnormalNoticeTableView::AbnormalNoticeTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	horizontalHeader()->setSectionsMovable(true);
	setSortingEnabled(true);
	QSettings abnormalNoticeSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto abnormalNoticeSettingArray = abnormalNoticeSetting.value("ColumnLayout/AbnormalNotice").toByteArray();
	horizontalHeader()->restoreState(abnormalNoticeSettingArray);
}

void AbnormalNoticeTableView::onSaveColumn()
{
	auto abnormalNoticeSettingArray = horizontalHeader()->saveState();
	QSettings abnormalNoticeSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	abnormalNoticeSetting.setValue("ColumnLayout/AbnormalNotice", abnormalNoticeSettingArray);
}

void AbnormalNoticeTableView::selectShowColumns()
{
	auto selectModel = new SelectColumnModel(this, 0);
	selectModel->setWindowTitle("AbnormalNoticeColumns");
	for (int i = 0; i < AbnormalNoticeDataModel::headerText.size(); i++)
	{
		selectModel->insertListWidget(i, AbnormalNoticeDataModel::headerText[static_cast<AbnormalNoticeColumnHeader>(i)]);
	}
	selectModel->show();
}

AbnormalNoticeWindow::AbnormalNoticeWindow(QWidget *parent) : FramelessDialog(parent)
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

	auto noticeTypeMenu = new QMenu("Notice type", this);
	checkAllNoticeTypeAction = new QAction("All", noticeTypeMenu);
	checkAllNoticeTypeAction->setCheckable(true);
	checkAllNoticeTypeAction->setChecked(true);
	noticeTypeMenu->addAction(checkAllNoticeTypeAction);
	connect(checkAllNoticeTypeAction, &QAction::triggered, this, &AbnormalNoticeWindow::onNoticeTypeTrigger);

	checkNoneNoticeTypeAction = new QAction("None", noticeTypeMenu);
	checkNoneNoticeTypeAction->setCheckable(true);
	noticeTypeMenu->addAction(checkNoneNoticeTypeAction);
	connect(checkNoneNoticeTypeAction, &QAction::triggered, this, &AbnormalNoticeWindow::onNoticeTypeTrigger);

	for (int typeNum = 0; typeNum <= static_cast<int>(AbnormalNoticeType::UNKNOWN); ++typeNum)
	{
		auto type = static_cast<AbnormalNoticeType>(typeNum);
		auto typeStr = ABNORMAL_NOTICE_TYPE_TEXT[type];
		_noticeTypeNametoTypeMap[typeStr] = type;
		auto noticeTypeAction = new QAction(typeStr, noticeTypeMenu);
		noticeTypeAction->setCheckable(true);
		noticeTypeMenu->addAction(noticeTypeAction);
		_noticeTypeToggleActionVector.push_back(noticeTypeAction);
		connect(noticeTypeAction, &QAction::triggered, this, &AbnormalNoticeWindow::onNoticeTypeTrigger);
	}


	actionMenu->addMenu(noticeTypeMenu);
	auto actionsPushButton = new QPushButton("Actions", this);
	actionsPushButton->setMenu(actionMenu);
	actionsPushButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	auto filterHandledNoticeLabel = new QLabel("Filter out handled notice?");
	filterHandledNoticeCheckBox = new QCheckBox();
	filterHandledNoticeCheckBox->setCheckable(true);
	filterHandledNoticeCheckBox->setChecked(true);

	topLayout->addWidget(actionsPushButton, 0, Qt::AlignLeft);
	topLayout->addWidget(filterHandledNoticeLabel, 0, Qt::AlignLeft);
	topLayout->addWidget(filterHandledNoticeCheckBox, 0, Qt::AlignLeft);
	topLayout->addStretch();

	createTable();

	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	setLayout(mainLayout);

	setWindowTitle("Abnormal Notice");
	adjustSize();

	connect(_actionVector[static_cast<int>(AbnormalNoticeActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _tableView,
		&AbnormalNoticeTableView::onSaveColumn);
	connect(_actionVector[static_cast<int>(AbnormalNoticeActionIndex::SELECT_COLUMNS)], &QAction::triggered, _tableView,
		&AbnormalNoticeTableView::selectShowColumns);
}

void AbnormalNoticeWindow::createTable()
{
	_tableView = new AbnormalNoticeTableView(this);
	
	auto proxymodel = new AbnormalNoticeProxyModel();
	proxymodel->setSourceModel(&AbnormalNoticeDataModel::getInstance());
	_tableView->setModel(proxymodel);

	auto delegateModel = new AbnormalNoticeDelegate(this);
	_tableView->setItemDelegateForColumn(static_cast<int>(AbnormalNoticeColumnHeader::HANDLE_BUTTON), delegateModel);

	//_tableView->horizontalHeader()->setSectionsMovable(true);
	_tableView->resizeColumnsToContents();
	_tableView->horizontalHeader()->setSectionResizeMode(static_cast<int>(AbnormalNoticeColumnHeader::HANDLE_BUTTON), QHeaderView::Fixed);
	_tableView->setColumnWidth(static_cast<int>(AbnormalNoticeColumnHeader::HANDLE_BUTTON), 60);
	_tableView->resizeRowsToContents();
	_tableView->verticalHeader()->setDefaultSectionSize(20);
	_tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	_tableView->setSortingEnabled(true);
	_tableView->horizontalHeader()->setStretchLastSection(true);

	connect(this, &AbnormalNoticeWindow::allNoticeTypeSelected, proxymodel, &AbnormalNoticeProxyModel::onAllNoticeTypeSelect);
	connect(this, &AbnormalNoticeWindow::noneNoticeTypeSelected, proxymodel, &AbnormalNoticeProxyModel::onNoneNoticeTypeSelect);
	connect(this, &AbnormalNoticeWindow::noticeTypeFilterAdd, proxymodel, &AbnormalNoticeProxyModel::addNoticeTypeFilter);
	connect(this, &AbnormalNoticeWindow::noticeTypeFilterRemove, proxymodel, &AbnormalNoticeProxyModel::removeNoticeTypeFilter);
	connect(filterHandledNoticeCheckBox, &QCheckBox::stateChanged, proxymodel, &AbnormalNoticeProxyModel::onFilterHandledNoticeCheck);
}

void AbnormalNoticeWindow::onNoticeTypeTrigger(bool checked_)
{
	auto action = static_cast<QAction*>(sender());
	if (action->iconText() == "All")
	{
		if (!checked_)
		{
			checkAllNoticeTypeAction->setChecked(true);
		}
		else
		{
			checkNoneNoticeTypeAction->setChecked(false);
			for (auto act : _noticeTypeToggleActionVector)
			{
				act->setChecked(false);
			}
			emit allNoticeTypeSelected();
		}
	}
	else if (action->iconText() == "None")
	{
		if (!checked_)
		{
			checkNoneNoticeTypeAction->setChecked(true);
		}
		else
		{
			checkAllNoticeTypeAction->setChecked(false);
			for (auto act : _noticeTypeToggleActionVector)
			{
				act->setChecked(false);
			}
			emit noneNoticeTypeSelected();
		}
	}
	else
	{
		auto type = _noticeTypeNametoTypeMap[action->iconText()];
		if (checked_)
		{
			emit noticeTypeFilterAdd(type);
			action->setChecked(true);
			if (checkAllNoticeTypeAction->isChecked())
			{
				checkAllNoticeTypeAction->setChecked(false);
			}
			if (checkNoneNoticeTypeAction->isChecked())
			{
				checkNoneNoticeTypeAction->setChecked(false);
			}
		}
		else
		{
			emit noticeTypeFilterRemove(type);
			bool allUnchecked = true;
			for (auto act : _noticeTypeToggleActionVector)
			{
				if (act->isChecked())
				{
					allUnchecked = false;
					break;
				}
			}
			if (allUnchecked)
			{
				checkNoneNoticeTypeAction->setChecked(true);
			}
		}
	}
}