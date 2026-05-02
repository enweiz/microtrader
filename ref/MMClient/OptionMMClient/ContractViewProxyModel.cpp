#include "ContractViewProxyModel.h"
#include "InstrumentDataModel.h"

#include <QStringList>
#include <QMimeData>

ContractViewProxyModel::ContractViewProxyModel(QStringList instrumentIds_, QObject *parent)
	: QSortFilterProxyModel(parent)
{
	for (auto instrumentId : instrumentIds_)
	{
		if (instrumentId == "") continue;
		_instrumentsToShow.insert(instrumentId);
	}
	sort(static_cast<int>(InstrumentColumnHeader::INSTRUMENT_ID));
	connect(sourceModel(), &QAbstractItemModel::modelAboutToBeReset, this, &ContractViewProxyModel::beginResetModel);
	connect(sourceModel(), &QAbstractItemModel::modelReset, this, &ContractViewProxyModel::endResetModel);
}

bool ContractViewProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	auto pInstrument = sourceModel()->index(sourceRow, 0).data(Qt::UserRole).value<std::shared_ptr<InstrumentData>>();
	if (!pInstrument) return false;
	QString instrumentId = pInstrument->instrumentId;

	return _instrumentsToShow.contains(instrumentId);

}

bool ContractViewProxyModel::filterAcceptsColumn(int sourceColumn, const QModelIndex &sourceParent) const
{
	return sourceColumn != static_cast<int>(InstrumentColumnHeader::MID_SEPERATOR);
}

Qt::ItemFlags ContractViewProxyModel::flags(const QModelIndex &index) const
{
	return QSortFilterProxyModel::flags(index) | Qt::ItemIsDropEnabled;
}

bool ContractViewProxyModel::canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) const
{
	QStringList instrumentIdList = data->text().split(';');
	for (auto instrumentId : instrumentIdList)
	{
		if (!InstrumentDataModel::getInstance().getInstrumentById(instrumentId))
			return false;
	}
	return true;
}

bool ContractViewProxyModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
	if (!canDropMimeData(data, action, row, column, parent))
		return false;
	if (action == Qt::IgnoreAction)
		return true;
	if (!data->hasText())
		return false;

	QStringList instrumentIdList = data->text().split(';');
	for (auto instrumentId : instrumentIdList)
	{
		_instrumentsToShow.insert(instrumentId);
	}
	invalidateFilter();

	return true;
}

QStringList ContractViewProxyModel::mimeTypes() const
{
	QStringList types;
	types << "text/plain";
	return types;
}

Qt::DropActions ContractViewProxyModel::supportedDropActions() const
{
	return Qt::CopyAction | Qt::MoveAction;
}

QSet<QString> ContractViewProxyModel::getInstrumentsList()
{
	return _instrumentsToShow;
}