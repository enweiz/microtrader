/*************************************************************************
    > File Name: PortfolioManager.cpp
    > Author: Zhu Liang
    > Mail: zhuliang@csc.com.cn 
    > Created Time: 2017年10月17日 17:26:42
 ************************************************************************/
#include <iostream>
#include <cstring>
#include "PortfolioManager.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include <algorithm>

using namespace std;
using namespace cms;

PortfolioManager& PortfolioManager::getInstance()
{
    static PortfolioManager instance;
    return instance;
}

void PortfolioManager::initialize(MessagingService* messagingService_)
{
    LOG4CPLUS_INFO(_logger, "Initiliazing PortfolioManager...");
    refresh();
    setupMessageProcessor();
    _isReady = true;
    LOG4CPLUS_INFO(_logger, "Finished Initiliazing PortfolioManager...");
}

void PortfolioManager::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(PORTFOLIO_MESSAGE)));
    _producer.reset(_session->createProducer());
    _consumer->setMessageListener(this);
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void PortfolioManager::send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_)
{
    try
    {
        _producer->send(dest_.get(), message_.get());
        LOG4CPLUS_INFO(_logger, "Message Sent: " << toString((MapMessage*)message_.get()));
    }
    catch(CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, e.what());
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, e.what());
    }
}

void PortfolioManager::publish(Portfolio const& portfolio_)
{
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)PORTFOLIO_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_PORTFOLIO);
    message->setInt("Id", portfolio_.portfolioId);
    message->setString("Name", portfolio_.portfolioName);
    send(_destinationS2C, message);
}

void PortfolioManager::handleQueryAllPortfoliosRequest(MapMessage const* message_)
{
    //for (auto it = _portfolios.cbegin(); it != _portfolios.cend(); ++it)
    //{
    //    auto &portfolio_ = *it;
	for (auto& portfolio_ : _portfolios)
	{
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)PORTFOLIO_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_PORTFOLIOS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setInt("Id", portfolio_.portfolioId);
        message->setString("Name", portfolio_.portfolioName);
        message->setBoolean("IsLast", false);
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        send(tmpDest, message);
    }
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)PORTFOLIO_MESSAGE);
    message->setByteProperty("Type", (unsigned char)QUERY_ALL_PORTFOLIOS);
    message->setCMSCorrelationID(message_->getCMSMessageID());
    message->setBoolean("IsLast", true);
    unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
    send(tmpDest, message);
}
void PortfolioManager::handleAddPortfolioRequest(MapMessage const* message_)
{
    Portfolio portfolio;
    portfolio.portfolioId = message_->getInt("Id");
    portfolio.portfolioName = message_->getString("Name");
    addPortfolio(portfolio.portfolioName);
}

void PortfolioManager::handleUpdatePortfolioRequest(MapMessage const* message_)
{
    Portfolio portfolio;
    portfolio.portfolioId = message_->getInt("Id");
    portfolio.portfolioName = message_->getString("Name");
    updatePortfolio(portfolio);
}

void PortfolioManager::onMessage(Message const* message_)
{
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(message_));
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_PORTFOLIOS:
            handleQueryAllPortfoliosRequest(mapMessage);
            break;
        case ADD_PORTFOLIO:
            handleAddPortfolioRequest(mapMessage);
            break;
        case UPDATE_PORTFOLIO:
            handleUpdatePortfolioRequest(mapMessage);
            break;
        default:
            break;
    }
}

void PortfolioManager::refresh()
{
    _portfolios = DatabaseManager::getInstance().queryAllPortfolios();
}

std::vector<Portfolio> PortfolioManager::getPortfolios()
{
    return _portfolios;
}

size_t PortfolioManager::getPortfoliosSize() const
{
    return _portfolios.size();
}

bool PortfolioManager::isReady() const
{
    return _isReady;
}


void PortfolioManager::updatePortfolio(Portfolio const& portfolio_)
{
    DatabaseManager::getInstance().syncUpdatePortfolio(portfolio_);
    refresh();
    publish(portfolio_);
}

int PortfolioManager::getPortfolioIdByName(string const& name_)
{
    int i = 0;
    for (auto it = _portfolios.begin(); it != _portfolios.end(); it++)
    {
        if (it->portfolioName == name_) return i;
        i++;
    }
    return -1;
}

bool PortfolioManager::addPortfolio(string const& name_)
{
    if (_portfolios.size() >= MAXIMUM_PORTFOLIO_NUM) return false;
    Portfolio portfolio;
    portfolio.portfolioName = name_;
    DatabaseManager::getInstance().syncInsertPortfolio(portfolio);
    refresh();
    for (auto portfolio : _portfolios)
    {
        if (portfolio.portfolioName == name_)
        {
            publish(portfolio);
            break;
        }
    }
    return true;
}

PortfolioManager::PortfolioManager(): _isReady(false)
{
    _logger = log4cplus::Logger::getInstance("PortfolioManager");
}

PortfolioManager::~PortfolioManager()
{
}

Portfolio PortfolioManager::getPortfolioById(int portfolioId_)
{
    for (Portfolio& portfolio : _portfolios)
    {
        if (portfolio.portfolioId == portfolioId_) return portfolio;            
    }

    throw InternalErrorCode::PORTFOLIO_MISSING;
}

