#include "ApplyStrategyDialog.h"

#include "DataTypes.h"

#include <QStringListModel>

ApplyStrategyDialog::ApplyStrategyDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent)
	: QDialog(parent), _pStrategy(pStrategy_)
{
	ui.setupUi(this);
	connect(ui.buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ApplyStrategyDialog::setData(QStringList appliedInstruments_)
{
	QStringListModel* appliedInstrumentsModel = new QStringListModel(appliedInstruments_, this);
	QStringListModel* removedInstrumentsModel = new QStringListModel(this);
	ui.appliedInstrumentsListView->setModel(appliedInstrumentsModel);
	ui.appliedInstrumentsListView->setAcceptDrops(true);
	ui.appliedInstrumentsListView->setDropIndicatorShown(true);
	ui.appliedInstrumentsListView->setDragDropMode(QAbstractItemView::DragDropMode::DragDrop);
	ui.appliedInstrumentsListView->setDefaultDropAction(Qt::DropAction::MoveAction);
	ui.appliedInstrumentsListView->setSelectionMode(QAbstractItemView::ExtendedSelection);
	ui.removedInstrumentsListView->setModel(removedInstrumentsModel);
	ui.removedInstrumentsListView->setAcceptDrops(true);
	ui.removedInstrumentsListView->setDropIndicatorShown(true);
	ui.removedInstrumentsListView->setDragDropMode(QAbstractItemView::DragDropMode::DragDrop);
	ui.removedInstrumentsListView->setDefaultDropAction(Qt::DropAction::MoveAction);
	ui.removedInstrumentsListView->setSelectionMode(QAbstractItemView::ExtendedSelection);
	adjustSize();
}

QString ApplyStrategyDialog::getData() const
{
	return dynamic_cast<QStringListModel*>(ui.appliedInstrumentsListView->model())->stringList().join(INNER_LEVEL_2_DELIMINATOR);
}

void ApplyStrategyDialog::accept()
{
	StrategyDataModel::getInstance().unapplyToInstruments(dynamic_cast<QStringListModel*>(ui.removedInstrumentsListView->model())->stringList(), _pStrategy->strategyId);
	QDialog::accept();
}