#include "DominantDetectorStrategy.h"
#include "../InstrumentManager.h"
#include "../OrderService.h"
#include "../OptionPricingUtility.h"
#include "../StrategyManager.h"
#include "TradingTimeManager.h"
#include "RiskService.h"

using namespace std;
using namespace chrono;

DominantDetectorStrategy::UnderlyingInfo::UnderlyingInfo(char underlyingId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_)
{
	strcpy(underlyingId, underlyingId_);
	level = level_;
	pLogger = pLogger_;
}

void DominantDetectorStrategy::UnderlyingInfo::doubleToString(const double& dbNum, std::string& finalStr)
{
	char chCode[20] = {0};
	snprintf(chCode, sizeof(chCode), "%.2lf", dbNum);  // .2 是控制输出精度的，两位小数
    finalStr = chCode;
}

string DominantDetectorStrategy::UnderlyingInfo::toString()
{
    string midPriceStr;
    doubleToString(midPrice, midPriceStr);
    string pnlStr;
    doubleToString(pnl, pnlStr);

	stringstream ss;
	ss << underlyingId // 0 品种名
		<< _innerUnderlyingDelimeter << dominantId // 1 探测合约名
		<< _innerUnderlyingDelimeter << static_cast<int>(paras.runningStatus) // 2 status
		<< _innerUnderlyingDelimeter << paras.spread // 3 允许挂单价差
		<< _innerUnderlyingDelimeter << maxDelCnt // 4 允许最大撤单次数
		<< _innerUnderlyingDelimeter << paras.level // 5 挂单距离
		<< _innerUnderlyingDelimeter << static_cast<int>(paras.typ) // 6 挂单方式
		<< _innerUnderlyingDelimeter << midPriceStr // 7 narrowS
		<< _innerUnderlyingDelimeter << pnlStr // 8 持仓成本与midprice的差
		<< _innerUnderlyingDelimeter << longOrderCnt // 9 策略long order在途单数
		<< _innerUnderlyingDelimeter << shortOrderCnt // 10 策略short order在途单数
		<< _innerUnderlyingDelimeter << sendLongOrderCnt // 11 总计发送long order单数
		<< _innerUnderlyingDelimeter << sendShortOrderCnt // 12 总计发送short order单数
		<< _innerUnderlyingDelimeter << deleteLongOrderCnt // 13 总计撤销long order单数
		<< _innerUnderlyingDelimeter << deleteShortOrderCnt // 14 总计撤销short order单数
		<< _innerUnderlyingDelimeter << paras.endHedgeFlag // 15 休市前是否撤单
		<< _innerUnderlyingDelimeter << static_cast<int>(paras.secondConfirmationFlag) // 16 成交二次确认
		<< _innerUnderlyingDelimeter << paras.smartSecondConfirmationFlag // 17 智能2次确认
		<< _innerUnderlyingDelimeter << paras.maxPosition // 18 持仓限制
		<< _innerUnderlyingDelimeter << paras.joinVolume // 19 档位探测挂单阈值，当volume大于等于该值时才能探测
		<< _innerUnderlyingDelimeter << totalDelta; // 20 同一品种总持仓
	return ss.str();
}

void DominantDetectorStrategy::UnderlyingInfo::setString(string const& str_)
{
	try
	{
		LOG4CPLUS_WARN(*pLogger, "setString:" << str_);

		stringstream ss;
		ss.str(str_);
		string value;

		getline(ss, value, _innerUnderlyingDelimeter); // 0
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 1
		if (!ss) return;
		char newDominantId[CHAR_SMALL_SIZE] = { 0 };
		strcpy(newDominantId, value.c_str());
		
		getline(ss, value, _innerUnderlyingDelimeter); // 2
		if (!ss) return;
		auto newRunningStatus = RunningStatus::Stop;

		getline(ss, value, _innerUnderlyingDelimeter); // 3
		if (!ss) return;
		auto spread = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 4
		if (!ss) return;
		auto maxDelCnt_ = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 5
		if (!ss) return;
		auto level = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 6
		if (!ss) return;
		auto typ = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 7
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 8
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 9
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 10
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 11
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 12
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 13
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 14
		if (!ss) return;

		getline(ss, value, _innerUnderlyingDelimeter); // 15
		if (!ss) return;
		auto endHedgeFlagInt = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 16
		if (!ss) return;
		auto secondConfirmationFlag = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 17
		if (!ss) return;
		auto smartSecondConfirmationFlag = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 18
		if (!ss) return;
		auto maxPosition = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 19
		if (!ss) return;
		auto joinVolume = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 20
		if (!ss) return;

        if (spread > 0 && maxDelCnt_ > 0 && typ >= static_cast<int>(Typ::ALL) && typ < static_cast<int>(Typ::MAXNUM) && level > 0
                && secondConfirmationFlag >= static_cast<int>(SecondConfirmationFlag::REVERSE)
                && secondConfirmationFlag <= static_cast<int>(SecondConfirmationFlag::FORWARD) && maxPosition > 0 && joinVolume > 0)
        {
			auto instruments = InstrumentManager::getInstance().getInstruments();
			auto size = InstrumentManager::getInstance().getInstrumentsSize();
			if (auto index = hashInstrumentId(newDominantId); index >= 0 && index < size)
			{
				strcpy(dominantId, newDominantId);
				pDominant = &instruments[index];
			}
			else
			{
				strcpy(dominantId, "");
				pDominant = nullptr;
			}

            maxDelCnt = maxDelCnt_;
			paras.runningStatus = newRunningStatus;
            paras.spread = spread;
            paras.level = level;
            paras.typ = static_cast<Typ>(typ);
            paras.maxPosition = maxPosition;
            paras.joinVolume = joinVolume;

            if (endHedgeFlagInt > 0)
            {
                paras.endHedgeFlag = true;
            }
            else
            {
                paras.endHedgeFlag = false;
            }

            paras.secondConfirmationFlag = static_cast<SecondConfirmationFlag>(secondConfirmationFlag);

            if (smartSecondConfirmationFlag > 0)
            {
                paras.smartSecondConfirmationFlag = true;
            }
            else
            {
                paras.smartSecondConfirmationFlag = false;
            }

		    LOG4CPLUS_INFO(*pLogger, "paras:" << paras.toString() << " maxDelCnt:" << maxDelCnt << " dominantId:" << dominantId);
        }
        else
        {
		    LOG4CPLUS_ERROR(*pLogger, "UnderlyingInfo参数出错, ins=" << newDominantId 
                    << " spread=" << spread << " maxDelCnt=" << maxDelCnt_
                    << " typ=" << typ << " Typ::MAXNUM=" << static_cast<int>(Typ::MAXNUM)
                    << " level=" << level
                    << " maxPosition=" << maxPosition
                    << " joinVolume=" << joinVolume
                    << " secondConfirmationFlag=" << secondConfirmationFlag
                    << " SecondConfirmationFlag::REVERSE=" << static_cast<int>(SecondConfirmationFlag::REVERSE)
                    << " SecondConfirmationFlag::FORWARD=" << static_cast<int>(SecondConfirmationFlag::FORWARD));
        }
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:无");
	}
}

