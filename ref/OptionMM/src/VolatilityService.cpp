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
#include "RestrainedMarketImpliedCurve.h"
#include "SviCurve.h"
#include "TimeService.h"
#include "MarketDataService.h"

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
		LOG4CPLUS_ERROR(_logger_all, "定价计算服务无法启动，因为Instrument Manager未就绪！");
		return false;
	}
	else
	{
        MarketDataService::getInstance().registerQuoteRequestListener(this);
		_isThreadRunning = true;
        if (RISK_FUTURE_MODE)
        {
            _volatilityThread = thread(&VolatilityService::runFuture, this);
        }
        else
        {
            _volatilityThread = thread(&VolatilityService::runOption, this);
        }
		LOG4CPLUS_INFO(_logger_all, "定价计算服务启动完成！");
		return true;
	}
}

bool VolatilityService::stop()
{
	try
	{
		_isThreadRunning = false;
		if (_volatilityThreadOld.joinable())
		{
			_volatilityThreadOld.join();
		}
		if (_volatilityThread.joinable())
		{
			_volatilityThread.join();
		}
		LOG4CPLUS_INFO(_logger_all, "波动率计算服务已停止！");
		return true;
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger_all, "波动率计算服务停止失败，原因：" << ex.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger_all, "波动率计算服务停止失败！");
	}
	return false;
}


//dev新增
void VolatilityService::loadFromDatabase()
{
    for (auto & databaseCurve : DatabaseManager::getInstance().queryAllVolatilityCurves())
    {
        ExpiryDateType expiryDate = longToExpiryDate(databaseCurve.expDate);
        Expiry* pExpiry = InstrumentManager::getInstance().getExpiry(databaseCurve.productId, expiryDate);
        if (pExpiry)
        {
            databaseCurve.pExpiry = pExpiry;
            shared_ptr<VolatilityCurveBase> pCurve;
            switch(databaseCurve.curveTypeId)
            {
                case CURVE_TYPE_RESTRAINED_MARKET_IMPLIED:
                    pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<RestrainedMarketImpliedCurve>(databaseCurve))).first->second;
                    break;
                case CURVE_TYPE_SVI:
                    pCurve = _curves.emplace(make_pair(databaseCurve.name, make_shared<SviCurve>(databaseCurve))).first->second;
                    break;
                default:
                    LOG4CPLUS_ERROR(_logger_all, "Unknown curve type id:" << databaseCurve.curveTypeId);
                    continue;
            }
            pCurve->setLastFitTime(chrono::system_clock::now());
            if (pCurve->_isApplied)
            {
                if (pCurve->_pExpiry->pCurve)
                {
                    LOG4CPLUS_WARN(_logger_all, "Multiple curves applied. Omitting[" << pCurve->_name << "]");
                }
                else
                {
                    pCurve->_pExpiry->pCurve = pCurve;
                }
            }
            LOG4CPLUS_INFO(_logger_all, "Curve[" << pCurve->_name << "] loaded from database [ " << pCurve->toString() << "]");
        }
        else
        {
            LOG4CPLUS_WARN(_logger_all, "Curve without expiry, productId=" << databaseCurve.productId << ", expDate=" << databaseCurve.expDate);
        }
    }
}
//dev新增end

bool VolatilityService::initialize(unsigned int timerIntervalInMilliseconds_)
{
	LOG4CPLUS_INFO(_logger_all, "Initializing VolatilityService....");
	_pMessagingService = &MessagingService::getInstance();
	_timerIntervalInMilliseconds = timerIntervalInMilliseconds_;
	setupMessageProcessor();
	loadFromDatabase();

	LOG4CPLUS_INFO(_logger_all, "Finished Initializing VolatilityService....");
	return true;
}

VolatilityService& VolatilityService::getInstance()
{
	static VolatilityService instance;
	return instance;
}

VolatilityService::VolatilityService() : _isThreadRunning(false),
    _marketDataNoSelfOrderArray(new MarketData[MAX_INSTRUMENT_NUM])
{
	_logger_all = log4cplus::Logger::getInstance("VolatilityService");
	_volLogger = log4cplus::Logger::getInstance("VolPrint");
}

VolatilityService::~VolatilityService()
{
	if(!_isStopOnUnexpectedExit)
	{
		stop();
	}
}

bool VolatilityService::stopOnUnexpectedExit()
{
	_isStopOnUnexpectedExit = true;
	return stop();
}

void VolatilityService::logVolInfo()
{
	QuoteRequest quoteRequest;
    bool isQuoteRequest = false;
    string quoteRequestInstrument;
	if (_quoteRequestQueue.try_dequeue(quoteRequest))
	{
	    LOG4CPLUS_INFO(_volLogger, "quoteRequest:" << quoteRequest);
        isQuoteRequest = true;
        quoteRequestInstrument = quoteRequest.instrumentId;
	}

    auto nowTime = getNowTimeNs();
    bool isTimeDue = false;
    if (nowTime - _lastMarketDataVolTime > 300000000000)
    {
        // 5分钟记录一次
        isTimeDue = true; 
        _lastMarketDataVolTime = getNowTimeNs();
    }

    if (!isQuoteRequest && !isTimeDue)
    {
        return;
    }

    for (auto it = _curves.begin(); it != _curves.end(); it++)
    {
        std::shared_ptr<VolatilityCurveBase> curve = it->second;
        if (curve->isApplied())
        {
            if (curve->_curveTypeId == CURVE_TYPE_RESTRAINED_MARKET_IMPLIED
                || curve->_curveTypeId == CURVE_TYPE_SVI)
            {
                for (auto& [strike, insPair] : curve->_pExpiry->instrumentPairByStrike)
                {
                    auto iter = curve->_pExpiry->instrumentPairByStrike.find(strike);
                    if (iter != curve->_pExpiry->instrumentPairByStrike.end())
                    {
                        if (nullptr == iter->second.pPut || nullptr == iter->second.pCall)
                        {
                            continue;
                        }
                        auto pPutInstrument = iter->second.pPut;
                        auto pCallInstrument = iter->second.pCall;
                        if (pPutInstrument == nullptr || pCallInstrument == nullptr || pPutInstrument->isDeleted || pCallInstrument->isDeleted)
                        {
                            continue;
                        }

                        // 没到统计间隔时间，同时也不是询价合约
                        if (!isTimeDue && (quoteRequestInstrument != pPutInstrument->instrumentId && quoteRequestInstrument != pCallInstrument->instrumentId))
                        {
                            continue;
                        }

                        stringstream s;
                        if (pPutInstrument->pExpiry != nullptr
                            && pPutInstrument->pExpiry->pBaseInstrument != nullptr
                            && pPutInstrument->pExpiry->pBaseInstrument->pMarketData != nullptr
                            )
                        {
                            s << "base_ins:" << pPutInstrument->pExpiry->pBaseInstrument->instrumentId;
                            s << " base_ask_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& ask = pPutInstrument->pExpiry->pBaseInstrument->pMarketData->asks[i];
                                if (ask && ask->volume > 0)
                                {
                                    s << "p:" << ask->price << ",v:" << ask->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                            s << " base_bid_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& bid = pPutInstrument->pExpiry->pBaseInstrument->pMarketData->bids[i];
                                if (bid && bid->volume > 0)
                                {
                                    s << "p:" << bid->price << ",v:" << bid->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                        }
                        s << " call_ins:" << pCallInstrument->instrumentId
                            << " put_ins:" << pPutInstrument->instrumentId
                            << " timestamp:" << nowTime
                            << " call_t:" << OptionPricingUtility::getT(*pCallInstrument)
                            << " put_t:" << OptionPricingUtility::getT(*pPutInstrument)
                            << " call_is_responding:" << pCallInstrument->isOnlyResponding
                            << " put_is_responding:" << pPutInstrument->isOnlyResponding
                            << " mean_vol:" << curve->getMarketDataVolValue(strike)
                            << " call_bid_implied_vol:" << pCallInstrument->bidImpliedVolatility
                            << " call_ask_implied_vol:" << pCallInstrument->askImpliedVolatility
                            << " call_theo_vol:" << pCallInstrument->theoreticalVolatility
                            << " call_theo_price:" << pCallInstrument->theoreticalPrice
                            << " put_bid_implied_vol:" << pPutInstrument->bidImpliedVolatility
                            << " put_ask_implied_vol:" << pPutInstrument->askImpliedVolatility
                            << " put_theo_vol:" << pPutInstrument->theoreticalVolatility
                            << " put_theo_price:" << pPutInstrument->theoreticalPrice;

                        auto pMarketData = pPutInstrument->pMarketData;
                        if (NULL != pMarketData)
                        {
                            s << " put_ask_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& ask = pMarketData->asks[i];
                                if (ask && ask->volume > 0)
                                {
                                    s << "p:" << ask->price << ",v:" << ask->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                            s << " put_bid_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& bid = pMarketData->bids[i];
                                if (bid && bid->volume > 0)
                                {
                                    s << "p:" << bid->price << ",v:" << bid->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                        }

                        pMarketData = pCallInstrument->pMarketData;
                        if (NULL != pMarketData)
                        {
                            s << " call_ask_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& ask = pMarketData->asks[i];
                                if (ask && ask->volume > 0)
                                {
                                    s << "p:" << ask->price << ",v:" << ask->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                            s << " call_bid_price[";
                            for (int i = 0; i < MaxMarketDataLevel; ++i)
                            {
                                auto& bid = pMarketData->bids[i];
                                if (bid && bid->volume > 0)
                                {
                                    s << "p:" << bid->price << ",v:" << bid->volume << "|";
                                }
                                else
                                {
                                    s << "p:" << 0 << ",v:" << 0 << "|";
                                }
                            }
                            s << "]";
                        }
                        LOG4CPLUS_WARN(_volLogger, s.str());
                    }
                }
            }
        }
    }
}

void VolatilityService::onQuoteRequest(const QuoteRequest& quoteRequest_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_quoteRequestQueue.try_enqueue(quoteRequest_));
		if (retries >= MAX_SEND_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger_all, "将QuoteRequest(" << quoteRequest_ << ")推入队列时出现超过最大尝试次数.");
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "将QuoteRequest推入队列时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger_all, "将QuoteRequest推入队列时出现异常.异常信息:无");
	}
}

bool VolatilityService::applyVolatilityCurve(string const& name_)
{
    bool result = false;
    try
    {
        if (InstrumentManager::getInstance().isReady() == false)
        {
            LOG4CPLUS_INFO(_logger_all, "应用波动率曲线失败，因为Instrument Manager is not Ready!");
            return false;
        }
        if (_curves.find(name_) == _curves.end())
        {
            LOG4CPLUS_ERROR(_logger_all, "Curve[" << name_ << "] doesn't exist. Apply failed.");
            return false;
        }
        auto newCurve = _curves[name_];
        auto currentCurve = newCurve->_pExpiry->pCurve;
        if (currentCurve)
        {
            currentCurve->unapply();
            DatabaseManager::getInstance().syncUpdateVolatilityCurve(currentCurve->toDatabaseCurve()); // 应改为异步插入，如果失败重新插入,最好在DatabaseManager中处理
            LOG4CPLUS_INFO(_logger_all, "曲线" << currentCurve->_name << "反应用成功！");
            publish(*currentCurve);
        }
        newCurve->apply();
        newCurve->_pExpiry->pCurve = newCurve;
        DatabaseManager::getInstance().syncUpdateVolatilityCurve(newCurve->toDatabaseCurve());
        newCurve->setLastFitTime(chrono::system_clock::now());
        LOG4CPLUS_INFO(_logger_all, "曲线" << name_ << "应用成功.");
        publish(*newCurve);
        updateVolatility(newCurve->_pExpiry);
    }
    catch (exception &ex)
    {
        LOG4CPLUS_ERROR(_logger_all, "更新波动率曲线失败，原因：" << ex.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger_all, "更新波动率曲线失败！");
    }
    return result;
}

void VolatilityService::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(VOLATILITY_CURVE_MESSAGE)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void VolatilityService::onMessage()
{
	shared_ptr<MapMessage> mapMessage(dynamic_cast<MapMessage*> (_consumer->receiveNoWait()));
	if (!mapMessage) return;
	LOG4CPLUS_INFO(_logger_all, "Get Message: " << toString(mapMessage.get()));
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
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
	case DELETE_VOLATILITY_CURVE:
		handleDeleteVolatilityCurveRequest(mapMessage);
		break;
	case APPLY_VOLATILITY_CURVE:
		handleApplyVolatilityCurveRequest(mapMessage);
		break;
	case QUERY_AUTO_FIT_SWITCH:
		handleQueryAutoFitSwitchRequest(mapMessage);
		break;
	case SET_AUTO_FIT_SWITCH:
		handleSetAutoFitSwitchRequest(mapMessage);
		break;
	case QUERY_HOLIDAYS:
		handleQueryHolidays(mapMessage);
		break;
	case SET_HOLIDAYS:
		handleSetHolidays(mapMessage);
		break;
	default:
		break;
	}
}

void VolatilityService::handleQueryAutoFitSwitchRequest(shared_ptr<MapMessage> message_)
{
	try
	{
		shared_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)SET_AUTO_FIT_SWITCH);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("daf", this->_disableAutoFit);
		_producer->send(_destinationS2C.get(), message.get());
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Add Volatility Failed. Reason:" << e.what());
	}
}

void VolatilityService::handleSetAutoFitSwitchRequest(shared_ptr<MapMessage> message_)
{
	try
	{
		for (auto name : message_->getMapNames())
		{
			if (name == "daf")
			{
				bool newDisableAutoFit = message_->getBoolean(name);
				if (_disableAutoFit && !newDisableAutoFit)
				{
					for (auto it = _curves.begin(); it != _curves.end(); it++)
					{
						if (auto curve = it->second; curve->isApplied())
						{
							curve->setLastFitTime(chrono::system_clock::now());
						}
					}
				}
				this->_disableAutoFit = newDisableAutoFit;
				LOG4CPLUS_ERROR(_logger_all, "Get Auto Fit Switch:" << _disableAutoFit);
			}
		}
		shared_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)SET_AUTO_FIT_SWITCH);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("daf", this->_disableAutoFit);
		_producer->send(_destinationS2C.get(), message.get());

		for (auto it = _curves.begin(); it != _curves.end(); it++)
		{
			if (auto curve = it->second; curve->isApplied())
			{
				publish(*curve);
			}
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Add Volatility Failed. Reason:" << e.what());
	}
}

