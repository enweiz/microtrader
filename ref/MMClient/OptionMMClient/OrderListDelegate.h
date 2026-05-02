#pragma once

#include <QStyledItemDelegate>

class OrderListDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	OrderListDelegate(QObject *parent = Q_NULLPTR);
	virtual ~OrderListDelegate() = default;

	void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
};
