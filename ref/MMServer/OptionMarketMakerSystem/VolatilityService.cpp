/*************************************************************************
	> File Name: VolatilityService.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 19 Dec 2017 06:08:41 PM CST
 ************************************************************************/

#include <iostream>
#include <algorithm>
#include <limits>
#include <fstream>
#include <streambuf>

#include "DatabaseManager.h"
#include "VolatilityService.h"
#include "WingCurve.h"
#include "LocalLinearModelCurve.h"
#include "CombineCurve.h"
#include "MarketImpliedCurve.h"
#include "WeightedAverageCurve.h"
#include "VcFittedWingCurve.h"
#include "EnhancedWingCurveVC.h"
#include "EnhancedWingCurveVCSC.h"
#include "RestrainedMarketImpliedCurve.h"

using namespace std;
using namespace std::chrono;
using namespace date;

bool VolatilityService::restart()
{
    if (stop()) return start(); else return false;
}

bool VolatilityService::start()
{
    if (!InstrumentManager::getInstance().isReady())
    {
        LOG4CPLUS_ERROR(_logger, "波动率计算服务无法启动，因为Instrument Manager未就绪！");
        return false;
    }
    else
    {
        setupCurveDataMap();
        _isThreadRunning = true;
        _volatilityThread = thread(&VolatilityService::run, this);
        LOG4CPLUS_INFO(_logger, "波动率计算服务启动完成！");
        return true;
    }
}

bool VolatilityService::stop()
{
    try
    {
        _isThreadRunning = false;
        if (_volatilityThread.joinable())
        {
            _volatilityThread.join();
        }
        LOG4CPLUS_INFO(_logger, "波动率计算服务已停止！");
        return true;
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "波动率计算服务停止失败，原因：" << ex.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "波动率计算服务停止失败！");
    }
    return false;
}

void VolatilityService::loadFromDatabase()
{
    for (auto & databaseCurve : DatabaseManager::getInstance().queryAllVolatilityCurves())
    {
        shared_ptr<VolatilityCurveBase> pCurve;
        switch(databaseCurve.curveTypeId)
        {
            case CURVE_TYPE_WING_CURVE:
                pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<WingCurve>(databaseCurve))).first->second;
                break;
            case CURVE_TYPE_LOCAL_LINEAR:
                pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<LocalLinearModelCurve>(databaseCurve))).first->second;
                break;
			case CURVE_TYPE_COMBINE_MA:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<CombineCurve>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_MARKET_IMPLIED:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<MarketImpliedCurve>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_WEIGHTED_AVERAGE:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<WeightedAverageCurve>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_VC_FITTED_WING:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<VcFittedWingCurve>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_ENHANCED_WING_CURVE_VC:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<EnhancedWingCurveVC>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_ENHANCED_WING_CURVE_VCSC:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<EnhancedWingCurveVCSC>(databaseCurve))).first->second;
				break;
			case CURVE_TYPE_RESTRAINED_MARKET_IMPLIED:
				pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<RestrainedMarketImpliedCurve>(databaseCurve))).first->second;
				break;
            default:
                LOG4CPLUS_ERROR(_logger, "Unknown curve type id:" << databaseCurve.curveTypeId);
                continue;
        }
        pCurve->setLastFitTime(chrono::system_clock::now());
        pCurve->setLastPublishTime(chrono::system_clock::now());
        _curvesByExpiry[pCurve->_exchangeId][pCurve->_underlyingId][pCurve->_expDate].insert(pCurve);
        if (pCurve->_isApplied)
        {
            if (_currentCurveByExpiry[pCurve->_exchangeId][pCurve->_underlyingId][pCurve->_expDate])
            {
                LOG4CPLUS_WARN(_logger, "Multiple curves applied. Omitting[" << pCurve->_name << "]");
            }
            else
            {
                _currentCurveByExpiry[pCurve->_exchangeId][pCurve->_underlyingId][pCurve->_expDate] = pCurve;
            }
        }
        LOG4CPLUS_INFO(_logger, "Curve[" << pCurve->_name << "] loaded from database [ " << pCurve->toString() << "]");
    }
}

