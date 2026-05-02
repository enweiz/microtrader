#include "QuoteRequestWindow.h"
#include "QuoteRequestDataModel.h"
#include "QuoteRequestProxyModel.h"
#include "ResizableTableView.h"

#include <QVBoxLayout>
#include <QHeaderView>

QuoteRequestWindow::QuoteRequestWindow(QWidget *parent)
	: FramelessDialog(parent)
{
	ui.setupUi(this);
	//setWindowFlags(Qt::Dialog | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
	auto tableView = new ResizableTableView(this);
	ui.verticalLayout->addWidget(tableView);
	auto model = &QuoteRequestDataModel::getInstance();
	ui.quoteRequestCountLabel->setText(QString::number(model->rowCount()));
	tableView->horizontalHeader()->setSectionsMovable(true);
	tableView->verticalHeader()->setDefaultSectionSize(20);
	tableView->horizontalHeader()->setStretchLastSection(true);
	auto proxyModel = new QuoteRequestProxyModel(this);
	proxyModel->setSourceModel(model);
	tableView->setModel(proxyModel);
	tableView->setSortingEnabled(true);
	tableView->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	tableView->sortByColumn(int(QuoteRequestColumnHeader::REQUESTED_TIME), Qt::SortOrder::DescendingOrder);
	tableView->resizeColumnsToContents();

	connect(model, &QuoteRequestDataModel::rowsInserted, 
		[this](const QModelIndex &parent, int first, int last)
	{
		ui.quoteRequestCountLabel->setText(QString::number(last + 1));
	});
	connect(ui.filterOutResponsedRequestCheckBox, &QCheckBox::stateChanged, proxyModel, &QuoteRequestProxyModel::onFilterResponsedRequestCheck);
}