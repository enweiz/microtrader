#include "InstrumentTableView.h"
#include "SelectColumnModel.h"
#include "CallPutParingProxyModel.h"
#include "DataTypes.h"
#include "OrderPanel.h"

#include <QHeaderView>
#include <QMenu>
#include <QListView>
#include <QAbstractProxyModel>
#include <QColorDialog>


InstrumentTableView::InstrumentTableView(QString name_, QWidget *parent) :
	MultipleSelectionEditTableView(parent),
	_name(name_)
{
	horizontalHeader()->setSectionsMovable(true);

	QSettings tradingPageSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto tradingPageColumnArray = tradingPageSetting.value(QString("ColumnLayout/%1/column").arg(_name)).toByteArray();
	horizontalHeader()->restoreState(tradingPageColumnArray);

	horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(horizontalHeader(), &QHeaderView::customContextMenuRequested, this, &InstrumentTableView::onCustomTableContextMenuRequest);
	connect(this, &InstrumentTableView::doubleClicked, this, &InstrumentTableView::onDoubleClick);
}

void InstrumentTableView::onCustomTableContextMenuRequest(QPoint pos_)
{
	QMenu *menu = new QMenu(this);
	auto *saveLayoutAction = menu->addAction("Save Column Layout");
	auto *showColumnPickerAction = menu->addAction("Show Column Picker");
	auto *setColumnTextColorAction = menu->addAction("Set Column Text Color");
	auto *setColumnBackgroundColorAction = menu->addAction("Set Column Background Color");
	auto logicalIndex = horizontalHeader()->logicalIndexAt(pos_);

	auto onShowColumnPickerActionTrigger = [this]
	{
		SelectColumnModel *selectColumnDialog = new SelectColumnModel(this, 0);
		for (int i = 0; i < model()->columnCount(); i++)
		{
			selectColumnDialog->insertListWidget(i, model()->headerData(i, Qt::Horizontal).toString());
		}
		selectColumnDialog->show();
	};
	auto onSelectTextColorActionTrigger = [this, logicalIndex]
	{	
		auto currentModel = model();
		int localIndex = logicalIndex;
		while (dynamic_cast<QAbstractProxyModel*>(currentModel))
		{
			auto proxyModel = dynamic_cast<QAbstractProxyModel*>(currentModel);
			if (dynamic_cast<CallPutParingProxyModel*>(currentModel))
			{
				localIndex /= 2;
			}
			currentModel = proxyModel->sourceModel();
		}
		auto model = dynamic_cast<ModifiableColumnColorModel*>(currentModel);
		if (!model) return;
		QColor currentColor = model->getTextColorByColumn(localIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setTextColorByColumn(localIndex, colorDialog->currentColor());
		}
	};
	auto onSelectBackgroundColorActionTrigger = [this, logicalIndex]
	{		
		auto currentModel = model();
		int localIndex = logicalIndex;
		while (dynamic_cast<QAbstractProxyModel*>(currentModel))
		{
			auto proxyModel = dynamic_cast<QAbstractProxyModel*>(currentModel);
			if (dynamic_cast<CallPutParingProxyModel*>(currentModel))
			{
				localIndex /= 2;
			}
			currentModel = proxyModel->sourceModel();
		}
		auto model = dynamic_cast<ModifiableColumnColorModel*>(currentModel);
		if (!model) return;
		QColor currentColor = model->getBackgroundColorByColumn(localIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setBackgroundColorByColumn(localIndex, colorDialog->currentColor());
		}
	};
	connect(showColumnPickerAction, &QAction::triggered, onShowColumnPickerActionTrigger);
	connect(saveLayoutAction, &QAction::triggered, this, &InstrumentTableView::onSaveColumn);
	connect(setColumnTextColorAction, &QAction::triggered, onSelectTextColorActionTrigger);
	connect(setColumnBackgroundColorAction, &QAction::triggered, onSelectBackgroundColorActionTrigger);
	menu->popup(horizontalHeader()->viewport()->mapToGlobal(pos_));
}

void InstrumentTableView::onSaveColumn()
{
	auto tradingPageColumnArray = horizontalHeader()->saveState();
	QSettings tradingPageSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	tradingPageSetting.setValue(QString("ColumnLayout/%1/column").arg(_name), tradingPageColumnArray);
}

void InstrumentTableView::onDoubleClick(QModelIndex const& index_)
{
	QModelIndex sourceIndex = index_;
	auto currentModel = model();
	while (dynamic_cast<QAbstractProxyModel*>(currentModel))
	{
		auto proxyModel = dynamic_cast<QAbstractProxyModel*>(currentModel);
		sourceIndex = proxyModel->mapToSource(sourceIndex);
		currentModel = proxyModel->sourceModel();
	}
	OrderPanel &orderPanel = OrderPanel::getInstance();
	std::shared_ptr<InstrumentData> pInstrument = nullptr;
	switch (static_cast<InstrumentColumnHeader>(sourceIndex.column()))
	{
	case InstrumentColumnHeader::MARKET_BID_PRICE:
		pInstrument = sourceIndex.data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
		orderPanel.reset(pInstrument, LongShort::SHORT);
		if (orderPanel.isMinimized())
		{
			orderPanel.showNormal();
		}
		orderPanel.show();
		orderPanel.activateWindow();
		orderPanel.raise();
		break;
	case InstrumentColumnHeader::MARKET_ASK_PRICE:
		pInstrument = sourceIndex.data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
		orderPanel.reset(pInstrument, LongShort::LONG);
		if (orderPanel.isMinimized())
		{
			orderPanel.showNormal();
		}
		orderPanel.show();
		orderPanel.activateWindow();
		orderPanel.raise();
		break;
	default:
		break;
	}
}

