#include <configuru.hpp>

#include "FutureTakerStrategy.h"
#include "OrderService.h"
//#include "RiskService.h"
#include "InstrumentManager.h"
//#include "TradingTimeManager.h"
#include "OptionPricingUtility.h"

using namespace std;
using namespace chrono;
using namespace configuru;

FutureTakerStrategy::FutureTakerStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_, isAffinity)
{
    //parameters_ = parameters_;
    setParameters(parameters_);
    
}

FutureTakerStrategy::InstrumentInfo::InstrumentInfo(char instrumentId_[CHAR_SMALL_SIZE], int level_, log4cplus::Logger* pLogger_, Instrument *pInstrument_)
{
    strcpy(instrumentId, instrumentId_);
    level = level_;
    pLogger = pLogger_;
    pInstrument = pInstrument_;
}

string FutureTakerStrategy::InstrumentInfo::toString() const
{
    stringstream ss;
    ss << instrumentId // 0 品种名
        << _instrumentDelimeter << paras._maxPos // 1
        << _instrumentDelimeter << paras._signalWindow // 2
        << _instrumentDelimeter << paras._stopProfitTick // 3
        << _instrumentDelimeter << paras._stopLossTick // 4
        << _instrumentDelimeter << paras._stopLossTime // 5
        << _instrumentDelimeter << paras._useReverseTickHedge //6
        << _instrumentDelimeter << paras._useReverseDetectHedge //7
        << _instrumentDelimeter << paras._edge // 8
        << _instrumentDelimeter << paras._validVolume // 9
        << _instrumentDelimeter << paras._effectiveInterval; // 10
    return ss.str();
}

double FutureTakerStrategy::LoopArray::arithmeticLastMean(int n) {
    double sum = 0, am;
    for (int i = this->iend() - n; i < this->iend(); ++i) {
        sum = sum + (*this)[i];
    }
    am = sum / n;
    return am;
}

string FutureTakerStrategy::getInstrumentParas() const
{
    stringstream ss;
    for (auto& pair : _instrumentMap)
    {
        auto instrumentInfo = pair.second;
        ss << instrumentInfo->toString() << _delimeter;
    }
    return ss.str();
}

string FutureTakerStrategy::getParameters() const
{
    stringstream ss;
    ss << getInstrumentParas();

    return ss.str();
}

void FutureTakerStrategy::InstrumentInfo::setString(string const& str_)
{
    try
    {
        stringstream ss;
        ss.str(str_);
        string value;
        getline(ss, value, _instrumentDelimeter); // ;
        if (!ss) return;
        paras._maxPos = stoi(value);//1
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._signalWindow = stoi(value);//2
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._stopProfitTick = stoi(value);//3
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._stopLossTick = stoi(value);//4
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._stopLossTime = stoi(value);//5
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._useReverseTickHedge = stoi(value);//6
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._useReverseDetectHedge = stoi(value);//7
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._edge = stoi(value);//8
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._validVolume = stoi(value);//9
        getline(ss, value, _instrumentDelimeter);
        if (!ss) return;
        paras._effectiveInterval = stoi(value);//10
    }
    catch (exception const& e)
    {
		STRATEGY_ASYNC_LOG_ERROR(*pLogger, "读取参数时出错:", e.what());
    }
    catch (...)
    {
		STRATEGY_ASYNC_LOG_ERROR(*pLogger, "读取参数时出错:无");
    }
}

void FutureTakerStrategy::setInstrumentParas(std::string const& str_)
{
    //str_: i2301^2^2^2^2^2;i2210^1^1^1^1^1   
    // static const char _delimeter = INNER_LEVEL_1_DELIMINATOR; // ;
	// static const char _instrumentDelimeter = INNER_LEVEL_2_DELIMINATOR; // ^
	// static const char _innerInstrumentDelimeter = INNER_LEVEL_3_DELIMINATOR; // ~

    stringstream ss;
    ss.str(str_);
    string instrumentPage;
    while (getline(ss, instrumentPage, _delimeter))
    {
        stringstream instrumentSS; //i2301^2^2^2^2^2
        instrumentSS.str(instrumentPage);
        string instrumentId, instrumentStr;
        getline(instrumentSS, instrumentId, _instrumentDelimeter); // ^
        getline(instrumentSS, instrumentStr, _delimeter);

        STRATEGY_ASYNC_LOG_INFO(_logger, "setInstrumentParas",  "instrumentStr=" + instrumentStr + ", instrumentId=" + instrumentId);

        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto size = InstrumentManager::getInstance().getInstrumentsSize();
        if (auto index = hashInstrumentId(instrumentId); index >= 0 && index < size)
        {   
            auto ins = &instruments[index];
            _instrumentList.emplace_back(ins->instrumentId, _level, &_logger, ins);
            _instrumentList.back().setString(instrumentStr);
        }
    }
}

void FutureTakerStrategy::setParameters(string const& paramStr_)
{
    //paramStr_: i2301^2^2^2^2^2;i2210^1^1^1^1^1   
    try
    {   
        _instrumentList.clear();
        _instrumentMap.clear();

        stringstream ss;
        ss.str(paramStr_); //
        if (!ss) return;
        setInstrumentParas(paramStr_);
        for (auto& insInfo : _instrumentList)
        {
            _instrumentMap[insInfo.pInstrument] = &insInfo;
        }
        
    }
    catch (exception const& e)
    {
        STRATEGY_ASYNC_LOG_ERROR(_logger, "读取参数时出错", e.what());
    }
    catch (...)
    {
        STRATEGY_ASYNC_LOG_ERROR(_logger, "读取参数时出错:无");
    }
}

void FutureTakerStrategy::setQuickParameters(string const& paramStr_)
{
	try
	{
        stringstream ss;
	}
	catch (exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取快速参数时出错", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取快速参数时出错:无");
	}
}

