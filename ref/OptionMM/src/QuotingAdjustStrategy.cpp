#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "QuotingAdjustStrategy.h"
#include "QuoteService.h"
#include "OrderService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"
#include "RiskService.h"
#include "DatabaseManager.h"


using namespace std;
using namespace std::chrono;

QuotingAdjustStrategy::QuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
    setParameters(parameters_);
}

std::string QuotingAdjustStrategy::getParameters() const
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
        << _delimeter << _targetVega;
    return ss.str();
}
void QuotingAdjustStrategy::setParameters(std::string const& paramStr_)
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


bool QuotingAdjustStrategy::initStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start init strategy...");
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
        PositionSpread spread;
        spread.pInstrument = &instrument;
        spread.position = instrument.totalLongPosition - instrument.totalShortPosition;
        spread.spread = instrument.askOffset - instrument.bidOffset;
        spread.baseSpread = instrument.baseAskSpread[_level] - instrument.baseBidSpread[_level];
        spread.volatilitySpread = instrument.volatilityAskSpread[_level] - instrument.volatilityBidSpread[_level];
        spread.multiplier = abs(spread.position) / _maxSpreadThreshold + 1;

		if (instrument.instrumentType == InstrumentType::Options)
		{
			baseInstrumentGroup.expiries.insert(instrument.pExpiry);
		}

        setSpread(spread);
        baseInstrumentGroup.positions[&instrument] = spread;
    }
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
        setOffset(baseGroupInfo);
        LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
    }
    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool QuotingAdjustStrategy::cleanUpStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
        baseGroupInfo.cashDelta = 0;
        baseGroupInfo.vega = 0;
        for (auto &pair : baseGroupInfo.positions)
        {
            auto& positionInfo = pair.second;
            positionInfo.multiplier = 1;
            setSpread(positionInfo);
            DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
        }
    }
    RiskService::getInstance().unregisterRiskListener(this);
    LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    return true;
}

void QuotingAdjustStrategy::strategyMain()
{
    try
    {
        for (auto &pair : _baseInstrumentGroups)
        {
            auto &baseGroupInfo = pair.second;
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
                auto actualBaseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];
                auto baseSpread = min(actualBaseSpread, max(actualBaseSpread / positionInfo.multiplier, 1));
                if (baseSpread  != positionInfo.baseSpread)
                {
                    positionInfo.baseSpread = baseSpread;
                }
                auto actualVolatilitySpread = pInstrument->volatilityAskSpread[_level] - pInstrument->volatilityBidSpread[_level];
                auto volatilitySpread = min(actualVolatilitySpread, max(actualVolatilitySpread / positionInfo.multiplier, 1));
                if (volatilitySpread  != positionInfo.volatilitySpread)
                {
                    positionInfo.volatilitySpread = volatilitySpread;
                }
                positionInfo.multiplier = abs(positionInfo.position) / _maxSpreadThreshold + 1;
                setSpread(positionInfo);
                baseGroupInfo.cashDelta += risk.skewCashDelta;
                baseGroupInfo.vega += risk.vega;
                //LOG4CPLUS_INFO(_logger, "Instrument recalc[" << positionInfo.toString() << "]");
            }
            setOffset(baseGroupInfo);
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


int QuotingAdjustStrategy::getSpreadByBid(int bidPrice_)
{
    if (bidPrice_ < 100)
        return max((int)(bidPrice_ * 0.10), 3);
    else if (bidPrice_ < 300)
        return max((int)(bidPrice_ * 0.06), 6);
    else
        return max((int)(bidPrice_ * 0.04), 9);
}

int QuotingAdjustStrategy::getSpreadByAsk(int askPrice_)
{
    int bidPrice_;
    if (askPrice_ < 110)
        bidPrice_ = askPrice_ / 1.1 + 0.5;
    else if (askPrice_ < 318)
        bidPrice_ = askPrice_ / 1.06 + 0.5;
    else
        bidPrice_ = askPrice_ / 1.04 + 0.5;
    return getSpreadByBid(bidPrice_);
}
void QuotingAdjustStrategy::setSpread(PositionSpread & positionSpread_)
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
    pInstrument->bidOffset = -(int)(spread * positionSpread_.spreadBias + 0.5);
    pInstrument->askOffset = spread + pInstrument->bidOffset;
    pInstrument->volatilityBidSpread[_level] = -(int)(volatilitySpread * positionSpread_.spreadBias + 0.5);
    pInstrument->volatilityAskSpread[_level] = volatilitySpread + pInstrument->volatilityBidSpread[_level];
}

void QuotingAdjustStrategy::setOffset(BaseInstrumentGroup &groupInfo_)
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
}
