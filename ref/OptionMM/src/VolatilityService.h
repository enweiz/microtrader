/*************************************************************************
	> File Name: d/SVN/SVN/Dev/WingModelMM/WingModelMarketMakerSystem/WingModelMarketMakerSystem/VolatilityService.h
	> Author: Zhu Liang
	> Mail: Anonymous
	> Created Time: 2017年09月 4日  9:46:31
 ************************************************************************/
#pragma once

#include <iostream>
#include <atomic>
#include <vector>
#include <iterator>

#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "ommglobals.h"
#include "OptionPricingUtility.h"
#include "VolatilityCurveBase.h"
#include "datatypes.h"
#include "MessagingService.h"
#include "MarketDataService.h"
#include <map>
#include <unordered_map>
#include <memory>
#include <string>
#include <set>
#include <thread>
#include <cpp_redis/cpp_redis>

using namespace std;

enum class VegaStatus
{
    Neutral,
    Long,
    Short,
};

//dev新增
struct PricingFinishedMessage
{
    Expiry* pExpiry = nullptr;
};

//dev新增end

//dev新增 BroadcastChannel<PricingFinishedMessage, 32>的继承
class VolatilityService : public IQuoteRequestListener, public BroadcastChannel<PricingFinishedMessage, 32>
{
public:
	static VolatilityService& getInstance();

	bool initialize(unsigned int timerIntervalInMilliseconds_);
	void setupMessageProcessor();

    std::vector<std::shared_ptr<VolatilityCurveBase>> getAllVolatilityCurves() const; 
    bool applyVolatilityCurve(string const& name_);

	bool restart();
	bool start();
	bool stop();

	// 单例实现规范
	void operator=(VolatilityService const&) = delete;
	VolatilityService(VolatilityService const&) = delete;

	bool getDisableAutoFit() { return _disableAutoFit; }

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	VolatilityService();
	virtual ~VolatilityService();

	void loadFromDatabase();

	//dev新增
	void runOption();
	void runFuture();
	void updateVolatility(Expiry* pExpiry_);
	void excludeUnwantedOrder(Instrument* pInstrument_);
	void updateImpliedVolatility(Expiry* pExpiry_);
	void updateTheoreticalBase(Expiry* pExpiry_);

    void updateTheoreticalPrice(Expiry* pExpiry_);
    void updateTheoreticalPriceFuture(Expiry* pExpiry_);

    void updateOptionForward(Expiry* pExpiry_);
	void updateRisk(Expiry* pExpiry_);
    void calculateBaseOffset(Expiry* pExpiry_);

    void suggestQuotePrice(Expiry* pExpiry_);
	//dev新增end

	void processMessage(NewExpiryMessage const* pMessage_);
    void processMessage(RemoveExpiryMessage const* pMessage_);
    void processMessage(NewInstrumentMessage const* pMessage_);
	void processMessage(NewBaseInfoMessage const* pMessage_);

	// 市场机会显示
	void marketOpportunityCal(Expiry* pExpiry_);
	// 市场机会显示end

	// 曲线follow功能
    void CurveFollow(std::shared_ptr<VolatilityCurveBase> curve_);
    // 曲线follow功能 end

	void publish(VolatilityCurveBase const& curve_);
    bool pushCurveParameters(VolatilityCurveBase const& curve);  
	bool toMapMessage(VolatilityCurveBase const& volatilityCurve_, std::shared_ptr<cms::MapMessage>& message_);
	void onMessage();
	void handleQueryAllVolatilityCurvesRequest(std::shared_ptr<cms::MapMessage> message_);
	void handleUpdateVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);
	void handleAddVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);
	void handleApplyVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);
    void handleDeleteVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);

	void handleSetAutoFitSwitchRequest(std::shared_ptr<cms::MapMessage> message_);
	void handleQueryAutoFitSwitchRequest(std::shared_ptr<cms::MapMessage> message_);
	void handleQueryHolidays(std::shared_ptr<cms::MapMessage> message_);
	void handleSetHolidays(std::shared_ptr<cms::MapMessage> message_);

    void processMessage(MarketData const* message_);//dev有修改
	
	// 期货pnl
	void pushPricingInfoToPersist(Expiry* pExpiry_, int64_t time);
	// 期货pnl end

	// 辅助接口
    log4cplus::Logger getLogger(Expiry* pExpiry_);
    log4cplus::Logger getLogger(std::string& name);
	// 辅助接口 end

    void logVolInfo();
	void onQuoteRequest(const QuoteRequest& quoteRequest_);

	// 期货定价迭代
	void onFair(Instrument* pInstrument);

	void onEWMA(Instrument* pInstrument, bool isMaker);
	// 期货定价迭代end

	LockFreeMPMCQueue<QuoteRequest> _quoteRequestQueue{ MAX_QUEUE_LENGTH };
	map<ExchangeId, map<string, map<int, std::shared_ptr<VolatilityCurveBase>> > > _curveDataMap;
	std::thread _volatilityThreadOld;
	//dev新增
	std::thread _volatilityThread;
	//dev新增end
	std::atomic<bool> _isThreadRunning;
	unsigned int _timerIntervalInMilliseconds;
	std::unordered_map<std::string, std::shared_ptr<VolatilityCurveBase>> _curves;
	//dev新增

    std::unique_ptr<MarketData[]> _marketDataNoSelfOrderArray;
    int _numOfMarketDataNoSelfOrder = 0;
	//dev新增end
	
	MessagingService* _pMessagingService;

	log4cplus::Logger _volLogger;
	// 改名 _logger _logger_all 所有期限公共的日志
	log4cplus::Logger _logger_all;

	// 不同期限分配不同log
	std::unordered_map<std::string, log4cplus::Logger> _loggerMap;
	// 不同期限分配不同log end

	std::unique_ptr<cms::Session> _session;
	std::shared_ptr<cms::Destination> _destinationS2C;
	std::shared_ptr<cms::Destination> _destinationC2S;
	std::shared_ptr<cms::MessageProducer> _producer;
	std::shared_ptr<cms::MessageConsumer> _consumer;

	std::future<void> _calcImpliedVolFuture;
	std::chrono::system_clock::time_point _lastImpliedVolCalcTime;
	std::atomic<bool> _disableAutoFit = false;
    std::chrono::steady_clock::time_point _lastVolTimeFadeTime;
    std::chrono::steady_clock::time_point _lastCurveFitTime;

	int64_t  _lastMarketDataVolTime = 0;

    bool _newFrameStart = false;
    std::chrono::steady_clock::time_point _lastMarketDataRecvTime;
    bool _refitNeeded = false;

	MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;

	NewInstrumentMessageChannel::Reader _newInstrumentMessageReader = InstrumentManager::newInstrumentMessageChannel.getReaderFromBeginning();

    NewExpiryMessageChannel::Reader _newExpiryMessageReader = InstrumentManager::newExpiryMessageChannel.getReaderFromBeginning();

    RemoveExpiryMessageChannel::Reader _removeExpiryMessageReader = InstrumentManager::removeExpiryMessageChannel.getReaderFromBeginning();

	NewBaseInfoMessageChannel::Reader _newBaseInfoMessageReader = InstrumentManager::newBaseInfoMessageChannel.getReaderFromBeginning();

    std::vector<Expiry*> _pExpiries;
	std::vector<BaseInfo*> _pBaseInfo;
};
