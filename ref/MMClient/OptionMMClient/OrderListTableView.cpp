#include "OrderListTableView.h"
#include "SelectColumnModel.h"
#include "OrderDataModel.h"
#include <QHeaderView>
#include <QSettings>

OrderListTableView::OrderListTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	horizontalHeader()->setSectionsMovable(true);
	setSortingEnabled(true);
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto riskEditSettingArray = riskEditSetting.value("ColumnLayout/OrderList").toByteArray();
	horizontalHeader()->restoreState(riskEditSettingArray);
}

void OrderListTableView::onSaveColumn()
{
	auto riskEditSettingArray = horizontalHeader()->saveState();
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskEditSetting.setValue("ColumnLayout/OrderList", riskEditSettingArray);
}

void OrderListTableView::selectShowColumns()
{
	auto selectModel = new SelectColumnModel(this, 0);
	selectModel->setWindowTitle(QObject::tr("OrderListColumns"));
	for (int i = 0; i < OrderDataModel::headerText.size(); i++)
	{
		selectModel->insertListWidget(i, OrderDataModel::headerText[static_cast<OrderColumnHeader>(i)]);
	}
	selectModel->show();
}

void OrderListTableView::keyPressEvent(QKeyEvent *event_)
{
	QSet<int> deletedRows;
	switch (event_->key())
	{
	case Qt::Key_Delete:
		for (auto index : selectionModel()->selectedIndexes())
		{
			if (deletedRows.contains(index.row())) continue;
			auto order = index.data(Qt::UserRole).value<std::shared_ptr<OrderData>>();
			switch (order->status)
			{
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::EXCHANGE_ORDER:
				OrderDataModel::getInstance().deleteOrder(*order);
				deletedRows.insert(index.row());
				break;
			default:
				break;
			}
		}
		break;
	default:
		ResizableTableView::keyPressEvent(event_);
		break;
	}
}