bool VolatilityService::initialize(unsigned int timerIntervalInMilliseconds_)
{
    LOG4CPLUS_INFO(_logger,  "Initializing VolatilityService....");
    _pMessagingService = &MessagingService::getInstance();
    _timerIntervalInMilliseconds = timerIntervalInMilliseconds_;
    setupMessageProcessor();
    loadFromDatabase();
    _redisClient.connect(REDIS_HOST, REDIS_PORT);
    auto future = _redisClient.select(REDIS_DATABASE);
    _redisClient.sync_commit();
    ifstream f("copy_head.lua");
    _copySortedSetHeadScript = string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    LOG4CPLUS_INFO(_logger,  "Finished Initializing VolatilityService....");
    return true;
}


VolatilityService& VolatilityService::getInstance()
{
    static VolatilityService instance;
    return instance;
}

VolatilityService::VolatilityService() : _isThreadRunning(false)
{
    _logger = log4cplus::Logger::getInstance( "VolatilityService");
}

VolatilityService::~VolatilityService()
{
    stop();
}

void VolatilityService::run()
{
    using namespace chrono;
    while (_isThreadRunning)
    {
        try
        {
            Instrument* pNewInstrument = nullptr;
            if (_newInstrumentQueue.try_dequeue(pNewInstrument)) addInstrumentToCurves(pNewInstrument);
            dispatchMessage();
			// 基于每次base变动会改价一次，而后vol变动会再次改价造成流控压力的考虑，此处先降低拟合频率
            if (system_clock::now() - _lastImpliedVolCalcTime > 970ms)
            {
                if (_calcImpliedVolFuture.valid()) _calcImpliedVolFuture.get();
                _calcImpliedVolFuture = async(launch::async, &VolatilityService::calcImpliedVol, this);
                _lastImpliedVolCalcTime = system_clock::now();
            }
            if (system_clock::now() - _lastDatabaseWriteTime > 2s)
            {
                if (_databaseWriteFuture.valid()) _databaseWriteFuture.get();
                _databaseWriteFuture = async(launch::async, &VolatilityService::writeImpliedVolToDatabase, this, "510050");
                _lastDatabaseWriteTime = system_clock::now();
            }
            if (isDue())
            {
                if (InstrumentManager::getInstance().isReady() == false)
                {
                    LOG4CPLUS_INFO(_logger, "跳过此次曲线拟合，因为Instrument Manager is not Ready!");
                    continue;
                }
                for (auto it = _curves.begin(); it != _curves.end(); it++)
                {
                    try
                    {
                        std::shared_ptr<VolatilityCurveBase> curve = it->second;
                        if (curve->isApplied())
                        {
                            if(curve->_curveTypeId == CURVE_TYPE_RESTRAINED_MARKET_IMPLIED)
                            {
                                std::shared_ptr<RestrainedMarketImpliedCurve> wing_curve = std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(it->second);
                                if(wing_curve && !wing_curve->_shouldAutoFitCurve && wing_curve->getIsAutoFollow())
                                {
                                    if(_curves.find(wing_curve->getFollowedCurveName()) != _curves.end()){
                                        std::shared_ptr<VolatilityCurveBase> followed_curve = _curves[wing_curve->getFollowedCurveName()];
                                        if(followed_curve && followed_curve->_curveTypeId == CURVE_TYPE_RESTRAINED_MARKET_IMPLIED)
                                        {
                                            std::shared_ptr<RestrainedMarketImpliedCurve> followed_wing_curve = std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(followed_curve);
                                            if(wing_curve->getFollowedVc() == UNINITIALIZED_DOUBLE){
                                                wing_curve->setFollowedVc(followed_wing_curve->getVc());
                                            }else{
                                                if(followed_wing_curve->getVc() != wing_curve->getFollowedVc()){
                                                    double new_vc = wing_curve->getVc() + (followed_wing_curve->getVc() - wing_curve->getFollowedVc())\
                                                            *wing_curve->getFollowRate();
                                                    wing_curve->setVc(new_vc);
                                                    wing_curve->setFollowedVc(followed_wing_curve->getVc());
                                                    publish(*wing_curve);
                                                    //LOG4CPLUS_ERROR(_logger, "New VC:" << new_vc << " name:" << wing_curve->getName());
                                                }
                                            }
                                        }else{
                                            LOG4CPLUS_ERROR(_logger, "被跟随的曲线类型错误！");
                                        }
                                    }else{
                                        LOG4CPLUS_ERROR(_logger, "找不到被跟随的曲线！Followed Name:" << wing_curve->getFollowedCurveName() << " " << wing_curve->getName() );
                                    }
                                }
                            }

                            curve->fillInputData();
                            if (curve->shouldAutoFitOffset() || curve->_refitRequested)
                            {
                                //LOG4CPLUS_DEBUG(_logger, "Start fitting offset...");
                                curve->fitOffset();
                                //LOG4CPLUS_DEBUG(_logger, "End fitting offset...");
                            }
                            if (curve->shouldAutoFitCurve() || curve->_refitRequested)
                            {
                                //LOG4CPLUS_DEBUG(_logger, "Start fitting curve...");
                                FittingResult result = curve->fitCurve();
                                //LOG4CPLUS_DEBUG(_logger, "End fitting curve...");
                                curve->setLastFitTime(chrono::system_clock::now());
                                if (result == FittingResult::Good) DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve->toDatabaseCurve());
                                curve->_refitRequested = false;
								if (system_clock::now() - curve->_lastPublishTime > 2000ms)
								{
									curve->setLastPublishTime(chrono::system_clock::now());
									publish(*curve);
								}
                                if (result == FittingResult::Bad)
                                {
                                    LOG4CPLUS_INFO(_logger, "拟合" << curve->getName() << "结束，但结果不收敛！");
                                }
                                else if (result == FittingResult::Trivial)
                                {
                                    LOG4CPLUS_INFO(_logger, "拟合" << curve->getName() << "结束，但拟合点不足，用直线替代！");
                                }
                                if (result == FittingResult::Failed)
                                {
                                    LOG4CPLUS_ERROR(_logger, "拟合" << curve->getName() << "失败！");
                                    //continue;
                                }
                            }
							auto& callInstruments = curve->_callInstruments;
							for (auto pInstrument : callInstruments)
							{
								Instrument& instrument = *pInstrument;
                                if (instrument.isDeleted) continue;
								double volatility = curve->getFitValue(OptionPricingUtility::getX(instrument), CALL);
								if (volatility < 1 + UNINITIALIZED_DOUBLE)
								{
									instrument.theoreticalVolatility = 0;
									instrument.theoreticalPrice = 0;
									/*LOG4CPLUS_INFO(_logger, "[" << instrument.instrumentId << "].theoreticalVol=0, theoreticalPrice=0");*/
								}
								else
								{
									instrument.theoreticalVolatility = static_cast<int>(volatility * DOUBLE_MULTIPLIER + 0.5);
									instrument.theoreticalPrice = static_cast<PriceType>(OptionPricingUtility::getTheoreticalPrice(instrument)
											* instrument.minTickMultiplier + 0.5);
									/*LOG4CPLUS_INFO(_logger, "[" << instrument.instrumentId << "," << instrument.instrumentName
											<< "], theoreticalVolatility=" << volatility <<", theoreticalPrice=" <<instrument.theoreticalPrice);*/
								}
							}
							auto& putInstruments = curve->_putInstruments;
							for (auto pInstrument : putInstruments)
							{
								Instrument& instrument = *pInstrument;
                                if (instrument.isDeleted) continue;
								double volatility = curve->getFitValue(OptionPricingUtility::getX(instrument), PUT);
								if (volatility < 1 + UNINITIALIZED_DOUBLE)
								{
									instrument.theoreticalVolatility = 0;
									instrument.theoreticalPrice = 0;
									/*LOG4CPLUS_INFO(_logger, "[" << instrument.instrumentId << "].theoreticalVol=0, theoreticalPrice=0");*/
								}
								else
								{
									instrument.theoreticalVolatility = static_cast<int>(volatility * DOUBLE_MULTIPLIER + 0.5);
									instrument.theoreticalPrice = static_cast<PriceType>(OptionPricingUtility::getTheoreticalPrice(instrument)
										* instrument.minTickMultiplier + 0.5);
									/*LOG4CPLUS_INFO(_logger, "[" << instrument.instrumentId << "," << instrument.instrumentName\
										<< "], theoreticalVolatility=" << volatility <<", theoreticalPrice=" <<instrument.theoreticalPrice);*/
								}
							}
                        }
                    }  
                    catch(InternalErrorCode e)
                    {
                        LOG4CPLUS_ERROR(_logger, "波动率线程出错！错误代码：0x" << std::hex << e);
                    }
                    catch (exception &ex)
                    {
                        LOG4CPLUS_ERROR(_logger, "波动率线程出错！原因：" << ex.what());
                    }
                    catch(...)
                    {
                        LOG4CPLUS_ERROR(_logger, "波动率线程出错！");
                    }
                }
            }
        }
		catch (InternalErrorCode e)
		{
			LOG4CPLUS_ERROR(_logger, "波动率线程定时器计算出错！错误代码：0x" << std::hex << e);
		}
		catch (exception &ex)
		{
			LOG4CPLUS_ERROR(_logger, "波动率线程定时器计算出错！原因：" << ex.what());
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger, "波动率线程定时器计算出错！");
		}
    }
    LOG4CPLUS_ERROR(_logger, "波动率线程已退出！" << _isThreadRunning);
}

