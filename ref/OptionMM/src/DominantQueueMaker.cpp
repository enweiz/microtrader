#include "DominantQueueMaker.h"
#include "../InstrumentManager.h"
#include "../OrderService.h"
#include "../OptionPricingUtility.h"
#include "../StrategyManager.h"
#include "TradingTimeManager.h"
#include "RiskService.h"

using namespace std;
using namespace chrono;

DominantQueueMaker::UnderlyingInfo::UnderlyingInfo(char underlyingId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger *pLogger_)
{
    strcpy(underlyingId, underlyingId_);
    level = level_;
    pLogger = pLogger_;
}

string DominantQueueMaker::UnderlyingInfo::toString()
{
    stringstream ss;
    ss << underlyingId                                                       // 0 品种名
       << _innerUnderlyingDelimeter << dominantId                            // 1 铺单合约
       << _innerUnderlyingDelimeter << static_cast<int>(paras.runningStatus) // 2 status
       << _innerUnderlyingDelimeter << paras.maxDelta                          // 3 最大持仓
       << _innerUnderlyingDelimeter << paras.maxCancelCnt                    // 4 最大撤单次数
       << _innerUnderlyingDelimeter << totalDelta                            // 5 策略开始之后累计delta
       << _innerUnderlyingDelimeter << paras.targetDelta                     // 6 目标delta
       << _innerUnderlyingDelimeter << paras.lots                            // 7 单笔下单手数
       << _innerUnderlyingDelimeter << paras.orderStart                      // 8 开始挂单位置
       << _innerUnderlyingDelimeter << paras.orderInterval                   // 9 挂单间隔
       << _innerUnderlyingDelimeter << paras.orderLayer                      // 10 挂单层数
       << _innerUnderlyingDelimeter << paras.activeFlag                      // 11 主动挂盘口单
       << _innerUnderlyingDelimeter << paras.mmThresh                        // 12 盘口铺单阈值
       << _innerUnderlyingDelimeter << paras.cancelThresh                    // 13 盘口撤单阈值
       << _innerUnderlyingDelimeter << paras.cancelLayer                     // 14 超maxPos撤单层数 实际是撤多少个tick
       << _innerUnderlyingDelimeter << paras.iocFlag                         // 15 反手挂单
       << _innerUnderlyingDelimeter << paras.iocPrice                        // 16 反手挂单 后退tick数
       << _innerUnderlyingDelimeter << paras.isAggressiveHedge               // 17 激进对冲
       << _innerUnderlyingDelimeter << paras.endMM                           // 18 休市撤单
        ;

    return ss.str();
}

