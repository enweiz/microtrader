#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include "SpikeDetectionStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"


using namespace std;
using namespace std::chrono;

SpikeDetectionStrategy::SpikeDetectionStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setParameters(parameters_);
}

std::string SpikeDetectionStrategy::getParameters() const
{
	stringstream ss;
	ss << _maxSpreadThreshold
		<< _delimeter << _deltaFadeLowerBound
		<< _delimeter << _deltaFadeUpperBound
		<< _delimeter << _maxBaseOffsetTick
		<< _delimeter << _vegaFadeLowerBound
		<< _delimeter << _vegaFadeUpperBound
		<< _delimeter << _maxVolOffset
		<< _delimeter << _targetDelta
		<< _delimeter << _targetVega
		<< _delimeter << _maxCrossPriceNumOfTicks
		<< _delimeter << _trendConfirmableNumOfTicks
		<< _delimeter << _deltaHedgeMinThreshold
		<< _delimeter << _deltaHedgeMaxThreshold
		<< _delimeter << _futureHedgeFlag
		<< _delimeter << _defendFlag;
	return ss.str();
}

void SpikeDetectionStrategy::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if(!ss) return;
		if(getline(ss, value, _delimeter))
			_maxSpreadThreshold = stoi(value);
		if(getline(ss, value, _delimeter))
			_deltaFadeLowerBound = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaFadeUpperBound = stod(value);
		if (getline(ss, value, _delimeter))
			_maxBaseOffsetTick = stoi(value);
		if (getline(ss, value, _delimeter))
			_vegaFadeLowerBound = stod(value);
		if (getline(ss, value, _delimeter))
			_vegaFadeUpperBound = stod(value);
		if (getline(ss, value, _delimeter))
			_maxVolOffset = stod(value);
		if (getline(ss, value, _delimeter))
			_targetDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_targetVega = stod(value);
		if (getline(ss, value, _delimeter))
			_maxCrossPriceNumOfTicks = stoi(value);
		if (getline(ss, value, _delimeter))
			_trendConfirmableNumOfTicks = stoi(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMinThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_futureHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_defendFlag = stoi(value);

		if (!_futureHedgeFlag)
		{
			_defendFlag = false;
			for (auto &pair : _baseInstrumentGroups)
			{
				auto &baseGroupInfo = pair.second;
				if (baseGroupInfo.pHedgeInstrument)
				{
					//初始化时默认对冲开关为关，置对应期货m为0
					baseGroupInfo.pHedgeInstrument->askSideTradingFlag[_level] = 0;
					baseGroupInfo.pHedgeInstrument->bidSideTradingFlag[_level] = 0;
				}
			}
		}
		else
		{
			_targetDelta = (_deltaHedgeMinThreshold + _deltaHedgeMaxThreshold)*0.5;
		}

		if (!_defendFlag)
		{
			for (auto &pair : _baseInstrumentGroups)
			{
				auto &baseGroupInfo = pair.second;
				if (baseGroupInfo.pHedgeInstrument)
				{
					baseGroupInfo._upDefendFlag = false;
					baseGroupInfo._upDefendDoubler = 1;
					baseGroupInfo._downDefendFlag = false;
					baseGroupInfo._downDefendDoubler = 1;
				}
			}
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:无");
	}
}