DominantDetectorStrategy::UnderlyingParas DominantDetectorStrategy::UnderlyingInfo::setQuickString(string const& str_)
{
	try
	{
		LOG4CPLUS_INFO(*pLogger, "setQuickString:" << str_);

		UnderlyingParas newParas{};
		stringstream ss;
		ss.str(str_);
		string value;

		getline(ss, value, _innerUnderlyingDelimeter); // 0
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 1
		if (!ss) return newParas;
		//char newDominantId[CHAR_SMALL_SIZE] = { 0 };
		//strcpy(newDominantId, value.c_str());
		
		getline(ss, value, _innerUnderlyingDelimeter); // 2
		if (!ss) return newParas;
		auto newRunningStatus = static_cast<RunningStatus>(stoi(value));

		getline(ss, value, _innerUnderlyingDelimeter); // 3
		if (!ss) return newParas;
		auto spread = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 4
		if (!ss) return newParas;
		//auto maxDelCnt = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 5
		if (!ss) return newParas;
		auto level = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 6
		if (!ss) return newParas;
		auto typ = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 7
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 8
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 9
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 10
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 11
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 12
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 13
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 14
		if (!ss) return newParas;

		getline(ss, value, _innerUnderlyingDelimeter); // 15
		if (!ss) return newParas;
		auto endHedgeFlagInt = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 16
		if (!ss) return newParas;
		auto secondConfirmationFlag = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 17
		if (!ss) return newParas;
		auto smartSecondConfirmationFlag = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 18
		if (!ss) return newParas;
		auto maxPosition = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 19
		if (!ss) return newParas;
		auto joinVolume = stoi(value);

		getline(ss, value, _innerUnderlyingDelimeter); // 20
		if (!ss) return newParas;

        if (spread > 0 && typ >= static_cast<int>(Typ::ALL) && typ < static_cast<int>(Typ::MAXNUM) && level > 0
                && secondConfirmationFlag >= static_cast<int>(SecondConfirmationFlag::REVERSE)
                && secondConfirmationFlag <= static_cast<int>(SecondConfirmationFlag::FORWARD) && maxPosition > 0 && joinVolume > 0)
        {
			if (newRunningStatus > RunningStatus::Pause || newRunningStatus < RunningStatus::Stop || !pDominant)
			{
				newParas.runningStatus = RunningStatus::Stop;
			}
			else
			{
				newParas.runningStatus = newRunningStatus;
			}

            newParas.spread = spread;
            newParas.level = level;
            newParas.typ = static_cast<Typ>(typ);
            newParas.maxPosition = maxPosition;
            newParas.joinVolume = joinVolume;

            if (endHedgeFlagInt > 0)
            {
                newParas.endHedgeFlag = true;
            }
            else
            {
                newParas.endHedgeFlag = false;
            }

            newParas.secondConfirmationFlag = static_cast<SecondConfirmationFlag>(secondConfirmationFlag);

            if (smartSecondConfirmationFlag > 0)
            {
                newParas.smartSecondConfirmationFlag = true;
            }
            else
            {
                newParas.smartSecondConfirmationFlag = false;
            }

			newParas.validFlag = true;

		    LOG4CPLUS_INFO(*pLogger, "newparas:" << newParas.toString());
        }
        else
        {
		    LOG4CPLUS_ERROR(*pLogger, "UnderlyingInfo参数出错, spread=" << spread
                    << " typ=" << typ << " Typ::MAXNUM=" << static_cast<int>(Typ::MAXNUM)
                    << " level=" << level
                    << " maxPosition=" << maxPosition 
                    << " joinVolume=" << joinVolume
                    << " secondConfirmationFlag=" << secondConfirmationFlag
                    << " SecondConfirmationFlag::REVERSE=" << static_cast<int>(SecondConfirmationFlag::REVERSE)
                    << " SecondConfirmationFlag::FORWARD=" << static_cast<int>(SecondConfirmationFlag::FORWARD));
        }
		return newParas;
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:无");
	}
	return UnderlyingParas();
}

void DominantDetectorStrategy::UnderlyingInfo::reset()
{
	paras.runningStatus = RunningStatus::Stop;
	midPrice = (pDominant ? pDominant->theoreticalPrice : 0);
    pnl = 0;
    totalDelta = 0;
    bidVolume = 0;
    askVolume = 0;
    bidAvgPrice = 0;
    askAvgPrice = 0;
    longOrderCnt = 0;
    shortOrderCnt = 0;
    sendLongOrderCnt = 0;
    sendShortOrderCnt = 0;
    deleteLongOrderCnt = 0;
    deleteShortOrderCnt = 0;
}

DominantDetectorStrategy::DominantDetectorStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_, isAffinity)
{
	_underlyingList.clear();
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto size = InstrumentManager::getInstance().getInstrumentsSize();
	set<string> underlyingSet{};
	for (int i = 0; i < size; ++i)
	{
		if (auto& ins = instruments[i]; underlyingSet.find(ins.underlyingId) == underlyingSet.cend())
		{
			_underlyingList.emplace_back(UnderlyingInfo{ ins.underlyingId, _level, &_logger });
			underlyingSet.insert(ins.underlyingId);
		}
	}
	_underlyingMap.clear();
	for (auto& underInfo : _underlyingList)
	{
		_underlyingMap[underInfo.underlyingId] = &underInfo;
	}

	setParameters(parameters_);
	for (auto& underInfo : _underlyingList)
	{
		underInfo.paras.runningStatus = RunningStatus::Stop;
        underInfo.midPrice = 0;
        underInfo.pnl = 0;
        underInfo.totalDelta = 0;
        underInfo.bidVolume = 0;
        underInfo.askVolume = 0;
        underInfo.bidAvgPrice = 0;
        underInfo.askAvgPrice = 0;
        underInfo.longOrderCnt = 0;
        underInfo.shortOrderCnt = 0;
        underInfo.sendLongOrderCnt = 0;
        underInfo.sendShortOrderCnt = 0;
        underInfo.deleteLongOrderCnt = 0;
        underInfo.deleteShortOrderCnt = 0;
	}

	_lastPublishTime = getNowTimeNs();
	_lastCheckNearCloseTime = _lastPublishTime;
	StrategyManager::getInstance().publishStrategy(this);
    DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
}

string DominantDetectorStrategy::getUnderlyingParas() const
{
	stringstream ss;
	for (auto& pair : _underlyingMap)
	{
		auto& underInfo = *pair.second;
		ss << underInfo.toString() << _underlyingDelimeter;
	}
	return ss.str();
}