void DominantQueueMaker::UnderlyingInfo::setString(string const &str_)
{
    try
    {
        LOG4CPLUS_WARN(*pLogger, "setString:" << str_);

        stringstream ss;
        ss.str(str_);
        string value;

        getline(ss, value, _innerUnderlyingDelimeter); // 0 品种
        if (!ss)
            return;

        getline(ss, value, _innerUnderlyingDelimeter); // 1 铺单合约
        if (!ss)
            return;
        char newDominantId[CHAR_SMALL_SIZE] = {0};
        strcpy(newDominantId, value.c_str());

        getline(ss, value, _innerUnderlyingDelimeter); // 2 交易状态
        if (!ss)
            return;
        auto newRunningStatus = RunningStatus::Stop;

        getline(ss, value, _innerUnderlyingDelimeter); // 3 maxDelta
        if (!ss)
            return;
        auto maxDelta_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 4 max.Del
        if (!ss)
            return;
        auto maxCancelCnt_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 5 totalDelta
        if (!ss)
            return;

        getline(ss, value, _innerUnderlyingDelimeter); // 6 targetDelta
        if (!ss)
            return;
        auto targetDelta_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 7 lots
        if (!ss)
            return;
        auto lots_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 8 O.start
        if (!ss)
            return;
        auto oStart_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 9 O.interval
        if (!ss)
            return;
        auto oInterval_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 10 O.layer
        if (!ss)
            return;
        auto oLayer_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 11 isActive
        if (!ss)
            return;
        auto isActive_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 12 mmThresh
        if (!ss)
            return;
        auto mmThresh_ = stod(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 13 cancelThresh
        if (!ss)
            return;
        auto cancelThresh_ = stod(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 14 C.Layer
        if (!ss)
            return;
        auto cLayer_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 15 isIoc
        if (!ss)
            return;
        auto isIoc_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 16 iocP
        if (!ss)
            return;
        auto iocP_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 17 isAggHedge
        if (!ss)
            return;
        auto isAggHedge_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 18 endMM
        if (!ss)
            return;
        auto endMM_ = stoi(value);

        // 判断条件
        if (maxDelta_ > 0 && maxCancelCnt_ > 0 && lots_ > 0 && oStart_ > 1 && oInterval_ > 0 &&
            oLayer_ > 0 && oLayer_ < 10 && mmThresh_ <= 1 && cancelThresh_ >= -1 && mmThresh_ > cancelThresh_ &&
            cLayer_ > 0 && cLayer_ <= 5 && iocP_ >= 0)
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

            paras.runningStatus = newRunningStatus;
            paras.maxDelta = maxDelta_;
            paras.maxCancelCnt = maxCancelCnt_;
            paras.targetDelta = targetDelta_;
            paras.lots = lots_;
            paras.orderStart = oStart_;
            paras.orderInterval = oInterval_;
            paras.orderLayer = oLayer_;
            paras.activeFlag = isActive_;
            paras.mmThresh = mmThresh_;
            paras.cancelThresh = cancelThresh_;
            paras.cancelLayer = cLayer_;
            paras.iocFlag = isIoc_;
            paras.iocPrice = iocP_;
            paras.isAggressiveHedge = isAggHedge_;
            paras.endMM = endMM_;

            LOG4CPLUS_INFO(*pLogger, "paras:" << paras.toString() << " maxCancelCnt_:" << maxCancelCnt_ << " dominantId:" << dominantId);
        }
        else
        {
            LOG4CPLUS_ERROR(*pLogger, "UnderlyingInfo参数出错, ins=" << newDominantId
                            << ", maxDelta_=" << maxDelta_
                            << ", maxCancelCnt_=" << maxCancelCnt_
                            << ", lots_=" << lots_
                            << ", oStart_=" << oStart_
                            << ", oInterval_=" << oInterval_
                            << ", oLayer_=" << oLayer_
                            << ", mmThresh_=" << mmThresh_
                            << ", cancelThresh_=" << cancelThresh_
                            << ", cLayer_=" << cLayer_
                            << ", iocP_=" << iocP_
                            );
        }
    }
    catch (exception const &e)
    {
        LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(*pLogger, "设置UnderlyingInfo参数时出错:无");
    }
}

DominantQueueMaker::UnderlyingParas DominantQueueMaker::UnderlyingInfo::setQuickString(string const &str_)
{
    try
    {
        LOG4CPLUS_INFO(*pLogger, "setQuickString:" << str_);

        UnderlyingParas newParas{};

        stringstream ss;
        ss.str(str_);
        string value;

        getline(ss, value, _innerUnderlyingDelimeter); // 0 品种
        if (!ss)
            return newParas;

        getline(ss, value, _innerUnderlyingDelimeter); // 1 铺单合约
        if (!ss)
            return newParas;
        char newDominantId[CHAR_SMALL_SIZE] = { 0 };
        strcpy(newDominantId, value.c_str());

        getline(ss, value, _innerUnderlyingDelimeter); // 2 交易状态
        if (!ss)
            return newParas;
        auto newRunningStatus = static_cast<RunningStatus>(stoi(value));

        getline(ss, value, _innerUnderlyingDelimeter); // 3 maxDelta
        if (!ss)
            return newParas;
        auto maxDelta_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 4 max.Del
        if (!ss)
            return newParas;
        auto maxCancelCnt_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 5 totalDelta
        if (!ss)
            return newParas;

        getline(ss, value, _innerUnderlyingDelimeter); // 6 targetDelta
        if (!ss)
            return newParas;
        auto targetDelta_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 7 lots
        if (!ss)
            return newParas;
        auto lots_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 8 O.start
        if (!ss)
            return newParas;
        auto oStart_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 9 O.interval
        if (!ss)
            return newParas;
        auto oInterval_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 10 O.layer
        if (!ss)
            return newParas;
        auto oLayer_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 11 isActive
        if (!ss)
            return newParas;
        auto isActive_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 12 mmThresh
        if (!ss)
            return newParas;
        auto mmThresh_ = stod(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 13 cancelThresh
        if (!ss)
            return newParas;
        auto cancelThresh_ = stod(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 14 C.Layer
        if (!ss)
            return newParas;
        auto cLayer_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 15 isIoc
        if (!ss)
            return newParas;
        auto isIoc_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 16 iocP
        if (!ss)
            return newParas;
        auto iocP_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 17 isAggHedge
        if (!ss)
            return newParas;
        auto isAggHedge_ = stoi(value);

        getline(ss, value, _innerUnderlyingDelimeter); // 18 endMM
        if (!ss)
            return newParas;
        auto endMM_ = stoi(value);

        // 设置判断条件
        if (maxDelta_ > 0 && maxCancelCnt_ > 0 && lots_ > 0 && oStart_ > 1 && oInterval_ > 0 &&
            oLayer_ > 0 && oLayer_ < 10 && mmThresh_ <= 1 && cancelThresh_ >= -1 && mmThresh_ > cancelThresh_ &&
            cLayer_ > 0 && cLayer_ <= 5 && iocP_ >= 0)
        {
            newParas.runningStatus = newRunningStatus;
            newParas.maxDelta = maxDelta_;
            newParas.maxCancelCnt = maxCancelCnt_;
            newParas.targetDelta = targetDelta_;
            newParas.lots = lots_;
            newParas.orderStart = oStart_;
            newParas.orderInterval = oInterval_;
            newParas.orderLayer = oLayer_;
            newParas.activeFlag = isActive_;
            newParas.mmThresh = mmThresh_;
            newParas.cancelThresh = cancelThresh_;
            newParas.cancelLayer = cLayer_;
            newParas.iocFlag = isIoc_;
            newParas.iocPrice = iocP_;
            newParas.isAggressiveHedge = isAggHedge_;
            newParas.endMM = endMM_;

            newParas.validFlag = true;

            LOG4CPLUS_INFO(*pLogger, "newparas:" << newParas.toString());
        }
        else
        {
            LOG4CPLUS_ERROR(*pLogger, "UnderlyingInfo参数出错, ins=" << newDominantId
                            << ", maxDelta_=" << maxDelta_
                            << ", maxCancelCnt_=" << maxCancelCnt_
                            << ", lots_=" << lots_
                            << ", oStart_=" << oStart_
                            << ", oInterval_=" << oInterval_
                            << ", oLayer_=" << oLayer_
                            << ", mmThresh_=" << mmThresh_
                            << ", cancelThresh_=" << cancelThresh_
                            << ", cLayer_=" << cLayer_
                            << ", iocP_=" << iocP_
                            );
        }
        return newParas;
    }
    catch (exception const &e)
    {
        LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(*pLogger, "快速设置UnderlyingInfo参数时出错:无");
    }
    return UnderlyingParas();
}

void DominantQueueMaker::UnderlyingInfo::reset()
{
    paras.runningStatus = RunningStatus::Stop;
    totalDelta = 0;
    paras.targetDelta = 0;
    // net = 0;
    // imbRatio = 0;
    // mmSignal = 0;
    // cancelSignal = 0;
}

DominantQueueMaker::DominantQueueMaker(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                         StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const &parameters_,
                         set<int> const &appliedInstruments_, string const &comments_, int level_, bool isQuotingStrategy_,
                         bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_) : Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
                                                                                                                       isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_)
{
    _underlyingList.clear();
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto size = InstrumentManager::getInstance().getInstrumentsSize();
    set<string> underlyingSet{};
    for (int i = 0; i < size; ++i)
    {
        if (auto &ins = instruments[i]; underlyingSet.find(ins.underlyingId) == underlyingSet.cend())
        {
            _underlyingList.emplace_back(UnderlyingInfo{ins.underlyingId, _level, &_logger});
            underlyingSet.insert(ins.underlyingId);
        }
    }
    _underlyingMap.clear();
    for (auto &underInfo : _underlyingList)
    {
        _underlyingMap[underInfo.underlyingId] = &underInfo;
    }
    STRATEGY_LOG_INFO(_logger, "init parameters_:" << parameters_);

    setParameters(parameters_);
    for (auto &underInfo : _underlyingList)
    {
        underInfo.paras.runningStatus = RunningStatus::Stop;
        underInfo.paras.targetDelta = 0;
        underInfo.totalDelta = 0;
        // underInfo.imbRatio = 0;
        // underInfo.net = 0;
        // underInfo.mmSignal = 0;
        // underInfo.cancelSignal = 0;
    }

    _lastPublishTime = getNowTimeNs();
    _lastCheckNearCloseTime = _lastPublishTime;
    StrategyManager::getInstance().publishStrategy(this);
    DatabaseManager::getInstance().syncUpdateStrategy(getDatabaseStrategy());
}

string DominantQueueMaker::getUnderlyingParas() const
{
    stringstream ss;
    for (auto &pair : _underlyingMap)
    {
        auto &underInfo = *pair.second;
        ss << underInfo.toString() << _underlyingDelimeter;
    }
    return ss.str();
}

void DominantQueueMaker::setUnderlyingParas(std::string const &str_)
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

void DominantQueueMaker::setQuickUnderlyingParas(std::string const &str_)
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
            auto &underInfo = *it->second;
            if (!underInfo.pDominant)
            {
                // 如果未设置主力合约，相当于重置
                underInfo.setString(underlyingStr);
                if (underInfo.pDominant)
                {
                    _dominantMap[underInfo.pDominant] = &underInfo;

                    underInfo.paras.runningStatus = RunningStatus::Stop;
                    underInfo.totalDelta = 0;

                    STRATEGY_LOG_INFO(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
                }
            }
            else if (auto &&newParas = underInfo.setQuickString(underlyingStr); newParas.validFlag && newParas != it->second->paras)
            {
                _paraSetQueue.try_enqueue(ParaSetMessage{it->second, newParas});
            }
        }
        else
        {
            STRATEGY_LOG_ERROR(_logger, "setQuickUnderlyingParas未找到underInfo: underlyingStr=" << underlyingStr << ", underlyingId=" << underlyingId);
        }

        getline(ss, underlyingStr, _underlyingDelimeter);
    }
}

