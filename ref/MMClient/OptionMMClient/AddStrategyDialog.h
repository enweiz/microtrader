#pragma once

#include <QDialog>
#include "ui_AddStrategyDialog.h"

class AddStrategyDialog : public QDialog, public Ui::AddStrategyDialog
{
	Q_OBJECT

public:
	AddStrategyDialog(QWidget *parent = Q_NULLPTR);
	virtual ~AddStrategyDialog() = default;

public slots:
	void accept() override;

private slots:
	void toggleQoutingSuggestors(int);
};
