#pragma once  
#include <QSortFilterProxyModel>

class QuoteListProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	QuoteListProxyModel(QObject *parent = Q_NULLPTR);
	virtual ~QuoteListProxyModel() = default;

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void onFilterTerminatedOrderCheck(int state_);

private:
	bool _isFilterTerminatedOrder = true;
};
