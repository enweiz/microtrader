#include <cstring>
#include <log4cplus/loggingmacros.h>
#include "datatypes.h"
#include "RiskService.h"
#include "InstrumentManager.h"
#include "PortfolioManager.h"
#include "DatabaseManager.h"
#include "OptionPricingUtility.h"
#include <limits>
#include <chrono>
#include <atomic>
#include <sstream>
#include <iomanip>

using namespace std;

RiskService::RiskService() : _isThreadRunning(false)
{
    setupMessageProcessor();
    _logger = log4cplus::Logger::getInstance( stringToTString("RiskService"));
}

RiskService::~RiskService()
{
    stop();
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
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "风险计算服务启动失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "风险计算服务启动失败！");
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
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "风险计算服务停止失败！原因：" << e.what());
    }
    catch(...)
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
        while (flag == false && tries++ < MAX_QUERY_RETRIES)
        {
            flag = DatabaseManager::getInstance().upsertRisk(risk_);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (flag == false) LOG4CPLUS_ERROR(_logger, "risk[" << toString(risk_) << "]插入风险表失败！超过最大重试次数！");
        return flag;
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！");
    }
    return false;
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
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储重置后持仓[" << toString(positionRecord_) << "]失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "异步存储重置后持仓[" << toString(positionRecord_) << "]失败！");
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
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "异步存储风险值[" << toString(risk_) << "]失败！");
    }
    return false;
}

void RiskService::saveAllToDatabase()
{
    try
    {
        auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
        for(auto &pair : _riskMap)
        {
            auto &risk = pair.second;
            STRCPY(risk.resetTime,dateTimeString.c_str());
            try
            {
                if (DatabaseManager::getInstance().syncInsertOldRisk(risk) == false)
                {
                    LOG4CPLUS_ERROR(_logger, "存储风险值[" << toString(risk) << "]失败！");
                }
                else
                {
                    LOG4CPLUS_INFO(_logger, "存储风险值[" << toString(risk) << "]成功！");
                }
            }
            catch(const exception &e)
            {
                LOG4CPLUS_ERROR(_logger, "存储风险值[" << toString(risk) << "]失败！原因：" << e.what());
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "存储风险值[" << toString(risk) << "]失败！");
            }
        }
    }
    catch (const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "存储所有风险值失败！原因：" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "存储所有风险值失败！原因：无");
    }
}

