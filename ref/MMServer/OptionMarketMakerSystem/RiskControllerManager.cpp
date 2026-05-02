#include "RiskControllerManager.h"
#include "DatabaseManager.h"

#include <ctime>

using namespace std;
using namespace cms;

RiskControllerManager& RiskControllerManager::getInstance()
{
	static RiskControllerManager instance;
	return instance;
}

RiskControllerManager::RiskControllerManager()
{
	_logger = log4cplus::Logger::getInstance("RiskControllerManager");
}

RiskControllerManager::~RiskControllerManager()
{
    _isRunning = false;
    _future.get();
}

void RiskControllerManager::initialize()
{
	LOG4CPLUS_INFO(_logger, "风控因子管理器开始初始化……");
	refresh();
	setupMessageProcessor();
    _isRunning = true;
    _future = std::async(std::launch::async, &RiskControllerManager::run, this);
	LOG4CPLUS_INFO(_logger, "风控因子管理器初始化成功……");
}

void RiskControllerManager::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(RISK_CONTROL_SETTING)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void RiskControllerManager::send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_)
{
	try
	{
		_producer->send(dest_.get(), message_.get());
		LOG4CPLUS_INFO(_logger, "Message Sent: " << toString((MapMessage*)message_.get()));
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, e.what());
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, e.what());
	}
}

void RiskControllerManager::handleQueryParametersRequest(MapMessage const* message_)
{
	try
	{
        for (auto const& pair : _riskParamMap)
        {
            auto riskParam = pair.second;
            unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)RISK_CONTROL_SETTING);
            message->setByteProperty("Type", (unsigned char)PUBLISH_RISK_CONTROL_PARAMETERS);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setString("scope", riskParam.scope);
            message->setDouble("relativePriceLimit", riskParam.relativePriceLimit);
            message->setInt("absolutePriceLimit", riskParam.absolutePriceLimit);
            message->setInt("positionLimit", riskParam.positionLimit);
            message->setInt("volumeLimit", riskParam.volumeLimit);
            message->setBoolean("IsLast", false);
            send(tmpDest, message);
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)RISK_CONTROL_SETTING);
        message->setByteProperty("Type", (unsigned char)PUBLISH_RISK_CONTROL_PARAMETERS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        send(tmpDest, message);
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "反馈风控因子参数失败，原因：" << e.what());
	}
}

void RiskControllerManager::handleUpdateParametersRequest(MapMessage const* message_)
{
	try
	{
        string scope = message_->getString("scope");
        auto &riskParam = _riskParamMap[scope];
        riskParam.scope = scope;
		riskParam.relativePriceLimit = message_->getDouble("relativePriceLimit");
		riskParam.absolutePriceLimit = message_->getInt("absolutePriceLimit");
		riskParam.positionLimit = message_->getInt("positionLimit");
		riskParam.volumeLimit = message_->getInt("volumeLimit");
        DatabaseManager::getInstance().syncInsertOrUpdateRiskControllerParameters(riskParam);
		LOG4CPLUS_INFO(_logger, "更新风控因子:"
                << "scope=" << riskParam.scope
                << ",relativePriceLimit=" << riskParam.relativePriceLimit
                << ",absolutePriceLimit=" << riskParam.absolutePriceLimit
                << ",positionLimit=" << riskParam.positionLimit << ",volumeLimit=" << riskParam.volumeLimit);
        publishParameters(riskParam);
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "更新风控因子参数失败，原因：" << e.what());
	}
}

void RiskControllerManager::handleQueryNotificationRequest(MapMessage const* message_)
{
	try
    {
        for (auto& notification_ : _notificationData)
        {
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)RISK_CONTROL_SETTING);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_NOTIFICATION_MESSAGE);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setInt("id", notification_.id);
            message->setString("server", notification_.server);
            message->setString("type", notification_.type);
            message->setString("message", notification_.message);
            message->setString("timestamp", notification_.timestamp);
            message->setBoolean("IsLast", false);
            unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
            send(tmpDest, message);
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)RISK_CONTROL_SETTING);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_NOTIFICATION_MESSAGE);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        send(tmpDest, message);
    }
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "反馈风控因子参数失败，原因：" << e.what());
	}
}

void RiskControllerManager::processNotification(NotificationData const& notification_)
{
	_notificationData.push_back(notification_);

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::RISK_CONTROL_SETTING);
	message->setByteProperty("Type", PUBLISH_NOTIFICATION_MESSAGE);
	message->setInt("id", notification_.id);
	message->setString("server", notification_.server);
	message->setString("type", notification_.type);
	message->setString("message", notification_.message);
	message->setString("timestamp", notification_.timestamp);
	send(_destinationS2C, message);
}

void RiskControllerManager::pushOrderQuote(OrderQuote const& orderQuote_)
{
    _orderQuoteQueue.try_enqueue(orderQuote_);
}

void RiskControllerManager::onMessage(Message const* message_)
{
	LOG4CPLUS_INFO(_logger, "Get Message: " << toString(message_));
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case QUERY_RISK_CONTROL_PARAMETERS:
		handleQueryParametersRequest(mapMessage);
		break;
	case UPDATE_RISK_CONTROL_PARAMETERS:
		handleUpdateParametersRequest(mapMessage);
		break;
	case QUERY_ALL_NOTIFICATION_MESSAGE:
		handleQueryNotificationRequest(mapMessage);
		break;
	default:
		break;
	}
}

