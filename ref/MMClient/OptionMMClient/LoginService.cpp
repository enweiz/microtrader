#define CRYPTOPP_ENABLE_NAMESPACE_WEAK 1
#include "LoginService.h"
#include "UserLogin.h"
#include "MessageService.h"
#include "OptionMMClient.h"

#include <QNetworkInterface>
#include <QSettings>
#include <QApplication>
#include <QAbstractButton>
#include <QThread>
#include <QTimer>

#include <md5.h>
#include <hex.h>

using namespace std;
using namespace std::chrono;
using namespace CryptoPP;

LoginService::LoginService(QObject *parent) : QObject(parent)
{
	setupMQSession();

	_receiveMessageTimer = new QTimer(this);
	_sendHeartBeatTimer = new QTimer(this);
	_checkHeartBeatTimer = new QTimer(this);

	_receiveMessageTimer->setInterval(100);
	_sendHeartBeatTimer->setInterval(_heartBeatPeriod);
	_checkHeartBeatTimer->setInterval(_heartBeatPeriod);

	connect(_receiveMessageTimer, &QTimer::timeout, this, &LoginService::receiveMQMessage);
	connect(_sendHeartBeatTimer, &QTimer::timeout, this, &LoginService::runSend);
	connect(_checkHeartBeatTimer, &QTimer::timeout, this, &LoginService::runReceive);

	QHostAddress localAddress;
	for (auto& address : QNetworkInterface::allAddresses())
	{
		if (address.protocol() == QAbstractSocket::IPv4Protocol && address != QHostAddress(QHostAddress::LocalHost))
			localAddress = address;
	}
	_intIp = localAddress.toIPv4Address();
}

bool LoginService::logOut()
{
	if (!_loggedInFlag) return true;
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::CLIENT_MANAGEMENT);
	message->setByteProperty("Type", CLIENT_LOGOUT);
	message->setInt("requestId", _intIp);
	message->setString("username", _username);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());

	try
	{
		unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receive(3000)));
		if (message)
		{
			RespondResult result = static_cast<RespondResult>(message->getByte("response"));
			switch (result)
			{
			case RespondResult::RESPONSE_SUCCESS:
				return true;
			default:
				return false;
			}
		}
		else
		{
			return false;
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
}

bool LoginService::start()
{
	try
	{
		_receiveMessageTimer->start();
		_sendHeartBeatTimer->start();
		_checkHeartBeatTimer->start();
		return true;
	}
	catch (const exception &e)
	{
		//可弹出窗口
	}
	catch (...)
	{
		//可弹出窗口
	}
	return false;
}

bool LoginService::stop()
{
	try
	{
		return true;
	}
	catch (const exception &e)
	{
		//可弹出窗口
	}
	catch (...)
	{
		//可弹出窗口
	}
	return false;
}

bool LoginService::restart()
{
	if (stop()) return start(); else return false;
}

void LoginService::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::CLIENT_MANAGEMENT).toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool LoginService::getMeLogIn()
{
	while (true)
	{
		QString username, password;

		auto userLogin = make_unique<UserLogin>(username, password);
		int result = userLogin->exec();

		if (result == QDialog::Accepted)
		{
			_username = username.toStdString();
			string hashedPassword = password.toStdString();
			Weak::MD5 hash;
			CryptoPP::byte digest[Weak::MD5::DIGESTSIZE];
			hash.CalculateDigest(digest, (CryptoPP::byte*)hashedPassword.c_str(), hashedPassword.length());
			HexEncoder encoder;
			string outputPassword;
			encoder.Attach(new StringSink(outputPassword));
			encoder.Put(digest, sizeof(digest));
			encoder.MessageEnd();

			unique_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (int)MessageGroup::CLIENT_MANAGEMENT);
			message->setByteProperty("Type", CLIENT_LOGIN);
			message->setInt("requestId", _intIp);
			message->setString("username", username.toStdString());
			message->setString("password", outputPassword);
			unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
			unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
			message->setCMSReplyTo(tmpQueue.get());
			_producer->send(message.get());

			QMessageBox messageBox;
			messageBox.setText("User login...");
			messageBox.setWindowTitle("Login");
			messageBox.setStandardButtons(QMessageBox::Cancel);
			messageBox.show();

			auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
			{
				if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
					tmpConsumer->close();
			};
			connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);

			bool replyGot = false;
			try
			{
				while (!replyGot)
				{
					unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
					if (message)
					{
						RespondResult result = static_cast<RespondResult>(message->getByte("response"));
						replyGot = true;
						switch (result)
						{
						case RespondResult::RESPONSE_SUCCESS:
							CLIENT_ID = message->getInt("clientId"); 
							_userType = static_cast<UserType>(message->getByte("userType"));
							_lastReceiveTime = steady_clock::now();
							_loggedInFlag = true;
							start();
							return true;
						default:
							break;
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
		}
		else
		{
			return false;
		}
	}
	return true;
}

void LoginService::onMessage(const cms::Message* message)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case SERVER_HEARTBEAT:
		handleServerHeartbeat(mapMessage);
		break;
	case SERVER_LOGOUT_NOTICE:
		handleServerLogoutNotice(mapMessage);
	default:
		break;
	}
}

