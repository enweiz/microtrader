#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include <algorithm>
#include <cmath>
#include "EnhancedFutureHedgeQuotingAdjustStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"
#include "../OptionPricingUtility.h"

using namespace std;
using namespace std::chrono;

EnhancedFutureHedgeQuotingAdjustStrategy::EnhancedFutureHedgeQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setParameters(parameters_);
}

std::string EnhancedFutureHedgeQuotingAdjustStrategy::getParameters() const
{
	stringstream ss;
	ss << _maxSpreadThreshold
		<< _delimeter << _vegaFadeLowerBound
		<< _delimeter << _vegaFadeUpperBound
		<< _delimeter << _maxVolOffset
		<< _delimeter << _targetDelta
		<< _delimeter << _targetVega

		<< _delimeter << _selfWeight
		<< _delimeter << _parityWeight
		<< _delimeter << _otherWeight

		<< _delimeter << _panicWindow
		<< _delimeter << _panicModeMultiplier
		<< _delimeter << _maxPanicTimes
		<< _delimeter << _panicChangeDelta
		<< _delimeter << _panicTotalDelta
		<< _delimeter << _panicChangeVega
		<< _delimeter << _panicTotalVega

		<< _delimeter << _maxCrossPriceNumOfTicks
		<< _delimeter << _deltaHedgeMinThreshold
		<< _delimeter << _deltaHedgeMaxThreshold
		<< _delimeter << _futureHedgeFlag
		<< _delimeter << _targetHedgeFlag
		<< _delimeter << _baseFadeFlag
		<< _delimeter << _volFadeFlag;		

	return ss.str();
}

