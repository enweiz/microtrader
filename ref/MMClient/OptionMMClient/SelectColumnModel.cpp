#include "SelectColumnModel.h"
#include "InstrumentDataModel.h"
#include <QCheckBox>

SelectColumnModel::SelectColumnModel(QTableView* tableparent, QWidget *parent)
	: QWidget(parent)
{
	m_tableparent = tableparent;
	ui.setupUi(this);
	connect(ui.okApply, SIGNAL(clicked()), this, SLOT(okapply()));
	connect(ui.cancel, SIGNAL(clicked()), this, SLOT(cancel()));
	connect(ui.selectAll, SIGNAL(clicked()), this, SLOT(selcetAll()));
	connect(ui.selectnone, SIGNAL(clicked()), this, SLOT(selectNone()));
}

void SelectColumnModel::okapply()
{
	getCheckedState();
	hide();
}

void SelectColumnModel::cancel()
{
	hide();
}

void SelectColumnModel::selcetAll()
{
	int count = ui.listWidget->count();
	for (int i = 0; i <count; i++)
	{
		QListWidgetItem * item = ui.listWidget->item(i);
		QWidget * widget = ui.listWidget->itemWidget(item);
		QCheckBox * box = (QCheckBox*)widget;
		QString text = box->text();
		box->setChecked(true);
	}
}

void SelectColumnModel::selectNone()
{
	int count = ui.listWidget->count();
	for (int i = 0; i <count; i++)
	{
		QListWidgetItem * item = ui.listWidget->item(i);
		QWidget * widget = ui.listWidget->itemWidget(item);
		QCheckBox * box = (QCheckBox*)widget;
		QString text = box->text();
		box->setChecked(false);
	}
}

bool SelectColumnModel::insertListWidget(int index, QString description)
{
	QListWidgetItem * item = new QListWidgetItem();
	QCheckBox * box = new QCheckBox(description);
	box->setCheckable(true);
	bool isNowHidden = m_tableparent->isColumnHidden(index);
	box->setChecked(!isNowHidden);
	ui.listWidget->addItem(item);
	ui.listWidget->setItemWidget(item, box);
	return true;
}

void SelectColumnModel::getCheckedState()
{
	int count = ui.listWidget->count();
	bool isChecked = true;

	for (int i = 0; i <count; i++)
	{
		QListWidgetItem * item = ui.listWidget->item(i);
		QWidget * widget = ui.listWidget->itemWidget(item);
		QCheckBox * box = (QCheckBox*)widget;
		QString text = box->text();
		isChecked = box->isChecked();
		m_tableparent->setColumnHidden(i, !isChecked);
		m_tableparent->setColumnHidden(i + static_cast<int>(InstrumentColumnHeader::Count), !isChecked);
	}
}