string DominantQueueMaker::getParameters() const
{
    stringstream ss;
    ss << getUnderlyingParas();

    return ss.str();
}

void DominantQueueMaker::setParameters(string const &paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        getline(ss, value, _delimeter);
        if (!ss)
            return;
        setUnderlyingParas(value);
    }
    catch (exception const &e)
    {
        STRATEGY_LOG_ERROR(_logger, "读取参数时出错:" << e.what());
    }
    catch (...)
    {
        STRATEGY_LOG_ERROR(_logger, "读取参数时出错:无");
    }
}

void DominantQueueMaker::setQuickParameters(string const &paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        getline(ss, value, _delimeter);
        if (!ss)
            return;
        setQuickUnderlyingParas(value);
    }
    catch (exception const &e)
    {
        STRATEGY_LOG_ERROR(_logger, "读取快速参数时出错:" << e.what());
    }
    catch (...)
    {
        STRATEGY_LOG_ERROR(_logger, "读取快速参数时出错:无");
    }
}

bool DominantQueueMaker::initStrategyJobs()
{
    Feed feed;
    while (_feedQueue.try_dequeue(feed))
        ;
    _dominantMap.clear();

    OrderService::getInstance().registerTradeListener(this);

    for (auto &underInfo : _underlyingList)
    {
        underInfo.selfAliveOrderMap.clear();
        if (underInfo.pDominant)
        {
            _dominantMap[underInfo.pDominant] = &underInfo;
            underInfo.priceTick = underInfo.pDominant->minimumTick;

            STRATEGY_LOG_INFO(_logger, "init dominantMap: under=" << underInfo.underlyingId << ", dominant=" << underInfo.pDominant->instrumentId);
        }
        underInfo.reset();
    }

    StrategyManager::getInstance().publishStrategy(this);

    _marketDataReader.readLast();

    // 是否需要增加查询活跃order的逻辑 todo
    OrderService::getInstance().pushMessage(QueryActiveOrdersReq{this});
    while(true)
    {
        if(_feedQueue.try_dequeue(feed))
        {
            if (holds_alternative<Order>(feed))
            {
                auto& order = get<Order>(feed);
                if(order.internalId != UNINITIALIZED_INT)
                {
                    if (auto it = _dominantMap.find(order.pInstrument); it != _dominantMap.end())
                    {
                        auto id = order.strategyLocalId;
                        _orderFeedsByInternalOrderId[id] = order;
                        it->second->selfAliveOrderMap.emplace(id, &(_orderFeedsByInternalOrderId[id]));
                        OMM_LOG_INFO(_logger, "Order[" << order << "]");
                    }
                }
                else
                {
                    LOG4CPLUS_INFO(_logger, "End querying orders...");
                    break;
                }
            }
        }
    }

    return true;
}

bool DominantQueueMaker::cleanUpStrategyJobs()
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
    }
    else
    {
        STRATEGY_LOG_WARN(_logger, "Fail Cleaning-up...");
    }

    for (auto &underInfo : _underlyingList)
    {
        if (underInfo.pDominant)
        {
            DatabaseManager::getInstance().updateInstrument(*underInfo.pDominant);
        }
    }
    return ret;
}

bool DominantQueueMaker::deleteAllOrder()
{
    bool isDeleteAll = true;
    for (auto &underInfo : _underlyingList)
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
    for (auto &underInfo : _underlyingList)
    {
        doDeleteOrder(underInfo);
    }
    // waitfor order feed
    std::this_thread::sleep_for(std::chrono::microseconds(10));
    Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto &&arg)
                   { processMessage(arg); },
                   feed);
    }

    // second delete order
    for (auto &underInfo : _underlyingList)
    {
        if (underInfo.selfAliveOrderMap.size() > 0)
        {
            doDeleteOrder(underInfo);
        }
    }
    std::this_thread::sleep_for(std::chrono::microseconds(10));
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto &&arg)
                   { processMessage(arg); },
                   feed);
    }

    for (auto &underInfo : _underlyingList)
    {
        if (underInfo.selfAliveOrderMap.size() > 0)
        {
            return false;
        }
    }
    return true;
}

