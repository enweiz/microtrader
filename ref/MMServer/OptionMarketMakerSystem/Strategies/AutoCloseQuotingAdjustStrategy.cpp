#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include "AutoCloseQuotingAdjustStrategy.h"
#include "../QuoteService.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"

using namespace std;
using namespace std::chrono;

AutoCloseQuotingAdjustStrategy::AutoCloseQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setParameters(parameters_);
}

std::string AutoCloseQuotingAdjustStrategy::getParameters() const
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
		<< _delimeter << _autoCloseMaxTick
		<< _delimeter << _autoCloseFlag;
	return ss.str();
}

void AutoCloseQuotingAdjustStrategy::setParameters(std::string const& paramStr_)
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
			_autoCloseMaxTick = stod(value);
		if (getline(ss, value, _delimeter))
			_autoCloseFlag = stoi(value);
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

bool AutoCloseQuotingAdjustStrategy::initStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start init strategy...");
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	auto appliedInstruments = _appliedInstruments;
	_baseInstrumentGroups.clear();
	BidaskPriceVolume blankMarketData;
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

		if (instrument.instrumentType == InstrumentType::Options)
		{
			_positionToCloseMaps[instrument.instrumentId] = nullopt;
			setOptionSpread(spread);
		}
        baseInstrumentGroup.positions[&instrument] = spread;
		_marketdataMaps[instrument.instrumentId] = blankMarketData;
		MarketDataService::getInstance().subscribeMarketData(this, instrument.instrumentId);
    }
	QuoteService::getInstance().registerTradeListener(this);
	OrderService::getInstance().registerOrderListener(this);
	RiskService::getInstance().registerRiskListener(this);
	QuoteService::getInstance().registerQuoteRequestListener(this);
    processRisks();
    for (auto &pair : _baseInstrumentGroups)
    {
        auto &baseGroupInfo = pair.second;
        for (auto &pair : baseGroupInfo.positions)
        {
            auto pInstrument = pair.first;
            baseGroupInfo.cashDelta += _riskMapCache[pInstrument->instrumentId].skewCashDelta;
            baseGroupInfo.vega += _riskMapCache[pInstrument->instrumentId].vega;
        }
        setOptionOffset(baseGroupInfo);
        LOG4CPLUS_INFO(_logger, "Base Group Initialized[" << baseGroupInfo.toString() << "]");
    }
    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool AutoCloseQuotingAdjustStrategy::cleanUpStrategyJobs()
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
			if (positionInfo.pInstrument->instrumentType == InstrumentType::Options)
			{
				setOptionSpread(positionInfo);
			}
            DatabaseManager::getInstance().updateInstrument(*positionInfo.pInstrument);
        }
    }
	QuoteService::getInstance().unregisterTradeListener(this);
	MarketDataService::getInstance().unsubscribeMarketData(this);
	RiskService::getInstance().unregisterRiskListener(this);
	QuoteService::getInstance().unregisterQuoteRequestListener(this);
	LOG4CPLUS_INFO(_logger, "等待市场留单撤掉...");
	while(true)
	{
		bool allOrderTerminated = true;
		for (auto &pair : _baseInstrumentGroups)
		{
			auto &baseGroupInfo = pair.second;
			for (auto& pair : baseGroupInfo.positions)
			{
				auto& positionInfo = pair.second;
				if (positionInfo.closeOrder)
				{
					switch (positionInfo.closeOrder->orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						LOG4CPLUS_DEBUG(_logger, "市场留单：instrumentId=" << positionInfo.pInstrument->instrumentId << ", status=" << ORDER_STATUS[positionInfo.closeOrder->orderStatus]);
						allOrderTerminated = false;
						break;
					default:
						positionInfo.closeOrder = nullptr;
						break;
					}
				}
			}
		}
		if (allOrderTerminated)
		{
			break;
		}
	}
	OrderService::getInstance().unregisterOrderListener(this);
	_positionToCloseMaps.clear();
    LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    return true;
}

