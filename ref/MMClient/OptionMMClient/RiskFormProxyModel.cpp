#include "RiskSourceModel.h"
#include "RiskFormProxyModel.h"

RiskFormProxyModel::RiskFormProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	_refreshTimer = new QTimer(this);
	_refreshTimer->setInterval(1000);
	connect(_refreshTimer, &QTimer::timeout,
		[this]()
	{
		if (_needRefilter)
		{
			invalidateFilter();
			_needRefilter = false;
			  
			// 刷新UI[3/16/2020 liujl5]
			invalidate(); 
		}
	});
	_refreshTimer->start();

	setDynamicSortFilter(true);
}

bool RiskFormProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, static_cast<int>(RiskColumn::ID), sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto item = statusIndex.data(Qt::UserRole).value<TreeItem<RiskDataNew>*>();
	auto& riskData = item->data();
	if (riskData.type == RiskDataNew::Type::INSTRUMENT
		|| riskData.type == RiskDataNew::Type::EXPIRY
		|| riskData.type == RiskDataNew::Type::UNDERLYING)
	{
		return riskData.longPosition || riskData.shortPosition || !_isFilterZeroItem;
	}
	else if(riskData.type == RiskDataNew::Type::EXCHANGE)
	{
		for (auto child : item->_childItems)
		{
			auto& underlyingData = child->data();
			if (underlyingData.longPosition || underlyingData.shortPosition)
			{
				return true;
			}
		}
		return false;
	}
	else
	{
		return true;
	}
}

void RiskFormProxyModel::onFilterZeroItemCheck(int state_)
{
	switch (state_)
	{
	case Qt::Checked:
		_isFilterZeroItem = true;
		break;
	case Qt::Unchecked:
		_isFilterZeroItem = false;
		break;
	default:
		break;
	}
	invalidateFilter();
}

void RiskFormProxyModel::onRiskDataRefreshed()
{
	// 每次新数据来都需要执行filterAcceptsRow，注释掉_isFilterZeroItem [3/16/2020 liujl5]
	//if (_isFilterZeroItem)
	//{
		_needRefilter = true;
	//}
}