bool FutureTakerStrategy::initStrategyJobs()
{
    STRATEGY_ASYNC_LOG_ERROR(_logger, "Start initStrategyJobs! Params", getParameters());
    
	if (_instrumentMap.size() < 1)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "添加的合约少于一个！");
		return false;
	}

    //_instrumentList.clear();
    //auto instruments = InstrumentManager::getInstance().getInstruments();
    // set<string> instrumentSet{};
    // for (auto index : _appliedInstruments)
    // {
    //     if (auto& ins = instruments[index]; instrumentSet.find(ins.instrumentId) == instrumentSet.cend())
    //     {
    //         _instrumentList.emplace_back(InstrumentInfo{ ins.instrumentId, _level, &_logger, &ins});
    //         instrumentSet.insert(ins.instrumentId);
    //     }
    // }

    // _instrumentMap.clear();
    //set<string> instrumentSet{};
    // for (auto& insInfo : _instrumentList)
    // {
    //     _instrumentMap[insInfo.instrumentId] = &insInfo;
    // }
    /*
    for (auto index : _appliedInstruments)
    {
        if (auto& ins = instruments[index]; instrumentSet.find(ins.instrumentId) == instrumentSet.cend())
        {
            _instrumentMap[ins.instrumentId] = &InstrumentInfo{ ins.instrumentId, _level, &_logger }; //储存 所有应用的合约
            instrumentSet.insert(ins.instrumentId);
        }
    }
    */
    
    for (auto& ins : _instrumentMap)
    {  //参照py， 从数据库里面拿
        //ins.second->lastMaker = 0;
        ins.second->_mbid_list.reset();
        ins.second->_mask_list.reset();
        ins.second->_hedgeTimes = 0;
        ins.second->_deltaOnGoing = 0;
    }

	estimatedCardTime = chrono::system_clock::now();

	Feed feed;
	while(_feedQueue.try_dequeue(feed));

	while (_tradeFeedQueueOtherPortfolio.try_dequeue(feed));

    OrderService::getInstance().registerOrderListener(this);
	OrderService::getInstance().registerTradeListener(this);

	//auto instruments = InstrumentManager::getInstance().getInstruments();

    _pBaseInstrument = nullptr;

	for (auto &pair : _instrumentMap)
	{
		auto pInstrument = pair.first;
        auto instrumentInfo = pair.second;

		// if (
        //     (!pInstrument->pBaseInstrument) || 
        //     (_pBaseInstrument && pInstrument->pBaseInstrument != _pBaseInstrument)
        //     )
		// {
		//     STRATEGY_ASYNC_LOG_ERROR(_logger, "BaseInstrument未填写或不一致！");
		//     return false;
		// }
		// else
		// {
        //     _pBaseInstrument = pInstrument->pBaseInstrument;
		// }

        // 适配dev分支
		if ((pInstrument->pExpiry && pInstrument->pExpiry->pBaseInstrument))
		{
            if (_pBaseInstrument && pInstrument->pExpiry->pBaseInstrument != _pBaseInstrument)
            {
                // _pBaseInstrument = nullptr;
                STRATEGY_ASYNC_LOG_ERROR(_logger, "BaseInstrument不一致！");
                return false;
            }
			_pBaseInstrument = pInstrument->pExpiry->pBaseInstrument;
		}
		else
		{
			// _pBaseInstrument = nullptr;
            STRATEGY_ASYNC_LOG_ERROR(_logger, "BaseInstrument未填写！");
		    return false;
		}
		// 适配dev分支 end

		_pauseCount = -1;
        _rCount = 0;
        _fair_refer_on_trade_flag = false;
        _refer_trade_after_firstPack = false;
        _isReferChanging = false;



        instrumentInfo->_net = 0; //maker 相关
        _netRefer = 0; //refer 相关

        instrumentInfo->_avg = 0; //maker 相关, TODO 刚启动的时候avg = 0但是有持仓
        instrumentInfo->_tickSize = pInstrument->minimumTick; //maker 相关
        instrumentInfo->_lots = pInstrument->lots[_level]; //maker 相关
        instrumentInfo->_maxPos = pInstrument->lots[_level]; //maker 相关
        //_mu = pInstrument->instrumentMultiplier;
        _isQuoting = true;
        
        // _referTickSize = pInstrument->pBaseInstrument->minimumTick; //refer 相关
        _referTickSize = pInstrument->pExpiry->pBaseInstrument->minimumTick; //refer 相关
        
        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("maker", pInstrument->instrumentId);
        STRATEGY_ASYNC_MKV_LOG_ADD("refer", _pBaseInstrument ? _pBaseInstrument->instrumentId : "");
        STRATEGY_ASYNC_MKV_LOG_ADD("net", instrumentInfo->_net);
        STRATEGY_ASYNC_MKV_LOG_END("init");
	}
    makers.clear();
    maker.clear();
    refer.clear();
    lastRefer.clear();
	_marketDataReader.readLast();
    _volatilityReader.readLast();
    STRATEGY_ASYNC_LOG_INFO(_logger, "End initStrategyJobs! Params Result", getParameters());
	return true;
}

bool FutureTakerStrategy::doCancelAll()
{
    return true;
}

bool FutureTakerStrategy::cleanUpStrategyJobs()
{
    STRATEGY_ASYNC_LOG_INFO(_logger, "cleanUpStrategyJobs...");
	STRATEGY_ASYNC_LOG_INFO(_logger, "Start Deleting Orders...");

	Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}
    //auto ret = doCancelAll(); 全是FAK，不需要撤单
    bool ret = true;
    if (!ret)
    {
        this_thread::sleep_for(10ms);
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}

        //ret = doCancelAll();
    }

    if (ret)
    {
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Deleting Orders...");

        _orderFeedsByInternalOrderId.clear();
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Clearing OrderMap...");
        _quoteFeedsByInternalQuoteId.clear();
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Clearing QuoteMap...");
        OrderService::getInstance().unregisterTradeListener(this);
        OrderService::getInstance().unregisterOrderListener(this);
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Cleaning-up...");
    }
    return ret;
}

