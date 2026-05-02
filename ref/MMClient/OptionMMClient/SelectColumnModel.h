#pragma once
#include "ui_SelectColumn.h"
#include <QWidget>
#include <QListWidget>
#include <qtableview.h>

class SelectColumnModel : public QWidget
{
	Q_OBJECT

public:
	SelectColumnModel(QTableView* tableparent, QWidget *parent);
	virtual ~SelectColumnModel() = default;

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
	QTableView* m_tableparent;
};
