#pragma once

#include <QStyledItemDelegate>

class NoEditorUpdateItemDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	NoEditorUpdateItemDelegate(QObject *parent = Q_NULLPTR);
	~NoEditorUpdateItemDelegate();


	void setEditorData(QWidget *editor, const QModelIndex &index) const override;
};
