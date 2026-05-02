#pragma once

#include <QObject>
#include <QSortFilterProxyModel>
#include <QDate>
#include <QSet>

class TradingPageProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	TradingPageProxyModel(QObject *parent);
	~TradingPageProxyModel();

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
	void setSourceModel(QAbstractItemModel *sourceModel) override;

public slots:
	void setExchangeFilter(const QString& exchange_);
	void setUnderlyingFilter(const QString& underlying_);
	void setExpiryDateFilter(const QSet<QDate>& expiryDates_);

private:
	QString _exchangeFilter;
	QString _underlyingFilter;
	QSet<QDate> _expiryDatesFilter;
signals:
	void baseInstrumentsChanged(QSet<QString>) const;
};
