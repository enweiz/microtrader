#include "NotificationDataModel.h"
#include "MessageService.h"
#include "QMessageBox"

#include <QSettings>
#include <QCoreApplication>

using namespace std;
using namespace cms;

const QMap<NotificationColumnHeader, QString> NotificationDataModel::headerText
{
	{ NotificationColumnHeader::ID, "Id" },
	{ NotificationColumnHeader::SERVER, "Server" },
	{ NotificationColumnHeader::TYPE, "Type" },
	{ NotificationColumnHeader::MESSAGE, "Message" },
	{ NotificationColumnHeader::TIMESTAMP, "Timestamp" },
};

NotificationDataModel::NotificationDataModel(QObject *parent) : QAbstractTableModel(parent)
{
	setupMQSession();
};

void NotificationDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::RISK_CONTROL_SETTING).toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::PERSISTENT);
}

NotificationData NotificationDataModel::parseMessage(cms::MapMessage const* mapMessage_)
{
	NotificationData notification;
	notification.notificationId = mapMessage_->getInt("id");
	notification.notificationServer = QString::fromStdString(mapMessage_->getString("server"));
	notification.notificationType = QString::fromStdString(mapMessage_->getString("type"));
	notification.notificationMessage = QString::fromStdString(mapMessage_->getString("message"));
	notification.notificationTimestamp = QString::fromStdString(mapMessage_->getString("timestamp"));
	return notification;
}

void NotificationDataModel::onMessage(Message const* message_)
{
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case PUBLISH_NOTIFICATION_MESSAGE:
		onDataGet(parseMessage(mapMessage));
		break;
	default:
		break;
	}
}

bool NotificationDataModel::initializeData()
{
	beginResetModel();
	_data.clear();
	_dataMap.clear();

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::RISK_CONTROL_SETTING);
	message->setByteProperty("Type", QUERY_ALL_NOTIFICATION_MESSAGE);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	auto listener = tmpConsumer->getMessageListener();
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	//string messageId = message->getCMSMessageID();

	//QMessageBox messageBox;
	//messageBox.setText("Initializing Notification...");
	//messageBox.setWindowTitle("Initializing");
	//messageBox.setStandardButtons(QMessageBox::Cancel);
	//messageBox.show();
	//auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	//{
	//	if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
	//		tmpConsumer->close();
	//};
	//connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);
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
		_isDataInitialized = true;
		endResetModel();
		_consumer->setMessageListener(this);
		return true;
	}
	else
	{
		endResetModel();
		return false;
	}
}

int NotificationDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int NotificationDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(NotificationColumnHeader::Count);
}

QVariant NotificationDataModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto column = static_cast<NotificationColumnHeader>(index.column());
		auto rowData = _data[index.row()];
		switch (column)
		{
		case NotificationColumnHeader::ID:
			return rowData.notificationId;
		case NotificationColumnHeader::SERVER:
			return rowData.notificationServer;
		case NotificationColumnHeader::TYPE:
			return rowData.notificationType;
		case NotificationColumnHeader::MESSAGE:
			return rowData.notificationMessage;
		case NotificationColumnHeader::TIMESTAMP:
			return rowData.notificationTimestamp;
		default:
			break;
		}
	}
	return QVariant();
}

QVariant NotificationDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<NotificationColumnHeader>(section)];
	}
	return QVariant();
}

void NotificationDataModel::onDataGet(NotificationData const& newNotification_)
{
	if (!_dataMap.contains(newNotification_.notificationId))
	{
		int lastRow = _data.size();
		beginInsertRows(QModelIndex(), lastRow, lastRow);
		_data.push_back(newNotification_);
		endInsertRows();
		_dataMap.insert(newNotification_.notificationId, lastRow);
	}
}