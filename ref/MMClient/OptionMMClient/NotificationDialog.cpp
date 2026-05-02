#include "NotificationDialog.h"
#include "NotificationDataModel.h"

#include <QVBoxLayout>
#include <QTableView>

using namespace std;

NotificationDialog::NotificationDialog(QWidget *parent) : QDialog(parent)
{
	createTable();
	auto mainLayout = new QVBoxLayout();
	mainLayout->addWidget(_tableView);
	setLayout(mainLayout);

	setWindowTitle("Notification");
	adjustSize();
}

void NotificationDialog::createTable()
{
	_tableView = new QTableView(this);
	_tableView->setModel(&NotificationDataModel::getInstance());
	_tableView->horizontalHeader()->setSectionsMovable(true);
	_tableView->resizeColumnsToContents();
	_tableView->resizeRowsToContents();
	_tableView->horizontalHeader()->setStretchLastSection(true);
}