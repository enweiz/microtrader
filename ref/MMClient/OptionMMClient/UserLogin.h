#pragma once

#include <QDialog>
#include <QMessageBox>
#include <QDialogButtonBox>
#include <QLineEdit>

class UserLogin : public QDialog
{
	Q_OBJECT

public:
	UserLogin(QString& username, QString& password, QWidget *parent = Q_NULLPTR);
	virtual ~UserLogin() = default;

private:
	QDialogButtonBox *_buttonbox;
	QLineEdit *_usernameEdit, *_passwordEdit;
	QString &_username, &_password;

private slots:
	void onAccepted();
};