void VolatilityService::handleQueryAllVolatilityCurvesRequest(shared_ptr<MapMessage> message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		for (auto const& pair : _curves)
		{
			auto& curve = pair.second;
			shared_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_VOLATILITY_CURVES);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBoolean("IsLast", false);
			toMapMessage(*curve, message);
			_producer->send(tmpDest.get(), message.get());
			LOG4CPLUS_INFO(_logger_all, "Query All Curves[" << toString(message.get()) << "]");
		}
		shared_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_VOLATILITY_CURVES);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("daf", this->_disableAutoFit);
		message->setBoolean("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Add Volatility Failed. Reason:" << e.what());
	}
}

void VolatilityService::handleUpdateVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
	try
	{
		if (!message_->itemExists("curveName"))
		{
			LOG4CPLUS_ERROR(_logger_all, "Handle Update Curve Request Failed. No curveName[" << toString(message_.get()) << "]");
			return;
		}
		auto& curve = _curves[message_->getString("curveName")];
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
                curve->setMinSigma(message_->getDouble(name));
			}
			else if (name == "maxSigma")
			{
                curve->setMaxSigma(message_->getDouble(name));
			}
			else if (name == "minSpot")
			{
                curve->setMinSpot(message_->getDouble(name));
			}
			else if (name == "maxSpot")
			{
                curve->setMaxSpot(message_->getDouble(name));
			}
			else if (name == "futureReference")
			{
                curve->setFutureReferencePrice(message_->getDouble(name));
			}
            //dev新增
            else if (name == "fitPendingConfirm")
            {
                curve->setFitPendingConfirm(message_->getBoolean(name));
            }
            //dev新增end
			else if (name == "parameters")
			{
				curve->setParameters(message_->getString(name));
			}
		}
        //dev新增
        if (curve->_pExpiry)
        {
            curve->_pExpiry->updated = true;
        }
        //dev新增end


		DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve->toDatabaseCurve());
		publish(*curve);
        //dev新增
        updateVolatility(curve->_pExpiry);
        //dev新增end
    }
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Update Curve Failed. Reason:" << e.what());
	}
}

void VolatilityService::handleDeleteVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
    string curveName = message_->getString("curveName");
    if (_curves.find(curveName) != _curves.end())
    {
	    auto& curve = _curves[message_->getString("curveName")];
        if(!curve->isApplied())
        {
            curve->_isDeleted = true;
		    LOG4CPLUS_ERROR(_logger_all, "delete curve:" << curveName);
		    DatabaseManager::getInstance().syncDeleteVolatilityCurve(curve->toDatabaseCurve());
            publish(*curve);
            _curves.erase(curveName);
		}
    }
}

void VolatilityService::handleAddVolatilityCurveRequest(std::shared_ptr<cms::MapMessage> message_)
{
	try
	{
		string curveName = message_->getString("curveName");
		string productId = message_->getString("productId");
		ExpiryDateType expiryDate = longToExpiryDate(message_->getLong("expiryDate"));
		CurveTypeId curveTypeId = (CurveTypeId)message_->getByte("curveTypeId");
		double minSigma = message_->getDouble("minSigma");
		double maxSigma = message_->getDouble("maxSigma");
		double minSpot = message_->getDouble("minSpot");
		double maxSpot = message_->getDouble("maxSpot");
		if (_curves.find(curveName) != _curves.end())
		{
			LOG4CPLUS_ERROR(_logger_all, "Curve name[" << curveName << "]already exists，add curve failed.");
			return;
		}

		Expiry* pExpiry = InstrumentManager::getInstance().getExpiry(productId, expiryDate);
		if (!pExpiry) return;
		shared_ptr<VolatilityCurveBase> pCurve;
		switch (curveTypeId)
		{
		case CURVE_TYPE_RESTRAINED_MARKET_IMPLIED:
			pCurve = make_shared<RestrainedMarketImpliedCurve>(curveName, pExpiry, minSigma, maxSigma, minSpot, maxSpot);
;
			break;
		case CURVE_TYPE_SVI:
			pCurve = make_shared<SviCurve>(curveName, pExpiry, minSigma, maxSigma, minSpot, maxSpot);
			break;
		default:
			LOG4CPLUS_ERROR(_logger_all, "Unknown curve type id:" << static_cast<int>(curveTypeId));
			return;
		}
		_curves[curveName] = pCurve;
		DatabaseManager::getInstance().syncInsertVolatilityCurve(pCurve->toDatabaseCurve());
		publish(*pCurve);

		updateVolatility(pCurve->_pExpiry);
    }
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Add Curve Failed. Reason:" << e.what());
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
		LOG4CPLUS_ERROR(_logger_all, "Apply Curve Failed. Reason:" << e.what());
	}
}

bool VolatilityService::toMapMessage(VolatilityCurveBase const& volatilityCurve_, std::shared_ptr<cms::MapMessage>& message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger_all, "生成Volatility Curve消息失败，创建的message为空");
		return false;
	}
	message_->setString("curveName", volatilityCurve_.getName());
    
    message_->setString("productId", volatilityCurve_._pExpiry->productId);
    message_->setLong("expiryDate", volatilityCurve_._pExpiry->expDate.time_since_epoch().count());

	message_->setByte("curveTypeId", (unsigned char)volatilityCurve_.getCurveTypeId());
	message_->setBoolean("isApplied", volatilityCurve_.isApplied());
	message_->setBoolean("isAutoFitCurve", volatilityCurve_.shouldAutoFitCurve());
	message_->setBoolean("isAutoFitOffset", volatilityCurve_.shouldAutoFitOffset());

	message_->setBoolean("refitRequested", volatilityCurve_._refitRequested.load());
	message_->setBoolean("isFutureReferenceFixed", volatilityCurve_.isFutureReferencePriceFixed());
	message_->setDouble("minSigma", volatilityCurve_.getMinSigma());
	message_->setDouble("maxSigma", volatilityCurve_.getMaxSigma());

	message_->setDouble("minSpot", volatilityCurve_.getMinSpot());
	message_->setDouble("maxSpot", volatilityCurve_.getMaxSpot());
	message_->setDouble("futureReference", volatilityCurve_.getFutureReferencePrice());
	message_->setString("parameters", volatilityCurve_.getParameters());
	message_->setString("parametersOld", volatilityCurve_._parameterStrOld);
    message_->setBoolean("fitPendingConfirm", volatilityCurve_._fitPendingConfirm);

    message_->setBoolean("fitPendingConfirm", volatilityCurve_._fitPendingConfirm || _disableAutoFit);
    message_->setBoolean("isDeleted", volatilityCurve_._isDeleted);
	//dev新增end
    message_->setString("autoFitErrror", volatilityCurve_._autoFitError);

    // svi曲线停止自动拟合状态反馈 用于客户端显示红色
    // 1 全局的自动拟合开关
    // 2 曲线自身的自动拟合功能开关
    // 如果该值为true 客户端显示红色 如果该值为 false 再使用当前逻辑判断显示的颜色
    message_->setBoolean("disableAutoFit", _disableAutoFit || !volatilityCurve_.shouldAutoFitCurve());

    return true;
}

void VolatilityService::publish(VolatilityCurveBase const& curve_)
{
    if (curve_._pExpiry == nullptr)
    {
        LOG4CPLUS_INFO(_logger_all, "curve " << curve_.getName() << " expiry is invalid");
        return;
    }
	shared_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_CURVE);
	toMapMessage(curve_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger_all, "Publish Curve[" << toString(message.get()) << "]");
}

std::vector<std::shared_ptr<VolatilityCurveBase>> VolatilityService::getAllVolatilityCurves() const
{
	std::vector<std::shared_ptr<VolatilityCurveBase>> result;
	for (auto& pair : _curves)
		result.push_back(pair.second);
	return result;
}

void VolatilityService::onFair(Instrument* pInstrument)
{
	if (pInstrument == nullptr) return;

	double tick = pInstrument->minimumTick;
	auto bid_price0 = pInstrument->pMarketData->bids[0]->price;
	auto ask_price0 = pInstrument->pMarketData->asks[0]->price;
	auto bid_volume0 = pInstrument->pMarketData->bids[0]->volume;
	auto ask_volume0 = pInstrument->pMarketData->asks[0]->volume;

    PriceType last = pInstrument->pMarketData->lastPrice;

    if (pInstrument->pMarketData->tradedVolume != 0)
    {
        if (bid_volume0 != 0 && ask_volume0 != 0)
        {
            double microPrice = (bid_price0 * ask_volume0 + ask_price0 * bid_volume0) / (bid_volume0 + ask_volume0);

            double midPrice = (bid_price0 + ask_price0) / 2;
            
            //hybrid
            if (ask_price0 - bid_price0 > tick)
            {
                //没有足够流动性,则midPrice
                pInstrument->theoreticalPrice = midPrice;
            }
            else
            {
                //有流动性,则microPrice
                pInstrument->theoreticalPrice = microPrice;
            }
            return;
        }
        else if (bid_volume0 != 0)
        {
            pInstrument->theoreticalPrice = max<PriceType>(last, bid_price0);
            return;
        }
        else if (ask_volume0 != 0)
        {
            pInstrument->theoreticalPrice = min<PriceType>(last, ask_price0);
            return;
        }
        else
        {
            pInstrument->theoreticalPrice = last;
            return;
        }
    }
    else
    {
        if (bid_volume0 != 0 && ask_volume0 != 0)
        {
            double microPrice = (bid_price0 * ask_volume0 + ask_price0 * bid_volume0) / (bid_volume0 + ask_volume0);

            double midPrice = (bid_price0 + ask_price0) / 2;
            
            //hybrid
            if (ask_price0 - bid_price0 > tick)
            {
                //没有足够流动性,则midPrice
                pInstrument->theoreticalPrice = midPrice;
            }
            else
            {
                //有流动性,则microPrice
                pInstrument->theoreticalPrice = microPrice;
            }
            return;
        }
        else if (bid_volume0 != 0)
        {
            pInstrument->theoreticalPrice = bid_price0;
            return;
        }
        else if (ask_volume0 != 0)
        {
            pInstrument->theoreticalPrice = ask_price0;
            return;
        }
        else
        {
            // 当推了第一幅切片 bidvolume=0 askvolume=0 保留历史理论价
            // pInstrument->theoreticalPrice = NAN;
            return;
        }
    }
	return;
}

void VolatilityService::onEWMA(Instrument* pInstrument, bool isMaker) {
    if (!pInstrument) return;
    if (!pInstrument->pExpiry) return;
    if (!pInstrument->pExpiry->pBaseInstrument) return;

	uint64_t time_interval = 0;

    // refer和maker不是同一个合约
    // 需要等两个行情都到才会计算ewma
    if (isMaker)
    {
        // 如果是maker的行情 就只会更新一个期限的信息
        auto pMakerMarketData = pInstrument->pMarketData;
        auto pReferMarketData = pInstrument->pExpiry->pBaseInstrument->pMarketData;
        // 10ms
        if (!pReferMarketData)
        {
            return;
        }
        time_interval = (pMakerMarketData->timeStamp - pReferMarketData->timeStamp) / 1e+6; //转ms
        if (time_interval > 10)
        {
            // maker的行情来了 refer的行情没来 不更新baseOffset
            return;
        }

        double baseOffset = pInstrument->theoreticalPrice - pInstrument->pExpiry->pBaseInstrument->theoreticalPrice;

        double alpha = 0.;
        if (pInstrument->pExpiry->baseOffsetCycle != 0)
        {
            alpha = 1.0 / pInstrument->pExpiry->baseOffsetCycle;
        }

        if (isnan(pInstrument->pExpiry->baseOffset))
        {
            pInstrument->pExpiry->baseOffset = baseOffset;
        }
        else
        {
            // alpha = 0 pInstrument->pExpiry->baseOffset 取老的
            // alpha = 1 baseOffset 取新的
            pInstrument->pExpiry->baseOffset = (1 - alpha) * pInstrument->pExpiry->baseOffset + alpha * baseOffset;
        }
    }
    else
    {
        // 来的是refer 主力行情
        // 主力行情的到来
        // 要更新多个期限的ewma信息
        auto pReferMarketData = pInstrument->pMarketData;

        auto referTime = pInstrument->pExpiry->pBaseInstrument->marketDataRecvOriginTime;
        // 找到所有以此为主力的期限
        Expiry* expiries = InstrumentManager::getInstance().getExpiries();
        int numOfExpiries = InstrumentManager::getInstance().getNumOfExpiries();

        // 记当前合约为 target

        // 多种场景 
        // 1 真refer 以它为refer的是自己
        // 2 真refer 以它为refer的是其他期限
        // 3 真refer 有以它为refer的期限 并且它的refer不是自己
        // 4 假refer 没有以它为refer的期限 反而它的refer不是自己

        // 处理1 2 和3的第一部分
        for (int i  = 0; i < numOfExpiries; ++i)
        {
            Expiry* pExpiry = expiries + i;
            if (strcmp(pExpiry->underlyingId, pInstrument->underlyingId) != 0)
            {
                continue;
            }
            // 更新交易状态
            // 该期限的refer是 target
            if (pExpiry->pBaseInstrument == pInstrument)
            {
                auto pFutureInstrument = pExpiry->pFutureInstrument;
                if (!pFutureInstrument) continue;
                
                // 处理refer和maker是同一个合约的场景
                if (pFutureInstrument == pInstrument)
                {
                    // refer和maker是同一个合约
                    pExpiry->baseOffset = 0;
                    // 定价也放在这个地方 主力的mid在这种场景下等于pInstrument->theoreticalPrice
                    pInstrument->suggestedMidPrice = pInstrument->theoreticalPrice;
                    pushPricingInfoToPersist(pExpiry, referTime);
                    write([pExpiry](PricingFinishedMessage& msg){msg.pExpiry = pExpiry;});
                    continue;
                }
                // 处理refer和maker是同一个合约的场景 end

                auto pMakerMarketData = pExpiry->pFutureInstrument->pMarketData;
                if (!pMakerMarketData) continue;

                time_interval = (pReferMarketData->timeStamp - pMakerMarketData->timeStamp) / 1e+6; //转ms
                if (time_interval > 10)
                {
                    // maker的行情来了 refer的行情没来 不更新baseOffset
                    // 但是要定价
                    pExpiry->pFutureInstrument->suggestedMidPrice = pExpiry->pBaseInstrument->theoreticalPrice + pExpiry->baseOffset;
                    pushPricingInfoToPersist(pExpiry, referTime);
                    write([pExpiry](PricingFinishedMessage& msg){msg.pExpiry = pExpiry;});
                    continue;
                }

                double baseOffset = pFutureInstrument->theoreticalPrice - pExpiry->pBaseInstrument->theoreticalPrice;

                double alpha = 0.;
                if (pExpiry->baseOffsetCycle != 0)
                {
                    alpha = 1.0 / pExpiry->baseOffsetCycle;
                }

                if (isnan(pExpiry->baseOffset))
                {
                    pExpiry->baseOffset = baseOffset;
                    pExpiry->pFutureInstrument->suggestedMidPrice = pExpiry->pBaseInstrument->theoreticalPrice + pExpiry->baseOffset;
                    pushPricingInfoToPersist(pExpiry, referTime);
                    write([pExpiry](PricingFinishedMessage& msg){msg.pExpiry = pExpiry;});
                }
                else
                {
                    pExpiry->baseOffset = (1 - alpha) * pExpiry->baseOffset + alpha * baseOffset;
                    pExpiry->pFutureInstrument->suggestedMidPrice = pExpiry->pBaseInstrument->theoreticalPrice + pExpiry->baseOffset;
                    pushPricingInfoToPersist(pExpiry, referTime);
                    write([pExpiry](PricingFinishedMessage& msg){msg.pExpiry = pExpiry;});
                }
            }
        }

        // 处理3的第二部分和 4
        if (pInstrument->pExpiry->pBaseInstrument != pInstrument)
        {
            // 并且它的refer不是自己 refer变为maker 需要找真正的refer
            auto pMakerMarketData = pReferMarketData;
            auto pRealReferMarketData = pInstrument->pExpiry->pBaseInstrument->pMarketData;
            if (!pRealReferMarketData) return;

            time_interval = (pMakerMarketData->timeStamp - pRealReferMarketData->timeStamp) / 1e+6; //转ms
            if (time_interval > 10)
            {
                // maker的行情来了 refer的行情没来 不更新baseOffset
                // maker行情的到来 不会定价
                return;
            }
            double baseOffset = pInstrument->theoreticalPrice - pInstrument->pExpiry->pBaseInstrument->theoreticalPrice;

            double alpha = 0.;
            if (pInstrument->pExpiry->baseOffsetCycle != 0)
            {
                alpha = 1.0 / pInstrument->pExpiry->baseOffsetCycle;
            }

            if (isnan(pInstrument->pExpiry->baseOffset))
            {
                pInstrument->pExpiry->baseOffset = baseOffset;
            }
            else
            {
                // alpha = 0 pInstrument->pExpiry->baseOffset 取老的
                // alpha = 1 baseOffset 取新的
                pInstrument->pExpiry->baseOffset = (1 - alpha) * pInstrument->pExpiry->baseOffset + alpha * baseOffset;
            }
        }
    }
}

