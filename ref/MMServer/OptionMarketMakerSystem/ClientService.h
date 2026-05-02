#pragma once
#include <iostream>
#include <atomic>
#include <vector>
#include <map>
#include <iterator>
#include <thread>
#include <string>
#include <chrono>
#include "MessagingService.h"
#include "LockFreeMPMCQueue.h"
#include "ommglobals.h"

using namespace std;

enum UserType
{
	ILLEGAL,
	USER,
	MONITOR,
	DEBUG,
};

enum UserCondition
{
	LOGGED_IN,
	LOGGED_OUT,
	TIME_OUT,
	UNINITIALIZED,
};

static ccharpc SEVER_CONDITION[] = { "Normal", "Quote disconnect", "Trade disconnect", "Internal Order Id Almost Exhausted" };
enum ServerCondition
{
	NORMAL,
	QUOTE_DISCONNECT,
	TRADE_DISCONNECT,
	INTERNAL_ORDER_ID_ALMOST_EXHAUSTED,
};

struct ClientInfo
{
	int clientId = UNINITIALIZED_INT;//这一项与客户端ip有关，每个客户端不同
	chrono::steady_clock::time_point lastReceiveTime;
	long long lastHeartbeatCount = 0;
	string username = "";
	UserType usertype = ILLEGAL;
	UserCondition usercondition = UNINITIALIZED;
};

/* 一些相关文档：
 * https://stackoverflow.com/questions/17081131/how-can-a-shared-library-so-call-a-function-that-is-implemented-in-its-loader
 */
class ClientService
{
public:
    static ClientService& getInstance();

    // 客户端将IP地址作为clientId_
    // 返回[0, ~ MAX_CLIENT_NUM - 1]的客户号，返回-1代表login失败
	int login(std::string username_, std::string password_, int clientId_);
	int logout(int userId_, std::string username);

	bool start(bool restartIfRunning_ = true);
	bool stop();
	bool restart();

    // 单例实现规范
    void operator=(ClientService const& ) = delete;
    ClientService(ClientService const& ) = delete;
	
	void Mayday(ServerCondition mayday_);

private:
    ClientService();
    virtual ~ClientService();

	UserType loginCheck(std::string username_, std::string password_);

private:
	std::atomic<bool> _isRunning;
	std::thread _serviceThread;

    log4cplus::Logger   _logger;
    ClientInfo _clients[MAX_CLIENT_NUM];
    //std::map<std::string, ClientInfo> _loginInfo;
	std::map<int, int> _logoutCountMap;

	void onMessage(Message const* message_);

	//TODO: 从数据库读取用户数据
	//void loadFromDatabase();
    void run();
	void runSend();
	void runReceive();
	void setupMessageProcessor();

	unsigned int _heartBeatPeriod = 500;//ms
	unsigned int _timeoutPeriod = 8000;//ms

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	void handleClientLoginRequest(const MapMessage* mapMessage);
	void handleClientLogoutRequest(const MapMessage* mapMessage);
	void handleClientHeartbeat(const MapMessage* mapMessage);
	void handleEmergencyStopRequest(const MapMessage* mapMessage);

	void cleanUpOrders();
    std::chrono::steady_clock::time_point _lastSendTime = std::chrono::steady_clock::now();
    int _heartBeatCount = 0;

	ServerCondition _serverCondition = ServerCondition::NORMAL;
};

