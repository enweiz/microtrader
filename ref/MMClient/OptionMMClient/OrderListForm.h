#pragma once

#include <QWidget>
#include <QDate>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>

#include "ui_OrderListForm.h"
#include "OrderListTableView.h"
#include "FramelessDialog.h"

enum class OrderListActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS
};
class OrderListForm : public FramelessDialog
{
	Q_OBJECT

public:
	OrderListForm(QWidget *parent = Q_NULLPTR);
	virtual ~OrderListForm() = default;

private:
	Ui::OrderListForm ui;

	void createTable();
	void createActionPushButton();
	void createGridGroupBox();
	void createFilterTerminatedOrderCheckBox();
	void createDelteCountLabel();

	OrderListTableView *_tableView = Q_NULLPTR;

	QPushButton *_actionButton = Q_NULLPTR;
	QLabel *_filterTerminatedOrderLabel = Q_NULLPTR;
	QCheckBox *_filterTerminatedOrderCheckBox = Q_NULLPTR;
	QLabel *_deleteCountNameLabel = Q_NULLPTR;
	QLabel *_deleteCountLabel = Q_NULLPTR;
	QVector<QAction*> _actionVector;


	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns"
	};

public slots:
	void onDeleteCountUpdate(int deleteCount_);
};