void VolatilityService::pushPricingInfoToPersist(Expiry* pExpiry_, int64_t time)
{
    if (!pExpiry_ && !pExpiry_->pFutureInstrument && !pExpiry_->pBaseInstrument) return;

    Pricing info;
    STRNCPY(info.makerInstrumentId, pExpiry_->pFutureInstrument->instrumentId, sizeof(info.makerInstrumentId));
    STRNCPY(info.referInstrumentId, pExpiry_->pBaseInstrument->instrumentId, sizeof(info.referInstrumentId));

    info.makerTheo = pExpiry_->pFutureInstrument->theoreticalPrice;
    info.makerMid = pExpiry_->pFutureInstrument->suggestedMidPrice;

    info.referTheo = pExpiry_->pBaseInstrument->theoreticalPrice;
    info.offset = pExpiry_->baseOffset;
    info.offsetCycle = pExpiry_->baseOffsetCycle;
    info.pricingTime = getNowTimeNs();
    info.referTime = time;
    
    if (!pushMsgForPersist(info))
    {
        LOG4CPLUS_ERROR(_logger_all, "persist Pricing " << pExpiry_->pFutureInstrument->instrumentId << " error");
    }
}

void VolatilityService::processMessage(MarketData const* message_)
{
    // 网卡行情不能标识新的行情切片的开始
    if (message_->pInstrument == nullptr) return;

    auto pInstrument = message_->pInstrument;

    if (RISK_FUTURE_MODE)
    {
        // 期货做市
        auto pExpiry = pInstrument->pExpiry;
        if (!pExpiry) return;

        if (pExpiry->tradingStatus != InstrumentTradingStatus::Auction
            && pExpiry->tradingStatus != InstrumentTradingStatus::MidBreak
            && pExpiry->tradingStatus != InstrumentTradingStatus::Trading
            )
        {
            // 只处理上面三个状态下的行情数据
            return;
        }

        onFair(pInstrument);

        if (auto pBaseInfo = pInstrument->pBaseInfo; pBaseInfo)
        {
            // refer收到行情
            // LOG4CPLUS_INFO(_logger_all, "BaseMd[" << ::toString(*message_));

            onEWMA(pInstrument, false);

            // 修改了期限中的baseoffset
            DatabaseManager::getInstance().upsertExpiry(pExpiry);
        }
        else
        {
            onEWMA(pInstrument, true);
            DatabaseManager::getInstance().upsertExpiry(pExpiry);
        }
    }
    else
    {
        // 期权做市
        if (!_newFrameStart)
        {
            _newFrameStart = true;
        }

        // 剔除自身的行情
        excludeUnwantedOrder(message_->pInstrument);

        // 对于期权来说是判断 当前这个行情 有期限会作为base了
        if (auto pBaseInfo = message_->pInstrument->pBaseInfo; pBaseInfo)
        {
            LOG4CPLUS_INFO(_logger_all, "BaseMd[" << ::toString(*message_->pInstrument->pMarketData));

            LOG4CPLUS_INFO(_logger_all, "ID=" << message_->pInstrument->instrumentId
                            << "|DynamicBase=" << pBaseInfo->dynamicBasePrice
                            << "|PrevDynamicBase=" << pBaseInfo->prevDynamicBasePrice
                            << "|BidSpd=" << pBaseInfo->dynamicBaseBidSpread
                            << "|AskSpd=" << pBaseInfo->dynamicBaseAskSpread
                            );
        }

        _lastMarketDataRecvTime = steady_clock::now();
    }
}

void VolatilityService::handleQueryHolidays(std::shared_ptr<cms::MapMessage> message_)
{
	string holidayStr = "";
	for (auto holiday : TimeService::getInstance().getHolidays())
	{
		holidayStr += to_string(expiryDateToLong(holiday)) + ';';
	}
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		shared_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)VOLATILITY_CURVE_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_HOLIDAYS);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setString("hlds", holidayStr);
		message->setDouble("hldw", TimeService::getInstance().getHolidayWeight());
		_producer->send(tmpDest.get(), message.get());
		LOG4CPLUS_INFO(_logger_all, "Publish Holidays[" << toString(message.get()) << "]");
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Publish Holidays Failed. Reason:" << e.what());
	}
}

void VolatilityService::handleSetHolidays(std::shared_ptr<cms::MapMessage> message_)
{
	try
	{
		set<ExpiryDateType> holidays;
		stringstream ss;
		ss.str(message_->getString("hlds"));
		string dayStr;
		while (getline(ss, dayStr, ';'))
		{
			if (!dayStr.empty())
			{
				holidays.insert(longToExpiryDate(stol(dayStr)));
			}
		}
		double holidayWeight = message_->getDouble("hldw");
		TimeService::getInstance().setHolidays(holidays, holidayWeight);

		_lastVolTimeFadeTime = steady_clock::time_point();

		LOG4CPLUS_INFO(_logger_all, "Get holidays[" << toString(message_.get()) << "]");
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger_all, "Set Holidays Failed. Reason:" << e.what());
	}
}

void VolatilityService::updateVolatility(Expiry* pExpiry_)
{
    if (pExpiry_->pCurve)
    {
        for (auto &[strike, insPair] : pExpiry_->pCurve->_pExpiry->instrumentPairByStrike)
        {
            double theoreticalVolatility = NAN;
            double theoreticalVolatilitySlope = NAN;
            double riskCurveSlopeDeriv = NAN;
            theoreticalVolatility = round(pExpiry_->pCurve->getRiskFitValue(strike) * 10000) / 10000;
            theoreticalVolatilitySlope = pExpiry_->pCurve->getRiskFitSlope(strike);
            riskCurveSlopeDeriv = pExpiry_->pCurve->getRiskCurveSlopeDeriv(strike);

            if (insPair.pCall)
            {
                Instrument* pInstrument = insPair.pCall;
                pInstrument->theoreticalVolatility = theoreticalVolatility;
                pInstrument->theoreticalVolatilitySlope = theoreticalVolatilitySlope;
                pInstrument->riskCurveSlopeDeriv = riskCurveSlopeDeriv;
            }
            if (insPair.pPut)
            {
                Instrument* pInstrument = insPair.pPut;
                pInstrument->theoreticalVolatility = theoreticalVolatility;
                pInstrument->theoreticalVolatilitySlope = theoreticalVolatilitySlope;
                pInstrument->riskCurveSlopeDeriv = riskCurveSlopeDeriv;
            }
        }
    }
    else
    {
        for (auto &[strike, insPair] : pExpiry_->instrumentPairByStrike)
        {
            if (insPair.pCall)
            {
                Instrument* pInstrument = insPair.pCall;
                pInstrument->theoreticalVolatility = NAN;
                pInstrument->theoreticalVolatilitySlope = NAN;
                pInstrument->riskCurveSlopeDeriv = NAN;
            }
            if (insPair.pPut)
            {
                Instrument* pInstrument = insPair.pPut;
                pInstrument->theoreticalVolatility = NAN;
                pInstrument->theoreticalVolatilitySlope = NAN;
                pInstrument->riskCurveSlopeDeriv = NAN;
            }
        }
    }
}

void VolatilityService::excludeUnwantedOrder(Instrument* pInstrument_)
{
    if (!pInstrument_->pMarketDataNoSelfOrder)
    {
        pInstrument_->pMarketDataNoSelfOrder = &_marketDataNoSelfOrderArray[_numOfMarketDataNoSelfOrder++];
    }
    auto& marketData_ = *pInstrument_->pMarketDataNoSelfOrder;
    marketData_ = *pInstrument_->pMarketData;

    auto& instrument = *pInstrument_;

    for (int level = 0; level < MAX_LEVEL; ++level)
    {
        if (marketData_.bids[0])
        {
            auto bidPrice = instrument.bidOrderPrice[level];
            auto bidVolume = instrument.bidVolume[level];
            if (abs(bidPrice - marketData_.bids[0]->price) < EPSILON_FOR_EQUALITY_COMPARISON)
            {
                marketData_.bids[0]->volume -= bidVolume;
            }
            if (marketData_.bids[0]->volume <= 0)
            {
                if (marketData_.bids[1])
                {
                    marketData_.bids[0] = marketData_.bids[1];
                    marketData_.bids[1] = marketData_.bids[2];
                    marketData_.bids[2] = marketData_.bids[3];
                    marketData_.bids[3] = marketData_.bids[4];
                    marketData_.bids[4].reset();
                }
            }
        }
        if (marketData_.asks[0])
        {
            auto askPrice = instrument.askOrderPrice[level];
            auto askVolume = instrument.askVolume[level];
            if (abs(askPrice - marketData_.asks[0]->price) < EPSILON_FOR_EQUALITY_COMPARISON)
            {
                marketData_.asks[0]->volume -= askVolume;
            }
            if (marketData_.asks[0]->volume <= 0)
            {
                if (marketData_.asks[1])
                {
                    marketData_.asks[0] = marketData_.asks[1];
                    marketData_.asks[1] = marketData_.asks[2];
                    marketData_.asks[2] = marketData_.asks[3];
                    marketData_.asks[3] = marketData_.asks[4];
                    marketData_.asks[4].reset();
                }
            }
        }
    }
}

