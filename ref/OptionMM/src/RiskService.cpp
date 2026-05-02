#include <cstring>
#include <log4cplus/loggingmacros.h>
#include "datatypes.h"
#include "RiskService.h"
#include "InstrumentManager.h"
#include "PortfolioManager.h"
#include "DatabaseManager.h"
#include "OptionPricingUtility.h"
#include "PostTradeService.h"
#include "TimeService.h"
#include <limits>
#include <chrono>
#include <atomic>
#include <sstream>
#include <iomanip>

using namespace std;

RiskService::RiskService() : _isThreadRunning(false)
{
	setupMessageProcessor();
	_logger = log4cplus::Logger::getInstance(stringToTString("RiskService"));
}

RiskService::~RiskService()
{
	if(!_isStopOnUnexpectedExit)
	{
		stop();
	}
}

bool RiskService::stopOnUnexpectedExit()
{
	_isStopOnUnexpectedExit = true;
	return stop();
}

bool RiskService::restart()
{
	if (stop()) return start(); else return false;
}

bool RiskService::start(bool restartIfRunning_)
{
	try
	{
		if (_isThreadRunning)
		{
			if (restartIfRunning_) return restart(); else return true;
		}
		setupInitialValues();
		loadFromDatabase();
		_isThreadRunning = true;
		_riskThread = thread(&RiskService::run, this);
		LOG4CPLUS_INFO(_logger, "风险计算服务启动成功！");
		return true;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "风险计算服务启动失败！原因：" << e.what());
		return false;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "风险计算服务启动失败！");
		return false;
	}
	return false;
}

bool RiskService::stop()
{
	try
	{
		_isThreadRunning = false;
		if (_riskThread.joinable()) _riskThread.join();
		return true;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "风险计算服务停止失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "风险计算服务停止失败！");
	}
	return false;
}

void RiskService::setupInitialValues()
{
	_riskMap.clear();
	_positionRefreshFlagMap.clear();
	_positionPreResetMap.clear();
	_positionProResetMap.clear();
	_pnlResetToday = getPnlResetDay();
	LOG4CPLUS_INFO(_logger, "pnlResetToday=" << _pnlResetToday);
}

void RiskService::initialize(unsigned int timerIntervalInMilliseconds_, unsigned int publishInterval_, MessagingService* pMessagingService_)
{
	_timerIntervalInMilliseconds = timerIntervalInMilliseconds_;
	_publishInterval = publishInterval_;
	_pMessagingService = pMessagingService_;
}

// 注意调用线程可能需要sleep等待
bool RiskService::insertToDatabase(const Risk& risk_)
{
	try
	{
		bool flag = false;
		int tries = 0;
		// todo 休眠?
		while (flag == false && tries++ < MAX_QUERY_RETRIES)
		{
			flag = DatabaseManager::getInstance().upsertRisk(risk_);
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		if (flag == false) LOG4CPLUS_ERROR(_logger, "risk[" << toString(risk_) << "]插入风险表失败！超过最大重试次数！");
		return flag;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！");
	}
	return false;
}

// 调用线程可能会等待
bool RiskService::updateToDatabase(const Risk& risk_)
{
	try
	{
		bool flag = false;
		int tries = 0;
		while (flag == false && tries++ < MAX_QUERY_RETRIES)
		{
			flag = DatabaseManager::getInstance().upsertRisk(risk_);
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		if (flag == false) LOG4CPLUS_ERROR(_logger, "risk[" << toString(risk_) << "]更新风险表失败！超过最大重试次数");

		return flag;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！");
	}
	return false;
}

void RiskService::loadFromDatabase()
{
	try
	{
		auto instruments = InstrumentManager::getInstance().getInstruments();
		auto instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
		auto risks = DatabaseManager::getInstance().queryAllRisks();
		for (Risk& risk : risks)
		{
			auto index = hashInstrumentId(risk.instrumentId);
			if (index < 0 || index >= instrumentSize) continue;
			Instrument* pInstrument = InstrumentManager::getInstance().getInstrument(risk.instrumentId);

			uint64_t key = getRiskMapKey(risk.portfolioId, risk.exchangeId, index);
			_positionRefreshFlagMap[key] = true;
			if (_riskMap.find(key) == _riskMap.end())
			{
				_riskMap[key] = risk;
				//dev新增字段
				pInstrument->portfolioPosition[risk.portfolioId] = risk.longPosition - risk.shortPosition;
				//dev新增字段end
			}
			else
			{
				if (risk.updateTime > _riskMap[key].updateTime)
				{
					_riskMap[key] = risk;
				}
			}
		}
		LOG4CPLUS_INFO(_logger, "共加载" << _riskMap.size() << "条风险记录！");
		int num = 0;
		for (auto& pair : _riskMap)
		{
			LOG4CPLUS_INFO(_logger, "风险#" << (++num) << ":" << toString(pair.second));
		}
		if (risks.empty()) return;

		auto positionsPreReset = DatabaseManager::getInstance().queryAllPositionsPreReset();
		for (auto& positionRecord : positionsPreReset)
		{
			auto index = hashInstrumentId(positionRecord.instrumentId);
			if (index < 0 || index >= instrumentSize) continue;

            instruments[index].preLongPosition = positionRecord.longPosition;
            instruments[index].preShortPosition = positionRecord.shortPosition;
            LOG4CPLUS_INFO(_logger, "insid:" << instruments[index].instrumentId << " preLongPosition:" << instruments[index].preLongPosition << " preShortPosition:" << instruments[index].preShortPosition);

			auto key = getRiskMapKey(positionRecord.portfolioId, positionRecord.exchangeId, index);
			if (_positionPreResetMap.find(key) == _positionPreResetMap.end())
			{
				_positionPreResetMap[key] = positionRecord;
			}
			else
			{
				istringstream newss(positionRecord.updateTime);
				std::tm newtm = {};
				newss >> std::get_time(&newtm, "%Y-%m-%d %H:%M:%S");
				auto newTime = (uint64_t)mktime(&newtm);

				istringstream oldss(_positionPreResetMap[key].updateTime);
				std::tm oldtm = {};
				oldss >> std::get_time(&oldtm, "%Y-%m-%d %H:%M:%S");
				auto oldTime = (uint64_t)mktime(&oldtm);

				if (newTime > oldTime)
				{
					_positionPreResetMap[key] = positionRecord;
				}
			}
		}
		LOG4CPLUS_INFO(_logger, "共加载" << _positionPreResetMap.size() << "条重置前持仓记录！");
		num = 0;
		for (auto& pair : _positionPreResetMap)
		{
			LOG4CPLUS_INFO(_logger, "重置前持仓#" << (++num) << ":" << toString(pair.second));
		}

		auto positionsProReset = DatabaseManager::getInstance().queryAllPositionsProReset();
		for (auto& positionRecord : positionsProReset)
		{
			auto index = hashInstrumentId(positionRecord.instrumentId);
			if (index < 0 || index >= instrumentSize) continue;

			auto key = getRiskMapKey(positionRecord.portfolioId, positionRecord.exchangeId, index);
			if (_positionProResetMap.find(key) == _positionProResetMap.end())
			{
				_positionProResetMap[key] = positionRecord;
			}
			else
			{
				istringstream newss(positionRecord.updateTime);
				std::tm newtm = {};
				newss >> std::get_time(&newtm, "%Y-%m-%d %H:%M:%S");
				auto newTime = (uint64_t)mktime(&newtm);

				istringstream oldss(_positionProResetMap[key].updateTime);
				std::tm oldtm = {};
				oldss >> std::get_time(&oldtm, "%Y-%m-%d %H:%M:%S");
				auto oldTime = (uint64_t)mktime(&oldtm);

				if (newTime > oldTime)
				{
					_positionProResetMap[key] = positionRecord;
				}
			}
		}
		LOG4CPLUS_INFO(_logger, "共加载" << _positionProResetMap.size() << "条重置后持仓记录！");
		num = 0;
		for (auto& pair : _positionProResetMap)
		{
			LOG4CPLUS_INFO(_logger, "重置后持仓#" << (++num) << ":" << toString(pair.second));
		}

		if (_positionPreResetMap.empty() && _positionProResetMap.empty())
		{
			LOG4CPLUS_INFO(_logger, "重置前后持仓表都为空, 从风险表读入持仓。");
			auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
			for (auto& pair : _riskMap)
			{
				auto& risk = pair.second;
				auto key = getRiskMapKey(risk.portfolioId, risk.exchangeId, hashInstrumentId(risk.instrumentId));
				PositionRecord positionRecord;
				positionRecord.portfolioId = risk.portfolioId;
				positionRecord.exchangeId = risk.exchangeId;
				STRCPY(positionRecord.instrumentId, risk.instrumentId);
				positionRecord.longPosition = risk.longPosition;
				positionRecord.shortPosition = risk.shortPosition;
				positionRecord.averageBuyPrice = risk.averageBuyPrice;
				positionRecord.averageSellPrice = risk.averageSellPrice;
				STRCPY(positionRecord.updateTime, dateTimeString.c_str());
				positionRecord.theoreticalPrice = risk.theoreticalPrice;
				_positionProResetMap[key] = positionRecord;
				bool flag = insertToDatabaseProReset(positionRecord);
				if (flag == false)
				{
					LOG4CPLUS_ERROR(_logger, "更新至重置后持仓数据库失败！");
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "更新至重置后持仓数据库成功！");
				}
			}
			LOG4CPLUS_INFO(_logger, "重置后持仓表持仓已读入。");
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "==============重置前后持仓表检查开始==============");
			for (auto& pair : _riskMap)
			{
				auto& risk = pair.second;
				auto key = getRiskMapKey(risk.portfolioId, risk.exchangeId, hashInstrumentId(risk.instrumentId));
				bool preFlag = (_positionPreResetMap.find(key) != _positionPreResetMap.end());
				bool proFlag = (_positionProResetMap.find(key) != _positionProResetMap.end());
				if (preFlag && proFlag)
				{
					auto prePosition = _positionPreResetMap[key];
					auto proPosition = _positionProResetMap[key];
					if (risk.longPosition != prePosition.longPosition + proPosition.longPosition || risk.shortPosition != prePosition.shortPosition + proPosition.shortPosition)
					{
						LOG4CPLUS_INFO(_logger, "持仓不一致:risk=" << toString(risk) << ", prePos=" << toString(prePosition) << ", proPos=" << toString(proPosition));
					}
				}
				else if (preFlag)
				{
					auto& prePosition = _positionPreResetMap[key];
					if (risk.longPosition != prePosition.longPosition || risk.shortPosition != prePosition.shortPosition)
					{
						LOG4CPLUS_INFO(_logger, "持仓不一致:risk=" << toString(risk) << ", prePos=" << toString(prePosition) << ", proPos=None");

						prePosition.portfolioId = risk.portfolioId;
						prePosition.exchangeId = risk.exchangeId;
						STRCPY(prePosition.instrumentId, risk.instrumentId);
						prePosition.longPosition = risk.longPosition;
						prePosition.shortPosition = risk.shortPosition;
						prePosition.averageBuyPrice = risk.averageBuyPrice;
						prePosition.averageSellPrice = risk.averageSellPrice;
						auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
						STRCPY(prePosition.updateTime, dateTimeString.c_str());
						prePosition.theoreticalPrice = risk.theoreticalPrice;

						LOG4CPLUS_INFO(_logger, "内存重置前持仓校正:" << toString(prePosition) << ", Position key:" << key);
						updateToDatabasePreReset(prePosition);
					}
				}
				else if (proFlag)
				{
					auto proPosition = _positionProResetMap[key];
					if (risk.longPosition != proPosition.longPosition || risk.shortPosition != proPosition.shortPosition)
					{
						LOG4CPLUS_INFO(_logger, "持仓不一致:risk=" << toString(risk) << ", prePos=None, proPos=" << toString(proPosition));
					}
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "持仓不一致:risk=" << toString(risk) << ", prePos=None, proPos=None");
				}
			}
			LOG4CPLUS_INFO(_logger, "==============重置前后持仓表检查结束==============");
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "从数据库读取风险信息错误。错误信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "从数据库读取风险信息错误。错误信息:无");
	}
}