std::set<std::shared_ptr<VolatilityCurveBase>> VolatilityService::getVolatilityCurves(ExchangeId exchangeId_, string const& underlyingId_, ExpiryDateType expDate_)
{
    return _curvesByExpiry[exchangeId_][underlyingId_][expDate_];
}

bool VolatilityService::applyVolatilityCurve(string const& name_)
{
    bool result = false;
    try
    {
        if (InstrumentManager::getInstance().isReady() == false)
        {
            LOG4CPLUS_INFO(_logger, "应用波动率曲线失败，因为Instrument Manager is not Ready!");
            return false;
        }
        if (_curves.find(name_) == _curves.end())
        {
            LOG4CPLUS_ERROR(_logger, "Curve[" << name_ << "] doesn't exist. Apply failed.");
            return false;
        }
        auto newCurve = _curves[name_];
        auto currentCurve = _currentCurveByExpiry[newCurve->_exchangeId][newCurve->_underlyingId][newCurve->_expDate];
        if (currentCurve)
        {
            currentCurve->unapply();
            DatabaseManager::getInstance().syncUpdateVolatilityCurve(currentCurve->toDatabaseCurve()); // 应改为异步插入，如果失败重新插入,最好在DatabaseManager中处理
            LOG4CPLUS_INFO(_logger, "曲线" << currentCurve->_name << "反应用成功！");
            publish(*currentCurve);
        }
        newCurve->apply();
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int size = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i = 0; i < size; ++i)
        {
            Instrument& instrument = instruments[i];
            if (newCurve->_exchangeId == instrument.exchangeId && newCurve->_underlyingId == instrument.underlyingId
                    && newCurve->_expDate == instrument.expDate) atomic_store(&instrument.pCurve, newCurve);
        }
        DatabaseManager::getInstance().syncUpdateVolatilityCurve(newCurve->toDatabaseCurve());
        _currentCurveByExpiry[newCurve->_exchangeId][newCurve->_underlyingId][newCurve->_expDate] = newCurve;
        newCurve->setLastFitTime(chrono::system_clock::now());
        LOG4CPLUS_INFO(_logger, "曲线" << name_ << "应用成功.");
        publish(*newCurve);
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger, "更新波动率曲线失败，原因：" << ex.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "更新波动率曲线失败！");
    }
    return result;
}

