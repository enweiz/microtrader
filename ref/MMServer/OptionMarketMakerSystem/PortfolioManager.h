/*************************************************************************
    > File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/PortfolioManager.h
    > Author: Zhu Liang
    > Mail: Anonymous
    > Created Time: 2017年09月 4日  9:46:31
 ************************************************************************/
#pragma once

#include <iostream>
#include <vector>
#include "ommglobals.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"



// 以下实现的前提是Portfolio的Name唯一
class PortfolioManager : public cms::MessageListener
{
public:
    static PortfolioManager& getInstance();
    void initialize(MessagingService* messagingService_ = &MessagingService::getInstance());
    void refresh();
    bool addPortfolio(std::string const& name_);
    bool isReady() const;
    void updatePortfolio(Portfolio const& portfolio_);

    Portfolio getPortfolioById(int portfolioId_);
    int getPortfolioIdByName(std::string const& name_);
    std::vector<Portfolio> getPortfolios();

    size_t getPortfoliosSize() const;

    // 单例实现规范
    void operator=(PortfolioManager const& ) = delete;
    PortfolioManager(PortfolioManager const& ) = delete;

private:
    void onMessage(Message const* message_);
    void setupMessageProcessor();
    void publish(Portfolio const&);
    void send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_);

    void handleQueryAllPortfoliosRequest(MapMessage const* message_);
    void handleAddPortfolioRequest(MapMessage const* message_);
    void handleUpdatePortfolioRequest(MapMessage const* message_);


private:
    PortfolioManager();
    virtual ~PortfolioManager();
    std::atomic<bool> _isReady;
    log4cplus::Logger _logger;

    std::vector<Portfolio> _portfolios;
    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;
};

