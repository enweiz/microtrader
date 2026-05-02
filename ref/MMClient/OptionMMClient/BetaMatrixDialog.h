#pragma once

#include <QDialog>
#include "ui_BetaMatrixDialog.h"
#include "LocalLinearModelMatrixTableModel.h"

class BetaMatrixDialog : public QDialog
{
	Q_OBJECT

public:
	BetaMatrixDialog(QWidget *parent = Q_NULLPTR);
	~BetaMatrixDialog();

	void setData(QMap<double, FittingParameters> parameters_);

private:
	Ui::BetaMatrixDialog ui;
	LocalLinearModelMatrixTableModel* _model = Q_NULLPTR;
};