bool VolatilityService::isDue()
{
    static size_t lastTime = 0;
    size_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (now - lastTime >= _timerIntervalInMilliseconds)
    {
        lastTime = now;
        return true;
    }
    else
    {
        return false;
    }
}

void VolatilityService::setupCurveDataMap()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int size = InstrumentManager::getInstance().getInstrumentsSize();
    for (int i = 0; i < size; ++i)
    {
        addInstrumentToCurves(instruments + i);
    }
}

void VolatilityService::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(VOLATILITY_CURVE_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void VolatilityService::dispatchMessage()
{
    shared_ptr<MapMessage> mapMessage(dynamic_cast<MapMessage*> (_consumer->receiveNoWait()));   
    if (!mapMessage) return;
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage.get()));
    MessageType type = (MessageType)mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_VOLATILITY_CURVES:
            handleQueryAllVolatilityCurvesRequest(mapMessage);
            break;
        case UPDATE_VOLATILITY_CURVE:
            handleUpdateVolatilityCurveRequest(mapMessage);
            break;
        case ADD_VOLATILITY_CURVE:
            handleAddVolatilityCurveRequest(mapMessage);
            break;
        case APPLY_VOLATILITY_CURVE:
            handleApplyVolatilityCurveRequest(mapMessage);
            break;
        default:
            break;
    }
}