void VolatilityService::updateImpliedVolatility(Expiry* pExpiry_)
{
    if (InstrumentManager::getInstance().isReady())
    {
        log4cplus::Logger expiryLogger = getLogger(pExpiry_);

        stringstream ss;
        ss << "Product=" << pExpiry_->productId << ",ExpiryDate=" << pExpiry_->expDate << ",T=" << pExpiry_->timeToExpiry << ",F=" << pExpiry_->theoreticalPrice << ",[\n";
        for (auto& [strike, insPair] : pExpiry_->instrumentPairByStrike)
        {
            auto pCall = insPair.pCall;
            auto pPut = insPair.pPut;
            
            PriceType basePrice = pExpiry_->theoreticalPrice;
            double r = pExpiry_->interestRate;

            if (pCall && !pCall->isDeleted)
            {
                if (auto pMarketData = pCall->pMarketData; pMarketData)
                {
                    auto pMd = pCall->pMarketData;
                    if (pCall->pMarketDataNoSelfOrder)
                    {
                        pMd = pCall->pMarketDataNoSelfOrder;
                    }

                    // if (pCall->tradingStatus == InstrumentTradingStatus::SupervisedStop)
                    // {
                    //     pCall->bidImpliedVolatility = NAN;
                    //     pCall->askImpliedVolatility = NAN;
                    // }
                    // else
                    // if (pMd->bids[0]->volume != 0 && pMd->asks[0]->volume != 0 && pMd->bids[0]->price == pMd->asks[0]->price)
                    // {
                    //     pCall->bidImpliedVolatility = NAN;
                    //     pCall->askImpliedVolatility = NAN;
                    // }
                    // else
                    {
                        int bidVolumeThreshold = pExpiry_->impliedVolVolumeThreshold;
                        int askVolumeThreshold = pExpiry_->impliedVolVolumeThreshold;
                        PriceType bestBid = NAN;
                        PriceType bestAsk = NAN;
                        for (auto const& depth : pMd->bids)
                        {
                            if (bidVolumeThreshold < 0 || depth->volume == 0)
                            {
                                break;
                            }
                            else
                            {
                                bestBid = depth->price;
                                bidVolumeThreshold -= depth->volume;
                            }
                        }
                        for (auto const& depth : pMd->asks)
                        {
                            if (askVolumeThreshold < 0 || depth->volume == 0)
                            {
                                break;
                            }
                            else
                            {
                                bestAsk = depth->price;
                                askVolumeThreshold -= depth->volume;
                            }
                        }

                        if (isfinite(bestBid))
                        {
                            pCall->bidImpliedVolatility = OptionPricingUtility::getImpliedVolatility(CALL, basePrice, strike, r, pExpiry_->timeToExpiry, bestBid, pExpiry_->optionPricingModel, pCall->bidImpliedVolatility);
                        }
                        else
                        {
                            pCall->bidImpliedVolatility = NAN;
                        }
                        
                        if (isfinite(bestAsk))
                        {
                            pCall->askImpliedVolatility = OptionPricingUtility::getImpliedVolatility(CALL, basePrice, strike, r, pExpiry_->timeToExpiry, bestAsk, pExpiry_->optionPricingModel, pCall->askImpliedVolatility);

                        }
                        else
                        {
                            pCall->askImpliedVolatility = NAN;
                        }
                    }
                }
                else
                {
                    pCall->bidImpliedVolatility = NAN;
                    pCall->askImpliedVolatility = NAN;
                }
                if (pCall->pMarketData)
                {
                    ss 
                    <<"Id:" << pCall->instrumentId
                    <<",mid_price:"<<0.5*(pCall->pMarketData->bids[0]->price + pCall->pMarketData->asks[0]->price)
                    << ",bidIV=" << pCall->bidImpliedVolatility
                    << ",askIV=" << pCall->askImpliedVolatility
                    << ",vega=" << pCall->vega << "|\n";
                }
                else
                {
                    ss 
                    <<"Id:" << pCall->instrumentId
                    << ",bidIV=" << pCall->bidImpliedVolatility
                    << ",askIV=" << pCall->askImpliedVolatility
                    << ",vega=" << pCall->vega << "|\n";
            }
            }

            if (pPut && !pPut->isDeleted)
            {
                if (auto pMarketData = pPut->pMarketData; pMarketData)
                {
                    auto pMd = pPut->pMarketData;
                    if (pPut->pMarketDataNoSelfOrder)
                    {
                        pMd = pPut->pMarketDataNoSelfOrder;
                    }
                    // if (pPut->tradingStatus == InstrumentTradingStatus::SupervisedStop)
                    // {
                    //     pPut->bidImpliedVolatility = NAN;
                    //     pPut->askImpliedVolatility = NAN;
                    // }
                    // else
                    // if (pMd->bids[0]->volume != 0 && pMd->asks[0]->volume != 0 && pMd->bids[0]->price == pMd->asks[0]->price)
                    // {
                    //     pPut->bidImpliedVolatility = NAN;
                    //     pPut->askImpliedVolatility = NAN;
                    // }
                    // else
                    {
                        int bidVolumeThreshold = pExpiry_->impliedVolVolumeThreshold;
                        int askVolumeThreshold = pExpiry_->impliedVolVolumeThreshold;
                        PriceType bestBid = NAN;
                        PriceType bestAsk = NAN;
                        for (auto const& depth : pMd->bids)
                        {
                            if (bidVolumeThreshold < 0 || depth->volume == 0)
                            {
                                break;
                            }
                            else
                            {
                                bestBid = depth->price;
                                bidVolumeThreshold -= depth->volume;
                            }
                        }
                        for (auto const& depth : pMd->asks)
                        {
                            if (askVolumeThreshold < 0 || depth->volume == 0)
                            {
                                break;
                            }
                            else
                            {
                                bestAsk = depth->price;
                                askVolumeThreshold -= depth->volume;
                            }
                        }

                        if (isfinite(bestBid))
                        {
                            pPut->bidImpliedVolatility = OptionPricingUtility::getImpliedVolatility(PUT, basePrice, strike, r, pExpiry_->timeToExpiry, bestBid, pExpiry_->optionPricingModel, pPut->bidImpliedVolatility);
                        }
                        else
                        {
                            pPut->bidImpliedVolatility = NAN;
                        }
                        if (isfinite(bestAsk))
                        {
                            pPut->askImpliedVolatility = OptionPricingUtility::getImpliedVolatility(PUT, basePrice, strike, r, pExpiry_->timeToExpiry, bestAsk, pExpiry_->optionPricingModel, pPut->askImpliedVolatility);

                        }
                        else
                        {
                            pPut->askImpliedVolatility = NAN;
                        }
                    }
                }
                else
                {
                    pPut->bidImpliedVolatility = NAN;
                    pPut->askImpliedVolatility = NAN;
                }
                if (pPut->pMarketData)
                {
                    ss 
                    <<"Id:" << pPut->instrumentId 
                    <<",mid_price:"<<0.5*(pPut->pMarketData->bids[0]->price + pPut->pMarketData->asks[0]->price) 
                    << ",bidIV=" << pPut->bidImpliedVolatility 
                    << ",askIV=" << pPut->askImpliedVolatility 
                    << ",vega=" << pPut->vega << "|\n";
                }
                else
                {
                    ss 
                    <<"Id:" << pPut->instrumentId 
                    << ",bidIV=" << pPut->bidImpliedVolatility 
                    << ",askIV=" << pPut->askImpliedVolatility 
                    << ",vega=" << pPut->vega << "|\n";
                }
            }
        }
        ss << ']';
        LOG4CPLUS_INFO(expiryLogger, ss.str());
    }
}

