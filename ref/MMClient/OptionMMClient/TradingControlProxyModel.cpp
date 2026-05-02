#include "TradingControlProxyModel.h"
#include "InstrumentDataModel.h"

#include <algorithm>
#include <QItemSelection>

TradingControlProxyModel::TradingControlProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(false);
}

TradingControlProxyModel::~TradingControlProxyModel()
{
}

void TradingControlProxyModel::setExchangeFilter(const QString& exchange_)
{
	_exchangeFilter = exchange_;
	invalidateFilter();
}

void TradingControlProxyModel::setUnderlyingFilter(const QString& underlying_) 
{
	_allExpirySelected = true;
	_underlyingFilter = underlying_;
	invalidateFilter();
}

void TradingControlProxyModel::addExpiryDateFilter(const QDate& expiryDate_) 
{
	_allExpirySelected = false;
	if (!_expiryDatesFilter.contains(expiryDate_))
		_expiryDatesFilter.insert(expiryDate_);
	invalidateFilter();
}

void TradingControlProxyModel::removeExpiryDateFilter(const QDate& expiryDate_) 
{
	if (_expiryDatesFilter.contains(expiryDate_))
		_expiryDatesFilter.remove(expiryDate_);
	invalidateFilter();
}

void TradingControlProxyModel::onAllExpirySelect()
{
	_allExpirySelected = true;
	_expiryDatesFilter.clear();
	invalidateFilter();
}

void TradingControlProxyModel::onNoneExpirySelect()
{
	_allExpirySelected = false;
	_expiryDatesFilter.clear();
	invalidateFilter();
}

bool TradingControlProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	auto pInstrument = sourceModel()->data(sourceModel()->index(sourceRow, 0), Qt::UserRole).value <std::shared_ptr<InstrumentData>>();
	QString exchangeId = ExchangeIdText[pInstrument->exchangeId];
	QString underlyingId = pInstrument->underlyingId;
	QDate expiryDate = pInstrument->expiryDate;

	return (exchangeId == _exchangeFilter && underlyingId == _underlyingFilter && (_allExpirySelected || _expiryDatesFilter.contains(expiryDate)));
}

void TradingControlProxyModel::setSourceModel(QAbstractItemModel *sourceModel)
{
	auto onSourceDataChanged = [this](const QModelIndex &topLeft, const QModelIndex &bottomRight, const QVector<int> &roles)
	{
		emit this->dataChanged(mapFromSource(topLeft), mapFromSource(bottomRight), roles);
	};
	connect(sourceModel, &QAbstractItemModel::dataChanged, onSourceDataChanged);
	QSortFilterProxyModel::setSourceModel(sourceModel);
}
