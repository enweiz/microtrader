#pragma once
#include <QStyledItemDelegate>
#include <QAbstractItemModel>
#include "EditStrategyParameterDialog.h"
#include "StrategyDataModel.h"

class StrategyTableDelegate :public QStyledItemDelegate
{
	Q_OBJECT

public:
	StrategyTableDelegate(QObject *parent = Q_NULLPTR) :QStyledItemDelegate(parent) {}

	QWidget* createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const;
	void setEditorData(QWidget *editor, const QModelIndex &index) const;
	void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const;
	void updateEditorGeometry(QWidget *editor,
		const QStyleOptionViewItem &option,
		const QModelIndex &index) const;

private slots:
	//void commitEditorDialog();
};