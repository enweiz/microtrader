#include "TradeDataModel.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "Functions.h"
#include "PortfolioDataModel.h"

#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>
#include <memory>

using namespace std;

const QMap<TradeColumnHeader, QString> TradeDataModel::headerText
{
	{ TradeColumnHeader::TRADE_ID, "Trade ID" },
	{ TradeColumnHeader::ORDER_ID, "Order ID" },
	{ TradeColumnHeader::INSTRUMENT_ID, "Instrument ID" },
	{ TradeColumnHeader::INSTRUMENT_NAME, "Instrument Name" },
	{ TradeColumnHeader::TRADE_TIME, "Trade Time" },
	{ TradeColumnHeader::LONG_SHORT, "B/S" },
	{ TradeColumnHeader::OPEN_CLOSE, "O/C" },
	{ TradeColumnHeader::TRADED_PRICE, "Price" },
	{ TradeColumnHeader::TRADED_VOLUME, "Volume" },
	{ TradeColumnHeader::COMMENTS, "Comments" },
	{ TradeColumnHeader::STRATEGY_ID, "Strategy" },
	{ TradeColumnHeader::PORTFOLIO_ID, "Portfolio" },
};

QString TradeData::getLog()
{
	auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(instrumentId);

	QString log = LOG_DATA_DELIMINATOR;

	log += getFixLengthString(QString::number(tradeId), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(orderId, 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(instrumentId, 15, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(LongShortText[longShort], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(OpenCloseText[openClose], 13, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	auto price = instrumentData ? (double)tradedPrice / instrumentData->minTickMultiplier : 0.0;
	log += getFixLengthString(QString::number(price, 'f', 2), 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(volumeTraded), 6, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(tradeTime.toString("yyyy-MM-dd hh:mm:ss"), 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(comments, 20, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(QString::number(strategyId), 12, Qt::AlignRight) + LOG_DATA_DELIMINATOR;
	log += getFixLengthString(PortfolioDataModel::getInstance().getPortfolioById(portfolioId)->portfolioName, 10, Qt::AlignRight) + LOG_DATA_DELIMINATOR;

	return log;
}

TradeDataModel::TradeDataModel(QObject *parent)
	: QAbstractTableModel(parent)
{
	setupMQSession();
	_timer = new QTimer(this);
	_timer->setInterval(1);

	//  参考股票版使用_consumer->setMessageListener[8/3/2020 liujl5]
	//connect(_timer, &QTimer::timeout, this, &TradeDataModel::processMessage);
	connect(this, &TradeDataModel::dataGot, this, &TradeDataModel::onDataUpdate, Qt::QueuedConnection);
}

int TradeDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int TradeDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(TradeColumnHeader::Count);
}

QVariant TradeDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole)
	{
		auto column = static_cast<TradeColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		auto instrumentData = InstrumentDataModel::getInstance().getInstrumentById(rowData.instrumentId);
		switch (column)
		{
		case TradeColumnHeader::TRADE_ID:
			return rowData.tradeId;
		case TradeColumnHeader::ORDER_ID:
			return rowData.orderId;
		case TradeColumnHeader::INSTRUMENT_ID:
			return rowData.instrumentId;
		case TradeColumnHeader::INSTRUMENT_NAME:
			return instrumentData ? instrumentData->instrumentName : "";
		case TradeColumnHeader::LONG_SHORT:
			return LongShortText[rowData.longShort];
		case TradeColumnHeader::OPEN_CLOSE:
			return OpenCloseText[rowData.openClose];
		case TradeColumnHeader::TRADED_PRICE:
			return instrumentData ? (double)rowData.tradedPrice / instrumentData->minTickMultiplier : 0.0;
		case TradeColumnHeader::TRADE_TIME:
			return rowData.tradeTime.toString("yyyy-MM-dd hh:mm:ss");
		//case TradeColumnHeader::TOTAL_VOLUME:
		//	return rowData.volumeOriginalTotal;
		case TradeColumnHeader::TRADED_VOLUME:
			return rowData.volumeTraded;
		case TradeColumnHeader::COMMENTS:
			return rowData.comments;
		case TradeColumnHeader::STRATEGY_ID:
			return rowData.strategyId;
		case TradeColumnHeader::PORTFOLIO_ID:
			return rowData.portfolioId;
		default:
			break;
		}
	}
	return QVariant();
}

QVariant TradeDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<TradeColumnHeader>(section)];
	}
	return QVariant();
}

Qt::ItemFlags TradeDataModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}

bool TradeDataModel::initializeData()
{
	beginResetModel();
	_data.clear();
	_dataMap.clear();

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::TRADE));
	message->setByteProperty("Type", QUERY_TRADES);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());

	/*QMessageBox messageBox;
	messageBox.setText("Initializing Trades...");
	messageBox.setWindowTitle("Initializing");
	messageBox.setStandardButtons(QMessageBox::Cancel);
	messageBox.show();
	auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	{
		if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
			tmpConsumer->close();
	};
	connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);*/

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
				onDataGet(parseMessage(message.get()));
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	if (isLast)
	{
		int count = 0;
		for (auto trade : _data)
		{
			_dataMap[trade.tradeId] = count++;
		}
		_isDataInitialized = true;
		endResetModel();
		//  [8/3/2020 liujl5]
		//_timer->start();

		// 应该放到初始化完成之后，不然数据会走想onMessage,参考股票版setMessageListener[8/3/2020 liujl5]
		_consumer->setMessageListener(this);
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

void TradeDataModel::onDataGet(const TradeData &newData_)
{
	_data.push_back(newData_);

	auto pIns = InstrumentDataModel::getInstance().getInstrumentById(newData_.instrumentId);
	if (pIns)
	{
		_tradedVolumeStatMap[pIns->exchangeId][pIns->underlyingId][pIns->expiryDate] += newData_.volumeTraded;
	}
}

void TradeDataModel::onDataUpdate(const TradeData &newData_)
{
	if (_dataMap.contains(newData_.tradeId))
	{
		int row = _dataMap[newData_.tradeId];

		auto pIns = InstrumentDataModel::getInstance().getInstrumentById(newData_.instrumentId);
		if (pIns)
		{
			_tradedVolumeStatMap[pIns->exchangeId][pIns->underlyingId][pIns->expiryDate] += newData_.volumeTraded - _data[row].volumeTraded;
		}

		_data[row] = newData_;
		dataChanged(index(row, 0), index(row, columnCount() - 1));
	}
	else
	{
		beginInsertRows(QModelIndex(), _data.size(), _data.size());
		_data.push_back(newData_);
		_dataMap[newData_.tradeId] = _data.size() - 1;
		endInsertRows();

		auto pIns = InstrumentDataModel::getInstance().getInstrumentById(newData_.instrumentId);
		if (pIns)
		{
			_tradedVolumeStatMap[pIns->exchangeId][pIns->underlyingId][pIns->expiryDate] += newData_.volumeTraded;
		}
	}
	if (newData_.strategyId > -1)
	{
		emit tradeBeated();
	}
	else
	{
		emit tradeBeat();
	}
}

void TradeDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::TRADE).toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT); 
}

