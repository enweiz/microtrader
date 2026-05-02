#include "QuoteRequestProxyModel.h"
#include "QuoteRequestDataModel.h"

QuoteRequestProxyModel::QuoteRequestProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(true);
}

bool QuoteRequestProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, static_cast<int>(QuoteRequestColumnHeader::RESPONSED_FLAG), sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto pQuoteRequest = statusIndex.data(Qt::UserRole).value<std::shared_ptr<QuoteRequestData>>();
	return (!_isFilterResponsedRequest || pQuoteRequest->responsedFlag == false);
}

void QuoteRequestProxyModel::onFilterResponsedRequestCheck(int state_)
{
	switch (state_)
	{
	case Qt::Checked:
		_isFilterResponsedRequest = true;
		break;
	case Qt::Unchecked:
		_isFilterResponsedRequest = false;
		break;
	default:
		break;
	}
	invalidateFilter();
}