bool SpikeDetectionStrategy::initStrategyJobs()
{
	//LOG4CPLUS_INFO(_logger, "Start init strategy...");
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	auto appliedInstruments = _appliedInstruments;
	_baseInstrumentGroups.clear();
	for (auto index : appliedInstruments)
	{
		auto &instrument = instruments[index];
		if (instrument.instrumentType != InstrumentType::Options && instrument.instrumentType != InstrumentType::Futures)
		{
            _appliedInstruments.erase(index);
            continue;
        }
        if (!instrument.pBaseInstrument) continue;
        auto &baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument];
        baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
		if (instrument.instrumentType == InstrumentType::Futures)
		{
			baseInstrumentGroup.pHedgeInstrument = &instrument;
			if (!_futureHedgeFlag)
			{
				instrument.askSideTradingFlag[_level] = 0;
				instrument.bidSideTradingFlag[_level] = 0;
			}
		}
        PositionSpread spread;
        spread.pInstrument = &instrument;
		spread.pBaseGroup = &baseInstrumentGroup;
        spread.position = instrument.totalLongPosition - instrument.totalShortPosition;
        spread.spread = instrument.askOffset - instrument.bidOffset;
		spread.baseSpread = instrument.baseAskSpread[_level] - instrument.baseBidSpread[_level];
        spread.volatilitySpread = instrument.volatilityAskSpread[_level] - instrument.volatilityBidSpread[_level];
        spread.multiplier = abs(spread.position) / _maxSpreadThreshold + 1;

		if (instrument.instrumentType == InstrumentType::Options)
		{
			baseInstrumentGroup.expiries.insert(instrument.pExpiry);
		}

		if (instrument.instrumentType == InstrumentType::Options)
		{
			setOptionSpread(spread);
		}
        baseInstrumentGroup.positions[&instrument] = spread;
    }
	OrderService::getInstance().registerTradeListener(this);
    RiskService::getInstance().registerRiskListener(this);
    processRisks();
    for (auto pair : _riskMapCache)
    {
        LOG4CPLUS_DEBUG(_logger, ::toString(pair.second));
    }
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
        for (auto &pair : baseGroupInfo.positions)
        {
            auto pInstrument = pair.first;
            auto& positionInfo = pair.second;
            baseGroupInfo.cashDelta += _riskMapCache[pInstrument->instrumentId].skewCashDelta;
            baseGroupInfo.vega += _riskMapCache[pInstrument->instrumentId].vega;
            LOG4CPLUS_INFO(_logger, "Instrument Initialized[" << "pInstrument=" << pInstrument->instrumentId << "|" << positionInfo.toString() << "]");
        }
        setOptionOffset(baseGroupInfo);
		if (baseGroupInfo.pHedgeInstrument)
		{
			MarketDataService::getInstance().subscribeMarketData(&baseGroupInfo, baseGroupInfo.pHedgeInstrument->instrumentId);
			setFutureOffset(baseGroupInfo);
		}
        LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
    }
    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool SpikeDetectionStrategy::cleanUpStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
		baseGroupInfo._upDefendFlag = false;
		baseGroupInfo._upDefendDoubler = 1;
		baseGroupInfo._downDefendFlag = false;
		baseGroupInfo._downDefendDoubler = 1;
		if (baseGroupInfo.pHedgeInstrument)
		{
			setFutureOffset(baseGroupInfo);
			DatabaseManager::getInstance().updateInstrument(*baseGroupInfo.pHedgeInstrument);
			MarketDataService::getInstance().unsubscribeMarketData(&baseGroupInfo);
		}
		setOptionOffset(baseGroupInfo);
		//baseGroupInfo.cashDelta = _targetDelta;
		//baseGroupInfo.vega = _targetVega;
        for (auto &pair : baseGroupInfo.positions)
        {
            auto& positionInfo = pair.second;
            positionInfo.multiplier = 1;
			if (positionInfo.pInstrument->instrumentType == InstrumentType::Options)
			{
				setOptionSpread(positionInfo);
			}
            DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
        }
    }
	OrderService::getInstance().unregisterTradeListener(this);
    RiskService::getInstance().unregisterRiskListener(this);
    LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    return true;
}