RiskService& RiskService::getInstance()
{
	static RiskService instance;
	return instance;
}

bool RiskService::isPublishDue()
{
	auto nowTime = chrono::steady_clock::now();
	if (chrono::duration_cast<chrono::milliseconds>(nowTime - _lastPublishTime).count() >= _publishInterval)
	{
		_lastPublishTime = nowTime;
		return true;
	}
	else
	{
		return false;
	}
}

bool RiskService::unregisterRiskListener(IRiskListener* pRiskListener_)
{
	LOG4CPLUS_INFO(_logger, "准备取消注册风险事件回调……");
	if (pRiskListener_ == nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "无法反注册风险回调函数，指针为空！");
		return false;
	}
	unique_lock<mutex> lck(_riskSubscriberMutex);
	_pRiskListeners.erase(pRiskListener_);
	return true;
}

bool RiskService::registerRiskListener(IRiskListener* pRiskListener_)
{
	if (pRiskListener_ == nullptr)
	{
		LOG4CPLUS_ERROR(_logger, "无法注册风险回调函数，指针为空！");
		return false;
	}
	{
		unique_lock<mutex> lck(_riskMapMutex);
		for (auto pair : _riskMap)
		{
			pRiskListener_->onRisk(pair.second);
		}
	}
	unique_lock<mutex> lck(_riskSubscriberMutex);
	_pRiskListeners.insert(pRiskListener_);
	return true;
}

bool RiskService::isRecalcDue()
{
	static size_t lastTime = 0;
	size_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
	if (now - lastTime >= (size_t)_timerIntervalInMilliseconds)
	{
		lastTime = now;
		return true;
	}
	else
	{
		return false;
	}
}

void RiskService::processTrade(Trade const& trade_, bool exerciseRisk_)
{
	int index = hashInstrumentId(trade_.instrumentId);
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	if (index >= instrumentsSize || index < 0)
	{
		LOG4CPLUS_ERROR(_logger, "更新风险失败, InstrumentIndex(" << index << ")超出范围.");
		return;
	}
	auto& instrument = instruments[index];
	auto multiplier = instrument.instrumentMultiplier;

	// HACK! HACK! HACK! 这里的risk不是最终要更新成的risk，而只是用于包含需要更新的信息
	// 之所以不在这里就将risk构造成最终需要的risk，而只是将更新信息保存是因为对于risk update，
	// 需要用到旧的risk里的价格，这就需要取_riskMap[key]，但是很可能_riskMap[key]中的risk还有要处理的更新，所以里面的持仓是不对的

	Risk incrementalRisk;
	incrementalRisk.portfolioId = trade_.portfolioId;
	incrementalRisk.exchangeId = trade_.exchangeId;
	STRCPY(incrementalRisk.instrumentId, trade_.instrumentId);
	int netPosition = 0;
	switch (trade_.longShort)
	{
	case LONG_:
		incrementalRisk.longPosition = trade_.volumeTraded;
		incrementalRisk.averageBuyPrice = trade_.tradedPrice;
		netPosition = trade_.volumeTraded;
		break;
	case SHORT_:
		incrementalRisk.shortPosition = trade_.volumeTraded;
		incrementalRisk.averageSellPrice = trade_.tradedPrice;
		netPosition = -trade_.volumeTraded;
		break;
	default:
		return;
	}
	
	if (isfinite(trade_.delta) && isfinite(trade_.basePriceTrade))
	{
		incrementalRisk.deltaPositionChanged = trade_.delta * netPosition;
		incrementalRisk.deltaInvestedChanged = trade_.delta * netPosition * multiplier * trade_.basePriceTrade;
	}
	if (isfinite(trade_.vega) && isfinite(trade_.volatilityTrade))
	{
		incrementalRisk.vegaPositionChanged = trade_.vega * netPosition;
		incrementalRisk.vegaInvestedChanged = trade_.vega * netPosition * multiplier * trade_.volatilityTrade;
	}
	if (isfinite(trade_.delta) && isfinite(trade_.basisTrade))
	{
		incrementalRisk.basisPositionChanged = trade_.delta * netPosition;
		incrementalRisk.basisInvestedChanged = trade_.delta * netPosition * multiplier * trade_.basisTrade;
	}
	if (isfinite(trade_.theoreticalPriceTrade) && isfinite(trade_.penaltyTrade))
	{
		// 理论价-成交价
		incrementalRisk.daySpreadResult = (trade_.theoreticalPriceTrade - trade_.tradedPrice) * netPosition * multiplier;

		incrementalRisk.dayPenaltyResult = trade_.penaltyTrade * netPosition * multiplier;
	}

	// 常规补持仓
	if (!exerciseRisk_)
	{
		_riskRequestQueue.enqueue(incrementalRisk);
	}
	else
	{
		// 行权补持仓 行权补持仓不需要考虑期货
		// 暂不考虑 dayPenaltyResult
		incrementalRisk.dayTradeResultTheoretical = incrementalRisk.daySpreadResult;

		// 期权期货统一
		double S0 = OptionPricingUtility::getS0(instrument);

		double gamma = instrument.skewCashGamma / 100.0;
		double theta = instrument.theta;

		incrementalRisk.cashDelta = multiplier * S0 * trade_.delta * netPosition;
		incrementalRisk.shadowCashDelta = multiplier * S0 * trade_.delta * netPosition;

		incrementalRisk.skewCashGamma = gamma * S0 * S0 * multiplier / 100 * netPosition;
		
		incrementalRisk.theta = multiplier * theta * netPosition;
		
		incrementalRisk.vega = multiplier * trade_.vega * netPosition;

		incrementalRisk.theoreticalBasePrice = trade_.basePriceTrade;//适配dev
		
		incrementalRisk.theoreticalPrice = trade_.theoreticalPriceTrade;//适配dev

		incrementalRisk.prevT = OptionPricingUtility::getT(instrument);
		incrementalRisk.theoreticalVolatility = trade_.volatilityTrade;//适配dev
		incrementalRisk.prevBasis = trade_.basisTrade;//适配dev

		_preRiskRequestQueue.enqueue(incrementalRisk);

		LOG4CPLUS_INFO(_logger, "推送行权风险:" << toString(incrementalRisk));
		pushMsgForPersist(_logger, incrementalRisk, "exercise", __FILE__, __LINE__, getNowTimeNs(), true);
	}

	LOG4CPLUS_INFO(_logger, "[long,short]=[" << incrementalRisk.longPosition << "," << incrementalRisk.shortPosition << "] -->"
		<< "portfolioId[" << incrementalRisk.portfolioId << "],instrumentId[" << instrument.instrumentId << "],exchange[" << incrementalRisk.exchangeId << "]已更新！");
}

void RiskService::run()
{
	while (_isThreadRunning)
	{
		try
		{
            std::this_thread::sleep_for(std::chrono::milliseconds(1));

			PortfolioAdjust adjust;
			while (_portfolioAdjustRequestQueue.try_dequeue(adjust))
			{
				processPortfolioAdjust(adjust);
			}

			Trade trade;
			while (_tradeFeedQueue.try_dequeue(trade))
			{
				processTrade(trade);
			}
			while (_preTradeFeedQueue.try_dequeue(trade))
			{
				processTrade(trade, true);
			}

			Risk risk;
			while (_riskRequestQueue.try_dequeue(risk))
			{
				processRiskRequest(risk);
			}
			while (_preRiskRequestQueue.try_dequeue(risk))
			{
				processPreRiskRequest(risk);
			}

			unique_ptr<Message> message(_consumer->receiveNoWait());
			if (message)
			{
				onMessage(message.get());
			}

			if (!isRecalcDue())
			{
				continue;
			}
			if (!InstrumentManager::getInstance().isReady())
			{
				LOG4CPLUS_ERROR(_logger, "Instrument Manager未就绪！下次再计算!");
				continue;
			}

			// 期货适配
			if (RISK_FUTURE_MODE)
			{
				refreshRiskMapFuture();
			}
			else
			{
				refreshRiskMapOption();
			}
			// 期货适配 end

			if (auto riskResetToday = getPnlResetDay(); riskResetToday != _pnlResetToday)
			{
				auto tradingDayFlag = TimeService::getInstance().isTradingDay(_pnlResetToday);
				LOG4CPLUS_INFO(_logger, "autoResetPnl: today=" << _pnlResetToday << ", nextDay=" << riskResetToday << ", doAutoReset=" << tradingDayFlag);
				if (tradingDayFlag)
				{
					handleResetPnLRequest();
				}
				_pnlResetToday = riskResetToday;
			}

			updateNeutralPnl();
            if (_isCalcFloatingPnl)
            {
                updatePositionPnl();
            }
		}
		catch (InternalErrorCode e)
		{
			switch (e)
			{
			case WING_MODEL_FITTING_ERROR:
			case VOLATILITY_CURVE_NOT_SUPPORTED_TYPE:
			case RISK_NOT_SUPPORTED_TYPE:
			case RISK_GENERAL_ERROR:
			case OPTION_PRICING_FIND_BASE_FAILURE:
				LOG4CPLUS_ERROR(_logger, "找不到base！跳过此合约！");
				break;
			default:
				LOG4CPLUS_ERROR(_logger, "未知错误！");
				break;
			}
		}
		catch (const exception& e)
		{
			LOG4CPLUS_ERROR(_logger, "风险计算出错！原因：" << e.what() << "，下次再计算!");
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger, "风险计算出错！下次再计算!");
		}
	}
}

