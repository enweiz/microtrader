#include "OrderListProxyModel.h"
#include "OrderDataModel.h"

OrderListProxyModel::OrderListProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(true);
}

bool OrderListProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, static_cast<int>(OrderColumnHeader::STATUS), sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto pOrder = statusIndex.data(Qt::UserRole).value<std::shared_ptr<OrderData>>();
	OrderStatus status = pOrder->status;
	return (!_isFilterTerminatedOrder || status == OrderStatus::EXCHANGE_ORDER) || (status == OrderStatus::PENDING_ADD) || (status == OrderStatus::PENDING_DELETE) || (status == OrderStatus::PARTIAL_FILLED);
}

void OrderListProxyModel::onFilterTerminatedOrderCheck(int state_)
{
	switch (state_)
	{
	case Qt::Checked:
		_isFilterTerminatedOrder = true;
		break;
	case Qt::Unchecked:
		_isFilterTerminatedOrder = false;
		break;
	default:
		break;
	}
	invalidateFilter();
}