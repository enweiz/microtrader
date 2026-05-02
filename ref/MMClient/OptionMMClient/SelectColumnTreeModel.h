#pragma once
#include "ui_SelectColumn.h"
#include <QWidget>
#include <QListWidget>
#include <qtreeview.h>

class SelectColumnTreeModel : public QWidget
{
	Q_OBJECT

public:
	SelectColumnTreeModel(QTreeView* treeparent, QWidget *parent);
	~SelectColumnTreeModel();

	bool insertListWidget(int index, QString description);

private slots :
	void okapply();
	void cancel();
	void selcetAll();
	void selectNone();

private:
	void getCheckedState();

private:
	Ui::SelectColumn ui;
	QTreeView* m_treeparent;
};
