#include "SelectColumnTreeModel.h"
#include <QCheckBox>

SelectColumnTreeModel::SelectColumnTreeModel(QTreeView* treeparent, QWidget *parent)
	: QWidget(parent)
{
	m_treeparent = treeparent;
	ui.setupUi(this);
	connect(ui.okApply, SIGNAL(clicked()), this, SLOT(okapply()));
	connect(ui.cancel, SIGNAL(clicked()), this, SLOT(cancel()));
	connect(ui.selectAll, SIGNAL(clicked()), this, SLOT(selcetAll()));
	connect(ui.selectnone, SIGNAL(clicked()), this, SLOT(selectNone()));
}

SelectColumnTreeModel::~SelectColumnTreeModel()
{
}

void SelectColumnTreeModel::okapply()
{
	getCheckedState();
	hide();
}

void SelectColumnTreeModel::cancel()
{
	hide();
}

void SelectColumnTreeModel::selcetAll()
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

void SelectColumnTreeModel::selectNone()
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

bool SelectColumnTreeModel::insertListWidget(int index, QString description)
{
	QListWidgetItem * item = new QListWidgetItem();
	QCheckBox * box = new QCheckBox(description);
	box->setCheckable(true);
	bool isNowHidden = m_treeparent->isColumnHidden(index);
	box->setChecked(!isNowHidden);
	ui.listWidget->addItem(item);
	ui.listWidget->setItemWidget(item, box);
	return true;
}

void SelectColumnTreeModel::getCheckedState()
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
		m_treeparent->setColumnHidden(i, !isChecked);
	}
}
