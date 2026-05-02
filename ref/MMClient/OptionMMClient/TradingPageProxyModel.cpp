#include "TradingPageProxyModel.h"
#include "InstrumentDataModel.h"

#include <algorithm>
#include <QItemSelection>

TradingPageProxyModel::TradingPageProxyModel(QObject *parent)
	: QSortFilterProxyModel(parent)
{
	setDynamicSortFilter(false);
	auto rebuildBaseInstruments = [this]()
	{
		auto baseInstrumentIdColumn = static_cast<int>(InstrumentColumnHeader::BASE_INSTRUMENT_ID);
		QSet<QString> showedBaseInstruments;
		for (int row = 0; row < rowCount(); ++row)
		{
			std::shared_ptr<InstrumentData> pInstrument = data(index(row, baseInstrumentIdColumn), Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
			if (pInstrument)
			{
				auto pPairInstrument = pInstrument->pairPtr.lock();
				showedBaseInstruments.insert(pInstrument->baseInstrumentId);
				if (pPairInstrument) showedBaseInstruments.insert(pPairInstrument->baseInstrumentId);
			}
		}
		emit baseInstrumentsChanged(showedBaseInstruments);
	};
	connect(this, &TradingPageProxyModel::rowsInserted, rebuildBaseInstruments);
	connect(this, &TradingPageProxyModel::rowsRemoved, rebuildBaseInstruments);
	connect(this, &TradingPageProxyModel::modelReset, rebuildBaseInstruments);
}

TradingPageProxyModel::~TradingPageProxyModel()
{
}

void TradingPageProxyModel::setExchangeFilter(const QString& exchange_)
{
	_exchangeFilter = exchange_;
	invalidateFilter();
}

void TradingPageProxyModel::setUnderlyingFilter(const QString& underlying_)
{
	_underlyingFilter = underlying_;
	invalidateFilter();
}

void TradingPageProxyModel::setExpiryDateFilter(const QSet<QDate>& expiryDates_)
{
	_expiryDatesFilter = expiryDates_;
	invalidateFilter();
}

bool TradingPageProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	auto pInstrument = sourceModel()->index(sourceRow, 0).data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
	if (!pInstrument) return false;
	QString exchangeId = ExchangeIdText[pInstrument->exchangeId];
	QString underlyingId = pInstrument->underlyingId;
	QString baseInstrumentId = pInstrument->baseInstrumentId;
	QDate expiryDate = pInstrument->expiryDate;

	if (exchangeId == _exchangeFilter && underlyingId == _underlyingFilter && _expiryDatesFilter.contains(expiryDate))
	{
		return true;
	}
	else
	{
		return false;
	}
}

void TradingPageProxyModel::setSourceModel(QAbstractItemModel *sourceModel)
{
	auto onSourceDataChanged = [this, sourceModel](const QModelIndex &topLeft, const QModelIndex &bottomRight, const QVector<int> &roles)
	{
		auto proxyTopLeft = mapFromSource(topLeft);
		auto proxyBottomRight = mapFromSource(bottomRight);
		if (topLeft.isValid() && bottomRight.isValid() && proxyTopLeft.isValid() && proxyBottomRight.isValid())
		{
			emit dataChanged(proxyTopLeft, proxyBottomRight, roles);
		}
		auto baseInstrumentIdColumn = static_cast<int>(InstrumentColumnHeader::BASE_INSTRUMENT_ID);
		if (topLeft.column() / 2 == baseInstrumentIdColumn || bottomRight.column() / 2 == baseInstrumentIdColumn)
		{
			QSet<QString> baseInstruments;
			for (int row = 0; row < rowCount(); ++row)
			{
				std::shared_ptr<InstrumentData> pInstrument = data(index(row, baseInstrumentIdColumn), Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
				if (pInstrument)
				{
					auto pPairInstrument = pInstrument->pairPtr.lock();
					baseInstruments.insert(pInstrument->baseInstrumentId);
					if (pPairInstrument) baseInstruments.insert(pPairInstrument->baseInstrumentId);
				}
			}
			emit baseInstrumentsChanged(baseInstruments);
		}
	};
	connect(sourceModel, &QAbstractItemModel::dataChanged, onSourceDataChanged);
	QSortFilterProxyModel::setSourceModel(sourceModel);
}
