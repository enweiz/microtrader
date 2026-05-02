#pragma once

#include <QStyledItemDelegate>
#include <QColor>
#include <QTimer>
#include <QSettings>

class TradingControlDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	TradingControlDelegate(QObject *parent);
	~TradingControlDelegate();

	void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
};
