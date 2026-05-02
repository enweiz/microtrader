#include "InstrumentListModel.h"
#include <QMimeData>

InstrumentListModel::InstrumentListModel(QObject *parent)
	: QAbstractListModel(parent)
{
}

InstrumentListModel::~InstrumentListModel()
{
}

int InstrumentListModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}
QVariant InstrumentListModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
		return QVariant();
	if (role == Qt::DisplayRole)
		return _data[index.row()];
	return QVariant();
}

Qt::ItemFlags InstrumentListModel::flags(const QModelIndex &index) const
{
	return QAbstractItemModel::flags(index) | Qt::ItemIsDropEnabled;
}


bool InstrumentListModel::canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) const
{
	QStringList instrumentIdList = data->text().split(';');
	return isInstrumentsConsistent(instrumentIdList);
}

bool InstrumentListModel::isInstrumentsConsistent(QStringList const& instrumentIds_) const
{
	ExchangeId exchangeId = this->exchangeId;
	QString underlyingId = this->underlyingId;
	QDate expiryDate = this->expiryDate;
	for (auto instrumentId : instrumentIds_)
	{
		auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId);
		if (!pInstrument) continue;
		switch (pInstrument->instrumentType)
		{
		case InstrumentType::Options:
		case InstrumentType::Futures:
			break;
		default:
			return false;
		}
		if (exchangeId != ExchangeId::EXCHANGE_UNINITIALIZED && pInstrument->exchangeId != exchangeId)
		{
			return false;
		}
		else
		{
			exchangeId = pInstrument->exchangeId;
		}
		if (!underlyingId.isEmpty() && pInstrument->underlyingId != underlyingId)
		{
			return false;
		}
		else
		{
			underlyingId = pInstrument->underlyingId;
		}
		//if (!expiryDate.isNull() && pInstrument->expiryDate != expiryDate)
		//{
		//	return false;
		//}
		//else
		//{
		//	expiryDate = pInstrument->expiryDate;
		//}
	}
	return true;
}

void InstrumentListModel::setData(QStringList instrumentIds_)
{
	beginResetModel();
	if (isInstrumentsConsistent(instrumentIds_))
	{
		_data = instrumentIds_;
	}
	endResetModel();
}
bool InstrumentListModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
	if (!canDropMimeData(data, action, row, column, parent))
		return false;
	if (action == Qt::IgnoreAction)
		return true;
	if (!data->hasText())
		return false;

	QStringList instrumentIdList = data->text().split(';');
	if (instrumentIdList.empty()) return false;
	beginInsertRows(QModelIndex(), rowCount() + 1, rowCount() + instrumentIdList.length());
	_data << instrumentIdList;
	auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentIdList[0]);
	this->exchangeId = pInstrument->exchangeId;
	this->underlyingId = pInstrument->underlyingId;
	this->expiryDate = pInstrument->expiryDate;
	this->minTick = pInstrument->mintick;
	endInsertRows();

	return true;
}

QStringList InstrumentListModel::mimeTypes() const
{
	QStringList types;
	types << "text/plain";
	return types;
}


Qt::DropActions InstrumentListModel::supportedDropActions() const
{
	return Qt::CopyAction | Qt::MoveAction;
}

void InstrumentListModel::onClearInstruments()
{
	beginResetModel();
	_data.clear();
	endResetModel();
}