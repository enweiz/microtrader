#pragma once

#include <QSortFilterProxyModel>

class StrategyFormProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	StrategyFormProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~StrategyFormProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterUnaliveStrategyCheck(int state_);

private:
	bool _isFilterUnaliveStrategy = true;
};