void VolatilityService::updateOptionForward(Expiry* pExpiry_)
{
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);

    if (!InstrumentManager::getInstance().isReady())
    {
        LOG4CPLUS_WARN(expiryLogger, "InstrumentManager not ready. UpdateOrderBook skipped.");
        return;
    }
    vector<PriceVolume> bidPriceBook;
    vector<PriceVolume> askPriceBook;
    switch(pExpiry_->tradingStatus)
    {
        case InstrumentTradingStatus::Auction:
        case InstrumentTradingStatus::PreStart:
        case InstrumentTradingStatus::MidBreak:
        case InstrumentTradingStatus::Close:
            break;
        default:
            for (auto& [strike, syntheticPair] : pExpiry_->instrumentPairByStrike)
            {
                Instrument* pCall = syntheticPair.pCall;
                Instrument* pPut = syntheticPair.pPut;
                if (pCall && pPut && !pCall->excludedFromForwardCalc && !pPut->excludedFromForwardCalc)
                {
                    if (pCall->tradingStatus != InstrumentTradingStatus::Auction
                            && pPut->tradingStatus != InstrumentTradingStatus::Auction)
                    {
                        if (pCall->pMarketData && pPut->pMarketData)
                        {
                            auto r = pExpiry_->interestRate;
                            auto T = pExpiry_->timeToExpiry;
                            MarketData const* pCallMd = pCall->pMarketData;
                            if (pCall->pMarketDataNoSelfOrder)
                            {
                                pCallMd = pCall->pMarketDataNoSelfOrder;
                            }
                            MarketData const* pPutMd = pPut->pMarketData;
                            if (pPut->pMarketDataNoSelfOrder)
                            {
                                pPutMd = pPut->pMarketDataNoSelfOrder;
                            }
                            auto callMd = *pCallMd;
                            auto putMd = *pPutMd;
                            for (auto &callBid : callMd.bids)
                            {
                                if (callBid->volume != 0)
                                {
                                    for (auto &putAsk : putMd.asks)
                                    {
                                        if (putAsk->volume != 0)
                                        {
                                            PriceVolume& priceVolume = bidPriceBook.emplace_back();
                                            VolumeType volume = min(callBid->volume, putAsk->volume);
                                            priceVolume.price = OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, putAsk->price, callBid->price, pExpiry_->optionPricingModel);
                                            
                                            priceVolume.price = floor(priceVolume.price / pCall->minimumTick) * pCall->minimumTick;

                                            callBid->volume -= volume;
                                            putAsk->volume -= volume;
                                            priceVolume.volume = volume * pPut->instrumentMultiplier;
                                            if (callBid->volume == 0) break;
                                        }
                                    }
                                }
                                else
                                {
                                    for (auto &putAsk : putMd.asks)
                                    {
                                        if (putAsk->volume != 0)
                                        {
                                            PriceVolume& priceVolume = bidPriceBook.emplace_back();
                                            VolumeType volume = putAsk->volume;
                                            priceVolume.price = OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, putAsk->price, 0, pExpiry_->optionPricingModel);

                                            priceVolume.price = floor(priceVolume.price / pCall->minimumTick) * pCall->minimumTick;
                                            
                                            priceVolume.volume = volume * pPut->instrumentMultiplier;
                                        }
                                    }
                                }
                            }

                            for (auto &putBid : putMd.bids)
                            {
                                if (putBid->volume != 0)
                                {
                                    for (auto &callAsk : callMd.asks)
                                    {
                                        if (callAsk->volume != 0)
                                        {
                                            PriceVolume& priceVolume = askPriceBook.emplace_back();
                                            VolumeType volume = min(callAsk->volume, putBid->volume);
                                            priceVolume.price = OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, putBid->price, callAsk->price, pExpiry_->optionPricingModel);

                                            priceVolume.price = ceil(priceVolume.price / pCall->minimumTick) * pCall->minimumTick;
                                            
                                            priceVolume.volume = volume * pCall->instrumentMultiplier;
                                            if (putBid->volume == 0) break;
                                        }
                                    }
                                }
                                else
                                {
                                    for (auto &callAsk : callMd.asks)
                                    {
                                        if (callAsk->volume != 0)
                                        {
                                            PriceVolume& priceVolume = askPriceBook.emplace_back();
                                            VolumeType volume = callAsk->volume;
                                            priceVolume.price = OptionPricingUtility::getImpliedSpotForOneStrike(strike,  r, T, 0, callAsk->price, pExpiry_->optionPricingModel);

                                            priceVolume.price = ceil(priceVolume.price / pCall->minimumTick) * pCall->minimumTick;
                                            
                                            priceVolume.volume = volume * pCall->instrumentMultiplier;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (pExpiry_->pFutureInstrument && !pExpiry_->pFutureInstrument->excludedFromForwardCalc)
            {
                auto pInstrument = pExpiry_->pFutureInstrument;
                if (auto pMarketData = pExpiry_->pFutureInstrument->pMarketData; pMarketData)
                {
                    auto timeToMaturity = static_cast<double>(pExpiry_->daysToExpiry) / 365;
                    for (auto const& entry : pMarketData->asks)
                    {
                        if (entry->volume != 0)
                        {
                            auto position = pInstrument->totalClosableLongPosition - pInstrument->totalClosableShortPosition;
                            if (pExpiry_->futureHedgeMaxPosition > 0 && abs(position) < pExpiry_->futureHedgeMaxPosition)
                            {
                                auto& priceVolume = askPriceBook.emplace_back();
                                priceVolume.volume = entry->volume * pInstrument->instrumentMultiplier;

                                PriceType intercept = round2Tick(
                                        max(pExpiry_->futureHedgeMargin * pExpiry_->futureHedgeIntercept * timeToMaturity / pInstrument->instrumentMultiplier, pExpiry_->futureHedgeMinIntercept),
                                        pInstrument->minimumTick, RoundPolicy::RoundUp
                                        );

                                PriceType slope = round2Tick(
                                        pExpiry_->futureHedgeMargin * pExpiry_->futureHedgeSlope * abs(position) / 100 * timeToMaturity / pInstrument->instrumentMultiplier,
                                        pInstrument->minimumTick
                                        );
                                if (position >= 0)
                                {
                                    priceVolume.price = entry->price + intercept + slope;
                                }
                                else if (position < 0)
                                {
                                    priceVolume.price = entry->price + intercept - slope;
                                }
                                LOG4CPLUS_INFO(expiryLogger, "Id=" << pInstrument->instrumentId << "|"
                                        "AskPrice=" << entry->price << "|"
                                        "PriceAdjusted=" << priceVolume.price << "|"
                                        "Volume=" << priceVolume.volume << "|"
                                        "Position=" << position << "|"
                                        "T=" << timeToMaturity << "|"
                                        "Intercept=" << intercept << "|"
                                        "Slope=" << slope);
                            }
                            else if(pExpiry_->futureHedgeMaxPosition == 0) // 商品逻辑新增
                            {
                                auto& priceVolume = askPriceBook.emplace_back();
                                priceVolume.volume = entry->volume * pInstrument->instrumentMultiplier;
                                priceVolume.price = entry->price;
                            }
                            else
                            {
                                LOG4CPLUS_INFO(expiryLogger, pInstrument->instrumentId <<" hedge position [" << position << "] reach limit [" << pExpiry_->futureHedgeMaxPosition << "]");
                            }
                        }
                    }
                    for (auto const& entry : pMarketData->bids)
                    {
                        if (entry->volume != 0)
                        {
                            auto position = pInstrument->totalClosableLongPosition - pInstrument->totalClosableShortPosition;
                            if (pExpiry_->futureHedgeMaxPosition > 0 && abs(position) < pExpiry_->futureHedgeMaxPosition)
                            {
                                auto& priceVolume = bidPriceBook.emplace_back();
                                priceVolume.volume = entry->volume * pInstrument->instrumentMultiplier;

                                PriceType intercept = round2Tick(
                                        max(pExpiry_->futureHedgeMargin * pExpiry_->futureHedgeIntercept * timeToMaturity / pInstrument->instrumentMultiplier, pExpiry_->futureHedgeMinIntercept),
                                        pInstrument->minimumTick, RoundPolicy::RoundUp
                                        );

                                PriceType slope = round2Tick(
                                        pExpiry_->futureHedgeMargin * pExpiry_->futureHedgeSlope * abs(position) / 100 * timeToMaturity / pInstrument->instrumentMultiplier,
                                        pInstrument->minimumTick
                                        );
                                if (position <= 0)
                                {
                                    priceVolume.price = entry->price - intercept - slope;
                                }
                                else if (position > 0)
                                {
                                    priceVolume.price = entry->price - intercept + slope;
                                }
                                LOG4CPLUS_INFO(expiryLogger, "Id=" << pInstrument->instrumentId << "|"
                                        "BidPrice=" << entry->price << "|"
                                        "PriceAdjusted=" << priceVolume.price << "|"
                                        "Volume=" << priceVolume.volume << "|"
                                        "Position=" << position << "|"
                                        "T=" << timeToMaturity << "|"
                                        "Intercept=" << intercept << "|"
                                        "Slope=" << slope);
                            }
                            // todo 暂时不动
                            else if(pExpiry_->futureHedgeMaxPosition == 0) // 商品逻辑新增 todo
                            {
                                auto& priceVolume = bidPriceBook.emplace_back();
                                priceVolume.volume = entry->volume * pInstrument->instrumentMultiplier;
                                priceVolume.price = entry->price;
                            }
                            else
                            {
                                LOG4CPLUS_INFO(expiryLogger, pInstrument->instrumentId <<" hedge position [" << position << "] reach limit [" << pExpiry_->futureHedgeMaxPosition << "]");
                            }
                        }
                    }
                }
            }
            break;
    }

    sort(bidPriceBook.begin(), bidPriceBook.end(), [](PriceVolume left, PriceVolume right){return left.price > right.price;});

    sort(askPriceBook.begin(), askPriceBook.end(), [](PriceVolume left, PriceVolume right){return left.price < right.price;});

    if (!bidPriceBook.empty())
    {
        auto it = bidPriceBook.begin();
        LOG4CPLUS_INFO(expiryLogger, "BestBid=" << it->price << "|BestBidVolume=" << it->volume);
    }

    if (!askPriceBook.empty())
    {
        auto it = askPriceBook.begin();
        LOG4CPLUS_INFO(expiryLogger, "BestAsk=" << it->price << "|BestAskVolume=" << it->volume);
    }

    int bidLevel = 0;
    for (auto const& entry : bidPriceBook)
    {
        if (bidLevel++ >= 5) break;
        LOG4CPLUS_INFO(expiryLogger, "PriceBook[BidPrice=" << entry.price << "|Volume=" << entry.volume << "]");
    }
    int askLevel = 0;
    for (auto const& entry : askPriceBook)
    {
        if (askLevel++ >= 5) break;
        LOG4CPLUS_INFO(expiryLogger, "PriceBook[AskPrice=" << entry.price << "|Volume=" << entry.volume << "]");
    }

    auto bidVolumeThreshold = pExpiry_->forwardVolumeThreshold;
    for (auto& entry : bidPriceBook)
    {
        if (bidVolumeThreshold <= 0)
        {
            break;
        }
        auto volume = min(entry.volume, bidVolumeThreshold);
        entry.volume -= volume;
        bidVolumeThreshold -= volume;
    }

    bidPriceBook.erase(remove_if(bidPriceBook.begin(), bidPriceBook.end(), [](PriceVolume entry){return entry.volume == 0;}),
            bidPriceBook.end());
    auto askVolumeThreshold = pExpiry_->forwardVolumeThreshold;
    for (auto& entry : askPriceBook)
    {
        if (askVolumeThreshold <= 0)
        {
            break;
        }
        auto volume = min(entry.volume, askVolumeThreshold);
        entry.volume -= volume;
        askVolumeThreshold -= volume;
    }
    askPriceBook.erase(remove_if(askPriceBook.begin(), askPriceBook.end(), [](PriceVolume entry){return entry.volume == 0;}),
            askPriceBook.end());
    bidLevel = 0;

    for (auto const& entry : bidPriceBook)
    {
        if (bidLevel++ >= 5) break;
        LOG4CPLUS_INFO(expiryLogger, "TrimedPriceBook[BidPrice=" << entry.price << "|Volume=" << entry.volume << "]");
    }
    askLevel = 0;
    for (auto const& entry : askPriceBook)
    {
        if (askLevel++ >= 5) break;
        LOG4CPLUS_INFO(expiryLogger, "TrimedPriceBook[AskPrice=" << entry.price << "|Volume=" << entry.volume << "]");
    }

    PriceType auctionPrice = NAN;
    if (isfinite(pExpiry_->theoreticalPrice))
    {
        auctionPrice = pExpiry_->theoreticalPrice;
    }
    else
    {
        auctionPrice = pExpiry_->optionForward;
    }
    PriceType bestBid = -INFINITY;
    PriceType bestAsk = INFINITY;
    if (!bidPriceBook.empty())
    {
        bestBid = bidPriceBook.begin()->price;
    }
    if (!askPriceBook.empty())
    {
        bestAsk = askPriceBook.begin()->price;
    }

    // 基准价格
    auto validBaseSpread = pExpiry_->validBaseSpreadRatio * auctionPrice;
    if (bestAsk - bestBid > validBaseSpread)
    {
        if (!isfinite(auctionPrice))
        {
            pExpiry_->optionForward = NAN;
        }
        else if (auctionPrice < bestBid + validBaseSpread * 0.25)
        {
            pExpiry_->optionForward = bestBid + validBaseSpread * 0.25;
            calculateBaseOffset(pExpiry_);
        }
        else if (auctionPrice > bestAsk - validBaseSpread * 0.25)
        {
            pExpiry_->optionForward = bestAsk - validBaseSpread * 0.25;
            calculateBaseOffset(pExpiry_);
        }
        else
        {
            pExpiry_->optionForward = auctionPrice;
        }
        LOG4CPLUS_INFO(expiryLogger, "WideOrderBook. OptionForward=" << pExpiry_->optionForward);
    }
    else 
    {
        VolumeType maxMatchingVolume = 0;
        if (bestBid < bestAsk)
        {
            pExpiry_->optionForward  = (bestBid + bestAsk) / 2;
        }
        else
        {
            map<PriceType, pair<VolumeType, VolumeType>> matchingMap;
            for (auto const& entry : bidPriceBook)
            {
                auto it = matchingMap.find(entry.price);
                if (it == matchingMap.end())
                {
                    matchingMap[entry.price] = make_pair(entry.volume, 0);
                }
                else
                {
                    it->second.first += entry.volume;
                }
                
            }

            for (auto const& entry : askPriceBook)
            {
                auto it = matchingMap.find(entry.price);
                if (it == matchingMap.end())
                {
                    matchingMap[entry.price] = make_pair(0, entry.volume);
                }
                else
                {
                    it->second.second += entry.volume;
                }
            }
            VolumeType bidAccum = 0;
            for (auto it = matchingMap.rbegin(); it != matchingMap.rend(); ++it)
            {
                bidAccum += it->second.first;
                it->second.first = bidAccum;
            }
            VolumeType askAccum = 0;
            for (auto it = matchingMap.begin(); it != matchingMap.end(); ++it)
            {
                askAccum += it->second.second;
                it->second.second = askAccum;
            }
            PriceType matchingPrice = 0;
            PriceType minDistFromPrev = numeric_limits<PriceType>::max();
            for (auto [price, volumePair] : matchingMap)
            {
                LOG4CPLUS_DEBUG(expiryLogger, "Price=" << price << ", bidVolume=" << volumePair.first << ", askVolume=" << volumePair.second);
                VolumeType matchingVolume = min(volumePair.first, volumePair.second);
                if (matchingVolume > maxMatchingVolume)
                {
                    minDistFromPrev = numeric_limits<PriceType>::max();
                    matchingPrice = price;
                    maxMatchingVolume = matchingVolume;
                }
                else if (matchingVolume == maxMatchingVolume)
                {
                    PriceType distFromPrev = abs(price - auctionPrice);
                    if (distFromPrev < minDistFromPrev)
                    {
                        minDistFromPrev = distFromPrev;
                        matchingPrice = price;
                        maxMatchingVolume = matchingVolume;
                    }
                }
            }
            pExpiry_->optionForward  = matchingPrice;
        }
        calculateBaseOffset(pExpiry_);
        LOG4CPLUS_INFO(expiryLogger, "OptionForward=" << pExpiry_->optionForward);
    }
    // 新增
    pExpiry_->theoreticalPrice += pExpiry_->baseAdjustment;
    // 新增 end
}

// follow 曲线逻辑
void VolatilityService::CurveFollow(std::shared_ptr<VolatilityCurveBase> curve_)
{
    if (curve_->_pExpiry == nullptr) return;
    log4cplus::Logger expiryLogger = getLogger(curve_->_pExpiry);
    if (curve_->_curveTypeId == CURVE_TYPE_SVI)
    {
        std::shared_ptr<SviCurve> svi_curve = std::dynamic_pointer_cast<SviCurve>(curve_);
        if (svi_curve && !svi_curve->_shouldAutoFitCurve && svi_curve->getIsAutoFollow())
        {
            if (_curves.find(svi_curve->getFollowedCurveName()) != _curves.end()) {
                std::shared_ptr<VolatilityCurveBase> followed_curve = _curves[svi_curve->getFollowedCurveName()];
                if (followed_curve && followed_curve->_curveTypeId == CURVE_TYPE_SVI)
                {
                    std::shared_ptr<SviCurve> followed_svi_curve = std::dynamic_pointer_cast<SviCurve>(followed_curve);
                    if (svi_curve->getFollowedATMVol() == UNINITIALIZED_DOUBLE)
                    {
                        svi_curve->setFollowedATMVol(followed_svi_curve->getATMVol());
                    }
                    else
                    {
                        double cur_follow_vol = svi_curve->getFollowedATMVol();
                        double new_follow_vol = followed_svi_curve->getATMVol();
                        double rate = svi_curve->getFollowRate();
                        double eqsilon = svi_curve->getVolChgEqsilon();

                        double cur_vol = svi_curve->getATMVol();

                        if (doubleDiffCheck(cur_follow_vol, new_follow_vol, eqsilon)) {
                            double follow_chg = (new_follow_vol - cur_follow_vol) * rate;
                            double new_vol = cur_vol + follow_chg;
                            
                            svi_curve->setATMVol(new_vol);
                            svi_curve->setFollowedATMVol(new_follow_vol);

                            publish(*svi_curve);

                            DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve_->toDatabaseCurve());

                            LOG4CPLUS_INFO(expiryLogger, "New ATM Vol:" << new_vol << " name:" << svi_curve->getName());
                        }
                    }
                }
                else {
                    LOG4CPLUS_ERROR(expiryLogger, "被跟随的曲线类型错误！");
                }
            }
            else {
                LOG4CPLUS_ERROR(expiryLogger, "找不到被跟随的曲线！Followed Name:" << svi_curve->getFollowedCurveName() << " " << svi_curve->getName());
            }
        }
    }
    else if (curve_->_curveTypeId == CURVE_TYPE_RESTRAINED_MARKET_IMPLIED)
    {
        std::shared_ptr<RestrainedMarketImpliedCurve> wing_curve = std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(curve_);
        if (wing_curve && !wing_curve->_shouldAutoFitCurve && wing_curve->getIsAutoFollow())
        {
            if (_curves.find(wing_curve->getFollowedCurveName()) != _curves.end()) {
                std::shared_ptr<VolatilityCurveBase> followed_curve = _curves[wing_curve->getFollowedCurveName()];
                if (followed_curve && followed_curve->_curveTypeId == CURVE_TYPE_RESTRAINED_MARKET_IMPLIED)
                {
                    std::shared_ptr<RestrainedMarketImpliedCurve> followed_wing_curve = std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(followed_curve);
                    if (wing_curve->getFollowedVc() == UNINITIALIZED_DOUBLE) {
                        wing_curve->setFollowedVc(followed_wing_curve->getVc());
                    }
                    else {
                        if (followed_wing_curve->getVc() != wing_curve->getFollowedVc()) {
                            double new_vc = wing_curve->getVc() + (followed_wing_curve->getVc() - wing_curve->getFollowedVc())\
                                * wing_curve->getFollowRate();
                            wing_curve->setVc(new_vc);
                            wing_curve->setFollowedVc(followed_wing_curve->getVc());
                            publish(*wing_curve);
                            DatabaseManager::getInstance().syncUpdateVolatilityCurve(curve_->toDatabaseCurve());
                            LOG4CPLUS_ERROR(expiryLogger, "New VC:" << new_vc << " name:" << wing_curve->getName());
                        }
                    }
                }
                else {
                    LOG4CPLUS_ERROR(expiryLogger, "被跟随的曲线类型错误！");
                }
            }
            else {
                LOG4CPLUS_ERROR(expiryLogger, "找不到被跟随的曲线！Followed Name:" << wing_curve->getFollowedCurveName() << " " << wing_curve->getName());
            }
        }
    }
}
// svi follow 曲线逻辑 end

void VolatilityService::calculateBaseOffset(Expiry* pExpiry_)
{
    switch(pExpiry_->tradingStatus)
    {
        case InstrumentTradingStatus::Auction:
        case InstrumentTradingStatus::PreStart:
        case InstrumentTradingStatus::MidBreak:
        case InstrumentTradingStatus::Close:
            break;
        default:
            log4cplus::Logger expiryLogger = getLogger(pExpiry_);
            if (pExpiry_->pBaseInstrument &&
                pExpiry_->pBaseInstrument->pBaseInfo &&
                pExpiry_->pBaseInstrument->pMarketData &&
                !isnan(pExpiry_->optionForward)) 
            {
                auto dynamicBasePrice = pExpiry_->pBaseInstrument->pBaseInfo->dynamicBasePrice / pExpiry_->baseInstrumentMultiplier;

                if (pExpiry_->baseInstrumentMultiplier == 0) dynamicBasePrice = NAN;

                PriceType baseOffset = pExpiry_->optionForward - dynamicBasePrice;
                double alpha = 2. / (1 + pExpiry_->baseOffsetCycle);
                if (isfinite(baseOffset))
                {
                    if (isfinite(pExpiry_->baseOffset))
                    {
                        pExpiry_->baseOffset = baseOffset * alpha + pExpiry_->baseOffset * (1 - alpha);
                    }
                    else
                    {
                        pExpiry_->baseOffset = baseOffset;
                    }
                }
                LOG4CPLUS_INFO(expiryLogger, "EMA baseOffset=" << pExpiry_->baseOffset << "|baseOffset=" << baseOffset);
            }
            break;
    }
}

log4cplus::Logger VolatilityService::getLogger(Expiry* pExpiry_)
{
    if (pExpiry_ == nullptr) return _logger_all;
    std::string name = pExpiry_->originBaseFutureInstrumentId;
    if (name.empty())
    {
        return _logger_all;
    }
    else
    {
        return _loggerMap[name];
    }
}

log4cplus::Logger VolatilityService::getLogger(std::string& name)
{
    if (name.empty())
    {
        return _logger_all;
    }
    else
    {
        return _loggerMap[name];
    }
}

void VolatilityService::updateTheoreticalPrice(Expiry* pExpiry_)
{
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);
    if (pExpiry_->pCurve)
    {
        for (auto it = pExpiry_->instrumentPairByStrike.begin(); it != pExpiry_->instrumentPairByStrike.end(); ++it)
        {
            auto strike = it->first;
            double volatility = 0.;

            volatility = pExpiry_->pCurve->getFitValue(strike);

            auto speed = OptionPricingUtility::getSpeed(pExpiry_->theoreticalPrice, it->first, pExpiry_->interestRate, pExpiry_->timeToExpiry, volatility, pExpiry_->optionPricingModel);
            auto [pCall, pPut] = it->second;
            if (pCall)
            {
                pCall->delta = OptionPricingUtility::getDelta(*pCall);

                pCall->gamma = OptionPricingUtility::getGamma(*pCall);
                pCall->skewCashGamma =  pCall->gamma * 100;

                pCall->vega = OptionPricingUtility::getVega(*pCall);
                pCall->theta = OptionPricingUtility::getTheta(*pCall);

                pCall->vanna = OptionPricingUtility::getVanna(*pCall);
                pCall->vomma = OptionPricingUtility::getVomma(*pCall);
                pCall->charm = OptionPricingUtility::getCharm(*pCall);
                pCall->veta = OptionPricingUtility::getVeta(*pCall);
                pCall->rho = OptionPricingUtility::getRho(*pCall);
                pCall->color = OptionPricingUtility::getColor(*pCall);

                pCall->shadowDelta = OptionPricingUtility::getShadowDeltaWithCurveTranslation(*pCall);
                pCall->theoreticalPrice = OptionPricingUtility::getTheoreticalPrice(*pCall);

                pCall->speed = speed;
                pCall->atmVolSensi = pExpiry_->pCurve->getAtmVolSensi(strike);
                pCall->skewVolSensi = pExpiry_->pCurve->getSkewVolSensi(strike);
                pCall->convexVolSensi = pExpiry_->pCurve->getConvexVolSensi(strike);
                pCall->pslopeVolSensi = pExpiry_->pCurve->getPslopeVolSensi(strike);
                pCall->cslopeVolSensi = pExpiry_->pCurve->getCslopeVolSensi(strike);
            }
            if (pPut)
            {
                pPut->delta = OptionPricingUtility::getDelta(*pPut);
                pPut->gamma = OptionPricingUtility::getGamma(*pPut);
                pPut->skewCashGamma =  pPut->gamma * 100;

                pPut->vega = OptionPricingUtility::getVega(*pPut);
                pPut->theta = OptionPricingUtility::getTheta(*pPut);

                pPut->vanna = OptionPricingUtility::getVanna(*pPut);
                pPut->vomma = OptionPricingUtility::getVomma(*pPut);
                pPut->charm = OptionPricingUtility::getCharm(*pPut);
                pPut->veta = OptionPricingUtility::getVeta(*pPut);
                pPut->rho = OptionPricingUtility::getRho(*pPut);
                pPut->color = OptionPricingUtility::getColor(*pPut);

                pPut->shadowDelta = OptionPricingUtility::getShadowDeltaWithCurveTranslation(*pPut);
                pPut->theoreticalPrice = OptionPricingUtility::getTheoreticalPrice(*pPut);
                pPut->speed = speed;
                pPut->atmVolSensi = pExpiry_->pCurve->getAtmVolSensi(strike);
                pPut->skewVolSensi = pExpiry_->pCurve->getSkewVolSensi(strike);
                pPut->convexVolSensi = pExpiry_->pCurve->getConvexVolSensi(strike);
                pPut->pslopeVolSensi = pExpiry_->pCurve->getPslopeVolSensi(strike);
                pPut->cslopeVolSensi = pExpiry_->pCurve->getCslopeVolSensi(strike);
            }
        }
    }
    if (auto pFuture = pExpiry_->pFutureInstrument; pFuture)
    {
        pFuture->delta = 1;
        pFuture->gamma = 0;
        pFuture->vega = 0;
        pFuture->theta = 0;
        pFuture->shadowDelta = 1;
        pFuture->theoreticalVolatility = 0;
        pFuture->theoreticalPrice = pExpiry_->theoreticalPrice;
        pFuture->atmVolSensi = 0;
        pFuture->skewVolSensi = 0;
        pFuture->convexVolSensi = 0;
        pFuture->pslopeVolSensi = 0;
        pFuture->cslopeVolSensi = 0;
    }
}
void VolatilityService::updateRisk(Expiry* pExpiry_)
{
    if (!pExpiry_) return;
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);
    pExpiry_->cashDelta = 0;
    pExpiry_->atmSensi = 0;
    pExpiry_->skewSensi = 0;
    pExpiry_->convexSensi = 0;
    pExpiry_->pslopeSensi = 0;
    pExpiry_->cslopeSensi = 0;
    PriceType baseprice = pExpiry_->theoreticalPrice;
    for (auto it = pExpiry_->instrumentPairByStrike.begin(); it != pExpiry_->instrumentPairByStrike.end(); ++it)
    {
        auto& callPutPair = it->second;
        auto pCall = callPutPair.pCall;
        auto pPut = callPutPair.pPut;
        if (pCall)
        {
            // todo 这个地方直接使用1,有问题
            auto position = pCall->portfolioPosition[1];
            auto cashDelta = pCall->shadowDelta * baseprice * pCall->instrumentMultiplier * position;
            
            auto atmSensi = pCall->atmVolSensi * pCall->vega * pCall->instrumentMultiplier * position;
            auto skewSensi = pCall->skewVolSensi * pCall->vega * pCall->instrumentMultiplier * position;
            auto convexSensi = pCall->convexVolSensi * pCall->vega * pCall->instrumentMultiplier * position;
            auto pslopeSensi = pCall->pslopeVolSensi * pCall->vega * pCall->instrumentMultiplier * position;
            auto cslopeSensi = pCall->cslopeVolSensi * pCall->vega * pCall->instrumentMultiplier * position;
            pExpiry_->cashDelta += cashDelta;
            pExpiry_->atmSensi += atmSensi;
            pExpiry_->skewSensi += skewSensi;
            pExpiry_->convexSensi += convexSensi;
            pExpiry_->pslopeSensi += pslopeSensi;
            pExpiry_->cslopeSensi += cslopeSensi;

            int faderBaseVolume = pCall->faderBaseVolume;
            if (faderBaseVolume != 0)
            {
                double multiplier = pCall->netVolumeTraded / (double)faderBaseVolume;
                double positionFader = -pCall->minimumTick * multiplier;
                pCall->bidFader = positionFader;
                pCall->askFader = positionFader;
            }
        }
        if (pPut)
        {
            // todo 不合适 // todo 这个地方直接使用1,有问题
            auto position = pPut->portfolioPosition[1];
            auto cashDelta = pPut->shadowDelta * baseprice * pPut->instrumentMultiplier * position;
            auto atmSensi = pPut->atmVolSensi * pPut->vega * pPut->instrumentMultiplier * position;
            auto skewSensi = pPut->skewVolSensi * pPut->vega * pPut->instrumentMultiplier * position;
            auto convexSensi = pPut->convexVolSensi * pPut->vega * pPut->instrumentMultiplier * position;
            auto pslopeSensi = pPut->pslopeVolSensi * pPut->vega * pPut->instrumentMultiplier * position;
            auto cslopeSensi = pPut->cslopeVolSensi * pPut->vega * pPut->instrumentMultiplier * position;
            pExpiry_->cashDelta += cashDelta;
            pExpiry_->atmSensi += atmSensi;
            pExpiry_->skewSensi += skewSensi;
            pExpiry_->convexSensi += convexSensi;
            pExpiry_->pslopeSensi += pslopeSensi;
            pExpiry_->cslopeSensi += cslopeSensi;

            int faderBaseVolume = pPut->faderBaseVolume;
            if (faderBaseVolume != 0)
            {
                double multiplier = pPut->netVolumeTraded / (double)faderBaseVolume;
                double positionFader = -pPut->minimumTick * multiplier;
                pPut->bidFader = positionFader;
                pPut->askFader = positionFader;
            }
        }
    }
    if (pExpiry_->pFutureInstrument)
    {
        // todo 这个地方直接使用1,有问题
        auto position = pExpiry_->pFutureInstrument->portfolioPosition[1];
        auto cashDelta = baseprice * pExpiry_->pFutureInstrument->instrumentMultiplier * position;
        pExpiry_->cashDelta += cashDelta;
    }
    pExpiry_->cashDelta -= pExpiry_->targetDelta;
    pExpiry_->atmSensi -= pExpiry_->targetAtmSensi;
    pExpiry_->skewSensi -= pExpiry_->targetSkewSensi;
    pExpiry_->convexSensi -= pExpiry_->targetConvexSensi;
    pExpiry_->pslopeSensi -= pExpiry_->targetPslopeSensi;
    pExpiry_->cslopeSensi -= pExpiry_->targetCslopeSensi;
    LOG4CPLUS_INFO(expiryLogger, "cashDelta=" << pExpiry_->cashDelta << "|atmSensi=" << pExpiry_->atmSensi << "|skewSensi=" << pExpiry_->skewSensi << "|convexSensi=" << pExpiry_->convexSensi << "|pslopeSensi=" << pExpiry_->pslopeSensi << "|cslopeSensi=" << pExpiry_->cslopeSensi);

    if (pExpiry_->pBaseInstrument && pExpiry_->pBaseInstrument->pBaseInfo)
    {
        pExpiry_->pBaseInstrument->pBaseInfo->cashDelta += pExpiry_->cashDelta;
    }
}

void VolatilityService::suggestQuotePrice(Expiry* pExpiry_)
{
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);
    PriceType basePenalty = 0;
    PriceType rawBasePenalty = -pExpiry_->cashDelta / pExpiry_->maxBasePenaltyRisk * pExpiry_->maxBasePenalty;
    if (pExpiry_->maxBasePenaltyRisk == 0) rawBasePenalty = NAN;

    if (rawBasePenalty > pExpiry_->maxBasePenalty)
    {
        basePenalty = pExpiry_->maxBasePenalty;
        pExpiry_->baseSpreadBid = pExpiry_->baseSpread;
        pExpiry_->baseSpreadAsk = rawBasePenalty - pExpiry_->maxBasePenalty + pExpiry_->baseSpread;
    }
    else if (rawBasePenalty < -pExpiry_->maxBasePenalty)
    {
        basePenalty = -pExpiry_->maxBasePenalty;
        pExpiry_->baseSpreadBid = -rawBasePenalty - pExpiry_->maxBasePenalty + pExpiry_->baseSpread;
        pExpiry_->baseSpreadAsk = pExpiry_->baseSpread;
    }
    else
    {
        basePenalty = rawBasePenalty;
        pExpiry_->baseSpreadBid = pExpiry_->baseSpread;
        pExpiry_->baseSpreadAsk = pExpiry_->baseSpread;
    }
    LOG4CPLUS_INFO(expiryLogger, "basePenalty=" << basePenalty << ", baseSpreadBid=" << pExpiry_->baseSpreadBid << ", baseSpreadAsk=" << pExpiry_->baseSpreadAsk);
    //pExpiry_->basePenalty = basePenalty;
    double atmPenalty = 0;
    
    double rawAtmPenalty = -pExpiry_->atmSensi / pExpiry_->maxAtmPenaltyRisk * pExpiry_->maxAtmPenalty;
    if (pExpiry_->maxAtmPenaltyRisk == 0) rawAtmPenalty = NAN;
    if (rawAtmPenalty > pExpiry_->maxAtmPenalty)
    {
        atmPenalty = pExpiry_->maxAtmPenalty;
        pExpiry_->atmVolSpreadBid = pExpiry_->atmSpread;
        pExpiry_->atmVolSpreadAsk = rawAtmPenalty - pExpiry_->maxAtmPenalty + pExpiry_->atmSpread;
    }
    else if (rawAtmPenalty < -pExpiry_->maxAtmPenalty)
    {
        atmPenalty = -pExpiry_->maxAtmPenalty;
        pExpiry_->atmVolSpreadBid = -rawAtmPenalty - pExpiry_->maxAtmPenalty + pExpiry_->atmSpread;
        pExpiry_->atmVolSpreadAsk = pExpiry_->atmSpread;
    }
    else
    {
        atmPenalty = rawAtmPenalty;
        pExpiry_->atmVolSpreadBid = pExpiry_->atmSpread;
        pExpiry_->atmVolSpreadAsk = pExpiry_->atmSpread;
    }
    LOG4CPLUS_INFO(expiryLogger, "atmPenalty=" << atmPenalty << ", atmVolSpreadBid=" << pExpiry_->atmVolSpreadBid << ", atmVolSpreadAsk=" << pExpiry_->atmVolSpreadAsk);
    double skewPenalty = max<double>(min<double>(-pExpiry_->skewSensi / pExpiry_->maxSkewPenaltyRisk, 1), -1) * pExpiry_->maxSkewPenalty;
    double convexPenalty = max<double>(min<double>(-pExpiry_->convexSensi / pExpiry_->maxConvexPenaltyRisk, 1), -1) * pExpiry_->maxConvexPenalty;
    double pslopePenalty = max<double>(min<double>(-pExpiry_->pslopeSensi / pExpiry_->maxSlopePenaltyRisk, 1), -1) * pExpiry_->maxSlopePenalty;
    double cslopePenalty = max<double>(min<double>(-pExpiry_->cslopeSensi / pExpiry_->maxSlopePenaltyRisk, 1), -1) * pExpiry_->maxSlopePenalty;

    if (pExpiry_->maxSkewPenaltyRisk == 0) skewPenalty = NAN;
    if (pExpiry_->maxConvexPenaltyRisk == 0) convexPenalty = NAN;
    if (pExpiry_->maxSlopePenaltyRisk == 0)
    {
        pslopePenalty = NAN;
        cslopePenalty = NAN;
    }

    LOG4CPLUS_INFO(expiryLogger, "skewPenalty=" << skewPenalty << "|convexPenalty=" << convexPenalty << "|pslopePenalty=" << pslopePenalty << "|cslopePenalty=" << cslopePenalty);

    auto r = pExpiry_->interestRate;
    
    double basePenaltyAll = 0;
    if (pExpiry_->pBaseInstrument && pExpiry_->pBaseInstrument->pBaseInfo)
    {
        auto pBaseInfo = pExpiry_->pBaseInstrument->pBaseInfo;

        basePenaltyAll = -max<double>(min<double>(pBaseInfo->cashDelta / pBaseInfo->maxBasePenaltyRisk, 1), -1) * pBaseInfo->maxBasePenalty;

        LOG4CPLUS_INFO(expiryLogger, "cashDeltaAll=" << pBaseInfo->cashDelta << "|basePenaltyAll=" << basePenaltyAll);
    }
    pExpiry_->basePenalty = basePenalty + basePenaltyAll;
    auto S = pExpiry_->theoreticalPrice  + pExpiry_->basePenalty;

    LOG4CPLUS_INFO(expiryLogger, "Product=" << pExpiry_->productId << "|Expiry=" << pExpiry_->expDate << "|SuggestedMid=" << S << "|PrevSuggestedMid=" << pExpiry_->suggestedMidPrice);
    pExpiry_->suggestedMidPrice = S;

    if (pExpiry_->pFutureInstrument) pExpiry_->pFutureInstrument->suggestedMidPrice = S;
    if (pExpiry_->pCurve)
    {
        if (auto pSvi = dynamic_pointer_cast<SviCurve>(pExpiry_->pCurve); pSvi)
        {
            pSvi->setAtmPenalty(atmPenalty);
            pSvi->setSkewPenalty(skewPenalty);
            pSvi->setConvexPenalty(convexPenalty);
            pSvi->setPslopePenalty(pslopePenalty);
            pSvi->setCslopePenalty(cslopePenalty);
            for (auto [strike, callPutPair] : pExpiry_->instrumentPairByStrike)
            {
                auto pCall = callPutPair.pCall;
                auto pPut = callPutPair.pPut;
                double volatility = NAN;

                volatility = pSvi->getFitValueWithPenalty(strike);
                if (!isfinite(volatility))
                {
                    volatility = pSvi->getFitValue(strike);
                }

                double highOrderVolSpread = NAN;
                if (pCall)
                {
                    highOrderVolSpread = abs(pExpiry_->skewSpread * pCall->skewVolSensi) 
                        + abs(pExpiry_->convexSpread * pCall->convexVolSensi)
                        + abs(pExpiry_->slopeSpread * pCall->pslopeVolSensi)
                        + abs(pExpiry_->slopeSpread * pCall->cslopeVolSensi);

                    LOG4CPLUS_INFO(expiryLogger, "highOrderVolSpread=" << highOrderVolSpread
                        << ",skewVolSensi=" << pCall->skewVolSensi
                        << ",convexVolSensi=" << pCall->convexVolSensi
                        << ",pslopeVolSensi=" << pCall->pslopeVolSensi
                        << ",cslopeVolSensi=" << pCall->cslopeVolSensi
                            );
                }

                auto volSpreadBid = pExpiry_->atmVolSpreadBid + highOrderVolSpread;
                auto volSpreadAsk = pExpiry_->atmVolSpreadAsk + highOrderVolSpread;
                if (pExpiry_->volPanicFlag)
                {
                    if (pExpiry_->volPanicMultiplier > 1.0)
                    {
                        volSpreadBid *= pExpiry_->volPanicMultiplier;
                        volSpreadAsk *= pExpiry_->volPanicMultiplier;
                    }
                }
                if (pCall)
                {
                    pCall->quoteVolatility = volatility;
                    pCall->suggestedMidPrice = OptionPricingUtility::getTheoreticalPrice(CALL, S, strike, r, pExpiry_->timeToExpiry, volatility, pExpiry_->optionPricingModel) + (pCall->bidFader + pCall->askFader) / 2;

                    // 中间价大于0
                    pCall->suggestedMidPrice = max<PriceType>(pCall->suggestedMidPrice, 0);

                    LOG4CPLUS_INFO(expiryLogger, 
                    "Id=" << pCall->instrumentId
                    << "|volatility=" << volatility
                    << "|suggested=" << pCall->suggestedMidPrice
                    << "|theovolatility=" << pCall->theoreticalVolatility
                    );
                    auto delta = abs(pCall->delta);
                    auto vega = pCall->vega * 100;

                    pCall->minBidSpread = max<PriceType>(delta * (pExpiry_->baseSpreadBid + abs(pCall->baseBidSpread[0]))
                            
                            + vega * (volSpreadBid + abs(pCall->volatilityBidSpread[0]))
                            
                            - (pCall->bidOffset) + pExpiry_->spread, 0);

                    pCall->minAskSpread = max<PriceType>(delta * (pExpiry_->baseSpreadAsk + abs(pCall->baseAskSpread[0]))
                            
                            + vega * (volSpreadAsk + abs(pCall->volatilityAskSpread[0]))
                            
                            + (pCall->askOffset) + pExpiry_->spread, 0);

                    LOG4CPLUS_INFO(expiryLogger,
                    "minBidSpread=" << pCall->minBidSpread
                    << ",delta=" << delta
                    << ",delta spread=" << pExpiry_->baseSpreadBid + abs(pCall->baseBidSpread[0])
                    << ",vega=" << vega
                    << ",vega spread=" << volSpreadBid + abs(pCall->volatilityBidSpread[0])
                    << ",other spread=" << -(pCall->bidOffset) + pExpiry_->spread
                    );

                    LOG4CPLUS_INFO(expiryLogger,
                    "minAskSpread=" << pCall->minAskSpread
                    << ",delta=" << delta
                    << ",delta spread=" << pExpiry_->baseSpreadAsk + abs(pCall->baseAskSpread[0])
                    << ",vega=" << vega
                    << ",vega spread=" << volSpreadAsk + abs(pCall->volatilityAskSpread[0])
                    << ",other spread=" << (pCall->askOffset) + pExpiry_->spread
                    );

                }
                if (pPut)
                {
                    pPut->quoteVolatility = volatility;
                    pPut->suggestedMidPrice = OptionPricingUtility::getTheoreticalPrice(PUT, S, strike, r, pExpiry_->timeToExpiry, volatility, pExpiry_->optionPricingModel) + (pPut->bidFader + pPut->askFader) / 2;

                    // 中间价大于0
                    pPut->suggestedMidPrice = max<PriceType>(pPut->suggestedMidPrice, 0);

                    LOG4CPLUS_INFO(expiryLogger,
                    "Id=" << pPut->instrumentId
                    << "|vol=" << volatility
                    << "|mid=" << pPut->suggestedMidPrice
                    << "|theoVol=" << pPut->theoreticalVolatility
                    );
                    auto delta = abs(pPut->delta);
                    auto vega = pPut->vega * 100;
                    pPut->minBidSpread = max<PriceType>(delta * (pExpiry_->baseSpreadAsk + abs(pPut->baseBidSpread[0]))

                            + vega * (volSpreadBid + abs(pPut->volatilityBidSpread[0]))
                    
                            - (pPut->bidOffset) + pExpiry_->spread, 0);

                    pPut->minAskSpread = max<PriceType>(delta * (pExpiry_->baseSpreadBid + abs(pPut->baseAskSpread[0]))
                    
                            + vega * (volSpreadAsk + abs(pPut->volatilityAskSpread[0]))
                    
                            + (pPut->askOffset) + pExpiry_->spread, 0);
                    
                    LOG4CPLUS_INFO(expiryLogger,
                    "minBidSpread=" << pPut->minBidSpread
                    << ",delta=" << delta
                    << ",delta spread=" << pExpiry_->baseSpreadAsk + abs(pPut->baseBidSpread[0])
                    << ",vega=" << vega
                    << ",vega spread=" << volSpreadBid + abs(pPut->volatilityBidSpread[0])
                    << ",other spread=" << -(pPut->bidOffset) + pExpiry_->spread
                    );

                    LOG4CPLUS_INFO(expiryLogger,
                    "minAskSpread=" << pPut->minAskSpread
                    << ",delta=" << delta
                    << ",delta spread=" << pExpiry_->baseSpreadBid + abs(pPut->baseAskSpread[0])
                    << ",vega=" << vega
                    << ",vega spread=" << volSpreadAsk + abs(pPut->volatilityAskSpread[0])
                    << ",other spread=" << (pPut->askOffset) + pExpiry_->spread
                    );
                }
            }
        }
    }
}