void InstrumentTableView::keyPressEvent(QKeyEvent *event_)
{
	if (event_->key() == Qt::Key_E)
	{
		if ((event_->modifiers() & Qt::ControlModifier))
		{
			if (tableStyle == TableColumnStyle::SINGLE_COLUMN)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_SIDE_TRADED));
					auto askIndex = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_SIDE_TRADED));
					if (model()->data(bidIndex).toInt())
					{
						model()->setData(bidIndex, 0);
					}
					if (model()->data(askIndex).toInt())
					{
						model()->setData(askIndex, 0);
					}
				}
			}
			else if (tableStyle == TableColumnStyle::DOUBLE_COLUMNS)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_SIDE_TRADED) * 2);
					auto askIndex1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_SIDE_TRADED) * 2);
					auto bidIndex2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_SIDE_TRADED) * 2 + 1);
					auto askIndex2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_SIDE_TRADED) * 2 + 1);
					if (model()->data(bidIndex1).toInt())
					{
						model()->setData(bidIndex1, 0);
					}
					if (model()->data(askIndex1).toInt())
					{
						model()->setData(askIndex1, 0);
					}
					if (model()->data(bidIndex2).toInt())
					{
						model()->setData(bidIndex2, 0);
					}
					if (model()->data(askIndex2).toInt())
					{
						model()->setData(askIndex2, 0);
					}
				}
			}
		}
		else
		{
			MultipleSelectionEditTableView::keyPressEvent(event_);
		}
	}
	else if (event_->key() == Qt::Key_R)
	{
		if ((event_->modifiers() & Qt::ControlModifier))
		{
			if (tableStyle == TableColumnStyle::SINGLE_COLUMN)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto index = model()->index(row, static_cast<int>(InstrumentColumnHeader::RETIRES));
					if (model()->data(index).toInt())
					{
						model()->setData(index, 0);
					}
				}
			}
			else if (tableStyle == TableColumnStyle::DOUBLE_COLUMNS)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto index1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::RETIRES) * 2);
					auto index2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::RETIRES) * 2 + 1);
					if (model()->data(index1).toInt())
					{
						model()->setData(index1, 0);
					}
					if (model()->data(index2).toInt())
					{
						model()->setData(index2, 0);
					}
				}
			}
		}
		else
		{
			MultipleSelectionEditTableView::keyPressEvent(event_);
		}
	}
	else if (event_->key() == Qt::Key_A)
	{
		if ((event_->modifiers() & Qt::ControlModifier))
		{
			if (tableStyle == TableColumnStyle::SINGLE_COLUMN)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_TRADING_FLAG));
					auto askIndex = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_TRADING_FLAG));
					if (model()->data(bidIndex).toInt() != 1)
					{
						model()->setData(bidIndex, 1);
					}
					if (model()->data(askIndex).toInt() != 1)
					{
						model()->setData(askIndex, 1);
					}
				}
			}
			else if (tableStyle == TableColumnStyle::DOUBLE_COLUMNS)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_TRADING_FLAG) * 2);
					auto askIndex1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_TRADING_FLAG) * 2);
					auto bidIndex2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::BID_TRADING_FLAG) * 2 + 1);
					auto askIndex2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::ASK_TRADING_FLAG) * 2 + 1);
					if (model()->data(bidIndex1).toInt() != 1)
					{
						model()->setData(bidIndex1, 1);
					}
					if (model()->data(askIndex1).toInt() != 1)
					{
						model()->setData(askIndex1, 1);
					}
					if (model()->data(bidIndex2).toInt() != 1)
					{
						model()->setData(bidIndex2, 1);
					}
					if (model()->data(askIndex2).toInt() != 1)
					{
						model()->setData(askIndex2, 1);
					}
				}
			}
		}
		else
		{
			MultipleSelectionEditTableView::keyPressEvent(event_);
		}
	}else if (event_->key() == Qt::Key_Q)
	{
		if ((event_->modifiers() & Qt::ControlModifier))
		{
			if (tableStyle == TableColumnStyle::SINGLE_COLUMN)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex = model()->index(row, static_cast<int>(InstrumentColumnHeader::NET_VOLUME_TRADED)); 
					if (model()->data(bidIndex).toInt())
					{
						model()->setData(bidIndex, 0);
					} 
				}
			}
			else if (tableStyle == TableColumnStyle::DOUBLE_COLUMNS)
			{
				for (int row = 0; row < model()->rowCount(); ++row)
				{
					auto bidIndex1 = model()->index(row, static_cast<int>(InstrumentColumnHeader::NET_VOLUME_TRADED) * 2);
					auto bidIndex2 = model()->index(row, static_cast<int>(InstrumentColumnHeader::NET_VOLUME_TRADED) * 2 + 1);
					if (model()->data(bidIndex1).toInt())
					{
						model()->setData(bidIndex1, 0);
					} 
					if (model()->data(bidIndex2).toInt())
					{
						model()->setData(bidIndex2, 0);
					} 
				}
			}
		}
		else
		{
			MultipleSelectionEditTableView::keyPressEvent(event_);
		}
	}
	else
	{
		MultipleSelectionEditTableView::keyPressEvent(event_);
	}
}