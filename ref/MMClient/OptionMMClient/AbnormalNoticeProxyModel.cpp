#include "AbnormalNoticeProxyModel.h"
#include "AbnormalNoticeDataModel.h"

AbnormalNoticeProxyModel::AbnormalNoticeProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(true);
}

bool AbnormalNoticeProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	QModelIndex statusIndex = sourceModel()->index(sourceRow, 0, sourceParent);
	if (!statusIndex.isValid())
		return false;
	auto pNoticeData = statusIndex.data(Qt::UserRole).value<AbnormalNoticeData>();
	return ((!_isFilterHandledNotice || pNoticeData.status != AbnormalStatus::HANDLED) && (_allNoticeTypeSelected || _noticeTypeFilter.contains(static_cast<int>(pNoticeData.type))));
}

void AbnormalNoticeProxyModel::onFilterHandledNoticeCheck(int state_)
{
	switch (state_)
	{
	case Qt::Checked:
		_isFilterHandledNotice = true;
		break;
	case Qt::Unchecked:
		_isFilterHandledNotice = false;
		break;
	default:
		break;
	}
	invalidateFilter();
}

void AbnormalNoticeProxyModel::addNoticeTypeFilter(const AbnormalNoticeType& type_)
{
	_allNoticeTypeSelected = false;
	int typeNum = static_cast<int>(type_);
	if (!_noticeTypeFilter.contains(typeNum))
	{
		_noticeTypeFilter.insert(typeNum);
	}
	invalidateFilter();
}

void AbnormalNoticeProxyModel::removeNoticeTypeFilter(const AbnormalNoticeType& type_)
{
	int typeNum = static_cast<int>(type_);
	if (_noticeTypeFilter.contains(typeNum))
	{
		_noticeTypeFilter.remove(typeNum);
	}
	invalidateFilter();
}

void AbnormalNoticeProxyModel::onAllNoticeTypeSelect()
{
	_allNoticeTypeSelected = true;
	_noticeTypeFilter.clear();
	invalidateFilter();
}

void AbnormalNoticeProxyModel::onNoneNoticeTypeSelect()
{
	_allNoticeTypeSelected = false;
	_noticeTypeFilter.clear();
	invalidateFilter();
}