void SpikeDetectionStrategy::strategyMain()
{
    try
    {
		//LOG4CPLUS_DEBUG(_logger, "策略主函数运行");
        for (auto &pair : _baseInstrumentGroups)
        {
            auto &baseGroupInfo = pair.second;

			if (baseGroupInfo.pHedgeInstrument)
			{
				auto pFuture = baseGroupInfo.pHedgeInstrument;

				if (!_futureHedgeFlag)
				{
					//非期货对冲模式不许置期货m为1
					pFuture->askSideTradingFlag[_level] = 0;
					pFuture->bidSideTradingFlag[_level] = 0;
				}

				if (_defendFlag)
				{
					auto& futureTradeQueue = _tradeFeedByInstrument[pFuture->instrumentIndex];
					int tradedAskPrice = 0;
					int tradedBidPrice = numeric_limits<int>::max();
					int trendConfirmableNumOfPrice = _trendConfirmableNumOfTicks * pFuture->minimumTick * pFuture->minTickMultiplier + 0.5;
					while (!futureTradeQueue.empty())
					{
						auto trade = futureTradeQueue.front();
						futureTradeQueue.pop();
						LOG4CPLUS_DEBUG(_logger, "期货成交回报：" << trade);
						auto tradePrice = trade.tradedPrice;
						if (tradePrice <= 0 || trade.volumeTraded == 0)
						{
							LOG4CPLUS_ERROR(_logger, "收到错误的成交回报：" << trade);
							continue;
						}
						if (tradePrice < pFuture->lowerLimit || tradePrice > pFuture->upperLimit)
						{
							LOG4CPLUS_ERROR(_logger, "收到超过停板价的成交回报：" << trade);
							continue;
						}
						if (trade.longShort == LongShort::LONG_)
						{
							if (tradePrice < tradedBidPrice)
							{
								tradedBidPrice = tradePrice;
							}
						}
						else if (trade.longShort == LongShort::SHORT_)
						{
							if (tradePrice > tradedAskPrice)
							{
								tradedAskPrice = tradePrice;
							}
						}
					}

					bool upTrendFlag = false;
					int upTrendTimes = 1;
					if (tradedAskPrice != 0 && baseGroupInfo._lastFutureQuoteAsk != numeric_limits<int>::max())
					{
						upTrendFlag = (tradedAskPrice - baseGroupInfo._lastFutureQuoteAsk) >= trendConfirmableNumOfPrice;
						if (upTrendFlag)
						{
							upTrendTimes = (tradedAskPrice - baseGroupInfo._lastFutureQuoteAsk) / trendConfirmableNumOfPrice * 2;
							LOG4CPLUS_INFO(_logger, "Ask探测单被打显示微观上涨趋势: instrumentId=" << pFuture->instrumentId << ", trendConfirmableNumOfPrice=" << trendConfirmableNumOfPrice
								<< ", tradedAskPrice=" << tradedAskPrice << "，lastFutureQuoteAsk=" << baseGroupInfo._lastFutureQuoteAsk);
						}
					}
					bool downTrendFlag = false;
					int downTrendTimes = 1;
					if (tradedBidPrice != numeric_limits<int>::max() && baseGroupInfo._lastFutureQuoteBid != 0)
					{
						downTrendFlag = (baseGroupInfo._lastFutureQuoteBid - tradedBidPrice) >= trendConfirmableNumOfPrice;
						if (downTrendFlag)
						{
							downTrendTimes = (baseGroupInfo._lastFutureQuoteBid - tradedBidPrice) / trendConfirmableNumOfPrice * 2;
							LOG4CPLUS_INFO(_logger, "Bid探测单被打显示微观下跌趋势: instrumentId=" << pFuture->instrumentId << ", trendConfirmableNumOfPrice=" << trendConfirmableNumOfPrice
								<< ", tradedBidPrice=" << tradedBidPrice << "，lastFutureQuoteBid=" << baseGroupInfo._lastFutureQuoteBid);
						}
					}

					if (upTrendFlag)
					{
						baseGroupInfo._upDefendFlag = true;
						baseGroupInfo._upDefendDoubler = max(baseGroupInfo._upDefendDoubler, upTrendTimes);
						LOG4CPLUS_INFO(_logger, "趋势状态：upDefend!, futureInstrumentId=" << pFuture->instrumentId
							<< ", upDefendFlag=" << baseGroupInfo._upDefendFlag << ", upDefendDoubler=" << baseGroupInfo._upDefendDoubler);
					}
					if (downTrendFlag)
					{
						baseGroupInfo._downDefendFlag = true;
						baseGroupInfo._downDefendDoubler = max(baseGroupInfo._downDefendDoubler, downTrendTimes);
						LOG4CPLUS_INFO(_logger, "趋势状态：downDefend!, futureInstrumentId=" << pFuture->instrumentId
							<< ", downDefendFlag=" << baseGroupInfo._downDefendFlag << ", downDefendDoubler=" << baseGroupInfo._downDefendDoubler);
					}

					MarketData marketData;
					while (baseGroupInfo._marketDataQueue.try_dequeue(marketData))
					{
						//LOG4CPLUS_DEBUG(_logger, "Dequeue MarketData[" << ::toString(marketData) << "]");
						if (marketData.bids[0])
						{
							baseGroupInfo._lastFutureQuoteBid = marketData.bids[0]->price;
						}
						else
						{
							baseGroupInfo._lastFutureQuoteBid = 0;
						}
						if (marketData.asks[0])
						{
							baseGroupInfo._lastFutureQuoteAsk = marketData.asks[0]->price;
						}
						else
						{
							baseGroupInfo._lastFutureQuoteAsk = numeric_limits<int>::max();
						}
						//LOG4CPLUS_DEBUG(_logger, "期货行情, instrumentId=" << marketData.instrumentId << ", bidPrice=" << baseGroupInfo._lastFutureQuoteBid
						//	<< ", askPrice=" << baseGroupInfo._lastFutureQuoteAsk);
						if (baseGroupInfo._upDefendFlag)
						{
							baseGroupInfo._upDefendFlag = false;
							baseGroupInfo._upDefendDoubler = 1;
							LOG4CPLUS_INFO(_logger, "收到最新行情，upDefend状态复原，instrumentId=" << baseGroupInfo.pHedgeInstrument->instrumentId);
						}
						if (baseGroupInfo._downDefendFlag)
						{
							baseGroupInfo._downDefendFlag = false;
							baseGroupInfo._downDefendDoubler = 1;
							LOG4CPLUS_INFO(_logger, "收到最新行情，downDefend状态复原，instrumentId=" << baseGroupInfo.pHedgeInstrument->instrumentId);
						}
					}
				}
				else
				{
					baseGroupInfo._upDefendFlag = false;
					baseGroupInfo._upDefendDoubler = 1;
					baseGroupInfo._downDefendFlag = false;
					baseGroupInfo._downDefendDoubler = 1;
				}
			}

            baseGroupInfo.cashDelta = 0;
            baseGroupInfo.vega = 0;
            for (auto &pair : baseGroupInfo.positions)
            {
                auto pInstrument = pair.first;
                auto& positionInfo = pair.second;
                auto const& risk = _riskMapCache[pInstrument->instrumentId];
                positionInfo.position = risk.longPosition - risk.shortPosition;
                auto actualSpread = (pInstrument->askOffset - pInstrument->bidOffset);
                auto spread = min(actualSpread, max(actualSpread / positionInfo.multiplier, 1));
                if (spread != positionInfo.spread)
                {
                    positionInfo.spread = spread;
                }
				auto actualBaseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level] - baseGroupInfo._lastOptionsBoaskAdjust - baseGroupInfo._lastOptionsBobidAdjust;
                auto baseSpread = min(actualBaseSpread, max(actualBaseSpread / positionInfo.multiplier, 1));
                if (baseSpread != positionInfo.baseSpread)
                {
                    positionInfo.baseSpread = baseSpread;
                }
                auto actualVolatilitySpread = pInstrument->volatilityAskSpread[_level] - pInstrument->volatilityBidSpread[_level];
                auto volatilitySpread = min(actualVolatilitySpread, max(actualVolatilitySpread / positionInfo.multiplier, 1));
                if (volatilitySpread != positionInfo.volatilitySpread)
                {
                    positionInfo.volatilitySpread = volatilitySpread;
                }
                positionInfo.multiplier = abs(positionInfo.position) / _maxSpreadThreshold + 1;
				if (pInstrument->instrumentType == InstrumentType::Options)
				{
					setOptionSpread(positionInfo);
				}
                baseGroupInfo.cashDelta += risk.skewCashDelta;
                baseGroupInfo.vega += risk.vega;
                //LOG4CPLUS_INFO(_logger, "Instrument recalc[" << positionInfo.toString() << "]");
				//if (baseSpread > 5)
				//{
				//	LOG4CPLUS_DEBUG(_logger, "计算期权合约双边基差: instrumentId=" << pInstrument->instrumentId
				//		<< ", actualBaseSpread=" << actualBaseSpread
				//		<< ", baseSpread=" << baseSpread << ", posbaseSpread=" << positionInfo.baseSpread
				//		<< ", lastOptionsBobidAdjust=" << baseGroupInfo._lastOptionsBobidAdjust
				//		<< ", lastOptionsBoaskAdjust=" << baseGroupInfo._lastOptionsBoaskAdjust
				//		<< ", baseBidSpread=" << pInstrument->baseBidSpread[_level] << ", baseAskSpread=" << pInstrument->baseAskSpread[_level]);
				//}
            }
            setOptionOffset(baseGroupInfo);
			if (baseGroupInfo.pHedgeInstrument)
			{
				setFutureOffset(baseGroupInfo);
			}
        }
        this_thread::sleep_for(1us);
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
    }
    catch (char const *e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
    }
    catch (int e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running= No Reason.");

    }
}