void FutureTakerStrategy::processMarketDatas() //onTick
{

    bool md_found = false;
    while (auto marketData = _marketDataReader.read())
    {
        if (!marketData->pInstrument) continue;
        
        if (auto it = _instrumentMap.find(marketData->pInstrument); it != _instrumentMap.cend()) //onTickMaker
        {
            md_found = true;
            maker = FutureUtils::transferMarketData(marketData);
            makers[maker.pInstrument] = maker;
            makerMDTime = system_clock::now();
            if (marketData->pInstrument->exchangeId != ExchangeId::DCE)            {
                estimatedCardTime = makerMDTime; //网卡行情抖动情况正常，在可接受范围内到达
            }
            pushLogForStrategy(_logger, *marketData, "做市合约行情: ", __LINE__, getNowTimeNs());
            onTickMaker(maker);
            //onRecordBasis(maker, true);
            
            it->second->lastMaker = maker;
        }
        

        if (_pBaseInstrument && (marketData->pInstrument == _pBaseInstrument)) //onTickRefer
        {
            md_found = true;
            refer = FutureUtils::transferMarketData(marketData);
            referMDTime = system_clock::now();
            if (_pBaseInstrument->exchangeId != ExchangeId::DCE)             {
                estimatedCardTime = referMDTime; //网卡行情抖动情况正常，在可接受范围内到达
            }
            pushLogForStrategy(_logger, *marketData, "主力合约行情: ", __LINE__, getNowTimeNs());
            if (_refer_trade_after_firstPack && _pBaseInstrument->exchangeId == ExchangeId::DCE) {
                _isReferChanging = false; //规避大商所由于行情20ms延迟，refer_trade之后来
            }
            else {
                _isReferChanging = true;
                _fair_refer_on_trade_flag = false; //直到新的refer行情来，并且firstPacket之后没有收到过refer成交，则refer行情有效，否则一直使用探测到的refer trade price。
                onTickRefer(refer);
                //onRecordBasis(refer, false);
            }
            
            _rCount++;
            //lastRefer.timepoint = steady_clock::now();
            lastRefer = refer;
            referFilter(refer);
        }

        // 适用于大商所期货
        // 针对网卡行情有特殊的处理逻辑，对于网卡行情来说marketData->pInstrument是无效的
        // 因为网卡行情对应的合约是不在合约数组中管理的
        // if (_pBaseInstrument && (marketData->instrumentId == "firstpacket")) //dce才有firstpacket
		if (_pBaseInstrument && (strcmp(marketData->instrumentId, "firstpacket") == 0)) //dce才有firstpacket
        {
            md_found = true;
            //STRATEGY_ASYNC_LOG_INFO(_logger, "网卡行情: ");
            cardMDTime = system_clock::now();
            estimatedCardTime = cardMDTime; //网卡行情抖动情况正常，在可接受范围内到达
            _refer_trade_after_firstPack = false;
        }
        if (md_found) break;
    }
}

void FutureTakerStrategy::onTickRefer(FutureUtils::TransferedMarketData tick) {
    
    for (auto& pair : _instrumentMap)
    {
        auto pInstrument = pair.first;
        auto instrumentInfo = pair.second;
        PriceType bidP = NAN;
        PriceType askP = NAN;
        // 处理refer价宽在1个tick时, 报价上下动的情况, 趋势反转
        //if (instrumentInfo->_net >= instrumentInfo->_maxPos){ //有仓位state, 需要对冲
        if (instrumentInfo->_net > 0) 
        {
            if (instrumentInfo->paras._useReverseTickHedge
            && tick.ask_price[0]-tick.bid_price[0]==instrumentInfo->_tickSize 
            && lastRefer.ask_price[0] - lastRefer.bid_price[0]==instrumentInfo->_tickSize 
            && lastRefer.bid_price[0]>tick.bid_price[0] ){ // refer bid 往下, signal = -1
                askP = max(instrumentInfo->lastMaker.bid_price[0] , instrumentInfo->_avg - instrumentInfo->_hedgeTimes* instrumentInfo->_tickSize); //趋势反转
                //avg - _hedgeTimes个tick, 如果是亏的, 就不断等tick, 赚的就对价打过去
                _comments = "Hedge";
                instrumentInfo->_hedgeTimes+=1;
                STRATEGY_ASYNC_LOG_INFO(_logger, "onTickRefer Hedge. _hedgeTimes", instrumentInfo->_hedgeTimes);
            }
        }
        //else if (instrumentInfo->_net <= -instrumentInfo->_maxPos){ //有仓位state, 需要对冲
        else if (instrumentInfo->_net < 0) 
        {
            if (instrumentInfo->paras._useReverseTickHedge
            && tick.ask_price[0]-tick.bid_price[0]==instrumentInfo->_tickSize 
            && lastRefer.ask_price[0] - lastRefer.bid_price[0]==instrumentInfo->_tickSize 
            && lastRefer.ask_price[0]<tick.ask_price[0] ){ // refer ask 往上, signal = 1
                bidP = min(instrumentInfo->lastMaker.ask_price[0], instrumentInfo->_avg + instrumentInfo->_hedgeTimes* instrumentInfo->_tickSize); //趋势反转
                _comments = "Hedge";
                instrumentInfo->_hedgeTimes+=1;
                STRATEGY_ASYNC_LOG_INFO(_logger, "onTickRefer Hedge. _hedgeTimes", instrumentInfo->_hedgeTimes);
            }
        }
            
        if (!isnan(askP) || !isnan(bidP)){
            taking(bidP, askP, pInstrument);
        }
    }
}

