#include "ExecDataModel.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "OrderDataModel.h"

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>

using namespace std;
using namespace cms;

const QMap<ExecColumnHeader, QString> ExecDataModel::headerText
{
	{ ExecColumnHeader::INTERNAL_EXEC_ID, "Internal ID" },
	{ ExecColumnHeader::EXEC_ID, "Exec ID" },
	{ ExecColumnHeader::INSTRUMENT_ID, "Instrument ID" },
	{ ExecColumnHeader::OPEN_CLOSE, "O/C" },
	{ ExecColumnHeader::EXEC_TYPE, "Type" },
	{ ExecColumnHeader::VOLUME, "volume" },
	{ ExecColumnHeader::STATUS, "Status" },
	{ ExecColumnHeader::ERROR_MESSAGE, "Status Msg." },
	{ ExecColumnHeader::EXCHANGE_ID, "Exchange" },
	{ ExecColumnHeader::PLATFORM_ID, "Platform" },
	{ ExecColumnHeader::UPDATE_TIME, "Update Time" },
};

ExecDataModel::ExecDataModel(QObject *parent) : QAbstractTableModel(parent)
{
	connect(this, &ExecDataModel::dataUpdated, this, &ExecDataModel::onDataUpdate, Qt::QueuedConnection);
}

int ExecDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int ExecDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(ExecColumnHeader::Count);
}

QVariant ExecDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole)
	{
		auto column = static_cast<ExecColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(rowData->instrumentId);
		switch (column)
		{
		case ExecColumnHeader::INTERNAL_EXEC_ID:
			return rowData->internalExecId;
		case ExecColumnHeader::EXEC_ID:
			return rowData->execId;
		case ExecColumnHeader::INSTRUMENT_ID:
			return rowData->instrumentId;
		case ExecColumnHeader::OPEN_CLOSE:
			return OpenCloseText[rowData->openClose];
		case ExecColumnHeader::EXEC_TYPE:
			return ExecTypeText[rowData->execType];
		case ExecColumnHeader::VOLUME:
			return rowData->volume;
		case ExecColumnHeader::STATUS:
			return OrderStatusText[rowData->status];
		case ExecColumnHeader::ERROR_MESSAGE:
			return rowData->errorMessage;
		case ExecColumnHeader::PLATFORM_ID:
			return PlatformIdText[rowData->platformId];
		case ExecColumnHeader::EXCHANGE_ID:
			return ExchangeIdText[rowData->exchangeId];
		case ExecColumnHeader::UPDATE_TIME:
			return rowData->lastUpdateTime.toString("yyyy-MM-dd hh:mm:ss");
		default:
			break;
		}
	}
	else if (role == Qt::UserRole)
	{
		std::shared_ptr<ExecData> rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	return QVariant();
}

QVariant ExecDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<ExecColumnHeader>(section)];
	}
	return QVariant();
}

Qt::ItemFlags ExecDataModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}

void ExecDataModel::onDataUpdate(std::shared_ptr<ExecData> newData_)
{
	if (_dataMap.contains(newData_->internalExecId))
	{
		auto &pair = _dataMap[newData_->internalExecId];
		pair.second = newData_;
		_data[pair.first] = newData_;
		auto row = pair.first;
		dataChanged(index(row, 0), index(row, columnCount() - 1));
	}
	else
	{
		beginInsertRows(QModelIndex(), _data.size(), _data.size());
		_data.push_back(newData_);
		auto index = _data.size() - 1;
		_dataMap[newData_->internalExecId] = QPair<int, std::shared_ptr<ExecData>>(index, newData_);
		endInsertRows();
	}
}

std::shared_ptr<ExecData> ExecDataModel::parseMessage(cms::MapMessage const* message_)
{
	using namespace std;
	shared_ptr<ExecData> rowData = make_shared<ExecData>();

	rowData->instrumentId = QString::fromStdString(message_->getString("instrumentId"));
	rowData->execId = QString::fromStdString(message_->getString("execId"));
	rowData->internalExecId = message_->getInt("internalExecId");
	
	rowData->volume = message_->getInt("volume");
	rowData->openClose = static_cast<OpenClose>(message_->getByte("openClose"));
	rowData->status = static_cast<OrderStatus>(message_->getByte("execStatus"));
	rowData->execType = static_cast<ExecType>(message_->getByte("execType"));
	
	rowData->platformId = static_cast<PlatformId>(message_->getByte("platformId"));
	rowData->exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));

	rowData->errorMessage = QString::fromStdString(message_->getString("errorMessage"));
	rowData->lastUpdateTime = intTimeToDateTime(message_->getLong("updateTime"));

	return rowData;
}

QDateTime ExecDataModel::intTimeToDateTime(long long time_)
{
	//time_:YYYYmmDDHHMMSS
	if (time_ < 0)
	{
		return QDateTime();
	}
	int ymd = time_ / 1000000;
	int hms = time_ % 1000000;
	return QDateTime(QDate(ymd / 10000, ymd / 100 % 100, ymd % 100), QTime(hms / 10000, hms / 100 % 100, hms % 100));
}

void ExecDataModel::handleMessage(MapMessage const* mapMessage_)
{
	emit dataUpdated(parseMessage(dynamic_cast<MapMessage const*>(mapMessage_->clone())));
}

void ExecDataModel::sendExec(ExecData const& exec_)
{
	OrderDataModel::getInstance().sendExec(exec_);
}

void ExecDataModel::deleteExec(ExecData const& exec_)
{
	OrderDataModel::getInstance().deleteExec(exec_);
}