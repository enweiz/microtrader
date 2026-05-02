#pragma once
#include "MessageService.h"

#include <QDialog>
#include <QHeaderView>
#include <QTableView>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/TextMessage.h>
#include <cms/BytesMessage.h>
#include <cms/MapMessage.h>
#include <cms/ExceptionListener.h>
#include <cms/MessageListener.h>

class NotificationDialog : public QDialog
{
	Q_OBJECT

public:
	NotificationDialog(QWidget *parent = Q_NULLPTR);
	~NotificationDialog() {};

private:
	void createTable();

	QTableView *_tableView;
};
