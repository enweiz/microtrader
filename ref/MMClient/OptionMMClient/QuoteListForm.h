#pragma once 

#include <QWidget>
#include <QDate>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>

#include "ui_OrderListForm.h"
#include "QuoteListTableView.h"
#include "FramelessDialog.h"

enum class QuoteListActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS
};
class QuoteListForm : public FramelessDialog
{
	Q_OBJECT

public:
	QuoteListForm(QWidget *parent = Q_NULLPTR);
	virtual ~QuoteListForm() = default;

private:
	Ui::OrderListForm ui;

	void createTable();
	void createActionPushButton();
	void createGridGroupBox();
	void createFilterTerminatedOrderCheckBox();

	QuoteListTableView *_tableView = Q_NULLPTR;

	QPushButton *_actionButton = Q_NULLPTR;
	QLabel *_filterTerminatedOrderLabel = Q_NULLPTR;
	QCheckBox *_filterTerminatedOrderCheckBox = Q_NULLPTR;
	QVector<QAction*> _actionVector;


	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns"
	};

};
