#include "UnderlyingProxyModel.h"
#include "InstrumentDataModel.h"

UnderlyingProxyModel::UnderlyingProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	sort(static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID));
	connect(sourceModel(), &QAbstractItemModel::modelAboutToBeReset, this, &UnderlyingProxyModel::beginResetModel);
	connect(sourceModel(), &QAbstractItemModel::modelReset, this, &UnderlyingProxyModel::endResetModel);
}

UnderlyingProxyModel::~UnderlyingProxyModel()
{
}

void UnderlyingProxyModel::setExchangeFilter(const QString& exchange_)
{
	_exchangeFilter = exchange_;
	invalidateFilter();
	sort(static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID));
}

void UnderlyingProxyModel::setUnderlyingFilter(const QString& underlying_) {
	//_underlyingFilter = underlying_;
	//invalidateFilter();
}

bool UnderlyingProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	auto pInstrument = sourceModel()->index(sourceRow, 0).data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
	if (!pInstrument) return false;
	QString instrumentId = pInstrument->instrumentId;

	return _currentBaseInstruments.contains(instrumentId);

}

bool UnderlyingProxyModel::filterAcceptsColumn(int sourceColumn, const QModelIndex &sourceParent) const
{
	return sourceColumn != static_cast<int>(InstrumentColumnHeader::MID_SEPERATOR);
}

void UnderlyingProxyModel::resetBaseInstrumentList(QSet<QString> baseInstrumentList_)
{
	_currentBaseInstruments = baseInstrumentList_;		
	invalidateFilter();
	sort(static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID));
}