// 市场机会显示
void VolatilityService::marketOpportunityCal(Expiry* pExpiry_)
{
    if (pExpiry_ == nullptr) return;
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);
    for (auto it = pExpiry_->instrumentPairByStrike.begin(); it != pExpiry_->instrumentPairByStrike.end(); ++it)
    {
        auto& callPutPair = it->second;
        auto pCall = callPutPair.pCall;
        auto pPut = callPutPair.pPut;
        if (pCall && pCall->pMarketData && pCall->pLastMarketData)
        {
            pCall->volumeIncrement = pCall->pMarketData->tradedVolume - pCall->pLastMarketData->tradedVolume;
            if (pCall->volumeIncrement != 0)
            {
                auto lastMinusMid = pCall->pMarketData->lastPrice - pCall->suggestedMidPrice;

                if (lastMinusMid > 0)
                {
                    pCall->minSpread = max<PriceType>(pCall->minAskSpread, 0.5 * pCall->minimumTick);
                }
                else
                {
                    pCall->minSpread = max<PriceType>(pCall->minBidSpread, 0.5 * pCall->minimumTick);
                }
                
                pCall->creditMultiple = abs(lastMinusMid) / pCall->minSpread;
                pCall->pl = abs(lastMinusMid) * pCall->volumeIncrement * pCall->instrumentMultiplier;
            }
        }

        if (pPut && pPut->pMarketData && pPut->pLastMarketData)
        {
            pPut->volumeIncrement = pPut->pMarketData->tradedVolume - pPut->pLastMarketData->tradedVolume;
            if (pPut->volumeIncrement != 0)
            {
                auto lastMinusMid = pPut->pMarketData->lastPrice - pPut->suggestedMidPrice;

                if (lastMinusMid > 0)
                {
                    pPut->minSpread = max<PriceType>(pPut->minAskSpread, 0.5 * pPut->minimumTick);
                }
                else
                {
                    pPut->minSpread = max<PriceType>(pPut->minBidSpread, 0.5 * pPut->minimumTick);
                }
                
                pPut->creditMultiple = abs(lastMinusMid) / pPut->minSpread;
                pPut->pl = abs(lastMinusMid) * pPut->volumeIncrement * pPut->instrumentMultiplier;
            }
        }
    }
}
// 市场机会显示end

