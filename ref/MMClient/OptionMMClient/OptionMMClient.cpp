#include "OptionMMClient.h"
#include "MessageService.h"
#include "TradingPageViewModel.h"
#include "QuoteRequestWindow.h"
#include "LoginService.h"
#include "OrderPanel.h"
#include "SoundService.h"
#include "RiskSourceModel.h"
#include "InstrumentDataModel.h"
#include "UpdatePositionDialog.h"
#include "AbnormalNoticeWindow.h"
#include "SoundSetDialog.h"
#include "ExpiryParameterSetting.h"
#include "ObligationStaterDialog.h"
#include "BatchExecWindow.h"
#include "RiskMatrix.h"
#include "LighteningOrderPanel.h"
#include "AutoTimingStop.h"
#include "TradingPageFormMiniManager.h"
#include "Functions.h"
#include "StrategyDataModel.h"
#include "PortfolioDataModel.h"
//#include "BatchOrderPad.h"
#include <QTableView>
#include <QMessageBox>
#include <QClipboard>
#include "VolatilityHisGroup.h"
#include "QuotePanel.h" 
OptionMMClient::OptionMMClient(QWidget *parent)
	: QMainWindow(parent)
{
	ui.setupUi(this);
	connect(ui.actionViewer, &QAction::triggered, this, &OptionMMClient::onViewerClicked);
	connect(ui.actionTradeList, &QAction::triggered, this, &OptionMMClient::onTradeListClicked);
	connect(ui.actionOrderList, &QAction::triggered, this, &OptionMMClient::onOrderListClicked);
	connect(ui.actionExec_List, &QAction::triggered, this, &OptionMMClient::onExecListClicked);
	connect(ui.actionTradingPage, &QAction::triggered, this, &OptionMMClient::onTradingPageButtonClicked);
	connect(ui.actionTradingControl, &QAction::triggered, this, &OptionMMClient::onTradingControlButtonClicked);
	connect(ui.actionPortfolio, &QAction::triggered, this, &OptionMMClient::onPortFolioClicked);
	connect(ui.actionRisk, &QAction::triggered, this, &OptionMMClient::onRiskClicked);
	connect(ui.actionVolatilityManager, &QAction::triggered, this, &OptionMMClient::onVolatilityManagerActionClicked);
	connect(ui.actionStrategyManager, &QAction::triggered, this, &OptionMMClient::onStrategyManagerActionClicked);
	connect(ui.actionVolatility_His, &QAction::triggered, this, &OptionMMClient::onVolatility_HisClicked);
	connect(ui.actionZero_coupon_yield_curves, &QAction::triggered, this, &OptionMMClient::onZeroCouponYieldCurveClicked);
	connect(ui.actionStop_Button, &QAction::triggered, this, &OptionMMClient::onStopClicked);
	connect(ui.actionRecord_Dialog_Positions, &QAction::triggered, this, &OptionMMClient::onRecordPositions);
	connect(ui.actionRecover_Dialog_Positions, &QAction::triggered, this, &OptionMMClient::onRecoverPositions);
	connect(ui.actionOrderPanel, &QAction::triggered, this, &OptionMMClient::onOrderPanelClicked);
	connect(ui.actionQuote_Request_Window, &QAction::triggered, this, &OptionMMClient::onQuoteRequestWindowClicked);
	connect(ui.actionContractWindow, &QAction::triggered, this, &OptionMMClient::onContractWindowClicked);
	connect(ui.actionSound_Mode_Switch, &QAction::triggered, this, &OptionMMClient::onSoundModeSwitchClicked);
	connect(ui.actionAuto_Position_Check, &QAction::triggered, this, &OptionMMClient::onAutoPositionCheckClicked);
	connect(ui.actionUpdate_Position, &QAction::triggered, this, &OptionMMClient::onUpdatePositionClicked);
	connect(ui.actionAbnormal_Notice_Window, &QAction::triggered, this, &OptionMMClient::onAbnormalNoticeWindowClicked);
	connect(ui.actionExpirySetting, &QAction::triggered, this, &OptionMMClient::onExpirySettingClicked);
	connect(ui.actionStatisticWindow, &QAction::triggered, this, &OptionMMClient::onStatisticWindowClicked);
	connect(ui.actionBatch_Exec_Window, &QAction::triggered, this, &OptionMMClient::onBatchExecWindowClicked);
	connect(ui.actionRiskMatrix, &QAction::triggered, this, &OptionMMClient::onRiskMatrixClicked);
	connect(ui.actionLighteningOrderPanel, &QAction::triggered, this, &OptionMMClient::onLighteningOrderPanelClicked);
	connect(ui.actionAutoTimingStop, &QAction::triggered, this, &OptionMMClient::onAutoTimingStopSwitchClicked);
	connect(ui.actionOutputLog, &QAction::triggered, this, &OptionMMClient::doOutputLog);
	connect(ui.actionBatchOrder, &QAction::triggered, this, &OptionMMClient::onBatchOrder);
	connect(ui.actionVolatilityHis_Group, &QAction::triggered, this, &OptionMMClient::onVolatilityHisGroupClicked);
	connect(ui.actionBackup_Volatility, &QAction::triggered, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onBackUp);
	connect(ui.actionQuote_List, &QAction::triggered, this, &OptionMMClient::onQuoteListClicked);
	connect(ui.actionQuotePanel, &QAction::triggered, this, &OptionMMClient::onQuotePanelClicked);
	
	setWindowTitle("POTS Client ver. 1.0.70.20201105-ManualQuote");

	//启动时自动运行一次持仓检查
	onAutoPositionCheckClicked();
}

