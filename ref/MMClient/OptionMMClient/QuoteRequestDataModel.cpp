#include "QuoteRequestDataModel.h"

#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "AbnormalNoticeDataModel.h"
#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>

using namespace std;
using namespace cms;

const QMap<QuoteRequestColumnHeader, QString> QuoteRequestDataModel::headerText
{
	{ QuoteRequestColumnHeader::INSTRUMENT_ID, "Instrument ID" },
	{ QuoteRequestColumnHeader::QUOTE_REQUEST_ID, "Request ID" },
	{ QuoteRequestColumnHeader::REQUESTED_TIME, "Time" },
	{ QuoteRequestColumnHeader::RESPONSED_FLAG, "Responsed" },
};

QuoteRequestDataModel::QuoteRequestDataModel(QObject *parent)
	: QAbstractTableModel(parent)
{
	connect(this, &QuoteRequestDataModel::dataUpdated, this, &QuoteRequestDataModel::onDataUpdate, Qt::QueuedConnection);
	setupMQSession();
}

int QuoteRequestDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int QuoteRequestDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(QuoteRequestColumnHeader::Count);
}

QVariant QuoteRequestDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole)
	{
		auto column = static_cast<QuoteRequestColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		switch (column)
		{
		case QuoteRequestColumnHeader::INSTRUMENT_ID:
			return rowData->instrumentId;
		case QuoteRequestColumnHeader::QUOTE_REQUEST_ID:
			return rowData->quoteRequestId;
		case QuoteRequestColumnHeader::REQUESTED_TIME:
			return rowData->requestedTime;
		case QuoteRequestColumnHeader::RESPONSED_FLAG:
			return rowData->responsedFlag;
		default:
			break;
		}
	}
	else if (role == Qt::TextColorRole)
	{
		auto column = static_cast<QuoteRequestColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		switch (column)
		{
		case QuoteRequestColumnHeader::RESPONSED_FLAG:
			if (!rowData->responsedFlag)
				return QColor(Qt::red);
			else
				return QColor(Qt::black);
		default:
			break;
		}
	}
	else if (role == Qt::UserRole)
	{
		std::shared_ptr<QuoteRequestData> rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	return QVariant();
}

QVariant QuoteRequestDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<QuoteRequestColumnHeader>(section)];
	}
	return QVariant();
}

Qt::ItemFlags QuoteRequestDataModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index);
}

void QuoteRequestDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::QUOTE).toStdString()));
	_consumer->setMessageListener(this);
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool QuoteRequestDataModel::initializeData()
{
	using namespace std;
	beginResetModel();
	_data.clear();
	_dataMap.clear();
	_statDataMap.clear();

	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));

	/*QMessageBox messageBox;
	messageBox.setText("Initializing Quote Request...");
	messageBox.setWindowTitle("Initializing");
	messageBox.setStandardButtons(QMessageBox::Cancel);
	messageBox.show();
	auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	{
		if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
			tmpConsumer->close();
	};
	connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);*/

	unique_ptr<MapMessage> queryAllQuoteRequestsMessage(session->createMapMessage());
	queryAllQuoteRequestsMessage->setByteProperty("Group", static_cast<int>(MessageGroup::QUOTE));
	queryAllQuoteRequestsMessage->setByteProperty("Type", QUERY_ALL_QUOTE_REQUESTS);
	queryAllQuoteRequestsMessage->setCMSReplyTo(tmpQueue.get());
	_producer->send(queryAllQuoteRequestsMessage.get());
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

void QuoteRequestDataModel::onDataUpdate(std::shared_ptr<QuoteRequestData> newData_)
{
	if (_dataMap.contains(newData_->quoteRequestId))
	{
		auto rowIndex = _dataMap[newData_->quoteRequestId];
		auto& oldQuoteRequest = _data[rowIndex];
		if (!oldQuoteRequest->responsedFlag && newData_->responsedFlag)
		{
			oldQuoteRequest->responsedFlag = true;

			_statDataMap[newData_->instrumentId].responsedQuoteRequestNum++;
			
			emit dataChanged(index(rowIndex, 0), index(rowIndex, static_cast<int>(QuoteRequestColumnHeader::Count) - 1), { Qt::DisplayRole, Qt::TextColorRole });
		}
	}
	else
	{
		_statDataMap[newData_->instrumentId].responsedQuoteRequestNum += newData_->responsedFlag;
		_statDataMap[newData_->instrumentId].totalQuoteRequestNum++;

		beginInsertRows(QModelIndex(), _data.size(), _data.size());
		_dataMap[newData_->quoteRequestId] = _data.size();
		_data.push_back(newData_);
		endInsertRows();

		emit gotQuoteRequest();
	}

	// 非持续报价 [6/8/2020 liujl5]
	AbnormalNoticeDataModel::getInstance().setNonContinuousQuote(newData_->instrumentId);
}

std::shared_ptr<QuoteRequestData> QuoteRequestDataModel::parseMessage(cms::MapMessage const* message_)
{
	using namespace std;
	shared_ptr<QuoteRequestData> rowData = make_shared<QuoteRequestData>();

	rowData->instrumentId = QString::fromStdString(message_->getString("instrumentId"));
	rowData->quoteRequestId = QString::fromStdString(message_->getString("quoteRequestId"));
	rowData->requestedTime = QString::fromStdString(message_->getString("requestedTime"));
	rowData->responsedFlag = message_->getBoolean("responsedFlag");

	return rowData;
}

void QuoteRequestDataModel::onMessage(cms::Message const* message_)
{
	using namespace std;
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	RespondResult result;
	switch (type)
	{
	case PUBLISH_QUOTE_REQUEST:
		emit dataUpdated(parseMessage(dynamic_cast<MapMessage const*>(mapMessage->clone())));
		break;
	default:
		break;
	}
}

QuoteRequestStat QuoteRequestDataModel::getQuoteResponseStatData(QString instrumentId_)
{
	if (!_statDataMap.contains(instrumentId_))
	{
		_statDataMap[instrumentId_] = QuoteRequestStat();
	}
	return _statDataMap[instrumentId_];
}