TradeData TradeDataModel::parseMessage(cms::MapMessage const* message_)
{
	TradeData trade;

	trade.tradeId = message_->getLong("tid");
	trade.orderId = QString::fromStdString(message_->getString("toid"));
	trade.instrumentId = QString::fromStdString(message_->getString("tiid"));
	trade.tradeTime = QDateTime::fromString(QString::fromStdString(message_->getString("tttime")), "yyyyMMddhhmmss");
	trade.longShort = static_cast<LongShort>(message_->getInt("tbs"));
	trade.openClose = static_cast<OpenClose>(message_->getInt("toc"));
	trade.tradedPrice = message_->getInt("ttrpr");
	//trade.volumeOriginalTotal = message_->getInt("tvot");
	trade.volumeTraded = message_->getInt("tvoltrd");
	trade.comments = QString::fromStdString(message_->getString("tcmns"));
	trade.strategyId = message_->getInt("tsid");
	trade.portfolioId = message_->getInt("tpid");

	return trade;
}

void TradeDataModel::onMessage(cms::Message const* message_)
{
	auto mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case PUBLISH_TRADE:
		//  [8/3/2020 liujl5]
		//onDataUpdate(parseMessage(mapMessage));
		emit dataGot(parseMessage(mapMessage));
		break;
	default:
		break;
	}
}

void TradeDataModel::processMessage()
{
	unique_ptr<Message> message(_consumer->receiveNoWait());
	if (message)
	{
		onMessage(message.get());
	}
}

int TradeDataModel::getTotalTradeVolumeToday(ExchangeId exchangeId_, QString underlying_, QDate expDate_)
{
	return _tradedVolumeStatMap[exchangeId_][underlying_][expDate_];
}

QString TradeDataModel::getLog()
{
	QString log = "";

	auto title = LOG_DATA_DELIMINATOR
		+ getFixLengthString("TradeId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("OrderId", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("InstrumentId", 15, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("LongShort", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("OpenClose", 13, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Price", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Volume", 6, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("TradeTime", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Comments", 20, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("StrategyId", 12, Qt::AlignCenter) + LOG_DATA_DELIMINATOR
		+ getFixLengthString("Portfolio", 10, Qt::AlignCenter) + LOG_DATA_DELIMINATOR;
	auto delimeter = getRepeatString('-', title.toLocal8Bit().length());

	log += getFixLengthString("成交记录", title.toLocal8Bit().length(), Qt::AlignCenter) + "\n";
	log += delimeter + "\n" + title + "\n" + delimeter + "\n";

	for(auto trade : _data)
	{
		log += trade.getLog() + "\n";
	}
	log += delimeter + "\n";

	return log;
}