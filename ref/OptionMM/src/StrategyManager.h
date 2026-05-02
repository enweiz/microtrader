/*************************************************************************
	> File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/StrategyManager.h
	> Author: Zhu Liang
	> Mail: Anonymous
	> Created Time: 2017年09月 4日  9:46:31
 ************************************************************************/
#pragma once
#include <iostream>
#include <atomic>
#include <vector>
#include <map>
#include <iterator>
#include <mutex>
#include "ommglobals.h"
#include "Strategy.h"
#include "MessagingService.h"

 /* 一些相关文档：
  * https://stackoverflow.com/questions/17081131/how-can-a-shared-library-so-call-a-function-that-is-implemented-in-its-loader
  * https://stackoverflow.com/questions/2538103/how-to-call-a-function-from-a-shared-library
  * https://stackoverflow.com/questions/17885060/passing-reference-to-stl-vector-over-dll-boundary
  */
class StrategyManager : cms::MessageListener
{
public:
	static StrategyManager& getInstance();

	// 从数据库读取动态库信息，再加载动态库，将其存入_allStrategies中
	// 同时进行MQ行情源初始化及其他配置操作
	// 线程安全，同一时刻只被调一次
	bool initialize(MessagingService* messagingService_ = &MessagingService::getInstance());
	// 将策略的isAlive属性设置false
	// 线程安全，同一时刻只被调一次
	bool deleteStrategy(int strategyId_);
	// 应用策略
	// 线程安全，同一时刻只被调一次
	void applyToInstrument(const std::vector<std::string>& instrumentIndices_, std::shared_ptr<Strategy> pStrategy_);
	void unapplyToInstrument(const std::vector<std::string>& instrumentIds_, std::shared_ptr<Strategy> pStrategy_);

	// 根据策略Id获取策略指针
	std::shared_ptr<Strategy> getStrategyById(int strategyId_);

	// 获取策略数组指针
	std::array<std::shared_ptr<Strategy>, MAX_STRATEGY_NUM>& getStrategies();

	// 获取策略结构体大小
	int getStrategiesSize();

	// 停止所有策略
	void stopAllStrategies();

	// 单例实现规范
	void operator=(StrategyManager const&) = delete;
	StrategyManager(StrategyManager const&) = delete;

	void publishStrategy(std::shared_ptr<Strategy> strategy_);
	void publishStrategy(Strategy* strategy_);
	void asyncPublishStrategy(Strategy* strategy_) { _strategyToPublishQueue.try_enqueue(strategy_); };

	bool startPublishThread(bool);
	bool stopPublishThread();

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	StrategyManager();
	virtual ~StrategyManager();

	void setupMessageProcessor();
	void onMessage(cms::Message const* message_) override;
	void handleQueryAllStrategiesRequest(cms::MapMessage const* mapMessage);
	void handleUpdateStrategyRequest(cms::MapMessage const* mapMessage);
	void handleApplyStrategyRequest(cms::MapMessage const* mapMessage);
	void handleUnapplyStrategyRequest(cms::MapMessage const* mapMessage_);
	void handleAddStrategyRequest(cms::MapMessage const* mapMessage);
	void handleStartStrategyRequest(cms::MapMessage const* mapMessage);
	void handleStopStrategyRequest(cms::MapMessage const* mapMessage);
	void toMapMessage(std::shared_ptr<Strategy> strategy_, std::unique_ptr<cms::MapMessage>& message_);
	void toMapMessage(Strategy* strategy_, std::unique_ptr<cms::MapMessage>& message_);

private:
	std::array<std::shared_ptr<Strategy>, MAX_STRATEGY_NUM>    _strategies;    // 储存已加载的策略
	std::unordered_map<int, std::shared_ptr<Strategy>> _strategiesMap;
	std::unordered_map<int, std::shared_ptr<StrategyGroup>> _strategyGroupsMap;
	std::atomic<unsigned int>               _size;                            // 策略数量
	std::atomic<bool>                       _isInitialized;
	std::map<int, bool>                     _isLoggerInitialized;
	log4cplus::Logger                       _logger;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	std::mutex _sessionMutex;

	std::atomic<bool> _isPublishThreadRunning = false;
	std::thread _publishThread;
	LockFreeMPMCQueue<Strategy*> _strategyToPublishQueue{ 1 << 10 };
	void runPublish();

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