void FutureTakerStrategy::onTickMaker(FutureUtils::TransferedMarketData tick)
{
    // basis放入onRecordBasis中处理
    auto instrumentInfo = _instrumentMap[tick.pInstrument];
    instrumentInfo->_mbid_list.push(tick.bid_price[0]);
    instrumentInfo->_mask_list.push(tick.ask_price[0]);
    // 合约参数
    int stopProfitTick = instrumentInfo->paras._stopProfitTick;
    int stopLossTick = instrumentInfo->paras._stopLossTick;
    int stopLossTime = instrumentInfo->paras._stopLossTime;


    auto nowTime = system_clock::now();
    PriceType bidP = NAN;
    PriceType askP = NAN;

    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("instr", tick.instrumentId);
    STRATEGY_ASYNC_MKV_LOG_ADD("net", instrumentInfo->_net);
    STRATEGY_ASYNC_MKV_LOG_ADD("avg", instrumentInfo->_avg);
    STRATEGY_ASYNC_MKV_LOG_END("onTickMaker");

    // 与onTickRefer区别, 这里看止盈止损是否触发
    //if (instrumentInfo->_net >= instrumentInfo->_maxPos){ // 有仓位state，需要对冲
    if (instrumentInfo->_net > 0) 
    {
        bidP = NAN;
        if  (tick.bid_price[0] >= instrumentInfo->_avg + stopProfitTick * instrumentInfo->_tickSize){
            askP = tick.bid_price[0]; // 止盈
            _comments = "StopProfit";
        }
        else if (
            tick.bid_price[0] <= instrumentInfo->_avg - stopLossTick * instrumentInfo->_tickSize 
            && std::chrono::duration_cast<std::chrono::milliseconds>(nowTime - instrumentInfo->_positionTime).count() > stopLossTime) { //5s 后stop loss
            askP = tick.bid_price[0]; // 止损
            _comments = "StopLoss";
        }
    }
    //if (instrumentInfo->_net <= -instrumentInfo->_maxPos){
    if (instrumentInfo->_net < 0) 
    {
        askP = NAN;
        if  (tick.ask_price[0] <= instrumentInfo->_avg - stopProfitTick * instrumentInfo->_tickSize) {
            bidP = tick.ask_price[0]; //止盈
           _comments = "StopProfit";
        }
       else if (tick.ask_price[0] >= instrumentInfo->_avg + stopLossTick * instrumentInfo->_tickSize 
            && std::chrono::duration_cast<std::chrono::milliseconds>(nowTime - instrumentInfo->_positionTime).count() > stopLossTime) { //5s 后stop loss
            bidP = tick.ask_price[0]; // 止损
           _comments = "StopLoss";
       }
    }
    if (!isnan(askP) ||  !isnan(bidP)){
        taking(bidP, askP, tick.pInstrument);
    }
}
        
