#pragma once

#include <QSortFilterProxyModel>

class OrderListProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	OrderListProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~OrderListProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterTerminatedOrderCheck(int state_);

private:
	bool _isFilterTerminatedOrder = true;
};
