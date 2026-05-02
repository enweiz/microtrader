#include "RiskSourceTreeView.h"
#include "RiskSourceModel.h"
#include "SelectColumnTreeModel.h"
#include "SummariesModel.h"
#include "AdjustPortfolioDialog.h"
#include "PortfolioDataModel.h"
#include "InstrumentDataModel.h"

#include <QHeaderView>
#include <QSettings>
#include <QColorDialog>
#include <QMenu>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QSortFilterProxyModel>
#include "LighteningOrderPanel.h"
RiskSourceTreeView::RiskSourceTreeView(QWidget *parent)
	:ResizableTreeView(parent)
{
	QSettings tradingPageSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto tradingPageColumnArray = tradingPageSetting.value("RiskForm/risk_table/column").toByteArray();
	header()->restoreState(tradingPageColumnArray);

	header()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(header(), &QHeaderView::customContextMenuRequested, this, &RiskSourceTreeView::onCustomTableContextMenuRequest);

	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QTreeView::customContextMenuRequested, this, &RiskSourceTreeView::onContentCustomTableContextMenuRequest);
}

void RiskSourceTreeView::onSaveColumn()
{
	auto tradingPageColumnArray = header()->saveState();
	QSettings tradingPageSetting(CONFIG_FILE_PATH, QSettings::IniFormat);
	tradingPageSetting.setValue("RiskForm/risk_table/column", tradingPageColumnArray);
}

void RiskSourceTreeView::selectShowColumns()
{
	auto selectModel = new SelectColumnTreeModel(this, 0);
	selectModel->setWindowTitle(QObject::tr("RiskColumns"));
	for (int i = 0; i < RiskSourceModel::getColumnHeaders().size(); i++)
	{
		selectModel->insertListWidget(i, RiskSourceModel::getColumnHeaders()[i]);
	}
	selectModel->show();
}

void RiskSourceTreeView::onResetPnL()
{
	QMessageBox messageBox;
	messageBox.setWindowTitle("Reset PnL Confirmation");
	messageBox.setText("Reset PnL?");
	messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
	messageBox.setDefaultButton(QMessageBox::No);
	if (messageBox.exec() == QMessageBox::Yes)
	{
		RiskSourceModel::getInstance().resetPnL();
	}
}

