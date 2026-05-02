#include "MessageService.h"
#include <thread>
#include <chrono>
#include <QVector>
#include <QTimer>
#include <QtConcurrent\qtconcurrentrun.h>
#include <chrono>
#include <QMap>
#include <QSettings>
#include <QMessageBox>

#include "functions.h"
#include "InstrumentDataModel.h"
#include "OptionMMClient.h"

using namespace std;

MessageService::MessageService(QObject *parent)
	: QObject(parent)
{
}

MessageService::~MessageService()
{
	stop();
}

MessageService::MessageService(int waitMillis_) :
	_connection(nullptr)
{
}

std::unique_ptr<cms::Session> MessageService::createSession(cms::Session::AcknowledgeMode ackMode)
{
	if (_connection == nullptr)
		throw "Connection Is Null";
	return unique_ptr<Session>(_connection->createSession(ackMode));
}


void MessageService::start()
{
	try
	{
		auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
		auto uri = settings->value("MessageService/uri").toString().toStdString();
		unique_ptr<ActiveMQConnectionFactory> connectionFactory(new ActiveMQConnectionFactory(uri));
		//connectionFactory->setOptimizeAcknowledge(true);
		_connection = connectionFactory->createConnection();
		_connection->start();
		_connection->setExceptionListener(this);
	}
	catch (CMSException& e)
	{

	}
}

void MessageService::stop()
{
	if (_connection) _connection->close();
}

void MessageService::onException(const CMSException& e AMQCPP_UNUSED)
{
	QMessageBox::warning(0, "onException", e.what(), QMessageBox::Ok);
	//OptionMMClient::getInstance().doClose();
	exit(1);
}