void EnhancedFutureHedgeQuotingAdjustStrategy::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if(!ss) return;
		if(getline(ss, value, _delimeter))
			_maxSpreadThreshold = stoi(value);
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
		{
			auto newSelfWeight = stod(value);
			_selfWeight = newSelfWeight <= 0.0 ? 1.0 : newSelfWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newParityWeight = stod(value);
			_parityWeight = newParityWeight < 0.0 ? 0.0 : newParityWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newOtherWeight = stod(value);
			_otherWeight = newOtherWeight < 0.0 ? 0.0 : newOtherWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newPanicWindow = stoi(value);
			_panicWindow = newPanicWindow < 0 ? 0 : newPanicWindow;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newPanicModeMultiplier = stod(value);
			_panicModeMultiplier = newPanicModeMultiplier < 1.0 ? 1.0 : newPanicModeMultiplier;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newMaxPanicTimes = stoi(value);
			_maxPanicTimes = newMaxPanicTimes < 0 ? 0 : newMaxPanicTimes;
		}
		if (getline(ss, value, _delimeter))
			_panicChangeDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_panicTotalDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_panicChangeVega = stod(value);
		if (getline(ss, value, _delimeter))
			_panicTotalVega = stod(value);

		if (getline(ss, value, _delimeter))
			_maxCrossPriceNumOfTicks = stoi(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMinThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_futureHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_targetHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_baseFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_volFadeFlag = stoi(value);

		if (!_futureHedgeFlag)
		{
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

//注意只有atomic类型可以快捷更新
void EnhancedFutureHedgeQuotingAdjustStrategy::setQuickParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if (!ss) return;
		if (getline(ss, value, _delimeter))
			_maxSpreadThreshold = stoi(value);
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
		{
			auto newSelfWeight = stod(value);
			_selfWeight = newSelfWeight <= 0.0 ? 1.0 : newSelfWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newParityWeight = stod(value);
			_parityWeight = newParityWeight < 0.0 ? 0.0 : newParityWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newOtherWeight = stod(value);
			_otherWeight = newOtherWeight < 0.0 ? 0.0 : newOtherWeight;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newPanicWindow = stoi(value);
			_panicWindow = newPanicWindow < 0 ? 0 : newPanicWindow;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newPanicModeMultiplier = stod(value);
			_panicModeMultiplier = newPanicModeMultiplier < 1.0 ? 1.0 : newPanicModeMultiplier;
		}
		if (getline(ss, value, _delimeter))
		{
			auto newMaxPanicTimes = stoi(value);
			_maxPanicTimes = newMaxPanicTimes < 0 ? 0 : newMaxPanicTimes;
		}
		if (getline(ss, value, _delimeter))
			_panicChangeDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_panicTotalDelta = stod(value);
		if (getline(ss, value, _delimeter))
			_panicChangeVega = stod(value);
		if (getline(ss, value, _delimeter))
			_panicTotalVega = stod(value);

		if (getline(ss, value, _delimeter))
			_maxCrossPriceNumOfTicks = stoi(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMinThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_deltaHedgeMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter));
			//_futureHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_targetHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter));
			//_baseFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter));
			//_volFadeFlag = stoi(value);

		if (!_futureHedgeFlag)
		{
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

bool EnhancedFutureHedgeQuotingAdjustStrategy::initStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start init strategy...");
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	size_t instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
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
        spread.position = instrument.totalLongPosition - instrument.totalShortPosition;
        //spread.spread = instrument.askOffset - instrument.bidOffset;
		if (_baseFadeFlag)
		{
			spread.baseSpread = (double)(instrument.baseAskSpread[_level] - instrument.baseBidSpread[_level]) + 0.5;
		}
		if (_volFadeFlag)
		{
			spread.volatilitySpread = (double)(instrument.volatilityAskSpread[_level] - instrument.volatilityBidSpread[_level]) + 0.5;
		}
		spread.pBaseGroup = &baseInstrumentGroup;

		if (instrument.instrumentType == InstrumentType::Options)
		{
			baseInstrumentGroup.expiries.insert(instrument.pExpiry);
		}

		baseInstrumentGroup.positions[instrument.instrumentId] = spread;

		//初始化strike列表
		if (instrument.instrumentType == InstrumentType::Options)
		{
			bool foundFlag = false;
			for (auto& strikeData : baseInstrumentGroup.strikeVector)
			{
				if (strikeData.strike == instrument.strike)
				{
					foundFlag = true;
					break;
				}
			}
			if (!foundFlag)
			{
				PutCallPairs newPair;
				newPair.strike = instrument.strike;
				if (instrument.isCall == CallPutType::CALL)
				{
					newPair.callInstrumentId = instrument.instrumentId;
					size_t putIndex = instrument.callPutMapIndex;
					if (putIndex < instrumentSize)
					{
						newPair.putInstrumentId = instruments[putIndex].instrumentId;
						baseInstrumentGroup.strikeVector.push_back(newPair);
					}
					else
					{
						LOG4CPLUS_ERROR(_logger, "找不到PutCallParity: instrumentId=" << instrument.instrumentId);
					}
				}
				else if (instrument.isCall == CallPutType::PUT)
				{
					newPair.putInstrumentId = instrument.instrumentId;
					size_t callIndex = instrument.callPutMapIndex;
					if (callIndex < instrumentSize)
					{
						newPair.callInstrumentId = instruments[callIndex].instrumentId;
						baseInstrumentGroup.strikeVector.push_back(newPair);
					}
					else
					{
						LOG4CPLUS_ERROR(_logger, "找不到PutCallParity: instrumentId=" << instrument.instrumentId);
					}
				}
			}
		}
    }
	OrderService::getInstance().registerTradeListener(this);
	OrderService::getInstance().registerOrderListener(this);
    RiskService::getInstance().registerRiskListener(this);
    processRisks();

    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
		
		//初始化strike列表排序
		std::sort(baseGroupInfo.strikeVector.begin(), baseGroupInfo.strikeVector.end(), compareAscPutCallPairs);

        for (auto &pair : baseGroupInfo.positions)
        {
            auto instrumentId = pair.first;
            auto& positionInfo = pair.second;
			auto pInstrument = positionInfo.pInstrument;
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				baseGroupInfo.cashDelta += _riskMapCache[instrumentId].skewCashDelta;
				baseGroupInfo.vega += _riskMapCache[instrumentId].vega;
			}
			else if (pInstrument->instrumentType == InstrumentType::Futures)
			{
				double S0 = OptionPricingUtility::getNarrowS0(*pInstrument);
				double delta = OptionPricingUtility::getDelta(*pInstrument);
				baseGroupInfo.cashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.position;
			}
            LOG4CPLUS_INFO(_logger, "Instrument Initialized[" << "pInstrument=" << pInstrument->instrumentId << "|" << positionInfo.toString() << "]");
        }
		
		baseGroupInfo.lastCashDelta = baseGroupInfo.cashDelta;
		baseGroupInfo.lastVega = baseGroupInfo.vega;
		baseGroupInfo.panicWindowStartTime = chrono::steady_clock::now();
		baseGroupInfo.strategyLogger = &_logger;
		if (baseGroupInfo.pHedgeInstrument)
		{
			MarketDataService::getInstance().subscribeMarketData(&baseGroupInfo, baseGroupInfo.pHedgeInstrument->instrumentId);
		}

		doSetSpread(baseGroupInfo);
        setOptionOffset(baseGroupInfo);
		LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
	}
	LOG4CPLUS_INFO(_logger, "Finish init strategy...");
	return true;
}

