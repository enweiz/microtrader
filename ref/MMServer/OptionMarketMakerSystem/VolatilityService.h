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
#include <map>
#include <unordered_map>
#include <memory>
#include <string>
#include <set>
#include <thread>
#include <cpp_redis/cpp_redis>

using namespace std;

class VolatilityService
{
public:
    static VolatilityService& getInstance();

    bool initialize(unsigned int timerIntervalInMilliseconds_);
    void setupMessageProcessor();

    std::vector<std::shared_ptr<VolatilityCurveBase>> getAllVolatilityCurves() const; 
    std::shared_ptr<VolatilityCurveBase> getCurrentVolatilityCurve(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expiryDate_);
    bool applyVolatilityCurve(string const& name_);

    bool restart();
    bool start();
    bool stop();

    void onNewInstrument(Instrument* pInstrument);

    // 单例实现规范
    void operator=(VolatilityService const& ) = delete;
    VolatilityService(VolatilityService const& ) = delete;

private:
    VolatilityService();
    virtual ~VolatilityService();

    std::set<std::shared_ptr<VolatilityCurveBase>> getVolatilityCurves(ExchangeId exchangeId_, string const& underlyingId_, ExpiryDateType expiryDate_ = ExpiryDateType());
    void loadFromDatabase();
    void run();
    void setupCurveDataMap();
    bool isDue();
    void writeImpliedVolToDatabase(std::string const& underlying_);
    void calcImpliedVol();
    void addInstrumentToCurves(Instrument* pInstrument);

    void publish(VolatilityCurveBase const& curve_);
    bool toMapMessage(VolatilityCurveBase const& volatilityCurve_, std::shared_ptr<cms::MapMessage> &message_);
    void dispatchMessage();
    void handleQueryAllVolatilityCurvesRequest(std::shared_ptr<cms::MapMessage> message_);
    void handleUpdateVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);
    void handleAddVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);
    void handleApplyVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_);

    map<ExchangeId, map<string, map<int, std::shared_ptr<VolatilityCurveBase>> > > _curveDataMap;
    std::thread _volatilityThread;
    std::atomic<bool> _isThreadRunning;
    unsigned int _timerIntervalInMilliseconds;
    std::unordered_map<std::string, std::shared_ptr<VolatilityCurveBase>> _curves;
    std::map<ExchangeId, std::map<std::string, std::map<ExpiryDateType, std::set<std::shared_ptr<VolatilityCurveBase>>>>> _curvesByExpiry;
    std::map<ExchangeId, std::map<std::string, std::map<ExpiryDateType, std::shared_ptr<VolatilityCurveBase>>>> _currentCurveByExpiry;
    MessagingService* _pMessagingService;

    log4cplus::Logger _logger;

    std::unique_ptr<cms::Session> _session;
    std::shared_ptr<cms::Destination> _destinationS2C;
    std::shared_ptr<cms::Destination> _destinationC2S;
    std::shared_ptr<cms::MessageProducer> _producer;
    std::shared_ptr<cms::MessageConsumer> _consumer;

    std::future<void> _databaseWriteFuture;
    std::chrono::system_clock::time_point _lastDatabaseWriteTime;
    cpp_redis::client _redisClient;
    std::string _copySortedSetHeadScript;

    std::future<void> _calcImpliedVolFuture;
    std::chrono::system_clock::time_point _lastImpliedVolCalcTime;

    LockFreeMPMCQueue<Instrument*> _newInstrumentQueue{MAX_QUEUE_LENGTH};
    int _maxNumOfImpliedVolRecords = 5000;
};

