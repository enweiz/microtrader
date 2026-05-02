#pragma once

#include "DataTypes.h"

#include <QSet>
#include <QObject>
#include <QSortFilterProxyModel>

class AbnormalNoticeProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	AbnormalNoticeProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~AbnormalNoticeProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterHandledNoticeCheck(int state_);
	void addNoticeTypeFilter(const AbnormalNoticeType& type_);
	void removeNoticeTypeFilter(const AbnormalNoticeType& type_);
	void onAllNoticeTypeSelect();
	void onNoneNoticeTypeSelect();

private:
	QSet<int> _noticeTypeFilter;

	bool _isFilterHandledNotice = true;
	bool _allNoticeTypeSelected = true;
};