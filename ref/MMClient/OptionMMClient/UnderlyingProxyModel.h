#pragma once

#include <QSortFilterProxyModel>
#include <QSet>

class UnderlyingProxyModel : public QSortFilterProxyModel
{
	Q_OBJECT

public:
	UnderlyingProxyModel(QObject *parent);
	~UnderlyingProxyModel();

	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
	bool filterAcceptsColumn(int sourceRow, const QModelIndex &sourceParent) const override;

public slots:
	void setExchangeFilter(const QString& exchange_);
	void setUnderlyingFilter(const QString& underlying_);
	void resetBaseInstrumentList(QSet<QString> baseInstrumentList_);

protected:
	QString _exchangeFilter;
	QString _underlyingFilter;
	QSet<QString> _currentBaseInstruments;
};