void FutureTakerStrategy::processMessage(Trade const& trade_) //onTrade
{
    Trade trade = trade_;
    // 当前portfolio
    {
        if (!trade.pInstrument)
        {
			if (auto index = hashInstrumentId(trade.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				trade.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}
        if (auto it = _instrumentMap.find(trade.pInstrument); it != _instrumentMap.cend())
        {
            if (trade.strategyId != _strategyId)
            {
                FutureUtils::MMTrade newTrade;
                newTrade.price = trade.tradedPrice;
                newTrade.volume = trade.volumeTraded;
                newTrade.longShort = trade.longShort;
                newTrade.pInstrument = trade.pInstrument;
                onMMTrade(newTrade);
            }
        }
        // 有可能既是做市也是主力, 这个时候得收主力成交去改变策略成员变量
        //if (trade.pInstrument == _pBaseInstrument)
        //{
                //onReferTrade(trade);
        //}
    }
}

void FutureTakerStrategy::processOtherPortfolioTrades() //onTrade2，目前仅收取refer的成交，作为信号
{
    // other portfolio
    // Trade trade;
    Feed feed;
    while (_tradeFeedQueueOtherPortfolio.try_dequeue(feed))
    {
        /*if (holds_alternative<Trade>(feed))
        {
            Trade& trade = get<Trade>(feed);
            if (trade.pInstrument == _pBaseInstrument) {
                onReferTrade(trade);
            }
        }*/
    }
}

void FutureTakerStrategy::processMessage(Order const& order_) //onOrder
{    //processOrder
    Order order = order_;

        if (!order.pInstrument)
		{
			if (auto index = hashInstrumentId(order.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
			{
				order.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
			}
		}

        if (order_.pInstrument == _pBaseInstrument)
        {
            FutureUtils::ReferTrade newTrade;
            newTrade.tradedPrice = order.price;
            newTrade.volumeTraded = order.newVolumeTraded;
            newTrade.longShort = order.longShort;
            newTrade.portfolioId = order.portfolioId;
            newTrade.triggerEvent = order.createTriggerEvent;
            if (newTrade.triggerEvent == TriggerEvent::Manual || newTrade.triggerEvent == TriggerEvent::RefDec || newTrade.triggerEvent == TriggerEvent::secondConfirmation || newTrade.triggerEvent == TriggerEvent::MM || newTrade.triggerEvent == TriggerEvent::ModHdg)
            {
                if (order.newVolumeTraded > 0 && (order.orderStatus == EXCHANGE_ORDER || order.orderStatus == FILLED))
                {
                    onReferTrade(newTrade);
                }
            }
            else if (newTrade.triggerEvent == TriggerEvent::secondConfirmationReverse)
            {
                if (order.volumeTraded == 0 && order.orderStatus == DELETED) {
                    onReferOrderReverse(newTrade);
                }
            }
        }
        //除了主力，剩下只能处理自己策略发的order的成交,可能即是主力，也是做市合约
        auto it = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
        if (it == _orderFeedsByInternalOrderId.cend())
        {
            //STRATEGY_ASYNC_LOG_ERROR(_logger, "找不到原订单, order", order);
            return;
        }
        auto& oldOrder = it->second;

        if (auto it = _instrumentMap.find(order.pInstrument); it != _instrumentMap.cend())
        {            
            auto newTradedVolume = max(order.volumeTraded, oldOrder.volumeTraded) - oldOrder.volumeTraded;
            if (newTradedVolume > 0)
            {
                FutureUtils::MMTrade newTrade;
                newTrade.price = order.price;
                newTrade.volume = newTradedVolume;
                newTrade.longShort = order.longShort;
                newTrade.pInstrument = order.pInstrument;
                onMMTrade(newTrade);
                _tradedInTick = true;
            }
            oldOrder = order;
            if (getSimpleOrderStatus(&order) == SimpleOrderStatus::Terminated)
            {
                it->second->_deltaOnGoing-= order.longShort==LongShort::LONG_? order.volumeOriginalTotal : -order.volumeOriginalTotal;
                STRATEGY_ASYNC_LOG_INFO(_logger, "after _deltaOnGoing--", it->second->_deltaOnGoing);
            }
        }
        // else if (strcmp(order.instrumentId, _pBaseInstrument->instrumentId) == 0)
        // {
        //     auto iter = _orderFeedsByInternalOrderId.find(order.strategyLocalId);
        //     if (iter == _orderFeedsByInternalOrderId.end())
        //     {
        //         pushLogForStrategy(_logger, order, "找不到原订单, order=", __LINE__, 0, OMM_ERROR_LOG_LEVEL);
        //         return;
        //     }
        //     *iter = order;
        // }
}

void FutureTakerStrategy::processMessage(Quote const& quote_) //onQuote
{
    Quote quote = quote_;
    auto it = _quoteFeedsByInternalQuoteId.find(quote.strategyLocalId);
    if (it == _quoteFeedsByInternalQuoteId.cend())
    {
        //STRATEGY_ASYNC_LOG_ERROR(_logger, "找不到原订单, quote", quote);
        return;
    }

    auto& oldQuote = it->second;
    if (!quote.pInstrument)
    {
        if (auto index = hashInstrumentId(quote.instrumentId); index >= 0 && index < InstrumentManager::getInstance().getInstrumentsSize())
        {
            quote.pInstrument = &(InstrumentManager::getInstance().getInstruments()[index]);
        }
    }
    if (auto it = _instrumentMap.find(quote.pInstrument); it != _instrumentMap.cend())
    {
        auto newBidTradedVolume = max(quote.bidSide.volumeTraded, oldQuote.bidSide.volumeTraded) - oldQuote.bidSide.volumeTraded;
        if (newBidTradedVolume > 0)
        {
            FutureUtils::MMTrade newTrade;
            newTrade.price = quote.bidSide.price;
            newTrade.volume = newBidTradedVolume;
            newTrade.longShort = LongShort::LONG_;
            newTrade.pInstrument = quote.pInstrument;
            onMMTrade(newTrade);
            _tradedInTick = true;
        }
        auto newAskTradedVolume = max(quote.askSide.volumeTraded, oldQuote.askSide.volumeTraded) - oldQuote.askSide.volumeTraded;
        if (newAskTradedVolume > 0)
        {
            FutureUtils::MMTrade newTrade;
            newTrade.price = quote.askSide.price;
            newTrade.volume = newAskTradedVolume;
            newTrade.longShort = LongShort::SHORT_;
            newTrade.pInstrument = quote.pInstrument;
            onMMTrade(newTrade);
            _tradedInTick = true;
        }
        oldQuote = quote;
        if (_pPreQuote && _pPreQuote->strategyLocalId == quote.strategyLocalId)
        {
            if (getSimpleOrderStatus(_pPreQuote) == SimpleOrderStatus::Terminated)
            {
                _pPreQuote = nullptr;
            }
        }

    }
}

void FutureTakerStrategy::processMessage(PricingFinishedMessage const* pMsg_)
{
    if (!pMsg_->pExpiry) return;

    auto pExpiry = pMsg_->pExpiry;
    PriceType bidP = NAN;
    PriceType askP = NAN;

    if (auto pIter = _instrumentMap.find(pExpiry->pFutureInstrument); pIter != _instrumentMap.cend())
    {
        auto suggestedMidPrice = pExpiry->pFutureInstrument->suggestedMidPrice;
        auto instrumentInfo = _instrumentMap[pExpiry->pFutureInstrument];
        double edge = instrumentInfo->paras._edge;

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("suggestedMidPrice", suggestedMidPrice);
        STRATEGY_ASYNC_MKV_LOG_ADD("edge",edge);
        STRATEGY_ASYNC_MKV_LOG_ADD("lastMaker.ask_price[0]", instrumentInfo->lastMaker.ask_price[0]);
        STRATEGY_ASYNC_MKV_LOG_ADD("lastMaker.bid_price[0]", instrumentInfo->lastMaker.bid_price[0]);
        STRATEGY_ASYNC_MKV_LOG_END("PricingFinishedMessage");

        if (abs(instrumentInfo->_net) > 0)
        {
            return; //对冲模式
        }
        else { //是否开仓
            if (instrumentInfo->lastMaker.ask_price[0] - suggestedMidPrice + 0.5 * edge * instrumentInfo->_tickSize < EPSILON_FOR_EQUALITY_COMPARISON)
            {
                bidP = round2Tick(suggestedMidPrice - 0.5 * edge * instrumentInfo->_tickSize, instrumentInfo->_tickSize, RoundPolicy::RoundDown);
                _comments = "Take";
            }
            if (instrumentInfo->lastMaker.bid_price[0] - suggestedMidPrice - 0.5 * edge * instrumentInfo->_tickSize > -EPSILON_FOR_EQUALITY_COMPARISON)
            {
                askP = round2Tick(suggestedMidPrice + 0.5 * edge * instrumentInfo->_tickSize, instrumentInfo->_tickSize, RoundPolicy::RoundUp);
                _comments = "Take";
            }
        }
        //报价
        if (!isnan(askP) || !isnan(bidP)) {
            taking(bidP, askP, pExpiry->pFutureInstrument);
        }
    }
}

void FutureTakerStrategy::onTrade(const Trade& trade_) //orderService回调函数
{
    try
    {
        LockFreeSPSCQueue<Feed>& tradeFeedQueueName = trade_.portfolioId==_portfolioId ? _feedQueue : _tradeFeedQueueOtherPortfolio;
        int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !tradeFeedQueueName.try_enqueue(trade_));
        if (retries >= MAX_SEND_RETRIES)
        {
            STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现超过最大尝试次数,trade", trade_);
        }
    }
    catch (std::exception const& e)
    {
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现异常.异常信息", e.what());
    }
    catch (...)
    {
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现异常.异常信息无");
    }
}

void FutureTakerStrategy::onMMTrade(FutureUtils::MMTrade trade_)
{
	auto price = trade_.price;
	auto volume = trade_.volume;
    auto  instrumentInfo = _instrumentMap[trade_.pInstrument];
    auto &_positionTime = instrumentInfo->_positionTime;
    bool maxPosPre = false;

    //if (std::abs(instrumentInfo->_net) >= instrumentInfo->_maxPos) {maxPosPre = true;}
    if (std::abs(instrumentInfo->_net) > 0) { maxPosPre = true; }

	switch (trade_.longShort)
	{
	case LongShort::LONG_:
		if (instrumentInfo->_net >= 0) //TODO MMTrade + instrumentId
		{
            instrumentInfo->_avg = (instrumentInfo->_net * instrumentInfo->_avg + volume * price) / (instrumentInfo->_net + volume);
            _positionTime = system_clock::now();
		}
		else if (volume + instrumentInfo->_net > 0)
		{
            instrumentInfo->_avg = price;
            _positionTime = system_clock::now();
		}
        // TODO
		instrumentInfo->_net += volume;
		break;
	case LongShort::SHORT_:
		if (instrumentInfo->_net <= 0)
		{
            instrumentInfo->_avg  = (-instrumentInfo->_net * instrumentInfo->_avg  + volume * price) / (-instrumentInfo->_net + volume);
            _positionTime = system_clock::now();
		}
		else if (volume - instrumentInfo->_net > 0)
		{
            instrumentInfo->_avg  = price;
            _positionTime = system_clock::now();
		}
		instrumentInfo->_net -= volume;
		break;
	default:
		break;
	}
    //if (maxPosPre && std::abs(instrumentInfo->_net) < instrumentInfo->_maxPos)
    if (maxPosPre && instrumentInfo->_net==0)
    {
        instrumentInfo->_hedgeTimes = 1;
        STRATEGY_ASYNC_LOG_INFO(_logger, "_hedgeTimes clear");
    }
    
    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("ins", trade_.pInstrument->instrumentId);
    STRATEGY_ASYNC_MKV_LOG_ADD("price", trade_.price);
    STRATEGY_ASYNC_MKV_LOG_ADD("volume", trade_.volume);
    STRATEGY_ASYNC_MKV_LOG_ADD("ls", LONG_SHORT_NAMES[trade_.longShort]);
    STRATEGY_ASYNC_MKV_LOG_ADD("net", instrumentInfo->_net);
    STRATEGY_ASYNC_MKV_LOG_ADD("avg", instrumentInfo->_avg);
    STRATEGY_ASYNC_MKV_LOG_END("maker trade");
    
	//maker = modifyMarketDataByTrade(_logger, maker, trade_);
    
	//riskEventLogicChain(RiskEvent::MakerTrade);
}

void FutureTakerStrategy::onReferTrade(const FutureUtils::ReferTrade trade_)
{
    
    
	auto volume = trade_.volumeTraded;
	auto price = trade_.tradedPrice;
    if (trade_.portfolioId == _portfolioId)
    {
        switch (trade_.longShort)
        {
        case LongShort::LONG_:
            if (_netRefer >= 0)
            {
                _avgRefer = (_netRefer * _avgRefer + volume * price) / (_netRefer + volume);
            }
            else if (volume + _netRefer > 0)
            {
                _avgRefer = price;
            }
            _netRefer += volume;
            break;
        case LongShort::SHORT_:
            if (_netRefer <= 0)
            {
                _avgRefer = (-_netRefer * _avgRefer + volume * price) / (-_netRefer + volume);
            }
            else if (volume - _netRefer > 0)
            {
                _avgRefer = price;
            }
            _netRefer -= volume;
            break;
        default:
            break;
        }
    }

    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("price", trade_.tradedPrice);
    STRATEGY_ASYNC_MKV_LOG_ADD("volumeTraded", trade_.volumeTraded);
    STRATEGY_ASYNC_MKV_LOG_ADD("ls", LONG_SHORT_NAMES[trade_.longShort]);
    STRATEGY_ASYNC_MKV_LOG_END("refer_trade");

    //手动或者主力探测的成交
    if (trade_.triggerEvent == TriggerEvent::Manual || trade_.triggerEvent == TriggerEvent::RefDec || trade_.triggerEvent == TriggerEvent::secondConfirmation || trade_.triggerEvent == TriggerEvent::MM || trade_.triggerEvent == TriggerEvent::ModHdg) {
        int signal=0;
        switch (trade_.longShort)
        {
            case LongShort::LONG_: // signal与成交反方向
                signal=-1;
                break;
            case LongShort::SHORT_:
                signal=1;
                break;
            default:
                break;
        }
        PriceType bidP = NAN;
        PriceType askP = NAN;
        for (auto& pair : _instrumentMap)
        {
            bidP = NAN; // 新增需要初始化
            askP = NAN;
            auto pInstrument = pair.first;
            auto instrumentInfo = pair.second;
            int edge = instrumentInfo->paras._edge;
            
            int validVolume = instrumentInfo->paras._validVolume;
            int effectiveInterval = instrumentInfo->paras._effectiveInterval;
            //if (instrumentInfo->_net >= instrumentInfo->_maxPos) // 有仓位state，需要对冲, ask挂short对价
            if (instrumentInfo->_net > 0)
            {
                bidP =  NAN;
                if (signal==-1 && instrumentInfo->paras._useReverseDetectHedge){
                     //从持仓均价开始, 往上一个tick的bid/ask不断收缩
                     askP = max(instrumentInfo->lastMaker.bid_price[0], instrumentInfo->_avg - instrumentInfo->_hedgeTimes * instrumentInfo->_tickSize); // 趋势反转
                     _comments = "Hedge";
                     instrumentInfo->_hedgeTimes+=1;
                     STRATEGY_ASYNC_LOG_ERROR(_logger, "onReferTrade Hedge. _hedgeTimes", instrumentInfo->_hedgeTimes);
                 }
            }
             //else if (instrumentInfo->_net <= -instrumentInfo->_maxPos){ // 有仓位state，需要对冲, bid挂long对价
            else if (instrumentInfo->_net < 0) 
            {
                 askP =  NAN;
                 if (signal==1 && instrumentInfo->paras._useReverseDetectHedge){
                     bidP = min(instrumentInfo->lastMaker.ask_price[0], instrumentInfo->_avg + instrumentInfo->_hedgeTimes * instrumentInfo->_tickSize); // 趋势反转
                     _comments = "Hedge";
                     instrumentInfo->_hedgeTimes+=1;
                     STRATEGY_ASYNC_LOG_ERROR(_logger, "onReferTrade Hedge. _hedgeTimes", instrumentInfo->_hedgeTimes);
                 }
             }
             else{ //是否开仓
                 if (signal==1){
                     if (
                        (instrumentInfo->lastMaker.ask_price[0] - price - pInstrument->pExpiry->baseOffset + 0.5 * edge * instrumentInfo->_tickSize < EPSILON_FOR_EQUALITY_COMPARISON)
                         && (validVolume>0? lastRefer.ask_volume[0]>validVolume:true)
                         && (effectiveInterval>0? (lastRefer.datetime + effectiveInterval * 1e+6) > getNowTimeNs():true))
                     {
                         bidP = instrumentInfo->lastMaker.ask_price[0];
                         _comments = "Take";
                     }
                 }
                 else{ //signal == -1
                     if (
                         (instrumentInfo->lastMaker.bid_price[0] - price - pInstrument->pExpiry->baseOffset - 0.5 * edge * instrumentInfo->_tickSize > -EPSILON_FOR_EQUALITY_COMPARISON)
                         && (validVolume>0? lastRefer.bid_volume[0]>validVolume:true)
                         && (effectiveInterval>0? (lastRefer.datetime + effectiveInterval * 1e+6) > getNowTimeNs():true))
                     {
                         askP = instrumentInfo->lastMaker.bid_price[0];
                         _comments = "Take";
                     }
                 }
            }
             //报价
             if (!isnan(askP) || !isnan(bidP)){
                 taking(bidP, askP, pInstrument);
             }
         }
		if (trade_.triggerEvent == TriggerEvent::secondConfirmation) {
            FutureUtils::MMTrade newTrade;
            newTrade.price = trade_.tradedPrice;
            newTrade.volume = trade_.volumeTraded;
            newTrade.longShort = trade_.longShort;
			refer = modifyMarketDataByTrade(_logger, refer, newTrade);
			//riskEventLogicChain(RiskEvent::ReferTrade);
		}
	}
}
    
void FutureTakerStrategy::onReferOrderReverse(const FutureUtils::ReferTrade trade_)
{
    auto price = trade_.tradedPrice;
    int signal=0;
    switch (trade_.longShort)
    {
        case LongShort::LONG_: // signal与reverseOrder同方向
            signal=1;
            break;
        case LongShort::SHORT_:
            signal=-1;
            break;
        default:
            break;
    }
    PriceType bidP = NAN;
    PriceType askP = NAN;
    for (auto& pair : _instrumentMap)
    {
        bidP = NAN; // 新增需要初始化
        askP = NAN;
        auto pInstrument = pair.first;
        auto instrumentInfo = pair.second;
        double edge = instrumentInfo->paras._edge;

        //STRATEGY_ASYNC_MKV_LOG_START(_logger);
        //STRATEGY_ASYNC_MKV_LOG_ADD("_basis_long_cost", instrumentInfo->lastMaker.ask_price[0] - price);
        //STRATEGY_ASYNC_MKV_LOG_ADD("_basis_short_cost", instrumentInfo->lastMaker.bid_price[0] - price);
        //STRATEGY_ASYNC_MKV_LOG_END("basis");
        
        //int validVolume = instrumentInfo->paras._validVolume;
        //int effectiveInterval = instrumentInfo->paras._effectiveInterval;
        //if (instrumentInfo->_net >= instrumentInfo->_maxPos) // 有仓位state，需要对冲, ask挂short对价
        if (instrumentInfo->_net > 0)
        {
            return; //暂时不处理对冲逻辑
         }
         else{ //是否开仓
             if (signal==1){
                 if (instrumentInfo->lastMaker.ask_price[0] - price - pInstrument->pExpiry->baseOffset + 0.5*edge*instrumentInfo->_tickSize < EPSILON_FOR_EQUALITY_COMPARISON)
                 {
                     bidP = round2Tick(price + pInstrument->pExpiry->baseOffset - 0.5* edge * instrumentInfo->_tickSize , instrumentInfo->_tickSize, RoundPolicy::RoundDown);
                     _comments = "Take";
                 }
             }
             else{ //signal == -1
              //上一个做市bid1 - 主力买成交价 > _basis_short_list的均值
                 if (instrumentInfo->lastMaker.bid_price[0] - price -pInstrument->pExpiry->baseOffset - 0.5*edge*instrumentInfo->_tickSize > -EPSILON_FOR_EQUALITY_COMPARISON)
                 {
                     askP = round2Tick(price + pInstrument->pExpiry->baseOffset + 0.5 * edge * instrumentInfo->_tickSize, instrumentInfo->_tickSize, RoundPolicy::RoundUp);
                     _comments = "Take";
                 }
             }
        }
         //报价
         if (!isnan(askP) || !isnan(bidP)){
             taking(bidP, askP, pInstrument);
         }
    }
}

void FutureTakerStrategy::onOrder(Order const& order_) //orderService回调函数
{
	try
	{
		//if (order_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
		if (retries >= MAX_SEND_RETRIES)
		{
            STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现超过最大尝试次数. order", order_);
		}
	}
	catch (std::exception const& e)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现异常.异常信息", e.what());
	}
	catch (...)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现异常.异常信息无");
	}
}

void FutureTakerStrategy::onQuote(const Quote& quote_) //orderService回调函数
{
	try
	{
		if (quote_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(quote_));
		if (retries >= MAX_SEND_RETRIES)
		{
            STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现超过最大尝试次数. quote", quote_);
		}
	}
	catch (std::exception const& e)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现异常.异常信息", e.what());
	}
	catch (...)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现异常.异常信息无");
	}
}

