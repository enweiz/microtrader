#define CRYPTOPP_ENABLE_NAMESPACE_WEAK 1

#include "ClientService.h"
#include <log4cplus/loggingmacros.h>
#include "functions.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "OrderService.h"
#include "StrategyManager.h"
#include "QuoteService.h"


using namespace std;
using namespace std::chrono;

ClientService::ClientService() 
{
    _logger = log4cplus::Logger::getInstance(stringToTString("ClientService"));
	LOG4CPLUS_INFO(_logger, "客户端服务开始初始化……");
	setupMessageProcessor();
    for (int i = 0; i < MAX_CLIENT_NUM; ++i)
        _clients[i] = ClientInfo{};
	LOG4CPLUS_INFO(_logger, "客户端服务初始化成功……");
}

bool ClientService::start(bool restartIfRunning_)
{
	try
	{
		if (_isRunning)
		{
			if (restartIfRunning_) return restart(); else return true;
		}
		_isRunning = true;
		_serviceThread = thread(&ClientService::run, this);
		LOG4CPLUS_INFO(_logger, "客户端服务启动成功！");
		return true;
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "客户端服务启动失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "客户端服务启动失败！");
	}
	return false;
}

bool ClientService::stop()
{
	try
	{
		_isRunning = false;
		if (_serviceThread.joinable()) _serviceThread.join();
		return true;
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "客户服务停止失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "客户服务停止失败！");
	}
	return false;
}

bool ClientService::restart()
{
	if (stop()) return start(); else return false;
}

ClientService& ClientService::getInstance()
{
    static ClientService instance;
    return instance;
}

ClientService::~ClientService()
{
	stop();
}

int ClientService::login(string username_, string password_, int clientId_)
{
    try 
    {
        for (int i = 0; i < MAX_CLIENT_NUM; ++i)
        {
			auto& clientInfo = _clients[i];
            if (clientInfo.clientId == clientId_)
            {
				if (clientInfo.username == username_)
				{
					LOG4CPLUS_INFO(_logger, "客户端id：" << clientId_ << "已登陆！客户编号：" << i);
					std::cerr << "客户端id：" << to_string(clientId_) << "重连" << std::endl;
					clientInfo.usercondition = LOGGED_IN;
					_logoutCountMap[clientId_]++;
					return i;
				}
				else
				{
					clientInfo.clientId = UNINITIALIZED_INT;
					clientInfo.username = "";
					std::cerr << "客户名：" << username_ << "，客户端id：" << clientId_ << "注销，执行清理！" << std::endl;
					if (clientInfo.usertype == UserType::USER)
					{
						cleanUpOrders();
					}
					clientInfo.usertype = UserType::ILLEGAL;
					clientInfo.usercondition = LOGGED_OUT;
					LOG4CPLUS_INFO(_logger, "客户端id：" << clientId_ << "注销成功！客户编号：" << i << "，用户名：" << username_);
					break;
				}
            }
        }
        for (int i = 0; i < MAX_CLIENT_NUM; ++i)
        {
            if (_clients[i].clientId == UNINITIALIZED_INT)
            {
				auto usertype = loginCheck(username_, password_);
				if (usertype != UserType::ILLEGAL)
				{
					auto& clientInfo = _clients[i];
					LOG4CPLUS_INFO(_logger, "客户端id：" << clientId_ << "登陆成功！客户编号：" << i);
					clientInfo.clientId = clientId_;
					clientInfo.username = username_;
					clientInfo.lastReceiveTime = steady_clock::now();//从登录开始计时收取心跳
					clientInfo.lastHeartbeatCount = -1;
					clientInfo.usertype = usertype;
					clientInfo.usercondition = LOGGED_IN;
					if (_logoutCountMap.find(clientId_) != _logoutCountMap.end())
					{
						_logoutCountMap[clientId_]++;
					}
					else
					{
						_logoutCountMap[clientId_] = 0;
					}
					return i;
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "无法登陆，客户端id：" << clientId_ << "！无效的用户名或密码！");
					return -1;
				}
            }
        }
        LOG4CPLUS_ERROR(_logger, "无法登陆，客户端id：" << clientId_ << "，因为已达到最大用户数！");
    }
    catch (exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "客户端id：" << clientId_ << "登陆出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "客户端id：" << clientId_ << "登陆出现异常！");
    }

    return -1;
}