void RiskService::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(RISK_MESSAGE)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void RiskService::onMessage(Message const* message_)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case QUERY_ALL_RISKS:
		handleQueryAllRisksRequest(mapMessage);
		break;
	case UPDATE_POSITION:
		handleUpdatePositionRequest(mapMessage);
		break;
	case RESET_PNL:
		handleResetPnLRequest();
		break;
	case QUERY_RISK_MATRIX:
		handleQueryRiskMatrix(mapMessage);
		break;
	case QUERY_RISK_MATRIX_DETAIL:
		handleQueryRiskMatrixDetail(mapMessage);
		break;
	case ADJUST_PORTFOLIO:
		handleAdjustPortfolio(mapMessage);
		break;
	default:
		break;
	}
}

void RiskService::handleQueryAllRisksRequest(MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		unique_ptr<TextMessage> message(_session->createTextMessage());
		message->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_RISKS);
		message->setCMSCorrelationID(message_->getCMSMessageID());

		RiskMessagePack messagePack;
		for (auto const& pair : _riskMap)
		{
			auto risk = pair.second;
			auto riskMessage = messagePack.add_risk();
			toMessage(risk, riskMessage);
		}
		string text;
		if (messagePack.SerializeToString(&text))
		{
			message->setText(text);
			_producer->send(tmpDest.get(), message.get());
			LOG4CPLUS_INFO(_logger, "Publish All Risks[" << messagePack.ShortDebugString() << "]");
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "Risk messages serialization failed: " << messagePack.ShortDebugString());
		}
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
	}
}

void RiskService::publish(RiskMessagePack const& risks_)
{
	unique_ptr<TextMessage> diffMessage(_session->createTextMessage());
	diffMessage->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
	diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_RISK);
	string text;
	if (risks_.SerializeToString(&text))
	{
		diffMessage->setText(text);
		_producer->send(_destinationS2C.get(), diffMessage.get());
		LOG4CPLUS_INFO(_logger, "Publish Risk Message[" << risks_.ShortDebugString() << "]");
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "Proto message serialization failed:" << risks_.ShortDebugString());
	}
}

bool RiskService::toMessage(Risk const& risk_, RiskMessage* message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Risk消息失败，创建的message为空");
		return false;
	}
	try
	{
		message_->set_exchange_id(risk_.exchangeId);
		message_->set_instrument_id(risk_.instrumentId);
		message_->set_portfolio_id(risk_.portfolioId);
		message_->set_long_position(risk_.longPosition);
		message_->set_short_position(risk_.shortPosition);

		message_->set_skew_cash_delta(risk_.cashDelta);
		message_->set_skew_cash_gamma(risk_.skewCashGamma);
		message_->set_vega(risk_.vega);
		message_->set_theta(risk_.theta);

		message_->set_cash_vanna(risk_.cashVanna);
		message_->set_vomma(risk_.vomma);
		message_->set_cash_charm(risk_.cashCharm);
		message_->set_veta(risk_.veta);
		message_->set_rho(risk_.rho);
		message_->set_color(risk_.cashColor);
		
		message_->set_skew_cash_delta_hedgevol(risk_.cashDelta_hedgeVol);
		message_->set_skew_cash_gamma_hedgevol(risk_.skewCashGamma_hedgeVol);
		message_->set_vega_hedgevol(risk_.vega_hedgeVol);
		message_->set_theta_hedgevol(risk_.theta_hedgeVol);
		message_->set_cash_vanna_hedgevol(risk_.cashVanna_hedgeVol);
		message_->set_vomma_hedgevol(risk_.vomma_hedgeVol);
		message_->set_cash_charm_hedgevol(risk_.cashCharm_hedgeVol);
		message_->set_veta_hedgevol(risk_.veta_hedgeVol);
		message_->set_rho_hedgevol(risk_.rho_hedgeVol);
		message_->set_color_hedgevol(risk_.cashColor_hedgeVol);
		message_->set_theoretical_trading_pnl(risk_.theoreticalTradingPnL);
		message_->set_theoretical_before_reset_positiion_pnl(risk_.dayPositionResultTheoretical);
		message_->set_theoretical_after_reset_trading_pnl(risk_.dayTradeResultTheoretical);

		message_->set_slope(risk_.slopeRisk);
        message_->set_speed(risk_.speed);

        message_->set_shadow_delta(risk_.shadowCashDelta);

        message_->set_delta_after_reset(risk_.deltaAfterReset);
        message_->set_vega_after_reset(risk_.vegaAfterReset);
        message_->set_slope_after_reset(risk_.slopeAfterReset);
        message_->set_cashgamma_after_reset(risk_.cashGammaAfterReset);
        message_->set_speed_after_reset(risk_.speedAfterReset);
		
		message_->set_day_spread_result_theoretical(risk_.daySpreadResult);
		message_->set_day_penalty_result(risk_.dayPenaltyResult);

		message_->set_day_delta_result_theoretical(risk_.dayDeltaTradeResult);
		message_->set_day_basis_result_theoretical(risk_.dayBasisTradeResult);
		message_->set_day_vega_result_theoretical(risk_.dayVegaTradeResult);
		message_->set_day_residual_result_theoretical(risk_.dayResidualTradeResult);

		message_->set_pos_delta_result_theoretical(risk_.dayDeltaPositionResult);
		message_->set_pos_basis_result_theoretical(risk_.dayBasisPositionResult);
		message_->set_pos_gamma_result_theoretical(risk_.dayGammaPositionResult);
		message_->set_pos_theta_result_theoretical(risk_.dayThetaPositionResult);
		message_->set_pos_vega_result_theoretical(risk_.dayVegaPositionResult);
		message_->set_pos_residual_result_theoretical(risk_.dayResidualPositionResult);

		//dev新增
		message_->set_atm_vol_sensi(risk_.atmVolSensi);
		message_->set_skew_sensi(risk_.skewSensi);
		message_->set_convex_sensi(risk_.convexSensi);
		message_->set_pslope_sensi(risk_.pslopeSensi);
		message_->set_cslope_sensi(risk_.cslopeSensi);
		//dev新增 end
    }
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception while build risk proto message:" << e.what());
		return false;
	}
	return true;
}

void RiskService::handleUpdatePositionRequest(MapMessage const* message_)
{
	stringstream ss;
	ss.str(message_->getString("updatepositions"));
	string value;
	if (!ss) return;
	int count = 0;
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	uint64_t dayHash = (ptm->tm_year * 370 + ptm->tm_mon * 32 + ptm->tm_yday) * 100;
	int secHash = (ptm->tm_hour * 3600 + ptm->tm_min * 60 + ptm->tm_sec) % 100;
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
	while (getline(ss, value, ';'))
	{
		stringstream datass;
		datass.str(value);
		Trade trade;
		string token;

		try
		{
			getline(datass, token, '|');
			STRCPY(trade.instrumentId, token.c_str());
			getline(datass, token, '|');
			trade.exchangeId = static_cast<ExchangeId>(stoi(token));
			getline(datass, token, '|');
			trade.tradeTime = stol(token);
			getline(datass, token, '|');
			trade.portfolioId = stoi(token);
			getline(datass, token, '|');
			trade.strategyId = stoi(token);
			getline(datass, token, '|');
			trade.platformId = static_cast<PlatformId>(stoi(token));
			getline(datass, token, '|');
			trade.longShort = static_cast<LongShort>(stoi(token));
			getline(datass, token, '|');
			trade.tradedPrice = stod(token);
			getline(datass, token, '|');
			trade.volumeTraded = stoi(token);
			getline(datass, token, '|');
			trade.openClose = static_cast<OpenClose>(stoi(token));
			getline(datass, token, '|');
			STRCPY(trade.comments, token.c_str());
		}
		catch (const exception& e)
		{
			LOG4CPLUS_ERROR(_logger, "handleUpdatePositionRequest出错！原因：" << e.what() << ", str=" << value);
			continue;
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger, "handleUpdatePositionRequest出错！str=" << value);
			continue;
		}

		trade.tradeId = dayHash + secHash + count++;

		int instrumentIndex = hashInstrumentId(trade.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentSize) continue;
		auto& instrument = instruments[instrumentIndex];
		trade.pInstrument = &instrument;

		if (!RISK_FUTURE_MODE)
		{
			// 期权做市(包括期权合约和期货合约)
			trade.delta = instrument.shadowDelta;
			trade.vega = instrument.vega;
			trade.theoreticalPriceTrade = instrument.suggestedMidPrice;
			if (isnan(trade.theoreticalPriceTrade))
			{
				trade.theoreticalPriceTrade = instrument.theoreticalPrice;
			}

			// 增加一些异常信息判断
			if (isnan(trade.tradedPrice)
				|| isnan(trade.theoreticalPriceTrade)
				)
			{
				LOG4CPLUS_ERROR(_logger, "Invalid tradedPrice or theoreticalPriceTrade");
				// 提前拦截
				continue;
			}
			// 增加一些异常信息判断end

			// 要判断 pExpiry的有效性
			if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
			{
				switch(trade.pInstrument->instrumentType)
				{
					case InstrumentType::Options:
						trade.volatilityTrade = trade.pInstrument->quoteVolatility;
						if (isnan(trade.volatilityTrade))
						{
							trade.volatilityTrade = trade.pInstrument->theoreticalVolatility;
						}
						break;
					default:
						trade.volatilityTrade = 0;
						break;
				}
				trade.basisTrade = pExpiry->baseOffset;
				trade.basePriceTrade = pExpiry->theoreticalPrice - pExpiry->baseOffset;

				// 增加一些异常信息判断
				if (isnan(trade.basisTrade)
					|| isnan(trade.basePriceTrade)
					)
				{
					LOG4CPLUS_ERROR(_logger, "Invalid basisTrade or basePriceTrade");
					// 提前拦截
					continue;
				}
				// 增加一些异常信息判断end
			}
			//适配dev end
		}
		else
		{
			// 期货做市
			trade.delta = instrument.delta;
			trade.theoreticalPriceTrade = instrument.suggestedMidPrice;
			if (isnan(trade.theoreticalPriceTrade))
			{
				trade.theoreticalPriceTrade = instrument.theoreticalPrice;
			}

			// 增加一些异常信息判断
			if (isnan(trade.tradedPrice)
				|| isnan(trade.theoreticalPriceTrade)
				)
			{
				LOG4CPLUS_ERROR(_logger, "Invalid tradedPrice or theoreticalPriceTrade");
				// 提前拦截
				continue;
			}
			// 增加一些异常信息判断end

			// baseOffset 期限的基差 数据库中有历史值
			if (auto pExpiry = trade.pInstrument->pExpiry; pExpiry)
			{
				trade.basisTrade = pExpiry->baseOffset;
				trade.basePriceTrade = trade.theoreticalPriceTrade - pExpiry->baseOffset;

				// 增加一些异常信息判断
				if (isnan(trade.basisTrade)
					|| isnan(trade.basePriceTrade)
					)
				{
					LOG4CPLUS_ERROR(_logger, "Invalid basisTrade or basePriceTrade");
					// 提前拦截
					continue;
				}
			}
		}

		if (strcmp(trade.comments, "Exercise") == 0)
		{
			// 行权补持仓
			pushPreTrade(trade);
		}
		else
		{
			// 常规补持仓
			pushTrade(trade);
		}

		PostTradeService::getInstance().pushMessage(trade);

		LOG4CPLUS_INFO(_logger, "Update Position Success[" << trade << "]");
	}
}

