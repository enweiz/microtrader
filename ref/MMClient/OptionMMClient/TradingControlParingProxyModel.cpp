#include "TradingControlParingProxyModel.h"
#include "InstrumentDataModel.h"

TradingControlParingProxyModel::TradingControlParingProxyModel(QObject *parent)
	: QAbstractProxyModel(parent)
{
}

TradingControlParingProxyModel::~TradingControlParingProxyModel()
{
}

QModelIndex TradingControlParingProxyModel::index(int row, int column, const QModelIndex &parent) const
{
	return createIndex(row, column);
}

QModelIndex TradingControlParingProxyModel::parent(const QModelIndex &index) const {
	// we are at the top, return an invalid parent
	if (index.column() == -1 && index.row() == -1) 
		return QModelIndex();
	else 
		return createIndex(-1, -1);
}

void TradingControlParingProxyModel::setSourceModel(QAbstractItemModel *sourceModel)
{
	auto totaln = sourceModel->rowCount();
	QVector<int> callNums;
	auto& instruments = InstrumentDataModel::getInstance();
	for (int i = 0; i < totaln; ++i)
	{
		if (sourceModel->data(sourceModel->index(i, static_cast<int>(InstrumentColumnHeader::STRIKE))).toDouble() > 0.)
		{
			//这里这样写是因为instrument trading page中存储的合约type是错误的，那个bug的本质我还没有找到，这里先治标
			auto instrumentid = sourceModel->data(sourceModel->index(i, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString();
			if (instruments.getInstrumentById(instrumentid)->kind == CallPut::CALL)
			{
				callNums.push_back(i);
			}
		}
	}
	auto instrumentCompare = [&sourceModel, &instruments](int left, int right)
	{
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::EXCHANGE_ID))).toInt()
			<
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::EXCHANGE_ID))).toInt())
			return true;
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::EXCHANGE_ID))).toInt()
			>
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::EXCHANGE_ID))).toInt())
			return false;

		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::UNDERLYING_ID))).toString()
			<
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::UNDERLYING_ID))).toString())
			return true;
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::UNDERLYING_ID))).toString()
			>
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::UNDERLYING_ID))).toString())
			return false;

		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::EXPIRY_DATE))).toDate()
			<
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::EXPIRY_DATE))).toDate())
			return true;
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::EXPIRY_DATE))).toDate()
			>
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::EXPIRY_DATE))).toDate())
			return false;

		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::STRIKE))).toDouble()
			<
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::STRIKE))).toDouble())
			return true;
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::STRIKE))).toDouble()
			>
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::STRIKE))).toDouble())
			return false;

		if (instruments.getInstrumentById(sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString())->kind
			<
			instruments.getInstrumentById(sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString())->kind)
			return true;
		if (instruments.getInstrumentById(sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString())->kind
			>
			instruments.getInstrumentById(sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString())->kind)
			return false;

		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::MULTIPLIER))).toInt()
			<
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::MULTIPLIER))).toInt())
			return true;
		if (sourceModel->data(sourceModel->index(left, static_cast<int>(InstrumentColumnHeader::MULTIPLIER))).toInt()
			>
			sourceModel->data(sourceModel->index(right, static_cast<int>(InstrumentColumnHeader::MULTIPLIER))).toInt())
			return false;
		return false;
	};

	std::sort(callNums.begin(), callNums.end(), instrumentCompare);
	QVector<int> putNums;
	for(auto callNum : callNums)
	{
		auto putid = sourceModel->data(sourceModel->index(callNum, static_cast<int>(InstrumentColumnHeader::PAIR_INDEX))).toString();
		for (int j = 0; j < totaln; ++j)
		{
			auto instrumentid = sourceModel->data(sourceModel->index(j, static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID))).toString();
			if (putid == instrumentid)
			{
				putNums.push_back(j);
				continue;
			}
		}
	}
	auto calln = callNums.size();
	auto nColumns = static_cast<int>(InstrumentColumnHeader::Count);
	for (int i = 0; i < calln; ++i)
	{
		for (int j = 0; j < nColumns; ++j)
		{
			sourceToProxy.insert(sourceModel->index(callNums[i], j), index(i, j));
			sourceToProxy.insert(sourceModel->index(putNums[i], j), index(i, j + nColumns));
			proxyToSource.insert(index(i, j), sourceModel->index(callNums[i], j));
			proxyToSource.insert(index(i, j + nColumns), sourceModel->index(putNums[i], j));
		}
	}
	int col = static_cast<int>(InstrumentColumnHeader::CALL_PUT);
	int rowCount = sourceModel->rowCount();
	_callRows = callNums;
	auto onSourceDataChanged = [this](const QModelIndex &topLeft, const QModelIndex &bottomRight, const QVector<int> &roles)
	{
		emit this->dataChanged(mapFromSource(topLeft), mapFromSource(bottomRight), roles);
	};
	connect(sourceModel, &QAbstractItemModel::dataChanged, onSourceDataChanged);
	QAbstractProxyModel::setSourceModel(sourceModel);
}

int TradingControlParingProxyModel::rowCount(const QModelIndex &parent) const
{
	return _callRows.size();
}

int TradingControlParingProxyModel::columnCount(const QModelIndex &parent) const
{
	int sourceColumnCount = sourceModel()->columnCount();
	return sourceModel()->columnCount() * 2 - 1;
}

QVariant TradingControlParingProxyModel::headerData(int section, Qt::Orientation orientation, int role) const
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
				if (section < nColumns)
					return headerString;
				else
					return headerString.toString() + "[P]";
			}
			/*if (section == nColumns - 1)
				return QVariant();
			else
			{
				auto headerString = sourceModel()->headerData(getCallPutParingColumn(section), Qt::Horizontal);
				if (section < nColumns)
					return headerString;
				else
					return headerString.toString() + "[P]";
			}*/
		}
	}
	return QVariant();
}

QModelIndex TradingControlParingProxyModel::mapToSource(const QModelIndex &proxyIndex) const
{
	if (!proxyIndex.isValid())
		return QModelIndex();
	return proxyToSource.value(proxyIndex);
}

QModelIndex TradingControlParingProxyModel::mapFromSource(const QModelIndex &sourceIndex) const
{
	if (!sourceIndex.isValid())
		return QModelIndex();
	return sourceToProxy.value(sourceIndex);
}

int TradingControlParingProxyModel::getCallPutParingColumn(int column_)
{
	return column_ % static_cast<int>(InstrumentColumnHeader::Count);
}