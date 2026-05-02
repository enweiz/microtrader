#include "StrategyFormProxyModel.h"
#include "StrategyDataModel.h"

StrategyFormProxyModel::StrategyFormProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(true);
}

bool StrategyFormProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, static_cast<int>(StrategyColumnHeader::IS_ALIVE), sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto pStrategy = statusIndex.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>();
	bool status = pStrategy->isAlive;
	return (!_isFilterUnaliveStrategy || status == true);
}

void StrategyFormProxyModel::onFilterUnaliveStrategyCheck(int state_)
{
	switch (state_)
	{
	case Qt::Checked:
		_isFilterUnaliveStrategy = true;
		break;
	case Qt::Unchecked:
		_isFilterUnaliveStrategy = false;
		break;
	default:
		break;
	}
	invalidateFilter();
}