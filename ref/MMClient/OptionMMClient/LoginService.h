#pragma once
#include <QThread>
#include <QObject>
#include <QTimer>
#include <QMap>
#include <activemq/library/ActiveMQCPP.h>
#include <activemq/core/ActiveMQConnectionFactory.h>
#include <activemq/util/Config.h>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/TextMessage.h>
#include <cms/BytesMessage.h>
#include <cms/MapMessage.h>
#include <cms/ExceptionListener.h>
#include <cms/MessageListener.h>
#include <thread>
#include <chrono>

enum class UserType
{
	Illegal,
	User,
	Monitor,
};

enum ServerCondition
{
	NORMAL,
	QUOTE_DISCONNECT,
	TRADE_DISCONNECT,
	INTERNAL_ORDER_ID_ALMOST_EXHAUSTED,
};

const QMap<ServerCondition, QString> ServerConditionText
{
	{ ServerCondition::NORMAL, "Normal" },
	{ ServerCondition::QUOTE_DISCONNECT, "Quote disconnect" },
	{ ServerCondition::TRADE_DISCONNECT, "Trade disconnect" },
	{ ServerCondition::INTERNAL_ORDER_ID_ALMOST_EXHAUSTED, "Internal Order Id Almost Exhausted" },
};

class LoginService : public QObject
{
	Q_OBJECT

public:
	static LoginService& getInstance()
	{
		static LoginService instance;
		return instance;
	}
	virtual ~LoginService() = default;

	bool start();
	bool stop();
	bool restart();

	bool initialize();
	bool getMeLogIn();
	bool logOut();

	UserType getUserType() { return _userType; }

	virtual void onMessage(const cms::Message* message);

public slots:
	void onEmergencyStop();

signals:
	void logInSignal();

private:
	int _intIp = -1;
	int _logoutCount = -1;
	std::string _username;
	bool _loggedInFlag = false;

	LoginService(QObject *parent = Q_NULLPTR);
	LoginService(LoginService const& other_) = delete;
	LoginService(LoginService& other_) = delete;
	LoginService& operator=(LoginService const& rhs_) = delete;

	QTimer* _receiveMessageTimer = Q_NULLPTR;
	QTimer* _sendHeartBeatTimer = Q_NULLPTR;
	QTimer* _checkHeartBeatTimer = Q_NULLPTR;
	void runSend();
	void runReceive();
	void setupMQSession();

	void receiveMQMessage();

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	void handleServerHeartbeat(const cms::MapMessage* mapMessage);
	void handleServerLogoutNotice(const cms::MapMessage* mapMessage);

	std::chrono::steady_clock::time_point _lastReceiveTime;
	long long _lastServerHeartBeatCount;

	unsigned int _heartBeatPeriod = 500;//ms
	unsigned int _timeoutPeriod = 10000;//ms
	long long _selfHeartBeatCount = 0;
	std::chrono::steady_clock::time_point _lastSendTime;
	UserType _userType = UserType::Illegal;

	ServerCondition _knownServerCondition = ServerCondition::NORMAL;
};
