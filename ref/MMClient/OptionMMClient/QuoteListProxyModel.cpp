#include "QuoteListProxyModel.h" 
#include "QuoteListModel.h"

QuoteListProxyModel::QuoteListProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(true);
}

bool QuoteListProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, static_cast<int>(QuoteColumnHeader::QUOTE_STATUS), sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto pOrder = statusIndex.data(Qt::UserRole).value<std::shared_ptr<QuoteData>>();
	OrderStatus status = pOrder->quoteStatus;
	return (!_isFilterTerminatedOrder || status == OrderStatus::EXCHANGE_ORDER) || (status == OrderStatus::PENDING_ADD) || (status == OrderStatus::PENDING_DELETE) || (status == OrderStatus::PARTIAL_FILLED);
}

void QuoteListProxyModel::onFilterTerminatedOrderCheck(int state_)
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