#include "QuoteListTableView.h" 
#include "SelectColumnModel.h"
#include "QuoteListModel.h"
#include <QHeaderView>
#include <QSettings>

QuoteListTableView::QuoteListTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	horizontalHeader()->setSectionsMovable(true);
	setSortingEnabled(true);
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto riskEditSettingArray = riskEditSetting.value("ColumnLayout/QuoteList").toByteArray();
	horizontalHeader()->restoreState(riskEditSettingArray);
}

void QuoteListTableView::onSaveColumn()
{
	auto riskEditSettingArray = horizontalHeader()->saveState();
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskEditSetting.setValue("ColumnLayout/QuoteList", riskEditSettingArray);
}

void QuoteListTableView::selectShowColumns()
{
	auto selectModel = new SelectColumnModel(this, 0);
	selectModel->setWindowTitle(QObject::tr("QuoteListColumns"));
	for (int i = 0; i < QuoteListModel::headerText.size(); i++)
	{
		selectModel->insertListWidget(i, QuoteListModel::headerText[static_cast<QuoteColumnHeader>(i)]);
	}
	selectModel->show();
}

void QuoteListTableView::keyPressEvent(QKeyEvent *event_)
{
	QSet<int> deletedRows;
	switch (event_->key())
	{
	case Qt::Key_Delete:
		for (auto index : selectionModel()->selectedIndexes())
		{
			if (deletedRows.contains(index.row())) continue;
			auto order = index.data(Qt::UserRole).value<std::shared_ptr<QuoteData>>();
			switch (order->quoteStatus)
			{
			case OrderStatus::PARTIAL_FILLED:
			case OrderStatus::EXCHANGE_ORDER:
				QuoteListModel::getInstance().deleteQuote(*order);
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