void DominantQueueMaker::onTrade(Trade const &trade_)
{
    try
    {
        if (trade_.portfolioId != _portfolioId || trade_.strategyId == _strategyId)
        {
            return; // 不接收其他portfolio和同strategy成交
        }

        //  获取所有trade，以便按品种统计delta

        int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(trade_));
        if (retries >= MAX_SEND_RETRIES)
            STRATEGY_LOG_ERROR(_logger, "将Trade(" << trade_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
    }
    catch (std::exception const &e)
    {
        STRATEGY_LOG_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        STRATEGY_LOG_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }
}

void DominantQueueMaker::onOrder(Order const &order_)
{
    try
    {
        if (order_.strategyId != _strategyId)
            return; // 不接收其他strategy order
        int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_))
            ;
        if (retries >= MAX_SEND_RETRIES)
        {
            STRATEGY_LOG_ERROR(_logger, "将Order(" << order_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
        }
    }
    catch (std::exception const &e)
    {
        STRATEGY_LOG_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        STRATEGY_LOG_ERROR(_logger, "将Order推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }
}

bool DominantQueueMaker::checkNearMarketClose(ExchangeId exchangeId)
{
    auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(exchangeId);
    auto exchangeTimet = system_clock::to_time_t(exchangeTime);
    auto local_time = *localtime(&exchangeTimet);
    auto hour = local_time.tm_hour;
    auto minute = local_time.tm_min;
    // STRATEGY_LOG_DEBUG(_logger, "checkNearMarketClose: hour=" << hour << ", minute=" << minute);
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

bool DominantQueueMaker::UnderlyingInfo::canSendAskOrder()
{
    if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
    {
        return false;
    }

    if (pDominant->askSideTradingFlag[level] == 0 || pDominant->retries[level] >= pDominant->maxRetries[level] || pDominant->askSideTraded[level] >= pDominant->askSideTradesAllowed[level])
    {
        return false;
    }
    return true;
}

bool DominantQueueMaker::UnderlyingInfo::canSendBidOrder()
{
    if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
    {
        return false;
    }

    if (pDominant->bidSideTradingFlag[level] == 0 || pDominant->retries[level] >= pDominant->maxRetries[level] || pDominant->bidSideTraded[level] >= pDominant->bidSideTradesAllowed[level])
    {
        return false;
    }
    return true;
}

bool DominantQueueMaker::sendVolumeOrder(UnderlyingInfo &underInfo_, double orderPrice, LongShort longShort, int volume, MatchCondition mc, string comments)
{
    auto strategyLocalId = orderIdGenerator++;

    Order &order_ = _orderFeedsByInternalOrderId[strategyLocalId];
    order_.longShort = longShort;
    order_.price = orderPrice;
    order_.volumeOriginalTotal = volume;
    STRCPY(order_.instrumentId, underInfo_.pDominant->instrumentId);
    order_.pInstrument = underInfo_.pDominant;
    order_.openClose = OpenClose::AUTO_OPEN_CLOSE;
    order_.orderType = LIMIT;
    order_.matchCondition = mc;
    order_.exchangeId = underInfo_.pDominant->exchangeId;
    order_.strategyLocalId = strategyLocalId;

    STRCPY(order_.comments, comments.c_str());

    if (easySendOrder(order_))
    {
        underInfo_.selfAliveOrderMap.emplace(order_.strategyLocalId, &order_);

        pushLogForStrategy(_logger, order_, "send volume order success:", __LINE__, 0, OMM_INFO_LOG_LEVEL);
        STRATEGY_LOG_INFO(_logger, "selfAliveOrderMap.size:" << underInfo_.selfAliveOrderMap.size()
                                                             << " maxTotalCancelCount:" << underInfo_.pDominant->maxTotalCancelCount
                                                             << " underInfo_.maxCancelCnt:" << underInfo_.paras.maxCancelCnt << " totalCancelCount:" << underInfo_.pDominant->totalCancelCount);
        return true;
    }
    else
    {
        return false;
    }
}

// 处理参数设置
void DominantQueueMaker::processMessages()
{
    _currentTriggerEvent = TriggerEvent::Message;
    ParaSetMessage paraSetMessage;
    while (_paraSetQueue.try_dequeue(paraSetMessage))
    {
        auto &underInfo = *paraSetMessage.underInfo_;

        STRATEGY_LOG_INFO(_logger, "processMessages: id=" << underInfo.underlyingId << ", paras=" << paraSetMessage.newParas.toString());

        if (paraSetMessage.newParas.runningStatus == RunningStatus::Start && underInfo.paras.runningStatus == RunningStatus::Stop)
        {
            // stop to start, init paras
            underInfo.paras.targetDelta = 0;
            underInfo.totalDelta = 0;
            // underInfo.imbRatio = 0;
            // underInfo.mmSignal = 0;
            // underInfo.cancelSignal = 0;
        }

        switch (paraSetMessage.newParas.runningStatus)
        {
        case RunningStatus::Stop:
            // stop状态停止铺单，撤销所有铺单
            STRATEGY_LOG_WARN(_logger, "stop状态撤单, instrumentid: " << underInfo.dominantId);
            doDeleteOrder(underInfo);
            // underInfo.reset();
            _waitForDeleteAllSet.insert(paraSetMessage.underInfo_);
            break;
        case RunningStatus::Start:
            // 打开铺单功能后需要判断是否临近休市，以便判断是否能铺单
            if (auto pDominant = _dominantMap.begin()->second->pDominant; pDominant)
            {
                _isNearClose = checkNearMarketClose(pDominant->exchangeId);
                if (_isNearClose)
                {
                    paraSetMessage.newParas.runningStatus = RunningStatus::Pause;
                    STRATEGY_LOG_WARN(_logger, "临近休市强制pause, instrumentid: " << underInfo.dominantId);
                    // todo2 客户端可以感知到吗 需要测试
                }
            }
            _waitForDeleteAllSet.erase(paraSetMessage.underInfo_);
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

void DominantQueueMaker::doStrategyJobs()
{
    _eventTriggerTime = getNowTimeNs();
    processMarketDatas();

    Feed feed;

    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto &&arg)
                   { processMessage(arg); },
                   feed);
    }

    processMessages();

    handleTimes();
}

void DominantQueueMaker::doDeleteOrder(UnderlyingInfo &underInfo_)
{
    auto pDominant = underInfo_.pDominant;
    if (!pDominant || pDominant->tradingStatus != InstrumentTradingStatus::Trading)
    {
        STRATEGY_LOG_WARN(_logger, "非交易时间, 停止撤单");
        return;
    }

    if (pDominant->retries[underInfo_.level] >= 2 * pDominant->maxRetries[underInfo_.level])
    {
        STRATEGY_LOG_WARN(_logger, "retry打满, 停止撤单, level:" << underInfo_.level
                                                                 << " instrument:" << pDominant->instrumentId
                                                                 << " retries:" << pDominant->retries[underInfo_.level]
                                                                 << " maxRetries:" << pDominant->maxRetries[underInfo_.level]);
        return;
    }

    // 按报单时间逆序撤单，同时撤单数不能超过上限
    auto &selfAliveOrderMap = underInfo_.selfAliveOrderMap;

    // idSet 应该不需要
    set<int64_t> idSet;
    for (auto &item : selfAliveOrderMap)
    {
        idSet.insert(item.first);
    }

    int deleteCount = 0;

    for (auto iter = idSet.rbegin();
         iter != idSet.rend()
         && (deleteCount < min<int>(underInfo_.paras.maxCancelCnt, pDominant->maxTotalCancelCount) - pDominant->totalCancelCount)
         ;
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
                                             << " paras.maxCancelCnt:" << underInfo_.paras.maxCancelCnt
                                             << " maxTotalCancelCount:" << pDominant->maxTotalCancelCount
                                             << " totalCancelCount:" << pDominant->totalCancelCount);
}

bool DominantQueueMaker::easySendOrder(Order &order_)
{
    // STRATEGY_LOG_INFO(_logger, "策略准备下单:" << order_);

    return sendOrder(order_);
}

bool DominantQueueMaker::easyDeleteOrder(Order &order_)
{
    STRATEGY_LOG_INFO(_logger, "策略准备撤单:" << order_);

    return deleteOrder(order_);
}

void DominantQueueMaker::handleTimes()
{
    _currentTriggerEvent = TriggerEvent::Time;
    auto nowTime = getNowTimeNs();

    if ((nowTime - _lastPublishTime) > 1000000000)
    {
        // 1s publish paras
        bool isSend = true;
        for (auto &underInfo : _underlyingList)
        {
            if (underInfo.pDominant && InstrumentTradingStatus::Trading != underInfo.pDominant->tradingStatus)
            {
                isSend = false;
            }
        }
        if (isSend)
        {
            StrategyManager::getInstance().asyncPublishStrategy(this);
            // publish时间的确认
            _lastPublishTime = nowTime;
        }

        // 定时将stop合约撤单
        for (auto iter = _waitForDeleteAllSet.begin(); iter != _waitForDeleteAllSet.end();)
        {
            if ((*iter)->paras.runningStatus == RunningStatus::Stop && (*iter)->selfAliveOrderMap.size() > 0)
            {
                STRATEGY_LOG_WARN(_logger, "定时stop状态撤单, instrumentid: " << (*iter)->dominantId);
                doDeleteOrder(**iter);
                iter++;
            }
            // 新增逻辑 待确认 todo
            else if ((*iter)->paras.runningStatus == RunningStatus::Pause
                        && _isNearClose
                        && (*iter)->selfAliveOrderMap.size() > 0
                        && (*iter)->paras.endMM)
            {

                STRATEGY_LOG_WARN(_logger, "定时pause状态收盘前撤单, instrumentid: " << (*iter)->dominantId);
                doDeleteOrder(**iter);
                iter++;
            }
            else
            {
                // erase条件
                iter = _waitForDeleteAllSet.erase(iter);
            }
        }
    }

    // 10s
    if ((nowTime - _lastCheckNearCloseTime) > 10000000000)
    { // 10s check time for 快休市时撤单
        if (_dominantMap.size() > 0)
        {
            if (auto pDominant = _dominantMap.begin()->second->pDominant; pDominant)
            {
                _isNearClose = checkNearMarketClose(pDominant->exchangeId);
            }
            if (_isNearClose)
            {
                for (auto &underInfo : _underlyingList)
                {
                    // 临近close时间，强制Pause
                    if (RunningStatus::Pause != underInfo.paras.runningStatus)
                    {
                        underInfo.paras.runningStatus = RunningStatus::Pause;
                        STRATEGY_LOG_WARN(_logger, "临近休市强制pause, instrumentid: " << underInfo.dominantId);
                    }

                    // 撤单
                    if (underInfo.paras.endMM && underInfo.selfAliveOrderMap.size() > 0)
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

// add for DominantQueueMaker

std::tuple<double, int, int> DominantQueueMaker::UnderlyingInfo::updateSignal(VolumeType bidVolume, VolumeType askVolume)
{
    // 盘口挂撤信号生成
    double imbRatio = NAN;
    int mmSignal = 0;
    int cancelSignal = 0;
    if (bidVolume == 0 && askVolume == 0)
    {
        imbRatio = 0.0;
    }
    else
    {
        imbRatio = 1.0 * (bidVolume - askVolume) / (bidVolume + askVolume);
    }

    if (imbRatio > paras.mmThresh)
    {
        mmSignal = 1;
    }
    else if (imbRatio < -paras.mmThresh)
    {
        mmSignal = -1;
    }
    else
    {
        mmSignal = 0;
    }

    if (imbRatio < paras.cancelThresh)
    {
        cancelSignal = 1;
    }
    else if (imbRatio > -paras.cancelThresh)
    {
        cancelSignal = -1;
    }
    else
    {
        cancelSignal = 0;
    }
    return {imbRatio, mmSignal, cancelSignal};
}

bool DominantQueueMaker::UnderlyingInfo::orderExist(PriceType price_)
{
    for (auto &[_, pOrder] : selfAliveOrderMap)
    {
        auto epsilon = EPSILON_FOR_EQUALITY_COMPARISON;
        if (auto pIns = pOrder->pInstrument)
        {
            epsilon = 0.5 * pIns->minimumTick;
        }
        if (abs(pOrder->price - price_) < epsilon)
        {
            LOG4CPLUS_INFO(*pLogger, "order Exist: " << pOrder->instrumentId << ", " << pOrder->price << ", " << pOrder->longShort);
            return true;
        }
    }
    return false;
}

void DominantQueueMaker::onHedge(UnderlyingInfo &underInfo_, PriceType askP, PriceType bidP)
{
    // log信息放在后面 主链路后面
    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("totalDelta", underInfo_.totalDelta);
    STRATEGY_ASYNC_MKV_LOG_ADD("targetDelta", underInfo_.paras.targetDelta);
    STRATEGY_ASYNC_MKV_LOG_ADD("isAggressiveHedge", underInfo_.paras.isAggressiveHedge);
    STRATEGY_ASYNC_MKV_LOG_ADD("askP", askP);
    STRATEGY_ASYNC_MKV_LOG_ADD("bidP", bidP);
    STRATEGY_ASYNC_MKV_LOG_END("onHedge");

    // 但凡一边没有行情就跳出
    if (isnan(bidP) || isnan(askP))
    {
        return;
    }
    double reducedDelta = underInfo_.totalDelta - underInfo_.paras.targetDelta;

    if (underInfo_.paras.isAggressiveHedge && (askP - bidP < 1.5 * underInfo_.priceTick))
    {
        double hedgeSize = min<double>(abs(reducedDelta), underInfo_.paras.lots);
        if (reducedDelta > 0 && underInfo_.canSendAskOrder())
        {
            sendVolumeOrder(underInfo_, bidP, LongShort::SHORT_, hedgeSize, MatchCondition::FAK, "hedge");
        }
        else if (reducedDelta < 0 && underInfo_.canSendBidOrder())
        {
            sendVolumeOrder(underInfo_, askP, LongShort::LONG_, hedgeSize, MatchCondition::FAK, "hedge");
        }
    }
    else
    {
        if (reducedDelta > 0 && !underInfo_.orderExist(askP) && underInfo_.canSendAskOrder())
        {
            sendVolumeOrder(underInfo_, askP, LongShort::SHORT_, underInfo_.paras.lots, MatchCondition::GFD, "balance");
        }
        else if (reducedDelta < 0 && !underInfo_.orderExist(bidP) && underInfo_.canSendBidOrder())
        {
            sendVolumeOrder(underInfo_, bidP, LongShort::LONG_, underInfo_.paras.lots, MatchCondition::GFD, "balance");
        }
    }
}

void DominantQueueMaker::processMarketDatas()
{
    _currentTriggerEvent = TriggerEvent::MarketData;

    while (auto marketData = _marketDataReader.read())
    {
        auto pIns = marketData->pInstrument;
        if (!pIns) continue;
        // _dominantMap 主力铺单的策略
        if (auto it = _dominantMap.find(pIns); it != _dominantMap.cend())
        {
            STRATEGY_LOG_INFO(_logger, "processMarketDatas:" << ::toString(*marketData));

            auto &underlyingInfo = *it->second;

            if (underlyingInfo.selfAliveOrderMap.size() + underlyingInfo.pDominant->totalCancelCount >=
                min<int>(underlyingInfo.paras.maxCancelCnt, underlyingInfo.pDominant->maxTotalCancelCount))
            {
                // 在途单 + 总撤单次数超限, 策略停止
                underlyingInfo.paras.runningStatus = RunningStatus::Stop;
                STRATEGY_LOG_WARN(_logger, "在途单数超过剩余可撤单数, 策略停止, insid=" << underlyingInfo.dominantId
                                                                                        << " selfAliveOrderMap.size=" << underlyingInfo.selfAliveOrderMap.size()
                                                                                        << " paras.maxCancelCnt=" << underlyingInfo.paras.maxCancelCnt
                                                                                        << " maxTotalCancelCount=" << underlyingInfo.pDominant->maxTotalCancelCount
                                                                                        << " totalCancelCount=" << underlyingInfo.pDominant->totalCancelCount);
                continue;
            }

            // 临近闭市时间, 策略暂停
            if (_isNearClose)
            {
                underlyingInfo.paras.runningStatus = RunningStatus::Pause;
                STRATEGY_LOG_WARN(_logger, "_isNearClose:" << _isNearClose);

                // 策略暂停是否需要撤单
                // 定时任务去撤单 不需要在这个地方进行撤单
                continue;
            }

            if (underlyingInfo.paras.runningStatus == RunningStatus::Pause ||
                underlyingInfo.paras.runningStatus == RunningStatus::Stop)
            {
                STRATEGY_LOG_WARN(_logger, "runningStatus=" << static_cast<int>(underlyingInfo.paras.runningStatus) << " stop");
                continue;
            }

            // 撤单逻辑
            auto &ask0 = marketData->asks[0];
            auto &bid0 = marketData->bids[0];

            if (bid0->volume == 0 || ask0->volume == 0)
            {
                // todo2 问题 如果两个量为0的情况下 在这个地方拦截 updateSignal中更新mmSignal=0的逻辑走不到
                /**
                 * @brief 
                 * 涨跌停的控制
                 */
                continue;
            }

            // underlyingInfo.updateSignal(bid0->volume, ask0->volume);
            const auto vals = underlyingInfo.updateSignal(bid0->volume, ask0->volume);
            auto imbRatio = std::get<0>(vals);
            auto mmSignal = std::get<1>(vals);
            auto cancelSignal = std::get<2>(vals);

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("underlyingId", underlyingInfo.underlyingId);
            STRATEGY_ASYNC_MKV_LOG_ADD("totalDelta", underlyingInfo.totalDelta);
            STRATEGY_ASYNC_MKV_LOG_ADD("targetDelta", underlyingInfo.paras.targetDelta);
            STRATEGY_ASYNC_MKV_LOG_ADD("maxDelta", underlyingInfo.paras.maxDelta);
            STRATEGY_ASYNC_MKV_LOG_ADD("imbRatio", imbRatio);
            STRATEGY_ASYNC_MKV_LOG_ADD("mmThresh", underlyingInfo.paras.mmThresh);
            STRATEGY_ASYNC_MKV_LOG_ADD("cancelThresh", underlyingInfo.paras.cancelThresh);
            STRATEGY_ASYNC_MKV_LOG_ADD("mmSignal", mmSignal);
            STRATEGY_ASYNC_MKV_LOG_ADD("cancelSignal", cancelSignal);
            STRATEGY_ASYNC_MKV_LOG_END("updateSignal");

            double reducedDelta = underlyingInfo.totalDelta - underlyingInfo.paras.targetDelta;

            if (reducedDelta > underlyingInfo.paras.maxDelta)
            {
                auto cancelPrice = bid0->price - (underlyingInfo.paras.cancelLayer - 1) * underlyingInfo.priceTick;
                STRATEGY_LOG_INFO(_logger, "cancelLayer: " << underlyingInfo.paras.cancelLayer << ", cancelPrice:" << cancelPrice);
                for (auto &[_, pOrder] : underlyingInfo.selfAliveOrderMap)
                {
                    // 撤买方向单
                    if (pOrder->longShort == LongShort::LONG_ && pOrder->price > cancelPrice - 0.5 * underlyingInfo.priceTick)
                    {
                        easyDeleteOrder(*pOrder);
                    }
                }
                // 撤单之后为什么hedge todo
                onHedge(underlyingInfo, ask0->price, bid0->price);
            }
            else if (reducedDelta < -underlyingInfo.paras.maxDelta)
            {
                // < -maxDelta
                auto cancelPrice = ask0->price + (underlyingInfo.paras.cancelLayer - 1) * underlyingInfo.priceTick;
                STRATEGY_LOG_INFO(_logger, "cancelLayer: " << underlyingInfo.paras.cancelLayer << ", cancelPrice:" << cancelPrice);

                for (auto &[_, pOrder] : underlyingInfo.selfAliveOrderMap)
                {
                    // 撤卖方向单
                    if (pOrder->longShort == LongShort::SHORT_ && pOrder->price < cancelPrice + 0.5 * underlyingInfo.priceTick)
                    {
                        easyDeleteOrder(*pOrder);
                    }
                }
                onHedge(underlyingInfo, ask0->price, bid0->price);
            }
            else
            {
                // maxPos范围内, 反signal 盘口撤单
                for (auto &[_, pOrder] : underlyingInfo.selfAliveOrderMap)
                {
                    if ((reducedDelta >= 0) && (cancelSignal == 1) && (abs(pOrder->price - bid0->price) < EPSILON_FOR_EQUALITY_COMPARISON))
                    {
                        easyDeleteOrder(*pOrder);
                    }

                    if ((reducedDelta <= 0) && (cancelSignal == -1) && (abs(pOrder->price - ask0->price) < EPSILON_FOR_EQUALITY_COMPARISON))
                    {
                        easyDeleteOrder(*pOrder);
                    }
                }

                // 盘口单
                if (underlyingInfo.paras.activeFlag)
                {
                    if (mmSignal == 1 && !underlyingInfo.orderExist(bid0->price) && underlyingInfo.canSendBidOrder())
                    {
                        sendVolumeOrder(underlyingInfo, bid0->price, LongShort::LONG_, underlyingInfo.paras.lots, MatchCondition::GFD, "activeMM");
                    }
                    if (mmSignal == -1 && !underlyingInfo.orderExist(ask0->price) && underlyingInfo.canSendAskOrder())
                    {
                        sendVolumeOrder(underlyingInfo, ask0->price, LongShort::SHORT_, underlyingInfo.paras.lots, MatchCondition::GFD, "activeMM");
                    }
                }
            }

            // 挂单逻辑

            PriceType myBid0 = round2Tick(
                bid0->price - (underlyingInfo.paras.orderStart - 1) * underlyingInfo.priceTick,
                underlyingInfo.paras.orderInterval * underlyingInfo.priceTick,
                RoundPolicy::RoundDown);

            PriceType myAsk0 = round2Tick(
                ask0->price + (underlyingInfo.paras.orderStart - 1) * underlyingInfo.priceTick,
                underlyingInfo.paras.orderInterval * underlyingInfo.priceTick,
                RoundPolicy::RoundUp);

            auto lowerLimit = pIns->lowerLimit;
            auto upperLimit = pIns->upperLimit;
            auto halfTick = pIns->minimumTick * 0.5;
            for (int i = 0; i < underlyingInfo.paras.orderLayer; i++)
            {
                double myBid = myBid0 - i * underlyingInfo.paras.orderInterval * underlyingInfo.priceTick;
                double myAsk = myAsk0 + i * underlyingInfo.paras.orderInterval * underlyingInfo.priceTick;

                if (reducedDelta <= underlyingInfo.paras.maxDelta
                    && (myBid > lowerLimit - halfTick)
                    && underlyingInfo.canSendBidOrder()
                    && !underlyingInfo.orderExist(myBid)
                    )
                {
                    sendVolumeOrder(underlyingInfo, myBid, LongShort::LONG_, underlyingInfo.paras.lots, MatchCondition::GFD, "MM");
                }
                if (reducedDelta >= -underlyingInfo.paras.maxDelta
                    && (myAsk < upperLimit + halfTick)
                    && underlyingInfo.canSendAskOrder()
                    && !underlyingInfo.orderExist(myAsk)
                    )
                {
                    sendVolumeOrder(underlyingInfo, myAsk, LongShort::SHORT_, underlyingInfo.paras.lots, MatchCondition::GFD, "MM");
                }
            }
        }
    }
}

void DominantQueueMaker::processMessage(Order const &order_)
{
    _currentTriggerEvent = TriggerEvent::OrderFeed;
    auto pIns = order_.pInstrument;
    if (!pIns)
    {
        return;
    }

    if (auto it = _dominantMap.find(pIns); it != _dominantMap.cend())
    {
        pushLogForStrategy(_logger, order_, "processMessage Order:", __LINE__, 0, OMM_INFO_LOG_LEVEL);

        auto &underlyingInfo = *it->second;

        auto feedIt = _orderFeedsByInternalOrderId.find(order_.strategyLocalId);
        if (feedIt == _orderFeedsByInternalOrderId.cend())
        {
            pushLogForStrategy(_logger, order_, "找不到原订单, order:", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
            return;
        }

        auto &oldOrder = feedIt->second;
        auto &selfAliveOrderMap = underlyingInfo.selfAliveOrderMap;

        auto newTradedVolume = max(order_.volumeTraded, oldOrder.volumeTraded) - oldOrder.volumeTraded;
        if (newTradedVolume > 0 && underlyingInfo.paras.runningStatus != RunningStatus::Stop)
        {
            STRATEGY_LOG_INFO(
                _logger,
                "onOrderTrade: " << order_.instrumentId << ", " << newTradedVolume << ", "
                                    << order_.price << ", " << order_.longShort);

            underlyingInfo.totalDelta += (order_.longShort == LongShort::LONG_) ? newTradedVolume : -newTradedVolume;

            double reducedDelta = underlyingInfo.totalDelta - underlyingInfo.paras.targetDelta;

            if (reducedDelta > underlyingInfo.paras.maxDelta)
            {
                STRATEGY_LOG_INFO(_logger, "onOrderTrade reducedDelta > maxDelta");
                for (auto &[_, pOrder] : selfAliveOrderMap)
                {
                    if (pOrder->longShort == LongShort::LONG_ && (pOrder->price > (order_.price - underlyingInfo.paras.cancelLayer * underlyingInfo.priceTick - 0.5 * underlyingInfo.priceTick)))
                    {
                        easyDeleteOrder(*pOrder);
                    }
                }
            }
            else if (reducedDelta < -underlyingInfo.paras.maxDelta)
            {
                STRATEGY_LOG_INFO(_logger, "onOrderTrade reducedDelta < -maxDelta");
                for (auto &[_, pOrder] : selfAliveOrderMap)
                {
                    if (pOrder->longShort == LongShort::SHORT_ && (pOrder->price <= order_.price + underlyingInfo.paras.cancelLayer * underlyingInfo.priceTick + 0.5 * underlyingInfo.priceTick))
                    {
                        easyDeleteOrder(*pOrder);
                    }
                }
            }

            if (underlyingInfo.paras.iocFlag)
            {
                STRATEGY_LOG_INFO(_logger, "ioc trigger!");
                auto lowerLimit = pIns->lowerLimit;
                auto upperLimit = pIns->upperLimit;
                double bid0 = NAN;
                double ask0 = NAN;
                auto pMd = pIns->pMarketData;
                if (pMd)
                {
                    // 踢单后的行情 还是原始行情 原始行情
                    bid0 = pMd->bids[0]->price;
                    ask0 = pMd->asks[0]->price;
                }
                if (order_.longShort == LongShort::LONG_ && reducedDelta > 0)
                {
                    double iocSellP = order_.price + underlyingInfo.paras.iocPrice * underlyingInfo.priceTick;
                    // todo 涨跌停判断 另外不能跨越盘口(孟超)
                    // 卖价不可以小于ask0
                    // 买价不可以大于bid0
                    iocSellP = min(max(ask0, iocSellP), upperLimit);
                    if (!underlyingInfo.orderExist(iocSellP) && underlyingInfo.canSendAskOrder())
                    {
                        sendVolumeOrder(underlyingInfo, iocSellP, LongShort::SHORT_, newTradedVolume, MatchCondition::GFD, "reverse");
                    }
                }
                else if (order_.longShort == LongShort::SHORT_ && reducedDelta < 0)
                {
                    double iocBuyP = order_.price - underlyingInfo.paras.iocPrice * underlyingInfo.priceTick;
                    iocBuyP = max(min(bid0, iocBuyP), lowerLimit);
                    // todo 涨跌停判断
                    if (!underlyingInfo.orderExist(iocBuyP) && underlyingInfo.canSendBidOrder())
                    {
                        sendVolumeOrder(underlyingInfo, iocBuyP, LongShort::LONG_, newTradedVolume, MatchCondition::GFD, "reverse");
                    }
                }
            }
        }
        oldOrder = order_;

        switch (getSimpleOrderStatus(&order_))
        {
        case SimpleOrderStatus::Terminated:
        {
            auto iter = selfAliveOrderMap.find(order_.strategyLocalId);
            if (iter != selfAliveOrderMap.end())
            {
                selfAliveOrderMap.erase(iter);
            }
        }
        break;
        default:
            if (selfAliveOrderMap.find(order_.strategyLocalId) == selfAliveOrderMap.end())
            {
                selfAliveOrderMap.emplace(order_.strategyLocalId, &(feedIt->second));
                STRATEGY_LOG_DEBUG(_logger, "新增在途单, strategyLocalId=" << order_.strategyLocalId);
            }
            break;
        }
    }
}

void DominantQueueMaker::processMessage(Trade const &trade_)
{
    _currentTriggerEvent = TriggerEvent::TradeFeed;
    STRATEGY_LOG_INFO(logger, "processTrades:" << trade_);
    auto pIns = trade_.pInstrument;
    if (!pIns)
    {
        return;
    }

    // 统计同一品种非本策略delta
    // ?? 收品种的trade
    if (auto it = _underlyingMap.find(pIns->underlyingId); it != _underlyingMap.cend())
    {
        if (auto &underInfo = *it->second; underInfo.paras.runningStatus != RunningStatus::Stop)
        {
            double tradedDelta = (trade_.longShort == LongShort::LONG_ ? trade_.delta * trade_.volumeTraded : -trade_.delta * trade_.volumeTraded);
            underInfo.totalDelta += tradedDelta;
            STRATEGY_LOG_DEBUG(logger, "processTrades, tradedDelta:" << tradedDelta << " totalDelta:" << underInfo.totalDelta);
        }
    }
}

// add for DominantQueueMaker end
