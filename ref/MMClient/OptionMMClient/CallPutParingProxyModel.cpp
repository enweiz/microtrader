#include "CallPutParingProxyModel.h"
#include "InstrumentDataModel.h"

CallPutParingProxyModel::CallPutParingProxyModel(QObject *parent)
	: QAbstractProxyModel(parent)
{
}

CallPutParingProxyModel::~CallPutParingProxyModel()
{
}


QModelIndex CallPutParingProxyModel::index(int row, int column, const QModelIndex &parent) const
{
	if (column % 2 == 0)
	{
		return createIndex(row, column, _instrumentLookup[row * 2].get());
	}
	else
	{
		return createIndex(row, column, _instrumentLookup[row * 2 + 1].get());
	}
}

QModelIndex CallPutParingProxyModel::parent(const QModelIndex &index) const {
	return QModelIndex();
}

void CallPutParingProxyModel::setInstrumentSourceModel(InstrumentDataModel *sourceModel)
{
	QAbstractProxyModel::setSourceModel(sourceModel);
	onSourceModelReset();
	connect(sourceModel, &QAbstractItemModel::dataChanged, [this](QModelIndex const& topLeft, QModelIndex const& bottomRight, QVector<int> roles)
	{
		auto proxyTopLeft = mapFromSource(topLeft);
		auto proxyBottomRight = mapFromSource(bottomRight);
		if (topLeft.isValid() && bottomRight.isValid() && proxyTopLeft.isValid() && proxyBottomRight.isValid())
		{
			emit dataChanged(proxyTopLeft, proxyBottomRight, roles);
		}
	});
	connect(sourceModel, &QAbstractItemModel::rowsInserted, this, &CallPutParingProxyModel::onSourceModelReset);
	connect(sourceModel, &QAbstractItemModel::rowsRemoved, this, &CallPutParingProxyModel::onSourceModelReset);
	connect(sourceModel, &QAbstractItemModel::modelReset, this, &CallPutParingProxyModel::onSourceModelReset);
}

int CallPutParingProxyModel::rowCount(const QModelIndex &parent) const
{
	return _rows;
}
int CallPutParingProxyModel::columnCount(const QModelIndex &parent) const
{
	int sourceColumnCount = sourceModel()->columnCount();
	return sourceModel()->columnCount() * 2 - 1;
}

QVariant CallPutParingProxyModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	int nColumns = static_cast<int>(InstrumentColumnHeader::Count);
	if (section < 0)
		return QVariant();
	if (role == Qt::DisplayRole)
	{
		if (orientation == Qt::Horizontal)
		{
			if (section == 2 * (nColumns - 1))
				return QVariant();
			else
			{
				auto headerString = sourceModel()->headerData(getCallPutParingColumn(section), Qt::Horizontal);
				if (section % 2 == 0)
					return headerString;
				else
					return headerString.toString() + "[P]";
			}
		}
	}
	return QVariant();
}

QModelIndex CallPutParingProxyModel::mapToSource(const QModelIndex &proxyIndex) const
{
	if (!proxyIndex.isValid())
		return QModelIndex();
	auto instrument = static_cast<InstrumentData*>(proxyIndex.internalPointer());
	if (!instrument) return QModelIndex();
	return sourceModel()->index(instrument->instrumentIndex, proxyIndex.column() / 2);
}
QModelIndex CallPutParingProxyModel::mapFromSource(const QModelIndex &sourceIndex) const
{
	if (!sourceIndex.isValid())
		return QModelIndex();
	auto instrument = sourceIndex.data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
	if (!instrument) return QModelIndex();
	if (instrument->instrumentType != InstrumentType::Options) return QModelIndex();
	switch (instrument->kind)
	{
	case CallPut::CALL:
		return index(instrument->callPutParingIndex, sourceIndex.column() * 2);
	case CallPut::PUT:
		return index(instrument->callPutParingIndex, sourceIndex.column() * 2 + 1);
	default:
		return QModelIndex();
	}
}


int CallPutParingProxyModel::getCallPutParingColumn(int column_)
{
	return column_ / 2;
}

void CallPutParingProxyModel::onSourceRowInsert(QModelIndex parent_, int start_, int end_)
{
	auto model = static_cast<InstrumentDataModel*>(sourceModel());
	auto const& optionTree = model->_optionTreeMap;
	for (int i = start_; i <= end_; ++i)
	{
		auto pInstrument = model->_data[i];
		int row = getRowNumber(pInstrument);
	}
}

int CallPutParingProxyModel::getRowNumber(std::shared_ptr<InstrumentData> pInstrument)
{
	int index = 0;
	for (auto &exchange : static_cast<InstrumentDataModel*>(sourceModel())->_optionTreeMap)
	{
		for (auto &underlying : exchange)
		{
			for (auto &expiry : underlying)
			{
				for (auto &strike : expiry)
				{
					for (auto &multiplier : strike)
					{
						if (pInstrument == multiplier.first || pInstrument == multiplier.second)
						{
							return index;
						}
						else
						{
							++index;
						}
					}
				}
			}
		}
	}
	return index;
}

void CallPutParingProxyModel::onSourceModelReset()
{
	beginResetModel();
	_instrumentLookup.clear();
	_rows = 0;
	auto model = static_cast<InstrumentDataModel*>(sourceModel());
	for (auto &exchange : model->_optionTreeMap)
	{
		for (auto &underlying : exchange)
		{
			for (auto &expiry : underlying)
			{
				for (auto &strike : expiry)
				{
					for (auto &callPutPair : strike)
					{
						auto[pCall, pPut] = callPutPair;
						if (pCall) pCall->callPutParingIndex = _rows;
						if (pPut) pPut->callPutParingIndex = _rows;
						_instrumentLookup.push_back(pCall);
						_instrumentLookup.push_back(pPut);
						++_rows;
					}
				}
			}
		}
	}
	endResetModel();
}