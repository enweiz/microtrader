#include "InstrumentViewer.h"
#include "InstrumentDataModel.h"
#include "InstrumentDataSourceModel.h"
#include "ViewerEditModel.h"
#include "StrategyDataModel.h"
#include "InstrumentDownloadForm.h"
#include "ConsolidateInstrumentForm.h"
#include "ContractWindow.h"

#include <QVBoxLayout>
#include <QMenu>
#include <QTableView>
#include <QDialog>
#include <QDateTimeEdit>
#include <QSharedPointer>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QClipboard>
#include <QMessageBox>


InstrumentViewer::InstrumentViewer(QWidget *parent)
	: QDialog(parent)
{
	ui.setupUi(this);
	createMenuButton();
	createColumnView();
	createLayout();

	resize(800, 470);
}

void InstrumentViewer::createMenuButton()
{
	_menuButton = new QPushButton("Action");
	_menuButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	auto menu = new QMenu();
	_menuButton->setMenu(menu);
	auto cleanupExpiredInstrumentsAction = menu->addAction("Cleanup Expired Instruments");
	auto downloadAllInstrumentsAction = menu->addAction("Download Instruments");
	//auto deleteAllInstrumentsAction = menu->addAction("Delete All (invalid)");
	auto addInstrumentsAction = menu->addAction("Add Consolidate Instrument");
	auto onDownloadAll = [this]()
	{
		if (_downloadForm == Q_NULLPTR)
			_downloadForm = new InstrumentDownloadForm(InstrumentDataSourceModel::getInstance().data());
		_downloadForm->show();
	};
	connect(downloadAllInstrumentsAction, &QAction::triggered, onDownloadAll);
	connect(addInstrumentsAction, &QAction::triggered, this, &InstrumentViewer::onAddInstrumentClick);
	connect(cleanupExpiredInstrumentsAction, &QAction::triggered,
		[this]()
	{
		std::shared_ptr<QDateEdit> dateEdit = std::make_shared<QDateEdit>(QDate::currentDate());
		dateEdit->setCalendarPopup(true);
		QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
		QFormLayout* formLayout = new QFormLayout();
		formLayout->addRow("Date:", dateEdit.get());
		QVBoxLayout* verticalLayout = new QVBoxLayout();
		verticalLayout->addLayout(formLayout);
		QDialog* dialog = new QDialog();
		dialog->setWindowTitle("Cleanup Expired Instruments");
		verticalLayout->addWidget(buttonBox, Qt::AlignRight);
		dialog->setLayout(verticalLayout);
		connect(buttonBox, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
		connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
		if (dialog->exec())
		{
			InstrumentDataModel::getInstance().cleanupExpiredInstruments(dateEdit->date());
		}
	}
		);
}

void InstrumentViewer::closeEvent(QCloseEvent *event)
{
	if (_downloadForm) _downloadForm->close();
}


void InstrumentViewer::createColumnView()
{
	_columnView = new QColumnView(this);
	_columnView->setDragEnabled(true);
	_columnView->setDropIndicatorShown(true);
	_columnView->setDragDropMode(QAbstractItemView::DragDropMode::DragOnly);
	_columnView->setDragDropOverwriteMode(false);
	_columnView->setModel(&InstrumentDataSourceModel::getInstance());
	_columnView->setContextMenuPolicy(Qt::CustomContextMenu);
	_columnView->setColumnWidths({ 1, 1, 1, 1, 200, 1 });
	connect(_columnView, &QColumnView::customContextMenuRequested,
		this, &InstrumentViewer::customTableContextMenuRequested);
	connect(_columnView, &QColumnView::doubleClicked, this, &InstrumentViewer::onDoubleClick);
}

void InstrumentViewer::createLayout()
{
	auto layout = new QVBoxLayout();
	layout->addWidget(_menuButton, 0, Qt::AlignLeft);
	layout->addWidget(_columnView);
	setLayout(layout);
}

void InstrumentViewer::customTableContextMenuRequested(QPoint pos_)
{
	QModelIndex index = _columnView->indexAt(pos_);
	QMenu *menu = new QMenu();
	QAction* deleteSelectedMenu = menu->addAction("DeleteSelected");
	auto subMenu = menu->addMenu("Apply Strategy");

	if (!index.isValid())
	{
		return;
	}
	if (!_columnView->selectionModel()->isSelected(index))
	{
		deleteSelectedMenu->setEnabled(false);
		subMenu->setEnabled(false);
	}
	auto strategies = StrategyDataModel::getInstance().data();
	auto selectedIndexes = _columnView->selectionModel()->selectedIndexes();

	auto node = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());
	auto data = node->data();
	auto pInstrument = data.data;
	if (pInstrument && pInstrument->instrumentType == InstrumentType::Consolidate)
	{
		QAction* editConsolidateMenu = menu->addAction("Edit");
		auto onEditConsolidate = [this, pInstrument]()
		{
			auto dialog = new ConsolidateInstrumentForm(pInstrument, this);
			dialog->show();
		};
		connect(editConsolidateMenu, &QAction::triggered, onEditConsolidate);
	}
	if (data.type == InstrumentTreeItemType::CURRENCY || data.type == InstrumentTreeItemType::EXCHANGE && data.type == InstrumentTreeItemType::KIND || data.type == InstrumentTreeItemType::STRIKE)
	{
		deleteSelectedMenu->setEnabled(false);
	}
	// Apply策略选项
	for (auto strategy : strategies)
	{
		if (strategy->isAlive)
		{
			auto action = subMenu->addAction(QString("%1:%2").arg(strategy->strategyId).arg(strategy->comments));
			auto onApplyStrategyActionTrigger = [selectedIndexes, action]()
			{
				auto senderName = action->text();
				auto strategyId = senderName.split(":").first().toInt();
				for (auto index : selectedIndexes)
				{
					auto currentItem = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());
					auto allLeafItems = currentItem->allLeafItems();
					QVector<QString> instrumentIds;
					for (auto leaf : allLeafItems)
					{
						instrumentIds << leaf->data().data->instrumentId;
					}
					StrategyDataModel::getInstance().applyToInstruments(instrumentIds, strategyId);
				}
			};
			connect(action, &QAction::triggered, onApplyStrategyActionTrigger);
		}
	}
	auto onDeleteSelectedTrigger = [data, selectedIndexes]()
	{
		QMessageBox messageBox;
		messageBox.setWindowTitle("Delete Instruments");
		messageBox.setText("Delete Selected Instruments?");
		messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
		messageBox.setDefaultButton(QMessageBox::No);
		if (messageBox.exec() == QMessageBox::Yes)
		{
			for (auto index : selectedIndexes)
			{
				auto node = static_cast<TreeItem<InstrumentTreeItemData>*>(index.internalPointer());
				QVector<QString> instrumentIds;
				for (auto const& leaf : node->allLeafItems())
				{
					instrumentIds.push_back(leaf->data().data->instrumentId);
				}
				InstrumentDataModel::getInstance().deleteInstruments(instrumentIds);
			}
		}
	};
	connect(deleteSelectedMenu, &QAction::triggered, onDeleteSelectedTrigger);
	menu->popup(_columnView->viewport()->mapToGlobal(pos_));
}

void InstrumentViewer::onDoubleClick(const QModelIndex index_)
{
	auto currentItem = static_cast<TreeItem<InstrumentTreeItemData>*>(index_.internalPointer());
	auto allLeafItems = currentItem->allLeafItems();
	QStringList instrumentIds;
	for (auto leaf : allLeafItems)
	{
		instrumentIds << leaf->data().data->instrumentId;
	}
	auto contractView = new ContractWindow(instrumentIds);
	contractView->show();
}


void InstrumentViewer::onAddInstrumentClick()
{
	auto form = new ConsolidateInstrumentForm(0);
	form->show();
}