void VolatilityService::handleQueryAllVolatilityCurvesRequest(shared_ptr<MapMessage> message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (auto const& pair : _curves)
        {
            auto &curve = pair.second;
            shared_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_VOLATILITY_CURVES);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
            toMapMessage(*curve, message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Query All Curves[" << toString(message.get()) << "]");
        }
        shared_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_VOLATILITY_CURVES);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Add Volatility Failed. Reason:" << e.what());
    }
}

void VolatilityService::handleUpdateVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
    try
    {
        if (!message_->itemExists("curveName"))
        {
            LOG4CPLUS_ERROR(_logger, "Handle Update Curve Request Failed. No curveName[" << toString(message_.get()) << "]");
            return;
        }
        auto &curve = _curves[message_->getString("curveName")];
        for (auto name : message_->getMapNames())
        {
            if (name == "isAutoFitCurve")
            {
                curve->_shouldAutoFitCurve = message_->getBoolean(name);
            }
            else if (name == "isAutoFitOffset")
            {
                curve->_shouldAutoFitOffset = message_->getBoolean(name);
            }
            else if (name == "refitRequested")
            {
                curve->_refitRequested = message_->getBoolean(name);
            }
            else if (name == "isFutureReferenceFixed")
            {
                curve->_isFutureReferencePriceFixed = message_->getBoolean(name);
            }
            else if (name == "minSigma")
            {
                curve->_minSigma = message_->getDouble(name);
            }
            else if (name == "maxSigma")
            {
                curve->_maxSigma = message_->getDouble(name);
            }
            else if (name == "minSpot")
            {
                curve->_minSpot = message_->getDouble(name);
            }
            else if (name == "maxSpot")
            {
                curve->_maxSpot = message_->getDouble(name);
            }
            else if (name == "futureReference")
            {
                curve->_futureReferencePrice = message_->getDouble(name);
            }
            else if (name == "parameters")
            {
                curve->setParameters(message_->getString(name));
            }
        }
        DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve->toDatabaseCurve());
        publish(*curve);
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Update Curve Failed. Reason:" << e.what());
    }
}

void VolatilityService::handleAddVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
    try
    {
        string curveName = message_->getString("curveName");
        ExchangeId exchangeId = (ExchangeId)message_->getByte("exchangeId");
        string underlyingId = message_->getString("underlyingId");
        ExpiryDateType expiryDate = longToExpiryDate(message_->getLong("expiryDate"));
        CurveTypeId curveTypeId = (CurveTypeId)message_->getByte("curveTypeId");
        double minSigma = message_->getDouble("minSigma");
        double maxSigma = message_->getDouble("maxSigma");
        double minSpot = message_->getDouble("minSpot");
        double maxSpot = message_->getDouble("maxSpot");
        if (_curves.find(curveName) != _curves.end())
        {
            LOG4CPLUS_ERROR(_logger, "Curve name[" << curveName << "]already exists，add curve failed.");
            return;
        }
        shared_ptr<VolatilityCurveBase> pCurve;
        switch(curveTypeId)
        {
            case CURVE_TYPE_WING_CURVE:
                pCurve = make_shared<WingCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
            case CURVE_TYPE_LOCAL_LINEAR:
                pCurve = make_shared<LocalLinearModelCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
            case CURVE_TYPE_COMBINE_MA:
                pCurve = make_shared<CombineCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
            case CURVE_TYPE_MARKET_IMPLIED:
                pCurve = make_shared<MarketImpliedCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
            case CURVE_TYPE_WEIGHTED_AVERAGE:
                pCurve = make_shared<WeightedAverageCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
            case CURVE_TYPE_VC_FITTED_WING:
                pCurve = make_shared<VcFittedWingCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
                break;
			case CURVE_TYPE_ENHANCED_WING_CURVE_VC:
				pCurve = make_shared<EnhancedWingCurveVC>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
				break;
			case CURVE_TYPE_ENHANCED_WING_CURVE_VCSC:
				pCurve = make_shared<EnhancedWingCurveVCSC>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
				break;
			case CURVE_TYPE_RESTRAINED_MARKET_IMPLIED:
				pCurve = make_shared<RestrainedMarketImpliedCurve>(curveName, exchangeId, underlyingId, expiryDate, minSigma, maxSigma, minSpot, maxSpot);
				break;
            default:
                LOG4CPLUS_ERROR(_logger, "Unknown curve type id:" << static_cast<int>(curveTypeId));
                return;
        }
        _curves[curveName] = pCurve;
        _curvesByExpiry[exchangeId][underlyingId][expiryDate].insert(pCurve);
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int size = InstrumentManager::getInstance().getInstrumentsSize();
        for (int i = 0; i < size; ++i)
        {
            if (pCurve->_exchangeId == instruments[i].exchangeId && strcmp(pCurve->_underlyingId.c_str(), instruments[i].underlyingId) == 0
                    && pCurve->_expDate == instruments[i].expDate && instruments[i].instrumentType == InstrumentType::Options)
            {
                pCurve->insertInstrument(&instruments[i]);
                pCurve->setFutureReferencePrice(OptionPricingUtility::getS(instruments[i]));
            }
        }
        DatabaseManager::getInstance().syncInsertVolatilityCurve(pCurve->toDatabaseCurve());
        publish(*pCurve);
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Add Curve Failed. Reason:" << e.what());
    }
}