void OptionMMClient::onViewerClicked()
{
	if (_instrumentViewer == Q_NULLPTR)
	{
		_instrumentViewer = new InstrumentViewer(this);
	}
	if (_instrumentViewer->isMinimized())
	{
		_instrumentViewer->showNormal();
	}
	_instrumentViewer->show();
	_instrumentViewer->activateWindow();
}

void OptionMMClient::onTradeListClicked()
{
	if (_tradeListForm == Q_NULLPTR)
	{
		_tradeListForm = new TradeListForm();
	}
	if (_tradeListForm->isMinimized())
	{
		_tradeListForm->showNormal();
	}
	_tradeListForm->show();
	_tradeListForm->activateWindow();
}

void OptionMMClient::onOrderListClicked()
{
	if (_orderListForm == Q_NULLPTR)
	{
		_orderListForm = new OrderListForm();
	}
	if (_orderListForm->isMinimized())
	{
		_orderListForm->showNormal();
	}
	_orderListForm->show();
	_orderListForm->activateWindow();
}

void OptionMMClient::onQuoteListClicked()
{
	if (_quoteListForm == Q_NULLPTR)
	{
		_quoteListForm = new QuoteListForm();
	}
	if (_quoteListForm->isMinimized())
	{
		_quoteListForm->showNormal();
	}
	_quoteListForm->show();
	_quoteListForm->activateWindow();
}


void OptionMMClient::onQuotePanelClicked() { 
	QuotePanel &panel = QuotePanel::getInstance();
	if (panel.isMinimized())
	{
		panel.showNormal();
	}
	panel.show();
	panel.activateWindow();
	panel.raise();
}

void OptionMMClient::onExecListClicked()
{
	if (_execListForm == Q_NULLPTR)
	{
		_execListForm = new ExecListForm();
	}
	if (_execListForm->isMinimized())
	{
		_execListForm->showNormal();
	}
	_execListForm->show();
	_execListForm->activateWindow();
}

void OptionMMClient::onTradingPageButtonClicked()
{
	TradingPageForm* tradingPage = new TradingPageForm();
	tradingPage->initialize();
	_tradingPages.push_back(tradingPage);
	tradingPage->show();
	//tradingPage->showMaximized();
	tradingPage->activateWindow();
}

void OptionMMClient::onPortFolioClicked()
{
	auto portfolioForm = new PortfolioForm(this);
	portfolioForm->show();
	_openedDialogs.push_back(portfolioForm);
}

void OptionMMClient::onRiskClicked()
{
	if (_riskForm == Q_NULLPTR)
	{
		_riskForm = new RiskSourceForm();
	}
	if (_riskForm->isMinimized())
	{
		_riskForm->showNormal();
	}
	_riskForm->show();
	_riskForm->activateWindow();
}

void OptionMMClient::onVolatilityManagerActionClicked()
{
	auto volatilityForm = new VolatilityManagerPlus();
	_volatilityForms.push_back(volatilityForm);
	volatilityForm->show();
	volatilityForm->activateWindow();
}

void OptionMMClient::onStrategyManagerActionClicked()
{
	auto& strategyManager = StrategyForm::getInstance();
	if (strategyManager.isMinimized())
	{
		strategyManager.showNormal();
	}
	strategyManager.show();
	strategyManager.activateWindow();
	strategyManager.raise();
}

void OptionMMClient::onTradingControlButtonClicked()
{
	auto tradingControl = new TradingControl(this);
	_tradingControls.push_back(tradingControl);
	tradingControl->show();
	tradingControl->activateWindow();
}

