#include "TradeListTableView.h"
#include "TradeViewModel.h"
#include "SelectColumnModel.h"
#include <QHeaderView>
#include <QSettings>

TradeListTableView::TradeListTableView(QWidget *parent)
	:ResizableTableView(parent)
{
	horizontalHeader()->setSectionsMovable(true);
	setSortingEnabled(true);
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto riskEditSettingArray = riskEditSetting.value("ColumnLayout/TradeList").toByteArray();
	horizontalHeader()->restoreState(riskEditSettingArray);
}

void TradeListTableView::onSaveColumn()
{
	auto riskEditSettingArray = horizontalHeader()->saveState();
	QSettings riskEditSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	riskEditSetting.setValue("ColumnLayout/TradeList", riskEditSettingArray);
}

void TradeListTableView::selectShowColumns()
{
	auto selectModel = new SelectColumnModel(this, 0);
	selectModel->setWindowTitle(QObject::tr("TradeListColumns"));
	for (int i = 0; i < model()->columnCount(); i++)
	{
		selectModel->insertListWidget(i, model()->headerData(i, Qt::Horizontal).toString());
	}
	selectModel->show();
}