void RiskSourceTreeView::onCustomTableContextMenuRequest(QPoint pos_)
{
	QMenu *menu = new QMenu(this);
	auto *setColumnTextColorAction = menu->addAction("Set Column Text Color");
	auto *setColumnBackgroundColorAction = menu->addAction("Set Column Background Color");
	auto logicalIndex = header()->logicalIndexAt(pos_);

	auto onSelectTextColorActionTrigger = [this, logicalIndex]
	{
		ModifiableColumnColorModel* model = &RiskSourceModel::getInstance();
		QColor currentColor = model->getTextColorByColumn(logicalIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setTextColorByColumn(logicalIndex, colorDialog->currentColor());
		}
	};
	auto onSelectBackgroundColorActionTrigger = [this, logicalIndex]
	{
		ModifiableColumnColorModel* model = &RiskSourceModel::getInstance();
		QColor currentColor = model->getBackgroundColorByColumn(logicalIndex);
		QColorDialog* colorDialog = new QColorDialog(currentColor, this);
		if (colorDialog->exec())
		{
			model->setBackgroundColorByColumn(logicalIndex, colorDialog->currentColor());
		}
	};
	connect(setColumnTextColorAction, &QAction::triggered, onSelectTextColorActionTrigger);
	connect(setColumnBackgroundColorAction, &QAction::triggered, onSelectBackgroundColorActionTrigger);
	menu->popup(header()->viewport()->mapToGlobal(pos_));
}
void RiskSourceTreeView::onContentCustomTableContextMenuRequest(QPoint pos_)
{
	QModelIndex index = indexAt(pos_);
	QMenu *menu = new QMenu(this);
	auto pnlAdjustmentMenu = menu->addAction("PnL Adjustment");
	auto portfolioAdjustmengMenu = menu->addAction("Portfolio Adjustment");

	if (!index.isValid())
	{
		return;
	}

	QSortFilterProxyModel* proxyModel = dynamic_cast<QSortFilterProxyModel*>(model());
	if (proxyModel != nullptr)
	{
		index = proxyModel->mapToSource(index);
	}
	auto& risk = static_cast<TreeItem<RiskDataNew>*>(index.internalPointer())->data();
	if (risk.type != RiskDataNew::Type::INSTRUMENT)
	{
		pnlAdjustmentMenu->setEnabled(false);
	}
	if (risk.type == RiskDataNew::Type::UNKNOWN)
	{
		portfolioAdjustmengMenu->setEnabled(false);
	}

	connect(pnlAdjustmentMenu, &QAction::triggered,
		[this, risk]()
	{
		auto instrumentId = risk.instrumentId;
		bool ok;
		double oldadjustment = RiskSourceModel::getInstance().getInstrumentPnlAdjustment(instrumentId);
		double adjustment = QInputDialog::getDouble(this, "PnL Adjustment", QString("Set PnL adjustment of ") + instrumentId + ":",
			oldadjustment, std::numeric_limits<double>::lowest(), std::numeric_limits<double>::max(), 2, &ok);
		if (ok)
		{
			RiskSourceModel::getInstance().setInstrumentPnlAdjustment(instrumentId, adjustment);
			auto originalRisk = risk;
			/*originalRisk.marketPositionPnl -= oldadjustment;
			originalRisk.marketTradingPnl -= oldadjustment;
			originalRisk.theoreticalPositionPnl -= oldadjustment;*/
			originalRisk.theoreticalTradingPnl -= oldadjustment;
			RiskSourceModel::getInstance().onDataGet(originalRisk);
		}
	});

	connect(portfolioAdjustmengMenu, &QAction::triggered,
		[this, risk]()
	{
		int originPortfolioId = risk.portfolioId;
		auto& portfolioDatas = PortfolioDataModel::getInstance().data();
		if (portfolioDatas.size() < 2)
		{
			QMessageBox::warning(this, "Not Adjustable", "You don't have two different portfolios to adjust,\n please add a new portfolio first.");
			return;
		}
		else
		{
			QStringList instrumentList;
			auto& instruments = InstrumentDataModel::getInstance().data();
			if (risk.type == RiskDataNew::Type::PORTFOLIO)
			{
				for (auto pIns : instruments)
				{
					instrumentList << pIns->instrumentId;
				}
			}
			else if (risk.type == RiskDataNew::Type::EXCHANGE)
			{
				for (auto pIns : instruments)
				{
					if (pIns->exchangeId == risk.exchangeId)
					{
						instrumentList << pIns->instrumentId;
					}
				}
			}
			else if (risk.type == RiskDataNew::Type::UNDERLYING)
			{
				for (auto pIns : instruments)
				{
					if (pIns->underlyingId == risk.underlyingId && pIns->exchangeId == risk.exchangeId)
					{
						instrumentList << pIns->instrumentId;
					}
				}
			}
			else if (risk.type == RiskDataNew::Type::EXPIRY)
			{
				for (auto pIns : instruments)
				{
					if (pIns->expiryDate == risk.expiryDate && pIns->underlyingId == risk.underlyingId && pIns->exchangeId == risk.exchangeId)
					{
						instrumentList << pIns->instrumentId;
					}
				}
			}
			else if (risk.type == RiskDataNew::Type::INSTRUMENT)
			{
				instrumentList << risk.instrumentId;
			}
			if (instrumentList.isEmpty())
			{
				QMessageBox::warning(this, "Not Adjustable", "No available instrument.");
				return;
			}
			auto adjustDialog = new AdjustPortfolioDialog(instrumentList, originPortfolioId, this);
			adjustDialog->show();
		}
	});
	menu->popup(viewport()->mapToGlobal(pos_));
}

void RiskSourceTreeView::mouseDoubleClickEvent(QMouseEvent *event) {
	ResizableTreeView::mouseDoubleClickEvent(event);

	auto& lighteningOrderPanel = LighteningOrderPanel::getInstance();
	if (!lighteningOrderPanel.isVisible())
	{
		return;
	}

	QModelIndex index = currentIndex();
	if (!index.isValid())
	{
		return;
	}

	QSortFilterProxyModel* proxyModel = dynamic_cast<QSortFilterProxyModel*>(model());
	if (proxyModel != nullptr)
	{
		index = proxyModel->mapToSource(index);
	}

	auto tree_item = static_cast<TreeItem<RiskDataNew>*>(index.internalPointer());
	auto& risk = tree_item->data();

	QString instrumentid;
	if (risk.type == RiskDataNew::Type::INSTRUMENT)
	{
		instrumentid = risk.instrumentId;
	}
	else if (risk.type == RiskDataNew::Type::EXPIRY)
	{
		if (tree_item->childCount() == 1)
		{
			instrumentid = tree_item->child(0)->data().instrumentId;
		}
	}


	if (!instrumentid.isEmpty())
	{  
		lighteningOrderPanel.setPortfolioAndInstrument(
			PortfolioDataModel::getInstance().getPortfolioById(risk.portfolioId)->portfolioName
								,instrumentid);   
	} 
}