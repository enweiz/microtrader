#pragma once

#include <QtWidgets/QMainWindow>
#include <QCloseEvent>
#include "ui_RiskControlClient.h"

#include "LimitDialog.h"
#include "NotificationDialog.h"
#include "RiskSourceForm.h"

class RiskControlClient : public QMainWindow
{
	Q_OBJECT

public:
	RiskControlClient(QWidget *parent = Q_NULLPTR);
	~RiskControlClient();

	void closeEvent(QCloseEvent *event);

private:
	Ui::RiskControlClientClass ui;
	NotificationDialog* _notificationDialog = Q_NULLPTR;
	RiskSourceForm* _riskForm = Q_NULLPTR;

private slots:
	void onLimitClicked();
	void onNotificationClicked();
	void onInformationClicked();
};
