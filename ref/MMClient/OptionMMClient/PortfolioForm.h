#pragma once

#include <QDialog>
#include <QDate>
#include <QPushButton>
#include <QTableView>

#include "ui_PortfolioForm.h"

enum class PortfolioActionIndex
{
	ADD_PORTFOLIO
};
class PortfolioForm : public QDialog, public Ui::PortfolioForm
{
	Q_OBJECT

public:
	PortfolioForm(QWidget *parent = Q_NULLPTR);
	virtual ~PortfolioForm() = default;

private:
	void createTable();
	void createActionPushButton();
	void createGridGroupBox();

	QTableView *_tableView;

	QPushButton *_actionButton;
	QVector<QAction*> _actionVector;

	QVector<QString> _actionNames
	{
		"Add New Portfolio"
	};
};
