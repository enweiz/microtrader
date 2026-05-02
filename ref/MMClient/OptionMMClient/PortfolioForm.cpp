#include "PortfolioForm.h"
#include "AddPortfolioDialog.h"
#include "PortfolioDataModel.h"

#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QHeaderView>
#include <algorithm>

PortfolioForm::PortfolioForm(QWidget *parent)
	: QDialog(parent)
{
	setupUi(this);
	createActionPushButton(); 
	createTable();
	createGridGroupBox();

	setWindowTitle("PortFolio");
	resize(250, 200);

	auto addPortfolio = []()
	{
		AddPortfolioDialog *addPortfolioDialog = new AddPortfolioDialog();
		addPortfolioDialog->show();
	};
	connect(_actionVector[static_cast<int>(PortfolioActionIndex::ADD_PORTFOLIO)], &QAction::triggered, addPortfolio);
}

void PortfolioForm::createActionPushButton()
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

void PortfolioForm::createTable()
{
	_tableView = new QTableView(this);
	_tableView->setModel(&PortfolioDataModel::getInstance());
	_tableView->setWindowTitle(QObject::tr("Portfolio"));
	_tableView->horizontalHeader()->setSectionsMovable(true);
	_tableView->resizeColumnsToContents();
	_tableView->resizeRowsToContents();
	_tableView->horizontalHeader()->setStretchLastSection(true);
}

void PortfolioForm::createGridGroupBox()
{
	auto mainLayout = new QVBoxLayout();
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_actionButton, 0, Qt::AlignLeft);
	topLayout->addStretch();
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(_tableView);
	this->setLayout(mainLayout);
}
