#include "TradingTimeManager.h"

#include <QSettings>
#include <QMessageBox>
#include <QCoreApplication>
#include <QAbstractButton>

using namespace std;
TradingTimeManager::TradingTimeManager(QObject* parent)
{
	setupMQSession();
}

void TradingTimeManager::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::PERSISTENT);
}

bool TradingTimeManager::initializeData()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", static_cast<unsigned char>(MessageGroup::TRADING_TIME));
	message->setByteProperty("Type", QUERY_ALL_EXCHANGE_TIMES);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	//QMessageBox messageBox;
	//messageBox.setText("Initializing Exchange Times...");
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
				_offsetCFFEX = message->getLong("CFFEX") - QDateTime::currentDateTime().toSecsSinceEpoch();
				_offsetDCE = message->getLong("DCE") - QDateTime::currentDateTime().toSecsSinceEpoch();
				_offsetCZCE = message->getLong("CZCE") - QDateTime::currentDateTime().toSecsSinceEpoch();
				_offsetSHFE = message->getLong("SHFE") - QDateTime::currentDateTime().toSecsSinceEpoch();
				_offsetSSE = message->getLong("SSE") - QDateTime::currentDateTime().toSecsSinceEpoch();
				_offsetSZSE = message->getLong("SZSE") - QDateTime::currentDateTime().toSecsSinceEpoch();
				return true;
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		return false;
	}
}