void SpikeDetectionStrategy::setOptionSpread(PositionSpread & positionSpread_)
{
    auto pInstrument = positionSpread_.pInstrument;
    int spread = positionSpread_.spread * positionSpread_.multiplier;
    int baseSpread = positionSpread_.baseSpread * positionSpread_.multiplier;
    int volatilitySpread = positionSpread_.volatilitySpread * positionSpread_.multiplier;
    Risk &risk = _riskMapCache[pInstrument->instrumentId];
    int netPos = risk.longPosition - risk.shortPosition;
    netPos = max<int>(min<int>(netPos, _maxSpreadThreshold), -_maxSpreadThreshold);
    positionSpread_.spreadBias = (double)netPos / _maxSpreadThreshold / 2 + 0.5;
	pInstrument->baseBidSpread[_level] = -(int)(baseSpread * positionSpread_.spreadBias + 0.5);
	pInstrument->baseAskSpread[_level] = baseSpread + pInstrument->baseBidSpread[_level];
	pInstrument->baseBidSpread[_level] -= positionSpread_.pBaseGroup->_lastOptionsBobidAdjust;
	pInstrument->baseAskSpread[_level] += positionSpread_.pBaseGroup->_lastOptionsBoaskAdjust;
    pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
    pInstrument->askOffset = spread + pInstrument->bidOffset;
    pInstrument->volatilityBidSpread[_level] = -(int)(volatilitySpread * positionSpread_.spreadBias + 0.5);
    pInstrument->volatilityAskSpread[_level] = volatilitySpread + pInstrument->volatilityBidSpread[_level];
	
	//LOG4CPLUS_DEBUG(_logger, "为期权合约设置双边基差: instrumentId=" << pInstrument->instrumentId << ", multiplier=" << positionSpread_.multiplier
	//	<< ", posbaseSpread=" << positionSpread_.baseSpread << ", baseSpread=" << baseSpread
	//	<< ", spreadBias=" << positionSpread_.spreadBias << ", lastOptionsBobidAdjust=" << positionSpread_.pBaseGroup->_lastOptionsBobidAdjust
	//	<< ", lastOptionsBoaskAdjust=" << positionSpread_.pBaseGroup->_lastOptionsBoaskAdjust
	//	<< ", baseBidSpread=" << pInstrument->baseBidSpread[_level] << ", baseAskSpread=" << pInstrument->baseAskSpread[_level]);
}

