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
#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "Message/instrument.pb.h"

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
	bool isReady() { return _isThreadRunning; }
	bool insertToDatabase(const Risk& risk_);
	bool updateToDatabase(const Risk& risk_);
	bool registerRiskListener(IRiskListener*);
	bool unregisterRiskListener(IRiskListener*);
	void processSubscribeRequest();
	bool pushTrade(Trade const& trade_)
	{
		if (!_tradeFeedQueue.try_enqueue(trade_))
		{
			LOG4CPLUS_WARN(_logger, "Trade enqueue failed:" << trade_);
			return false;
		}
		return true;
	}
	uint64_t getRiskMapKey(int portfolioId_, ExchangeId exchangeId_, int instrumentIndex) const
	{
		return (uint64_t)instrumentIndex * MAXIMUM_PORTFOLIO_NUM * ExchangeId::MAX_EXCHANGE_NUM
			+ (uint64_t)portfolioId_ * ExchangeId::MAX_EXCHANGE_NUM + (uint64_t)exchangeId_;
	}
	const std::unordered_map<int, Risk>& getRisks() { return _riskMap; }

	// 单例实现规范
	void operator=(RiskService const&) = delete;
	RiskService(RiskService const&) = delete;
	bool insertToDatabaseProReset(const PositionRecord& positionRecord_);
	void updateToDatabasePreReset(PositionRecord& positionRecord_);
	void saveAllToDatabasePreReset();
	void deleteDatabaseProReset();
	bool adjustPortfolio(PortfolioAdjust portfolioAdjust_);
	// void sendRiskMatrix();

	bool pushPreTrade(Trade const& trade_)
	{
		if (!_preTradeFeedQueue.try_enqueue(trade_))
		{
			LOG4CPLUS_WARN(_logger, "PreTrade enqueue failed:" << trade_);
			return false;
		}
		return true;
	}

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

    double getFloatingPnL()
    {
        return _totalFloatingPnl;
    }

    void setCalcFloatingPnL(bool isCalc)
    {
        _isCalcFloatingPnl = isCalc;
    }

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	RiskService();
	virtual ~RiskService();
	bool isRecalcDue();
	bool isPublishDue();
	void run();
	void loadFromDatabase();
	void setupInitialValues();
	bool toMessage(Risk const& risk_, RiskMessage* message_);
	void publish(RiskMessagePack const& risks_);
	void handleQueryAllRisksRequest(MapMessage const* message_);
	void onMessage(Message const* message_);
	void setupMessageProcessor();
	void processTrade(Trade const& trade_, bool exerciseRisk_ = false);
	void handleUpdatePositionRequest(MapMessage const* message_);
	void handleResetPnLRequest();
	void handleQueryRiskMatrix(MapMessage const* message_);
	void handleQueryRiskMatrixDetail(MapMessage const* message_);
	void handleAdjustPortfolio(MapMessage const* message_);

	void processPortfolioAdjust(PortfolioAdjust const& portfolioAdjust_);
	void processRiskRequest(Risk const& risk_);
	void processPreRiskRequest(Risk const& risk_);

	void refreshRiskMapOption();
	void refreshRiskMapFuture();
	void updateNeutralPnl();
    void updatePositionPnl();

	//刷新risk数据的线程
	thread _riskThread;
	unsigned int _timerIntervalInMilliseconds;
	unsigned int _publishInterval;
	std::atomic<bool> _isThreadRunning;
	log4cplus::Logger _logger;
	std::unordered_map<int, Risk> _riskMap;
	LockFreeMPMCQueue<Trade> _tradeFeedQueue{ MAX_QUEUE_LENGTH };// 补到日内risk
	std::set<IRiskListener*> _pRiskListeners;
	std::atomic<int> _riskListenerSize;
	MessagingService* _pMessagingService;
	std::mutex _riskMapMutex;
	std::mutex _riskSubscriberMutex;
	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	// 商品新增
	std::chrono::steady_clock::time_point _lastPublishTime;
	std::unordered_map<int, bool> _positionRefreshFlagMap;
	std::unordered_map<int, PositionRecord> _positionPreResetMap;
	std::unordered_map<int, PositionRecord> _positionProResetMap;
	LockFreeMPMCQueue<Risk> _riskRequestQueue{ MAX_QUEUE_LENGTH };// 补到日内risk
	LockFreeMPMCQueue<Risk> _preRiskRequestQueue{ MAX_QUEUE_LENGTH };// 补到跨日risk
	LockFreeMPMCQueue<PortfolioAdjust> _portfolioAdjustRequestQueue{ MAX_QUEUE_LENGTH };
	LockFreeMPMCQueue<Trade> _preTradeFeedQueue{ 1 << 24 };// 补到跨日risk
	std::mutex _positionPreResetMapMutex;
	std::mutex _positionProResetMapMutex;

	bool _positionNeutralTotalPnlInitialFlag = false;
	double _positionNeutralTotalPnl = 0.0;
    double _totalFloatingPnl = 0; // 整体持仓盈亏，用于郑商所计算可用资金 
    bool _isCalcFloatingPnl = false;

	void addRisk(Risk& lhs_, const Risk& rhs_);// 补到日内risk
	void addPreRisk(Risk& lhs_, const Risk& rhs_);// 补到跨日risk

	int _pnlResetToday;
	int getPnlResetDay();

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
