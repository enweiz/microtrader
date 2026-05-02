#pragma once
#include <QStyledItemDelegate>
#include "AbnormalNoticeDataModel.h"

class AbnormalNoticeDelegate :public QStyledItemDelegate
{
	Q_OBJECT

public:
	AbnormalNoticeDelegate(QObject *parent = Q_NULLPTR) :QStyledItemDelegate(parent) {}

	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index);
};