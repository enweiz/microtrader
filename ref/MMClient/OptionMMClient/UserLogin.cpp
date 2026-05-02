#include "UserLogin.h"
#include "MessageService.h"

#include <QFormLayout>
#include <QLabel>
#include <QTextStream>
#include <QRegExpValidator>
#include <QApplication>
#include <QtGui/QFont>
#include <QLabel>

using namespace std;

UserLogin::UserLogin(QString& username, QString& password, QWidget *parent) : QDialog(parent), _username(username), _password(password)
{
	auto form = new QFormLayout();
	auto loginInfo = new QLabel("Option Market Making System\n");
	QFont f = QFont();
	f.setPointSize(12);
	f.setBold(true);
	loginInfo->setFont(f);
	_usernameEdit = new QLineEdit(username);
	_passwordEdit = new QLineEdit(password);
	QRegExp rx("[a-zA-Z0-9][a-zA-Z0-9.-]+$");
	QValidator *vali = new QRegExpValidator(rx, _passwordEdit);
	_passwordEdit->setValidator(vali);
	_passwordEdit->setMaxLength(16);
	_passwordEdit->setEchoMode(QLineEdit::EchoMode::Password);
	_buttonbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);

	form->addRow(loginInfo);
	form->addRow("User name:", _usernameEdit);
	form->addRow("Password:", _passwordEdit);
	form->addRow(_buttonbox);

	setLayout(form);
	setWindowTitle("Login...");
	adjustSize();

	QObject::connect(_buttonbox, SIGNAL(accepted()), this, SLOT(onAccepted()));
	QObject::connect(_buttonbox, SIGNAL(rejected()), this, SLOT(reject()));
}

void UserLogin::onAccepted()
{
	_username = _usernameEdit->text();
	_password = _passwordEdit->text();
	accept();
}