void VolatilityService::updateTheoreticalBase(Expiry* pExpiry_)
{
    log4cplus::Logger expiryLogger = getLogger(pExpiry_);
    if (pExpiry_->pBaseInstrument && pExpiry_->pBaseInstrument->pBaseInfo)
    {
        auto pBaseInfo = pExpiry_->pBaseInstrument->pBaseInfo;
        auto dynamicBasePrice = pBaseInfo->dynamicBasePrice / pExpiry_->baseInstrumentMultiplier;
        if (isfinite(dynamicBasePrice))
        {
            pExpiry_->theoreticalPrice = dynamicBasePrice + pExpiry_->baseOffset;
            LOG4CPLUS_INFO(expiryLogger, "TheoreicalBasePrice[" << pExpiry_->theoreticalPrice << "]=Base[" << dynamicBasePrice << "]+Offset[" << pExpiry_->baseOffset << "]");
        }
    }
}

//dev新的线程函数 但是需要从原有的线程函数中迁移部分功能过来
void VolatilityService::runOption()
{
    // 绑核功能先注释
    // if (VOL_SERVICE_CPU_AFFINITY_NUM > 0) cpupin(VOL_SERVICE_CPU_AFFINITY_NUM);

    _lastVolTimeFadeTime = steady_clock::now();

    while (_isThreadRunning)
    {
        try
        {
            onMessage();
            if (steady_clock::now() - _lastVolTimeFadeTime > 15 * 60s)
            {
                for (auto& p : _curves)
                {
                    auto pCurve = p.second;
                    if (pCurve)
                    {
                        pCurve->setTimeToExpiry();
                    }
                }
                _lastVolTimeFadeTime = steady_clock::now();
            }
            
            while(auto pNewExpiryMessage = _newExpiryMessageReader.read())
            {
                processMessage(pNewExpiryMessage);
            }

            while(auto pRemoveExpiryMessage = _removeExpiryMessageReader.read())
            {
                processMessage(pRemoveExpiryMessage);
            }

            while(auto pNewInstrumentMessage = _newInstrumentMessageReader.read())
            {
                processMessage(pNewInstrumentMessage);
            }

            while(auto pNewBaseInfoMessage = _newBaseInfoMessageReader.read())
            {
                processMessage(pNewBaseInfoMessage);
            }

            if (auto pNextMd = _marketDataReader.read())
            {
                processMessage(pNextMd);
            }
            if (_newFrameStart && steady_clock::now() - _lastMarketDataRecvTime > 20ms)
            {
                _newFrameStart = false;
                _refitNeeded = true;
            }
            if (_refitNeeded || steady_clock::now() - _lastCurveFitTime > 1s)
            {
                for (auto pBaseInfo : _pBaseInfo)
                {
                    pBaseInfo->cashDelta = 0;
                }
                for (Expiry* pExpiry : _pExpiries)
                {
                    if (!pExpiry->instrumentPairByStrike.empty())
                    {
                        if (auto pCall = pExpiry->instrumentPairByStrike.begin()->second.pCall; pCall)
                        {
                            pExpiry->tradingStatus = pCall->tradingStatus;
                        }
                    }

                    if (!pExpiry->deleted)
                    {
                        log4cplus::Logger expiryLogger = getLogger(pExpiry);

                        if (_refitNeeded || pExpiry->updated)
                        {
                            std::shared_ptr<VolatilityCurveBase> pCurve = pExpiry->pCurve;
                            try
                            {
                                if (_refitNeeded)
                                {
                                    LOG4CPLUS_INFO(expiryLogger, "UpdateTriggeredByMd[Expiry=" << pExpiry->expDate << "|Product=" << pExpiry->productId << "]");
                                }
                                else
                                {
                                    LOG4CPLUS_INFO(expiryLogger, "UpdateTriggeredByParamChange[Expiry=" << pExpiry->expDate << "|Product=" << pExpiry->productId << "]");
                                }
                                updateTheoreticalBase(pExpiry);
                                updateOptionForward(pExpiry);

                                switch(pExpiry->tradingStatus)
                                {
                                    case InstrumentTradingStatus::Auction:
                                    case InstrumentTradingStatus::PreStart:
                                    case InstrumentTradingStatus::Close:
                                        break;
                                    default:
                                        updateImpliedVolatility(pExpiry);
                                        break;
                                }

                                if (pCurve)
                                {
                                    bool isFitNew = false;
                                    switch(pExpiry->tradingStatus)
                                    {
                                        case InstrumentTradingStatus::Auction:
                                        case InstrumentTradingStatus::PreStart:
                                        case InstrumentTradingStatus::MidBreak:
                                        case InstrumentTradingStatus::Close:
                                            break;
                                        default:
                                            CurveFollow(pCurve);
                                            pCurve->fillInputData();
                                            pCurve->updateForwardPrice();
                                            if (!_disableAutoFit && (pCurve->shouldAutoFitCurve() || pCurve->_refitRequested))
                                            {
                                                pExpiry->volPanicFlag = false;
                                                pCurve->fitCurve();
                                                isFitNew = true;
                                                if (pCurve->volPanicValid())
                                                {
                                                    pExpiry->volPanicFlag = true;
                                                }

                                                pCurve->setLastFitTime(chrono::system_clock::now());

                                                if (pCurve->_refitRequested)
                                                {
                                                    DatabaseManager::getInstance().syncUpdateVolatilityCurve(pCurve->toDatabaseCurve());
                                                }
                                                
                                                if (steady_clock::now() - pCurve->_lastParamDumpTime > 500ms)
                                                {
                                                    DatabaseManager::getInstance().syncUpdateVolatilityCurve(pCurve->toDatabaseCurve());
                                                    pCurve->_lastParamDumpTime = steady_clock::now();
                                                }
                                                
                                                pCurve->_refitRequested = false;
                                            }
                                            break;
                                    }
                                    
                                    publish(*pCurve);
                                    if (isFitNew && pCurve->_curveTypeId == CURVE_TYPE_SVI)
                                    {
                                        pushCurveParameters(*pCurve);  
                                    }
                                }

                                updateVolatility(pExpiry);
                                updateTheoreticalPrice(pExpiry);
                                updateRisk(pExpiry);
                                DatabaseManager::getInstance().upsertExpiry(pExpiry);

                                marketOpportunityCal(pExpiry);
                            }  
                            catch(InternalErrorCode e)
                            {
                                LOG4CPLUS_ERROR(expiryLogger, "波动率线程出错！错误代码：0x" << std::hex << e);
                            }
                            catch (exception &ex)
                            {
                                LOG4CPLUS_ERROR(expiryLogger, "波动率线程出错！原因：" << ex.what());
                            }
                            catch(...)
                            {
                                LOG4CPLUS_ERROR(expiryLogger, "波动率线程出错！");
                            }
                        }
                    }
                }

                for (auto pExpiry : _pExpiries)
                {
                    if (!pExpiry->deleted)
                    {
                        if (_refitNeeded || pExpiry->updated)
                        {
                            suggestQuotePrice(pExpiry);
                            pExpiry->updated = false;
                        }
                        write([pExpiry](PricingFinishedMessage& msg){msg.pExpiry = pExpiry;});
                    }
                }

                _refitNeeded = false;
                _lastCurveFitTime = steady_clock::now();
            }
        }
		catch (InternalErrorCode e)
		{
			LOG4CPLUS_ERROR(_logger_all, "波动率线程定时器计算出错！错误代码：0x" << std::hex << e);
		}
		catch (exception &ex)
		{
			LOG4CPLUS_ERROR(_logger_all, "波动率线程定时器计算出错！原因：" << ex.what());
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger_all, "波动率线程定时器计算出错！");
		}
    }
    LOG4CPLUS_ERROR(_logger_all, "波动率线程已退出！" << _isThreadRunning);
}