void RiskService::handleResetPnLRequest()
{
	unique_lock<mutex> lckPre(_positionPreResetMapMutex);
	unique_lock<mutex> lckPro(_positionProResetMapMutex);
	for (auto& proPair : _positionProResetMap)
	{
		auto& key = proPair.first;
		auto& positionRecordProReset = proPair.second;
		if (_positionPreResetMap.find(key) == _positionPreResetMap.end())
		{
			_positionPreResetMap[key] = positionRecordProReset;
		}
		else
		{
			auto& positionRecordPreReset = _positionPreResetMap[key];
			if (positionRecordProReset.longPosition > 0)
			{
				positionRecordPreReset.averageBuyPrice = (positionRecordPreReset.averageBuyPrice * positionRecordPreReset.longPosition + positionRecordProReset.averageBuyPrice * positionRecordProReset.longPosition) / (positionRecordPreReset.longPosition + positionRecordProReset.longPosition);
			}
			if (positionRecordProReset.shortPosition > 0)
			{
				positionRecordPreReset.averageSellPrice = (positionRecordPreReset.averageSellPrice * positionRecordPreReset.shortPosition + positionRecordProReset.averageSellPrice * positionRecordProReset.shortPosition) / (positionRecordPreReset.shortPosition + positionRecordProReset.shortPosition);
			}
			positionRecordPreReset.longPosition += positionRecordProReset.longPosition;
			positionRecordPreReset.shortPosition += positionRecordProReset.shortPosition;
		}
	}

	for (auto& prePair : _positionPreResetMap)
	{
		auto& key = prePair.first;
		auto& positionRecordPreReset = prePair.second;
		if (_riskMap.find(key) == _riskMap.end())
		{
			positionRecordPreReset.theoreticalPrice = 0;
		}
		else
		{
			positionRecordPreReset.theoreticalPrice = _riskMap[key].theoreticalPrice;
		}
	}
	_positionProResetMap.clear();
	saveAllToDatabasePreReset();
	deleteDatabaseProReset();
	lckPre.unlock();
	lckPro.unlock();

	unique_lock<mutex> lckRisk(_riskMapMutex);
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	for (auto& riskPair : _riskMap)
	{
		auto& risk = riskPair.second;

		pushMsgForPersist(_logger, risk, "resetPnl", __FILE__, __LINE__, getNowTimeNs(), true);
		LOG4CPLUS_WARN(_logger, "resetPnl, risk is:" << toString(risk));

		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
			continue;
		}

		if (!RISK_FUTURE_MODE)
		{
			// 期权做市
			risk.deltaAtReset = risk.shadowCashDelta;
		}
		else
		{
			// 期货做市
			risk.deltaAtReset = risk.cashDelta;
		}

		risk.gammaAtReset = risk.skewCashGamma;
		risk.thetaAtReset = risk.theta;
		risk.vegaAtReset = risk.vega;

		risk.basisAtReset = risk.prevBasis;
		risk.basePriceAtReset = risk.theoreticalBasePrice;

		risk.timeToExpiryAtReset = risk.prevT;
		risk.volatilityAtReset = risk.theoreticalVolatility;

		risk.deltaInvestedChanged = 0;
		risk.deltaPositionChanged = 0;
		risk.basisInvestedChanged = 0;
		risk.basisPositionChanged = 0;
		risk.vegaInvestedChanged = 0;
		risk.vegaPositionChanged = 0;
		risk.daySpreadResult = 0;
		risk.dayPenaltyResult = 0;
		risk.dayDeltaTradeResult = 0;
		risk.dayBasisTradeResult = 0;
		risk.dayVegaTradeResult = 0;
		risk.dayResidualTradeResult = 0;

		if (!updateToDatabase(risk))
		{
			LOG4CPLUS_ERROR(_logger, "更新至数据库失败！");
		}
	}
    lckRisk.unlock();

    // 存储每交易日结算持仓
    for (size_t i = 0; i < instrumentsSize; ++i)
    {
        Instrument& instrument = instruments[i];
        if (instrument.isDeleted)
        {
            continue;
        }
        if (!pushMsgForPersist(instrument, true))
        {
            LOG4CPLUS_ERROR(_logger, "persist instrument " << instrument.instrumentId << " error");
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "persist instrument " << instrument.instrumentId << " success");
        }
    }

    _isCalcFloatingPnl = false;
	LOG4CPLUS_INFO(_logger, "Reset PnL Seccess");
}

void RiskService::handleQueryRiskMatrix(MapMessage const* message_)
{
	LOG4CPLUS_INFO(_logger, "handleQueryRiskMatrix: 开始生成pnl矩阵");

	const double SChangeArray[RISK_MATRIX_S_SIZE] = { -0.21, -0.11, -0.04, -0.02, -0.01, 0, 0.01, 0.02, 0.04, 0.11, 0.21 };
	double volChangeArray[RISK_MATRIX_VOL_SIZE];
	for (int i = 0; i < RISK_MATRIX_VOL_SIZE; ++i)
	{
		volChangeArray[i] = (i - 10) * 0.01;
	}
	map<string, array<double, RISK_MATRIX_VOL_SIZE* RISK_MATRIX_S_SIZE>> pnlChangeMap;
	map<string, array<int, RISK_MATRIX_VOL_SIZE* RISK_MATRIX_S_SIZE>> pnlChangeIntMap;

	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

	for (auto& pair : _riskMap)
	{
		auto& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex >= 0 && instrumentIndex < instrumentsSize)
		{
			auto& instrument = instruments[instrumentIndex];
			auto& pnlChange = pnlChangeMap[instrument.underlyingId];

			auto theoreticalPrice = OptionPricingUtility::getTheoreticalPrice(instrument);
			int i = 0;
			for (auto volChange : volChangeArray)
			{
				int j = 0;
				for (auto SChange : SChangeArray)
				{
					auto conditionTheoreticalPrice = OptionPricingUtility::getVolAndSChangeConditionTheoreticalPrice(instrument, volChange, SChange);
					auto PnLChange = (risk.longPosition - risk.shortPosition) * (conditionTheoreticalPrice - theoreticalPrice) * instrument.instrumentMultiplier;
					pnlChange[RISK_MATRIX_S_SIZE * i + j] += PnLChange;

					++j;
				}
				++i;
			}
		}
	}
	for (auto& pnlChangePair : pnlChangeMap)
	{
		auto& pnlChange = pnlChangePair.second;
		auto& pnlChangeInt = pnlChangeIntMap[pnlChangePair.first];
		string pnlMatrixString = "";
		for (int i = 0; i < RISK_MATRIX_VOL_SIZE * RISK_MATRIX_S_SIZE; ++i)
		{
			pnlChangeInt[i] = pnlChange[i] + 0.5;
			pnlMatrixString += to_string(pnlChangeInt[i]) + ";";
		}
		LOG4CPLUS_DEBUG(_logger, "handleQueryRiskMatrix生成pnl矩阵: underlying=" << pnlChangePair.first << ", matrix=" << pnlMatrixString);
	}

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_RISK_MATRIX);
	for (auto& pnlChangeIntPair : pnlChangeIntMap)
	{
		auto underlyingId = pnlChangeIntPair.first;
		auto pnlChangeInt = pnlChangeIntPair.second;
		message->setBytes(string("rkmx-") + underlyingId, toByteArray(pnlChangeInt));
	}
	_producer->send(_destinationS2C.get(), message.get());
}