bool EnhancedFutureHedgeQuotingAdjustStrategy::cleanUpStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
	for (auto &pair : _baseInstrumentGroups)
	{
		auto &baseGroupInfo = pair.second;
		if (baseGroupInfo.pHedgeInstrument)
		{
			DatabaseManager::getInstance().updateInstrument(*baseGroupInfo.pHedgeInstrument);
		}
		baseGroupInfo.cashDelta = 0;
		baseGroupInfo.vega = 0;
		baseGroupInfo.lastCashDelta = 0;
		baseGroupInfo.lastVega = 0;
		doSetSpread(baseGroupInfo, true);
		for (auto &pair : baseGroupInfo.positions)
		{
			auto& positionInfo = pair.second;
			//positionInfo.multiplier = 1;
			//if (positionInfo.pInstrument->instrumentType == InstrumentType::Options)
			//{
			//	setOptionSpread(positionInfo, true);
			//}
			DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
		}
		MarketDataService::getInstance().unsubscribeMarketData(&baseGroupInfo);
	}
	OrderService::getInstance().unregisterTradeListener(this);
	OrderService::getInstance().unregisterOrderListener(this);
	RiskService::getInstance().unregisterRiskListener(this);
	LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
	return true;
}

void EnhancedFutureHedgeQuotingAdjustStrategy::strategyMain()
{
	try
	{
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
			}

			baseGroupInfo.cashDelta = 0;
			baseGroupInfo.vega = 0;
			for (auto &pair : baseGroupInfo.positions)
			{
				auto& instrumentId = pair.first;
				auto& positionInfo = pair.second;
				auto pInstrument = positionInfo.pInstrument;
				if (pInstrument->instrumentType == InstrumentType::Options)
				{
					auto const& risk = _riskMapCache[instrumentId];
					positionInfo.position = risk.longPosition - risk.shortPosition;
					/* auto actualSpread = (pInstrument->askOffset - pInstrument->bidOffset);
					 auto spread = std::min<int>(actualSpread, std::max<int>(actualSpread / positionInfo.multiplier, 1));
					 if (spread != positionInfo.spread)
					 {
						 positionInfo.spread = spread;
					 }*/
					if (_baseFadeFlag)
					{
						auto actualBaseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];
						auto baseSpread = (int)((double)actualBaseSpread / positionInfo.multiplier + 0.5);
						if (baseSpread != positionInfo.baseSpread)
						{
							positionInfo.baseSpread = baseSpread;
						}
					}
					if (_volFadeFlag)
					{
						auto actualVolatilitySpread = pInstrument->volatilityAskSpread[_level] - pInstrument->volatilityBidSpread[_level];
						auto volatilitySpread = (int)((double)actualVolatilitySpread / positionInfo.multiplier + 0.5);
						if (volatilitySpread != positionInfo.volatilitySpread)
						{
							positionInfo.volatilitySpread = volatilitySpread;
						}
					}
					baseGroupInfo.cashDelta += risk.skewCashDelta;
					baseGroupInfo.vega += risk.vega;
				}
				else if (pInstrument->instrumentType == InstrumentType::Futures)
				{
					double S0 = OptionPricingUtility::getNarrowS0(*pInstrument);
					double delta = OptionPricingUtility::getDelta(*pInstrument);
					positionInfo.position = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
					baseGroupInfo.cashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.position;
				}
				//LOG4CPLUS_INFO(_logger, "Instrument recalc[" << positionInfo.toString() << "]");
			}

			if (baseGroupInfo.panicTimes < _maxPanicTimes)
			{
				if (isPanicMode(baseGroupInfo) != PanicSignal::NO_PANIC)
				{
					baseGroupInfo.panicTimes++;
					for (auto expiry : baseGroupInfo.expiries)
					{
						expiry->panicModeMultiplier = (double)expiry->panicModeMultiplier * _panicModeMultiplier + 0.5;
					}
				}
			}
			if (baseGroupInfo.panicTimes)
			{
				bool panicResetFlag = true;
				for (auto expiry : baseGroupInfo.expiries)
				{
					if (expiry->panicModeMultiplier != DOUBLE_MULTIPLIER)
					{
						panicResetFlag = false;
						break;
					}
				}
				if (panicResetFlag)
				{
					baseGroupInfo.panicTimes = 0;
				}
			}

			doSetSpread(baseGroupInfo);
            setOptionOffset(baseGroupInfo);
			if (baseGroupInfo.pHedgeInstrument)
			{
				baseGroupInfo.processMarketDatas();
				doHedge(baseGroupInfo);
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

void EnhancedFutureHedgeQuotingAdjustStrategy::setOptionSpread(PositionSpread & positionSpread_, bool resetFlag_)
{
    auto pInstrument = positionSpread_.pInstrument;

	//同类乘数相抵
	int selfDelta = abs(pInstrument->skewCashDelta);
	int parityDelta = abs(InstrumentManager::getInstance().getInstruments()[pInstrument->callPutMapIndex].skewCashDelta);
	double putCallAdjustMultiplier = 1.0;
	if (selfDelta != 0)
	{
		putCallAdjustMultiplier = min<double>((double)parityDelta / (selfDelta + parityDelta), 1.0);
	}

	auto& strikeVec = positionSpread_.pBaseGroup->strikeVector;
	size_t strikeSize = strikeVec.size();
	size_t i = 0;
	for (auto& strikeData : strikeVec)
	{
		if (strikeData.strike == pInstrument->strike)
		{
			break;
		}
		++i;
	}
	if (i >= strikeSize)
	{
		LOG4CPLUS_ERROR(_logger, "在strike表中没有找到对应strike!: instrumentId=" << pInstrument->instrumentId);
		return;
	}
	if (strikeSize == 0)
	{
		LOG4CPLUS_ERROR(_logger, "strike表为空!: instrumentId=" << pInstrument->instrumentId);
		return;
	}

	double averagePosition = 0.0;
	double selfWeight = _selfWeight;
	double parityWeight = _parityWeight;
	double otherWeight = _otherWeight;

	//这里现在写死只考虑最近邻持仓
	if (strikeSize == 1)//只有一个
	{
		auto& selfRisk = _riskMapCache[strikeVec[0].callInstrumentId];
		auto& parityRisk = _riskMapCache[strikeVec[0].putInstrumentId];
		
		int selfNetPosition = selfRisk.longPosition - selfRisk.shortPosition;
		int parityNetPosition = parityRisk.longPosition - parityRisk.shortPosition;

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight) / (selfWeight + parityWeight);
	}
	else if (i == 0)//第一个
	{
		auto& selfRisk = _riskMapCache[strikeVec[i].callInstrumentId];
		auto& parityRisk = _riskMapCache[strikeVec[i].putInstrumentId];
		auto& nextRisk = _riskMapCache[strikeVec[i + 1].callInstrumentId];
		auto& nextParityRisk = _riskMapCache[strikeVec[i + 1].putInstrumentId];

		int selfNetPosition = selfRisk.longPosition - selfRisk.shortPosition;
		int parityNetPosition = parityRisk.longPosition - parityRisk.shortPosition;
		int nextNetPosition = nextRisk.longPosition - nextRisk.shortPosition;
		int nextParityNetPosition = nextParityRisk.longPosition - nextParityRisk.shortPosition;

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + nextNetPosition * otherWeight + nextParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 2.0);
	}
	else if (i == strikeSize - 1)//最后一个
	{
		auto& selfRisk = _riskMapCache[strikeVec[i].callInstrumentId];
		auto& parityRisk = _riskMapCache[strikeVec[i].putInstrumentId];
		auto& lastRisk = _riskMapCache[strikeVec[i - 1].callInstrumentId];
		auto& lastParityRisk = _riskMapCache[strikeVec[i - 1].putInstrumentId];

		int selfNetPosition = selfRisk.longPosition - selfRisk.shortPosition;
		int parityNetPosition = parityRisk.longPosition - parityRisk.shortPosition;
		int lastNetPosition = lastRisk.longPosition - lastRisk.shortPosition;
		int lastParityNetPosition = lastParityRisk.longPosition - lastParityRisk.shortPosition;

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + lastNetPosition * otherWeight + lastParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 2.0);
	}
	else
	{
		auto& lastRisk = _riskMapCache[strikeVec[i - 1].callInstrumentId];
		auto& lastParityRisk = _riskMapCache[strikeVec[i - 1].putInstrumentId];
		auto& selfRisk = _riskMapCache[strikeVec[i].callInstrumentId];
		auto& parityRisk = _riskMapCache[strikeVec[i].putInstrumentId];
		auto& nextRisk = _riskMapCache[strikeVec[i + 1].callInstrumentId];
		auto& nextParityRisk = _riskMapCache[strikeVec[i + 1].putInstrumentId];

		int lastNetPosition = lastRisk.longPosition - lastRisk.shortPosition;
		int lastParityNetPosition = lastParityRisk.longPosition - lastParityRisk.shortPosition;
		int selfNetPosition = selfRisk.longPosition - selfRisk.shortPosition;
		int parityNetPosition = parityRisk.longPosition - parityRisk.shortPosition;
		int nextNetPosition = nextRisk.longPosition - nextRisk.shortPosition;
		int nextParityNetPosition = nextParityRisk.longPosition - nextParityRisk.shortPosition;

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + nextNetPosition * otherWeight + nextParityNetPosition * otherWeight + lastNetPosition * otherWeight + lastParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 4.0);
	}
	int maxSpreadThreshold = _maxSpreadThreshold;
	int netPos = max<int>(min<int>((int)(averagePosition + 0.5), maxSpreadThreshold), -maxSpreadThreshold);
    positionSpread_.spreadBias = (double)netPos / maxSpreadThreshold / 2 * putCallAdjustMultiplier + 0.5;
	
	if (resetFlag_)
	{
		positionSpread_.multiplier = 1.0;
	}
	else
	{
		positionSpread_.multiplier = std::max<double>(abs(averagePosition) / maxSpreadThreshold, 1.0);
	}
	
	//int spread = positionSpread_.spread * positionSpread_.multiplier + 0.5;
	/*pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
	pInstrument->askOffset = spread + pInstrument->bidOffset;*/

	if (_baseFadeFlag)
	{
		int baseSpread = positionSpread_.baseSpread * positionSpread_.multiplier + 0.5;
		pInstrument->baseBidSpread[_level] = -(int)(baseSpread * positionSpread_.spreadBias + 0.5);
		pInstrument->baseAskSpread[_level] = baseSpread + pInstrument->baseBidSpread[_level];
	}
	if (_volFadeFlag)
	{
		int volatilitySpread = positionSpread_.volatilitySpread * positionSpread_.multiplier + 0.5;
		pInstrument->volatilityBidSpread[_level] = -(int)(volatilitySpread * positionSpread_.spreadBias + 0.5);
		pInstrument->volatilityAskSpread[_level] = volatilitySpread + pInstrument->volatilityBidSpread[_level];
	}
}