void DominantDetectorStrategy::setUnderlyingParas(std::string const& str_)
{
	STRATEGY_LOG_INFO(_logger, "setUnderlyingParas:" << str_);

	stringstream ss;
	ss.str(str_);
	string underlyingStr;
	getline(ss, underlyingStr, _underlyingDelimeter);
	while (ss)
	{
		stringstream underlyingSS;
		underlyingSS.str(underlyingStr);
		string underlyingId;
		getline(underlyingSS, underlyingId, _innerUnderlyingDelimeter);

		STRATEGY_LOG_INFO(_logger, "setUnderlyingParas: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);

		if (auto it = _underlyingMap.find(underlyingId); it != _underlyingMap.cend())
		{
			it->second->setString(underlyingStr);
		}

		getline(ss, underlyingStr, _underlyingDelimeter);
	}
}

void DominantDetectorStrategy::setQuickUnderlyingParas(std::string const& str_)
{
	stringstream ss;
	ss.str(str_);
	string underlyingStr;
	getline(ss, underlyingStr, _underlyingDelimeter);
	while (ss)
	{
		stringstream underlyingSS;
		underlyingSS.str(underlyingStr);
		string underlyingId;
		getline(underlyingSS, underlyingId, _innerUnderlyingDelimeter);

		STRATEGY_LOG_INFO(_logger, "setQuickUnderlyingParas: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);

		if (auto it = _underlyingMap.find(underlyingId); it != _underlyingMap.cend())
		{
			auto& underInfo = *it->second;
			if (!underInfo.pDominant)
			{
                // 如果未设置探测合约，相当于重置
				underInfo.setString(underlyingStr);
				if (underInfo.pDominant)
				{
					_dominantMap[underInfo.pDominant] = &underInfo;

                    underInfo.paras.runningStatus = RunningStatus::Stop;
					underInfo.priceTick = underInfo.pDominant->minimumTick;
                    underInfo.midPrice = 0;
                    underInfo.pnl = 0;
                    //underInfo.totalDelta = 0;
                    underInfo.bidVolume = 0;
                    underInfo.askVolume = 0;
                    underInfo.bidAvgPrice = 0;
                    underInfo.askAvgPrice = 0;
                    underInfo.longOrderCnt = 0;
                    underInfo.shortOrderCnt = 0;
                    underInfo.sendLongOrderCnt = 0;
                    underInfo.sendShortOrderCnt = 0;
                    underInfo.deleteLongOrderCnt = 0;
                    underInfo.deleteShortOrderCnt = 0;

					STRATEGY_LOG_INFO(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
				}
			}
			else if (auto&& newParas = underInfo.setQuickString(underlyingStr); newParas.validFlag && newParas != it->second->paras)
			{
				_paraSetQueue.try_enqueue(ParaSetMessage{ it->second, newParas });
			}
		}
		else
		{
			STRATEGY_LOG_ERROR(_logger, "setQuickUnderlyingParas未找到underInfo: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);
		}

		getline(ss, underlyingStr, _underlyingDelimeter);
	}
}

string DominantDetectorStrategy::getParameters() const
{
	stringstream ss;
	ss << getUnderlyingParas();

	return ss.str();
}

void DominantDetectorStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		setUnderlyingParas(value);
	}
	catch (exception const& e)
	{
		STRATEGY_LOG_ERROR(_logger, "读取参数时出错:" << e.what());
	}
	catch (...)
	{
		STRATEGY_LOG_ERROR(_logger, "读取参数时出错:无");
	}
}

void DominantDetectorStrategy::setQuickParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		setQuickUnderlyingParas(value);
	}
	catch (exception const& e)
	{
		STRATEGY_LOG_ERROR(_logger, "读取快速参数时出错:" << e.what());
	}
	catch (...)
	{
		STRATEGY_LOG_ERROR(_logger, "读取快速参数时出错:无");
	}
}

bool DominantDetectorStrategy::initStrategyJobs()
{
	Feed feed;
	while (_feedQueue.try_dequeue(feed));
	_dominantMap.clear();

    // 订阅所有order feed，方便后期统计各探测合约在途单数量
	OrderService::getInstance().registerOrderListener(this);
	OrderService::getInstance().registerTradeListener(this);

	for (auto& underInfo : _underlyingList)
	{
        underInfo.selfAliveOrderMap.clear();
        underInfo.otherOrderMap.clear();
		if (underInfo.pDominant)
		{
			_dominantMap[underInfo.pDominant] = &underInfo;
			underInfo.priceTick = underInfo.pDominant->minimumTick;

			STRATEGY_LOG_INFO(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
		}
		underInfo.reset();

        updateTotalDelta(underInfo);
	}

	StrategyManager::getInstance().publishStrategy(this);

    _marketDataReader.readLast();

	return true;
}

bool DominantDetectorStrategy::cleanUpStrategyJobs()
{
    _currentTriggerEvent = TriggerEvent::CleanUp;
    _eventTriggerTime = getNowTimeNs();

	STRATEGY_LOG_WARN(_logger, "Start Cleaning-up...");
    _lastStopStrategyTime = system_clock::now();
    ++_stopStrategyCount;

	OrderService::getInstance().unregisterTradeListener(this);

	STRATEGY_LOG_WARN(_logger, "Start Deleting Orders...");

    auto ret = deleteAllOrder();
    if (ret)
    {
        STRATEGY_LOG_WARN(_logger, "Finish Cleaning-up...");
	    OrderService::getInstance().unregisterOrderListener(this);
    }
    else
    {
        STRATEGY_LOG_WARN(_logger, "Fail Cleaning-up...");
    }

	for (auto& underInfo : _underlyingList)
	{
		if (underInfo.pDominant)
        {
            DatabaseManager::getInstance().updateInstrument(*underInfo.pDominant);
        }
    }
    return ret;
}

bool DominantDetectorStrategy::deleteAllOrder()
{
    bool isDeleteAll = true;
	for (auto& underInfo : _underlyingList)
    {
        if (underInfo.selfAliveOrderMap.size() > 0)
        {
            isDeleteAll = false; 
            break;
        }
    }
    if (isDeleteAll)
    {
        return true;
    }

    // first delete order
	for (auto& underInfo : _underlyingList)
	{
		doDeleteOrder(underInfo);
	}
    // waitfor order feed
    std::this_thread::sleep_for(std::chrono::microseconds(10));
    Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}

    // second delete order
	for (auto& underInfo : _underlyingList)
    {
        if (underInfo.selfAliveOrderMap.size() > 0)
        {
		    doDeleteOrder(underInfo);
        }
    }
    std::this_thread::sleep_for(std::chrono::microseconds(10));
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}

	for (auto& underInfo : _underlyingList)
    {
        if (underInfo.selfAliveOrderMap.size() > 0)
        {
            return false;
        }
    }
    return true;
}