void RiskService::handleQueryRiskMatrixDetail(MapMessage const* message_)
{
	LOG4CPLUS_INFO(_logger, "handleQueryRiskMatrixDetail: 开始生成pnl矩阵元明细");

	auto underlying = message_->getString("underlying");
	auto SChangePercent = message_->getInt("Schg");
	auto volChangePercent = message_->getInt("volchg");
	double SChange = SChangePercent * 0.01;
	double volChange = volChangePercent * 0.01;

	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

	string ret = "";
	for (auto& pair : _riskMap)
	{
		auto& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex > 0 && instrumentIndex < instrumentsSize)
		{
			auto& instrument = instruments[instrumentIndex];
			if (!strcmp(instrument.underlyingId, underlying.c_str()))
			{
				auto theoreticalPrice = OptionPricingUtility::getTheoreticalPrice(instrument);
				auto conditionTheoreticalPrice = OptionPricingUtility::getVolAndSChangeConditionTheoreticalPrice(instrument, volChange, SChange);
				auto pnlChange = (risk.longPosition - risk.shortPosition) * (conditionTheoreticalPrice - theoreticalPrice) * instrument.instrumentMultiplier;
				int pnlChangeInt = pnlChange * 100 + 0.5;

				ret += instrument.instrumentId + string("~") + to_string(pnlChangeInt) + string(";");
			}
		}
	}
	LOG4CPLUS_DEBUG(_logger, "handleQueryRiskMatrixDetail生成pnl矩阵明细: underlying=" << underlying << ", SChangePercent=" << SChangePercent
		<< ", volChangePercent=" << volChangePercent << ", matrix=" << ret);

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_RISK_MATRIX_DETAIL);
	message->setString("underlying", underlying);
	message->setInt("Schg", SChangePercent);
	message->setInt("volchg", volChangePercent);
	message->setString("detail", ret);
	_producer->send(_destinationS2C.get(), message.get());
}

void RiskService::handleAdjustPortfolio(MapMessage const* message_)
{
	LOG4CPLUS_INFO(_logger, "handleAdjustPortfolio: 开始调整portfolio");

	auto originPortfolioId = message_->getInt("origin");
	auto targetPortfolioId = message_->getInt("target");
	auto adjustPortfolio = message_->getString("adjustportfolio").c_str();

	stringstream ss;
	ss.str(adjustPortfolio);
	if (!ss) return;
	string value;

	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	while (getline(ss, value, ';'))
	{
		stringstream datass;
		datass.str(value);
		PortfolioAdjust adjust;
		string token;

		adjust.originPortfolioId = originPortfolioId;
		adjust.targetPortfolioId = targetPortfolioId;

		getline(datass, token, '|');
		adjust.instrumentId = token;
		getline(datass, token, '|');
		adjust.newTargetLongPosition = stoi(token);
		getline(datass, token, '|');
		adjust.newTargetShortPosition = stoi(token);

		auto instrumentIndex = hashInstrumentId(adjust.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
			continue;
		}
		Instrument& instrument = instruments[instrumentIndex];
		adjust.exchangeId = instrument.exchangeId;

		RiskService::getInstance().adjustPortfolio(adjust);

		LOG4CPLUS_DEBUG(_logger, "handleAdjustPortfolio调整portfolio: PortfolioAdjust[" << toString(adjust) << "]");
	}
}

void RiskService::addRisk(Risk& lhs_, const Risk& rhs_)
{
	if (rhs_.longPosition != 0 && rhs_.longPosition + lhs_.longPosition != 0)
	{
		lhs_.averageBuyPrice = (rhs_.averageBuyPrice * rhs_.longPosition + lhs_.averageBuyPrice * lhs_.longPosition) / (rhs_.longPosition + lhs_.longPosition);
	}
	if (rhs_.shortPosition != 0 && rhs_.shortPosition + lhs_.shortPosition != 0)
	{
		lhs_.averageSellPrice = (rhs_.averageSellPrice * rhs_.shortPosition + lhs_.averageSellPrice * lhs_.shortPosition) / (rhs_.shortPosition + lhs_.shortPosition);
	}
	lhs_.longPosition += rhs_.longPosition;
	lhs_.shortPosition += rhs_.shortPosition;

	lhs_.deltaPositionChanged = lhs_.deltaPositionChanged + rhs_.deltaPositionChanged;
	lhs_.deltaInvestedChanged = lhs_.deltaInvestedChanged + rhs_.deltaInvestedChanged;

	lhs_.vegaPositionChanged = lhs_.vegaPositionChanged + rhs_.vegaPositionChanged;
	lhs_.vegaInvestedChanged = lhs_.vegaInvestedChanged + rhs_.vegaInvestedChanged;

	lhs_.basisPositionChanged = lhs_.basisPositionChanged + rhs_.basisPositionChanged;
	lhs_.basisInvestedChanged = lhs_.basisInvestedChanged + rhs_.basisInvestedChanged;

	lhs_.daySpreadResult = lhs_.daySpreadResult + rhs_.daySpreadResult;
	lhs_.dayPenaltyResult = lhs_.dayPenaltyResult + rhs_.dayPenaltyResult;
}

void RiskService::addPreRisk(Risk& lhs_, const Risk& rhs_)
{
	if (rhs_.longPosition != 0 && rhs_.longPosition + lhs_.longPosition != 0)
	{
		lhs_.averageBuyPrice = (rhs_.averageBuyPrice * rhs_.longPosition + lhs_.averageBuyPrice * lhs_.longPosition) / (rhs_.longPosition + lhs_.longPosition);
	}
	if (rhs_.shortPosition != 0 && rhs_.shortPosition + lhs_.shortPosition != 0)
	{
		lhs_.averageSellPrice = (rhs_.averageSellPrice * rhs_.shortPosition + lhs_.averageSellPrice * lhs_.shortPosition) / (rhs_.shortPosition + lhs_.shortPosition);
	}
	lhs_.longPosition += rhs_.longPosition;
	lhs_.shortPosition += rhs_.shortPosition;

	if (!RISK_FUTURE_MODE)
	{
		// 期权做市
		lhs_.deltaAtReset = lhs_.deltaAtReset + rhs_.shadowCashDelta;
	}
	else
	{
		// 期货做市
		lhs_.deltaAtReset = lhs_.deltaAtReset + rhs_.cashDelta;
	}
	// lhs_.basisDeltaAtReset = lhs_.basisDeltaAtReset + rhs_.shadowCashDelta;
	lhs_.gammaAtReset = lhs_.gammaAtReset + rhs_.skewCashGamma;
	lhs_.thetaAtReset = lhs_.thetaAtReset + rhs_.theta;
	lhs_.vegaAtReset = lhs_.vegaAtReset + rhs_.vega;
}

void RiskService::processPortfolioAdjust(PortfolioAdjust const& portfolioAdjust_)
{
	int index = hashInstrumentId(portfolioAdjust_.instrumentId);
	if (index == -1) {
		return;
	}
	uint64_t originKey = getRiskMapKey(portfolioAdjust_.originPortfolioId, portfolioAdjust_.exchangeId, index);
	uint64_t targetKey = getRiskMapKey(portfolioAdjust_.targetPortfolioId, portfolioAdjust_.exchangeId, index);
	if (_riskMap.find(originKey) == _riskMap.end())
	{
		LOG4CPLUS_INFO(_logger, "组合调整原组合持仓不存在: PortfolioAdjust[" << toString(portfolioAdjust_) << "], Risk key:" << originKey);
		return;
	}
	else
	{
		unique_lock<mutex> lck(_riskMapMutex);
		Risk& originRisk = _riskMap[originKey];

		if (_riskMap.find(targetKey) == _riskMap.end())
		{
			Risk targetRisk;
			targetRisk.portfolioId = portfolioAdjust_.targetPortfolioId;
			targetRisk.exchangeId = portfolioAdjust_.exchangeId;
			STRCPY(targetRisk.instrumentId, portfolioAdjust_.instrumentId.c_str());

			int newLongPosition = min(originRisk.longPosition.load(), portfolioAdjust_.newTargetLongPosition);
			int newShortPosition = min(originRisk.shortPosition.load(), portfolioAdjust_.newTargetShortPosition);
			targetRisk.longPosition = newLongPosition;
			targetRisk.shortPosition = newShortPosition;
			targetRisk.averageBuyPrice = originRisk.averageBuyPrice;
			targetRisk.averageSellPrice = originRisk.averageSellPrice;

			if (_riskRequestQueue.enqueue(targetRisk))
			{
				Risk originChangeRisk;
				originChangeRisk.portfolioId = portfolioAdjust_.originPortfolioId;
				originChangeRisk.exchangeId = portfolioAdjust_.exchangeId;
				STRCPY(originChangeRisk.instrumentId, portfolioAdjust_.instrumentId.c_str());
				originChangeRisk.longPosition = -newLongPosition;
				originChangeRisk.shortPosition = -newShortPosition;
				originChangeRisk.averageBuyPrice = originRisk.averageBuyPrice;
				originChangeRisk.averageSellPrice = originRisk.averageSellPrice;

				_riskRequestQueue.enqueue(originChangeRisk);
			}
		}
		else
		{
			Risk& targetRisk = _riskMap[targetKey];

			int newLongPosition = max(min(originRisk.longPosition.load() + targetRisk.longPosition.load(), portfolioAdjust_.newTargetLongPosition), targetRisk.longPosition.load());
			int newShortPosition = max(min(originRisk.shortPosition.load() + targetRisk.shortPosition.load(), portfolioAdjust_.newTargetShortPosition), targetRisk.shortPosition.load());

			Risk targetChangeRisk;
			targetChangeRisk.portfolioId = portfolioAdjust_.targetPortfolioId;
			targetChangeRisk.exchangeId = portfolioAdjust_.exchangeId;
			STRCPY(targetChangeRisk.instrumentId, portfolioAdjust_.instrumentId.c_str());
			targetChangeRisk.longPosition = newLongPosition - targetRisk.longPosition;
			targetChangeRisk.shortPosition = newShortPosition - targetRisk.shortPosition;
			targetChangeRisk.averageBuyPrice = originRisk.averageBuyPrice;
			targetChangeRisk.averageSellPrice = originRisk.averageSellPrice;

			Risk originChangeRisk;
			originChangeRisk.portfolioId = portfolioAdjust_.originPortfolioId;
			originChangeRisk.exchangeId = portfolioAdjust_.exchangeId;
			STRCPY(originChangeRisk.instrumentId, portfolioAdjust_.instrumentId.c_str());
			originChangeRisk.longPosition = -targetChangeRisk.longPosition;
			originChangeRisk.shortPosition = -targetChangeRisk.shortPosition;
			originChangeRisk.averageBuyPrice = targetChangeRisk.averageBuyPrice;
			originChangeRisk.averageSellPrice = targetChangeRisk.averageSellPrice;

			_riskRequestQueue.enqueue(originChangeRisk);
			_riskRequestQueue.enqueue(targetChangeRisk);
		}
	}
}