void RiskControllerManager::refresh()
{
    for (auto const& riskParam : DatabaseManager::getInstance().queryAllRiskControllerParameters())
    {
        _riskParamMap[riskParam.scope] = riskParam;
    }
}

double RiskControllerManager::getRelativePriceLimit(std::string scope_) const
{ 
    try
    {
        if (_riskParamMap.find(scope_) == _riskParamMap.end())
            return _riskParamMap.at("global").relativePriceLimit;
        return _riskParamMap.at(scope_).relativePriceLimit; 
    }
    catch(std::out_of_range const& e)
    {
        return 0;
    }
}

int RiskControllerManager::getAbsolutePriceLimit(std::string scope_) const
{ 
    try
    {
        if (_riskParamMap.find(scope_) == _riskParamMap.end())
            return _riskParamMap.at("global").absolutePriceLimit;
        return _riskParamMap.at(scope_).absolutePriceLimit; 
    }
    catch(std::out_of_range const& e)
    {
        return 0;
    }
}

int RiskControllerManager::getPositionLimit(std::string scope_) const
{ 
    try
    {
        if (_riskParamMap.find(scope_) == _riskParamMap.end())
            return _riskParamMap.at("global").positionLimit;
        return _riskParamMap.at(scope_).positionLimit; 
    }
    catch(std::out_of_range const& e)
    {
        return 0;
    }
}
int RiskControllerManager::getVolumeLimit(std::string scope_) const
{ 
    try
    {
        if (_riskParamMap.find(scope_) == _riskParamMap.end())
            return _riskParamMap.at("global").volumeLimit;
        return _riskParamMap.at(scope_).volumeLimit; 
    }
    catch(std::out_of_range const& e)
    {
        return 0;
    }
}
void RiskControllerManager::publishParameters(RiskControllerParameters const& param_) const
{
    try
    {
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)RISK_CONTROL_SETTING);
        message->setByteProperty("Type", (unsigned char)PUBLISH_RISK_CONTROL_PARAMETERS);
        message->setString("scope", param_.scope);
        message->setDouble("relativePriceLimit", param_.relativePriceLimit);
        message->setInt("absolutePriceLimit", param_.absolutePriceLimit);
        message->setInt("positionLimit", param_.positionLimit);
        message->setInt("volumeLimit", param_.volumeLimit);
        _producer->send(_destinationS2C.get(), message.get());
    }
    catch(CMSException const& e)
    {
		LOG4CPLUS_WARN(_logger, "发布风控因子参数失败，原因：" << e.what());
    }
    catch(std::exception const& e)
    {
		LOG4CPLUS_WARN(_logger, "发布风控因子参数失败，原因：" << e.what());
    }
}

void RiskControllerManager::run()
{
    while (_isRunning)
    {
        unique_ptr<Message> message(_consumer->receiveNoWait());
        if (message)
        {
            onMessage(message.get());
        }
        OrderQuote orderQuote;
        if (_orderQuoteQueue.try_dequeue(orderQuote))
        {
            auto notificationData = std::visit([this](auto&& arg){return processOrderQuote(arg);}, orderQuote);
            processNotification(notificationData);
        }
    }
}

NotificationData RiskControllerManager::processOrderQuote(Order const& order_)
{
    NotificationData notificationData;
    notificationData.id = _notificationCounter++;
    notificationData.server = "10.101.237.150";
    notificationData.type = "Order";
    stringstream ss;
    ss << order_.instrumentId << "[";
    switch(order_.longShort)
    {
        case LONG_:
            ss << "Buy ";
            break;
        case SHORT_:
            ss << "Sell ";
            break;
        default:
            break;
    }
    ss << order_.volumeOriginalTotal << "@" << order_.orderPrice << "], " << "ErrorMessage[" << order_.errorMessage << "]";
    notificationData.message = ss.str();
    time_t rawtime;
    struct tm * timeinfo;
    char buffer[80];

    time (&rawtime);
    timeinfo = localtime(&rawtime);

    strftime(buffer,sizeof(buffer),"%Y-%m-%d %H:%M:%S",timeinfo);
    notificationData.timestamp = buffer;    
    return notificationData;
}

NotificationData RiskControllerManager::processOrderQuote(Quote const& quote_)
{
    NotificationData notificationData;
    notificationData.id = _notificationCounter++;
    notificationData.server = "10.101.237.150";
    notificationData.type = "Quote";
    stringstream ss;
    ss << quote_.instrumentId 
        << "[" << quote_.bidVolumeOriginalTotal << "@" << quote_.bidOrderPrice << "]" 
        << "[" << quote_.askVolumeOriginalTotal << "@" << quote_.askOrderPrice << "]" 
        << ", ErrorMessage[" << quote_.errorMessage << "]";
    notificationData.message = ss.str();
    time_t rawtime;
    struct tm * timeinfo;
    char buffer[80];

    time (&rawtime);
    timeinfo = localtime(&rawtime);

    strftime(buffer,sizeof(buffer),"%Y-%m-%d %H:%M:%S",timeinfo);
    notificationData.timestamp = buffer;    
    return notificationData;
}
