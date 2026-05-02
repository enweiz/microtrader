#include "STOPButton.h"
#include "LoginService.h"

StopButton::StopButton(QWidget *parent) : QDialog(parent)
{
	setupUi(this);
	setWindowFlags(Qt::Dialog | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
	connect(stopButton, &QToolButton::clicked, &LoginService::getInstance(), &LoginService::onEmergencyStop);
}