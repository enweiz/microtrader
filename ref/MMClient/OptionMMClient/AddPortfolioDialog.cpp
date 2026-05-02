#include "AddPortfolioDialog.h"
#include "MessageService.h"
#include "PortfolioDataModel.h"

#include <QTextStream>

AddPortfolioDialog::AddPortfolioDialog(QWidget *parent)
	: QDialog(parent)
{
	setupUi(this);
	connect(buttonBox, &QDialogButtonBox::accepted, this, &AddPortfolioDialog::accept);
	connect(buttonBox, &QDialogButtonBox::rejected, this, &AddPortfolioDialog::reject);
}

AddPortfolioDialog::~AddPortfolioDialog()
{
}

void AddPortfolioDialog::accept()
{
	PortfolioDataModel::getInstance().addPortfolio(nameLineEdit->text());
	QDialog::accept();
}