void LoginService::handleServerHeartbeat(const cms::MapMessage* mapMessage)
{
	if (_loggedInFlag)
	{
		auto nowTime = steady_clock::now();
		_lastReceiveTime = nowTime;
		_lastServerHeartBeatCount = mapMessage->getLong("heartBeatCount");
		ServerCondition serverCondition = (ServerCondition)mapMessage->getInt("serverCondition");
		if (serverCondition > ServerCondition::NORMAL && serverCondition != _knownServerCondition)
		{
			QMessageBox messageBox;
			messageBox.setWindowTitle("Server FATAL ERROR!");
			messageBox.setText(QString("Server FATAL ERROR: ") + ServerConditionText[serverCondition] + QString("\nPress Abort to exit, press Ignore to go on..."));
			messageBox.setStandardButtons(QMessageBox::StandardButton::Ignore | QMessageBox::StandardButton::Abort);
			messageBox.setDefaultButton(QMessageBox::Abort);
			messageBox.setModal(true);
			if (messageBox.exec() == QMessageBox::Ignore)
			{
				_knownServerCondition = serverCondition;
			}
			else
			{
				//OptionMMClient::getInstance().doClose();
				exit(1);
			}
		}
	}
}

void LoginService::handleServerLogoutNotice(const cms::MapMessage* mapMessage)
{
	int clientIdToLogout = mapMessage->getLong("userId");
	if (clientIdToLogout == _intIp && _loggedInFlag)
	{
		int logoutCount = mapMessage->getInt("logoutCount");
		if (logoutCount != _logoutCount)
		{
			_loggedInFlag = false;
			_logoutCount = logoutCount;
			QMessageBox messageBox;
			messageBox.setWindowTitle("Logged out");
			messageBox.setText("You have been logged out...\nPress Yes to log in, press No to exit...");
			messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
			messageBox.setDefaultButton(QMessageBox::Yes);
			messageBox.setModal(true);
			if (messageBox.exec() == QMessageBox::Yes)
			{
				getMeLogIn();
			}
			else
			{
				//OptionMMClient::getInstance().doClose();
				exit(1);
			}
		}
	}
}

void LoginService::runSend()
{
	auto nowTime = steady_clock::now();
	if (duration_cast<milliseconds>(nowTime - _lastSendTime).count() >= _heartBeatPeriod)
	{
		_lastSendTime = nowTime;
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (int)MessageGroup::CLIENT_MANAGEMENT);
		message->setByteProperty("Type", CLIENT_HEARTBEAT);
		message->setInt("userId", _intIp);
		message->setLong("heartBeatCount", _selfHeartBeatCount++);
		_producer->send(message.get());
	}
}

void LoginService::runReceive()
{
	if (_loggedInFlag)
	{
		auto nowTime = steady_clock::now();
		if (duration_cast<milliseconds>(nowTime - _lastReceiveTime).count() >= _timeoutPeriod)
		{
			QMessageBox::warning(0, "Disconnected", "Lost connection to server...", QMessageBox::Ok);
			//OptionMMClient::getInstance().doClose();
			exit(1);
		}
	}
}

void LoginService::receiveMQMessage()
{
	unique_ptr<Message> message(_consumer->receiveNoWait());
	if (message)
	{
		onMessage(message.get());
	}
}

void LoginService::onEmergencyStop()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());		
	message->setByteProperty("Group", (int)MessageGroup::CLIENT_MANAGEMENT);
	message->setByteProperty("Type", EMERGENCY_STOP);
	message->setInt("userId", _intIp);
	_producer->send(message.get());
}