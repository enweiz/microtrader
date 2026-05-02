#pragma once

#include <QDialog>
#include "ui_AddPortfolioDialog.h"

class AddPortfolioDialog : public QDialog, public Ui::AddPortfolioDialog
{
	Q_OBJECT

public:
	AddPortfolioDialog(QWidget *parent = Q_NULLPTR);
	~AddPortfolioDialog();

public slots:
	void accept() override;
};
