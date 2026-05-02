#include "NoEditorUpdateItemDelegate.h"

NoEditorUpdateItemDelegate::NoEditorUpdateItemDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{
}

NoEditorUpdateItemDelegate::~NoEditorUpdateItemDelegate()
{
}



void NoEditorUpdateItemDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
}