void SpikeDetectionStrategy::setOptionOffset(BaseInstrumentGroup &groupInfo_)
{
	double delta = groupInfo_.cashDelta - _targetDelta;
	if (delta > -_deltaFadeLowerBound && delta < _deltaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->baseOffset = 0;
		}
	}
	else if (delta > _deltaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			int baseTickMultiplier = pExpiry->minTickMultiplier;
			pExpiry->baseOffset = (-min(delta, _deltaFadeUpperBound) + _deltaFadeLowerBound) / (_deltaFadeUpperBound - _deltaFadeLowerBound) * baseTickMultiplier * _maxBaseOffsetTick;
		}
	}
	else if (delta < -_deltaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			int baseTickMultiplier = pExpiry->minTickMultiplier;
			pExpiry->baseOffset = (-max(delta, -_deltaFadeUpperBound) - _deltaFadeLowerBound) / (_deltaFadeUpperBound - _deltaFadeLowerBound) * baseTickMultiplier * _maxBaseOffsetTick;
		}
	}
	double vega = groupInfo_.vega - _targetVega;
	if (vega > -_vegaFadeLowerBound && vega < _vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = 0;
		}
	}
	else if (vega > _vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-min(vega, _vegaFadeUpperBound) + _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}
	else if (vega < -_vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-max(vega, -_vegaFadeUpperBound) - _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}

	if (groupInfo_.pHedgeInstrument)
	{
		auto pFuture = groupInfo_.pHedgeInstrument;
		if (_defendFlag)
		{
			int trendConfirmableNumOfPrice = _trendConfirmableNumOfTicks * pFuture->minimumTick * pFuture->minTickMultiplier + 0.5;
			if (groupInfo_._upDefendFlag)
			{
				int upDefendOffsetAdjust = trendConfirmableNumOfPrice * groupInfo_._upDefendDoubler;
				int actualOffsetAdjust = upDefendOffsetAdjust - groupInfo_._lastOptionsBoaskAdjust;
				if (actualOffsetAdjust)
				{
					LOG4CPLUS_INFO(_logger, "为期权合约附加额外ask基差: instrumentId=" << pFuture->instrumentId
						<< ", actualOffsetAdjust=" << actualOffsetAdjust);
					for (auto &pair : groupInfo_.positions)
					{
						auto pInstrument = pair.first;
						if (pInstrument->instrumentType == InstrumentType::Futures) continue;
						pInstrument->baseAskSpread[_level] += actualOffsetAdjust;
					}
					groupInfo_._lastOptionsBoaskAdjust = upDefendOffsetAdjust;
				}
			}
			if (groupInfo_._downDefendFlag)
			{
				int downDefendOffsetAdjust = trendConfirmableNumOfPrice * groupInfo_._downDefendDoubler;
				int actualOffsetAdjust = downDefendOffsetAdjust - groupInfo_._lastOptionsBobidAdjust;
				if (actualOffsetAdjust)
				{
					LOG4CPLUS_INFO(_logger, "为期权合约附加额外bid基差: instrumentId=" << pFuture->instrumentId
						<< ", actualOffsetAdjust=" << actualOffsetAdjust);
					for (auto &pair : groupInfo_.positions)
					{
						auto pInstrument = pair.first;
						if (pInstrument->instrumentType == InstrumentType::Futures) continue;
						pInstrument->baseBidSpread[_level] -= actualOffsetAdjust;
					}
					groupInfo_._lastOptionsBobidAdjust = downDefendOffsetAdjust;
				}
			}
		}
		if (!groupInfo_._upDefendFlag && groupInfo_._lastOptionsBoaskAdjust)
		{
			LOG4CPLUS_INFO(_logger, "为期权合约恢复额外ask基差: instrumentId=" << pFuture->instrumentId
				<< ", lastOptionsBoaskAdjust=" << groupInfo_._lastOptionsBoaskAdjust);
			for (auto &pair : groupInfo_.positions)
			{
				auto pInstrument = pair.first;
				if (pInstrument->instrumentType == InstrumentType::Futures) continue;
				pInstrument->baseAskSpread[_level] -= groupInfo_._lastOptionsBoaskAdjust;
			}
			groupInfo_._lastOptionsBoaskAdjust = 0;
		}
		if (!groupInfo_._downDefendFlag && groupInfo_._lastOptionsBobidAdjust)
		{
			LOG4CPLUS_INFO(_logger, "为期权合约恢复额外bid基差: instrumentId=" << pFuture->instrumentId
				<< ", lastOptionsBobidAdjust=" << groupInfo_._lastOptionsBobidAdjust);
			for (auto &pair : groupInfo_.positions)
			{
				auto pInstrument = pair.first;
				if (pInstrument->instrumentType == InstrumentType::Futures) continue;
				pInstrument->baseBidSpread[_level] += groupInfo_._lastOptionsBobidAdjust;
			}
			groupInfo_._lastOptionsBobidAdjust = 0;
		}
	}
}