void FutureTakerStrategy::onTime() //无闪躲
{
	// auto nowTime = system_clock::now();
}

void FutureTakerStrategy::makerFilter(FutureUtils::TransferedMarketData tick)
{
	VolumeType maxPos = _instrumentMap[tick.pInstrument]->_maxPos;

	if (_pBaseInstrument)
	{
		if (_isQuoting)
		{
			if (tick.ask_volume[0] > 0 && tick.bid_volume[0] > 0
				&& (tick.bid_price[0] > tick.upper_limit - 5 * _instrumentMap[tick.pInstrument]->_tickSize
					|| tick.ask_price[0] < tick.lower_limit + 5 * _instrumentMap[tick.pInstrument]->_tickSize))
			{
				_isQuoting = false;
				_pauseCount = _rCount + 100;
				STRATEGY_ASYNC_LOG_INFO(_logger, "price limit pause");
				return;
			}
		}
		else
		{
			if (std::abs(_instrumentMap[tick.pInstrument]->_net) < 1.5 * maxPos && _pauseCount < _rCount)
			{
				_isQuoting = true;
				STRATEGY_ASYNC_LOG_INFO(_logger, "pause finish");
			}
		}
	}
}

void FutureTakerStrategy::referFilter(FutureUtils::TransferedMarketData tick)
{
    if (_pBaseInstrument && _isQuoting)
    {
        if (refer.ask_volume[0] > 0 && refer.bid_volume[0] > 0 &&
            (refer.bid_price[0] > refer.upper_limit - 5 * _referTickSize
                || refer.ask_price[0] < refer.lower_limit + 5 * _referTickSize))
        {
            _isQuoting = false;
            _pauseCount = _rCount + 300;
            STRATEGY_ASYNC_LOG_INFO(_logger, "price limit pause");
            return;
        }
    }
}