int ClientService::logout(int clientId_, std::string username_)
{
	for (int i = 0; i < MAX_CLIENT_NUM; ++i)
	{
		if (_clients[i].clientId == clientId_)
		{
			if (_clients[i].username == username_)
			{
				_clients[i].clientId = UNINITIALIZED_INT;
				_clients[i].username = "";
				std::cerr << "客户名：" << username_ << "，客户端id：" << clientId_ << "登出，执行清理！" << std::endl;
				if (_clients[i].usertype == UserType::USER)
				{
					cleanUpOrders();
				}
				_clients[i].usertype = UserType::ILLEGAL;
				_clients[i].usercondition = LOGGED_OUT;
				LOG4CPLUS_INFO(_logger, "客户端id：" << clientId_ << "登出成功！客户编号：" << i << "，用户名：" << username_);
				return i;
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "客户端id：" << clientId_ << "登出失败！客户编号：" << i << "，用户名与记录不符：" << _clients[i].username);
				return -1;
			}
		}
	}
	return -1;
}

UserType ClientService::loginCheck(string username_, string password_)
{
	//magic string
	if (username_ == "user" && password_ == "EE11CBB19052E40B07AAC0CA060C23EE")
	{
		std::cerr << "用户账号：" << username_ << "成功登录。" << std::endl;
		return UserType::USER;
	}
	else if (username_ == "monitor" && password_ == "E3125364A4B0D3325111C561FCA98A87")
	{
		std::cerr << "监控账号：" << username_ << "成功登录。" << std::endl;
		return UserType::MONITOR;
	}
	else if (username_ == "debug" && password_ == "AD42F6697B035B7580E4FEF93BE20B4D")
	{
		std::cerr << "测试账号：" << username_ << "成功登录。" << std::endl;
		return UserType::DEBUG;
	}
	else
	{
		return UserType::ILLEGAL;
	}
}

void ClientService::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(CLIENT_MESSAGE)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void ClientService::run()
{
    while (_isRunning)
    {
        try
        {
            unique_ptr<Message>  message = unique_ptr<Message>(_consumer->receiveNoWait());
            while (message) 
            {
                onMessage(message.get());
                message.reset(_consumer->receiveNoWait());
            }
            runSend();
            runReceive();
        }
        catch (CMSException& e)
        {
            LOG4CPLUS_ERROR(_logger, "CMSException occured when running:" << e.getMessage());
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger, "Exception occured when running:" << ex.what());
        }
        catch (...)
        {
            LOG4CPLUS_ERROR(_logger, "Exception occured when running...");
        }

        this_thread::sleep_for(100ms);
    }
}

void ClientService::runSend()
{
    auto nowTime = steady_clock::now();
    if (duration_cast<milliseconds>(nowTime - _lastSendTime).count() < _heartBeatPeriod)
    {
        return;
    }
    else
    {
        _lastSendTime = nowTime;
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (int)MessageGroup::CLIENT_MESSAGE);
        message->setByteProperty("Type", SERVER_HEARTBEAT);
        message->setLong("heartBeatCount", _heartBeatCount++);//用于客户端测量丢包情况
        message->setInt("serverCondition", _serverCondition);//用于广播服务端状态
        _producer->send(_destinationS2C.get(), message.get());
    }
}

void ClientService::onMessage(const Message* message_)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case CLIENT_LOGIN:
		handleClientLoginRequest(mapMessage);
		break;
	case CLIENT_HEARTBEAT:
		handleClientHeartbeat(mapMessage);
		break;
	case CLIENT_LOGOUT:
		handleClientLogoutRequest(mapMessage);
		break;
	case EMERGENCY_STOP:
		handleEmergencyStopRequest(mapMessage);
		break;
	default:
		break;
	}
}

void ClientService::handleClientHeartbeat(const MapMessage* mapMessage)
{
	try
	{
		if (mapMessage != nullptr)
		{
			int clientId = mapMessage->getInt("userId");
			for (int i = 0; i < MAX_CLIENT_NUM; ++i)
			{
				if (_clients[i].clientId == clientId)
				{
					_clients[i].lastReceiveTime = steady_clock::now();
					_clients[i].lastHeartbeatCount = mapMessage->getLong("heartBeatCount");
					//LOG4CPLUS_DEBUG(_logger, "客户端心跳, userid: " << _users[i].userId << ",hbcount: " << _users[i].lastHeartbeatCount);
					return;
				}
			}

			//收到了未在客户端列表中的客户端心跳的处理
			unique_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (int)MessageGroup::CLIENT_MESSAGE);
			message->setByteProperty("Type", SERVER_LOGOUT_NOTICE);
			message->setLong("userId", clientId);
			if (_logoutCountMap.find(clientId) == _logoutCountMap.end())
			{
				_logoutCountMap[clientId] = 0;
			}
			message->setInt("logoutCount", _logoutCountMap[clientId]);
			_producer->send(_destinationS2C.get(), message.get());
			LOG4CPLUS_INFO(_logger, "要求客户端重登！客户端id：" << clientId << ", 重登标识符：" << _logoutCountMap[clientId]);
		}
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端心跳时出错！原因：" << e.getMessage().c_str());
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端心跳时出错！原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端心跳时出错！");
	}
}

