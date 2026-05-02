#include "SummariesModel.h"
#include <QCheckBox>
#include <QSettings>

SummariesModel::SummariesModel(QByteArray* summariesArray, QTableView* tableparent, QWidget *parent)
	: QWidget(parent)
{
	m_tableparent = tableparent;
	m_summariesArray = summariesArray;
	ui.setupUi(this);
	connect(ui.OkButton, SIGNAL(clicked()), this, SLOT(okapply()));
	connect(ui.CancelButton, SIGNAL(clicked()), this, SLOT(cancel()));
}

SummariesModel::~SummariesModel()
{
}

void SummariesModel::okapply()
{
	getCheckedState();
	hide();
}

void SummariesModel::cancel()
{
	hide();
}

bool SummariesModel::insertListWidget(int index, QString description, char flag)
{
	QListWidgetItem * item = new QListWidgetItem();
	QCheckBox * box = new QCheckBox(description);
	if ('1' == flag)
	{
		box->setChecked(true);
	}
	else
	{
		box->setChecked(false);
	}
	
	ui.listWidget->addItem(item);
	ui.listWidget->setItemWidget(item, box);
	return true;
}

void SummariesModel::getCheckedState()
{
	int count = ui.listWidget->count();
	bool isChecked = true;
	m_summariesArray->clear();

	for (int i = 0; i <count; i++)
	{
		QListWidgetItem * item = ui.listWidget->item(i);
		QWidget * widget = ui.listWidget->itemWidget(item);
		QCheckBox * box = (QCheckBox*)widget;
		QString text = box->text();
		isChecked = box->isChecked();
		m_summariesArray->append(isChecked ? '1' : '0');
	}
}