void EnhancedFutureHedgeQuotingAdjustStrategy::setOptionOffset(BaseInstrumentGroup &groupInfo_)
{
	double targetVega = _targetVega;
	double vegaFadeLowerBound = _vegaFadeLowerBound;
	double vegaFadeUpperBound = _vegaFadeUpperBound;
	double maxVolOffset = _maxVolOffset;

	double vega = groupInfo_.vega - targetVega;
	if (vega > -vegaFadeLowerBound && vega < vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = 0;
		}
	}
	else if (vega > vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-min(vega, vegaFadeUpperBound) + vegaFadeLowerBound) / (vegaFadeUpperBound - vegaFadeLowerBound) * maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}
	else if (vega < -vegaFadeLowerBound)
	{
		for (auto pExpiry : groupInfo_.expiries)
		{
			pExpiry->volOffset = (-max(vega, -vegaFadeUpperBound) - vegaFadeLowerBound) / (vegaFadeUpperBound - vegaFadeLowerBound) * maxVolOffset * DOUBLE_MULTIPLIER;
		}
	}
}

void EnhancedFutureHedgeQuotingAdjustStrategy::processRisks()
{
	Risk risk;
	while (_riskQueue.try_dequeue(risk))
	{
		_riskMapCache[risk.instrumentId] = risk;

		for (auto &pair : _baseInstrumentGroups)
		{
			auto &baseGroupInfo = pair.second;
			if (baseGroupInfo.pHedgeInstrument && !strcmp(baseGroupInfo.pHedgeInstrument->instrumentId, risk.instrumentId))
			{
				baseGroupInfo.riskUpdated = true;
				break;
			}
		}
	}
}

