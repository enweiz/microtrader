#pragma once

#include <QStyledItemDelegate>

class LocalLinearCurveMatrixDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	LocalLinearCurveMatrixDelegate(QObject *parent);
	~LocalLinearCurveMatrixDelegate();

	QWidget* createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const;
	void setEditorData(QWidget *editor, const QModelIndex &index) const;
};
