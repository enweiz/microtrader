#pragma once

#include <QSortFilterProxyModel>

class QuoteRequestProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	QuoteRequestProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~QuoteRequestProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterResponsedRequestCheck(int state_);

private:
	bool _isFilterResponsedRequest = false;
};