void ClientService::runReceive()
{
	try
    {
        auto nowTime = steady_clock::now();
        for (int i = 0; i < MAX_CLIENT_NUM; ++i)
        {
            if (_clients[i].clientId != UNINITIALIZED_INT)
            {
                if (duration_cast<milliseconds>(nowTime - _clients[i].lastReceiveTime).count() > _timeoutPeriod)
                {
                    LOG4CPLUS_INFO(_logger, "客户端心跳超时, 客户端id：" << _clients[i].clientId);
                    std::cerr << "客户端id：" << to_string(_clients[i].clientId) << "，用户名:" << _clients[i].username << ",心跳停止！" << std::endl;
                    logout(_clients[i].clientId, _clients[i].username);
                }
            }
        }
    }
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception: " << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Exception: ... ");
	}
}

void ClientService::handleClientLoginRequest(const MapMessage* mapMessage)
{
	try
	{
		if (mapMessage != nullptr)
		{
            unique_ptr<Destination> tmpDest(mapMessage->getCMSReplyTo()->clone());
			int clientId = mapMessage->getInt("requestId");
			string userName = mapMessage->getString("username");
			string password = mapMessage->getString("password");
			int clientNum = login(userName, password, clientId);
            
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)CLIENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)CLIENT_LOGIN);
            message->setByte("response", (unsigned char)(clientNum >= 0 ? RESPONSE_SUCCESS : RESPONSE_FAILURE));
            message->setInt("clientId", clientNum);
            message->setByte("userType", (unsigned char)_clients[clientNum].usertype);
            _producer->send(tmpDest.get(), message.get());
		}
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登录请求时出错！原因：" << e.getMessage().c_str());
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登录请求时出错！原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登录请求时出错！");
	}
}

void ClientService::handleClientLogoutRequest(const MapMessage* mapMessage)
{
	try
	{
		if (mapMessage != nullptr)
		{
            unique_ptr<Destination> tmpDest(mapMessage->getCMSReplyTo()->clone());
			int clientId = mapMessage->getInt("requestId");
			string username = mapMessage->getString("username");
			int clientNum = logout(clientId, username);

            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)CLIENT_MESSAGE);
            message->setByteProperty("Type", (unsigned char)CLIENT_LOGOUT);
            message->setByte("response", (unsigned char)(clientNum >= 0 ? RESPONSE_SUCCESS : RESPONSE_FAILURE));
            _producer->send(tmpDest.get(), message.get());
		}
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登出请求时出错！原因：" << e.getMessage().c_str());
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登出请求时出错！原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端登出请求时出错！");
	}
}

void ClientService::cleanUpOrders()
{
	StrategyManager::getInstance().stopAllStrategies();
	std::cerr << "所有策略已停止！" << std::endl;
	OrderService::getInstance().deleteAllOrders();
	QuoteService::getInstance().deleteAllManualQuotes();
	std::cerr << "全部未完成单已撤！" << std::endl;
	LOG4CPLUS_INFO(_logger, "成功执行客户端断开清理！");
}

void ClientService::handleEmergencyStopRequest(const MapMessage* mapMessage)
{
	try
	{
		if (mapMessage != nullptr)
		{
			int clientId = mapMessage->getInt("userId");
			std::cerr << "客户端id：" << to_string(clientId) << "紧急制动！" << std::endl;
			cleanUpOrders();
			LOG4CPLUS_INFO(_logger, "客户端请求紧急制动！客户端id：" << clientId);
		}
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端紧急制动请求时出错！原因：" << e.getMessage().c_str());
	}
	catch (exception &ex)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端紧急制动请求时出错！原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端紧急制动请求时出错！");
	}
}

void ClientService::Mayday(ServerCondition mayday_)
{
	if (mayday_ > ServerCondition::NORMAL)
	{
		LOG4CPLUS_WARN(_logger, "收到紧急状态信号！！！->" << SEVER_CONDITION[mayday_]);
		_serverCondition = mayday_;
		cout << "致命错误，收到紧急状态信号: " << SEVER_CONDITION[mayday_] << endl;
		if (mayday_ != ServerCondition::TRADE_DISCONNECT)
		{
			cleanUpOrders();
		}
	}
}
