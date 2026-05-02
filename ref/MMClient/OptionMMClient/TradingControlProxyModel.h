#pragma once

#include <QObject>
#include <QSortFilterProxyModel>
#include <QDate>
#include <QSet>

class TradingControlProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	TradingControlProxyModel(QObject *parent);
	~TradingControlProxyModel();

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
	void setSourceModel(QAbstractItemModel *sourceModel) override;

public slots:
	void setExchangeFilter(const QString& exchange_);
	void setUnderlyingFilter(const QString& underlying_);
	void addExpiryDateFilter(const QDate& expiryDates_);
	void removeExpiryDateFilter(const QDate& expiryDates_);
	void onAllExpirySelect();
	void onNoneExpirySelect();

private:
	QString _exchangeFilter;
	QString _underlyingFilter;
	QSet<QDate> _expiryDatesFilter;

	bool _allExpirySelected = true;
};