void FutureTakerStrategy::taking(PriceType bidP, PriceType askP, Instrument* pInstrument)
{
    auto instrumentInfo = _instrumentMap[pInstrument];
    
    // Taker 模式报单
    // if (!isnan(bidP) && bidP >= instrumentInfo->lastMaker.ask_price[0]){  //只有cross才报价
    //     bidP = instrumentInfo->lastMaker.ask_price[0];
    // }
    // else{
    //     bidP = NAN;
    // }
    
    // if (!isnan(askP)  && askP <= instrumentInfo->lastMaker.bid_price[0]){
    //     askP = instrumentInfo->lastMaker.bid_price[0];
    // }
    // else{
    //     askP = NAN;
    // }

    VolumeType volume = (_comments != "Take") ? min(instrumentInfo->_lots, std::abs(instrumentInfo->_net + instrumentInfo->_deltaOnGoing)) : instrumentInfo->_lots;
    if (volume == 0){
        STRATEGY_ASYNC_LOG_INFO(_logger, "std::abs(instrumentInfo->_net + instrumentInfo->_deltaOnGoing) == 0, not Hedge");
        return;
    }

    if (!isnan(bidP)){
        if (instrumentInfo->_net + instrumentInfo->_deltaOnGoing < instrumentInfo->_maxPos){
            sendMonoOrder(pInstrument, bidP, LongShort::LONG_, volume, FAK, _comments);

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("_comments", _comments);
            STRATEGY_ASYNC_MKV_LOG_ADD("_hedgeTimes", instrumentInfo->_hedgeTimes);
            STRATEGY_ASYNC_MKV_LOG_ADD("bidP", bidP);
            STRATEGY_ASYNC_MKV_LOG_END("taking");

            bidP = NAN;
        }
        else{
            STRATEGY_ASYNC_LOG_INFO(_logger, "_net + _deltaOnGoing >= _maxPos, _deltaOnGoing exceed");
        }
    }
    if (!isnan(askP)){
        if (instrumentInfo->_net + instrumentInfo->_deltaOnGoing > -instrumentInfo->_maxPos){
            sendMonoOrder(pInstrument, askP, LongShort::SHORT_, volume, FAK, _comments);

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("_comments", _comments);
            STRATEGY_ASYNC_MKV_LOG_ADD("_hedgeTimes", instrumentInfo->_hedgeTimes);
            STRATEGY_ASYNC_MKV_LOG_ADD("askP", askP);
            STRATEGY_ASYNC_MKV_LOG_END("taking");

            askP = NAN;
        }
        else{
            STRATEGY_ASYNC_LOG_INFO(_logger, "_net + _deltaOnGoing <= -_maxPos, _deltaOnGoing exceed");
        }
    }
}