void RiskService::processRiskRequest(Risk const& risk_)
{
	int index = hashInstrumentId(risk_.instrumentId);
	uint64_t key = getRiskMapKey(risk_.portfolioId, risk_.exchangeId, index);
	if (_riskMap.find(key) == _riskMap.end())
	{
		unique_lock<mutex> lck(_riskMapMutex);
		_riskMap[key] = risk_;
		lck.unlock();
		_positionRefreshFlagMap[key] = true;
		LOG4CPLUS_INFO(_logger, "内存风险已插入:" << toString(risk_) << ", Risk key:" << key);
		if (!insertToDatabase(risk_))
		{
			LOG4CPLUS_ERROR(_logger, "插入至数据库失败！");
			return;
		}
	}
	else
	{
		unique_lock<mutex> lck(_riskMapMutex);
		Risk& oldRisk = _riskMap[key];
		addRisk(oldRisk, risk_);
		_positionRefreshFlagMap[key] = true;
		lck.unlock();
		LOG4CPLUS_INFO(_logger, "内存风险已更新:" << toString(oldRisk) << ", Risk key:" << key);
		// 只是入队列 并不能判断是否真正执行成功
		if (!updateToDatabase(oldRisk))
		{
			LOG4CPLUS_ERROR(_logger, "更新至数据库失败！");
			return;
		}
	}

	if (_positionProResetMap.find(key) == _positionProResetMap.end())
	{
		PositionRecord positionRecord;
		positionRecord.portfolioId = risk_.portfolioId;
		STRCPY(positionRecord.instrumentId, risk_.instrumentId);
		positionRecord.exchangeId = risk_.exchangeId;
		positionRecord.addRisk(risk_);
		STRCPY(positionRecord.updateTime, getDateTimeString(std::chrono::system_clock::now()).c_str());
		unique_lock<mutex> lck(_positionProResetMapMutex);
		_positionProResetMap[key] = positionRecord;
		lck.unlock();
		LOG4CPLUS_INFO(_logger, "内存重置后持仓已插入:" << toString(positionRecord) << ", Position key:" << key);
		// 这边只是入队 并不能判断是否真正执行成功
		if (!insertToDatabaseProReset(positionRecord))
		{
			LOG4CPLUS_ERROR(_logger, "插入至重置后持仓数据库失败！");
		}
	}
	else
	{
		unique_lock<mutex> lck(_positionProResetMapMutex);
		auto& positionRecord = _positionProResetMap[key];
		positionRecord.addRisk(risk_);
		STRCPY(positionRecord.updateTime, getDateTimeString(std::chrono::system_clock::now()).c_str());
		lck.unlock();
		LOG4CPLUS_INFO(_logger, "内存重置后持仓已更新:" << toString(positionRecord) << ", Position key:" << key);
		if (!insertToDatabaseProReset(positionRecord))
		{
			LOG4CPLUS_ERROR(_logger, "更新至重置后持仓数据库失败！");
		}
	}
}

void RiskService::processPreRiskRequest(Risk const& risk_)
{
	int index = hashInstrumentId(risk_.instrumentId);
	uint64_t key = getRiskMapKey(risk_.portfolioId, risk_.exchangeId, index);
	unique_lock<mutex> lckRisk(_riskMapMutex);
	// 更新risk表
	if (_riskMap.find(key) == _riskMap.end())
	{
		auto& risk = _riskMap[key];
		risk = risk_;

		risk.deltaAtReset = risk_.shadowCashDelta;

		risk.gammaAtReset = risk.skewCashGamma;
		risk.thetaAtReset = risk.theta;
		risk.vegaAtReset = risk.vega;

		risk.basePriceAtReset = risk.theoreticalBasePrice;
		risk.basisAtReset = risk.prevBasis;

		risk.timeToExpiryAtReset = risk.prevT;
		risk.volatilityAtReset = risk.theoreticalVolatility;

		// 没有理论价吗 todo

		_positionRefreshFlagMap[key] = true;

		LOG4CPLUS_INFO(_logger, "内存风险已插入:" << toString(risk) << ", Risk key:" << key);
		// 也只是入队列 并不会真正确当是否插入成功
		if (!insertToDatabase(risk))
		{
			LOG4CPLUS_ERROR(_logger, "插入至数据库失败！");
			lckRisk.unlock();
			return;
		}
	}
	else
	{
		Risk& oldRisk = _riskMap[key];
		addPreRisk(oldRisk, risk_);
		_positionRefreshFlagMap[key] = true;

		LOG4CPLUS_INFO(_logger, "内存风险已更新:" << toString(oldRisk) << ", Risk key:" << key);
		// 也只是入队列 并不会真正确当是否插入成功
		if (!updateToDatabase(oldRisk))
		{
			LOG4CPLUS_ERROR(_logger, "更新至数据库失败！");
			lckRisk.unlock();
			return;
		}
	}
	lckRisk.unlock();

	// 更新pre表
	unique_lock<mutex> lckPre(_positionPreResetMapMutex);
	if (_positionPreResetMap.find(key) == _positionPreResetMap.end())
	{
		PositionRecord positionRecord;
		positionRecord.portfolioId = risk_.portfolioId;
		STRCPY(positionRecord.instrumentId, risk_.instrumentId);
		positionRecord.exchangeId = risk_.exchangeId;
		positionRecord.theoreticalPrice = risk_.theoreticalPrice;
		positionRecord.addRisk(risk_);
		STRCPY(positionRecord.updateTime, getDateTimeString(std::chrono::system_clock::now()).c_str());
		_positionPreResetMap[key] = positionRecord;

		LOG4CPLUS_INFO(_logger, "内存重置前持仓已插入:" << toString(positionRecord) << ", Position key:" << key);
		updateToDatabasePreReset(positionRecord);
	}
	else
	{
		auto& positionRecordPreReset = _positionPreResetMap[key];
		if (risk_.longPosition > 0)
		{
			positionRecordPreReset.averageBuyPrice = (positionRecordPreReset.averageBuyPrice * positionRecordPreReset.longPosition + risk_.averageBuyPrice * risk_.longPosition) / (positionRecordPreReset.longPosition + risk_.longPosition);
		}
		if (risk_.shortPosition > 0)
		{
			positionRecordPreReset.averageSellPrice = (positionRecordPreReset.averageSellPrice * positionRecordPreReset.shortPosition + risk_.averageSellPrice * risk_.shortPosition) / (positionRecordPreReset.shortPosition + risk_.shortPosition);
		}
		positionRecordPreReset.longPosition += risk_.longPosition;
		positionRecordPreReset.shortPosition += risk_.shortPosition;

		LOG4CPLUS_INFO(_logger, "内存重置前持仓已更新:" << toString(positionRecordPreReset) << ", Position key:" << key);
		updateToDatabasePreReset(positionRecordPreReset);
	}
	lckPre.unlock();
}

