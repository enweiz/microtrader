/*************************************************************************
    > File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/RiskService.h
    > Author: Zhu Liang
    > Mail: Anonymous
    > Created Time: 2017年09月 4日  9:46:31
 ************************************************************************/
#pragma once

#include <iostream>
#include <atomic>
#include <vector>
#include <iterator>
#include "ommglobals.h"
#include "MessagingService.h"
#include "IRiskListener.h"
#include <thread>
#include <map>
#include <cstring>
#include <set>
#include <chrono>
#include <unordered_map>
#include <mutex>
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

using namespace std;

/* Risk与PnL存在Instrument结构体中，故线程安全由该结构体保证
 */
class RiskService
{
public:
    static RiskService& getInstance();

    void initialize(unsigned int, unsigned int, MessagingService* messagingService_ = &MessagingService::getInstance());

    bool start(bool restartIfRunning_ = false);
    bool stop();
    bool restart();
    bool isReady() { return _isThreadRunning;}
    bool insertToDatabase(const Risk& risk_);
    bool insertToDatabaseProReset(const PositionRecord& positionRecord_);
    bool updateToDatabase(const Risk& risk_);
    void saveAllToDatabase();
	void saveAllToDatabasePreReset();
	void deleteDatabaseProReset();
    bool registerRiskListener(IRiskListener*);
    bool unregisterRiskListener(IRiskListener*);
    void processSubscribeRequest();
    bool updatePosition(int longToUpdate_, int shortToUpdate_, double longPrice, double shortPrice, int portfolioId_, int instrumentIndex_, ExchangeId exchangeId_);
	bool adjustPortfolio(PortfolioAdjust portfolioAdjust_);
	void sendRiskMatrix();

    uint64_t getRiskMapKey(int portfolioId_, ExchangeId exchangeId_, int instrumentIndex) const
    {
        return (uint64_t)instrumentIndex * MAXIMUM_PORTFOLIO_NUM * ExchangeId::MAX_EXCHANGE_NUM
            + (uint64_t)portfolioId_* ExchangeId::MAX_EXCHANGE_NUM + (uint64_t)exchangeId_;
    }
    const std::unordered_map<int, Risk>& getRisks() { return _riskMap;}

    // 单例实现规范
    void operator=(RiskService const& ) = delete;
    RiskService(RiskService const& ) = delete;

	std::optional<double> getNeutralTotalPnl()
	{
		if (_positionNeutralTotalPnlInitialFlag)
		{
			return _positionNeutralTotalPnl;
		}
		else
		{
			return nullopt;
		}
	};

private:
    RiskService();
    virtual ~RiskService();
    bool isRecalcDue();
    bool isPublishDue();
    void run();
    void loadFromDatabase();
    void setupInitialValues();
    bool toMapMessage(Risk const& risk_, unique_ptr<MapMessage> &message_);
    void publish(Risk const& risk_);
    void handleQueryAllRisksRequest(MapMessage const* message_);
    void handleUpdatePositionRequest(MapMessage const* message_);
	void handleResetPnLRequest(MapMessage const* message_);
	void handleQueryRiskMatrix(MapMessage const* message_);
	void handleQueryRiskMatrixDetail(MapMessage const* message_);
	void handleAdjustPortfolio(MapMessage const* message_);
    void onMessage(Message const* message_);
    void setupMessageProcessor();

    //刷新risk数据的线程
    thread _riskThread;
    unsigned int _timerIntervalInMilliseconds;
    unsigned int _publishInterval;
	std::chrono::steady_clock::time_point _lastPublishTime;
    std::atomic<bool> _isThreadRunning;
    log4cplus::Logger _logger;
    std::unordered_map<int, Risk> _riskMap;
    std::unordered_map<int, bool> _positionRefreshFlagMap;
    std::unordered_map<int, Risk> _oldRiskMap;
    std::unordered_map<int, PositionRecord> _positionPreResetMap;
    std::unordered_map<int, PositionRecord> _positionProResetMap;
    LockFreeMPMCQueue<Risk> _riskRequestQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<PortfolioAdjust> _portfolioAdjustRequestQueue{MAX_QUEUE_LENGTH};
    std::set<IRiskListener*> _pRiskListeners;
    std::atomic<int> _riskListenerSize;
    MessagingService* _pMessagingService;
    std::mutex _riskMapMutex;
    std::mutex _positionPreResetMapMutex;
    std::mutex _positionProResetMapMutex;
    std::mutex _riskSubscriberMutex;
    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;

	bool _positionNeutralTotalPnlInitialFlag = false;
	double _positionNeutralTotalPnl = 0.0;
};

