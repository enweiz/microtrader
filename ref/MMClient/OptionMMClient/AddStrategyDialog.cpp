#include "AddStrategyDialog.h"
#include "MessageService.h"
#include "StrategyDataModel.h"
#include "PortfolioDataModel.h"
#include <QTextStream>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardItemModel>
#include <QCheckBox>

AddStrategyDialog::AddStrategyDialog(QWidget *parent)
	: QDialog(parent)
{
	setupUi(this);
	priceSuggestorComboBox->addItems(PriceSuggestorText.values());
	priceSuggestorComboBox->removeItem(priceSuggestorComboBox->findText("SUGGESTOR_UNINITIALIZED"));
	priceSuggestorComboBox->removeItem(priceSuggestorComboBox->findText("UNKNOWN_SUGGESTOR"));
	QStringList portfolioNames;
	for(auto portfolio : PortfolioDataModel::getInstance().data())
	{
		portfolioNames << portfolio.portfolioName;
	}
	QStringList strategyTypes;
	for (auto strategyType : StrategyTypeIdText.values())
	{
		strategyTypes << strategyType;
	}
	portfolioComboBox->addItems(portfolioNames);
	strategyTypeComboBox->addItems(strategyTypes);
	strategyTypeComboBox->removeItem(strategyTypeComboBox->findText("UNINITIALIZED"));
	for (int level = 0; level < MAX_LEVEL; ++level) levelComboBox->addItem(QString::number(level));
	connect(buttonBox, &QDialogButtonBox::accepted, this, &AddStrategyDialog::accept);
	connect(buttonBox, &QDialogButtonBox::rejected, this, &AddStrategyDialog::reject);
	connect(isQuotingStrategyCheckBox, &QCheckBox::stateChanged, this, &AddStrategyDialog::toggleQoutingSuggestors);
	isQuotingStrategyCheckBox->setCheckState(Qt::Checked);
}

void AddStrategyDialog::accept()
{
	auto portfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(portfolioComboBox->currentText());
	StrategyDataModel::getInstance().addStrategy(StrategyTypeIdText.key(strategyTypeComboBox->currentText()),
		PriceSuggestorText.key(priceSuggestorComboBox->currentText()),
		StrategyStatus::STOPPED, true, "", "", levelComboBox->currentIndex(), portfolioId, isQuotingStrategyCheckBox->isChecked(), useQuoteCheckBox->isChecked(), isQuoteDeleteRequiredCheckBox->isChecked());
	QDialog::accept();

}

void AddStrategyDialog::toggleQoutingSuggestors(int state_)
{
	QStandardItemModel* model = qobject_cast<QStandardItemModel*>(priceSuggestorComboBox->model());
	switch (state_)
	{
	case Qt::Checked:
		model->item(0)->setFlags(model->item(0)->flags() & ~Qt::ItemIsEnabled);
		for (int i = 1; i < model->rowCount(); ++i)
		{
			model->item(i)->setFlags(model->item(i)->flags() | Qt::ItemIsEnabled);
		}
		priceSuggestorComboBox->setCurrentIndex(1);
		break;
	case Qt::Unchecked:
		model->item(0)->setFlags(model->item(0)->flags() | Qt::ItemIsEnabled);
		for (int i = 1; i < model->rowCount(); ++i)
		{
			model->item(i)->setFlags(model->item(i)->flags() & ~Qt::ItemIsEnabled);
		}
		priceSuggestorComboBox->setCurrentIndex(0);
		break;
	default:
		break;
	}
}