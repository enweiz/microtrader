#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include <algorithm>
#include <cmath>

#include "EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"
#include "../OptionPricingUtility.h"
#include "../StrategyManager.h"

using namespace std;
using namespace std::chrono;

EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy(int id_,
		PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setFullParameters(parameters_);
}

std::string EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::getParameters() const
{
	stringstream ss;
	ss << _maxSpreadThreshold//0
		<< _delimeter << _vegaFadeLowerBound//1
		<< _delimeter << _vegaFadeUpperBound//2
		<< _delimeter << _maxVolOffset//3
		<< _delimeter << _targetDelta//4
		<< _delimeter << _targetVega//5

		<< _delimeter << _selfWeight//6
		<< _delimeter << _parityWeight//7
		<< _delimeter << _otherWeight//8

		<< _delimeter << _panicWindow//9
		<< _delimeter << _panicModeMultiplier//10
		<< _delimeter << _maxPanicTimes//11
		<< _delimeter << _panicChangeDelta//12
		<< _delimeter << _panicTotalDelta//13
		<< _delimeter << _panicChangeVega//14
		<< _delimeter << _panicTotalVega//15

		<< _delimeter << _maxCrossPriceNumOfTicks//16
		<< _delimeter << _deltaHedgeMinThreshold//17
		<< _delimeter << _deltaHedgeMaxThreshold//18

		<< _delimeter << _detectNumOfTicks//19
		<< _delimeter << _timeToAutoRequote//20

		<< _delimeter << _timeToGetVega//21
		<< _delimeter << _endTargetVega//22
		<< _delimeter << _activeVegaProtectBand//23
		<< _delimeter << _activeVegaInstrumentPairNum//24
		<< _delimeter << _activeVegaTotalProtectBandMaxThreshold//25
		<< _delimeter << _activeVegaTotalProtectBandMinThreshold//26

		<< _delimeter << _futureHedgeFlag//27
		<< _delimeter << _targetHedgeFlag//28
		<< _delimeter << _baseFadeFlag//29
		<< _delimeter << _volFadeFlag//30
		<< _delimeter << _futureDetectFlag//31
		<< _delimeter << _activeGetVegaSwitch//32
		<< _delimeter << _concealmentActiveFlag//33

        << _delimeter << _autoAdjustTargetPositionFlag//34
        << _delimeter << _autoAdjustTargetPositionCycle//35
        << _delimeter << _faderBaseVolume//36
        << _delimeter << _parityForwardBaseVolume//37
        << _delimeter << _forwardVolumeFlag //38

        << _delimeter << _hedgingTradeFlag // 39
        << _delimeter << _deltaHedgeTradeThreshold // 40

		//只读参数
        << _delimeter << _timeToGetVegaLeft// 41
        << _delimeter << _startTargetVega;// 42


	return ss.str();
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::setParameters(std::string const& paramStr_)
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
		{
			auto newDetectNumOfTicks = stoi(value);
			_detectNumOfTicks = newDetectNumOfTicks < 1 ? 1 : newDetectNumOfTicks;
		}
		if (getline(ss, value, _delimeter))
			_timeToAutoRequote = stoi(value);

		if (getline(ss, value, _delimeter))
		{
			int newTimeToGetVega = stoi(value);
			_timeToGetVega = newTimeToGetVega < 0 ? 0 : newTimeToGetVega;
		}
		if (getline(ss, value, _delimeter))
			_endTargetVega = stod(value);
		if (getline(ss, value, _delimeter))
			_activeVegaProtectBand = stod(value);
		if (getline(ss, value, _delimeter))
		{
			int newActiveVegaInstrumentPairNum = stoi(value);
			_activeVegaInstrumentPairNum = newActiveVegaInstrumentPairNum < 0 ? 0 : newActiveVegaInstrumentPairNum;
		}
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMinThreshold = stod(value);

		if (getline(ss, value, _delimeter))
		{
			_futureHedgeFlag = stoi(value);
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
		if (getline(ss, value, _delimeter))
			_targetHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_baseFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_volFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_futureDetectFlag = stoi(value);
		if (getline(ss, value, _delimeter))
		{
			//bool newActiveGetVegaSwitch = stoi(value);
			//
			////自动操作状态不可控制targetVega
			//if (!_activeGetVegaSwitch || !newActiveGetVegaSwitch)
			//{
			//	_targetVega = newManualTargetVega;
			//}
			//
			////主动拿vega起始值初始化
			//if (newActiveGetVegaSwitch && !_activeGetVegaSwitch)
			//{
			//	_startTargetVega = _targetVega;
			//	_timeToGetVegaLeft = _timeToGetVega;
			//	for (auto &pair : _baseInstrumentGroups)
			//	{
			//		auto &baseGroupInfo = pair.second;
			//		baseGroupInfo._ATMVolInitFlag = false;
			//	}
			//}
			_activeGetVegaSwitch = false;
			//if (!_activeGetVegaSwitch)
			//{
			//	_endTargetVega = _targetVega;
			//}
		}
		if (getline(ss, value, _delimeter))
			_concealmentActiveFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionFlag = stoi(value);
			//_timeToGetVegaLeft = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionCycle = stoi(value);
			//_startTargetVega = stod(value);
        if (getline(ss, value, _delimeter))
            _faderBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _parityForwardBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _forwardVolumeFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            _hedgingTradeFlag = stoi(value);
        if (getline(ss, value, _delimeter))
			_deltaHedgeTradeThreshold = stod(value);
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::setFullParameters(std::string const& paramStr_)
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

		if (getline(ss, value, _delimeter))
		{
			auto newDetectNumOfTicks = stoi(value);
			_detectNumOfTicks = newDetectNumOfTicks < 1 ? 1 : newDetectNumOfTicks;
		}
		if (getline(ss, value, _delimeter))
			_timeToAutoRequote = stoi(value);

		if (getline(ss, value, _delimeter))
		{
			int newTimeToGetVega = stoi(value);
			_timeToGetVega = newTimeToGetVega < 0 ? 0 : newTimeToGetVega;
		}
		if (getline(ss, value, _delimeter))
			_endTargetVega = stod(value);
		if (getline(ss, value, _delimeter))
			_activeVegaProtectBand = stod(value);
		if (getline(ss, value, _delimeter))
		{
			int newActiveVegaInstrumentPairNum = stoi(value);
			_activeVegaInstrumentPairNum = newActiveVegaInstrumentPairNum < 0 ? 0 : newActiveVegaInstrumentPairNum;
		}
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMinThreshold = stod(value);

		if (getline(ss, value, _delimeter))
		{
			_futureHedgeFlag = stoi(value);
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
		if (getline(ss, value, _delimeter))
			_targetHedgeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_baseFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_volFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter))
			_futureDetectFlag = stoi(value);
		if (getline(ss, value, _delimeter))
		{
			//bool newActiveGetVegaSwitch = stoi(value);
			////主动拿vega起始值初始化
			//if (newActiveGetVegaSwitch && !_activeGetVegaSwitch)
			//{
			//	_startTargetVega = _targetVega;
			//	_timeToGetVegaLeft = _timeToGetVega;
			//	for (auto &pair : _baseInstrumentGroups)
			//	{
			//		auto &baseGroupInfo = pair.second;
			//		baseGroupInfo._ATMVolInitFlag = false;
			//	}
			//}
			_activeGetVegaSwitch = false;
			//if (!_activeGetVegaSwitch)
			//{
			//	_endTargetVega = _targetVega;
			//}
		}
		if (getline(ss, value, _delimeter))
			_concealmentActiveFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionFlag = stoi(value);
			//_timeToGetVegaLeft = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionCycle = stoi(value);
			//_startTargetVega = stod(value);
        if (getline(ss, value, _delimeter))
            _faderBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _parityForwardBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _forwardVolumeFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            _hedgingTradeFlag = stoi(value);
        if (getline(ss, value, _delimeter))
			_deltaHedgeTradeThreshold = stod(value);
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
void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::setQuickParameters(std::string const& paramStr_)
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
		{
			if (!_activeGetVegaSwitch)
			{
				_targetVega = stod(value);
			}
		}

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
			_maxPanicTimes = newMaxPanicTimes < 1 ? 1 : newMaxPanicTimes;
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
		{
			auto newDetectNumOfTicks = stoi(value);
			_detectNumOfTicks = newDetectNumOfTicks < 0 ? 0 : newDetectNumOfTicks;
		}
		if (getline(ss, value, _delimeter))
			_timeToAutoRequote = stoi(value);

		if (getline(ss, value, _delimeter))
		{
			if (!_activeGetVegaSwitch)
			{
				int newTimeToGetVega = stoi(value);
				_timeToGetVega = newTimeToGetVega < 0 ? 0 : newTimeToGetVega;
			}
		}
		if (getline(ss, value, _delimeter))
		{
			if (!_activeGetVegaSwitch)
			{
				_endTargetVega = stod(value);
			}
		}
		if (getline(ss, value, _delimeter))
			_activeVegaProtectBand = stod(value);
		if (getline(ss, value, _delimeter))
		{
			int newActiveVegaInstrumentPairNum = stoi(value);
			_activeVegaInstrumentPairNum = newActiveVegaInstrumentPairNum < 0 ? 0 : newActiveVegaInstrumentPairNum;
		}
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMaxThreshold = stod(value);
		if (getline(ss, value, _delimeter))
			_activeVegaTotalProtectBandMinThreshold = stod(value);

		if (getline(ss, value, _delimeter));
		//{
		//	_futureHedgeFlag = stoi(value);
		//	if (!_futureHedgeFlag)
		//	{
		//		for (auto &pair : _baseInstrumentGroups)
		//		{
		//			auto &baseGroupInfo = pair.second;
		//			if (baseGroupInfo.pHedgeInstrument)
		//			{
		//				//初始化时默认对冲开关为关，置对应期货m为0
		//				baseGroupInfo.pHedgeInstrument->askSideTradingFlag[_level] = 0;
		//				baseGroupInfo.pHedgeInstrument->bidSideTradingFlag[_level] = 0;
		//			}
		//		}
		//	}
		//	else
		//	{
		//		_targetDelta = (_deltaHedgeMinThreshold + _deltaHedgeMaxThreshold)*0.5;
		//	}
		//}
		if (getline(ss, value, _delimeter))
			/*_targetHedgeFlag = stoi(value)*/;
		if (getline(ss, value, _delimeter));
			//_baseFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter));
			//_volFadeFlag = stoi(value);
		if (getline(ss, value, _delimeter));
			//_futureDetectFlag = stoi(value);
		if (getline(ss, value, _delimeter))
		{
			bool newActiveGetVegaSwitch = stoi(value);
			//主动拿vega起始值初始化
			if (newActiveGetVegaSwitch && !_activeGetVegaSwitch)
			{
				_startTargetVega = _targetVega;
				_timeToGetVegaLeft = _timeToGetVega;
				_activeGetVegaFinishTime = steady_clock::now() + static_cast<std::chrono::seconds>(_timeToGetVegaLeft);
				for (auto &pair : _baseInstrumentGroups)
				{
					auto &baseGroupInfo = pair.second;
					//baseGroupInfo._ATMVolInitFlag = false;

					//如果期限实际vega在主动期间另一侧则不执行主动操作
					if ((_startTargetVega - _endTargetVega)*(baseGroupInfo.vega - _endTargetVega) > 0.0)
					{
						baseGroupInfo.activeGetVegaFlag = true;
						baseGroupInfo.midTargetVega = _targetVega;

						LOG4CPLUS_DEBUG(_logger, "Base Group start Active Vega: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
							<< ", _startTargetVega=" << _startTargetVega << ", _endTargetVega=" << _endTargetVega
							<< ", vega=" << baseGroupInfo.vega << ", midTargetVega=" << baseGroupInfo.midTargetVega);
					}
					else
					{
						baseGroupInfo.activeGetVegaFlag = false;
						baseGroupInfo.midTargetVega = _endTargetVega;

						LOG4CPLUS_DEBUG(_logger, "Base Group doesn't start Active Vega: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
							<< ", _startTargetVega=" << _startTargetVega << ", _endTargetVega=" << _endTargetVega
							<< ", vega=" << baseGroupInfo.vega << ", midTargetVega=" << baseGroupInfo.midTargetVega << ", _activeGetVegaSwitch=" << _activeGetVegaSwitch);
					}
				}
				_activeGetVegaSwitch = true;
			}
			else if (!newActiveGetVegaSwitch&&_activeGetVegaSwitch)
			{
				readyToStopFlag = true;
			}
			else
			{
				_activeGetVegaSwitch = newActiveGetVegaSwitch;
			}
			//if (!_activeGetVegaSwitch)
			//{
			//	_endTargetVega = _targetVega;
			//}
		}
		if (getline(ss, value, _delimeter))
			_concealmentActiveFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionFlag = stoi(value);
			//_timeToGetVegaLeft = stoi(value);

        if (getline(ss, value, _delimeter))
            _autoAdjustTargetPositionCycle = stoi(value);
			//_startTargetVega = stod(value);
        if (getline(ss, value, _delimeter))
            _faderBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _parityForwardBaseVolume = stoi(value);
        if (getline(ss, value, _delimeter))
            _forwardVolumeFlag = stoi(value);

        if (getline(ss, value, _delimeter))
            /*_hedgingTradeFlag = stoi(value)*/;
        if (getline(ss, value, _delimeter))
			_deltaHedgeTradeThreshold = stod(value);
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

bool EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::initStrategyJobs()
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
		instrument.activeAvoidFlag = false;
        if (!instrument.pBaseInstrument) continue;
        auto &baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument];
        baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
		if (instrument.instrumentType == InstrumentType::Futures)
		{
			LOG4CPLUS_ERROR(_logger, "pHedgeInstrument=" << instrument.instrumentId);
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
	QuoteService::getInstance().registerTradeListener(this);
	QuoteService::getInstance().registerOrderListener(this);
    RiskService::getInstance().registerRiskListener(this);
    processRisks();

	////主动操作限时初始化
	//if (_activeGetVegaSwitch)
	//{
		_activeGetVegaSwitch = false;
		readyToStopFlag = false;
		//_activeGetVegaFinishTime = steady_clock::now() + static_cast<std::chrono::seconds>(_timeToGetVegaLeft);
	//}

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


		baseGroupInfo.activeVegaStatus = ActiveVegaStatus::Ready;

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

bool EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::cleanUpStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");

	if (_activeGetVegaSwitch)
	{
		_timeToGetVegaLeft = duration_cast<seconds>(_activeGetVegaFinishTime - steady_clock::now()).count();
		_activeGetVegaSwitch = false;
		if (!syncDatabase())
		{
			LOG4CPLUS_ERROR(_logger, "vega主动操作剩余时间无法写入数据库，因为数据库操作失败！");
		}
		else
		{
			syncDatabase();
			StrategyManager::getInstance().publishStrategy(this);
		}
		_rePublishInitFlag = false;
	}

	_activeGetVegaSwitch = false;
	readyToStopFlag = false;
	if (_timeToGetVegaLeft)
	{
		_timeToGetVega = _timeToGetVegaLeft;
	}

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
			positionInfo.pInstrument->activeAvoidFlag = false;
			//positionInfo.multiplier = 1;
			//if (positionInfo.pInstrument->instrumentType == InstrumentType::Options)
			//{
			//	setOptionSpread(positionInfo, true);
			//}
			DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
		}
		MarketDataService::getInstance().unsubscribeMarketData(&baseGroupInfo);
	}

	RiskService::getInstance().unregisterRiskListener(this);
	
	while(true)
	{
		bool allOrderTerminated = true;
		for (auto &pair : _baseInstrumentGroups)
		{
			auto &baseGroupInfo = pair.second;
			if (baseGroupInfo.pAskDetectOrder)
			{
				auto& order = *baseGroupInfo.pAskDetectOrder;
				switch (order.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					allOrderTerminated = false;
					deleteOrder(order);
					break;
				default:
					baseGroupInfo.pAskDetectOrder = nullptr;
					break;
				}
			}
			if (baseGroupInfo.pBidDetectOrder)
			{
				auto& order = *baseGroupInfo.pBidDetectOrder;
				switch (order.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					allOrderTerminated = false;
					deleteOrder(order);
					break;
				default:
					baseGroupInfo.pBidDetectOrder = nullptr;
					break;
				}
			}
		}
		processOrders();
		if (allOrderTerminated)
		{
			break;
		}
	}

	OrderService::getInstance().unregisterTradeListener(this);
	OrderService::getInstance().unregisterOrderListener(this);
	QuoteService::getInstance().unregisterTradeListener(this);
	QuoteService::getInstance().unregisterOrderListener(this);
	LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
	return true;
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::strategyMain()
{
	try
	{
		unsigned int timeToGetVega = _timeToGetVega;
		bool activeGetVegaSwitch = _activeGetVegaSwitch;
		double endTargetVega = _endTargetVega;
		//主动操作中,控制变量随时间衰减
		bool allGroupVegaActiveFinishFlag = true;
		if (activeGetVegaSwitch)
		{
			int leftSecond = duration_cast<seconds>(_activeGetVegaFinishTime - steady_clock::now()).count();
			double newVega;
			if (leftSecond > 0)
			{
				newVega = (_startTargetVega - endTargetVega) * leftSecond / timeToGetVega + endTargetVega;
			}
			else
			{
				newVega = endTargetVega;
				leftSecond = 0;
				readyToStopFlag = true;
			}
			_timeToGetVegaLeft = leftSecond;
			_targetVega = newVega;

			//LOG4CPLUS_DEBUG(_logger, "Active Vega Decay: _targetVega=" << _targetVega << ", leftSecond=" << leftSecond);

			if (!_rePublishInitFlag)
			{
				_lastRePublishTime = steady_clock::now();
				syncDatabase();
				StrategyManager::getInstance().publishStrategy(this);
				_rePublishInitFlag = true;

				LOG4CPLUS_DEBUG(_logger, "Active Publish Init");
			}
			else if (auto nowTime = steady_clock::now(); nowTime > _lastRePublishTime + static_cast<std::chrono::milliseconds>(_timeToRePublish))
			{
				_lastRePublishTime = nowTime;
				syncDatabase();
				StrategyManager::getInstance().publishStrategy(this);

				//LOG4CPLUS_DEBUG(_logger, "Active Publish");
			}
		}

        if(_autoAdjustTargetPositionFlag)
		{
            auto nowTime = chrono::steady_clock::now();
            if (nowTime > _lastAdjustTargetPositionTime + static_cast<std::chrono::seconds>(_autoAdjustTargetPositionCycle))
            {
                _adjustFlag = true;
                _lastAdjustTargetPositionTime = nowTime;
            }
			else
			{
                _adjustFlag = false;
            }
        }
		else
		{
            _adjustFlag = false;
        }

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
            baseGroupInfo.tradeCashDelta = 0;
			baseGroupInfo.vega = 0;
			for (auto &pair : baseGroupInfo.positions)
			{
				//auto& instrumentId = pair.first;
				auto& positionInfo = pair.second;
				auto pInstrument = positionInfo.pInstrument;
				if (pInstrument->instrumentType == InstrumentType::Options)
				{
					//auto const& risk = _riskMapCache[instrumentId];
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
                    positionInfo.position = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
					
					double S0 = OptionPricingUtility::getNarrowS0(*pInstrument);
					double delta = OptionPricingUtility::getDelta(*pInstrument);
					baseGroupInfo.cashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.position;
					if (_hedgingTradeFlag)
					{
						baseGroupInfo.tradeCashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.tradePosition;
					}
					else
					{
						positionInfo.tradePosition = 0;
					}
					double vega = OptionPricingUtility::getVega(*pInstrument);
					baseGroupInfo.vega += pInstrument->instrumentMultiplier * vega * positionInfo.position;
					/*LOG4CPLUS_INFO(_logger, "baseGroupInfo risk recal: Instrument=" << pInstrument->instrumentId
						<< ", delta=" << delta << ", vega=" << vega << ", position=" << positionInfo.position);*/
					if (positionInfo.tradePosition != 0)
					{
						LOG4CPLUS_INFO(_logger, "Cal tradeCashDelta:" << pInstrument->instrumentId << " " << pInstrument->instrumentMultiplier * S0 * delta * positionInfo.tradePosition << " " << positionInfo.tradePosition);
					}
				}
				else if (pInstrument->instrumentType == InstrumentType::Futures)
				{
					double S0 = OptionPricingUtility::getNarrowS0(*pInstrument);
					double delta = OptionPricingUtility::getDelta(*pInstrument);
                    positionInfo.position = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
					baseGroupInfo.cashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.position;
					if (_hedgingTradeFlag)
					{
						baseGroupInfo.tradeCashDelta += pInstrument->instrumentMultiplier * S0 * delta * positionInfo.tradePosition;
					}
					else
					{
						positionInfo.tradePosition = 0;
					}
					if (positionInfo.tradePosition != 0)
					{
						LOG4CPLUS_INFO(_logger, "Cal tradeCashDelta:" << pInstrument->instrumentId << " " << pInstrument->instrumentMultiplier * S0 * delta * positionInfo.tradePosition << " " << positionInfo.tradePosition);
					}
                }
				//LOG4CPLUS_INFO(_logger, "Instrument recalc[" << positionInfo.toString() << "]");
			}
			LOG4CPLUS_INFO(_logger, "baseGroupInfo risk recal: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
				<< ", delta=" << baseGroupInfo.cashDelta << ", tradeDelta=" << baseGroupInfo.tradeCashDelta << ", vega=" << baseGroupInfo.vega << " stat:" << (int)baseGroupInfo._gammaHedgeStatus);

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

			if (baseGroupInfo.activeGetVegaFlag)
			{
				allGroupVegaActiveFinishFlag = false;

				if ((_startTargetVega - endTargetVega)*(baseGroupInfo.vega - endTargetVega) > 0.0)
				{
					baseGroupInfo.midTargetVega = _targetVega;

					//LOG4CPLUS_DEBUG(_logger, "Base Group Active Decay: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
					//	<< ", midTargetVega=" << baseGroupInfo.midTargetVega);
				}
				else
				{
					baseGroupInfo.midTargetVega = endTargetVega;
				}
				
				if (baseGroupInfo.activeVegaStatus == ActiveVegaStatus::Ready
					&& (_startTargetVega - endTargetVega)*(baseGroupInfo.vega - endTargetVega) <= 0.0)
				{
					baseGroupInfo.activeGetVegaFlag = false;

					LOG4CPLUS_DEBUG(_logger, "Base Group Active End: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
						<< ", midTargetVega=" << baseGroupInfo.midTargetVega);
				}
				else
				{
					//LOG4CPLUS_DEBUG(_logger, "Base Group Activing: baseGroupInfo=" << baseGroupInfo.pBaseInstrument->instrumentId
					//	<< ", midTargetVega=" << baseGroupInfo.midTargetVega);
					doActiveGetVega(baseGroupInfo);
				}
			}

			doSetSpread(baseGroupInfo);
            setOptionOffset(baseGroupInfo);
			if (baseGroupInfo.pHedgeInstrument)
			{
				baseGroupInfo.processMarketDatas();
				if (bool needHedge = deltaHedgeNeeded(baseGroupInfo);
					needHedge)
				{
					doHedge(baseGroupInfo);
				}
				if (_futureDetectFlag)
				{
					doDetect(baseGroupInfo);
				}
			}
        }

		if (allGroupVegaActiveFinishFlag && activeGetVegaSwitch)
		{
			_activeGetVegaSwitch = false;
			if (readyToStopFlag)
			{
				readyToStopFlag = false;
				if (_timeToGetVegaLeft)
				{
					_timeToGetVega = _timeToGetVegaLeft;
				}
			}
			else
			{
				_targetVega = endTargetVega;
			}
			_timeToGetVegaLeft = 0;
			syncDatabase();
			StrategyManager::getInstance().publishStrategy(this);

			LOG4CPLUS_DEBUG(_logger, "All finished. Active Vega End!");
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::setOptionSpread(PositionSpread & positionSpread_, bool resetFlag_)
{
    auto pInstrument = positionSpread_.pInstrument;

    int faderBaseVolume = _faderBaseVolume;
    int parityForwardBaseVolume = _parityForwardBaseVolume;
    bool forwardFlag = _forwardVolumeFlag;
    int netVolumeTraded = pInstrument->netVolumeTraded;
    if(pInstrument && faderBaseVolume > 0)
    {
        int multiplier = netVolumeTraded / faderBaseVolume;
        if(multiplier > 0)
        {
            pInstrument->bidFader = -multiplier;
            pInstrument->askFader = 0;
        }
        else if (multiplier < 0)
        {
            pInstrument->askFader = -multiplier;
            pInstrument->bidFader = 0;
        }
        else
        {
            pInstrument->bidFader = 0;
            pInstrument->askFader = 0;
        }
    }

    if(pInstrument){
        if(parityForwardBaseVolume > 0 && forwardFlag){
            if(netVolumeTraded > 0)
            {
                pInstrument->bidForwardVolumeMultiplier = 1;
                pInstrument->askForwardVolumeMultiplier = 1 - min(1.0,fabs((double)netVolumeTraded / parityForwardBaseVolume));
            }else if(netVolumeTraded < 0)
            {
                pInstrument->askForwardVolumeMultiplier = 1;
                pInstrument->bidForwardVolumeMultiplier = 1 - min(1.0,fabs((double)netVolumeTraded / parityForwardBaseVolume));
            }else{
                pInstrument->bidForwardVolumeMultiplier = 1;
                pInstrument->askForwardVolumeMultiplier = 1;
            }   
        }else{
            pInstrument->bidForwardVolumeMultiplier = 1;
            pInstrument->askForwardVolumeMultiplier = 1;
        }
    }
    //LOG4CPLUS_ERROR(_logger, "ID:" << pInstrument->instrumentId << " askmultiplier:" << pInstrument->askForwardVolumeMultiplier << " bidmultiplier:" << pInstrument->bidForwardVolumeMultiplier );

	//同类乘数相抵
	//int selfDelta = abs(pInstrument->skewCashDelta);
	//int parityDelta = abs(InstrumentManager::getInstance().getInstruments()[pInstrument->callPutMapIndex].skewCashDelta);
	//double putCallAdjustMultiplier = 1.0;
	//if (selfDelta != 0)
	//{
	//	putCallAdjustMultiplier = min<double>((double)parityDelta / (selfDelta + parityDelta), 1.0);
	//}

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

    size_t instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
    auto instruments = InstrumentManager::getInstance().getInstruments();

	//这里现在写死只考虑最近邻持仓
	if (strikeSize == 1)//只有一个
	{
        int selfNetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition - pInstrument->targetPosition;
        auto& parityIns = instruments[pInstrument->callPutMapIndex];
        int parityNetPosition = parityIns.totalLongPosition - parityIns.totalShortPosition - parityIns.targetPosition;

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight) / (selfWeight + parityWeight);

        if(_adjustFlag){
            pInstrument->targetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
        }
	}
	else if (i == 0)//第一个
	{
        int selfNetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition - pInstrument->targetPosition;

        auto& parityIns = instruments[pInstrument->callPutMapIndex];
        int parityNetPosition = parityIns.totalLongPosition - parityIns.totalShortPosition - parityIns.targetPosition;

        size_t nextIndex = hashInstrumentId(strikeVec[i + 1].callInstrumentId);
        int nextNetPosition = 0;
        if( nextIndex < instrumentSize){
            auto& nextIns = instruments[nextIndex];
            nextNetPosition = nextIns.totalLongPosition - nextIns.totalShortPosition - nextIns.targetPosition;
        }

        size_t nextParityIndex = hashInstrumentId(strikeVec[i + 1].putInstrumentId);
        int nextParityNetPosition = 0;
        if(nextParityIndex < instrumentSize){
            auto& nextParityIns = instruments[nextParityIndex];
            nextParityNetPosition = nextParityIns.totalLongPosition - nextParityIns.totalShortPosition - nextParityIns.targetPosition;
        }
		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + nextNetPosition * otherWeight + nextParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 2.0);

        if(_adjustFlag){
            pInstrument->targetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
        }
	}
	else if (i == strikeSize - 1)//最后一个
	{
        int selfNetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition - pInstrument->targetPosition;

        auto& parityIns = instruments[pInstrument->callPutMapIndex];
        int parityNetPosition = parityIns.totalLongPosition - parityIns.totalShortPosition - parityIns.targetPosition;

        size_t lastIndex = hashInstrumentId(strikeVec[i - 1].callInstrumentId);
        int lastNetPosition = 0;
        if( lastIndex < instrumentSize){
            auto& lastIns = instruments[lastIndex];
            lastNetPosition = lastIns.totalLongPosition - lastIns.totalShortPosition - lastIns.targetPosition;
        }

        size_t lastParityIndex = hashInstrumentId(strikeVec[i - 1].putInstrumentId);
        int lastParityNetPosition = 0;
        if(lastParityIndex < instrumentSize){
            auto& lastParityIns = instruments[lastParityIndex];
            lastParityNetPosition = lastParityIns.totalLongPosition - lastParityIns.totalShortPosition - lastParityIns.targetPosition;
        }

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + lastNetPosition * otherWeight + lastParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 2.0);

        if(_adjustFlag){
            pInstrument->targetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
        }
    }
	else
	{
        size_t lastIndex = hashInstrumentId(strikeVec[i - 1].callInstrumentId);
        int lastNetPosition = 0;
        if( lastIndex < instrumentSize){
            auto& lastIns = instruments[lastIndex];
            lastNetPosition = lastIns.totalLongPosition - lastIns.totalShortPosition - lastIns.targetPosition;
        }

        size_t lastParityIndex = hashInstrumentId(strikeVec[i - 1].putInstrumentId);
        int lastParityNetPosition = 0;
        if(lastParityIndex < instrumentSize){
            auto& lastParityIns = instruments[lastParityIndex];
            lastParityNetPosition = lastParityIns.totalLongPosition - lastParityIns.totalShortPosition - lastParityIns.targetPosition;
        }

        int selfNetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition - pInstrument->targetPosition;

        auto& parityIns = instruments[pInstrument->callPutMapIndex];
        int parityNetPosition = parityIns.totalLongPosition - parityIns.totalShortPosition - parityIns.targetPosition;

        size_t nextIndex = hashInstrumentId(strikeVec[i + 1].callInstrumentId);
        int nextNetPosition = 0;
        if( nextIndex < instrumentSize){
            auto& nextIns = instruments[nextIndex];
            nextNetPosition = nextIns.totalLongPosition - nextIns.totalShortPosition - nextIns.targetPosition;
        }

        size_t nextParityIndex = hashInstrumentId(strikeVec[i + 1].putInstrumentId);
        int nextParityNetPosition = 0;
        if(nextParityIndex < instrumentSize){
            auto& nextParityIns = instruments[nextParityIndex];
            nextParityNetPosition = nextParityIns.totalLongPosition - nextParityIns.totalShortPosition - nextParityIns.targetPosition;
        }

		averagePosition = (selfNetPosition*selfWeight + parityNetPosition * parityWeight + nextNetPosition * otherWeight + nextParityNetPosition * otherWeight + lastNetPosition * otherWeight + lastParityNetPosition * otherWeight) / (selfWeight + parityWeight + otherWeight * 4.0);

        if(_adjustFlag){
            pInstrument->targetPosition = pInstrument->totalLongPosition - pInstrument->totalShortPosition;
        }
    }

	int maxSpreadThreshold = _maxSpreadThreshold;
	int netPos = max<int>(min<int>((int)(averagePosition + 0.5), maxSpreadThreshold), -maxSpreadThreshold);
    //positionSpread_.spreadBias = (double)netPos / maxSpreadThreshold / 2 * putCallAdjustMultiplier + 0.5;
    positionSpread_.spreadBias = (double)netPos / maxSpreadThreshold / 2  + 0.5;
	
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::setOptionOffset(BaseInstrumentGroup &groupInfo_)
{
	double targetVega = groupInfo_.midTargetVega;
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::processRisks()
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::processOrders()
{
    Order order;
    while(_orderFeedQueue.try_dequeue(order))
    {
        if(order.portfolioId == _portfolioId && order.strategyId == _strategyId)
        {
            processOrder(order);
        }
        _orderFeedsByInternalOrderId[order.internalOrderId] = order;
    }
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::processOrder(Order const& order_)
{
	//LOG4CPLUS_DEBUG(_logger, "processOrder: order=" << order_);
	// 只有trade对冲模式需要处理trade持仓
	if (_hedgingTradeFlag)
	{
		for (auto& pair : _baseInstrumentGroups)
		{
			auto &baseGroupInfo = pair.second;
			for (auto& pair : baseGroupInfo.positions)
			{
				if (auto& positionInfo = pair.second; 
					positionInfo.pInstrument->instrumentId == order_.instrumentId)
				{
					if ((positionInfo.pInstrument->instrumentType == InstrumentType::Futures && baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::HedgingTrade)
						|| positionInfo.pInstrument->instrumentType == InstrumentType::Options)
					{
						Order &orderOld = _orderFeedsByInternalOrderId[order_.internalOrderId];
						//at first
						if (orderOld.volumeTraded < 0)
						{
							orderOld.volumeTraded = 0;
						}
						
						if (auto volumeChange = max(order_.volumeTraded - orderOld.volumeTraded, 0);
							volumeChange)
						{
							LOG4CPLUS_DEBUG(_logger, "processOrder: order=" << order_ << " Change:" << volumeChange);

							switch (order_.longShort)
							{
							case LONG_:
								positionInfo.tradePosition += volumeChange;
								break;
							case SHORT_:
								positionInfo.tradePosition -= volumeChange;
								break;
							default:
								assert(false);
								break;
							}
						}
					}
				}
			}
		}
	}
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::doDetect(BaseInstrumentGroup &baseGroupInfo)
{
	auto pInstrument = baseGroupInfo.pHedgeInstrument;
	if (!pInstrument) return;
	bool setBidDetectMarketDataUpdatedFalseFlag = false;
	bool setAskDetectMarketDataUpdatedFalseFlag = false;
	switch (baseGroupInfo.bidDetectStatus)
	{
	case DetectingStatus::Ready:
	{
		if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]
			|| pInstrument->bidSideTradingFlag[_level] == 0
			|| pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
			|| baseGroupInfo.bidDetectOrderAvoidFlag)
		{
			break;
		}

		auto bidPrice = getDetectPrices(baseGroupInfo).second;
		if (!bidPrice)
		{
			break;
		}

		if (baseGroupInfo.pAskDetectOrder && baseGroupInfo.pAskDetectOrder->orderPrice <= *bidPrice)
		{
			auto status = baseGroupInfo.pAskDetectOrder->orderStatus;
			if (status == OrderStatus::EXCHANGE_ORDER
				|| status == OrderStatus::PENDING_ADD
				|| status == OrderStatus::PARTIAL_FILLED
				|| status == OrderStatus::DELETE_FAILED
				|| status == OrderStatus::PENDING_DELETE)
			{
				break;
			}
		}

		//int64_t internalOrderId = orderIdGenerator++;
		//Order &order = _orderFeedsByInternalOrderId[internalOrderId];
		Order order;
		order.instrumentId = pInstrument->instrumentId;
		order.volumeOriginalTotal = 1;
		order.orderPrice = *bidPrice;
		order.longShort = LONG_;
		order.openClose = CLOSE;
		order.orderType = LIMIT;
		order.matchCondition = GFD;
		order.exchangeId = pInstrument->exchangeId;
		//order.internalOrderId = internalOrderId;
		order.basePrice = order.orderPrice;
		//baseGroupInfo.pBidDetectOrder = &order;
		strcpy(order.comments, "Detect");
		auto ret = sendOrderWithoutInternalOrderId(order, _level);
		if (ret)
		{
			LOG4CPLUS_DEBUG(_logger, "Bid Pending Detect: instrumentId=" << pInstrument->instrumentId << ", order=" << order);
			baseGroupInfo.pBidDetectOrder = ret;
			baseGroupInfo.bidDetectStatus = DetectingStatus::PendingDetect;
			setBidDetectMarketDataUpdatedFalseFlag = true;
		}
	}
		break;
	case DetectingStatus::PendingDetect:
		if (!baseGroupInfo.pBidDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pBidDetectOrder->orderStatus)
		{
		case PENDING_ADD:
			break;
		case EXCHANGE_ORDER:
			LOG4CPLUS_INFO(_logger, "Bid Detecting:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Detecting;
			baseGroupInfo.bidDetectStart = chrono::steady_clock::now();
			break;
		case PARTIAL_FILLED:
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Bid Detected:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Detected;
			break;
		case INSERT_FAILED:
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Bid Detect Insert Failed:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	case DetectingStatus::Detecting:
		if (!baseGroupInfo.pBidDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pBidDetectOrder->orderStatus)
		{
		case EXCHANGE_ORDER:
		{
			if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]
				|| pInstrument->bidSideTradingFlag[_level] == 0
				|| pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level]
				|| baseGroupInfo.bidDetectOrderAvoidFlag)
			{
				LOG4CPLUS_INFO(_logger, "Bid Detect Avoid Hedge:" << *baseGroupInfo.pBidDetectOrder);
				deleteOrder(*baseGroupInfo.pBidDetectOrder);
				baseGroupInfo.bidDetectStatus = DetectingStatus::PendingDelete;
			}
			else if (bidDetectRequoteNeeded(baseGroupInfo))
			{
				LOG4CPLUS_INFO(_logger, "Bid Detect Price Change:" << *baseGroupInfo.pBidDetectOrder);
				deleteOrder(*baseGroupInfo.pBidDetectOrder);
				baseGroupInfo.bidDetectStatus = DetectingStatus::PendingDelete;
			}
			else
			{
				auto nowTime = chrono::steady_clock::now();
				if (nowTime > baseGroupInfo.bidDetectStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
				{
					deleteOrder(*baseGroupInfo.pBidDetectOrder);
					baseGroupInfo.bidDetectStatus = DetectingStatus::PendingDelete;
					LOG4CPLUS_INFO(_logger, "Auto Re-quote Bid Detect Order.");
				}
			}
		}
			break;
		case PARTIAL_FILLED:
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Bid Detected:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Detected;
			break;
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Bid Detect Deleted:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	case DetectingStatus::Detected:
		baseGroupInfo.bidDetectedPrice = baseGroupInfo.pBidDetectOrder->orderPrice;
		LOG4CPLUS_INFO(_logger, "Bid Detected! Back to Ready: bidDetectedPrice=" << *baseGroupInfo.bidDetectedPrice << ", order=" << *baseGroupInfo.pBidDetectOrder);
		std::cout << systemDateTimePointToString(system_clock::now()) << " Bid Detected! bidDetectedPrice=" << *baseGroupInfo.bidDetectedPrice << ", instrument=" << pInstrument->instrumentId << endl;
		//TODO do sth. after detection
		baseGroupInfo.bidDetectStatus = DetectingStatus::Ready;
		break;
	case DetectingStatus::PendingDelete:
		if (!baseGroupInfo.pBidDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Bid Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pBidDetectOrder->orderStatus)
		{
		case PENDING_DELETE:
			break;
		case DELETE_FAILED:
		case EXCHANGE_ORDER:
		case PARTIAL_FILLED:
			LOG4CPLUS_INFO(_logger, "Bid Detect Re-Delete:" << *baseGroupInfo.pBidDetectOrder);
			deleteOrder(*baseGroupInfo.pBidDetectOrder);
			break;
		case FILLED:
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Bid Detect Deleted:" << *baseGroupInfo.pBidDetectOrder);
			baseGroupInfo.bidDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Bid Detect Order Status:" << baseGroupInfo.pBidDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	default:
		break;
	}
	switch (baseGroupInfo.askDetectStatus)
	{
	case DetectingStatus::Ready:
	{
		if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]
			|| pInstrument->askSideTradingFlag[_level] == 0
			|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]
			|| baseGroupInfo.askDetectOrderAvoidFlag)
		{
			break;
		}

		auto askPrice = getDetectPrices(baseGroupInfo).first;
		if (!askPrice)
		{
			break;
		}

		if (baseGroupInfo.pBidDetectOrder && baseGroupInfo.pBidDetectOrder->orderPrice >= *askPrice)
		{
			auto status = baseGroupInfo.pBidDetectOrder->orderStatus;
			if (status == OrderStatus::EXCHANGE_ORDER
				|| status == OrderStatus::PENDING_ADD
				|| status == OrderStatus::PARTIAL_FILLED
				|| status == OrderStatus::DELETE_FAILED
				|| status == OrderStatus::PENDING_DELETE)
			{
				break;
			}
		}

		//int64_t internalOrderId = orderIdGenerator++;
		//Order &order = _orderFeedsByInternalOrderId[internalOrderId];
		Order order;
		order.instrumentId = pInstrument->instrumentId;
		order.volumeOriginalTotal = 1;
		order.orderPrice = *askPrice;
		order.longShort = SHORT_;
		order.openClose = CLOSE;
		order.orderType = LIMIT;
		order.matchCondition = GFD;
		order.exchangeId = pInstrument->exchangeId;
		//order.internalOrderId = internalOrderId;
		order.basePrice = order.orderPrice;
		//baseGroupInfo.pAskDetectOrder = &order;
		strcpy(order.comments, "Detect");
		auto ret = sendOrderWithoutInternalOrderId(order, _level);
		if (ret)
		{
			LOG4CPLUS_DEBUG(_logger, "Ask Pending Detect: instrumentId=" << pInstrument->instrumentId << ", order=" << order);
			baseGroupInfo.pAskDetectOrder = ret;
			baseGroupInfo.askDetectStatus = DetectingStatus::PendingDetect;
			setAskDetectMarketDataUpdatedFalseFlag = true;
		}
	}
	break;
	case DetectingStatus::PendingDetect:
		if (!baseGroupInfo.pAskDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pAskDetectOrder->orderStatus)
		{
		case PENDING_ADD:
			break;
		case EXCHANGE_ORDER:
			LOG4CPLUS_INFO(_logger, "Ask Detecting:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Detecting;
			baseGroupInfo.askDetectStart = chrono::steady_clock::now();
			break;
		case PARTIAL_FILLED:
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Ask Detected:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Detected;
			break;
		case INSERT_FAILED:
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Ask Detect Insert Failed:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	case DetectingStatus::Detecting:
		if (!baseGroupInfo.pAskDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pAskDetectOrder->orderStatus)
		{
		case EXCHANGE_ORDER:
		{
			if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level]
				|| pInstrument->askSideTradingFlag[_level] == 0
				|| pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level]
				|| baseGroupInfo.askDetectOrderAvoidFlag)
			{
				LOG4CPLUS_INFO(_logger, "Ask Detect Avoid Hedge:" << *baseGroupInfo.pAskDetectOrder);
				deleteOrder(*baseGroupInfo.pAskDetectOrder);
				baseGroupInfo.askDetectStatus = DetectingStatus::PendingDelete;
			}
			else if (askDetectRequoteNeeded(baseGroupInfo))
			{
				LOG4CPLUS_INFO(_logger, "Ask Detect Price Change:" << *baseGroupInfo.pAskDetectOrder);
				deleteOrder(*baseGroupInfo.pAskDetectOrder);
				baseGroupInfo.askDetectStatus = DetectingStatus::PendingDelete;
			}
			else
			{
				auto nowTime = chrono::steady_clock::now();
				if (nowTime > baseGroupInfo.askDetectStart + static_cast<std::chrono::milliseconds>(_timeToAutoRequote))
				{
					deleteOrder(*baseGroupInfo.pAskDetectOrder);
					baseGroupInfo.askDetectStatus = DetectingStatus::PendingDelete;
					LOG4CPLUS_INFO(_logger, "Auto Re-quote Ask Detect Order.");
				}
			}
		}
		break;
		case PARTIAL_FILLED:
		case FILLED:
			LOG4CPLUS_INFO(_logger, "Ask Detected:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Detected;
			break;
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Ask Detect Deleted:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	case DetectingStatus::Detected:
		baseGroupInfo.askDetectedPrice = baseGroupInfo.pAskDetectOrder->orderPrice;
		LOG4CPLUS_INFO(_logger, "Ask Detected! Back to Ready: askDetectedPrice=" << *baseGroupInfo.askDetectedPrice << ", order=" << *baseGroupInfo.pAskDetectOrder);
		std::cout << systemDateTimePointToString(system_clock::now()) << " Ask Detected! askDetectedPrice=" << *baseGroupInfo.askDetectedPrice << ", instrument=" << pInstrument->instrumentId << endl;
		//TODO do sth. after detection
		baseGroupInfo.askDetectStatus = DetectingStatus::Ready;
		break;
	case DetectingStatus::PendingDelete:
		if (!baseGroupInfo.pAskDetectOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Ask Detect Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
		}
		switch (baseGroupInfo.pAskDetectOrder->orderStatus)
		{
		case PENDING_DELETE:
			break;
		case DELETE_FAILED:
		case EXCHANGE_ORDER:
		case PARTIAL_FILLED:
			LOG4CPLUS_INFO(_logger, "Ask Detect Re-Delete:" << *baseGroupInfo.pAskDetectOrder);
			deleteOrder(*baseGroupInfo.pAskDetectOrder);
			break;
		case FILLED:
		case DELETED:
			LOG4CPLUS_INFO(_logger, "Ask Detect Deleted:" << *baseGroupInfo.pAskDetectOrder);
			baseGroupInfo.askDetectStatus = DetectingStatus::Ready;
			break;
		default:
			LOG4CPLUS_FATAL(_logger, "Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus);
			std::cout << "FATAL: Unknown Ask Detect Order Status:" << baseGroupInfo.pAskDetectOrder->orderStatus << endl;
			//assert(false);
			break;
		}
		break;
	default:
		break;
	}
	if (setBidDetectMarketDataUpdatedFalseFlag)
	{
		baseGroupInfo.bidDetectMarketDataUpdated = false;
	}
	if (setAskDetectMarketDataUpdatedFalseFlag)
	{
		baseGroupInfo.askDetectMarketDataUpdated = false;
	}
}

bool EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::deltaHedgeNeeded(BaseInstrumentGroup &baseGroupInfo)
{
	double deltaHedgeTradeThreshold = _deltaHedgeTradeThreshold;
	double deltaHedgeMinThreshold = _deltaHedgeMinThreshold;
	double deltaHedgeMaxThreshold = _deltaHedgeMaxThreshold;
	double targetDelta = _targetDelta;

	auto pInstrument = baseGroupInfo.pHedgeInstrument;
	if (_hedgingTradeFlag == false)
	{
		if (baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::NotHedging)
		{
			if (baseGroupInfo.cashDelta > deltaHedgeMaxThreshold
				|| baseGroupInfo.cashDelta < deltaHedgeMinThreshold)
			{
				baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::HedgingGamma;
				baseGroupInfo.initDeltaToHedge = baseGroupInfo.cashDelta - targetDelta;
				LOG4CPLUS_INFO(_logger, "NotHedging->HedgingGamma: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeMaxThreshold=" << deltaHedgeMaxThreshold << ", deltaHedgeMinThreshold=" << deltaHedgeMinThreshold << ", gammaDelta=" << baseGroupInfo.cashDelta);
				return true;
			}
		}
	}
	else
	{
		if (baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::NotHedging
			|| baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::HedgingGamma)
		{
			// 如果gamma delta超限, 这时trade delta如果反号可以归并到gamma delta, 减轻来回对冲情况
			if ((baseGroupInfo.cashDelta > deltaHedgeMaxThreshold && baseGroupInfo.tradeCashDelta < 0)
				|| (baseGroupInfo.cashDelta < deltaHedgeMinThreshold && baseGroupInfo.tradeCashDelta > 0))
			{
				for (auto& pair : baseGroupInfo.positions)
				{
					auto& position = pair.second;
					position.tradePosition = 0;
				}
				baseGroupInfo.tradeCashDelta = 0;
			}
		}

		if (baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::NotHedging)
		{
			if (abs(baseGroupInfo.tradeCashDelta) > _deltaHedgeTradeThreshold)
			{
				baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::HedgingTrade;
				baseGroupInfo.initDeltaToHedge = baseGroupInfo.tradeCashDelta;
				LOG4CPLUS_INFO(_logger, "NotHedging->HedgingTrade: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeTradeThreshold=" << deltaHedgeTradeThreshold << ", tradeDelta=" << baseGroupInfo.tradeCashDelta);
				return true;
			}

			if (auto gammaCashDelta = baseGroupInfo.cashDelta - baseGroupInfo.tradeCashDelta;
				gammaCashDelta > deltaHedgeMaxThreshold || gammaCashDelta < deltaHedgeMinThreshold)
			{
				baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::HedgingGamma;
				baseGroupInfo.initDeltaToHedge = gammaCashDelta;
				LOG4CPLUS_INFO(_logger, "NotHedging->HedgingGamma: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeMaxThreshold=" << deltaHedgeMaxThreshold << ", deltaHedgeMinThreshold=" << deltaHedgeMinThreshold << ", gammaDelta=" << gammaCashDelta);
				return true;
			}
		}
	}

	return baseGroupInfo._gammaHedgeStatus != GammaHedgingStatus::NotHedging;
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::doHedge(BaseInstrumentGroup &baseGroupInfo)
{
	double deltaHedgeTradeThreshold = _deltaHedgeTradeThreshold;
	double deltaHedgeMinThreshold = _deltaHedgeMinThreshold;
	double deltaHedgeMaxThreshold = _deltaHedgeMaxThreshold;
	double targetDelta = _targetDelta;
	double currentDeltaToHedge;

	auto pInstrument = baseGroupInfo.pHedgeInstrument;
	double oneFutureDelta = pInstrument->instrumentMultiplier*OptionPricingUtility::getNarrowS0(*pInstrument);

    if (baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::HedgingTrade)
	{
		currentDeltaToHedge = baseGroupInfo.tradeCashDelta;
		if ((abs(currentDeltaToHedge) < oneFutureDelta || currentDeltaToHedge * baseGroupInfo.initDeltaToHedge < 0)
			&& baseGroupInfo.hedgeStatus == TradingStatus::Ready)
		{
			for (auto& pair : baseGroupInfo.positions)
			{
				auto& position = pair.second;
				position.tradePosition = 0;
			}
			baseGroupInfo.tradeCashDelta = 0;
			baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::NotHedging;
			LOG4CPLUS_INFO(_logger, "HedgingTrade->NotHedging: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeTradeThreshold=" << deltaHedgeTradeThreshold << ", residualTradeDelta=" << currentDeltaToHedge << ", initDeltaToHedge=" << baseGroupInfo.initDeltaToHedge);
			return;
		}
    }
	else if (baseGroupInfo._gammaHedgeStatus == GammaHedgingStatus::HedgingGamma)
	{
		if (_targetHedgeFlag)
		{
			currentDeltaToHedge = baseGroupInfo.cashDelta - baseGroupInfo.tradeCashDelta - targetDelta;
			if (currentDeltaToHedge * baseGroupInfo.initDeltaToHedge < 0 && baseGroupInfo.hedgeStatus == TradingStatus::Ready)
			{
				baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::NotHedging;
				LOG4CPLUS_INFO(_logger, "HedgingGamma->NotHedging with hedgeToTarget: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeTradeThreshold=" << deltaHedgeTradeThreshold << ", residualGammaDelta=" << currentDeltaToHedge << ", initDeltaToHedge=" << baseGroupInfo.initDeltaToHedge);
				return;
			}
		}
		else
		{
			double gammaCashDelta = baseGroupInfo.cashDelta - baseGroupInfo.tradeCashDelta;
			if (gammaCashDelta < deltaHedgeMinThreshold)
			{
				currentDeltaToHedge = gammaCashDelta - deltaHedgeMinThreshold;
			}
			else if (gammaCashDelta > deltaHedgeMaxThreshold)
			{
				currentDeltaToHedge = gammaCashDelta - deltaHedgeMaxThreshold;
			}
			else 
			{
				if (baseGroupInfo.hedgeStatus == TradingStatus::Ready)
				{
					baseGroupInfo._gammaHedgeStatus = GammaHedgingStatus::NotHedging;
					LOG4CPLUS_INFO(_logger, "HedgingGamma->NotHedging: instrumentId=" << pInstrument->instrumentId << ", deltaHedgeTradeThreshold=" << deltaHedgeTradeThreshold << ", residualTradeDelta=" << currentDeltaToHedge);
					return;
				}
			}
		}
    }
	else
	{
        return;
    }

	LOG4CPLUS_INFO(_logger, "doHedge: instrumentId=" << pInstrument->instrumentId << ", _gammaHedgeStatus=" << int(baseGroupInfo._gammaHedgeStatus) << ", currentDeltaToHedge=" << currentDeltaToHedge);

	switch (baseGroupInfo.hedgeStatus)
	{
	case TradingStatus::Ready:
	{
		if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
		{
			break;
		}
        if (currentDeltaToHedge < 0)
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
			auto askMarketPrice = baseGroupInfo.hedgeMarketData.asks[0]->price;
			auto bidMarketPrice = baseGroupInfo.hedgeMarketData.bids[0]->price;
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
			int price;
			if (baseGroupInfo.worryMode)
			{
				price = bidWorstPrice;
			}
			else
			{
				price = askMarketPrice;
			}
			if (price < pInstrument->lowerLimit || price > pInstrument->upperLimit)
			{
				break;
			}

			if (baseGroupInfo.pAskDetectOrder && price >= baseGroupInfo.pAskDetectOrder->orderPrice)
			{
				auto detectStatus = baseGroupInfo.pAskDetectOrder->orderStatus;
				if(detectStatus == OrderStatus::PENDING_ADD
					|| detectStatus == OrderStatus::EXCHANGE_ORDER
					|| detectStatus == OrderStatus::PARTIAL_FILLED
					|| detectStatus == OrderStatus::DELETE_FAILED)
				{
					baseGroupInfo.askDetectOrderAvoidFlag = true;
					break;
				}
				else if (detectStatus == OrderStatus::PENDING_DELETE)
				{
					break;
				}
			}
			
			int overRiskFutureNum = ceil(-currentDeltaToHedge / oneFutureDelta);
			auto volume = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			LOG4CPLUS_DEBUG(_logger, "Before Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", currentDeltaToHedge=" << currentDeltaToHedge << ", volume:" << volume);
			if (volume <= 0) break;
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = volume;
			order.longShort = LONG_;
			order.orderPrice = price;
			order.openClose = CLOSE;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = pInstrument->ask1PriceOnMarket;
			strcpy(order.comments, "Hedge");
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", currentDeltaToHedge=" << currentDeltaToHedge << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
		else if (currentDeltaToHedge > 0)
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
			auto askMarketPrice = baseGroupInfo.hedgeMarketData.asks[0]->price;
			auto bidMarketPrice = baseGroupInfo.hedgeMarketData.bids[0]->price;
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
			int price;
			if (baseGroupInfo.worryMode)
			{
				price = askWorstPrice;
			}
			else
			{
				price = bidMarketPrice;
			}
			if (price < pInstrument->lowerLimit || price > pInstrument->upperLimit)
			{
				break;
			}

			if (baseGroupInfo.pBidDetectOrder && price <= baseGroupInfo.pBidDetectOrder->orderPrice)
			{
				auto detectStatus = baseGroupInfo.pBidDetectOrder->orderStatus;
				if (detectStatus == OrderStatus::PENDING_ADD
					|| detectStatus == OrderStatus::EXCHANGE_ORDER
					|| detectStatus == OrderStatus::PARTIAL_FILLED
					|| detectStatus == OrderStatus::DELETE_FAILED)
				{
					baseGroupInfo.bidDetectOrderAvoidFlag = true;
					break;
				}
				else if (detectStatus == OrderStatus::PENDING_DELETE)
				{
					break;
				}
			}

            int overRiskFutureNum = ceil((currentDeltaToHedge) / oneFutureDelta);
			auto volume = std::min<int>(overRiskFutureNum, pInstrument->lots[_level]);
			LOG4CPLUS_DEBUG(_logger, "Before Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", currentDeltaToHedge=" << currentDeltaToHedge << ", volume" << volume);
			if (volume <= 0) break;
			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pInstrument->instrumentId;
			order.volumeOriginalTotal = volume;
			order.longShort = SHORT_;
			order.orderPrice = price;
			order.openClose = CLOSE;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pInstrument->exchangeId;
			order.internalOrderId = internalOrderId;
			order.basePrice = pInstrument->bid1PriceOnMarket;
			strcpy(order.comments, "Hedge");
			baseGroupInfo.pHedgeOrder = &order;
			if (sendOrder(order))
			{
				LOG4CPLUS_DEBUG(_logger, "Pending Hedge: instrumentId=" << pInstrument->instrumentId << ", singleDelta=" << oneFutureDelta << ", currentDeltaToHedge=" << currentDeltaToHedge << ", order=" << order);
				baseGroupInfo.hedgeStatus = TradingStatus::PendingHedge;
			}
		}
		else
		{
			baseGroupInfo.worryMode = false;
			baseGroupInfo.askDetectOrderAvoidFlag = false;
			baseGroupInfo.bidDetectOrderAvoidFlag = false;
		}
	}
	break;
	case TradingStatus::PendingHedge:
		if (!baseGroupInfo.pHedgeOrder)
		{
			LOG4CPLUS_FATAL(_logger, "Unknown Order: instrumentId=" << pInstrument->instrumentId);
			std::cout << "FATAL: Unknown Order: instrumentId=" << pInstrument->instrumentId << endl;
			//assert(false);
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
			//assert(false);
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::doSetSpread(BaseInstrumentGroup &baseGroupInfo, bool resetFlag_)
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

EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::PanicSignal EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::isPanicMode(BaseInstrumentGroup &groupInfo_)
{
	PanicSignal ret = PanicSignal::NO_PANIC;

	double targetDelta = _targetDelta;
	double targetVega = groupInfo_.midTargetVega;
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::BaseInstrumentGroup::onMessage(MarketData const& marketData_)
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

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::BaseInstrumentGroup::processMarketDatas()
{
	MarketData marketData;
	while (_marketDataQueue.try_dequeue(marketData))
	{
		if (marketData.instrumentId == pHedgeInstrument->instrumentId)
		{
			hedgeMarketData = marketData;
			hedgeMarketDataUpdated = true;
			bidDetectMarketDataUpdated = true;
			askDetectMarketDataUpdated = true;
			askDetectedPrice = nullopt;
			bidDetectedPrice = nullopt;
		}
	}
}

std::pair<std::optional<int>, std::optional<int>> EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::getDetectPrices(BaseInstrumentGroup &groupInfo_)
{
	std::optional<int> askPrice = nullopt;
	std::optional<int> bidPrice = nullopt;

	auto pInstrument = groupInfo_.pHedgeInstrument;
	if (pInstrument)
	{
		int tick = pInstrument->minimumTick * pInstrument->minTickMultiplier + 0.5;
		if (groupInfo_.askDetectedPrice && groupInfo_.bidDetectedPrice)
		{
			//此处可以panic
			askPrice = *groupInfo_.askDetectedPrice + _detectNumOfTicks * tick;
			bidPrice = *groupInfo_.bidDetectedPrice - _detectNumOfTicks * tick;
		}
		else if (groupInfo_.askDetectedPrice)
		{
			if (groupInfo_.askDetectMarketDataUpdated
				&& groupInfo_.hedgeMarketData.bids[0]
				&& groupInfo_.hedgeMarketData.bids[0]->price > *groupInfo_.askDetectedPrice)
			{
				askPrice = groupInfo_.hedgeMarketData.asks[0]->price + _detectNumOfTicks * tick;
				bidPrice = groupInfo_.hedgeMarketData.bids[0]->price - _detectNumOfTicks * tick;
				groupInfo_.askDetectedPrice = nullopt;
				groupInfo_.bidDetectedPrice = nullopt;
			}
			else
			{
				askPrice = *groupInfo_.askDetectedPrice + _detectNumOfTicks * tick;
				bidPrice = *groupInfo_.askDetectedPrice;
			}
		}
		else if (groupInfo_.bidDetectedPrice)
		{
			if (groupInfo_.bidDetectMarketDataUpdated
				&& groupInfo_.hedgeMarketData.asks[0]
				&& groupInfo_.hedgeMarketData.asks[0]->price < *groupInfo_.bidDetectedPrice)
			{
				askPrice = groupInfo_.hedgeMarketData.asks[0]->price + _detectNumOfTicks * tick;
				bidPrice = groupInfo_.hedgeMarketData.bids[0]->price - _detectNumOfTicks * tick;
				groupInfo_.askDetectedPrice = nullopt;
				groupInfo_.bidDetectedPrice = nullopt;
			}
			else
			{
				askPrice = *groupInfo_.bidDetectedPrice;
				bidPrice = *groupInfo_.bidDetectedPrice - _detectNumOfTicks * tick;
			}
		}
		else
		{
			if (groupInfo_.hedgeMarketData.asks[0] && groupInfo_.hedgeMarketData.bids[0])
			{
				askPrice = groupInfo_.hedgeMarketData.asks[0]->price + _detectNumOfTicks * tick;
				bidPrice = groupInfo_.hedgeMarketData.bids[0]->price - _detectNumOfTicks * tick;
			}
			else if (groupInfo_.hedgeMarketData.asks[0])
			{
				askPrice = groupInfo_.hedgeMarketData.asks[0]->price + _detectNumOfTicks * tick;
			}
			else if (groupInfo_.hedgeMarketData.bids[0])
			{
				bidPrice = groupInfo_.hedgeMarketData.bids[0]->price - _detectNumOfTicks * tick;
			}
		}
		if (askPrice && (*askPrice < pInstrument->lowerLimit || *askPrice > pInstrument->upperLimit))
		{
			askPrice = nullopt;
		}
		if (bidPrice && (*bidPrice < pInstrument->lowerLimit || *bidPrice > pInstrument->upperLimit))
		{
			bidPrice = nullopt;
		}
	}
	return { askPrice, bidPrice };
}

bool EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::askDetectRequoteNeeded(BaseInstrumentGroup &groupInfo_)
{
	auto askPrice = getDetectPrices(groupInfo_).first;
	if (!askPrice || *askPrice != groupInfo_.pAskDetectOrder->orderPrice)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::bidDetectRequoteNeeded(BaseInstrumentGroup &groupInfo_)
{
	auto bidPrice = getDetectPrices(groupInfo_).second;
	if (!bidPrice || *bidPrice != groupInfo_.pBidDetectOrder->orderPrice)
	{
		return true;
	}
	else
	{
		return false;
	}
}

optional<size_t> EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::getATMStrikeIndex(BaseInstrumentGroup &groupInfo_)
{
	//定ATM strike
	optional<size_t> ATMStrikeIndex = nullopt;
	auto& strikeVector = groupInfo_.strikeVector;
	if (strikeVector.size())
	{
		double baseMidPrice = 0.0;
		if (groupInfo_.pBaseInstrument->ask1VolumeOnMarket && groupInfo_.pBaseInstrument->bid1VolumeOnMarket)
		{
			baseMidPrice = (groupInfo_.pBaseInstrument->ask1PriceOnMarket + groupInfo_.pBaseInstrument->bid1PriceOnMarket)*0.5 / (double)groupInfo_.pBaseInstrument->minTickMultiplier;
		}
		else if (groupInfo_.pBaseInstrument->ask1VolumeOnMarket)
		{
			baseMidPrice = groupInfo_.pBaseInstrument->ask1PriceOnMarket / (double)groupInfo_.pBaseInstrument->minTickMultiplier;
		}
		else if (groupInfo_.pBaseInstrument->bid1VolumeOnMarket)
		{
			baseMidPrice = groupInfo_.pBaseInstrument->bid1PriceOnMarket / (double)groupInfo_.pBaseInstrument->minTickMultiplier;
		}
		else
		{
			return nullopt;
		}

		size_t instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
		auto instruments = InstrumentManager::getInstance().getInstruments();

		size_t index0 = hashInstrumentId(groupInfo_.strikeVector[0].callInstrumentId);
		Instrument* pIns0;
		if (index0 < instrumentSize)
		{
			pIns0 = &instruments[index0];
			if (strikeVector[0].strike / (double)pIns0->minTickMultiplier < baseMidPrice)
			{
				bool foundFlag = false;
				for (size_t i = 0; i < strikeVector.size() - 1; ++i)
				{
					size_t index = hashInstrumentId(groupInfo_.strikeVector[i].callInstrumentId);
					Instrument* pIns;
					if (index < instrumentSize)
					{
						pIns = &instruments[index];
					}
					else
					{
						continue;
					}
					auto preStrike = strikeVector[i].strike / (double)pIns->minTickMultiplier;
					auto proStrike = strikeVector[i + 1].strike / (double)pIns->minTickMultiplier;
					if (preStrike < baseMidPrice && proStrike >= baseMidPrice)
					{
						if (baseMidPrice >= (preStrike + proStrike) * 0.5)
						{
							ATMStrikeIndex = i + 1;
						}
						else
						{
							ATMStrikeIndex = i;
						}
						foundFlag = true;
						break;
					}
				}
				if (!foundFlag)
				{
					ATMStrikeIndex = strikeVector.size() - 1;
				}
			}
			else
			{
				ATMStrikeIndex = 0;
			}
		}

		//debug log
		size_t index = hashInstrumentId(groupInfo_.strikeVector[*ATMStrikeIndex].callInstrumentId);
		Instrument* pIns;
		if (index < instrumentSize)
		{
			pIns = &instruments[index];
			LOG4CPLUS_INFO(_logger, "Group ATM: pBaseInstrument=" << groupInfo_.pBaseInstrument->instrumentId << ", intATM=" << strikeVector[*ATMStrikeIndex].strike / (double)pIns->minTickMultiplier);
		}
	}
	return ATMStrikeIndex;
}

void EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy::doActiveGetVega(BaseInstrumentGroup &groupInfo_)
{
	//LOG4CPLUS_INFO(_logger, "doActiveGetVega: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId
	//	<< ", activeVegaStatus=" << int(groupInfo_.activeVegaStatus)
	//	<< ", vega=" << groupInfo_.vega << ", midTargetVega=" << groupInfo_.midTargetVega
	//	<< ", _endTargetVega=" << _endTargetVega);

	switch (groupInfo_.activeVegaStatus)
	{
	case ActiveVegaStatus::Ready:
	{
		if (readyToStopFlag)
		{
			groupInfo_.activeGetVegaFlag = false;
			break;
		}
		if ((groupInfo_.vega - groupInfo_.midTargetVega)*(groupInfo_.midTargetVega - _endTargetVega) <= 0.0)
		{
			break;
		}

		//避免主动操作过于频繁
		if (steady_clock::now() < groupInfo_.lastActiveTime + static_cast<std::chrono::milliseconds>(_timeBetweenActives))
		{
			break;
		}

		//LOG4CPLUS_INFO(_logger, "doActiveGetVega触发主动操作: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId
		//	<< "vega=" << groupInfo_.vega << ", midTargetVega=" << groupInfo_.midTargetVega
		//	<< ", _endTargetVega=" << _endTargetVega);
		if (!groupInfo_.pBaseInstrument)
		{
			break;
		}

		//选择用于主动操作的合约
		auto ATMStrikeIndex = getATMStrikeIndex(groupInfo_);
		if (!ATMStrikeIndex) return;
		int activeVegaInstrumentPairNum = _activeVegaInstrumentPairNum;
		auto minActiveStrikeNum = max<size_t>(*ATMStrikeIndex - activeVegaInstrumentPairNum / 2, 0);
		auto maxActiveStrikeNum = min<size_t>(*ATMStrikeIndex + activeVegaInstrumentPairNum / 2, groupInfo_.strikeVector.size() - 1);

		size_t instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
		auto instruments = InstrumentManager::getInstance().getInstruments();
		groupInfo_.activeInstruments.clear();
				
		bool concealmentActiveFlag = _concealmentActiveFlag;
		LongShort longShort = groupInfo_.midTargetVega > groupInfo_.vega ? LONG_ : SHORT_;
		groupInfo_.activeLots = numeric_limits<int>::max();

		for (auto i = minActiveStrikeNum; i <= maxActiveStrikeNum; ++i)
		{
			size_t callIndex = hashInstrumentId(groupInfo_.strikeVector[i].callInstrumentId);
			if (callIndex < instrumentSize)
			{
				auto pCallIns = &instruments[callIndex];
				if (!pCallIns->isResponding)
				{
					groupInfo_.activeInstruments.push_back(pCallIns);
					if (!concealmentActiveFlag)
					{
						groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pCallIns->lots[_level]);
					}
					else
					{
						if (longShort == LONG_)
						{
							groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pCallIns->ask1VolumeOnMarket);
						}
						else //if (longShort == SHORT_)
						{
							groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pCallIns->bid1VolumeOnMarket);
						}
					}
				}
			}
			size_t putIndex = hashInstrumentId(groupInfo_.strikeVector[i].putInstrumentId);
			if (putIndex < instrumentSize)
			{
				auto pPutIns = &instruments[putIndex];
				if (!pPutIns->isResponding)
				{
					groupInfo_.activeInstruments.push_back(pPutIns);
					if (!concealmentActiveFlag)
					{
						groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pPutIns->lots[_level]);
					}
					else
					{
						if (longShort == LONG_)
						{
							groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pPutIns->ask1VolumeOnMarket);
						}
						else //if (longShort == SHORT_)
						{
							groupInfo_.activeLots = min<int>(groupInfo_.activeLots, pPutIns->bid1VolumeOnMarket);
						}
					}
				}
			}
		}
		//隐蔽式建仓模式不把盘口任何一档打空
		if (concealmentActiveFlag)
		{
			groupInfo_.activeLots = max<int>(0, groupInfo_.activeLots - 1);
		}

		string selectedInstrumentIds = "";
		for (auto pIns : groupInfo_.activeInstruments)
		{
			pIns->activeAvoidFlag = true;
			selectedInstrumentIds += string(pIns->instrumentId) + ";";
		}
		LOG4CPLUS_INFO(_logger, "doActiveGetVega触发PendingAvoid: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId << ", selectedInstrumentIds=" << selectedInstrumentIds << ", activeLots=" << groupInfo_.activeLots << ", concealmentActiveFlag=" << concealmentActiveFlag);

		//if (!groupInfo_._ATMVolInitFlag)
		//{
		//	groupInfo_._ATMStartVol = numeric_limits<double>::max();
		//	for (auto pIns : groupInfo_.activeInstruments)
		//	{
		//		groupInfo_._ATMStartVol = min<double>(pIns->theoreticalVolatility / (double)DOUBLE_MULTIPLIER, groupInfo_._ATMStartVol);
		//	}
		//	groupInfo_._ATMVolInitFlag = true;
		//}
		//LOG4CPLUS_INFO(_logger, "doActiveGetVega设定初始基准vol: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId << ", _ATMStartVol=" << groupInfo_._ATMStartVol);

		groupInfo_.activeVegaStatus = ActiveVegaStatus::PendingAvoid;
	}
		break;
	case ActiveVegaStatus::PendingAvoid:
	{
		if ((groupInfo_.vega - groupInfo_.midTargetVega)*(groupInfo_.midTargetVega - _endTargetVega) <= 0.0)
		{
			groupInfo_.activeVegaStatus = ActiveVegaStatus::Actived;
			break;
		}

		bool allAvoidFlag = true;
		for (auto pIns : groupInfo_.activeInstruments)
		{
			if (_useQuote)
			{
				switch (pIns->quoteStatus[_level])
				{
				case INSERT_FAILED:
				case FILLED:
				case DELETED:
				case PARTIAL_DELETED:
				case READY:
					break;
				default:
					allAvoidFlag = false;
					break;
				}
			}
			else
			{
				switch (pIns->bidSideStatus[_level])
				{
				case INSERT_FAILED:
				case FILLED:
				case DELETED:
				case PARTIAL_DELETED:
				case READY:
					break;
				default:
					allAvoidFlag = false;
					break;
				}
				switch (pIns->askSideStatus[_level])
				{
				case INSERT_FAILED:
				case FILLED:
				case DELETED:
				case PARTIAL_DELETED:
				case READY:
					break;
				default:
					allAvoidFlag = false;
					break;
				}
			}
		}
		if (allAvoidFlag)
		{
			LOG4CPLUS_INFO(_logger, "doActiveGetVega触发Avoided: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId);
			groupInfo_.activeVegaStatus = ActiveVegaStatus::Avoided;
		}
	}
		break;
	case ActiveVegaStatus::Avoided:
	{
		if ((groupInfo_.vega - groupInfo_.midTargetVega)*(groupInfo_.midTargetVega - _endTargetVega) <= 0.0)
		{
			LOG4CPLUS_INFO(_logger, "doActiveGetVega触发Actived: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId);
			groupInfo_.activeVegaStatus = ActiveVegaStatus::Actived;
			break;
		}
		LongShort longShort = groupInfo_.midTargetVega > groupInfo_.vega ? LONG_ : SHORT_;

		double portfolioVega = 0.0;
		for (auto pIns : groupInfo_.activeInstruments)
		{
			portfolioVega += pIns->instrumentMultiplier * OptionPricingUtility::getVega(*pIns);
		}
		groupInfo_.activeOrders.clear();

		//if (!groupInfo_._ATMVolInitFlag)
		//{
		//	LOG4CPLUS_ERROR(_logger, "_ATMStartVol没有初始化: groupInfo_=" << groupInfo_.pBaseInstrument->instrumentId);
		//	break;
		//}
		//bool totalProtectSafeFlag = false;
		////double activeVegaTotalProtectBand = _activeVegaTotalProtectBand;
		//if (longShort == LONG_)
		//{
		//	double maxProtectVol = _activeVegaTotalProtectBandMaxThreshold / 100;
		//	for (auto pIns : groupInfo_.activeInstruments)
		//	{
		//		if (pIns->theoreticalVolatility / (double)DOUBLE_MULTIPLIER < maxProtectVol)
		//		{
		//			totalProtectSafeFlag = true;
		//		}
		//	}
		//}
		//else
		//{
		//	double minProtectVol = _activeVegaTotalProtectBandMinThreshold / 100;
		//	for (auto pIns : groupInfo_.activeInstruments)
		//	{
		//		if (pIns->theoreticalVolatility / (double)DOUBLE_MULTIPLIER > minProtectVol)
		//		{
		//			totalProtectSafeFlag = true;
		//		}
		//	}
		//}
		//if (!totalProtectSafeFlag) break;

		//这里选取保护带单位为%
		double activeVegaProtectBand = _activeVegaProtectBand / 100;
		int portfolioVolume = min<int>(int(abs(groupInfo_.midTargetVega - groupInfo_.vega) / portfolioVega + 1.0), groupInfo_.activeLots);
		LOG4CPLUS_DEBUG(_logger, "Get portfolioVolume: midTargetVega=" << groupInfo_.midTargetVega << ", vega=" << groupInfo_.vega << ", portfolioVega=" << portfolioVega << ", activeLots=" << groupInfo_.activeLots << ", portfolioVolume=" << portfolioVolume);
		if (portfolioVolume <= 0) break;

		double maxProtectVol = _activeVegaTotalProtectBandMaxThreshold / 100;
		double minProtectVol = _activeVegaTotalProtectBandMinThreshold / 100;

		for (auto pIns : groupInfo_.activeInstruments)
		{
			double activeVol;
			if (longShort == LONG_)
			{
				if (!pIns->askSideTradingFlag[_level]
					|| pIns->askSideTraded[_level] >= pIns->askSideTradesAllowed[_level]
					|| pIns->retries[_level] >= pIns->maxRetries[_level])
					continue;

				activeVol = pIns->theoreticalVolatility / (double)DOUBLE_MULTIPLIER + activeVegaProtectBand;
				activeVol = activeVol > maxProtectVol ? maxProtectVol : activeVol;
				if (activeVol < 0) continue;
			}
			else
			{
				if (!pIns->bidSideTradingFlag[_level]
					|| pIns->bidSideTraded[_level] >= pIns->bidSideTradesAllowed[_level]
					|| pIns->retries[_level] >= pIns->maxRetries[_level])
					continue;

				activeVol = pIns->theoreticalVolatility / (double)DOUBLE_MULTIPLIER - activeVegaProtectBand;
				activeVol = activeVol < minProtectVol ? minProtectVol : activeVol;
				if (activeVol < 0) activeVol = 0.0;
			}

			int multiplier = pIns->minTickMultiplier;
			int tick = pIns->minimumTick * multiplier + 0.5;

			auto S = OptionPricingUtility::getNarrowS(*pIns) + (pIns->offsetAdjustment) / (double)multiplier;
			auto X = OptionPricingUtility::getX(*pIns);
			auto R = OptionPricingUtility::getR(*pIns);
			auto T = OptionPricingUtility::getT(*pIns);
			double suggestedPrice = OptionPricingUtility::getTheoreticalPrice(pIns->isCall, S, X, R, T, activeVol, pIns->optionPricingModel.load());

			int intPrice;
			if (longShort == LONG_)
			{
				//发单考虑盘口, 如果盘口没有价格就不打
				if (pIns->ask1VolumeOnMarket <= 0) continue;
				intPrice = min<int>(suggestedPrice * multiplier, pIns->ask1PriceOnMarket);
				LOG4CPLUS_DEBUG(_logger, "Pending FAK Active market volume check: instrumentId=" << pIns->instrumentId << ", ask1VolumeOnMarket=" << pIns->ask1VolumeOnMarket << ", ask1PriceOnMarket=" << pIns->ask1PriceOnMarket);
			}
			else
			{
				//发单考虑盘口, 如果盘口没有价格就不打
				if (pIns->bid1VolumeOnMarket <= 0) continue;
				intPrice = max<int>(suggestedPrice * multiplier + 1.0, pIns->bid1PriceOnMarket);
				LOG4CPLUS_DEBUG(_logger, "Pending FAK Active market volume check: instrumentId=" << pIns->instrumentId << ", bid1VolumeOnMarket=" << pIns->bid1VolumeOnMarket << ", bid1PriceOnMarket=" << pIns->bid1PriceOnMarket);
			}
			intPrice = int((double)intPrice / tick + 0.5)*tick;

			int64_t internalOrderId = orderIdGenerator++;
			Order &order = _orderFeedsByInternalOrderId[internalOrderId];
			order.instrumentId = pIns->instrumentId;
			if (longShort == LONG_)
			{
				order.orderPrice = min<int>(intPrice, pIns->upperLimit);
			}
			else
			{
				order.orderPrice = max<int>(intPrice, pIns->lowerLimit);
			}
			order.volumeOriginalTotal = portfolioVolume;
			order.longShort = longShort;
			order.openClose = CLOSE;
			order.orderType = LIMIT;
			order.matchCondition = FAK;
			order.exchangeId = pIns->exchangeId;
			order.internalOrderId = internalOrderId;
			strcpy(order.comments, "Active");

			//一次性发单，如果不成功这轮也不再重试
			if (sendOrder(order))
			{
				groupInfo_.activeOrders.push_back(&order);
				groupInfo_.lastActiveTime = chrono::steady_clock::now();
				LOG4CPLUS_DEBUG(_logger, "Pending FAK Active: instrumentId=" << pIns->instrumentId << ", order=" << order);
			}
		}
		groupInfo_.activeVegaStatus = ActiveVegaStatus::PendingActive;
	}
		break;
	case ActiveVegaStatus::PendingActive:
	{
		bool allActiveFinishFlag = true;
		for (auto order : groupInfo_.activeOrders)
		{
			switch (order->orderStatus)
			{
			case INSERT_FAILED:
			case DELETED:
			case FILLED:
				break;
			default:
				allActiveFinishFlag = false;
				break;
			}
		}
		if (allActiveFinishFlag)
		{
			LOG4CPLUS_INFO(_logger, "doActiveGetVega触发Actived: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId);
			groupInfo_.activeVegaStatus = ActiveVegaStatus::Actived;
		}
	}
		break;
	case ActiveVegaStatus::Actived:
	{
		//if ((groupInfo_.vega - groupInfo_.midTargetVega)*(groupInfo_.midTargetVega - _endTargetVega) > 0.0)
		//{
		//	LOG4CPLUS_INFO(_logger, "doActiveGetVega触发Avoided: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId);
		//	groupInfo_.activeVegaStatus = ActiveVegaStatus::Avoided;
		//}
		//else
		//{
		for (auto pIns : groupInfo_.activeInstruments)
		{
			pIns->activeAvoidFlag = false;
		}
		LOG4CPLUS_INFO(_logger, "doActiveGetVega触发Ready: baseGroupInfo=" << groupInfo_.pBaseInstrument->instrumentId);
		groupInfo_.activeVegaStatus = ActiveVegaStatus::Ready;
		//}
	}
		break;
	default:
		break;
	}
}
