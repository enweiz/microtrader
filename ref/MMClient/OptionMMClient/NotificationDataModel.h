#pragma once
#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QTextStream>
#include <QAbstractButton>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>

struct NotificationData
{
	int notificationId;
	QString notificationServer;
	QString notificationType;
	QString notificationMessage;
	QString notificationTimestamp;

	QString toString()
	{
		QString ret;
		QTextStream ss(&ret);
		ss << "notificationId" << LEVEL_3_DELIMINATOR << notificationId << LEVEL_2_DELIMINATOR
			<< "notificationServer" << LEVEL_3_DELIMINATOR << notificationServer << LEVEL_2_DELIMINATOR
			<< "notificationType" << LEVEL_3_DELIMINATOR << notificationType << LEVEL_2_DELIMINATOR
			<< "notificationMessage" << LEVEL_3_DELIMINATOR << notificationMessage << LEVEL_2_DELIMINATOR
			<< "notificationTimestamp" << LEVEL_3_DELIMINATOR << notificationTimestamp;
		return ret;
	}
};

enum class NotificationColumnHeader
{
	ID,
	SERVER,
	TYPE,
	MESSAGE,
	TIMESTAMP,

	//Count the total numer of columns
	Count
};

class NotificationDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static NotificationDataModel & getInstance()
	{
		static NotificationDataModel instance;
		return instance;
	}
	virtual ~NotificationDataModel() {};

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	void onDataGet(NotificationData const& newNotification_);

	bool initializeData();

private:
	NotificationDataModel(QObject *parent = Q_NULLPTR);
	NotificationDataModel(NotificationDataModel & other_) = delete;
	NotificationDataModel(NotificationDataModel const& other_) = delete;
	NotificationDataModel& operator=(NotificationDataModel const& rhs) = delete;

	static const QMap<NotificationColumnHeader, QString> headerText;

	QVector<NotificationData> _data;
	QMap<int, int> _dataMap;
	bool _isDataInitialized = false;

	void setupMQSession();
	void onMessage(cms::Message const*);
	NotificationData parseMessage(cms::MapMessage const*);

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;
};