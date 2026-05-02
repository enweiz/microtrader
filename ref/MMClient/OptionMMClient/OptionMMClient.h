#pragma once

#include <QtWidgets/QMainWindow>

#include "ui_OptionMMClient.h"
#include "DataTypes.h"
#include "OrderListForm.h"
#include "ExecListForm.h"
#include "TradeListForm.h"
#include "TradingPageForm.h"
#include "PortfolioForm.h"
#include "RiskSourceForm.h"
#include "RiskSourceModel.h"
#include "StrategyForm.h"
#include "ResizableTableView.h"
#include "VolatilityCurveDialog.h"
#include "VolatilityManagerPlus.h"
#include "InstrumentViewer.h"
#include "ResizableTreeView.h"
#include "TradingControl.h"
#include "VolatilityHis.h"
#include "ZeroCouponYieldCurves.h"
#include "STOPButton.h"
#include "ContractWindow.h"
#include "QuoteListForm.h" 

class QuoteRequestWindow;
class VolatilityHisGroup;
class OptionMMClient : public QMainWindow
{
	Q_OBJECT

public:
	static OptionMMClient& getInstance()
	{
		static OptionMMClient instance;
		return instance;
	}
	virtual ~OptionMMClient() = default;

	void doClose();
	void closeEvent(QCloseEvent *event);

private slots:
	void onViewerClicked();
	void onTradeListClicked();
	void onOrderListClicked();
	void onExecListClicked();
	void onTradingPageButtonClicked();
	void onPortFolioClicked();
	void onRiskClicked();
	void onVolatilityManagerActionClicked();
	void onStrategyManagerActionClicked();
	void onTradingControlButtonClicked();
	void onVolatility_HisClicked();
	void onZeroCouponYieldCurveClicked();
	void onStopClicked();
	void onRecordPositions();
	void onRecoverPositions();
	void onOrderPanelClicked();
	void onQuoteRequestWindowClicked();
	void onContractWindowClicked();
	void onSoundModeSwitchClicked();
	void onAutoPositionCheckClicked();
	void onUpdatePositionClicked();
	void onAbnormalNoticeWindowClicked();
	void onExpirySettingClicked();
	void onStatisticWindowClicked();
	void onBatchExecWindowClicked();
	void onRiskMatrixClicked();
	void onLighteningOrderPanelClicked();
	void onAutoTimingStopSwitchClicked();
	void onBatchOrder();
	void onVolatilityHisGroupClicked();
	void onQuoteListClicked();
	void onQuotePanelClicked(); 
public slots:
	static void doOutputLog();

private:
	OptionMMClient(QWidget *parent = Q_NULLPTR);
	OptionMMClient(OptionMMClient const& other_) = delete;
	OptionMMClient(OptionMMClient& other_) = delete;
	OptionMMClient& operator=(OptionMMClient const& rhs_) = delete;

	Ui::OptionMMClientClass ui;
	InstrumentViewer* _instrumentViewer = Q_NULLPTR;
	QVector<TradingPageForm*> _tradingPages;
	TradeListForm* _tradeListForm = Q_NULLPTR;
	OrderListForm* _orderListForm = Q_NULLPTR;
	QuoteListForm* _quoteListForm = Q_NULLPTR;
	ExecListForm* _execListForm = Q_NULLPTR;
	RiskSourceForm* _riskForm = Q_NULLPTR;
	QVector<VolatilityManagerPlus*> _volatilityForms;
	QVector<TradingControl*> _tradingControls;
	StopButton* _stopButton = Q_NULLPTR;
	QVector<ContractWindow*> _contractWindows;
	QuoteRequestWindow* _quoteRequestWindow = Q_NULLPTR;

	QList<VolatilityHisGroup*> _volatilityHisGroups;

	QVector<QDialog*> _openedDialogs;
};
