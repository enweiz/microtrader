#pragma once
#include <QStyledItemDelegate>
#include "LighteningOrderPanelModel.h"

class LighteningOrderPanelDelegate :public QStyledItemDelegate
{
	Q_OBJECT

public:
	LighteningOrderPanelDelegate(QObject *parent = Q_NULLPTR) :QStyledItemDelegate(parent) {};

	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index);
	void setLockFlag(bool lockFlag_) { _lockFlag = lockFlag_; }

private:
	bool _lockFlag = true;
};