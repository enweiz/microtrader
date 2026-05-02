#include "OrderDataModel.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "Functions.h"
#include "PortfolioDataModel.h"
#include "ExecDataModel.h"

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>

using namespace std;
using namespace cms;

const QMap<OrderColumnHeader, QString> OrderDataModel::headerText
{
	{ OrderColumnHeader::INTERNAL_ORDER_ID, "Internal ID" },
	{ OrderColumnHeader::ORDER_ID, "Order ID" },
	{ OrderColumnHeader::INSTRUMENT_ID, "Instrument ID" },
	{ OrderColumnHeader::LONG_SHORT, "B/S" },
	{ OrderColumnHeader::OPEN_CLOSE, "O/C" },
	{ OrderColumnHeader::ORDER_TYPE, "Type" },
	{ OrderColumnHeader::MATCH_CONDITION, "Match Condition" },
	{ OrderColumnHeader::PRICE, "Price" },
	{ OrderColumnHeader::TOTAL_VOLUME, "Rsd.Vol." },
	{ OrderColumnHeader::TRADED_VOLUME, "Trd.Vol." },
	{ OrderColumnHeader::VOLUME_ORIGINAL_TOTAL, "Org.Vol." },
	{ OrderColumnHeader::STATUS, "Status" },
	{ OrderColumnHeader::ERROR_MESSAGE, "Err.Msg." },
	{ OrderColumnHeader::STRATEGY_ID, "Strategy" },
	{ OrderColumnHeader::PORTFOLIO_ID, "Portfolio" },
	{ OrderColumnHeader::EXCHANGE_ID, "Exchange" },
	{ OrderColumnHeader::PLATFORM_ID, "Platform" },
	{ OrderColumnHeader::SOURCE_ID, "Source" },
	{ OrderColumnHeader::LEVEL, "Level" },
	{ OrderColumnHeader::TRADE_TIME, "Trade Time" },
	{ OrderColumnHeader::UPDATE_TIME, "Update Time" },
	{ OrderColumnHeader::COMMENTS, "Comments" },
};