bool FutureTakerStrategy::sendMonoOrder(Instrument* pInstrument, double orderPrice, LongShort longShort, int volume, MatchCondition mc, string comments)
{
    auto instrumentInfo = _instrumentMap[pInstrument];
    
    int volumeToSendTotal = volume;
    int volumeAllowed = pInstrument->exchangeId == ExchangeId::CZCE ? 19 : 49;
    int volumeToSend = volumeToSendTotal >= volumeAllowed ? volumeAllowed : volumeToSendTotal;
    volumeToSendTotal = volumeToSendTotal - volumeToSend;
    bool ret = true;

    while ((volumeToSend > 0) && ret) {
        auto id = orderIdGenerator++;
        if (volume == 0) {
            return false;
        }
        Order& monoOrder = _orderFeedsByInternalOrderId[id];
        monoOrder.longShort = longShort;
        monoOrder.price = orderPrice;
        monoOrder.volumeOriginalTotal = volumeToSend;
        STRCPY(monoOrder.instrumentId, pInstrument->instrumentId);
        monoOrder.pInstrument = pInstrument;
        monoOrder.openClose = OpenClose::AUTO_OPEN_CLOSE;
        monoOrder.orderType = LIMIT;
        monoOrder.matchCondition = mc;
        monoOrder.exchangeId = pInstrument->exchangeId;
        monoOrder.strategyLocalId = id;
        // monoOrder.delta = 1.;
        // monoOrder.vega = 0;
        // monoOrder.theoreticalPrice = pInstrument->theoreticalPrice;

        // if (auto pRefInstrument = pInstrument->pRefInstrument; pRefInstrument)
        // {
        //     monoOrder.basePrice = OptionPricingUtility::getNarrowS0(*pRefInstrument);
        // }
        // else
        // {
        //     monoOrder.basePrice = monoOrder.theoreticalPrice;
        // }

        // monoOrder.volatility = 0;
        // monoOrder.basis = 0;

        STRCPY(monoOrder.comments, comments.c_str());

        ret = easySendOrder(monoOrder);
        if (ret) {
            instrumentInfo->_deltaOnGoing+= longShort==LongShort::LONG_? volumeToSend: -volumeToSend;
            STRATEGY_ASYNC_LOG_INFO(_logger, "after _deltaOnGoing++", instrumentInfo->_deltaOnGoing);
        }
        volumeToSend = volumeToSendTotal >= volumeAllowed ? volumeAllowed : volumeToSendTotal;
        volumeToSendTotal = volumeToSendTotal - volumeToSend;
    }
    return ret;

}

bool FutureTakerStrategy::easySendOrder(Order& order_)
{
    //STRATEGY_ASYNC_LOG_INFO(_logger, "策略准备下单", order_);
    return sendOrderWithoutFeedBack(order_);
}

void FutureTakerStrategy::strategyMain()
{
	try
	{
		processMarketDatas(); //onTicks

        while (auto pMsg = _volatilityReader.read())
        {
            processMessage(pMsg);
        }

		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}
        processOtherPortfolioTrades(); //onTrade2

		onTime();
        
	}
	catch (std::exception const& e)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running", e.what());
	}
	catch (char const* e)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running", e);
	}
	catch (int e)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running=", e);
	}
	catch (...)
	{
        STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running= No Reason.");
	}
}
