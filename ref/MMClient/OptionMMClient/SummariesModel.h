#pragma once
#include "Ui_SummariesForm.h"
#include <QWidget>
#include <QListWidget>
#include <qtableview.h>

class SummariesModel : public QWidget
{
	Q_OBJECT

public:
	SummariesModel(QByteArray* summariesArray, QTableView* tableparent, QWidget *parent);
	~SummariesModel();

	bool insertListWidget(int index, QString description, char flag);

private slots :
	void okapply();
	void cancel();

private:
	void getCheckedState();

private:
	Ui::SummariesForm ui;
	QTableView* m_tableparent;
	QByteArray* m_summariesArray;
};