void EnhancedFutureHedgeQuotingAdjustStrategy::doHedge(BaseInstrumentGroup &baseGroupInfo)
{
	auto delta = baseGroupInfo.cashDelta;
	double targetDelta = _targetDelta;
	double deltaHedgeMinThreshold = _deltaHedgeMinThreshold;
	double deltaHedgeMaxThreshold = _deltaHedgeMaxThreshold;

	auto pInstrument = baseGroupInfo.pHedgeInstrument;
	if (!pInstrument) return;
	switch (baseGroupInfo.hedgeStatus)
	{
	case TradingStatus::Ready:
	{
		if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
		{
			break;
		}
		if (delta < deltaHedgeMinThreshold)
		{
			if (pInstrument->bidSideTradingFlag[_level] == 0)
			{
				break;
			}
			if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level])
			{
				break;
			}
			if (baseGroupInfo.worryMode && !baseGroupInfo.hedgeMarketDataUpdated && !baseGroupInfo.riskUpdated)
			{
				/*LOG4CPLUS_DEBUG(_logger, "对冲合约：" << pInstrument->instrumentId << ", worryMode=" << baseGroupInfo.worryMode << ", hedgeMarketDataUpdated=" << baseGroupInfo.hedgeMarketDataUpdated << ", riskUpdated=" << baseGroupInfo.riskUpdated);*/
				break;
			}
			auto askMarketPrice = pInstrument->ask1PriceOnMarket;
			auto bidMarketPrice = pInstrument->bid1PriceOnMarket;
			if (askMarketPrice == numeric_limits<int64_t>::lowest() || bidMarketPrice == numeric_limits<int64_t>::lowest())
			{
				break;
			}
			int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
			auto bidWorstPrice = bidMarketPrice + _maxCrossPriceNumOfTicks * tick;
			if (askMarketPrice > bidWorstPrice)
			{
				/*LOG4CPLUS_DEBUG(_logger, "对冲合约：" << pInstrument->instrumentId << ", askMarketPrice=" << askMarketPrice << ", bidWorstPrice=" << bidWorstPrice << ", bidMarketPrice=" << bidMarketPrice);*/
				break;
			}
			double oneFutureDelta = pInstrument->instrumentMultiplier*OptionPricingUtility::getNarrowS0(*pInstrument);
			int overRiskFutureNum = 0;
			if (_targetHedgeFlag)
			{
				overRiskFutureNum = (targetDelta - delta) / oneFutureDelta;
			}
			else
			{
				overRiskFutureNum = (deltaHedgeMinThreshold - delta) / oneFutureDelta + 1.0;
			}
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			order.longShort = LONG_;
			if (baseGroupInfo.worryMode)
			{
				order.orderPrice = bidWorstPrice;
			}
			else
			{
				order.orderPrice = askMarketPrice;
			}
			order.openClose = CLOSE;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = order.orderPrice;
			strcpy(order.comments, "Hedge");
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", deltaHedgeMinThreshold=" << deltaHedgeMinThreshold << ", delta=" << delta << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
		else if (delta > deltaHedgeMaxThreshold)
		{
			if (pInstrument->askSideTradingFlag[_level] == 0)
			{
				break;
			}
			if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
			{
				break;
			}
			if (baseGroupInfo.worryMode && !baseGroupInfo.hedgeMarketDataUpdated && !baseGroupInfo.riskUpdated)
			{
				/*LOG4CPLUS_DEBUG(_logger, "对冲合约：" << pInstrument->instrumentId << ", worryMode=" << baseGroupInfo.worryMode << ", hedgeMarketDataUpdated=" << baseGroupInfo.hedgeMarketDataUpdated << ", riskUpdated=" << baseGroupInfo.riskUpdated);*/
				break;
			}
			auto askMarketPrice = pInstrument->ask1PriceOnMarket;
			auto bidMarketPrice = pInstrument->bid1PriceOnMarket;
			if (askMarketPrice == numeric_limits<int64_t>::lowest() || bidMarketPrice == numeric_limits<int64_t>::lowest())
			{
				break;
			}
			int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
			auto askWorstPrice = askMarketPrice - _maxCrossPriceNumOfTicks * tick;
			if (bidMarketPrice < askWorstPrice)
			{
				/*LOG4CPLUS_DEBUG(_logger, "对冲合约：" << pInstrument->instrumentId << ", bidMarketPrice=" << bidMarketPrice << ", askWorstPrice=" << askWorstPrice << ", askMarketPrice=" << askMarketPrice);*/
				break;
			}
			double oneFutureDelta = pInstrument->instrumentMultiplier*OptionPricingUtility::getNarrowS0(*pInstrument);
			int overRiskFutureNum = 0;
			if (_targetHedgeFlag)
			{
				overRiskFutureNum = (delta - targetDelta) / oneFutureDelta + 1.0;
			}
			else
			{
				overRiskFutureNum = (delta - deltaHedgeMaxThreshold) / oneFutureDelta + 1.0;
			}
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			order.longShort = SHORT_;
			if (baseGroupInfo.worryMode)
			{
				order.orderPrice = askWorstPrice;
			}
			else
			{
				order.orderPrice = bidMarketPrice;
			}
			order.openClose = CLOSE;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = order.orderPrice;
			strcpy(order.comments, "Hedge");
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", deltaHedgeMaxThreshold=" << deltaHedgeMaxThreshold << ", delta=" << delta << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
		else
		{
			baseGroupInfo.worryMode = false;
		}
	}
	break;
	case TradingStatus::PendingHedge:
		if (!baseGroupInfo.pHedgeOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Order: instrumentId=" << pInstrument->instrumentId << endl;
			assert(false);
		}
		switch (baseGroupInfo.pHedgeOrder->orderStatus)
		{
		case PENDING_ADD:
		case EXCHANGE_ORDER:
		case PARTIAL_FILLED:
		case PENDING_DELETE:
			break;
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Hedge Deleted:" << *baseGroupInfo.pHedgeOrder);
			if (baseGroupInfo.pHedgeOrder->volumeTraded == 0)
			{
				if (baseGroupInfo.worryMode)
				{
					baseGroupInfo.hedgeStatus = TradingStatus::Ready;
					baseGroupInfo.hedgeMarketDataUpdated = false;
				}
				else
				{
					baseGroupInfo.hedgeStatus = TradingStatus::Ready;
					baseGroupInfo.worryMode = true;
				}
			}
			else
			{
				baseGroupInfo.hedgeStatus = TradingStatus::Hedged;
				baseGroupInfo.riskUpdated = false;
				baseGroupInfo.worryMode = false;
			}
			break;
		case INSERT_FAILED:
			LOG4CPLUS_INFO(_logger, "Hedge Insert Failed:" << *baseGroupInfo.pHedgeOrder);
			baseGroupInfo.hedgeStatus = TradingStatus::Ready;
			break;
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Hedge Filled:" << *baseGroupInfo.pHedgeOrder);
			baseGroupInfo.hedgeStatus = TradingStatus::Hedged;
			baseGroupInfo.riskUpdated = false;
			baseGroupInfo.worryMode = false;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << baseGroupInfo.pHedgeOrder->orderStatus);
			std::cout << "FATAL: Unknown Order Status:" << baseGroupInfo.pHedgeOrder->orderStatus << endl;
			assert(false);
			break;
		}
		break;
	case TradingStatus::Hedged:
		if (baseGroupInfo.riskUpdated)
		{
			LOG4CPLUS_INFO(_logger, "Go Ready: instrumentId=" << pInstrument->instrumentId);
			baseGroupInfo.hedgeStatus = TradingStatus::Ready;
		}
		break;
	default:
		break;
	}
}