void RiskService::refreshRiskMapOption()
{
	bool doPublish = isPublishDue();
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

	RiskMessagePack messagePack;
	unique_lock<mutex> lck(_riskMapMutex);
	for (auto& pair : _riskMap)
	{
		Risk& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
			continue;
		}
		Instrument& instrument = instruments[instrumentIndex];
		
		try
		{
			auto multiplier = instrument.instrumentMultiplier;

			double vol = instrument.theoreticalVolatility;
			risk.theoreticalVolatility = vol;

			double S0 = OptionPricingUtility::getS0(instrument);
			risk.theoreticalBasePrice = S0;

			long netPosition = (long)risk.longPosition - risk.shortPosition;

			risk.cashDelta = multiplier * S0 * instrument.delta * netPosition;

			risk.shadowCashDelta = multiplier * S0 * instrument.shadowDelta * netPosition;

			double vega = instrument.vega;
			risk.vega = multiplier * vega * netPosition;

			double gamma = instrument.skewCashGamma / 100.0;
			risk.skewCashGamma = gamma * S0 * S0 * multiplier / 100.0 * netPosition;
			
			double theta = instrument.theta;
			risk.theta = multiplier * theta * netPosition;

			double vanna = instrument.vanna;
			risk.cashVanna = multiplier * S0 * vanna * netPosition;

			double vomma = instrument.vomma;
			risk.vomma = multiplier * vomma * netPosition;

			double charm = instrument.charm;
			risk.cashCharm = multiplier * S0 * charm * netPosition;

			double veta = instrument.veta;
			risk.veta = multiplier * veta * netPosition;

			double rho = instrument.rho;
			risk.rho = multiplier * rho * netPosition;

			double color = instrument.color;
			risk.cashColor = multiplier * S0 * S0 / 100 * color * netPosition;

			double rho_hedgeVol = OptionPricingUtility::getRho(instrument, true);
			risk.rho_hedgeVol = multiplier * rho_hedgeVol * netPosition;
			double veta_hedgeVol = OptionPricingUtility::getVeta(instrument, true);
			risk.veta_hedgeVol = multiplier * veta_hedgeVol * netPosition;
			double charm_hedgeVol = OptionPricingUtility::getCharm(instrument, true);
			risk.cashCharm_hedgeVol = multiplier * S0 * charm_hedgeVol * netPosition;
			double vomma_hedgeVol = OptionPricingUtility::getVomma(instrument, true);
			risk.vomma_hedgeVol = multiplier * vomma_hedgeVol * netPosition;
			double vanna_hedgeVol = OptionPricingUtility::getVanna(instrument, true);
			risk.cashVanna_hedgeVol = multiplier * S0 * vanna_hedgeVol * netPosition;
			double theta_hedgeVol = OptionPricingUtility::getTheta(instrument, true);
			risk.theta_hedgeVol = multiplier * theta_hedgeVol * netPosition;
			double gamma_hedgeVol = OptionPricingUtility::getGamma(instrument, true);
			risk.skewCashGamma_hedgeVol = gamma_hedgeVol * S0 * S0 * multiplier / 100.0 * netPosition;
			double vega_hedgeVol = OptionPricingUtility::getVega(instrument, true);
			risk.vega_hedgeVol = multiplier * vega_hedgeVol * netPosition;
			double delta_hedgeVol = OptionPricingUtility::getDelta(instrument, true);
			risk.cashDelta_hedgeVol = multiplier * S0 * delta_hedgeVol * netPosition;
			double color_hedgeVol = OptionPricingUtility::getColor(instrument, true);
			risk.cashColor_hedgeVol = multiplier * S0 * S0 / 100 * color_hedgeVol * netPosition;

			risk.speed = multiplier * S0 * S0 / 100 * instrument.speed * S0 / 100 * netPosition;

			risk.slopeRisk = instrument.riskCurveSlopeDeriv * 0.01 * 100 * vega * multiplier * ((long)risk.longPosition - risk.shortPosition);

			// 适配dev新增
			risk.atmVolSensi = instrument.atmVolSensi * vega * instrument.instrumentMultiplier * netPosition;
			risk.skewSensi = instrument.skewVolSensi * vega *instrument.instrumentMultiplier * netPosition;
			risk.convexSensi = instrument.convexVolSensi * vega * instrument.instrumentMultiplier * netPosition;
			risk.pslopeSensi = instrument.pslopeVolSensi * vega * instrument.instrumentMultiplier * netPosition;
			risk.cslopeSensi = instrument.cslopeVolSensi * vega * instrument.instrumentMultiplier * netPosition;

			// 适配dev新增end
			
			if (instrument.pMarketData)
			{
				PriceType bid = instrument.pMarketData->bids[0]->price;
				PriceType ask = instrument.pMarketData->asks[0]->price;
				if (instrument.pMarketData->bids[0]->volume > 0 && instrument.pMarketData->asks[0]->volume > 0)
					risk.marketPrice = (bid + ask) / 2;
				else if (instrument.pMarketData->bids[0]->volume > 0)
					risk.marketPrice = bid;
				else if (instrument.pMarketData->asks[0]->volume > 0)
					risk.marketPrice = ask;
				else
					risk.marketPrice = instrument.theoreticalPrice;
			}
			else
			{
				risk.marketPrice = instrument.theoreticalPrice;
			}

			risk.theoreticalPrice = instrument.theoreticalPrice;
			risk.prevT = OptionPricingUtility::getT(instrument);
			uint64_t key = pair.first;

			// 日内持仓盈亏的计算
			if (_positionPreResetMap.find(key) != _positionPreResetMap.end())
			{
				auto& positionPreReset = _positionPreResetMap[key];
				risk.dayPositionResultTheoretical = (positionPreReset.longPosition - positionPreReset.shortPosition) * (risk.theoreticalPrice - positionPreReset.theoreticalPrice) * instrument.instrumentMultiplier;
			}
			else
			{
				risk.dayPositionResultTheoretical = 0;
			}
			// 日内持仓盈亏的计算 end

			if (_positionProResetMap.find(key) != _positionProResetMap.end())
			{
				auto& positionProReset = _positionProResetMap[key];

				// 日内交易盈亏的计算
				risk.dayTradeResultTheoretical = (positionProReset.longPosition * (risk.theoreticalPrice - positionProReset.averageBuyPrice) + positionProReset.shortPosition * (positionProReset.averageSellPrice - risk.theoreticalPrice)) * instrument.instrumentMultiplier;

				risk.deltaAfterReset = instrument.instrumentMultiplier * S0 * instrument.shadowDelta * (positionProReset.longPosition - positionProReset.shortPosition);

				risk.vegaAfterReset = instrument.instrumentMultiplier * vega * (positionProReset.longPosition - positionProReset.shortPosition);

				risk.slopeAfterReset = instrument.instrumentMultiplier * instrument.riskCurveSlopeDeriv * 0.01 * 100 * vega * (positionProReset.longPosition - positionProReset.shortPosition);

				risk.cashGammaAfterReset = instrument.instrumentMultiplier * gamma * S0 * S0 / 100 * (positionProReset.longPosition - positionProReset.shortPosition);

				risk.speedAfterReset = instrument.instrumentMultiplier * S0 * S0 / 100 * instrument.speed * S0 / 100 * (positionProReset.longPosition - positionProReset.shortPosition);
				// 日内交易盈亏的计算 end
			}
			else
			{
				risk.dayTradeResultTheoretical = 0;
				risk.deltaAfterReset = 0;
				risk.vegaAfterReset = 0;
				risk.slopeAfterReset = 0;
				risk.cashGammaAfterReset = 0;
				risk.speedAfterReset = 0;
			}

			// 总盈亏
			risk.theoreticalTradingPnL = min(risk.shortPosition, risk.longPosition)
				* (risk.averageSellPrice - risk.averageBuyPrice) * instrument.instrumentMultiplier
				+ (risk.longPosition - risk.shortPosition) * (risk.theoreticalPrice -
					(risk.longPosition > risk.shortPosition ? risk.averageBuyPrice : risk.averageSellPrice))
				* instrument.instrumentMultiplier;

			if (instrument.pExpiry)
			{
				// 日内交易盈亏的计算
				// 适配dev
				double basis = instrument.pExpiry->baseOffset;
				PriceType basePrice = instrument.pExpiry->theoreticalPrice - basis;
				risk.dayDeltaTradeResult = risk.deltaPositionChanged * basePrice * multiplier - risk.deltaInvestedChanged;
				risk.dayBasisTradeResult = (risk.basisPositionChanged * basis * multiplier - risk.basisInvestedChanged);
				// 适配dev end

				risk.dayVegaTradeResult = (risk.vegaPositionChanged * vol * multiplier - risk.vegaInvestedChanged) * 100;
				
				risk.prevBasis = basis;

				risk.dayResidualTradeResult = risk.dayTradeResultTheoretical - risk.daySpreadResult - risk.dayDeltaTradeResult - risk.dayVegaTradeResult - risk.dayBasisTradeResult - risk.dayPenaltyResult;
				// 日内交易盈亏的计算 end

				// 日内持仓盈亏的计算
				if (risk.basePriceAtReset != 0)
				{
					auto dSRate = (S0 - risk.basePriceAtReset) / risk.basePriceAtReset;

					risk.dayBasisPositionResult = risk.deltaAtReset * (risk.prevBasis - risk.basisAtReset) / risk.basePriceAtReset;

					risk.dayDeltaPositionResult = risk.deltaAtReset * dSRate - risk.dayBasisPositionResult;

					risk.dayGammaPositionResult = 0.5 * risk.gammaAtReset * dSRate * dSRate * 100;
				}
				else
				{
					risk.dayDeltaPositionResult = 0;
					risk.dayBasisPositionResult = 0;
					risk.dayGammaPositionResult = 0;
				}

				risk.dayThetaPositionResult = -risk.thetaAtReset * (risk.prevT - risk.timeToExpiryAtReset) / TimeService::getInstance().daysToT(1);
				
				risk.dayVegaPositionResult = risk.vegaAtReset * (risk.theoreticalVolatility - risk.volatilityAtReset) * 100;

				risk.dayResidualPositionResult = risk.dayPositionResultTheoretical - risk.dayDeltaPositionResult - risk.dayBasisPositionResult - risk.dayGammaPositionResult - risk.dayThetaPositionResult - risk.dayVegaPositionResult;
				// 日内持仓盈亏的计算 end
			}

			{
				unique_lock<mutex> lck(_riskSubscriberMutex);
				for (auto pRiskListener : _pRiskListeners)
				{
					if (pRiskListener)
						pRiskListener->onRisk(risk);
				}
			}
			if (doPublish || _positionRefreshFlagMap[key])
			{
				_positionRefreshFlagMap[key] = false;

				auto riskMessage = messagePack.add_risk();
				toMessage(risk, riskMessage);

				if (instrument.tradingStatus == InstrumentTradingStatus::Trading && instrument.instrumentType == InstrumentType::Futures)
				{
		            pushMsgForPersist(_logger, risk, "risk", __FILE__, __LINE__, getNowTimeNs(), true);
				}
			}
		}
		catch (InternalErrorCode e)
		{
			switch (e)
			{
			case OPTION_PRICING_FIND_BASE_FAILURE:
				LOG4CPLUS_DEBUG(_logger, "准备给instrument[" << toString(instrument) << "]处理risk[" << toString(risk)
					<< "]时出错！Base not found！跳过此合约！");
				break;
			default:
				LOG4CPLUS_ERROR(_logger, "未知错误！");
				break;
			}
		}
	}
	if (messagePack.risk_size() != 0)
	{
		publish(messagePack);
	}
}

