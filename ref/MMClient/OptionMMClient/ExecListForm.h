#pragma once

#include <QDate>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>

#include "OrderListTableView.h"
#include "FramelessDialog.h"

enum class ExecListActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS
};

class ExecListTableView : public ResizableTableView
{
	Q_OBJECT

public:
	ExecListTableView(QWidget *parent = Q_NULLPTR);
	virtual ~ExecListTableView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();

protected:
	void keyPressEvent(QKeyEvent *event_) override;
};

class ExecListForm : public FramelessDialog
{
	Q_OBJECT

public:
	ExecListForm(QWidget *parent = Q_NULLPTR);
	virtual ~ExecListForm() = default;

private:
	void createTable();
	void createActionPushButton();
	void createGridGroupBox();

	ExecListTableView *_tableView = Q_NULLPTR;

	QPushButton *_actionButton = Q_NULLPTR;
	QVector<QAction*> _actionVector;

	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns"
	};
};