void VolatilityService::handleApplyVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
    try
    {
        applyVolatilityCurve(message_->getString("curveName"));
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Apply Curve Failed. Reason:" << e.what());
    }
}

bool VolatilityService::toMapMessage(VolatilityCurveBase const& volatilityCurve_, std::shared_ptr<cms::MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成Volatility Curve消息失败，创建的message为空");
        return false;
    }
    message_->setString("cvnm", volatilityCurve_.getName());
    message_->setByte("exid", (unsigned char)volatilityCurve_.getExchangeId());
    message_->setString("ulid", volatilityCurve_.getUnderlyingId());
    message_->setLong("expd", expiryDateToLong(volatilityCurve_.getExpDate()));
    message_->setByte("ctid", (unsigned char)volatilityCurve_.getCurveTypeId());
    message_->setBoolean("iapl", volatilityCurve_.isApplied());
    message_->setBoolean("iafc", volatilityCurve_.shouldAutoFitCurve());
    message_->setBoolean("iafo", volatilityCurve_.shouldAutoFitOffset());
    message_->setBoolean("rfrq", volatilityCurve_._refitRequested.load());
    message_->setBoolean("ifrf", volatilityCurve_.isFutureReferencePriceFixed());
    message_->setDouble("misg", volatilityCurve_.getMinSigma());
    message_->setDouble("masg", volatilityCurve_.getMaxSigma());
    message_->setDouble("misp", volatilityCurve_.getMinSpot());
    message_->setDouble("masp", volatilityCurve_.getMaxSpot());
    message_->setDouble("fref", volatilityCurve_.getFutureReferencePrice());
    message_->setString("prmt", volatilityCurve_.getParameters());
    return true;
}

void VolatilityService::publish(VolatilityCurveBase const& curve_)
{
    shared_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_CURVE);
    toMapMessage(curve_, message);
    _producer->send(_destinationS2C.get(), message.get());
    LOG4CPLUS_INFO(_logger, "Publish Curve[" << toString(message.get()) << "]");
}

std::vector<std::shared_ptr<VolatilityCurveBase>> VolatilityService::getAllVolatilityCurves() const            
{ 
    std::vector<std::shared_ptr<VolatilityCurveBase>> result;
    for (auto &pair : _curves)
        result.push_back(pair.second);
    return result; 
}

std::shared_ptr<VolatilityCurveBase> VolatilityService::getCurrentVolatilityCurve(ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expiryDate_)
{
    return _currentCurveByExpiry[exchangeId_][underlyingId_][expiryDate_];
}