//dev新增end

bool VolatilityService::pushCurveParameters(VolatilityCurveBase const& curve)
{
    const SviCurve* pCurve = static_cast<const SviCurve*>(&curve);
    CurveParameters curveParameters;
    if (NULL != pCurve->_pExpiry)
    {
        auto pExpiry = pCurve->_pExpiry;
        if (NULL != pExpiry->pBaseInstrument)
        {
            STRCPY(curveParameters.baseInstrumentId, pExpiry->pBaseInstrument->instrumentId);
            curveParameters.baseMarketDataTime = pExpiry->pBaseInstrument->marketDataRecvOriginTime;
            if (pExpiry->baseInstrumentMultiplier == 0)
            {
                curveParameters.dynamicBasePrice = NAN;
            }
            else if (NULL != pExpiry->pBaseInstrument->pBaseInfo)
            {
                curveParameters.dynamicBasePrice = pExpiry->pBaseInstrument->pBaseInfo->dynamicBasePrice / pExpiry->baseInstrumentMultiplier;
            }
            else
            {
                curveParameters.dynamicBasePrice = NAN;
            }
        }
        else
        {
            return false;
        }

        if (NULL != pExpiry->pFutureInstrument)
        {
            STRCPY(curveParameters.futureInstrumentId, pExpiry->pFutureInstrument->instrumentId);
        }
        else
        {
            return false;
        }
        curveParameters.baseOffset = pExpiry->baseOffset;
        curveParameters.timeToExpiry = pExpiry->timeToExpiry;
    }
    else
    {
        return false;
    }

    curveParameters.forwardPrice = curve.getForwardPrice();
    curveParameters.fitTime = curve.getLastFitTime();
    
    auto currentParam = pCurve->getCurrentParam();
    curveParameters.curAtmvol = currentParam.atmVol;
    curveParameters.curSkew = currentParam.skew;
    curveParameters.curConvex = currentParam.convex;
    curveParameters.curCslope = currentParam.cslope;
    curveParameters.curPslope = currentParam.pslope;

    auto bestParam = pCurve->getBestParam();
    curveParameters.bestAtmvol = bestParam.atmVol;
    curveParameters.bestSkew = bestParam.skew;
    curveParameters.bestConvex = bestParam.convex;
    curveParameters.bestCslope = bestParam.cslope;
    curveParameters.bestPslope = bestParam.pslope;

    pushMsgForPersist(_logger_all, curveParameters);

    return true;
}

// 期货适配
void VolatilityService::runFuture()
{
    if (VOL_SERVICE_CPU_AFFINITY_NUM > 0) cpupin(VOL_SERVICE_CPU_AFFINITY_NUM);

    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

    for (int j = 0; j < instrumentsSize; j++)
    {
        Instrument& instrument = instruments[j];
        instrument.delta = 1;
        instrument.gamma = 0;
        instrument.vega = 0;
        instrument.theta = 0;

        if (instrument.pExpiry && !isnan(instrument.pExpiry->baseOffset))
        {
            if (instrument.pExpiry->pBaseInstrument)
            {
                // 根据历史信息更新合约的中间价
                instrument.suggestedMidPrice = instrument.pExpiry->pBaseInstrument->theoreticalPrice + instrument.pExpiry->baseOffset;

                LOG4CPLUS_INFO(_logger_all, "id=" << instrument.instrumentId
                    << ", mid=" << instrument.suggestedMidPrice
                    << ", pBaseInstrument->theoreticalPrice=" << instrument.pExpiry->pBaseInstrument->theoreticalPrice
                    << ", instrument.pExpiry->baseOffset=" << instrument.pExpiry->baseOffset
                );
            }
        }
    }

    while (_isThreadRunning)
    {
        try
        {
            onMessage();

            while(auto pNewInstrumentMessage = _newInstrumentMessageReader.read())
            {
                processMessage(pNewInstrumentMessage);
            }

            // Instrument* instruments = InstrumentManager::getInstance().getInstruments();
            // int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
            Expiry* expiries = InstrumentManager::getInstance().getExpiries();
            int numOfExpiries = InstrumentManager::getInstance().getNumOfExpiries();

            for (int i  = 0; i < numOfExpiries; ++i)
            {
                Expiry* pExpiry = expiries + i;
                // 更新交易状态
                if (pExpiry->pFutureInstrument)
                {
                    pExpiry->tradingStatus = pExpiry->pFutureInstrument->tradingStatus;
                }
            }

            while (auto pNextMd = _marketDataReader.read())
            {
                processMessage(pNextMd);
            }

            // add end
            // std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        catch (InternalErrorCode e)
        {
            LOG4CPLUS_ERROR(_logger_all, "期货定价引擎计算出错！错误代码：0x" << std::hex << e);
        }
        catch (exception &ex)
        {
            LOG4CPLUS_ERROR(_logger_all, "期货定价引擎计算出错！原因：" << ex.what());
        }
        catch (...)
        {
            LOG4CPLUS_ERROR(_logger_all, "期货定价引擎计算出错！");
        }
    }
}

// 期货适配

void VolatilityService::processMessage(NewExpiryMessage const* pMessage_)
{
    if (auto pExpiry = pMessage_->pExpiry; pExpiry)
    {
        // 日志的设置
        std::string log_name = "VolatilityService_";
        log_name += pExpiry->originBaseFutureInstrumentId;
        if (!log_name.empty() && !log4cplus::Logger::exists(log_name))
        {
            initializeLogger(log_name, 200 * (1 << 20), EXPIRY_PRICING_LOG_NUM);
            auto logger = log4cplus::Logger::getInstance(log_name);
            _loggerMap.emplace(make_pair(pExpiry->originBaseFutureInstrumentId, logger));
            logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
        }

        LOG4CPLUS_INFO(_logger_all, "NewExpiry[Expiry=" << pExpiry->expDate << "|Product=" << pExpiry->productId << "|pExpiry->originBaseFutureInstrumentId=" << pExpiry->originBaseFutureInstrumentId << "]");

        pExpiry->updated = true;
        _pExpiries.push_back(pExpiry);

        auto expiryLessThan = [](Expiry* pLeft, Expiry* pRight)
        {
            return strcmp(pLeft->productId, pRight->productId) < 0
                || (strcmp(pLeft->productId, pRight->productId) == 0 && pLeft->expDate < pRight->expDate);
        };
        auto expiryEqual = [](Expiry* pLeft, Expiry* pRight)
        {
            return strcmp(pLeft->productId, pRight->productId) == 0 && pLeft->expDate == pRight->expDate;
        };
        sort(_pExpiries.begin(), _pExpiries.end(), expiryLessThan);
        auto it = unique(_pExpiries.begin(), _pExpiries.end(), expiryEqual);
        _pExpiries.erase(it, _pExpiries.end());
    }
}

void VolatilityService::processMessage(RemoveExpiryMessage const* pMessage_)
{
    // _loggerMap 日志不考虑删除
    if (auto pExpiry = pMessage_->pExpiry; pExpiry)
    {
        log4cplus::Logger expiryLogger = getLogger(pExpiry);
        LOG4CPLUS_INFO(expiryLogger, "RemoveExpiry[Expiry=" << pExpiry->expDate << "|Product=" << pExpiry->productId << "]");
        auto expiryEqual = [pExpiry](Expiry* pExpiry_)
        {
            return strcmp(pExpiry_->productId, pExpiry->productId) == 0 && pExpiry_->expDate == pExpiry->expDate;
        };
        auto expiryLessThan = [](Expiry* pLeft, Expiry* pRight)
        {
            return strcmp(pLeft->productId, pRight->productId) < 0
                || (strcmp(pLeft->productId, pRight->productId) == 0 && pLeft->expDate < pRight->expDate);
        };
        auto it = remove_if(_pExpiries.begin(), _pExpiries.end(), expiryEqual);
        _pExpiries.erase(it, _pExpiries.end());
        sort(_pExpiries.begin(), _pExpiries.end(), expiryLessThan);
    }
}

void VolatilityService::processMessage(NewInstrumentMessage const* pMessage_)
{
    if (auto pInstrument = pMessage_->pInstrument; pInstrument)
    {
        if (auto pExpiry = pInstrument->pExpiry; pExpiry)
        {
            pExpiry->updated = true;
        }

        if (RISK_FUTURE_MODE)
        {
            pInstrument->delta = 1;
            pInstrument->gamma = 0;
            pInstrument->vega = 0;
            pInstrument->theta = 0;
            // 新下载的合约
            if (pInstrument->pExpiry && !isnan(pInstrument->pExpiry->baseOffset))
            {
                if (pInstrument->pExpiry->pBaseInstrument)
                {
                    // 根据历史信息更新合约的中间价
                    pInstrument->suggestedMidPrice = pInstrument->pExpiry->pBaseInstrument->theoreticalPrice + pInstrument->pExpiry->baseOffset;

                    LOG4CPLUS_INFO(_logger_all, "id=" << pInstrument->instrumentId
                        << ", mid=" << pInstrument->suggestedMidPrice
                        << ", pBaseInstrument->theoreticalPrice=" << pInstrument->pExpiry->pBaseInstrument->theoreticalPrice
                        << ", instrument.pExpiry->baseOffset=" << pInstrument->pExpiry->baseOffset
                    );
                }
            }
        }
    }
}

void VolatilityService::processMessage(NewBaseInfoMessage const* pMessage_)
{
    if (auto pBaseInfo = pMessage_->pBaseInfo; pBaseInfo)
    {
        if (pBaseInfo->pInstrument)
        {
            LOG4CPLUS_INFO(_logger_all, "NewBaseInfo[Id=" << pBaseInfo->pInstrument->instrumentId << "]");
            _pBaseInfo.push_back(pBaseInfo);
            auto baseInfoLessThan = [](BaseInfo* pLeft, BaseInfo* pRight)
            {
                return strcmp(pLeft->pInstrument->instrumentId, pRight->pInstrument->instrumentId) < 0;
            };
            auto baseInfoEqual = [](BaseInfo* pLeft, BaseInfo* pRight)
            {
                return strcmp(pLeft->pInstrument->instrumentId, pRight->pInstrument->instrumentId) == 0;
            };
            sort(_pBaseInfo.begin(), _pBaseInfo.end(), baseInfoLessThan);
            auto it = unique(_pBaseInfo.begin(), _pBaseInfo.end(), baseInfoEqual);
            _pBaseInfo.erase(it, _pBaseInfo.end());
            pBaseInfo->cashDelta = 0;
        }
    }
}