void OptionMMClient::onStopClicked()
{
	if (_stopButton == Q_NULLPTR)
	{
		_stopButton = new StopButton(this);
	}
	if (_stopButton->isMinimized())
	{
		_stopButton->showNormal();
	}
	_stopButton->show();
	_stopButton->activateWindow();
}

void OptionMMClient::onVolatility_HisClicked()
{
	auto volatilityHis = new VolatilityHis();
	volatilityHis->show();
	_openedDialogs.push_back(volatilityHis);
}

void OptionMMClient::onVolatilityHisGroupClicked() {
	auto volatilityHis = new VolatilityHisGroup();
	_volatilityHisGroups<< volatilityHis;
	volatilityHis->show(); 
	volatilityHis->setAttribute(Qt::WA_DeleteOnClose);
	connect(volatilityHis, &QObject::destroyed, [=]() {
		_volatilityHisGroups.removeOne(volatilityHis);
	});
}

void OptionMMClient::onQuoteRequestWindowClicked()
{
	if (_quoteRequestWindow == Q_NULLPTR)
	{
		_quoteRequestWindow = new QuoteRequestWindow();
	}
	if (_quoteRequestWindow->isMinimized())
	{
		_quoteRequestWindow->showNormal();
	}
	_quoteRequestWindow->show();
	_quoteRequestWindow->activateWindow();
}

