#pragma once

#include <QWidget>
#include <QPushButton>
#include <QGridLayout>
#include <QCheckBox>
#include "ui_RiskForm.h"
#include "RiskSourceTreeView.h"
#include "FramelessDialog.h"

enum class RiskSourceActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS,
	//COLORS,
};
class RiskSourceForm : public FramelessDialog
{
	Q_OBJECT

public:
	RiskSourceForm(QWidget *parent = Q_NULLPTR);
	virtual ~RiskSourceForm() = default;

	QVector<QAction*> _actionVector;
	QPushButton *_actionButton = nullptr;
	QPushButton *_resetButton = nullptr;
	QCheckBox *_zeroFilterCheckBox = nullptr;

	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns",
		//"Colors",
	};

private:
	void createTable();
	void createActionPushButton();
	void createResetPushButton();
	void createGridGroupBox();

private:
	RiskSourceTreeView *_treeView;

	Ui::RiskForm ui;
};
