#include "RiskControlClient.h"
#include "LoginService.h"
#include <QMessageBox>

RiskControlClient::RiskControlClient(QWidget *parent)
	: QMainWindow(parent)
{
	ui.setupUi(this);

	connect(ui.limitButton, SIGNAL(clicked()), this, SLOT(onLimitClicked()));
	connect(ui.notificationButton, SIGNAL(clicked()), this, SLOT(onNotificationClicked()));
	connect(ui.infoButton, SIGNAL(clicked()), this, SLOT(onInformationClicked()));
}

RiskControlClient::~RiskControlClient()
{
	LoginService::getInstance().logOut();
}

void RiskControlClient::onLimitClicked()
{
	LimitDialog::getInstance().show();
	LimitDialog::getInstance().activateWindow();
}

void RiskControlClient::onNotificationClicked()
{
	if (_notificationDialog == Q_NULLPTR)
	{
		_notificationDialog = new NotificationDialog(this);
	}
	_notificationDialog->show();
	_notificationDialog->activateWindow();
}

void RiskControlClient::onInformationClicked()
{
	//QMessageBox::about(this, "About POTS Risk Controller Client", "This program is made for risk control.");
	if (!_riskForm)
	{
		_riskForm = new RiskSourceForm();
	}
	_riskForm->show();
	_riskForm->activateWindow();
}

void RiskControlClient::closeEvent(QCloseEvent *event)
{
	event->ignore();
	if (_notificationDialog != Q_NULLPTR) _notificationDialog->close();
	if (_riskForm != Q_NULLPTR) _riskForm->close();
	LimitDialog::getInstance().close();
	event->accept();
}