void RiskService::refreshRiskMapFuture()
{
	bool doPublish = isPublishDue();
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

	RiskMessagePack messagePack;
	unique_lock<mutex> lck(_riskMapMutex);
	for (auto& pair : _riskMap)
	{
		Risk& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
			continue;
		}
		Instrument& instrument = instruments[instrumentIndex];

		try
		{
			auto multiplier = instrument.instrumentMultiplier;

			risk.theoreticalPrice = instrument.suggestedMidPrice;
			double basis = NAN;
			if (instrument.pExpiry)
			{
				basis = instrument.pExpiry->baseOffset;
			}

			double basePrice = risk.theoreticalPrice - basis;

			risk.theoreticalBasePrice = basePrice;

			long netPosition = (long)risk.longPosition - risk.shortPosition;

			risk.cashDelta = multiplier * basePrice * instrument.delta * netPosition;

			uint64_t key = pair.first;

			// step1 日内持仓盈亏的计算
			if (_positionPreResetMap.find(key) != _positionPreResetMap.end())
			{
				auto& positionPreReset = _positionPreResetMap[key];
				risk.dayPositionResultTheoretical = 
					(positionPreReset.longPosition - positionPreReset.shortPosition) *
					(risk.theoreticalPrice - positionPreReset.theoreticalPrice) *
					multiplier;
			}
			else
			{
				risk.dayPositionResultTheoretical = 0;
			}
			// step1 日内持仓盈亏的计算 end

			// step1.1 日内持仓盈亏分解
			if (risk.basePriceAtReset != 0)
			{
				auto dSRate = (basePrice - risk.basePriceAtReset) / risk.basePriceAtReset;

				risk.dayBasisPositionResult = risk.deltaAtReset * (risk.prevBasis - risk.basisAtReset) / risk.basePriceAtReset;

				risk.dayDeltaPositionResult = risk.deltaAtReset * dSRate;
			}
			else
			{
				risk.dayDeltaPositionResult = 0;
				risk.dayBasisPositionResult = 0;
			}

			risk.dayResidualPositionResult = risk.dayPositionResultTheoretical - risk.dayDeltaPositionResult - risk.dayBasisPositionResult;
			// step1.1 日内持仓盈亏分解 end

			// step2 日内交易盈亏的计算
			if (_positionProResetMap.find(key) != _positionProResetMap.end())
			{
				auto& positionProReset = _positionProResetMap[key];

				risk.dayTradeResultTheoretical = ((double)positionProReset.longPosition * (risk.theoreticalPrice - positionProReset.averageBuyPrice) + (double)positionProReset.shortPosition * (positionProReset.averageSellPrice - risk.theoreticalPrice)) * (double)multiplier;

				risk.deltaAfterReset = multiplier * basePrice * instrument.delta * (positionProReset.longPosition - positionProReset.shortPosition);
			}
			else
			{
				risk.dayTradeResultTheoretical = 0;
				risk.deltaAfterReset = 0;
			}
			// step2 日内交易盈亏的计算 end

			
			// stpe 2.1 日内交易盈亏分解
			{
				risk.dayDeltaTradeResult = risk.deltaPositionChanged * basePrice * multiplier - risk.deltaInvestedChanged;

				risk.dayBasisTradeResult = (risk.basisPositionChanged * basis * multiplier - risk.basisInvestedChanged);
				
				risk.prevBasis = basis;

				risk.dayResidualTradeResult = risk.dayTradeResultTheoretical - risk.daySpreadResult - risk.dayDeltaTradeResult - risk.dayBasisTradeResult;

				}

			// step 2.1 日内交易盈亏分解 end

			// step3 总盈亏
			risk.theoreticalTradingPnL = min(risk.shortPosition, risk.longPosition)
				* (risk.averageSellPrice - risk.averageBuyPrice) * multiplier
				+ (risk.longPosition - risk.shortPosition) * (risk.theoreticalPrice -
					(risk.longPosition > risk.shortPosition ? risk.averageBuyPrice : risk.averageSellPrice))
				* multiplier;
			// step3 总盈亏 end

			{
				unique_lock<mutex> lck(_riskSubscriberMutex);
				for (auto pRiskListener : _pRiskListeners)
				{
					if (pRiskListener)
						pRiskListener->onRisk(risk);
				}
			}
			if (doPublish || _positionRefreshFlagMap[key])
			{
				_positionRefreshFlagMap[key] = false;

				auto riskMessage = messagePack.add_risk();
				toMessage(risk, riskMessage);

				if (instrument.tradingStatus == InstrumentTradingStatus::Trading && instrument.instrumentType == InstrumentType::Futures)
				{
		            pushMsgForPersist(_logger, risk, "risk", __FILE__, __LINE__, getNowTimeNs(), true);
				}
			}
		}
		catch (const exception& e)
		{
			LOG4CPLUS_ERROR(_logger, "风险计算出错！原因：" << e.what() << "，下次再计算!");
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger, "风险计算出错！下次再计算!");
		}
	}

	if (messagePack.risk_size() != 0)
	{
		publish(messagePack);
	}
}

void RiskService::updateNeutralPnl()
{
	bool positionNeutralFlag = true;
	double positionNeutralTotalPnl = 0;
	for (auto& pair : _riskMap)
	{
		auto& risk = pair.second;
		if (risk.longPosition == risk.shortPosition)
		{
			//LOG4CPLUS_DEBUG(_logger, "仓位平: instrumentId=" << risk.instrumentId << ", longPos=" << risk.longPosition << ", shortPos=" << risk.shortPosition);
			positionNeutralTotalPnl += risk.theoreticalTradingPnL;
		}
		else
		{
			//LOG4CPLUS_DEBUG(_logger, "仓位不平: instrumentId=" << risk.instrumentId << ", longPos=" << risk.longPosition << ", shortPos=" << risk.shortPosition);
			positionNeutralFlag = false;
			break;
		}
	}

	if (positionNeutralFlag)
	{
		_positionNeutralTotalPnlInitialFlag = true;
		_positionNeutralTotalPnl = positionNeutralTotalPnl;
	}
}

// 计算持仓盈亏
void RiskService::updatePositionPnl()
{
    double floatingPnl = 0;
    // 累加今仓浮盈
    for (auto& pair : _riskMap)
    {
        auto& risk = pair.second;
        if (!isnan(risk.dayTradeResultTheoretical))
        {
            floatingPnl += risk.dayTradeResultTheoretical;
	        //LOG4CPLUS_INFO(_logger, "floatingPnl:" << floatingPnl << " key:" << pair.first << " dayTradeResultTheoretical:" << risk.dayTradeResultTheoretical);
        }
    }

    // 累加昨仓浮盈
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
    for (int i = 0; i < instrumentSize; i++)
    {
        auto& instrument = instruments[i];
	    //LOG4CPLUS_INFO(_logger, "insid:" << instrument.instrumentId << " preLongPosition:" << instrument.preLongPosition << " preShortPosition:" << instrument.preShortPosition << " theoreticalPrice:" << instrument.theoreticalPrice << " presettlePrice:" << instrument.presettlePrice);
        if (instrument.preLongPosition > 0 && !isnan(instrument.theoreticalPrice) && !isnan(instrument.presettlePrice))
        {
            floatingPnl += instrument.preLongPosition * (instrument.theoreticalPrice - instrument.presettlePrice);
            /*
	        LOG4CPLUS_INFO(_logger, "floatingPnl:" << floatingPnl << " instrument:" << instrument.instrumentId
                    << " preLongPosition:" << instrument.preLongPosition << " presettlePrice:" << instrument.presettlePrice
                    << " theoreticalPrice:" << instrument.theoreticalPrice);
            */
        }
        if (instrument.preShortPosition > 0 && !isnan(instrument.theoreticalPrice) && !isnan(instrument.presettlePrice))
        {
            floatingPnl += instrument.preShortPosition * (instrument.presettlePrice - instrument.theoreticalPrice);
            /*
	        LOG4CPLUS_INFO(_logger, "floatingPnl:" << floatingPnl << " instrument:" << instrument.instrumentId
                    << " preShortPosition:" << instrument.preShortPosition << " presettlePrice:" << instrument.presettlePrice
                    << " theoreticalPrice:" << instrument.theoreticalPrice);
            */
        }
    }
    _totalFloatingPnl = floatingPnl;
	//LOG4CPLUS_INFO(_logger, "_totalFloatingPnl:" << _totalFloatingPnl);
}

// 注意调用线程可能需要sleep等待
bool RiskService::insertToDatabaseProReset(const PositionRecord& positionRecord_)
{
	try
	{
		bool flag = false;
		int tries = 0;
		while (flag == false && tries++ < MAX_QUERY_RETRIES)
		{
			flag = DatabaseManager::getInstance().upsertPositionProReset(positionRecord_);
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		if (flag == false) LOG4CPLUS_ERROR(_logger, "positionRecord[" << toString(positionRecord_) << "]插入重置后持仓表失败！超过最大重试次数！");
		return flag;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储重置后持仓[" << toString(positionRecord_) << "]失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储重置后持仓[" << toString(positionRecord_) << "]失败！");
	}
	return false;
}
void RiskService::updateToDatabasePreReset(PositionRecord& positionRecord_)
{
	auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
	STRCPY(positionRecord_.updateTime, dateTimeString.c_str());
	try
	{
		if (DatabaseManager::getInstance().syncUpsertPositionPreReset(positionRecord_) == false)
		{
			LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord_) << "]失败！");
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "存储重置前持仓[" << toString(positionRecord_) << "]成功！");
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord_) << "]失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord_) << "]失败！");
	}
}

void RiskService::saveAllToDatabasePreReset()
{
	auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
	for (auto& pair : _positionPreResetMap)
	{
		auto& positionRecord = pair.second;
		STRCPY(positionRecord.updateTime, dateTimeString.c_str());
		try
		{
			if (DatabaseManager::getInstance().syncUpsertPositionPreReset(positionRecord) == false)
			{
				LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord) << "]失败！");
			}
			else
			{
				LOG4CPLUS_INFO(_logger, "存储重置前持仓[" << toString(positionRecord) << "]成功！");
			}
		}
		catch (const exception& e)
		{
			LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord) << "]失败！原因：" << e.what());
		}
		catch (...)
		{
			LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord) << "]失败！");
		}
	}
}

void RiskService::deleteDatabaseProReset()
{
	try
	{
		if (DatabaseManager::getInstance().deletePositionProReset() == false)
		{
			LOG4CPLUS_ERROR(_logger, "清空重置后持仓失败！");
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "清空重置后持仓成功！");
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "清空重置后持仓失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "清空重置后持仓失败！原因：无");
	}
}

bool RiskService::adjustPortfolio(PortfolioAdjust portfolioAdjust_)
{
	try
	{
		return _portfolioAdjustRequestQueue.enqueue(portfolioAdjust_);
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "组合调整出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "组合调整出错！");
	}
	return false;
}


inline int RiskService::getPnlResetDay()
{
	auto time = chrono::system_clock::to_time_t(chrono::system_clock::now() + 8h);
	tm ret;
	localtime_r(&time, &ret);
	//LOG4CPLUS_DEBUG(_logger, "getPnlResetDay: hour=" << ret.tm_hour << ", min=" << ret.tm_min << ", sec=" << ret.tm_sec);
	return ((ret.tm_year + 1900) * 100 + ret.tm_mon + 1) * 100 + ret.tm_mday;
}
