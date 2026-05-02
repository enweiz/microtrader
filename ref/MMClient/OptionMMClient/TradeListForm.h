#pragma once

#include <QWidget>
#include <QDate>
#include <QPushButton>

#include "ui_TradeListForm.h"
#include "TradeListTableView.h"
#include "FramelessDialog.h"

enum class TradeListActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS
};

class TradeListForm : public FramelessDialog
{
	Q_OBJECT

public:
	TradeListForm(QWidget *parent = Q_NULLPTR);
	virtual ~TradeListForm() = default;

private:
	Ui::TradeListForm ui;

	void createTable();
	void createActionPushButton();
	void createGridGroupBox();

	TradeListTableView *_tableView;

	QPushButton *_actionButton;
	QVector<QAction*> _actionVector;

	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns"
	};
};
