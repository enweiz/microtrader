#pragma once

#include <QSortFilterProxyModel>
#include <QTimer>

class RiskFormProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	RiskFormProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~RiskFormProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterZeroItemCheck(int state_);
	void onRiskDataRefreshed();

private:
	bool _isFilterZeroItem = true;
	QTimer *_refreshTimer = nullptr;
	bool _needRefilter = false;
};