void AutoCloseQuotingAdjustStrategy::strategyMain()
{
    try
    {
		MarketData newMarketData;
		while (_marketDataQueue.try_dequeue(newMarketData))
		{
			if (_marketdataMaps.find(newMarketData.instrumentId) != _marketdataMaps.end())
			{
				_marketdataMaps[newMarketData.instrumentId].ask = newMarketData.asks[0];
				_marketdataMaps[newMarketData.instrumentId].bid = newMarketData.bids[0];
			}
		}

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
				/*LOG4CPLUS_DEBUG(_logger, "risk:instrumentid=" << pInstrument->instrumentId << ", position=" << positionInfo.position << ", risk=" << ::toString(risk));*/
				auto actualSpread = (pInstrument->askOffset - pInstrument->bidOffset);
				auto spread = min(actualSpread, max(actualSpread / positionInfo.multiplier, 1));
				if (spread != positionInfo.spread)
				{
					positionInfo.spread = spread;
				}
				auto actualBaseSpread = pInstrument->baseAskSpread[_level] - pInstrument->baseBidSpread[_level];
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
			}
			setOptionOffset(baseGroupInfo);
		}

		if (_autoCloseFlag)
		{
			auto instruments = InstrumentManager::getInstance().getInstruments();
			auto instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
			QuoteRequest quoteRequest;
			while (_quoteRequestQueue.try_dequeue(quoteRequest))
			{
				if (_positionToCloseMaps.find(quoteRequest.instrumentId) != _positionToCloseMaps.end())
				{
					int index = hashInstrumentId(quoteRequest.instrumentId);
					if(index >= 0 && index < instrumentSize)
					{
						auto& instrument = instruments[index];
						if (instrument.quoteResponseStatus != QuoteResponseStatus::WaitingForRequest)
						{
							while (!(_tradeFeedByInstrument[index].empty()))
							{
								auto trade = _tradeFeedByInstrument[index].front();
								LOG4CPLUS_DEBUG(_logger, "Trade dropped[" << trade << "]");
								_tradeFeedByInstrument[index].pop();
							}
							_positionToCloseMaps[instrument.instrumentId] = PositionToClose();
							LOG4CPLUS_DEBUG(_logger, "QuoteRequest got[index=" << index << ", tradedVolume="<< _positionToCloseMaps[instrument.instrumentId]->tradedVolume << ", tradePrice=" << _positionToCloseMaps[instrument.instrumentId]->tradedPrice << "]");
						}
					}
				}
			}

			for (auto& pair : _positionToCloseMaps)
			{
				if (pair.second)
				{
					auto instrumentid = pair.first;
					int index = hashInstrumentId(instrumentid);
					if (index >= 0 && index < instrumentSize)
					{
						auto& instrument = instruments[index];
						if (chrono::steady_clock::now() < instrument.responseLatestStartTime)
						{
							while (!(_tradeFeedByInstrument[index].empty()))
							{
								auto trade = _tradeFeedByInstrument[index].front();
								LOG4CPLUS_DEBUG(_logger, "Trade dequeue[" << trade << "]");
								int newVolume = trade.volumeTraded;
								double newPrice = (double)trade.tradedPrice / instrument.minTickMultiplier;

								auto& oldVolume = _positionToCloseMaps[instrumentid]->tradedVolume;
								auto& oldPrice = _positionToCloseMaps[instrumentid]->tradedPrice;
								
								if (newVolume)
								{
									if (trade.longShort == LongShort::LONG_)
									{
										LOG4CPLUS_DEBUG(_logger, "Trade during requote[" << trade << "]");
										if (oldVolume < 0)
										{
											if (oldVolume + newVolume > 0)
											{
												oldPrice = newPrice;
											}
										}
										else
										{
											oldPrice = (oldPrice*oldVolume + newPrice * newVolume) / (oldVolume + newVolume);
										}
										oldVolume += newVolume;
										LOG4CPLUS_DEBUG(_logger, "PositionToClose:instrumentId=" << instrumentid << ", tradedVolume=" << oldVolume << ", tradedPrice=" << oldPrice);
									}
									else if (trade.longShort == LongShort::SHORT_)
									{
										LOG4CPLUS_DEBUG(_logger, "Trade during requote[" << trade << "]");
										if (oldVolume > 0)
										{
											if (oldVolume - newVolume < 0)
											{
												oldPrice = newPrice;
											}
										}
										else
										{
											oldPrice = (oldPrice*oldVolume - newPrice * newVolume) / (oldVolume - newVolume);
										}
										oldVolume -= newVolume;
										LOG4CPLUS_DEBUG(_logger, "PositionToClose:instrumentId=" << instrumentid << ", tradedVolume=" << oldVolume << ", tradedPrice=" << oldPrice);
									}
								}
								_tradeFeedByInstrument[index].pop();
							}
						}
						else
						{
							LOG4CPLUS_DEBUG(_logger, "QuoteRequest timeout: instrumentId=" << instrumentid);
							_positionToCloseMaps[instrumentid] = nullopt;
						}
					}
				}
			}

			for (auto &pair : _baseInstrumentGroups)
			{
				auto& baseGroupInfo = pair.second;
				for (auto &pair : baseGroupInfo.positions)
				{
					auto pInstrument = pair.first;
					//只自动平仓期权
					if (pInstrument->instrumentType != InstrumentType::Options)
					{
						continue;
					}
					//只自动平仓回应询价合约
					if (pInstrument->isResponding != true)
					{
						continue;
					}
					int multiplier = pInstrument->minTickMultiplier;
					double tickPrice = pInstrument->minimumTick;
					auto& positionInfo = pair.second;
					auto const& marketData = _marketdataMaps[pInstrument->instrumentId];
					switch (positionInfo.closeStatus)
					{
					case CloseStatus::READY:
					{
						if (positionInfo.pInstrument->quoteResponseStatus == QuoteResponseStatus::WaitingForRequest
							|| positionInfo.pInstrument->quoteResponseStatus == QuoteResponseStatus::StrategicWaitForMarketPrice)
						{
							auto positionToClose = _positionToCloseMaps[pInstrument->instrumentId];
							if (!positionToClose)
							{
								break;
							}
							if (positionToClose->tradedVolume > 0
								&& pInstrument->askSideTradingFlag[_level]
								&& pInstrument->retries[_level] < pInstrument->maxRetries[_level]
								&& pInstrument->askSideTraded[_level] < pInstrument->askSideTradesAllowed[_level]
								&& marketData.bid)
							{
								double marketBidPrice = (double)(marketData.bid->price) / multiplier;
								double minSellPrice = positionToClose->tradedPrice - _autoCloseMaxTick * tickPrice;
								if (marketBidPrice >= minSellPrice && marketData.bid->volume)
								{
									LOG4CPLUS_INFO(_logger, "READY: instrumentId=" << positionInfo.pInstrument->instrumentId << ", tradedVolume=" << positionToClose->tradedVolume << ", marketBid=" << marketBidPrice << ", tradedPrice=" << positionToClose->tradedPrice);
									int64_t internalOrderId = orderIdGenerator++;
									Order &order = _orderFeedsByInternalOrderId[internalOrderId];
									order.instrumentId = pInstrument->instrumentId;
									order.orderPrice = marketData.bid->price;
									order.volumeOriginalTotal = min<int>(marketData.bid->volume, positionToClose->tradedVolume);
									order.longShort = SHORT_;
									order.openClose = OpenClose::CLOSE;
									order.orderType = LIMIT;
									order.matchCondition = FAK;
									order.exchangeId = pInstrument->exchangeId;
									order.internalOrderId = internalOrderId;
									order.basePrice = order.orderPrice;
									strcpy(order.comments, "AutoClose");
									if (sendOrder(order))
									{
										positionInfo.pInstrument->hedgingFlag = true;
										positionInfo.closeOrder = &order;
										positionInfo.closeStatus = CloseStatus::PENDINGCLOSE;
										LOG4CPLUS_DEBUG(_logger, "下order单: " << order);
									}
									else
									{
										LOG4CPLUS_DEBUG(_logger, "下order单失败: " << order);
									}
								}
							}
							else if (positionToClose->tradedVolume < 0
								&& pInstrument->bidSideTradingFlag[_level]
								&& pInstrument->retries[_level] < pInstrument->maxRetries[_level]
								&& pInstrument->bidSideTraded[_level] < pInstrument->bidSideTradesAllowed[_level]
								&& marketData.ask)
							{
								auto marketAskPrice = (double)(marketData.ask->price) / multiplier;
								double maxBuyPrice = positionToClose->tradedPrice + _autoCloseMaxTick * tickPrice;
								if (marketAskPrice <= maxBuyPrice && marketData.ask->volume)
								{
									LOG4CPLUS_INFO(_logger, "READY: instrumentId=" << positionInfo.pInstrument->instrumentId << ", tradedVolume=" << positionToClose->tradedVolume << ", marketAsk=" << marketAskPrice << ", tradedPrice=" << positionToClose->tradedPrice);
									int64_t internalOrderId = orderIdGenerator++;
									Order &order = _orderFeedsByInternalOrderId[internalOrderId];
									order.instrumentId = pInstrument->instrumentId;
									order.orderPrice = marketData.ask->price;
									order.volumeOriginalTotal = min<int>(marketData.ask->volume, -positionToClose->tradedVolume);
									order.longShort = LONG_;
									order.openClose = OpenClose::CLOSE;
									order.orderType = LIMIT;
									order.matchCondition = FAK;
									order.exchangeId = pInstrument->exchangeId;
									order.internalOrderId = internalOrderId;
									order.basePrice = order.orderPrice;
									strcpy(order.comments, "AutoClose");
									if (sendOrder(order))
									{
										positionInfo.pInstrument->hedgingFlag = true;
										positionInfo.closeOrder = &order;
										positionInfo.closeStatus = CloseStatus::PENDINGCLOSE;
										LOG4CPLUS_DEBUG(_logger, "下order单： " << order);
									}
									else
									{
										LOG4CPLUS_DEBUG(_logger, "下order单失败: " << order);
									}
								}
							}
						}
					}
						break;
					case CloseStatus::PENDINGCLOSE:
						assert(positionInfo.closeOrder != nullptr);
						switch (positionInfo.closeOrder->orderStatus)
						{
						case PENDING_ADD:
						case EXCHANGE_ORDER:
						case PARTIAL_FILLED:
							break;
						case DELETED:
						case INSERT_FAILED:
						case FILLED:
						{
							LOG4CPLUS_INFO(_logger, "Close Finished:" << *positionInfo.closeOrder);
							auto& positionToClose = _positionToCloseMaps[pInstrument->instrumentId];
							if (positionInfo.closeOrder->volumeTraded)
							{
								if (positionInfo.closeOrder->longShort == LongShort::LONG_)
								{
									if (positionToClose->tradedVolume < 0)
									{
										positionToClose->tradedVolume += positionInfo.closeOrder->volumeTraded;
										if (positionToClose->tradedVolume >= 0)
										{
											positionToClose = PositionToClose();
										}
									}
									else if(positionToClose->tradedVolume > 0)
									{
										positionToClose->tradedVolume += positionInfo.closeOrder->volumeTraded;
									}
								}
								else if (positionInfo.closeOrder->longShort == LongShort::SHORT_)
								{
									if (positionToClose->tradedVolume > 0)
									{
										positionToClose->tradedVolume -= positionInfo.closeOrder->volumeTraded;
										if (positionToClose->tradedVolume <= 0)
										{
											positionToClose = PositionToClose();
										}
									}
									else if (positionToClose->tradedVolume < 0)
									{
										positionToClose->tradedVolume -= positionInfo.closeOrder->volumeTraded;
									}
								}
								LOG4CPLUS_DEBUG(_logger, "order单完结: order=" << *(positionInfo.closeOrder) << ", tradedVolume=" << positionToClose->tradedVolume << ", tradedPrice=" << positionToClose->tradedPrice);
							}
							positionInfo.pInstrument->hedgingFlag = false;
							positionInfo.closeOrder = nullptr;
							positionInfo.closeStatus = CloseStatus::READY;
						}
							break;
						default:
							LOG4CPLUS_FATAL(_logger, "Unknown Order Status:" << positionInfo.closeOrder->orderStatus);
							cout << "FATAL: Unknown Order Status:" << positionInfo.closeOrder->orderStatus << endl;
							assert(false);
							break;
						}
						break;
					default:
						break;
					}
				}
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

void AutoCloseQuotingAdjustStrategy::setOptionSpread(PositionSpread & positionSpread_)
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

void AutoCloseQuotingAdjustStrategy::setOptionOffset(BaseInstrumentGroup &groupInfo_)
{
    /*double delta = groupInfo_.cashDelta - _targetDelta;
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
    }*/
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
