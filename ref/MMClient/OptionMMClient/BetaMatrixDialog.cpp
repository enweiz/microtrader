#include "BetaMatrixDialog.h"

BetaMatrixDialog::BetaMatrixDialog(QWidget *parent)
	: QDialog(parent)
{
	ui.setupUi(this);
	_model = new LocalLinearModelMatrixTableModel(this);
	ui.tableView->setModel(_model);
}

BetaMatrixDialog::~BetaMatrixDialog()
{
}

void BetaMatrixDialog::setData(QMap<double, FittingParameters> parameters_)
{
	_model->setData(parameters_);
}