QString OrderData::getLog()
{
	auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(instrumentId);
	QString log = LOG_DATA_DELIMINATOR;

	log += getFixLengthString(QString::number(internalOrderId), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(orderId, 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(instrumentId, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(LongShortText[longShort], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(OpenCloseText[openClose], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(OrderTypeText[orderType], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(MatchConditionText[matchCondition], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	auto price = instrumentData ? (double)orderPrice / instrumentData->minTickMultiplier : 0.0;
	log += getFixLengthString(QString::number(price, 'f', 2), 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(volumeOriginalTotal), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(volumeTraded), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(volumeTotal), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(OrderStatusText[status], 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(errorMessage, 50, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(strategyId), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(level < 0 ? "" : QString::number(level), 5, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(PortfolioDataModel::getInstance().getPortfolioById(portfolioId)->portfolioName, 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(ExchangeIdText[exchangeId], 22, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(PlatformIdText[platformId], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(SourceIdText[sourceId], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(lastTradedTime.toString("yyyy-MM-dd hh:mm:ss"), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(lastUpdateTime.toString("yyyy-MM-dd hh:mm:ss"), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(comments, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

	return log;
}

OrderDataModel::OrderDataModel(QObject *parent)
	: QAbstractTableModel(parent)
{
	connect(this, &OrderDataModel::dataUpdated, this, &OrderDataModel::onDataUpdate, Qt::QueuedConnection);
	setupMQSession();
}

int OrderDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int OrderDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(OrderColumnHeader::Count);
}

QVariant OrderDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole)
	{
		auto column = static_cast<OrderColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(rowData->instrumentId);
		switch (column)
		{
		case OrderColumnHeader::INTERNAL_ORDER_ID:
			return rowData->internalOrderId;
		case OrderColumnHeader::ORDER_ID:
			return rowData->orderId;
		case OrderColumnHeader::INSTRUMENT_ID:
			return rowData->instrumentId;
		case OrderColumnHeader::LONG_SHORT:
			return LongShortText[rowData->longShort];
		case OrderColumnHeader::OPEN_CLOSE:
			return OpenCloseText[rowData->openClose];
		case OrderColumnHeader::ORDER_TYPE:
			return OrderTypeText[rowData->orderType];
		case OrderColumnHeader::MATCH_CONDITION:
			return MatchConditionText[rowData->matchCondition];
		case OrderColumnHeader::PRICE:
			return QString::number((double)rowData->orderPrice / instrumentData->minTickMultiplier, 'f', instrumentData->numOfDigits);
		case OrderColumnHeader::TOTAL_VOLUME:
			return rowData->volumeTotal;
		case OrderColumnHeader::TRADED_VOLUME:
			return rowData->volumeTraded;
		case OrderColumnHeader::STATUS:
			return OrderStatusText[rowData->status];
		case OrderColumnHeader::ERROR_MESSAGE:
			return rowData->errorMessage;
		case OrderColumnHeader::STRATEGY_ID:
			return rowData->strategyId < 0 ? "Manual" : QString::number(rowData->strategyId);
		case OrderColumnHeader::PORTFOLIO_ID:
			return rowData->portfolioId;
		case OrderColumnHeader::PLATFORM_ID:
			return PlatformIdText[rowData->platformId];
		case OrderColumnHeader::SOURCE_ID:
			return SourceIdText[rowData->sourceId];
		case OrderColumnHeader::VOLUME_ORIGINAL_TOTAL:
			return rowData->volumeOriginalTotal;
		case OrderColumnHeader::EXCHANGE_ID:
			return ExchangeIdText[rowData->exchangeId];
		case OrderColumnHeader::TRADE_TIME:
			return rowData->lastTradedTime.toString("yyyy-MM-dd hh:mm:ss");
		case OrderColumnHeader::UPDATE_TIME:
			return rowData->lastUpdateTime.toString("yyyy-MM-dd hh:mm:ss");
		case OrderColumnHeader::LEVEL:
			return rowData->level < 0 ? "" : QString::number(rowData->level);
		case OrderColumnHeader::COMMENTS:
			return rowData->comments;
		default:
			break;
		}
	}
	else if (role == Qt::UserRole)
	{
		std::shared_ptr<OrderData> rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	return QVariant();
}

QVariant OrderDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<OrderColumnHeader>(section)];
	}
	return QVariant();
}

Qt::ItemFlags OrderDataModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}

void OrderDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::ORDER).toStdString()));
	_consumer->setMessageListener(this);
	//_consumer.reset(_session->createConsumer(_destinationS2C.get()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool OrderDataModel::initializeData()
{
	using namespace std;
	beginResetModel();
	_data.clear();
	_dataMap.clear();

	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));

	unique_ptr<MapMessage> queryAllOrderMessage(session->createMapMessage());
	queryAllOrderMessage->setByteProperty("Group", static_cast<int>(MessageGroup::ORDER));
	queryAllOrderMessage->setByteProperty("Type", QUERY_ORDERS);
	queryAllOrderMessage->setCMSReplyTo(tmpQueue.get());
	_producer->send(queryAllOrderMessage.get());
	bool isLast = false;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				onDataUpdate(parseMessage(message.get()));
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}

	unique_ptr<MapMessage> queryAllDeleteCountsMessage(session->createMapMessage());
	queryAllDeleteCountsMessage->setByteProperty("Group", static_cast<int>(MessageGroup::ORDER));
	queryAllDeleteCountsMessage->setByteProperty("Type", QUERY_ALL_DELETE_COUNTS);
	queryAllDeleteCountsMessage->setCMSReplyTo(tmpQueue.get());
	_producer->send(queryAllDeleteCountsMessage.get());
	isLast = false;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				if (message->getString("underlying") == "510050")
				{
					_deleteCount510050 = message->getInt("deleteCount");
				}
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}

	unique_ptr<MapMessage> queryAllExecMessage(session->createMapMessage());
	queryAllExecMessage->setByteProperty("Group", static_cast<int>(MessageGroup::ORDER));
	queryAllExecMessage->setByteProperty("Type", QUERY_ALL_EXECS);
	queryAllExecMessage->setCMSReplyTo(tmpQueue.get());
	_producer->send(queryAllExecMessage.get());
	isLast = false;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				ExecDataModel::getInstance().handleMessage(message.get());
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		return false;
	}

	if (isLast)
	{
		endResetModel();

		_isDataInitialized = true;
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

void OrderDataModel::onDataUpdate(std::shared_ptr<OrderData> newData_)
{
	if (_dataMap.contains(newData_->internalOrderId))
	{
		auto &pair = _dataMap[newData_->internalOrderId];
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
		_dataMap[newData_->internalOrderId] = QPair<int, std::shared_ptr<OrderData>>(index, newData_);
		endInsertRows();
	}

	if (isUnfinishedStatus(newData_->status))
	{
		if (!_unfinishedOrderSet.contains(newData_->internalOrderId))
		{
			_unfinishedOrderSet.insert(newData_->internalOrderId);
		}
	}
	else
	{
		if (_unfinishedOrderSet.contains(newData_->internalOrderId))
		{
			_unfinishedOrderSet.remove(newData_->internalOrderId);
		}
	}
}

std::shared_ptr<OrderData> OrderDataModel::parseMessage(cms::MapMessage const* message_)
{
	using namespace std;
	shared_ptr<OrderData> rowData = make_shared<OrderData>();

	rowData->instrumentId = QString::fromStdString(message_->getString("instrumentId"));
	rowData->internalOrderId = message_->getInt("internalOrderId");
	rowData->orderId = QString::fromStdString(message_->getString("orderId"));
	rowData->longShort = static_cast<LongShort>(message_->getByte("longShort"));
	rowData->openClose = static_cast<OpenClose>(message_->getByte("openClose"));
	rowData->orderType = static_cast<OrderType>(message_->getByte("orderType"));
	rowData->matchCondition = static_cast<MatchCondition>(message_->getByte("matchCondition"));
	rowData->orderPrice = message_->getInt("orderPrice");
	rowData->volumeTotal = message_->getInt("volumeTotal");
	rowData->volumeOriginalTotal = message_->getInt("volumeOriginalTotal");
	rowData->volumeTraded = message_->getInt("volumeTraded");
	rowData->status = static_cast<OrderStatus>(message_->getByte("orderStatus"));
	rowData->errorMessage = QString::fromStdString(message_->getString("errorMessage"));
	rowData->portfolioId = message_->getInt("portfolioId");
	rowData->sourceId = static_cast<SourceId>(message_->getByte("sourceId"));
	rowData->platformId = static_cast<PlatformId>(message_->getByte("platformId"));
	rowData->strategyId = message_->getInt("strategyId");
	rowData->level = message_->getInt("level");
	rowData->exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
	rowData->lastTradedTime = intTimeToDateTime(message_->getLong("tradeTime"));
	rowData->lastUpdateTime = intTimeToDateTime(message_->getLong("updateTime"));
	rowData->comments = QString::fromStdString(message_->getString("comments"));
	
	return rowData;
}

QDateTime OrderDataModel::intTimeToDateTime(long long time_)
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

void OrderDataModel::onMessage(cms::Message const* message_)
{
	using namespace std;
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	RespondResult result;
	switch (type)
	{
	case PUBLISH_ORDER:
		emit dataUpdated(parseMessage(dynamic_cast<MapMessage const*>(mapMessage->clone())));
		break;
	case PUBLISH_DELETE_COUNT:
		handlePublishDeleteCount(mapMessage);
		break;
	case PUBLISH_EXEC:
		ExecDataModel::getInstance().handleMessage(mapMessage);
		break;
	default:
		break;
	}
}

void OrderDataModel::sendOrder(OrderData const& order_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::ORDER);
	message->setByteProperty("Type", MANUAL_SEND_ORDER);
	message->setString("instrumentId", order_.instrumentId.toStdString());
	message->setByte("exchangeId", static_cast<unsigned char>(order_.exchangeId));
	message->setInt("orderPrice", order_.orderPrice);
	message->setInt("volumeOriginalTotal", order_.volumeOriginalTotal);
	message->setByte("longShort", static_cast<unsigned char>(order_.longShort));
	message->setByte("orderType", static_cast<unsigned char>(order_.orderType));
	message->setByte("matchCondition", static_cast<unsigned char>(order_.matchCondition));
	message->setByte("openClose", static_cast<unsigned char>(order_.openClose));
	message->setInt("portfolioId", order_.portfolioId);
	_producer->send(message.get());
}

void OrderDataModel::deleteOrder(OrderData const& order_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::ORDER);
	message->setByteProperty("Type", MANUAL_DELETE_ORDER);
	message->setString("instrumentId", order_.instrumentId.toStdString());
	message->setString("orderId", order_.orderId.toStdString());
	message->setInt("internalOrderId", order_.internalOrderId);
	_producer->send(message.get());
}

void OrderDataModel::handlePublishDeleteCount(MapMessage const* message_)
{
	if (message_->getString("underlying") == "510050")
	{
		_deleteCount510050 = message_->getInt("deleteCount");
		emit deleteCountUpdated(_deleteCount510050);
	}
}

int OrderDataModel::getDeleteCount(QString const& underlying_) const
{
	if (underlying_ == "510050")
		return _deleteCount510050;
	return 0;
}

QVector<std::shared_ptr<OrderData>> OrderDataModel::getUnfinishedOrders(QString instrumentId_)
{
	QVector<std::shared_ptr<OrderData>> ret;
	for (auto unfinishedId : _unfinishedOrderSet)
	{
		auto pOrder = _dataMap[unfinishedId].second;
		if (pOrder->instrumentId == instrumentId_)
		{
			ret.push_back(pOrder);
		}
	}
	return ret;
}

void OrderDataModel::deleteOrderByInstrument(QString instrumentId_, LongShort longShort_)
{
	for (auto unfinishedId : _unfinishedOrderSet)
	{
		auto pOrder = _dataMap[unfinishedId].second;
		if (pOrder->instrumentId == instrumentId_ && pOrder->longShort == longShort_)
		{
			deleteOrder(*pOrder);
		}
	}
}

void OrderDataModel::deleteOrderByInstrumentAndPrice(QString instrumentId_, LongShort longShort_, int price_)
{
	for (auto unfinishedId : _unfinishedOrderSet)
	{
		auto pOrder = _dataMap[unfinishedId].second;
		if (pOrder->instrumentId == instrumentId_ && pOrder->longShort == longShort_ && pOrder->orderPrice == price_)
		{
			deleteOrder(*pOrder);
		}
	}
}

void OrderDataModel::deleteAllOrders()
{
	auto finishSet = _unfinishedOrderSet;
	for (auto unfinishedId : finishSet)
	{
		auto pOrder = _dataMap[unfinishedId].second;
		deleteOrder(*pOrder);
	}
}

QString OrderDataModel::getLog()
{
	QString log = "";

	auto title = LOG_DATA_DELIMINATOR
		+ getFixLengthString("InternalOrderId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("OrderId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("InstrumentId", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("LongShort", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("OpenClose", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("OrderType", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("MatchCond.", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Price", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("VolOrg", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("VolTrd", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("VolTtl", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Status", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Error Message", 50, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("StrategyId", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Level", 5, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Portfolio", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("ExchangeId", 22, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("PlatformId", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("SourceId", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("LastTradedTime", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("LastUpdateTime", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Comments", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
	auto delimeter = getRepeatString('-', title.toLocal8Bit().length());

	log += getFixLengthString("下单记录", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
	log += delimeter + "\n" + title + "\n" + delimeter + "\n";

	for (auto order : _data)
	{
		log += order->getLog() + "\n";
	}
	log += delimeter + "\n";

	return log;
}

void OrderDataModel::sendExec(ExecData const& exec_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::ORDER);
	message->setByteProperty("Type", MANUAL_SEND_EXEC);

	message->setString("instrumentId", exec_.instrumentId.toStdString());

	message->setInt("volume", exec_.volume);
	message->setByte("execType", static_cast<unsigned char>(exec_.execType));
	message->setByte("openClose", static_cast<unsigned char>(exec_.openClose));
	message->setByte("exchangeId", static_cast<unsigned char>(exec_.exchangeId));
	message->setByte("platformId", static_cast<unsigned char>(exec_.platformId));
	_producer->send(message.get());
}

void OrderDataModel::deleteExec(ExecData const& exec_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::ORDER);
	message->setByteProperty("Type", MANUAL_DELETE_EXEC);
	message->setString("instrumentId", exec_.instrumentId.toStdString());
	message->setString("execId", exec_.execId.toStdString());
	message->setInt("internalExecId", exec_.internalExecId);
	_producer->send(message.get());
}