void EnhancedFutureHedgeQuotingAdjustStrategy::doSetSpread(BaseInstrumentGroup &baseGroupInfo, bool resetFlag_)
{
	for (auto &pair : baseGroupInfo.positions)
	{
		auto& positionInfo = pair.second;
		auto pInstrument = positionInfo.pInstrument;
		if (pInstrument->instrumentType == InstrumentType::Options)
		{
			setOptionSpread(positionInfo, resetFlag_);
		}
	}
}

EnhancedFutureHedgeQuotingAdjustStrategy::PanicSignal EnhancedFutureHedgeQuotingAdjustStrategy::isPanicMode(BaseInstrumentGroup &groupInfo_)
{
	PanicSignal ret = PanicSignal::NO_PANIC;

	double targetDelta = _targetDelta;
	double targetVega = _targetVega;
	double panicChangeDelta = _panicChangeDelta;
	double panicTotalDelta = _panicTotalDelta;
	double panicChangeVega = _panicChangeVega;
	double panicTotalVega = _panicTotalVega;

	if (!groupInfo_.thisWindowPanic)
	{
		if (abs(groupInfo_.cashDelta - groupInfo_.lastCashDelta) > panicChangeDelta
			&& abs(groupInfo_.cashDelta - targetDelta) > abs(groupInfo_.lastCashDelta - targetDelta))
		{
			LOG4CPLUS_INFO(_logger, "Delta Change触发Panic: cashDelta=" << groupInfo_.cashDelta
				<< ", lastCashDelta=" << groupInfo_.lastCashDelta << ", panicChangeDelta=" << panicChangeDelta);
			ret = PanicSignal::DELTA_CHANGE;
			groupInfo_.thisWindowPanic = true;
		}
		else if (abs(groupInfo_.vega - groupInfo_.lastVega) > panicChangeVega
			&& abs(groupInfo_.vega - targetVega) > abs(groupInfo_.lastVega - targetVega))
		{
			LOG4CPLUS_INFO(_logger, "Vega Change触发Panic: vega=" << groupInfo_.vega
				<< ", lastVega=" << groupInfo_.lastVega << ", panicChangeVega=" << panicChangeVega);
			ret = PanicSignal::VEGA_CHANGE;
			groupInfo_.thisWindowPanic = true;
		}
		else if (abs(groupInfo_.cashDelta - targetDelta) > panicTotalDelta)
		{
			LOG4CPLUS_INFO(_logger, "Delta Total触发Panic: cashDelta=" << groupInfo_.cashDelta
				<< ", targetDelta=" << targetDelta << ", panicTotalDelta=" << panicTotalDelta);
			ret = PanicSignal::DELTA_TOTAL;
			groupInfo_.thisWindowPanic = true;
		}
		else if (abs(groupInfo_.vega - targetVega) > panicTotalVega)
		{
			LOG4CPLUS_INFO(_logger, "Vega Total触发Panic: vega=" << groupInfo_.vega
				<< ", targetVega=" << targetVega << ", panicTotalVega=" << panicTotalVega);
			ret = PanicSignal::VEGA_TOTAL;
			groupInfo_.thisWindowPanic = true;
		}
	}

	if (steady_clock::now() > groupInfo_.panicWindowStartTime + static_cast<std::chrono::milliseconds>(_panicWindow))
	{
		groupInfo_.lastCashDelta = groupInfo_.cashDelta;
		groupInfo_.lastVega = groupInfo_.vega;
		groupInfo_.thisWindowPanic = false;
		
		//自动清成交
		for (auto &pair : groupInfo_.positions)
		{
			auto& positionInfo = pair.second;
			auto pInstrument = positionInfo.pInstrument;
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				pInstrument->bidSideTradedToClear[_level] = 0;
				pInstrument->askSideTradedToClear[_level] = 0;
			}
		}
		groupInfo_.panicWindowStartTime = chrono::steady_clock::now();
	}
	return ret;
}

void EnhancedFutureHedgeQuotingAdjustStrategy::BaseInstrumentGroup::onMessage(MarketData const& marketData_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_marketDataQueue.try_enqueue(marketData_));
		if (retries >= MAX_SEND_RETRIES)
		{
			LOG4CPLUS_ERROR(*strategyLogger, "将MarketData(" << ::toString(marketData_) << ")推入队列时出现超过最大尝试次数.");
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(*strategyLogger, "将MarketData(" << ::toString(marketData_) << ")推入队列时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(*strategyLogger, "将MarketData(" << ::toString(marketData_) << ")推入队列时出现异常.异常信息:无");
	}
}

void EnhancedFutureHedgeQuotingAdjustStrategy::BaseInstrumentGroup::processMarketDatas()
{
	MarketData marketData;
	while (_marketDataQueue.try_dequeue(marketData))
	{
		if (marketData.instrumentId == pHedgeInstrument->instrumentId)
		{
			hedgeMarketData = marketData;
			hedgeMarketDataUpdated = true;
		}
	}
}