void DominantDetectorStrategy::onTrade(Trade const& trade_)
{
	try
	{
		//if (trade_.strategyId != _strategyId)
		//	return;
        // 获取所有trade，以便按品种统计delta
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(trade_));
		if (retries >= MAX_SEND_RETRIES)
			STRATEGY_LOG_ERROR(_logger, "将Trade(" << trade_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
	}
	catch (std::exception const& e)
	{
		STRATEGY_LOG_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		STRATEGY_LOG_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void DominantDetectorStrategy::onOrder(Order const& order_)
{
	try
	{
		int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
        if (retries >= MAX_SEND_RETRIES)
        {
            STRATEGY_LOG_ERROR(_logger, "将Order(" << order_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
        }
	}
	catch (std::exception const& e)
	{
		STRATEGY_LOG_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		STRATEGY_LOG_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

bool DominantDetectorStrategy::checkNearMarketClose(ExchangeId exchangeId)
{
    auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(exchangeId);
    auto exchangeTimet = system_clock::to_time_t(exchangeTime);
    auto local_time = *localtime(&exchangeTimet);
    auto hour = local_time.tm_hour;
    auto minute = local_time.tm_min;
    //STRATEGY_LOG_DEBUG(_logger, "checkNearMarketClose: hour=" << hour << ", minute=" << minute);
    // TODO check
    if (hour == 14 && minute > 55)
    {
        return true;
    }
    else if (hour == 22 && minute > 55)
    {
        return true;
    }
    else if (hour > 23 || hour < 9)
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool DominantDetectorStrategy::UnderlyingInfo::canSendAskOrder()
{
	if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
	{
		return false;
	}

    if (pDominant->askSideTradingFlag[level] == 0
        || pDominant->retries[level] >= pDominant->maxRetries[level]
        || pDominant->askSideTraded[level] >= pDominant->askSideTradesAllowed[level])
    {
        return false;
    }
	return true;
}

bool DominantDetectorStrategy::UnderlyingInfo::canSendBidOrder()
{
	if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
	{
		return false;
	}

    if (pDominant->bidSideTradingFlag[level] == 0
        || pDominant->retries[level] >= pDominant->maxRetries[level]
        || pDominant->bidSideTraded[level] >= pDominant->bidSideTradesAllowed[level])
    {
        return false;
    }
	return true;
}

bool DominantDetectorStrategy::sendDetectOrder(UnderlyingInfo& underInfo_, double orderPrice, LongShort longShort, int volume, MatchCondition mc, string comments)
{
	auto strategyLocalId = orderIdGenerator++;

	Order& detectOrder = _orderFeedsByInternalOrderId[strategyLocalId];
    detectOrder.longShort = longShort;
	detectOrder.price = orderPrice;
    detectOrder.volumeOriginalTotal = volume;
	STRCPY(detectOrder.instrumentId, underInfo_.pDominant->instrumentId);
	detectOrder.pInstrument = underInfo_.pDominant;
	detectOrder.openClose = OpenClose::AUTO_OPEN_CLOSE;
	detectOrder.orderType = LIMIT;
	detectOrder.matchCondition = mc;
	detectOrder.exchangeId = underInfo_.pDominant->exchangeId;
	detectOrder.strategyLocalId = strategyLocalId;
	
	STRCPY(detectOrder.comments, comments.c_str());

	if (easySendOrder(detectOrder))
	{
        underInfo_.selfAliveOrderMap.emplace(detectOrder.strategyLocalId, &detectOrder);
        if (LongShort::LONG_ == longShort)
        {
            underInfo_.longOrderCnt++;
		    underInfo_.sendLongOrderCnt++;
        }
        else
        {
            underInfo_.shortOrderCnt++;
            underInfo_.sendShortOrderCnt++;
        }
        pushLogForStrategy(_logger, detectOrder, "send detect order success:", __LINE__, 0, OMM_INFO_LOG_LEVEL);
        STRATEGY_LOG_INFO(_logger, "selfAliveOrderMap.size:" << underInfo_.selfAliveOrderMap.size() << " otherOrderMap.size:" << underInfo_.otherOrderMap.size()
            << " maxTotalCancelCount:" << underInfo_.pDominant->maxTotalCancelCount
            << " underInfo_.maxDelCnt:" << underInfo_.maxDelCnt << " totalCancelCount:" << underInfo_.pDominant->totalCancelCount);
		return true;
	}
	else
	{
		return false;
	}
}

void DominantDetectorStrategy::detectOrder(UnderlyingInfo& underInfo_)
{
    auto& paras = underInfo_.paras;

	switch (paras.runningStatus)
	{
        case RunningStatus::Pause:
        case RunningStatus::Stop:
            return;
        default:
            break;
	}

    auto& selfAliveOrderMap = underInfo_.selfAliveOrderMap;
    auto& otherOrderMap = underInfo_.otherOrderMap;

    // 如果在途单数超过剩余可撤单数,则不探测. set pause  
    if (((selfAliveOrderMap.size() + otherOrderMap.size()) >= underInfo_.maxDelCnt - underInfo_.pDominant->totalCancelCount)
            || (underInfo_.pDominant->totalCancelCount + selfAliveOrderMap.size() + otherOrderMap.size() >= underInfo_.pDominant->maxTotalCancelCount))
    {
        //auto&& paraSet = ParaSetMessage{ &underInfo_, underInfo_.paras };
        underInfo_.paras.runningStatus = RunningStatus::Pause;
        //_paraSetQueue.try_enqueue(paraSet);
        STRATEGY_LOG_WARN(_logger, "在途单数超过剩余可撤单数, insid=" << underInfo_.dominantId
                << " selfAliveOrderMap.size=" << selfAliveOrderMap.size()
                << " otherOrderMap.size=" << otherOrderMap.size() << " maxDelCnt=" << underInfo_.maxDelCnt
                << " maxTotalCancelCount=" << underInfo_.pDominant->maxTotalCancelCount
                << " totalCancelCount=" << underInfo_.pDominant->totalCancelCount);
        return;
    }

    if (!underInfo_._pLastMarketData) return;
    auto& marketData = *underInfo_._pLastMarketData;
    auto& maxPosition = paras.maxPosition;
    auto& joinVolume = paras.joinVolume;
    auto& totalDelta = underInfo_.totalDelta;

    switch (paras.typ)
    {
        case Typ::ALL:
        {   // 按价位报单
            int orderLevel = std::min(paras.level - 1, 4);
            int notSendAskList[5] = {0};
            int notSendBidList[5] = {0};

            for (int i = 0; i <= orderLevel; i++)
            {
                auto& ask = marketData.asks[i];
                if (totalDelta > -maxPosition &&
                    ask && ask->volume >= (joinVolume + *(marketData.askImplyCount[i])) && !isnan(ask->price) && ask->price > 0)
                {
                    bool isSended = false;
                    for (auto& item : selfAliveOrderMap)
                    {
                        if (item.second->price == ask->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "already sended, ask[" << i << "] price:" << item.second->price);
                            notSendAskList[i] = 1;
                            isSended = true;
                            break;
                        }
                    }
                    if (!isSended)
                    {
                        for (auto& item : otherOrderMap)
                        {
                            if (item.second.price == ask->price)
                            {
                                STRATEGY_LOG_DEBUG(_logger, "already sended, other ask[" << i << "] price:" << item.second.price);
                                notSendAskList[i] = 1;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    STRATEGY_LOG_DEBUG(_logger, "neednot send, ask[" << i << "], askImplyCount" << i << ":" << *(marketData.askImplyCount[i]));
                    notSendAskList[i] = 1;
                }

                auto& bid = marketData.bids[i];
                if (totalDelta < maxPosition &&
                    bid && bid->volume >= (joinVolume + *(marketData.bidImplyCount[i])) && !isnan(bid->price) && bid->price > 0)
                {
                    bool isSended = false;
                    for (auto& item : selfAliveOrderMap)
                    {
                        if (item.second->price == bid->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "already sended, bid[" << i << "] price:" << item.second->price);
                            notSendBidList[i] = 1;
                            isSended = true;
                            break;
                        }
                    }
                    if (!isSended)
                    {
                        for (auto& item : otherOrderMap)
                        {
                            if (item.second.price == bid->price)
                            {
                                STRATEGY_LOG_DEBUG(_logger, "already sended, other bid[" << i << "] price:" << item.second.price);
                                notSendBidList[i] = 1;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    STRATEGY_LOG_DEBUG(_logger, "neednot send, bid[" << i << "], bidImplyCount" << i << ":" << *(marketData.bidImplyCount[i]));
                    notSendBidList[i] = 1;
                }
            }

            if (underInfo_.canSendAskOrder())
            {
                for (int i = 0; i <= orderLevel; i++)
                {
                    if (0 == notSendAskList[i])
                    {
                        _currentTriggerEvent = TriggerEvent::RefDec;
                        sendDetectOrder(underInfo_, marketData.asks[i]->price, LongShort::SHORT_, 1);
                    }
                }
            }
            if (underInfo_.canSendBidOrder())
            {
                for (int i = 0; i <= orderLevel; i++)
                {
                    if (0 == notSendBidList[i])
                    {
                        _currentTriggerEvent = TriggerEvent::RefDec;
                        sendDetectOrder(underInfo_, marketData.bids[i]->price, LongShort::LONG_, 1);
                    }
                }
            }
        }
            break;
        case Typ::GRID:
        case Typ::GRID2:
        {
            auto parasLevel = paras.level;   // 这里level代表挂单距离
            auto scanLevel = parasLevel * 2;
            auto& ts = underInfo_.priceTick;

            bool canSendAsk = true;
            const auto& ask = marketData.asks[0];

            auto finalAskPrice = round2Tick(ask->price + parasLevel * ts, ts);
            auto askCumulativeVolume = getCumulativeAskVolume(&marketData, finalAskPrice);

            if (totalDelta > -maxPosition &&
                ask && askCumulativeVolume >= joinVolume && !isnan(ask->price) && ask->price > 0)
            {
                auto upperLimit = round2Tick(ask->price + scanLevel * ts, ts);
                for (auto& item : selfAliveOrderMap)
                {
                    if (item.second->price <= upperLimit && item.second->price >= ask->price)
                    {
                        STRATEGY_LOG_DEBUG(_logger, "neednot send, internalId:" << item.second->strategyLocalId << " price:" << item.second->price
                                << " ask[0]:" << ask->price << " upperLimit:" << upperLimit);
                        canSendAsk = false;
                        break;
                    }
                }
                if (canSendAsk)
                {
                    for (auto& item : otherOrderMap)
                    {
                        if (item.second.price <= upperLimit && item.second.price >= ask->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "neednot send, other internalId:" << item.second.strategyLocalId << " price:" << item.second.price
                                    << " ask[0]:" << ask->price << " upperLimit:" << upperLimit);
                            canSendAsk = false;
                            break;
                        }
                    }
                }
            }
            else
            {
                STRATEGY_LOG_DEBUG(_logger, "grid neednot send, asks[0] invalid, askCumulativeVolume:" << askCumulativeVolume << " level:" << parasLevel << " askCumulativePrice:" << finalAskPrice);
                canSendAsk = false;
            }

            if (canSendAsk && underInfo_.canSendAskOrder())
            {
                _currentTriggerEvent = TriggerEvent::RefDec;
                sendDetectOrder(underInfo_, finalAskPrice, LongShort::SHORT_, 1);
            }

            bool canSendBid = true;
            const auto& bid = marketData.bids[0];

            auto finalBidPrice = round2Tick(bid->price - parasLevel * ts, ts);
            auto bidCumulativeVolume = getCumulativeBidVolume(&marketData, finalBidPrice);

            if (totalDelta < maxPosition &&
                bid && bidCumulativeVolume >= joinVolume && !isnan(bid->price) && bid->price > 0)
            {
                auto lowerLimit = round2Tick(bid->price - scanLevel * ts, ts);
                for (auto& item : selfAliveOrderMap)
                {
                    if (item.second->price >= lowerLimit && item.second->price <= bid->price)
                    {
                        STRATEGY_LOG_DEBUG(_logger, "neednot send, internalId:" << item.second->strategyLocalId << " price:" << item.second->price
                                << " bid[0]:" << bid->price << " lowerLimit:" << lowerLimit);
                        canSendBid = false;
                        break;
                    }
                }
                if (canSendBid)
                {
                    for (auto& item : otherOrderMap)
                    {
                        if (item.second.price >= lowerLimit && item.second.price <= bid->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "neednot send, other internalId:" << item.second.strategyLocalId << " price:" << item.second.price
                                    << " bid[0]:" << bid->price << " lowerLimit:" << lowerLimit);
                            canSendBid = false;
                            break;
                        }
                    }
                }
            }
            else
            {
                STRATEGY_LOG_DEBUG(_logger, "grid neednot send, bids[0] invalid, bidCumulativeVolume:" << bidCumulativeVolume << " level:" << parasLevel << " bidCumulativePrice:" << finalBidPrice);
                canSendBid = false;
            }

            if (canSendBid && underInfo_.canSendBidOrder())
            {
                _currentTriggerEvent = TriggerEvent::RefDec;
                sendDetectOrder(underInfo_, finalBidPrice, LongShort::LONG_, 1);
            }

            if (Typ::GRID2 == paras.typ)
            {   //bid1到bid level沒有掛單，可从买一挂    
                scanLevel = parasLevel;

                canSendAsk = true;
                if (totalDelta > -maxPosition &&
                    ask && ask->volume >= (joinVolume + *(marketData.askImplyCount[0])) && !isnan(ask->price) && ask->price > 0)
                {
                    auto upperLimit = round2Tick(ask->price + scanLevel * ts, ts);
                    for (auto& item : selfAliveOrderMap)
                    {
                        if (item.second->price <= upperLimit && item.second->price >= ask->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, internalId:" << item.second->strategyLocalId << " price:" << item.second->price
                                    << " ask[0]:" << ask->price << " upperLimit:" << upperLimit);
                            canSendAsk = false;
                            break;
                        }
                    }
                    if (canSendAsk)
                    {
                        for (auto& item : otherOrderMap)
                        {
                            if (item.second.price <= upperLimit && item.second.price >= ask->price)
                            {
                                STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, other internalId:" << item.second.strategyLocalId << " price:" << item.second.price
                                        << " ask[0]:" << ask->price << " upperLimit:" << upperLimit);
                                canSendAsk = false;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, asks[0] invalid, marketData.askImplyCount[0]:" << *(marketData.askImplyCount[0]));
                    canSendAsk = false;
                }

                if (canSendAsk && underInfo_.canSendAskOrder())
                {
                    _currentTriggerEvent = TriggerEvent::RefDec;
                    sendDetectOrder(underInfo_, ask->price, LongShort::SHORT_, 1);
                }

                canSendBid = true;
                if (totalDelta < maxPosition &&
                    bid && bid->volume >= (joinVolume + *(marketData.bidImplyCount[0])) && !isnan(bid->price) && bid->price > 0)
                {
                    auto lowerLimit = round2Tick(bid->price - scanLevel * ts, ts);
                    for (auto& item : selfAliveOrderMap)
                    {
                        if (item.second->price >= lowerLimit && item.second->price <= bid->price)
                        {
                            STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, internalId:" << item.second->strategyLocalId << " price:" << item.second->price
                                    << " bid[0]:" << bid->price << " lowerLimit:" << lowerLimit);
                            canSendBid = false;
                            break;
                        }
                    }
                    if (canSendBid)
                    {
                        for (auto& item : otherOrderMap)
                        {
                            if (item.second.price >= lowerLimit && item.second.price <= bid->price)
                            {
                                STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, other internalId:" << item.second.strategyLocalId << " price:" << item.second.price
                                        << " bid[0]:" << bid->price << " lowerLimit:" << lowerLimit);
                                canSendBid = false;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    STRATEGY_LOG_DEBUG(_logger, "grid2 neednot send, bids[0] invalid, marketData.bidImplyCount[0]:" << *(marketData.bidImplyCount[0]));
                    canSendBid = false;
                }

                if (canSendBid && underInfo_.canSendBidOrder())
                {
                    _currentTriggerEvent = TriggerEvent::RefDec;
                    sendDetectOrder(underInfo_, bid->price, LongShort::LONG_, 1);
                }
            }
        }
            break;
        default:
            STRATEGY_LOG_WARN(_logger, "error typ=" << static_cast<int>(paras.typ) << " insid=" << underInfo_.dominantId);
            return;
    }
}

void DominantDetectorStrategy::processMarketDatas()
{
    _currentTriggerEvent = TriggerEvent::MarketData;
    while (auto marketData = _marketDataReader.read())
	{
        if (!marketData->pInstrument) continue;
		if (auto it = _dominantMap.find(marketData->pInstrument); it != _dominantMap.cend())
		{
            STRATEGY_LOG_INFO(_logger, "processMarketDatas:" << ::toString(*marketData));
            
            auto& underlyingInfo = *it->second;

            /*
             * 存在报价没变，当时volume有变化的情况。这个时候我们的探测单可能被成交，需要再补单
            if (!underlyingInfo.checkMdChange(marketData))
            {   // 价格不变不操作
                STRATEGY_LOG_DEBUG(_logger, "MarketData no change, lastMarketData:" << ::toString(underlyingInfo.lastMarketData));
                underlyingInfo.lastMarketData = marketData;
                continue;
            }
            */

            underlyingInfo._pLastMarketData = marketData;

            if (!_isNearClose) // 不临近闭市时间
            {
                // 暂停状态不探测
                switch (underlyingInfo.paras.runningStatus)
                {
                    case RunningStatus::Start:
                        break;
                    case RunningStatus::Pause:
                    case RunningStatus::Stop:
                    default:
                        STRATEGY_LOG_WARN(_logger, "runningStatus=" << static_cast<int>(underlyingInfo.paras.runningStatus) << " stop detect");
                        continue;
                }

                auto& ask = marketData->asks[0];
                auto& bid = marketData->bids[0];
                if ((ask && (ask->volume > 0) & !isnan(ask->price) && (ask->price > 0)) &&
                    (bid && (bid->volume > 0) & !isnan(bid->price) && (bid->price > 0)))
                {

                    int spread = round((ask->price - bid->price) / underlyingInfo.priceTick);
                    if (spread <= underlyingInfo.paras.spread)
                    {
                        detectOrder(underlyingInfo);
                    }
                    else
                    {
                        STRATEGY_LOG_WARN(_logger, "价差太大，不探测. askprice=" << ask->price << " bidprice=" << bid->price
                                << " allowed_spread=" << underlyingInfo.paras.spread << " insid=" << it->first->instrumentId);
                    }
                }
                else
                {
                    STRATEGY_LOG_WARN(_logger, "processMarketDatas error:" << ::toString(*marketData));
                }
            }
            else
            {
                STRATEGY_LOG_DEBUG(_logger, "_isNearClose:" << _isNearClose);
            }
            // 新来行情，重新计算pnl
            underlyingInfo.refreshDetectPrice();
            break;
        }
    }
}

void DominantDetectorStrategy::UnderlyingInfo::refreshDetectPrice(const Trade& trade_)
{
    auto& volume = trade_.volumeTraded;
    auto& price = trade_.tradedPrice;
	switch (trade_.longShort)
	{
        case LongShort::LONG_:
            bidAvgPrice = (bidVolume * bidAvgPrice + volume * price) / (bidVolume + volume);
            bidVolume += volume;
            break;
        case LongShort::SHORT_:
            askAvgPrice = (askVolume * askAvgPrice + volume * price) / (askVolume + volume);
            askVolume += volume;
            break;
        default:
            break;
	}
    pnl = ((pDominant->theoreticalPrice - bidAvgPrice) * bidVolume + (askAvgPrice - pDominant->theoreticalPrice) * askVolume) * pDominant->instrumentMultiplier;
    midPrice = (bidVolume * bidAvgPrice + askVolume * askAvgPrice) / (bidVolume + askVolume);
    LOG4CPLUS_INFO(*pLogger, "refreshDetectPrice, bidAvgPrice:" << bidAvgPrice << " bidVolume:"
            << bidVolume << " askAvgPrice:" << askAvgPrice << " askVolume:" << askVolume
            << " pnl:" << pnl << " midPrice:" << midPrice);
}

void DominantDetectorStrategy::UnderlyingInfo::refreshDetectPrice()
{
    pnl = ((pDominant->theoreticalPrice - bidAvgPrice) * bidVolume + (askAvgPrice - pDominant->theoreticalPrice) * askVolume) * pDominant->instrumentMultiplier;
}

int DominantDetectorStrategy::getCumulativeAskVolume(const MarketData* marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        if (marketData->asks[i]->price < tradedPrice)
        {
            vol += marketData->asks[i]->volume;
        }
        else if (marketData->asks[i]->price == tradedPrice)
        {
            // 最后一档去掉推导量
            vol = vol + marketData->asks[i]->volume - *(marketData->askImplyCount[i]);
        }
        else
        {
            break;
        }
        i++;
    }
    return max(vol, 0);
}

int DominantDetectorStrategy::getCumulativeBidVolume(const MarketData* marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        if (marketData->bids[i]->price > tradedPrice)
        {
            vol += marketData->bids[i]->volume;
        }
        else if (marketData->bids[i]->price == tradedPrice)
        {
            vol = vol + marketData->bids[i]->volume - *(marketData->bidImplyCount[i]);
        }
        else
        {
            break;
        }
        i++;
    }
    return max(vol, 0);
}

void DominantDetectorStrategy::processMessage(Trade const& trade_)
{
    _currentTriggerEvent = TriggerEvent::TradeFeed;
	Trade trade = trade_;
	{
        STRATEGY_LOG_INFO(_logger, "processTrades:" << trade);
		if (!trade.pInstrument)
		{
			if (auto index = hashInstrumentId(trade.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				trade.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}

        // 统计同一品种delta
        if (trade.portfolioId == _portfolioId)
        {
            if (auto it = _underlyingMap.find(trade.pInstrument->underlyingId); it != _underlyingMap.cend())
            {
                if (auto& underInfo = *it->second; underInfo.paras.runningStatus != RunningStatus::Stop)
                {
                    double tradedDelta = (trade.longShort == LongShort::LONG_ ? trade.delta * trade.volumeTraded : -trade.delta * trade.volumeTraded);
                    underInfo.totalDelta += tradedDelta;
                    STRATEGY_LOG_DEBUG(_logger, "processTrades, tradedDelta:" << tradedDelta << " totalDelta:" << underInfo.totalDelta);
                }
            }
        }

		if (auto it = _dominantMap.find(trade.pInstrument); it != _dominantMap.cend())
        {
			auto& underInfo = *it->second;

            underInfo.refreshDetectPrice(trade);

            if (_isNearClose) // 临近闭市时间
            {
                return;
            }

            switch (underInfo.paras.runningStatus)
            {
                case RunningStatus::Start:
                    break;
                case RunningStatus::Pause:
                case RunningStatus::Stop:
                default:
                    STRATEGY_LOG_WARN(_logger, "runningStatus=" << static_cast<int>(underInfo.paras.runningStatus) << " stop confirm");
                    return;
            }

            auto& paras = underInfo.paras;
            if (!underInfo._pLastMarketData) return;
            auto& ask = underInfo._pLastMarketData->asks[0];
            auto& bid = underInfo._pLastMarketData->bids[0];
            auto secondConfirmationFlag = paras.secondConfirmationFlag;
            auto& joinVolume = paras.joinVolume;

            if ((ask && (ask->volume > 0) & !isnan(ask->price) && (ask->price > 0)) &&
                (bid && (bid->volume > 0) & !isnan(bid->price) && (bid->price > 0)))
            {
                double spread = round((ask->price - bid->price) / underInfo.priceTick);
                if (spread <= underInfo.paras.spread)
                {
                    if (paras.smartSecondConfirmationFlag)
                    {   // 智能2次确认, 根据不利成交来判断正反手
                        if (trade.longShort == LongShort::LONG_)
                        {
                            if (getCumulativeBidVolume(underInfo._pLastMarketData, trade.tradedPrice) > 4 * joinVolume)
                            {   // 不利成交
                                STRATEGY_LOG_DEBUG(_logger, "long不利成交, set FORWARD");
                                secondConfirmationFlag = SecondConfirmationFlag::FORWARD;
                            }
                            else
                            {
                                STRATEGY_LOG_DEBUG(_logger, "非long不利成交, set NONE");
                                secondConfirmationFlag = SecondConfirmationFlag::NONE;
                            }
                        }
                        else if (trade.longShort == LongShort::SHORT_)
                        {
                            if (getCumulativeAskVolume(underInfo._pLastMarketData, trade.tradedPrice) > 4 * joinVolume)
                            {   // 不利成交
                                STRATEGY_LOG_DEBUG(_logger, "short不利成交, set FORWARD");
                                secondConfirmationFlag = SecondConfirmationFlag::FORWARD;
                            }
                            else
                            {
                                STRATEGY_LOG_DEBUG(_logger, "非short不利成交, set NONE");
                                secondConfirmationFlag = SecondConfirmationFlag::NONE;
                            }
                        }
                    }

                    // 二次确认fak逻辑
                    if (secondConfirmationFlag == SecondConfirmationFlag::REVERSE)
                    {   // 反手
                        if (trade.triggerEvent == TriggerEvent::RefDec)    
                        {
                            if (trade.longShort == LongShort::SHORT_)
                            {
                                if (underInfo.canSendBidOrder())
                                {
                                    _currentTriggerEvent = TriggerEvent::secondConfirmationReverse;
                                    sendDetectOrder(underInfo, trade.tradedPrice, LongShort::LONG_, trade.volumeTraded, MatchCondition::FAK, "secondConfirmationReverse");
                                }
                            }
                            else if (trade.longShort == LongShort::LONG_)
                            {
                                if (underInfo.canSendAskOrder())
                                {
                                    _currentTriggerEvent = TriggerEvent::secondConfirmationReverse;
                                    sendDetectOrder(underInfo, trade.tradedPrice, LongShort::SHORT_, trade.volumeTraded, MatchCondition::FAK, "secondConfirmationReverse");
                                }
                            }
                        }
                    }
                    else if (secondConfirmationFlag == SecondConfirmationFlag::FORWARD)
                    {   // 正手
                        if (trade.triggerEvent == TriggerEvent::RefDec)    
                        {
                            if (trade.longShort == LongShort::SHORT_)
                            {
                                if (underInfo.canSendAskOrder())
                                {
                                    _currentTriggerEvent = TriggerEvent::secondConfirmation;
                                    sendDetectOrder(underInfo, trade.tradedPrice, LongShort::SHORT_, trade.volumeTraded, MatchCondition::GFD, "secondConfirmation");
                                }
                            }
                            else if (trade.longShort == LongShort::LONG_)
                            {
                                if (underInfo.canSendBidOrder())
                                {
                                    _currentTriggerEvent = TriggerEvent::secondConfirmation;
                                    sendDetectOrder(underInfo, trade.tradedPrice, LongShort::LONG_, trade.volumeTraded, MatchCondition::GFD, "secondConfirmation");
                                }
                            }
                        }
                    }
                }
            }
        }
	}
}

void DominantDetectorStrategy::processMessage(Order const& order_)
{
    _currentTriggerEvent = TriggerEvent::OrderFeed;
	Order order = order_;
    // 处理本策略报送order单回报
    {
		if (!order.pInstrument)
		{
			if (auto index = hashInstrumentId(order.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				order.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}

		if (auto it = _dominantMap.find(order.pInstrument); it != _dominantMap.cend())
        {
            pushLogForStrategy(_logger, order, "processMessage Order:", __LINE__, 0, OMM_INFO_LOG_LEVEL);

            auto& underlyingInfo = *it->second;
		    if (order.strategyId == _strategyId)
            {   // 本策略下单,删除状态终结单，保存非终结单

                auto feedIt = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
                if (feedIt == _orderFeedsByInternalOrderId.cend())
                {
                    pushLogForStrategy(_logger, order, "找不到原订单, order:", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
                    return;
                }
                feedIt->second = order;

                auto& selfAliveOrderMap = underlyingInfo.selfAliveOrderMap;
                switch (getSimpleOrderStatus(&order))
                {
                    case SimpleOrderStatus::Terminated:
                    {
                        auto iter = selfAliveOrderMap.find(order.strategyLocalId);
                        if (iter != selfAliveOrderMap.end())
                        {
                            selfAliveOrderMap.erase(iter);
                            if (order.longShort == LongShort::LONG_)
                            {
                                underlyingInfo.longOrderCnt--;
                                if (order.matchCondition == MatchCondition::GFD && order.orderStatus == OrderStatus::DELETED)
                                {
                                    underlyingInfo.deleteLongOrderCnt += 1;
                                }
                            }
                            else
                            {
                                underlyingInfo.shortOrderCnt--;
                                if (order.matchCondition == MatchCondition::GFD && order.orderStatus == OrderStatus::DELETED)
                                {
                                    underlyingInfo.deleteShortOrderCnt += 1;
                                }
                            }
                            STRATEGY_LOG_DEBUG(_logger, "删除终结单, strategyLocalId=" << order.strategyLocalId
                                    << " longOrderCnt:" << underlyingInfo.longOrderCnt
                                    << " shortOrderCnt:" << underlyingInfo.shortOrderCnt);
                        }
                    }
                        break;
                    default:
                        // pending_add状态也算已报单
                        if (selfAliveOrderMap.find(order.strategyLocalId) == selfAliveOrderMap.end())
                        {
                            selfAliveOrderMap.emplace(order.strategyLocalId, &(feedIt->second));
                            STRATEGY_LOG_DEBUG(_logger, "新增在途单, strategyLocalId=" << order.strategyLocalId);
                        }
                        break;
                }

            }
            else
            {   // 非本策略下单,删除状态终结单，保存非终结单
                auto& otherOrderMap = underlyingInfo.otherOrderMap;
                switch (getSimpleOrderStatus(&order))
                {
                    case SimpleOrderStatus::Terminated:
                    {
                        auto iter = otherOrderMap.find(order.strategyLocalId);
                        if (iter != otherOrderMap.end())
                        {
                            otherOrderMap.erase(iter);
                        }
                    }
                        break;
                    default:
                    {
                        // pending_add状态也算已报单
                        auto iter = otherOrderMap.find(order.strategyLocalId);
                        if (iter == otherOrderMap.end())
                        {
                            STRATEGY_LOG_DEBUG(_logger, "新增other在途单, strategyLocalId=" << order.strategyLocalId);
                            otherOrderMap.emplace(order.strategyLocalId, order);
                        }
                        else
                        {
                            iter->second = order;
                        }
                    }
                        break;
                }
            }
        }
    }
}

void DominantDetectorStrategy::updateTotalDelta(UnderlyingInfo& underInfo)
{
    auto riskMap = RiskService::getInstance().getRisks();
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();                
    int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    underInfo.totalDelta = 0;
    // 主力探测同步历史持仓
    for (int index = 0; index < instrumentsSize; index++)
    {
        auto instrument = instruments[index];
        if (0 != strcmp(instrument.underlyingId, underInfo.underlyingId))
        {
            continue;
        }
        uint64_t key = RiskService::getInstance().getRiskMapKey(_portfolioId, instrument.exchangeId, index);
        auto iter = riskMap.find(key);
        if (iter != riskMap.end())
        {
            Risk& risk = iter->second;
            underInfo.totalDelta += ((long)risk.longPosition - risk.shortPosition) * instrument.delta;
            STRATEGY_LOG_INFO(_logger, "init totalDelta: under=" << underInfo.underlyingId << ", risk instrumentId=" << instrument.instrumentId
                    << " longPosition=" << risk.longPosition << " shortPosition=" << risk.shortPosition << " delta=" << instrument.delta
                    << " underInfo.totalDelta=" << underInfo.totalDelta);
        }
    }
}

void DominantDetectorStrategy::processMessages()
{
    _currentTriggerEvent = TriggerEvent::Message;
	ParaSetMessage paraSetMessage;
	while (_paraSetQueue.try_dequeue(paraSetMessage))
	{
		auto& underInfo = *paraSetMessage.underInfo_;

		STRATEGY_LOG_INFO(_logger, "processMessages: id=" << underInfo.underlyingId << ", paras=" << paraSetMessage.newParas.toString());

		if (paraSetMessage.newParas.runningStatus == RunningStatus::Start && underInfo.paras.runningStatus == RunningStatus::Stop)
		{   // stop to start, init paras
			//underInfo.midPrice = underInfo.pDominant->theoreticalPrice;
            //underInfo.pnl = 0;
            //underInfo.bidVolume = 0;
            //underInfo.askVolume = 0;
            //underInfo.bidAvgPrice = 0;
            //underInfo.askAvgPrice = 0;
            underInfo.longOrderCnt = 0;
            underInfo.shortOrderCnt = 0;
            //underInfo.sendLongOrderCnt = 0;
            //underInfo.sendShortOrderCnt = 0;
            //underInfo.deleteLongOrderCnt = 0;
            //underInfo.deleteShortOrderCnt = 0;
            updateTotalDelta(underInfo); 
		}

		switch (paraSetMessage.newParas.runningStatus)
		{
            case RunningStatus::Stop:
                // stop状态停止探测，撤销所有探测单 
	            STRATEGY_LOG_WARN(_logger, "stop状态撤单, instrumentid: " << underInfo.dominantId);
                doDeleteOrder(underInfo);
                //underInfo.reset();
                _waitForDeleteAllSet.insert(paraSetMessage.underInfo_);
                break;
            case RunningStatus::Start:
                // 打开探测功能后需要判断是否临近休市，以便判断是否能探测
                _isNearClose = checkNearMarketClose(_dominantMap.begin()->second->pDominant->exchangeId);
                break;
            case RunningStatus::Pause:
            default:
                break;
		}

		underInfo.paras = paraSetMessage.newParas;
		StrategyManager::getInstance().asyncPublishStrategy(this);
        DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
	}
}

void DominantDetectorStrategy::handleTimes()
{
    _currentTriggerEvent = TriggerEvent::Time;
	auto nowTime = getNowTimeNs();

	if ((nowTime - _lastPublishTime) > 1000000000)
	{   // 1s publish paras
        bool isSend = true;
        for (auto& underInfo : _underlyingList)
        {
            if (underInfo.pDominant && InstrumentTradingStatus::Trading != underInfo.pDominant->tradingStatus)
            {
                isSend = false; 
            }
        }
        if (isSend)
        {
            StrategyManager::getInstance().asyncPublishStrategy(this);
        }

        // 定时将stop合约撤单
        for (auto iter = _waitForDeleteAllSet.begin(); iter != _waitForDeleteAllSet.end(); )
        {
            if ((*iter)->paras.runningStatus == RunningStatus::Stop && (*iter)->selfAliveOrderMap.size() > 0)
            {
	            STRATEGY_LOG_WARN(_logger, "定时stop状态撤单, instrumentid: " << (*iter)->dominantId);
                doDeleteOrder(**iter);
                iter++;
            }
            else
            {
                iter = _waitForDeleteAllSet.erase(iter); 
            }
        }
	    _lastPublishTime = nowTime;
	}

	if ((nowTime - _lastCheckNearCloseTime) > 10000000000)
	{   // 10s check time for 快休市时撤单
        if (_dominantMap.size() > 0)
        {
            _isNearClose = checkNearMarketClose(_dominantMap.begin()->second->pDominant->exchangeId);
            if (_isNearClose)
            {
                for (auto& underInfo : _underlyingList)
                {
                    // 临近close时间，强制Pause
                    if (RunningStatus::Pause !=  underInfo.paras.runningStatus)
                    {
                        underInfo.paras.runningStatus = RunningStatus::Pause;
	                    STRATEGY_LOG_WARN(_logger, "临近休市强制pause, instrumentid: " << underInfo.dominantId);
                    }

                    // 撤单
                    if (underInfo.paras.endHedgeFlag && underInfo.selfAliveOrderMap.size() > 0)
                    {
                        // 如果一次性撤不掉，则加入_waitForDeleteAllSet，每秒再重复撤
	                    STRATEGY_LOG_WARN(_logger, "临近休市强制撤单, instrumentid: " << underInfo.dominantId);
                        doDeleteOrder(underInfo);
                        _waitForDeleteAllSet.insert(&underInfo);
                    }
                }
            }
        }
        _lastCheckNearCloseTime = nowTime;
	}
}

void DominantDetectorStrategy::doStrategyJobs()
{
    _eventTriggerTime = getNowTimeNs();
	processMarketDatas();
	Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}
	processMessages();
	handleTimes();
}

void DominantDetectorStrategy::doDeleteOrder(UnderlyingInfo& underInfo_)
{
    auto& pDominant = underInfo_.pDominant;
	if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
	{
	    STRATEGY_LOG_WARN(_logger, "非交易时间，停止撤单");
		return;
	}

    if (pDominant->retries[underInfo_.level] >= 2 * pDominant->maxRetries[underInfo_.level])
    {
	    STRATEGY_LOG_WARN(_logger, "retry打满，停止撤单, level:" << underInfo_.level
                << " instrument:" << pDominant->instrumentId
                << " retries:" << pDominant->retries[underInfo_.level]
                << " maxRetries:" << pDominant->maxRetries[underInfo_.level]);
        return;
    }

    // 按报单时间逆序撤单，同时撤单数不能超过上限
    auto& selfAliveOrderMap = underInfo_.selfAliveOrderMap;
    set<int64_t> idSet;
    for (auto& item : selfAliveOrderMap)
    {
        idSet.insert(item.first);
    }

    int deleteCount = 0;
    for (auto iter = idSet.rbegin();
        iter != idSet.rend() &&
        (deleteCount < underInfo_.maxDelCnt - pDominant->totalCancelCount) && (pDominant->totalCancelCount + deleteCount < pDominant->maxTotalCancelCount);
        iter++)
    {
        auto findIter = selfAliveOrderMap.find(*iter);
        if (findIter != selfAliveOrderMap.end())
        {
            switch (getSimpleOrderStatus(findIter->second))
            {
			    case SimpleOrderStatus::PendingDelete:
                    deleteCount++;
                    break;
                case SimpleOrderStatus::ExchangeOrder:
                    easyDeleteOrder(*findIter->second);
                    deleteCount++;
                    break;
                default:
                    break;
            }
        }
    }

    STRATEGY_LOG_WARN(_logger, "instrument:" << pDominant->instrumentId
            << " deleteCount:" << deleteCount
            << " maxDelCnt:" << underInfo_.maxDelCnt
            << " maxTotalCancelCount:" << pDominant->maxTotalCancelCount
            << " totalCancelCount:" << pDominant->totalCancelCount);
}

bool DominantDetectorStrategy::easySendOrder(Order& order_)
{
	//STRATEGY_LOG_INFO(_logger, "策略准备下单:" << order_);
	
	return sendOrder(order_);
}

bool DominantDetectorStrategy::easyDeleteOrder(Order& order_)
{
	STRATEGY_LOG_INFO(_logger, "策略准备撤单:" << order_);

	return deleteOrder(order_);
}