void RiskService::saveAllToDatabasePreReset()
{
	try
	{
		auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
		for (auto &pair : _positionPreResetMap)
		{
			auto &positionRecord = pair.second;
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
			catch (const exception &e)
			{
				LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord) << "]失败！原因：" << e.what());
			}
			catch (...)
			{
				LOG4CPLUS_ERROR(_logger, "存储重置前持仓[" << toString(positionRecord) << "]失败！");
			}
		}
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "存储所有重置前持仓失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "存储所有重置前持仓失败！原因：无");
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
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "清空重置后持仓失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "清空重置后持仓失败！原因：无");
	}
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
			if (instruments[index].instrumentType == InstrumentType::Consolidate) continue;

			uint64_t key = getRiskMapKey(risk.portfolioId, risk.exchangeId, index);
			_positionRefreshFlagMap[key] = true;
			if (_riskMap.find(key) == _riskMap.end())
			{
				_riskMap[key] = risk;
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
		for (auto &pair : _riskMap)
		{
			LOG4CPLUS_INFO(_logger, "风险#" << (++num) << ":" << toString(pair.second));
		}
		if (risks.empty()) return;

		auto resetTime = risks[0].resetTime;
		auto oldRisks = DatabaseManager::getInstance().queryOldRisks(resetTime);
		for (Risk& risk : oldRisks)
		{
			uint64_t key = getRiskMapKey(risk.portfolioId, risk.exchangeId, hashInstrumentId(risk.instrumentId));
			if (_oldRiskMap.find(key) == _oldRiskMap.end())
			{
				_oldRiskMap[key] = risk;
			}
			else
			{
				if (risk.updateTime > _oldRiskMap[key].updateTime)
				{
					_oldRiskMap[key] = risk;
				}
			}
        
		}
		LOG4CPLUS_INFO(_logger, "共加载" << _oldRiskMap.size() << "条历史风险记录！");
		num = 0;
		for (auto &pair : _oldRiskMap)
		{
			LOG4CPLUS_INFO(_logger, "历史风险#" << (++num) << ":" << toString(pair.second));
		}

		auto positionsPreReset = DatabaseManager::getInstance().queryAllPositionsPreReset();
		for (auto& positionRecord : positionsPreReset)
		{
			auto key = getRiskMapKey(positionRecord.portfolioId, positionRecord.exchangeId, hashInstrumentId(positionRecord.instrumentId));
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
		for (auto &pair : _positionPreResetMap)
		{
			LOG4CPLUS_INFO(_logger, "重置前持仓#" << (++num) << ":" << toString(pair.second));
		}

		auto positionsProReset = DatabaseManager::getInstance().queryAllPositionsProReset();
		for (auto& positionRecord : positionsProReset)
		{
			auto key = getRiskMapKey(positionRecord.portfolioId, positionRecord.exchangeId, hashInstrumentId(positionRecord.instrumentId));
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
		for (auto &pair : _positionProResetMap)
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
				strcpy(positionRecord.instrumentId, risk.instrumentId);
				positionRecord.longPosition = risk.longPosition;
				positionRecord.shortPosition = risk.shortPosition;
				positionRecord.averageBuyPrice = risk.averageBuyPrice;
				positionRecord.averageSellPrice = risk.averageSellPrice;
				strcpy(positionRecord.updateTime, dateTimeString.c_str());
				positionRecord.theoreticalPrice = risk.theoreticalPrice;
				_positionProResetMap[key] = positionRecord;
				bool flag = insertToDatabaseProReset(positionRecord);
				if (flag == false)
				{
					//TODO: SEND OUT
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
					auto prePosition = _positionPreResetMap[key];
					if (risk.longPosition != prePosition.longPosition || risk.shortPosition != prePosition.shortPosition)
					{
						LOG4CPLUS_INFO(_logger, "持仓不一致:risk=" << toString(risk) << ", prePos=" << toString(prePosition) << ", proPos=None");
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
    catch (exception const & e)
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

bool RiskService::updatePosition(int longToUpdate_, int shortToUpdate_, double longPrice_, double shortPrice_, int portfolioId_,
    int instrumentIndex_, ExchangeId exchangeId_)
{
    Risk risk;
    try
    {
        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        if (instrumentIndex_ >= instrumentsSize || instrumentIndex_ < 0)
        {
            LOG4CPLUS_ERROR(_logger, "更新风险失败, InstrumentIndex(" << instrumentIndex_ << ")超出范围.");
            return false;
        }
		auto& instrument = instruments[instrumentIndex_];
        int minTickMultiplier = instrument.minTickMultiplier;
        // HACK! HACK! HACK! 这里的risk不是最终要更新成的risk，而只是用于包含需要更新的信息
        // 之所以不在这里就将risk构造成最终需要的risk，而只是将更新信息保存是因为对于risk update，
        // 需要用到旧的risk里的价格，这就需要取_riskMap[key]，但是很可能_riskMap[key]中的risk还有要处理的更新，所以里面的持仓是不对的
        risk.portfolioId = portfolioId_;
        risk.exchangeId = exchangeId_;
        STRCPY(risk.instrumentId, instrument.instrumentId);
        risk.longPosition = longToUpdate_;
        risk.shortPosition = shortToUpdate_;
        risk.intradayLongPosition = longToUpdate_;
        risk.intradayShortPosition = shortToUpdate_;
        risk.averageBuyPrice = longPrice_ / minTickMultiplier;
        risk.averageSellPrice = shortPrice_ / minTickMultiplier;
        LOG4CPLUS_INFO(_logger, "[long,short]=[" << longToUpdate_ << "," << shortToUpdate_ << "] -->"
            << "portfolioId[" << portfolioId_ << "],instrumentId[" << instrument.instrumentId << "],exchange[" << exchangeId_ << "]已更新！");
        return _riskRequestQueue.enqueue(risk);
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "风险持仓更新出错！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "风险持仓更新出错！");
    }
    return false;
}

bool RiskService::adjustPortfolio(PortfolioAdjust portfolioAdjust_)
{
	try
	{
		return _portfolioAdjustRequestQueue.enqueue(portfolioAdjust_);
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "组合调整出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "组合调整出错！");
	}
	return false;
}

bool RiskService::isPublishDue()
{
    /*static size_t lastTime = 0;
    size_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();*/
	auto nowTime = chrono::steady_clock::now();
    if (chrono::duration_cast<chrono::milliseconds>(nowTime - _lastPublishTime).count() >= _publishInterval)
    {
		_lastPublishTime = nowTime;
        return true;
    }
    else
    {
        //this_thread::sleep_for(chrono::milliseconds(lastTime + _publishInterval - now));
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
        // this_thread::sleep_for(chrono::milliseconds(lastTime + _timerIntervalInMilliseconds - now));
        return false;
    }
}

void RiskService::run()
{
    while (_isThreadRunning)
    {
        try
        {
			PortfolioAdjust adjust;
			while (_portfolioAdjustRequestQueue.try_dequeue(adjust))
			{
				int index = hashInstrumentId(adjust.instrumentId);
				uint64_t originKey = getRiskMapKey(adjust.originPortfolioId, adjust.exchangeId, index);
				uint64_t targetKey = getRiskMapKey(adjust.targetPortfolioId, adjust.exchangeId, index);
				if (_riskMap.find(originKey) == _riskMap.end())
				{
					LOG4CPLUS_INFO(_logger, "组合调整原组合持仓不存在: PortfolioAdjust[" << toString(adjust) << "], Risk key:" << originKey);
					continue;
				}
				else
				{
					unique_lock<mutex> lck(_riskMapMutex);
					Risk& originRisk = _riskMap[originKey];

					if (_riskMap.find(targetKey) == _riskMap.end())
					{
						Risk targetRisk;
						targetRisk.portfolioId = adjust.targetPortfolioId;
						targetRisk.exchangeId = adjust.exchangeId;
						STRCPY(targetRisk.instrumentId, adjust.instrumentId.c_str());
						
						int newLongPosition = min(originRisk.longPosition.load(), adjust.newTargetLongPosition);
						int newShortPosition = min(originRisk.shortPosition.load(), adjust.newTargetShortPosition);
						targetRisk.longPosition = newLongPosition;
						targetRisk.shortPosition = newShortPosition;
						targetRisk.intradayLongPosition = newLongPosition;
						targetRisk.intradayShortPosition = newShortPosition;
						targetRisk.averageBuyPrice = originRisk.averageBuyPrice;
						targetRisk.averageSellPrice = originRisk.averageSellPrice;
						
						if (_riskRequestQueue.enqueue(targetRisk))
						{
							Risk originChangeRisk;
							originChangeRisk.portfolioId = adjust.originPortfolioId;
							originChangeRisk.exchangeId = adjust.exchangeId;
							STRCPY(originChangeRisk.instrumentId, adjust.instrumentId.c_str());
							originChangeRisk.longPosition = -newLongPosition;
							originChangeRisk.shortPosition = -newShortPosition;
							originChangeRisk.intradayLongPosition = -newLongPosition;
							originChangeRisk.intradayShortPosition = -newShortPosition;
							originChangeRisk.averageBuyPrice = originRisk.averageBuyPrice;
							originChangeRisk.averageSellPrice = originRisk.averageSellPrice;

							_riskRequestQueue.enqueue(originChangeRisk);
						}
					}
					else
					{
						Risk& targetRisk = _riskMap[targetKey];

						int newLongPosition = max(min(originRisk.longPosition.load() + targetRisk.longPosition.load(), adjust.newTargetLongPosition), targetRisk.longPosition.load());
						int newShortPosition = max(min(originRisk.shortPosition.load() + targetRisk.shortPosition.load(), adjust.newTargetShortPosition), targetRisk.shortPosition.load());

						Risk targetChangeRisk;
						targetChangeRisk.portfolioId = adjust.targetPortfolioId;
						targetChangeRisk.exchangeId = adjust.exchangeId;
						STRCPY(targetChangeRisk.instrumentId, adjust.instrumentId.c_str());
						targetChangeRisk.longPosition = newLongPosition - targetRisk.longPosition;
						targetChangeRisk.shortPosition = newShortPosition - targetRisk.shortPosition;
						targetChangeRisk.intradayLongPosition = newLongPosition - targetRisk.intradayLongPosition;
						targetChangeRisk.intradayShortPosition = newShortPosition - targetRisk.intradayShortPosition;
						targetChangeRisk.averageBuyPrice = originRisk.averageBuyPrice;
						targetChangeRisk.averageSellPrice = originRisk.averageSellPrice;

						Risk originChangeRisk;
						originChangeRisk.portfolioId = adjust.originPortfolioId;
						originChangeRisk.exchangeId = adjust.exchangeId;
						STRCPY(originChangeRisk.instrumentId, adjust.instrumentId.c_str());
						originChangeRisk.longPosition = -targetChangeRisk.longPosition;
						originChangeRisk.shortPosition = -targetChangeRisk.shortPosition;
						originChangeRisk.intradayLongPosition = -targetChangeRisk.intradayLongPosition;
						originChangeRisk.intradayShortPosition = -targetChangeRisk.intradayShortPosition;
						originChangeRisk.averageBuyPrice = targetChangeRisk.averageBuyPrice;
						originChangeRisk.averageSellPrice = targetChangeRisk.averageSellPrice;

						_riskRequestQueue.enqueue(originChangeRisk);
						_riskRequestQueue.enqueue(targetChangeRisk);
					}
				}
			}

            Risk risk;
            while (_riskRequestQueue.try_dequeue(risk))
            {
                int index = hashInstrumentId(risk.instrumentId);
                uint64_t key = getRiskMapKey(risk.portfolioId, risk.exchangeId, index);
                if (_riskMap.find(key) == _riskMap.end())
                {
                    unique_lock<mutex> lck(_riskMapMutex);
                    _riskMap[key] = risk;
                    lck.unlock();
					_positionRefreshFlagMap[key] = true;
                    LOG4CPLUS_INFO(_logger, "内存风险已插入:" << toString(risk) << ", Risk key:" << key);
                    bool flag = insertToDatabase(risk);
                    if (flag == false)
                    {
                        //TODO: SEND OUT
                        LOG4CPLUS_ERROR(_logger, "插入至数据库失败！");
                    }
                    else
                    {
                        LOG4CPLUS_INFO(_logger, "插入至数据库成功！");
                    }
                }
                else
                {
                    unique_lock<mutex> lck(_riskMapMutex);
                    Risk& oldRisk = _riskMap[key];
                    if (risk.longPosition != 0 && risk.longPosition + oldRisk.intradayLongPosition != 0)
                    {
                        oldRisk.averageBuyPrice = (risk.averageBuyPrice * risk.longPosition + oldRisk.averageBuyPrice
                            * oldRisk.intradayLongPosition) / (risk.longPosition + oldRisk.intradayLongPosition);
                    }
                    if (risk.shortPosition != 0 && risk.shortPosition + oldRisk.intradayShortPosition != 0)
                    {
                        oldRisk.averageSellPrice = (risk.averageSellPrice * risk.shortPosition + oldRisk.averageSellPrice
                            * oldRisk.intradayShortPosition) / (risk.shortPosition + oldRisk.intradayShortPosition);
                    }
					_positionRefreshFlagMap[key] = true;
                    oldRisk.longPosition += risk.longPosition;
                    oldRisk.shortPosition += risk.shortPosition;
                    oldRisk.intradayLongPosition += risk.longPosition;
                    oldRisk.intradayShortPosition += risk.shortPosition;
                    lck.unlock();
                    LOG4CPLUS_INFO(_logger, "内存风险已更新:" << toString(oldRisk) << ", Risk key:" << key);
                    bool flag = updateToDatabase(oldRisk);
                    if (flag == false)
                    {
                        //TODO: SEND OUT
                        LOG4CPLUS_ERROR(_logger, "更新至数据库失败！");
                    }
                    else
                    {
                        LOG4CPLUS_INFO(_logger, "更新至数据库成功！");
                    }
                }

				if (_positionProResetMap.find(key) == _positionProResetMap.end())
				{
					PositionRecord positionRecord;
					positionRecord.portfolioId = risk.portfolioId;
					strcpy(positionRecord.instrumentId, risk.instrumentId);
					positionRecord.exchangeId = risk.exchangeId;
					positionRecord.longPosition = risk.longPosition;
					positionRecord.shortPosition = risk.shortPosition;
					positionRecord.averageBuyPrice = risk.averageBuyPrice;
					positionRecord.averageSellPrice = risk.averageSellPrice;
					auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
					strcpy(positionRecord.updateTime, dateTimeString.c_str());
					unique_lock<mutex> lck(_positionProResetMapMutex);
					_positionProResetMap[key] = positionRecord;
					lck.unlock();
					LOG4CPLUS_INFO(_logger, "内存重置后持仓已插入:" << toString(positionRecord) << ", Position key:" << key);
					bool flag = insertToDatabaseProReset(positionRecord);
					if (flag == false)
					{
						//TODO: SEND OUT
						LOG4CPLUS_ERROR(_logger, "插入至重置后持仓数据库失败！");
					}
					else
					{
						LOG4CPLUS_INFO(_logger, "插入至重置后持仓数据库成功！");
					}
				}
				else
				{
					unique_lock<mutex> lck(_positionProResetMapMutex);
					auto& positionRecord = _positionProResetMap[key];
					if (risk.longPosition > 0)
					{
						positionRecord.averageBuyPrice = (risk.averageBuyPrice * risk.longPosition + positionRecord.averageBuyPrice
							* positionRecord.longPosition) / (risk.longPosition + positionRecord.longPosition);
					}
					if (risk.shortPosition > 0)
					{
						positionRecord.averageSellPrice = (risk.averageSellPrice * risk.shortPosition + positionRecord.averageSellPrice
							* positionRecord.shortPosition) / (risk.shortPosition + positionRecord.shortPosition);
					}
					positionRecord.longPosition += risk.longPosition;
					positionRecord.shortPosition += risk.shortPosition;
					auto dateTimeString = getDateTimeString(std::chrono::system_clock::now());
					strcpy(positionRecord.updateTime, dateTimeString.c_str());
					lck.unlock();
					LOG4CPLUS_INFO(_logger, "内存重置后持仓已更新:" << toString(positionRecord) << ", Position key:" << key);
					bool flag = insertToDatabaseProReset(positionRecord);
					if (flag == false)
					{
						//TODO: SEND OUT
						LOG4CPLUS_ERROR(_logger, "更新至重置后持仓数据库失败！");
					}
					else
					{
						LOG4CPLUS_INFO(_logger, "更新至重置后持仓数据库成功！");
					}
				}
            }
            unique_ptr<Message> message(_consumer->receiveNoWait());
            if (message)
            {
                onMessage(message.get());
            }
            if (isRecalcDue())
            {
                bool doPublish = isPublishDue();
                if (doPublish) LOG4CPLUS_DEBUG(_logger, "************PUBLISH***********");
                if (!InstrumentManager::getInstance().isReady())
                {
                    LOG4CPLUS_ERROR(_logger, "Instrument Manager未就绪！下次再计算!");
                }
                else
                {
                    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
                    int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
                    for (int j = 0; j < instrumentsSize; j++)
                    {
                        Instrument& instrument = instruments[j];
						try
						{
							if (instrument.pCurve)
							{
								double delta = OptionPricingUtility::getDelta(instrument);
								instrument.skewCashDelta = (int64_t)(delta * DOUBLE_MULTIPLIER);
								double vega = OptionPricingUtility::getVega(instrument);
								instrument.vega = (int64_t)(vega * DOUBLE_MULTIPLIER);
								double gamma = OptionPricingUtility::getGamma(instrument);
								instrument.skewCashGamma = (int64_t)(gamma * DOUBLE_MULTIPLIER);
								double theta = OptionPricingUtility::getTheta(instrument);
								instrument.theta = (int64_t)(theta * DOUBLE_MULTIPLIER);
								//LOG4CPLUS_DEBUG(_logger, "合约风险已计算:"
								//	<< "  instrumentId=" << instrument.instrumentId
								//	<< ", delta=" << delta
								//	<< ", vega=" << vega
								//	<< ", gamma=" << gamma
								//	<< ", theta=" << theta);
								//LOG4CPLUS_DEBUG(_logger, "合约风险已计算:"
								//	<< "  instrumentId=" << instrument.instrumentId
								//	<< ", skewcashdelta=" << instrument.skewCashDelta
								//	<< ", vega=" << instrument.vega
								//	<< ", skewcashgamma=" << instrument.skewCashGamma
								//	<< ", theta=" << instrument.theta);
							}
							else if (instrument.instrumentType == InstrumentType::Futures)
							{
								double delta = OptionPricingUtility::getDelta(instrument);
								instrument.skewCashDelta = (int64_t)(delta * DOUBLE_MULTIPLIER);
								double vega = OptionPricingUtility::getVega(instrument);
								instrument.vega = (int64_t)(vega * DOUBLE_MULTIPLIER);
								double gamma = OptionPricingUtility::getGamma(instrument);
								instrument.skewCashGamma = (int64_t)(gamma * DOUBLE_MULTIPLIER);
								double theta = OptionPricingUtility::getTheta(instrument);
								instrument.theta = (int64_t)(theta * DOUBLE_MULTIPLIER);
								double theoPrice = OptionPricingUtility::getTheoreticalPrice(instrument);
								instrument.theoreticalPrice = (unsigned int)(theoPrice * instrument.minTickMultiplier + 0.5);
								//LOG4CPLUS_DEBUG(_logger, "合约风险已计算:"
								//	<< "  instrumentId=" << instrument.instrumentId
								//	<< ", delta=" << delta
								//	<< ", vega=" << vega
								//	<< ", gamma=" << gamma
								//	<< ", theta=" << theta
								//	<< ", theoPrice=" << theoPrice);
								//LOG4CPLUS_DEBUG(_logger, "合约风险已计算:"
								//	<< "  instrumentId=" << instrument.instrumentId
								//	<< ", skewcashdelta=" << instrument.skewCashDelta
								//	<< ", vega=" << instrument.vega
								//	<< ", skewcashgamma=" << instrument.skewCashGamma
								//	<< ", theta=" << instrument.theta);
							}
						}
						catch (InternalErrorCode e)
						{
							switch (e)
							{
							case OPTION_PRICING_FIND_BASE_FAILURE:
								LOG4CPLUS_DEBUG(_logger, "准备给instrument[" << toString(instrument) << "]处理risk[" << toString(risk)
									<< "]时出错！Base not found！跳过此合约！");
								// 不可以一直加retries，因为会溢出，另外，risk service没有对retries的控制，加了没有用
								//instrument.retries++;
								break;
							default:
								LOG4CPLUS_ERROR(_logger, "未知错误！");
								break;
							}
						}
                    }
                    unique_lock<mutex> lck(_riskMapMutex);
                    for (auto &pair : _riskMap)
                    {
                        Risk& risk = pair.second;
                        auto instrumentIndex = hashInstrumentId(risk.instrumentId);
                        if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize )
                        {
                            continue;
                        }
                        Instrument& instrument = instruments[instrumentIndex];
                        try
                        {
                            double S0 = OptionPricingUtility::getNarrowS0(instrument);

                            double delta = OptionPricingUtility::getDelta(instrument);
                            risk.skewCashDelta = instrument.instrumentMultiplier * S0 * delta * ((long)risk.longPosition - risk.shortPosition);
                            instrument.skewCashDelta = (int)(delta * DOUBLE_MULTIPLIER);

                            double vega = OptionPricingUtility::getVega(instrument);
                            risk.vega = instrument.instrumentMultiplier * vega * ((long)risk.longPosition - risk.shortPosition);
                            instrument.vega = (int)(vega * DOUBLE_MULTIPLIER);

                            double gamma = OptionPricingUtility::getGamma(instrument);
                            risk.skewCashGamma = gamma * S0 * S0 * instrument.instrumentMultiplier / 100 * ((long)risk.longPosition - risk.shortPosition);
                            instrument.skewCashGamma = (int)(gamma * DOUBLE_MULTIPLIER);

                            double theta = OptionPricingUtility::getTheta(instrument);
                            risk.theta = instrument.instrumentMultiplier * theta * ((long)risk.longPosition - risk.shortPosition);
                            instrument.theta = (int)(theta * DOUBLE_MULTIPLIER);

                            uint64_t now = chrono::duration_cast<std::chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
                            instrument.lastRiskUpdateTime = now;
                            int bid = instrument.bid1PriceOnMarket;
                            int ask = instrument.ask1PriceOnMarket;
                            if (bid != UNINITIALIZED_INT && ask != UNINITIALIZED_INT)
                                risk.marketPrice = (double)(bid + ask) / instrument.minTickMultiplier / 2;
                            else if (bid != UNINITIALIZED_INT)
                                risk.marketPrice = bid;
                            else if (ask != UNINITIALIZED_INT)
                                risk.marketPrice = ask;
                            else
                                risk.marketPrice = 0;
                            risk.theoreticalBasePrice = S0;
                            risk.theoreticalPrice = OptionPricingUtility::getNarrowTheoreticalPrice(instrument);
                            uint64_t key = pair.first;
                            if (_oldRiskMap.find(key) != _oldRiskMap.end())
                            {
                                auto oldRisk = _oldRiskMap[key];
                                risk.marketPositionPnL = (risk.marketPrice - oldRisk.marketPrice) * (oldRisk.longPosition - oldRisk.shortPosition)
                                    * instrument.instrumentMultiplier;
                                risk.theoreticalPositionPnL = (risk.theoreticalPrice - oldRisk.theoreticalPrice) *
                                    (oldRisk.longPosition - oldRisk.shortPosition) * instrument.instrumentMultiplier;
                            }
                            else
                            {
                                risk.marketPositionPnL = 0;
                                risk.theoreticalPositionPnL = 0;
                            }
							if (_positionPreResetMap.find(key) != _positionPreResetMap.end())
							{
								auto& positionPreReset = _positionPreResetMap[key];
								risk.theoreticalBeforeResetPositionPnL = (positionPreReset.longPosition - positionPreReset.shortPosition) * (risk.theoreticalPrice - positionPreReset.theoreticalPrice)* instrument.instrumentMultiplier;
							}
							else
							{
								risk.theoreticalBeforeResetPositionPnL = 0;
							}
							if (_positionProResetMap.find(key) != _positionProResetMap.end())
							{
								auto& positionProReset = _positionProResetMap[key];
								risk.theoreticalAfterResetTradingPnL = (positionProReset.longPosition * (risk.theoreticalPrice - positionProReset.averageBuyPrice) + positionProReset.shortPosition*(positionProReset.averageSellPrice - risk.theoreticalPrice))* instrument.instrumentMultiplier;
							}
							else
							{
								risk.theoreticalAfterResetTradingPnL = 0;
							}
                            risk.marketTradingPnL = min(risk.intradayShortPosition, risk.intradayLongPosition)
                                * (risk.averageSellPrice - risk.averageBuyPrice) * instrument.instrumentMultiplier
                                + (risk.intradayLongPosition - risk.intradayShortPosition) * (risk.marketPrice -
                                (risk.intradayLongPosition > risk.intradayShortPosition ? risk.averageBuyPrice : risk.averageSellPrice))
                                * instrument.instrumentMultiplier;
                            risk.theoreticalTradingPnL = min(risk.intradayShortPosition, risk.intradayLongPosition)
                                * (risk.averageSellPrice - risk.averageBuyPrice) * instrument.instrumentMultiplier
                                + (risk.intradayLongPosition - risk.intradayShortPosition) * (risk.theoreticalPrice -
                                (risk.intradayLongPosition > risk.intradayShortPosition ? risk.averageBuyPrice : risk.averageSellPrice))
                                * instrument.instrumentMultiplier;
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
								publish(risk);
							}
                        }  
                        catch(InternalErrorCode e)
                        {
                            switch(e)
                            {
                                case OPTION_PRICING_FIND_BASE_FAILURE:
                                    LOG4CPLUS_DEBUG(_logger, "准备给instrument[" << toString(instrument) << "]处理risk[" << toString(risk)
                                        << "]时出错！Base not found！跳过此合约！");
                                    // 不可以一直加retries，因为会溢出，另外，risk service没有对retries的控制，加了没有用
                                    //instrument.retries++;
                                    break;  
                                default:
                                    LOG4CPLUS_ERROR(_logger, "未知错误！");
                                    break;  
                            }
                        }
                    }

					bool positionNeutralFlag = true;
					double positionNeutralTotalPnl = 0;
					for (auto &pair : _riskMap)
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
            }
        }
        catch(InternalErrorCode e)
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
        catch(const exception &e)
        {
            LOG4CPLUS_ERROR(_logger, "风险计算出错！原因：" << e.what() << "，下次再计算!");
        }
        catch(...)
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
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(RISK_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void RiskService::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
    case QUERY_ALL_RISKS:
        handleQueryAllRisksRequest(mapMessage);
        break;
	case UPDATE_POSITION:
		handleUpdatePositionRequest(mapMessage);
		break;
	case RESET_PNL:
		handleResetPnLRequest(mapMessage);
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
        for (auto const& pair : _riskMap)
        {
            auto risk = pair.second;            
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_RISKS);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
            toMapMessage(risk, message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Risks[" << toString(message.get()) << "]");
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_RISKS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send instruments snapshot:" << e.what());
    }
}

void RiskService::handleUpdatePositionRequest(MapMessage const* message_)
{
	auto updatepositions = message_->getString("updatepositions").c_str();
	stringstream ss;
	ss.str(updatepositions);
	string value;
	if (!ss) return;
	int count = 0;
	auto tt = chrono::system_clock::to_time_t(chrono::system_clock::now());
	struct tm* ptm = localtime(&tt);
	uint64_t dayHash = (ptm->tm_year * 370 + ptm->tm_mon * 32 + ptm->tm_yday) * 100;
	int secHash = (ptm->tm_hour * 3600 + ptm->tm_min * 60 + ptm->tm_sec) % 100;
	while (getline(ss, value, ';'))
	{
		stringstream datass;
		datass.str(value);
		Trade trade;
		string token;

		getline(datass, token, '|');
		trade.instrumentId = token;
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
		trade.tradedPrice = stoi(token);
		getline(datass, token, '|');
		trade.volumeTraded = stoi(token);
		getline(datass, token, '|');
		trade.openClose = static_cast<OpenClose>(stoi(token));
		
		trade.tradeId = dayHash + secHash + count++;
		strcpy(trade.comments, "Update");

		if (trade.longShort == LONG_)
			RiskService::getInstance().updatePosition(trade.volumeTraded, 0,
				trade.tradedPrice, 0, trade.portfolioId, hashInstrumentId(trade.instrumentId),
				trade.exchangeId);
		else
			RiskService::getInstance().updatePosition(0, trade.volumeTraded, 0,
				trade.tradedPrice, trade.portfolioId, hashInstrumentId(trade.instrumentId),
				trade.exchangeId);
		DatabaseManager::getInstance().insertTrade(trade);

		LOG4CPLUS_INFO(_logger, "Update Position Success[" << trade << "]");
	}
}

void RiskService::handleResetPnLRequest(MapMessage const* message_)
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
				positionRecordPreReset.averageBuyPrice = (positionRecordPreReset.averageBuyPrice*positionRecordPreReset.longPosition + positionRecordProReset.averageBuyPrice*positionRecordProReset.longPosition) / (positionRecordPreReset.longPosition + positionRecordProReset.longPosition);
			}
			if (positionRecordProReset.shortPosition > 0)
			{
				positionRecordPreReset.averageSellPrice = (positionRecordPreReset.averageSellPrice*positionRecordPreReset.shortPosition + positionRecordProReset.averageSellPrice*positionRecordProReset.shortPosition) / (positionRecordPreReset.shortPosition + positionRecordProReset.shortPosition);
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
	LOG4CPLUS_INFO(_logger, "Reset PnL Seccess");
}

void RiskService::publish(Risk const& risk_)
{
    unique_ptr<MapMessage> diffMessage(_session->createMapMessage());
    diffMessage->setByteProperty("Group", (unsigned char)RISK_MESSAGE);
    diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_RISK);
    toMapMessage(risk_, diffMessage);
    _producer->send(_destinationS2C.get(), diffMessage.get());
    LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(diffMessage.get()) << "]");
}

bool RiskService::toMapMessage(Risk const& risk_, unique_ptr<MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成Risk消息失败，创建的message为空");
        return false;
    }
    message_->setByte("exid", static_cast<unsigned char>(risk_.exchangeId));
    message_->setString("inid", risk_.instrumentId);
    message_->setInt("poid", risk_.portfolioId);
    message_->setInt("lpos", risk_.longPosition);
    message_->setInt("spos", risk_.shortPosition);
    message_->setDouble("scdt", risk_.skewCashDelta);
    message_->setDouble("scgm", risk_.skewCashGamma);
    message_->setDouble("vega", risk_.vega);
    message_->setDouble("thet", risk_.theta);
    //message_->setDouble("slope", risk_.slope);
    //message_->setDouble("marketpositionpnl", risk_.marketPositionPnL);
    //message_->setDouble("markettradingpnl", risk_.marketTradingPnL);
    //message_->setDouble("theoreticalpositionpnl", risk_.theoreticalPositionPnL);
    message_->setDouble("thtp", risk_.theoreticalTradingPnL);
    //message_->setDouble("theoreticalvolatility", risk_.theoreticalVolatility);
    //message_->setDouble("theoreticalprice", risk_.theoreticalPrice);
    //message_->setDouble("theoreticalbaseprice", risk_.theoreticalBasePrice);
    message_->setDouble("thrb", risk_.theoreticalBeforeResetPositionPnL);
    message_->setDouble("thra", risk_.theoreticalAfterResetTradingPnL);
    return true;
}

void RiskService::handleQueryRiskMatrix(MapMessage const* message_)
{
	LOG4CPLUS_INFO(_logger, "handleQueryRiskMatrix: 开始生成pnl矩阵");

	const double SChangeArray[RISK_MATRIX_S_SIZE] = { -0.21, -0.11, -0.04, -0.02, -0.01, 0, 0.01, 0.02, 0.04, 0.11, 0.21 };
	double volChangeArray[RISK_MATRIX_VOL_SIZE];
	for (int i = 0; i < RISK_MATRIX_VOL_SIZE; ++i)
	{
		volChangeArray[i] = (i - 10)*0.01;
	}
	map<string, array<double, RISK_MATRIX_VOL_SIZE*RISK_MATRIX_S_SIZE>> pnlChangeMap;
	map<string, array<int, RISK_MATRIX_VOL_SIZE*RISK_MATRIX_S_SIZE>> pnlChangeIntMap;

	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();

	for (auto &pair : _riskMap)
	{
		auto& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex >= 0 && instrumentIndex < instrumentsSize)
		{
			auto& instrument = instruments[instrumentIndex];
			auto& pnlChange = pnlChangeMap[instrument.underlyingId];

			auto theoreticalPrice = OptionPricingUtility::getNarrowTheoreticalPrice(instrument);
			int i = 0;
			for (auto volChange : volChangeArray)
			{
				int j = 0;
				for (auto SChange : SChangeArray)
				{
					auto conditionTheoreticalPrice = OptionPricingUtility::getVolAndSChangeConditionNarrowTheoreticalPrice(instrument, volChange, SChange);
					auto PnLChange = (risk.intradayLongPosition - risk.intradayShortPosition) * (conditionTheoreticalPrice - theoreticalPrice) * instrument.instrumentMultiplier;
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
			pnlChangeInt[i] = pnlChange[i] * 100 + 0.5;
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
	for (auto &pair : _riskMap)
	{
		auto& risk = pair.second;
		auto instrumentIndex = hashInstrumentId(risk.instrumentId);
		if (instrumentIndex > 0 && instrumentIndex < instrumentsSize)
		{
			auto& instrument = instruments[instrumentIndex];
			if (!strcmp(instrument.underlyingId, underlying.c_str()))
			{
				auto theoreticalPrice = OptionPricingUtility::getNarrowTheoreticalPrice(instrument);
				auto conditionTheoreticalPrice = OptionPricingUtility::getVolAndSChangeConditionNarrowTheoreticalPrice(instrument, volChange, SChange);
				auto pnlChange = (risk.intradayLongPosition - risk.intradayShortPosition) * (conditionTheoreticalPrice - theoreticalPrice) * instrument.instrumentMultiplier;
				int pnlChangeInt = pnlChange * 100 + 0.5;

				ret += instrument.instrumentId + string("~") + to_string(pnlChangeInt) + string(";");
			}
		}
	}
	LOG4CPLUS_DEBUG(_logger, "handleQueryRiskMatrixDetail生成pnl矩阵明细: underlying=" << underlying << ", SChangePercent=" << SChangePercent 
		<<", volChangePercent=" << volChangePercent << ", matrix=" << ret);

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