void OptionMMClient::onRecordPositions()
{
	QMessageBox messageBox;
	messageBox.setWindowTitle("RecordPositions Confirmation");
	messageBox.setText("Record Positions?");
	messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
	messageBox.setDefaultButton(QMessageBox::No);
	if (messageBox.exec() == QMessageBox::Yes)
	{
		QSettings dialogPositions(CONFIG_FILE_PATH, QSettings::IniFormat);
		dialogPositions.beginGroup("Geometries");
		dialogPositions.remove("");
		dialogPositions.setValue("mainwindow", isHidden() ? QRect() : geometry());
		dialogPositions.setValue("instrumentviewer", _instrumentViewer == Q_NULLPTR || _instrumentViewer->isHidden() ? QRect() : _instrumentViewer->geometry());
		dialogPositions.setValue("tradelist", _tradeListForm == Q_NULLPTR || _tradeListForm->isHidden() ? QRect() : _tradeListForm->geometry());
		dialogPositions.setValue("orderlist", _orderListForm == Q_NULLPTR || _orderListForm->isHidden() ? QRect() : _orderListForm->geometry());
		dialogPositions.setValue("quotelist", _quoteListForm == Q_NULLPTR || _quoteListForm->isHidden() ? QRect() : _quoteListForm->geometry());		
		dialogPositions.setValue("execlist", _execListForm == Q_NULLPTR || _execListForm->isHidden() ? QRect() : _execListForm->geometry());
		dialogPositions.setValue("riskform", _riskForm == Q_NULLPTR || _riskForm->isHidden() ? QRect() : _riskForm->geometry());
		dialogPositions.setValue("strategyform", StrategyForm::getInstance().isHidden() ? QRect() : StrategyForm::getInstance().geometry());
		dialogPositions.setValue("stopbutton", _stopButton == Q_NULLPTR || _stopButton->isHidden() ? QRect() : _stopButton->geometry());
		dialogPositions.setValue("quoterequestwindow", _quoteRequestWindow == Q_NULLPTR || _quoteRequestWindow->isHidden() ? QRect() : _quoteRequestWindow->geometry());
		dialogPositions.setValue("abnormalnoticewindow", AbnormalNoticeWindow::getInstance().isHidden() ? QRect() : AbnormalNoticeWindow::getInstance().geometry());
		dialogPositions.setValue("expiryparametersetting", ExpiryParameterSetting::getInstance().isHidden() ? QRect() : ExpiryParameterSetting::getInstance().geometry());
		dialogPositions.setValue("statisticwindow", ObligationStaterDialog::getInstance().isHidden() ? QRect() : ObligationStaterDialog::getInstance().geometry());
		dialogPositions.setValue("lighteningorderpanel", LighteningOrderPanel::getInstance().isHidden() ? QRect() : LighteningOrderPanel::getInstance().geometry());
		dialogPositions.endGroup();

		dialogPositions.beginGroup("TradingPageGeometries");
		dialogPositions.remove("");
		int i = 0;
		for (auto tradingPage : _tradingPages)
		{
			dialogPositions.setValue("page" + QString::number(i/*++*/), tradingPage->isHidden() ? QRect() : tradingPage->geometry());
			dialogPositions.setValue("page_splitter" + QString::number(i++), tradingPage->splitter()->saveState());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("VolatilityFormGeometries");
		dialogPositions.remove("");
		i = 0;
		for (auto volatilityForm : _volatilityForms)
		{
			dialogPositions.setValue("form" + QString::number(i++), volatilityForm->isHidden() ? QRect() : volatilityForm->geometry());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("VolatilityFormUnderlyings");
		dialogPositions.remove("");
		i = 0;
		for (auto volatilityForm : _volatilityForms)
		{
			dialogPositions.setValue("volatility" + QString::number(i++), volatilityForm->getUnderlying());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("VolatilityFormShowBackups");
		dialogPositions.remove("");
		i = 0;
		for (auto volatilityForm : _volatilityForms)
		{
			dialogPositions.setValue("volatility" + QString::number(i++), volatilityForm->isShowBackup());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("TradingControlGeometries");
		dialogPositions.remove("");
		i = 0;
		for (auto tradingControl : _tradingControls)
		{
			dialogPositions.setValue("control" + QString::number(i++), tradingControl->isHidden() ? QRect() : tradingControl->geometry());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("ContractWindowGeometries");
		dialogPositions.remove("");
		i = 0;
		for (auto contractWindow : _contractWindows)
		{
			if (!contractWindow->isVisible())
			{
				continue;
			}
			dialogPositions.setValue("contract" + QString::number(i++), contractWindow->isHidden() ? QRect() : contractWindow->geometry());
		}
		dialogPositions.endGroup();

		dialogPositions.beginGroup("ContractWindowInstruments");
		dialogPositions.remove("");
		i = 0;
		for (auto contractWindow : _contractWindows)
		{
			if (!contractWindow->isVisible())
			{
				continue;
			}
			dialogPositions.setValue("contract" + QString::number(i++), contractWindow->getInstrumentsList());
		}
		dialogPositions.endGroup();

		TradingPageFormMiniManager::getInstance().recordGeometry();

		dialogPositions.beginGroup("VolatilityHisGroups");
		dialogPositions.remove("");
		i = 0;
		for (auto _volatilityHisGroup : _volatilityHisGroups) {
			dialogPositions.setValue("form" + QString::number(i)
				, _volatilityHisGroup->isHidden() ? QRect() : _volatilityHisGroup->geometry());
			dialogPositions.setValue("layout" + QString::number(i++)
				, _volatilityHisGroup->getLayoutData());
		}
		dialogPositions.endGroup();


	}
}

void OptionMMClient::onRecoverPositions()
{
	QSettings dialogPositions(CONFIG_FILE_PATH, QSettings::IniFormat);
	dialogPositions.beginGroup("Geometries");
	QRect geometry = dialogPositions.value("mainwindow").toRect();
	if (geometry == QRect())
	{
		hide();
	}
	else
	{
		setGeometry(geometry);
		show();
	}

	geometry = dialogPositions.value("instrumentviewer").toRect();
	if (geometry == QRect() && _instrumentViewer && !_instrumentViewer->isHidden())
	{
		_instrumentViewer->hide();
	}
	else if (geometry != QRect())
	{
		onViewerClicked();
		_instrumentViewer->setGeometry(geometry);
	}

	geometry = dialogPositions.value("tradelist").toRect();
	if (geometry == QRect() && _tradeListForm && !_tradeListForm->isHidden())
	{
		_tradeListForm->hide();
	}
	else if (geometry != QRect())
	{
		onTradeListClicked();
		_tradeListForm->setGeometry(geometry);
	}

	geometry = dialogPositions.value("orderlist").toRect();
	if (geometry == QRect() && _orderListForm && !_orderListForm->isHidden())
	{
		_orderListForm->hide();
	}
	else if (geometry != QRect())
	{
		onOrderListClicked();
		_orderListForm->setGeometry(geometry);
	}
 
	geometry = dialogPositions.value("quotelist").toRect();
	if (geometry == QRect() && _quoteListForm && !_quoteListForm->isHidden())
	{
		_quoteListForm->hide();
	}
	else if (geometry != QRect())
	{
		onQuoteListClicked();
		_quoteListForm->setGeometry(geometry);
	}

	geometry = dialogPositions.value("execlist").toRect();
	if (geometry == QRect() && _execListForm && !_execListForm->isHidden())
	{
		_execListForm->hide();
	}
	else if (geometry != QRect())
	{
		onExecListClicked();
		_execListForm->setGeometry(geometry);
	}

	geometry = dialogPositions.value("riskform").toRect();
	if (geometry == QRect() && _riskForm && !_riskForm->isHidden())
	{
		_riskForm->hide();
	}
	else if (geometry != QRect())
	{
		onRiskClicked();
		_riskForm->setGeometry(geometry);
	}

	geometry = dialogPositions.value("strategyform").toRect();
	if (geometry == QRect() && !StrategyForm::getInstance().isHidden())
	{
		StrategyForm::getInstance().hide();
	}
	else if (geometry != QRect())
	{
		onStrategyManagerActionClicked();
		StrategyForm::getInstance().setGeometry(geometry);
	}

	geometry = dialogPositions.value("stopbutton").toRect();
	if (geometry == QRect() && _stopButton && !_stopButton->isHidden())
	{
		_stopButton->hide();
	}
	else if (geometry != QRect())
	{
		onStopClicked();
		_stopButton->setGeometry(geometry);
	}

	geometry = dialogPositions.value("quoterequestwindow").toRect();
	if (geometry == QRect() && _quoteRequestWindow && !_quoteRequestWindow->isHidden())
	{
		_quoteRequestWindow->hide();
	}
	else if (geometry != QRect())
	{
		onQuoteRequestWindowClicked();
		_quoteRequestWindow->setGeometry(geometry);
	}

	geometry = dialogPositions.value("abnormalnoticewindow").toRect();
	if (geometry == QRect() && !AbnormalNoticeWindow::getInstance().isHidden())
	{
		AbnormalNoticeWindow::getInstance().hide();
	}
	else if (geometry != QRect())
	{
		onAbnormalNoticeWindowClicked();
		AbnormalNoticeWindow::getInstance().setGeometry(geometry);
	}

	geometry = dialogPositions.value("expiryparametersetting").toRect();
	if (geometry == QRect() && !ExpiryParameterSetting::getInstance().isHidden())
	{
		ExpiryParameterSetting::getInstance().hide();
	}
	else if (geometry != QRect())
	{
		onExpirySettingClicked();
		ExpiryParameterSetting::getInstance().setGeometry(geometry);
	}

	geometry = dialogPositions.value("statisticwindow").toRect();
	if (geometry == QRect() && !ObligationStaterDialog::getInstance().isHidden())
	{
		ObligationStaterDialog::getInstance().hide();
	}
	else if (geometry != QRect())
	{
		onStatisticWindowClicked();
		ObligationStaterDialog::getInstance().setGeometry(geometry);
	}

	geometry = dialogPositions.value("lighteningorderpanel").toRect();
	if (geometry == QRect() && !LighteningOrderPanel::getInstance().isHidden())
	{
		LighteningOrderPanel::getInstance().hide();
	}
	else if (geometry != QRect())
	{
		onLighteningOrderPanelClicked();
		LighteningOrderPanel::getInstance().setGeometry(geometry);
	}

	dialogPositions.endGroup();

	dialogPositions.beginGroup("TradingPageGeometries");
	int i = 0;
	for (auto tradingPage : _tradingPages)
	{
		geometry = dialogPositions.value("page" + QString::number(i/*++*/)).toRect();
		QByteArray splitter_data = dialogPositions.value("page_splitter" + QString::number(i++)).toByteArray();
		if (geometry == QRect() && !tradingPage->isHidden())
		{
			tradingPage->hide();
		}
		else if (geometry != QRect())
		{
			tradingPage->setGeometry(geometry);
			if (!splitter_data.isEmpty())
			{
				tradingPage->splitter()->restoreState(splitter_data);
			}
			tradingPage->show();
			tradingPage->activateWindow();
		}
	}
	while (i < dialogPositions.childKeys().size())
	{
		geometry = dialogPositions.value("page" + QString::number(i/*++*/)).toRect();
		QByteArray splitter_data = dialogPositions.value("page_splitter" + QString::number(i++)).toByteArray();
		if (geometry != QRect())
		{
			TradingPageForm* tradingPage = new TradingPageForm();
			tradingPage->initialize();
			_tradingPages.push_back(tradingPage);
			tradingPage->setGeometry(geometry);
			if (!splitter_data.isEmpty())
			{
				tradingPage->splitter()->restoreState(splitter_data);
			}
			tradingPage->show();
			tradingPage->activateWindow();
		}
	}
	dialogPositions.endGroup();

	dialogPositions.beginGroup("VolatilityFormGeometries");
	i = 0;
	for (auto volatilityForm : _volatilityForms)
	{
		geometry = dialogPositions.value("form" + QString::number(i++)).toRect();
		if (geometry == QRect() && !volatilityForm->isHidden())
		{
			volatilityForm->hide();
		}
		else if (geometry != QRect())
		{
			volatilityForm->setGeometry(geometry);
			volatilityForm->show();
			volatilityForm->activateWindow();
		}
	}
	while (i < dialogPositions.childKeys().size())
	{
		geometry = dialogPositions.value("form" + QString::number(i++)).toRect();
		if (geometry != QRect())
		{
			auto volatilityForm = new VolatilityManagerPlus();
			_volatilityForms.push_back(volatilityForm);
			volatilityForm->setGeometry(geometry);
			volatilityForm->show();
			volatilityForm->activateWindow();
		}
	}
	dialogPositions.endGroup();

	dialogPositions.beginGroup("VolatilityFormUnderlyings");
	i = 0;
	for (auto volatilityForm : _volatilityForms)
	{
		auto underlying = dialogPositions.value("volatility" + QString::number(i++)).toString();
		if (underlying != "")
		{
			volatilityForm->setUnderlying(underlying);
		}
	}
	dialogPositions.endGroup();


	dialogPositions.beginGroup("VolatilityFormShowBackups");
	i = 0;
	for (auto volatilityForm : _volatilityForms)
	{
		auto isShowBackup = dialogPositions.value("volatility" + QString::number(i++)).toBool();
		volatilityForm->setShowBackup(isShowBackup);
	}
	dialogPositions.endGroup();


	dialogPositions.beginGroup("TradingControlGeometries");
	i = 0;
	for (auto tradingControl : _tradingControls)
	{
		geometry = dialogPositions.value("control" + QString::number(i++)).toRect();
		if (geometry == QRect() && !tradingControl->isHidden())
		{
			tradingControl->hide();
		}
		else if (geometry != QRect())
		{
			tradingControl->setGeometry(geometry);
			tradingControl->show();
			tradingControl->activateWindow();
		}
	}
	while (i < dialogPositions.childKeys().size())
	{
		geometry = dialogPositions.value("control" + QString::number(i++)).toRect();
		if (geometry != QRect())
		{
			auto tradingControl = new TradingControl();
			_tradingControls.push_back(tradingControl);
			tradingControl->setGeometry(geometry);
			tradingControl->show();
			tradingControl->activateWindow();
		}
	}
	dialogPositions.endGroup();

	dialogPositions.beginGroup("ContractWindowGeometries");
	i = 0;
	for (auto contractWindow : _contractWindows)
	{
		geometry = dialogPositions.value("contract" + QString::number(i++)).toRect();
		if (geometry == QRect() && !contractWindow->isHidden())
		{
			contractWindow->hide();
		}
		else if (geometry != QRect())
		{
			contractWindow->setGeometry(geometry);
			contractWindow->show();
			contractWindow->activateWindow();
		}
	}
	while (i < dialogPositions.childKeys().size())
	{
		geometry = dialogPositions.value("contract" + QString::number(i++)).toRect();
		if (geometry != QRect())
		{
			auto contractWindow = new ContractWindow();
			_contractWindows.push_back(contractWindow);
			contractWindow->setGeometry(geometry);
			contractWindow->show();
			contractWindow->activateWindow();
		}
	}
	dialogPositions.endGroup();

	dialogPositions.beginGroup("ContractWindowInstruments");
	i = 0;
	for (auto contractWindow : _contractWindows)
	{
		auto instrumentList = dialogPositions.value("contract" + QString::number(i++)).toString();
		if (instrumentList != "")
		{
			contractWindow->setInstrumentsList(instrumentList);
		}
	}
	dialogPositions.endGroup();

	dialogPositions.beginGroup("VolatilityHisGroups");
	i = 0;
	QVariant layoutdata;
	for (auto _volatilityHisGroup : _volatilityHisGroups)
	{
		geometry = dialogPositions.value("form" + QString::number(i)).toRect();
		layoutdata = dialogPositions.value("layout" + QString::number(i++));
		if (geometry == QRect() && !_volatilityHisGroup->isHidden())
		{
			_volatilityHisGroup->hide();
		}
		else if (geometry != QRect())
		{
			_volatilityHisGroup->setGeometry(geometry);
			_volatilityHisGroup->restoreLayout(layoutdata);
			_volatilityHisGroup->show();
			_volatilityHisGroup->activateWindow();
		}
	}
	while (i < dialogPositions.childKeys().size())
	{
		geometry = dialogPositions.value("form" + QString::number(i)).toRect();
		layoutdata = dialogPositions.value("layout" + QString::number(i++));
		if (geometry != QRect())
		{
			auto volatilityHis = new VolatilityHisGroup();
			_volatilityHisGroups << volatilityHis;
			volatilityHis->setGeometry(geometry);
			volatilityHis->restoreLayout(layoutdata);
			volatilityHis->setAttribute(Qt::WA_DeleteOnClose);
			volatilityHis->show();
			volatilityHis->activateWindow();
			connect(volatilityHis, &QObject::destroyed, [=]() {
				_volatilityHisGroups.removeOne(volatilityHis);
			});
		}
	}
	dialogPositions.endGroup();


}

void OptionMMClient::onOrderPanelClicked()
{
	OrderPanel &orderPanel = OrderPanel::getInstance();
	if (orderPanel.isMinimized())
	{
		orderPanel.showNormal();
	}
	orderPanel.show();
	orderPanel.activateWindow();
	orderPanel.raise();
}

void OptionMMClient::onContractWindowClicked()
{
	auto contractWindow = new ContractWindow();
	_contractWindows.push_back(contractWindow);
	contractWindow->show();
	contractWindow->activateWindow();
}

void OptionMMClient::doClose()
{
	ObligationStaterDialog::getInstance().close();
	ExpiryParameterSetting::getInstance().close();
	AbnormalNoticeWindow::getInstance().close();
	OrderPanel::getInstance().close();
	LighteningOrderPanel::getInstance().close();

	if (_instrumentViewer) _instrumentViewer->close();
	if (_tradeListForm) _tradeListForm->close();
	if (_orderListForm) _orderListForm->close();
	if (_quoteListForm) _quoteListForm->close();	
	if (_execListForm) _execListForm->close();
	if (_riskForm) _riskForm->close();
	if (_stopButton) _stopButton->close();
	if (_quoteRequestWindow) _quoteRequestWindow->close();

	for (auto tradingPage : _tradingPages)
	{
		if (tradingPage) tradingPage->close();
	}
	for (auto tradingControl : _tradingControls)
	{
		if (tradingControl) tradingControl->close();
	}
	for (auto volatilityForm : _volatilityForms)
	{
		if (volatilityForm) volatilityForm->close();
	}
	for (auto contractWindow : _contractWindows)
	{
		if (contractWindow) contractWindow->close();
	}
	for (auto pDialog : _openedDialogs)
	{
		if (pDialog) pDialog->close();
	}
	for (auto _volatilityHisGroup : _volatilityHisGroups)
	{
		if (_volatilityHisGroup) _volatilityHisGroup->close();
	}

	StrategyForm::getInstance().close();
	AbnormalNoticeDataModel::getInstance().cleanupWindows();
	TradingPageFormMiniManager::getInstance().cleanupWindows();
	StrategyDataModel::getInstance().cleanupWindows();

	LoginService::getInstance().logOut();
}

void OptionMMClient::closeEvent(QCloseEvent *event)
{
	QMessageBox messageBox;
	//messageBox.setIcon(QMessageBox::Question);
	messageBox.setWindowTitle("Close Confirmation");
	messageBox.setText("Exit Application?");
	messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
	messageBox.setDefaultButton(QMessageBox::No);
	//auto retValue = QMessageBox::question(0, "OptionMMClient", "Exiting Application?");
	event->ignore();
	if (messageBox.exec() == QMessageBox::Yes)
	{
		doClose();
		//event->accept();
		return QMainWindow::closeEvent(event);
	}
}

void OptionMMClient::onZeroCouponYieldCurveClicked()
{
	auto zeroCouponYieldCurvesDialog = new ZeroCouponYieldCurvesDialog(this);
	zeroCouponYieldCurvesDialog->show();
	_openedDialogs.push_back(zeroCouponYieldCurvesDialog);
}

void OptionMMClient::onSoundModeSwitchClicked()
{
	auto soundSetDialog = new SoundSetDialog(this);
	soundSetDialog->exec();
}

void OptionMMClient::onAutoTimingStopSwitchClicked()
{
	auto timeStopDialog = new AutoTimingStopSwitchDialog(this);
	timeStopDialog->exec();
}

void OptionMMClient::onAutoPositionCheckClicked()
{
	if (auto portfolios = PortfolioDataModel::getInstance().data();
		portfolios.size() == 0)
	{
		QMessageBox::information(0, "Position Check", "没有有效portfolio!", QMessageBox::Ok);
		return;
	}

	auto& riskModel = RiskSourceModel::getInstance();
	auto& instruments = InstrumentDataModel::getInstance().data();
	QString result = "";
	struct UpdatePositionData
	{
		QString instrumentId;
		int volume;
	};
	QVector<UpdatePositionData> updatePositionDatas;
	for (auto pIns : instruments)
	{
		auto& risk = riskModel.getRiskByInstrumentId(pIns->instrumentId);
		int riskNetPosition = 0;
		if (risk.instrumentId == pIns->instrumentId)
		{
			riskNetPosition = risk.longPosition - risk.shortPosition;
		}
		if (pIns)
		{
			auto instrumentNetPosition = pIns->longPosition - pIns->shortPosition;
			if (instrumentNetPosition != riskNetPosition)
			{
				result += pIns->instrumentId + ": " + QString::number(instrumentNetPosition - riskNetPosition) + "\n";
				UpdatePositionData newData{ pIns->instrumentId, instrumentNetPosition - riskNetPosition };
				updatePositionDatas.push_back(newData);
			}
		}
		else if (riskNetPosition)
		{
			result += risk.instrumentId + ": " + QString::number(-riskNetPosition) + "\n";
			UpdatePositionData newData{ risk.instrumentId, -riskNetPosition };
			updatePositionDatas.push_back(newData);
		}
	}
	if (result == "")
	{
		QMessageBox::information(0, "Position Check", "持仓无误!", QMessageBox::Ok);
	}
	else
	{
		auto box = new QMessageBox(QMessageBox::Warning, "Position Check", "需要补持仓:\n" + result, QMessageBox::Ok);
		if (box->exec() == QMessageBox::Ok)
		{
			QApplication::clipboard()->setText(result);
			auto updatePositionDialog = new UpdatePositionDialog(this);
			auto& instruments = InstrumentDataModel::getInstance();
			for (auto& data : updatePositionDatas)
			{
				auto instrument = instruments.getInstrumentById(data.instrumentId);
				if (instrument)
				{
					updatePositionDialog->addUpdatePosition(data.instrumentId, data.volume, instrument->theoreticalPrice);
				}
				else
				{
					updatePositionDialog->addUpdatePosition(data.instrumentId, data.volume);
				}
			}
			updatePositionDialog->show();
			_openedDialogs.push_back(updatePositionDialog);
		}
	}
}

void OptionMMClient::onUpdatePositionClicked()
{
	auto updatePositionDialog = new UpdatePositionDialog();
	updatePositionDialog->show();
	_openedDialogs.push_back(updatePositionDialog);
}

void OptionMMClient::onAbnormalNoticeWindowClicked()
{
	auto& abnormalNoticeWindow = AbnormalNoticeWindow::getInstance();
	if (abnormalNoticeWindow.isMinimized())
	{
		abnormalNoticeWindow.showNormal();
	}
	abnormalNoticeWindow.show();
	abnormalNoticeWindow.activateWindow();
	abnormalNoticeWindow.raise();
}

void OptionMMClient::onExpirySettingClicked()
{
	auto& expirySetting = ExpiryParameterSetting::getInstance();
	if (expirySetting.isMinimized())
	{
		expirySetting.showNormal();
	}
	expirySetting.show();
	expirySetting.activateWindow();
	expirySetting.raise();
}

void OptionMMClient::onStatisticWindowClicked()
{
	auto& obligationStater = ObligationStaterDialog::getInstance();
	if (obligationStater.isMinimized())
	{
		obligationStater.showNormal();
	}
	obligationStater.show();
	obligationStater.activateWindow();
	obligationStater.raise();
}

void OptionMMClient::onBatchExecWindowClicked()
{
	auto batchExecWindow = new BatchExecWindow(this);
	batchExecWindow->show();
	_openedDialogs.push_back(batchExecWindow);
}

void OptionMMClient::onRiskMatrixClicked()
{
	auto riskMatrix = new RiskMatrix(this);
	riskMatrix->show();
	_openedDialogs.push_back(riskMatrix);
}

void OptionMMClient::onLighteningOrderPanelClicked()
{
	auto& lighteningOrderPanel = LighteningOrderPanel::getInstance();
	if (lighteningOrderPanel.isMinimized())
	{
		lighteningOrderPanel.showNormal();
	}
	lighteningOrderPanel.show();
	lighteningOrderPanel.activateWindow();
	lighteningOrderPanel.raise();
}

void OptionMMClient::doOutputLog()
{
	outputClientMMLog();
}

void OptionMMClient::onBatchOrder() {

// 	BatchOrderPad &batchOrderPad = BatchOrderPad::getInstance();
// 	if (batchOrderPad.isMinimized())
// 	{
// 		batchOrderPad.showNormal();
// 	}
// 	batchOrderPad.show();
// 	batchOrderPad.activateWindow();
// 	batchOrderPad.raise();
	
} 