void VolatilityService::writeImpliedVolToDatabase(string const& underlying_)
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (!instruments)
    {
        return;
    }
    string unixTimestamp = to_string(duration_cast<seconds>(system_clock::now().time_since_epoch()).count());
    size_t instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    set<pair<ExpiryDateType, int>> writedExpDateStrike;
    _redisClient.multi([](cpp_redis::reply& reply){});
    for (size_t i = 0; i < instrumentsSize; ++i)
    {
        if (strcmp(instruments[i].underlyingId, underlying_.c_str()) != 0) continue;
        if (instruments[i].isCall == CALL)
        {
            Instrument const& callInstrument = instruments[i]; 
            if (!callInstrument.pPairInstrument) continue;
            if (writedExpDateStrike.find({callInstrument.expDate, callInstrument.strike}) != writedExpDateStrike.end()) continue;
            Instrument const& putInstrument = *callInstrument.pPairInstrument;
            stringstream ss;
            ss << "ImpliedVol:" << callInstrument.underlyingId << ":" << callInstrument.expDate << ":" << callInstrument.strike;
            string key = ss.str();
            LOG4CPLUS_INFO(_logger, "Key=" << key << ", Call InstrumentId=" << callInstrument.instrumentId << ", Put InstrumentId=" << putInstrument.instrumentId);
            double putBidImpliedVol = putInstrument.bidImpliedVolatility;
            double putAskImpliedVol = putInstrument.askImpliedVolatility;
            double callBidImpliedVol = callInstrument.bidImpliedVolatility;
            double callAskImpliedVol = callInstrument.askImpliedVolatility;
            vector<double> impliedVolVec{callBidImpliedVol, callAskImpliedVol, putBidImpliedVol, putAskImpliedVol};
            std::sort(impliedVolVec.begin(), impliedVolVec.end());
            double bidImpliedVol = impliedVolVec[1];
            double askImpliedVol = impliedVolVec[2];
            double impliedVol = (bidImpliedVol + askImpliedVol) / 2;
            if ((bidImpliedVol == 0 && askImpliedVol == 0) 
                    || (putInstrument.tradingStatus == InstrumentTradingStatus::SupervisedStop || callInstrument.tradingStatus == InstrumentTradingStatus::SupervisedStop))
            {
                _redisClient.eval(_copySortedSetHeadScript, 2, {key, unixTimestamp}, {}, [](cpp_redis::reply &reply){});                
                writedExpDateStrike.insert({callInstrument.expDate, callInstrument.strike});
            }
            else if (putInstrument.tradingStatus != InstrumentTradingStatus::Trading || callInstrument.tradingStatus != InstrumentTradingStatus::Trading)
            {
                //_redisClient.discard([](cpp_redis::reply &reply){});
                //_redisClient.commit();
                //return;
            }
            else
            {
               _redisClient.zadd(key, {"NX"}, {{unixTimestamp, to_string(impliedVol) + ":" + unixTimestamp}}, [](cpp_redis::reply & reply){}); 
               writedExpDateStrike.insert({callInstrument.expDate, callInstrument.strike});
            }
            _redisClient.zremrangebyrank(key, 0, -_maxNumOfImpliedVolRecords - 1, [](cpp_redis::reply & reply){});
        }
    }
    _redisClient.exec([](cpp_redis::reply& reply){});
    _redisClient.commit();
}

void VolatilityService::calcImpliedVol()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (!instruments) return;
    size_t instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    for (size_t i = 0; i < instrumentsSize; ++i)
    {
        Instrument & instrument = instruments[i];
        if (instrument.isDeleted) continue;
		if (instrument.instrumentType != InstrumentType::Options) continue;
        if (instrument.bid1VolumeOnMarket != 0)
        {
            double bidImpliedVol = OptionPricingUtility::getImpliedVolatility(BID_, instrument);
            instrument.bidImpliedVolatility = bidImpliedVol;
        }
        if (instrument.ask1VolumeOnMarket != 0)
        {
            double askImpliedVol = OptionPricingUtility::getImpliedVolatility(ASK_, instrument);
            instrument.askImpliedVolatility = askImpliedVol;
        }
    }
}

void VolatilityService::onNewInstrument(Instrument* pInstrument_)
{
    _newInstrumentQueue.enqueue(pInstrument_);
}
void VolatilityService::addInstrumentToCurves(Instrument* pInstrument)
{
    if (!pInstrument) return;
    auto pCurves = getVolatilityCurves(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expDate);
    for (auto pCurve : pCurves)
    {
        pCurve->insertInstrument(pInstrument);
    }
}