void SpikeDetectionStrategy::setFutureOffset(BaseInstrumentGroup &groupInfo_)
{
	auto delta = groupInfo_.cashDelta;
	auto pInstrument = groupInfo_.pHedgeInstrument;

	int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
	int singleOneSideNormalSpread = _trendConfirmableNumOfTicks * tick;
	int maxCrossSpread = _maxCrossPriceNumOfTicks * tick;
	int marketSpread = pInstrument->ask1PriceOnMarket - pInstrument->bid1PriceOnMarket;

	int actualHedgeOffset = 0;
	pInstrument->baseBidSpread[_level] = 0;
	pInstrument->baseAskSpread[_level] = 0;

	int oldbidOffset = pInstrument->bidOffset;
	int oldaskOffset = pInstrument->askOffset;
	int oldbaseOffset = pInstrument->offsetAdjustment;

	if (delta < _deltaHedgeMinThreshold)
	{
		//groupInfo_._hedgeFlag = -1;
		if (pInstrument->ask1PriceOnMarket == numeric_limits<int64_t>::lowest() || pInstrument->bid1PriceOnMarket == numeric_limits<int64_t>::lowest())
		{
			actualHedgeOffset = maxCrossSpread;
		}
		else if (!pInstrument->suggestedBidPrice[_level])
		{
			actualHedgeOffset = min(marketSpread, maxCrossSpread);
		}
		else if (pInstrument->bid1PriceOnMarket != pInstrument->suggestedBidPrice[_level]
			|| pInstrument->bid1VolumeOnMarket > pInstrument->lots[_level])
		{
			actualHedgeOffset = min(marketSpread, maxCrossSpread);
		}
		//groupInfo_._hedgeOffset = actualHedgeOffset;
		pInstrument->bidOffset = 0;
		pInstrument->askOffset = singleOneSideNormalSpread * groupInfo_._upDefendDoubler;
		pInstrument->offsetAdjustment = actualHedgeOffset;
	}
	else if (delta > _deltaHedgeMaxThreshold)
	{
		//groupInfo_._hedgeFlag = 1;
		if (pInstrument->ask1PriceOnMarket == numeric_limits<int64_t>::lowest() || pInstrument->bid1PriceOnMarket == numeric_limits<int64_t>::lowest())
		{
			actualHedgeOffset = maxCrossSpread;
		}
		else if (!pInstrument->suggestedAskPrice[_level])
		{
			actualHedgeOffset = min(marketSpread, maxCrossSpread);
		}
		else if (pInstrument->ask1PriceOnMarket != pInstrument->suggestedAskPrice[_level]
			|| pInstrument->ask1VolumeOnMarket > pInstrument->lots[_level])
		{
			actualHedgeOffset = min(marketSpread, maxCrossSpread);
		}
		//groupInfo_._hedgeOffset = actualHedgeOffset;
		pInstrument->bidOffset = -singleOneSideNormalSpread * groupInfo_._downDefendDoubler;
		pInstrument->askOffset = 0;
		pInstrument->offsetAdjustment = -actualHedgeOffset;
	}
	else
	{
		//groupInfo_._hedgeFlag = 0;
		//groupInfo_._hedgeOffset = 0;
		pInstrument->bidOffset = -singleOneSideNormalSpread * groupInfo_._downDefendDoubler;
		pInstrument->askOffset = singleOneSideNormalSpread * groupInfo_._upDefendDoubler;
		pInstrument->offsetAdjustment = 0;
	}
	if (pInstrument->bidOffset-oldbidOffset || pInstrument->askOffset-oldaskOffset || pInstrument->offsetAdjustment-oldbaseOffset)
	{
		LOG4CPLUS_DEBUG(_logger, "为期货合约附加额外基差: instrumentid=" << pInstrument->instrumentId
			<< ", actualHedgeOffset=" << actualHedgeOffset << ", offsetAdjustment=" << pInstrument->offsetAdjustment
			<< ", upDefendFlag=" << groupInfo_._upDefendFlag << ", downDefendFlag=" << groupInfo_._downDefendFlag
			<< ", upDefendDoubler=" << groupInfo_._upDefendDoubler << ", downDefendDoubler=" << groupInfo_._downDefendDoubler
			<< ", singleOneSideNormalSpread=" << singleOneSideNormalSpread// << ", hedgeOffset=" << groupInfo_._hedgeOffset
			<< ", bidOffset=" << pInstrument->bidOffset << ", askOffset=" << pInstrument->askOffset
			<< ", marketSpread=" << marketSpread << ", maxCrossSpread=" << maxCrossSpread
			<< ", ask1PriceOnMarket=" << pInstrument->ask1PriceOnMarket << ", bid1PriceOnMarket=" << pInstrument->bid1PriceOnMarket);
	}
}
