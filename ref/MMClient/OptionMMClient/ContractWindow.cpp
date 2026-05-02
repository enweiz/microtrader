#include "InstrumentDataModel.h"
#include "ContractWindow.h"
#include "ContractViewProxyModel.h"

#include <QComboBox>
#include <QVBoxLayout>
#include <QMimeData>
#include <QHeaderView>
#include <QMenu>
#include <QColorDialog>

ContractWindow::ContractWindow(QStringList instrumentIds_, QWidget *parent) : FramelessDialog(parent)
{
	_instrumentTableView = new InstrumentTableView("ContractWindow", this);
	_instrumentTableView->tableStyle = TableColumnStyle::SINGLE_COLUMN;

	_instrumentTableView->setAcceptDrops(true);
	_instrumentTableView->setDropIndicatorShown(true);
	_instrumentTableView->setDragDropMode(QAbstractItemView::DropOnly);
	_instrumentTableView->setDragDropOverwriteMode(false);

	_contractProxyModel = new ContractViewProxyModel(instrumentIds_, this);
	_contractProxyModel->setSourceModel(&InstrumentDataModel::getInstance());
	_instrumentTableView->setModel(_contractProxyModel);
	_instrumentTableView->setAttribute(Qt::WA_QuitOnClose, false);

	auto _levelComboBox = new QComboBox(this);
	for (int i = 0; i < MAX_LEVEL; ++i)
	{
		_levelComboBox->addItem(QString::number(i));
	}
	connect(_levelComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &InstrumentDataModel::getInstance(), &InstrumentDataModel::setLevel);

	auto mainLayout = new QVBoxLayout();
	mainLayout->addWidget(_levelComboBox, 0, Qt::AlignLeft);
	mainLayout->addWidget(_instrumentTableView);
	setLayout(mainLayout);

	setWindowTitle("Contract Window");
}

QString ContractWindow::getInstrumentsList()
{
	auto instrumentsSet = _contractProxyModel->getInstrumentsList();
	QString instrumentsList = "";
	for (auto instrument : instrumentsSet)
	{
		instrumentsList += instrument + ";";
	}
	return instrumentsList;
}

void ContractWindow::setInstrumentsList(QString instrumentsStr)
{
	if(_contractProxyModel) delete _contractProxyModel;
	auto instrumentsList = instrumentsStr.split(';');
	_contractProxyModel = new ContractViewProxyModel(instrumentsList, this);
	_contractProxyModel->setSourceModel(&InstrumentDataModel::getInstance());
	_instrumentTableView->setModel(_contractProxyModel);
}