#include "RiskSourceForm.h"
#include "RiskSourceTreeView.h"
#include "RiskSourceModel.h"
#include "RiskSourceDelegate.h"
#include "RiskFormProxyModel.h"

#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QHeaderView>
#include <algorithm>

RiskSourceForm::RiskSourceForm(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	createActionPushButton();
	createResetPushButton();
	createTable();
	createGridGroupBox();

	setWindowTitle("Risk");

	connect(_actionVector[static_cast<int>(RiskSourceActionIndex::SAVE_COLUMN_LAYOUT)], &QAction::triggered, _treeView,
		&RiskSourceTreeView::onSaveColumn);
	connect(_actionVector[static_cast<int>(RiskSourceActionIndex::SELECT_COLUMNS)], &QAction::triggered, _treeView,
		&RiskSourceTreeView::selectShowColumns);
	connect(_resetButton, &QPushButton::clicked, _treeView, &RiskSourceTreeView::onResetPnL);
}

void RiskSourceForm::createActionPushButton()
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

void RiskSourceForm::createResetPushButton()
{
	_resetButton = new QPushButton("Reset PnL", this);
	_resetButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void RiskSourceForm::createTable()
{
	_treeView = new RiskSourceTreeView(0);
	auto riskEditModel = &RiskSourceModel::getInstance();
	auto proxyModel = new RiskFormProxyModel(0);
	proxyModel->setSourceModel(riskEditModel);
	auto riskSourceDelegate = new RiskSourceDelegate(this);
	_treeView->setItemDelegate(riskSourceDelegate);
	_treeView->setModel(proxyModel);
	//_treeView->setModel(riskEditModel);
	_treeView->setWindowTitle(QObject::tr("Risk"));
	_treeView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Interactive);

	_zeroFilterCheckBox = new QCheckBox("Filter out zero item?");
	_zeroFilterCheckBox->setChecked(true);
	connect(_zeroFilterCheckBox, &QCheckBox::stateChanged, proxyModel, &RiskFormProxyModel::onFilterZeroItemCheck);
	connect(riskEditModel, &RiskSourceModel::newDataGot, proxyModel, &RiskFormProxyModel::onRiskDataRefreshed);
}

void RiskSourceForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_resetButton, 0, Qt::AlignLeft);
	topLayout->addWidget(_zeroFilterCheckBox, 0, Qt::AlignLeft);
	topLayout->addStretch();
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_treeView);
	this->setLayout(mainLayout);
}