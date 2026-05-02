#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include <optional>
#include "AutoCloseQuotingAdjustStrategy.h"
#include "../OrderService.h"
#include "../InstrumentManager.h"
#include "../RiskService.h"
#include "../DatabaseManager.h"
#include "../OptionPricingUtility.h"
#include "../PriceManager.h"
#include "../VolatilityService.h"

using namespace std;
using namespace std::chrono;

AutoCloseQuotingAdjustStrategy::InstrumentInfo::InstrumentInfo(Instrument* pInstrument_, int level_) :
	pInstrument(pInstrument_), level(level_), minimumTick(pInstrument_->minimumTick)
{
}

void AutoCloseQuotingAdjustStrategy::InstrumentInfo::setOptionSpread(int maxSpreadThreshold_, bool cleanUp_)
{
	int oldMultiplier = multiplier;
	multiplier = !cleanUp_ ? abs(position) / maxSpreadThreshold_ + 1 : 1;

	int netPos = max<int>(min<int>(position, maxSpreadThreshold_), -maxSpreadThreshold_);
	spreadBias = (double)netPos / maxSpreadThreshold_ / 2 + 0.5;

	PriceType actualBaseSpread = pInstrument->baseAskSpread[level] - pInstrument->baseBidSpread[level];
	PriceType baseSpread = min(actualBaseSpread, max<PriceType>(actualBaseSpread / oldMultiplier, 1)) * multiplier;
	pInstrument->baseBidSpread[level] = -(baseSpread * spreadBias);
	pInstrument->baseAskSpread[level] = baseSpread + pInstrument->baseBidSpread[level];

	VolatilityType actualVolatilitySpread = pInstrument->volatilityAskSpread[level] - pInstrument->volatilityBidSpread[level];
	VolatilityType volatilitySpread = min(actualVolatilitySpread, max<VolatilityType>(actualVolatilitySpread / oldMultiplier, 1)) * multiplier;
	pInstrument->volatilityBidSpread[level] = -(volatilitySpread * spreadBias);
	pInstrument->volatilityAskSpread[level] = volatilitySpread + pInstrument->volatilityBidSpread[level];
}

// 还原顶单, 只在pQuote非空时失败
bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::doReset()
{
	if (pQuote) return false;

	pQuote = pPreQuote;
	pPreQuote = nullptr;
	return true;
}

// 顶单, 只在pPreQuote非空时失败
bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::doCounterReset()
{
	if (pPreQuote) return false;

	pPreQuote = pQuote;
	pQuote = nullptr;
	return true;
}

void AutoCloseQuotingAdjustStrategy::InstrumentInfo::statisticTrade(Trade& trade_)
{
	int newTradedVolume = 0;
	switch (trade_.longShort)
	{
	case LONG_:
		newTradedVolume = trade_.volumeTraded;
		break;
	case SHORT_:
		newTradedVolume = -trade_.volumeTraded;
		break;
	default:
		return;
	}
	int newTotalTradedVolumeFromTrade = totalTradedVolumeFromTrade + newTradedVolume;
	if (newTradedVolume > 0)
	{
		if (newTotalTradedVolumeFromTrade > 0)
		{
			if (totalTradedVolumeFromTrade > 0)
			{
				tradedPrice = (tradedPrice * totalTradedVolumeFromTrade + trade_.tradedPrice * newTradedVolume) / newTotalTradedVolumeFromTrade;
			}
			else
			{
				tradedPrice = trade_.tradedPrice;
			}
		}
	}
	else if (newTradedVolume < 0)
	{
		if (newTotalTradedVolumeFromTrade < 0)
		{
			if (totalTradedVolumeFromTrade < 0)
			{
				tradedPrice = (tradedPrice * totalTradedVolumeFromTrade + trade_.tradedPrice * newTradedVolume) / newTotalTradedVolumeFromTrade;
			}
			else
			{
				tradedPrice = trade_.tradedPrice;
			}
		}
	}
	totalTradedVolumeFromTrade = newTotalTradedVolumeFromTrade;
}

// 撤单前必须检查成交情况
bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::checkTraded()
{
	if (pPreQuote)
	{
		if (pPreQuote->askSide.volumeTraded != 0 || pPreQuote->bidSide.volumeTraded != 0)
		{
			return true;
		}
	}
	if (pQuote)
	{
		if (pQuote->askSide.volumeTraded != 0 || pQuote->bidSide.volumeTraded != 0)
		{
			return true;
		}
	}
	return false;
}

bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::checkNeedDelete()
{
	if (!pQuote) return false;


	if (!pInstrument->bidSideTradingFlag[level]
		|| !pInstrument->askSideTradingFlag[level]
		|| pInstrument->retries[level] >= pInstrument->maxRetries[level]
		|| pInstrument->bidSideTraded[level] >= pInstrument->bidSideTradesAllowed[level]
		|| pInstrument->askSideTraded[level] >= pInstrument->askSideTradesAllowed[level]
		|| !pInstrument->isResponding)
	{
		return true;
	}

	int minVolume = min(pInstrument->minVolume, pInstrument->lots[level]);
	auto suggestedAskPrice = pInstrument->suggestedAskPrice[level];
	auto suggestedBidPrice = pInstrument->suggestedBidPrice[level];
	auto askResidualVolume = max(pQuote->askSide.volumeOriginalTotal - pQuote->askSide.volumeTraded, 0);
	auto bidResidualVolume = max(pQuote->bidSide.volumeOriginalTotal - pQuote->bidSide.volumeTraded, 0);
	if (pInstrument->exchangeId == ExchangeId::DCE)
	{
		bool bidValidFlag = (pQuote->bidSide.volumeOriginalTotal != 0);
		if (askResidualVolume < minVolume)
		{
			return true;
		}
		if (bidValidFlag && bidResidualVolume < minVolume)
		{
			return true;
		}
		if (!bidValidFlag && suggestedBidPrice)
		{
			return true;
		}
		if (suggestedAskPrice && suggestedBidPrice)
		{
			int sensitivity = pInstrument->sensitivity[level];
			double tick = pInstrument->minimumTick;
			auto spread = max<PriceType>(*suggestedAskPrice - *suggestedBidPrice, tick);
			if (abs(*suggestedAskPrice - pQuote->askSide.price) * 1000 > spread * sensitivity
				|| abs(*suggestedBidPrice - pQuote->bidSide.price) * 1000 > spread * sensitivity)
			{
				return true;
			}
		}
		else
		{
			if (abs(pQuote->askSide.price - *suggestedAskPrice) > EPSILON_FOR_EQUALITY_COMPARISON
				|| (bidValidFlag && abs(pQuote->bidSide.price - *suggestedBidPrice) > EPSILON_FOR_EQUALITY_COMPARISON)
				|| (!bidValidFlag && suggestedBidPrice))
			{
				return true;
			}
		}
	}
	else
	{
		if (askResidualVolume < minVolume || bidResidualVolume < minVolume)
		{
			return true;
		}
		if (pInstrument->exchangeId == ExchangeId::CZCE)
		{
			if (suggestedAskPrice && suggestedBidPrice)
			{
				int sensitivity = pInstrument->sensitivity[level];
				double tick = pInstrument->minimumTick;
				auto spread = max<PriceType>(*suggestedAskPrice - *suggestedBidPrice, tick);
				if (abs(*suggestedAskPrice - pQuote->askSide.price) * 1000 > spread * sensitivity
					|| abs(*suggestedBidPrice - pQuote->bidSide.price) * 1000 > spread * sensitivity)
				{
					return true;
				}
			}
			else
			{
				return true;
			}
		}
	}
	return false;
}

bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::checkCanSend()
{
	if (!pInstrument->bidSideTradingFlag[level]
		|| !pInstrument->askSideTradingFlag[level]
		|| pInstrument->retries[level] >= pInstrument->maxRetries[level]
		|| pInstrument->bidSideTraded[level] >= pInstrument->bidSideTradesAllowed[level]
		|| pInstrument->askSideTraded[level] >= pInstrument->askSideTradesAllowed[level]
		|| !pInstrument->isResponding)
	{
		pInstrument->errorId[level] = ERROR_ID_CONTROLLED;
		return false;
	}
	auto suggestedBidPrice = pInstrument->suggestedBidPrice[level];
	auto suggestedAskPrice = pInstrument->suggestedAskPrice[level];
	if (pInstrument->exchangeId == ExchangeId::DCE)
	{
		if (pQuote)
		{
			if (!suggestedBidPrice || pQuote->bidSide.volumeOriginalTotal == 0)
			{
				pInstrument->errorId[level] = ERROR_ID_INVALID_PRICE;
				return false;
			}
		}
		if(!suggestedAskPrice)
		{
			pInstrument->errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
		if (suggestedBidPrice && *suggestedBidPrice >= *suggestedAskPrice)
		{
			pInstrument->errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
	}
	else
	{
		if (!suggestedBidPrice || !suggestedAskPrice)
		{
			pInstrument->errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
		if (*suggestedBidPrice >= *suggestedAskPrice)
		{
			pInstrument->errorId[level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
	}
	if (!OptionPricingUtility::isObligationOK(*pInstrument, level))
	{
		pInstrument->errorId[level] = ERROR_ID_OBLIGATION_NOT_FULFILL;
		return false;
	}
	return true;
}

bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::checkDCESingleQuote()
{
	return pQuote
		&& pQuote->bidSide.volumeOriginalTotal == 0
		&& pInstrument->exchangeId == ExchangeId::DCE;
}

bool AutoCloseQuotingAdjustStrategy::InstrumentInfo::checkCanClose(int autoCloseMaxTick_)
{
	if (totalTradedVolumeFromOrderQuote != totalTradedVolumeFromTrade)
	{
		return false;
	}
	double tick = pInstrument->minimumTick;
	if (totalTradedVolumeFromTrade > 0)
	{
		if (!pInstrument->askSideTradingFlag[level]
			|| pInstrument->retries[level] >= pInstrument->maxRetries[level]
			|| pInstrument->askSideTraded[level] >= pInstrument->askSideTradesAllowed[level]
			|| !marketData.bids[0])
		{
			return false;
		}
		// 要求对向无quote单
		auto bidQuoteResidualVolume = pQuote ? max(pQuote->bidSide.volumeOriginalTotal - pQuote->bidSide.volumeTraded, 0) : 0;
		auto bidPreQuoteResidualVolume = pPreQuote ? max(pPreQuote->bidSide.volumeOriginalTotal - pPreQuote->bidSide.volumeTraded, 0) : 0;
		if (bidQuoteResidualVolume != 0 || bidPreQuoteResidualVolume != 0)
		{
			return false;
		}
		auto minSellPrice = tradedPrice - autoCloseMaxTick_ * tick;
		if (auto& bid = marketData.bids[0];
			bid && bid->volume && bid->price >= minSellPrice)
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else if (totalTradedVolumeFromTrade < 0)
	{
		if (!pInstrument->bidSideTradingFlag[level]
			|| pInstrument->retries[level] >= pInstrument->maxRetries[level]
			|| pInstrument->bidSideTraded[level] >= pInstrument->bidSideTradesAllowed[level]
			|| !marketData.asks[0])
		{
			return false;
		}
		// 要求对向无quote单
		auto askQuoteResidualVolume = pQuote ? max(pQuote->askSide.volumeOriginalTotal - pQuote->askSide.volumeTraded, 0) : 0;
		auto askPreQuoteResidualVolume = pPreQuote ? max(pPreQuote->askSide.volumeOriginalTotal - pPreQuote->askSide.volumeTraded, 0) : 0;
		if (askQuoteResidualVolume != 0 || askPreQuoteResidualVolume != 0)
		{
			return false;
		}
		auto maxBuyPrice = tradedPrice + autoCloseMaxTick_ * tick;
		if (auto& ask = marketData.asks[0];
			ask && ask->volume && ask->price <= maxBuyPrice)
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	return false;
}

AutoCloseQuotingAdjustStrategy::SimpleOrderStatus AutoCloseQuotingAdjustStrategy::getSimpleOrderStatus(Quote* quote_)
{
	if (!quote_)
	{
		return SimpleOrderStatus::Ready;
	}
	switch (quote_->quoteStatus)
	{
	case QuoteStatus::PENDING_ADD:
		return SimpleOrderStatus::PendingAdd;
	case QuoteStatus::EXCHANGE_ORDER:
	case QuoteStatus::PARTIAL_FILLED:
		return SimpleOrderStatus::ExchangeOrder;
	case QuoteStatus::PENDING_DELETE:
		return SimpleOrderStatus::PendingDelete;
	default:
		return SimpleOrderStatus::Terminated;
	}
}

AutoCloseQuotingAdjustStrategy::SimpleOrderStatus AutoCloseQuotingAdjustStrategy::getSimpleOrderStatus(Order* order_)
{
	if (!order_)
	{
		return SimpleOrderStatus::Ready;
	}
	switch (order_->orderStatus)
	{
	case OrderStatus::PENDING_ADD:
		return SimpleOrderStatus::PendingAdd;
	case OrderStatus::EXCHANGE_ORDER:
	case OrderStatus::PARTIAL_FILLED:
		return SimpleOrderStatus::ExchangeOrder;
	case OrderStatus::PENDING_DELETE:
		return SimpleOrderStatus::PendingDelete;
	default:
		return SimpleOrderStatus::Terminated;
	}
}

AutoCloseQuotingAdjustStrategy::AutoCloseQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
	std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_)
{
	setParameters(parameters_);
}

std::string AutoCloseQuotingAdjustStrategy::getParameters() const
{
	stringstream ss;
	ss << _maxSpreadThreshold//0
		<< _delimeter << _deltaFadeLowerBound//1
		<< _delimeter << _deltaFadeUpperBound//2
		<< _delimeter << _maxBaseOffsetTick//3
		<< _delimeter << _vegaFadeLowerBound//4
		<< _delimeter << _vegaFadeUpperBound//5
		<< _delimeter << _maxVolOffset//6
		<< _delimeter << _targetDelta//7
		<< _delimeter << _targetVega//8

		<< _delimeter << _autoCloseMaxTick//9
		<< _delimeter << _autoCloseFlag//10

		<< _delimeter << _responseLatestStartTime//11
		<< _delimeter << _responseDelaySec//12
		<< _delimeter << _responseKeepSec//13
		<< _delimeter << _obligationSec//14

		<< _delimeter << _secondMandateSpeedLimit //15
		<< _delimeter << _minuteMandateSpeedLimit //16
        << _delimeter << _faderBaseVolume; // 17
	return ss.str();
}

void AutoCloseQuotingAdjustStrategy::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		if (!ss) return;
		if (getline(ss, value, _delimeter))
			_maxSpreadThreshold = stoi(value);//0
		if (getline(ss, value, _delimeter))
			_deltaFadeLowerBound = stod(value);//1
		if (getline(ss, value, _delimeter))
			_deltaFadeUpperBound = stod(value);//2
		if (getline(ss, value, _delimeter))
			_maxBaseOffsetTick = stoi(value);//3
		if (getline(ss, value, _delimeter))
			_vegaFadeLowerBound = stod(value);//4
		if (getline(ss, value, _delimeter))
			_vegaFadeUpperBound = stod(value);//5
		if (getline(ss, value, _delimeter))
			_maxVolOffset = stod(value);//6
		if (getline(ss, value, _delimeter))
			_targetDelta = stod(value);//7
		if (getline(ss, value, _delimeter))
			_targetVega = stod(value);//8

		if (getline(ss, value, _delimeter))
			_autoCloseMaxTick = stod(value);//9
		if (getline(ss, value, _delimeter))
			_autoCloseFlag = stoi(value);//10

		if (getline(ss, value, _delimeter))
			_responseLatestStartTime = stoi(value);//11
		if (getline(ss, value, _delimeter))
			_responseDelaySec = stoi(value);//12
		if (getline(ss, value, _delimeter))
			_responseKeepSec = stoi(value);//13
		if (getline(ss, value, _delimeter))
			_obligationSec = stoi(value);//14

		if (getline(ss, value, _delimeter))
			_secondMandateSpeedLimit = stoi(value);//15
		if (getline(ss, value, _delimeter))
			_minuteMandateSpeedLimit = stoi(value);//16
		if (getline(ss, value, _delimeter))
			_faderBaseVolume = stoi(value);//17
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
	int size = InstrumentManager::getInstance().getInstrumentsSize();
	auto appliedInstruments = _appliedInstruments;
	_positionList.clear();
	for (auto index : appliedInstruments)
	{
		if (index < 0 || index >= size) continue;
		auto& instrument = instruments[index];
		switch (instrument.instrumentType)
		{
		case InstrumentType::Options:
		case InstrumentType::Futures:
			if (!instrument.pBaseInstrument) continue;
			_positionList.push_back(InstrumentInfo(&instrument, _level));
			break;
		default:
			_appliedInstruments.erase(index);
			break;
		}
	}

	_riskMapCache.clear();
	RiskService::getInstance().registerRiskListener(this);
	processRisks();
	RiskService::getInstance().unregisterRiskListener(this);
	for (auto pair : _riskMapCache)
	{
		LOG4CPLUS_DEBUG(_logger, ::toString(pair.second));
	}
	for (auto& insInfo : _positionList)
	{
		auto& risk = _riskMapCache[insInfo.pInstrument->instrumentId];
		insInfo.position = risk.longPosition - risk.shortPosition;
	}

	_positionMap.clear();
	_baseInstrumentGroups.clear();
	for (auto& insInfo : _positionList)
	{
		auto& instrument = *insInfo.pInstrument;
		_positionMap[instrument.instrumentId] = &insInfo;
		auto& baseInstrumentGroup = _baseInstrumentGroups[instrument.pBaseInstrument->instrumentId];
		baseInstrumentGroup.pBaseInstrument = instrument.pBaseInstrument;
		baseInstrumentGroup.positions.push_back(&insInfo);
		if (instrument.instrumentType == InstrumentType::Options)
		{
			baseInstrumentGroup.expiries.insert(instrument.pExpiry);
			baseInstrumentGroup.pCurve = instrument.pCurve;
		}
	}
	for (auto& pair : _baseInstrumentGroups)
	{
		auto& baseGroupInfo = pair.second;
		baseGroupInfo.pureExpiry = true;
		for (auto pInsInfo : baseGroupInfo.positions)
		{
			auto& positionInfo = *pInsInfo;
			auto& instrument = *positionInfo.pInstrument;
			if (instrument.isResponding == false && instrument.instrumentType == InstrumentType::Options)
			{
				baseGroupInfo.pureExpiry = false;
				break;
			}
		}
	}
	Feed feed;
	while(_feedQueue.try_dequeue(feed));


	OrderService::getInstance().registerTradeListener(this);
	QuoteRequest quoteRequest;
	while (_quoteRequestQueue.try_dequeue(quoteRequest));
	MarketDataService::getInstance().registerQuoteRequestListener(this);

	auto nowTime = steady_clock::now();

	_lastClearSecondMandateCountTime = nowTime;
	_lastClearMinuteMandateCountTime = nowTime;

	LOG4CPLUS_INFO(_logger, "Finish init strategy...");

	if (_priceSuggestor == NO_SUGGESTOR || _priceSuggestor == SUGGESTOR_UNINITIALIZED)
	{
		for (auto& insInfo : _positionList)
		{
			auto& instrument = *insInfo.pInstrument;
			instrument.errorId[_level] = ERROR_ID_NO_PRICESUGGESTOR;
		}
	}
	if (_portfolioId < 0 || _portfolioId >= MAXIMUM_PORTFOLIO_NUM)
	{
		for (auto& insInfo : _positionList)
		{
			auto& instrument = *insInfo.pInstrument;
			instrument.errorId[_level] = ERROR_ID_PLATFORM_NOT_AVAILABLE;
		}
	}

	_marketDataReader.readLast();
    /*  询价测试代码
        QuoteRequest req;
        STRCPY(req.instrumentId, "ru2209C12000");
        req.exchangeId = ExchangeId::SHFE;
        req.receiveTime = std::chrono::steady_clock::now();
        STRCPY(req.exchangeTime, "2022-07-27 09:01:00");
        static int id = 100;
        id++;
        STRCPY(req.quoteRequestId,to_string(id).c_str());
        STRCPY(req.internalQuoteRequestId, to_string(id).c_str());
        req.responsedFlag = false;
        MarketDataService::getInstance().onRtnForQuoteData(req);
	*/
    return true;
}

bool AutoCloseQuotingAdjustStrategy::cleanUpStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
	_lastStopStrategyTime = system_clock::now();
	++_stopStrategyCount;
	for (auto& insInfo : _positionList)
	{
		if (insInfo.pInstrument->instrumentType == InstrumentType::Options)
		{
			insInfo.setOptionSpread(_maxSpreadThreshold, true);
			DatabaseManager::getInstance().updateInstrument(*insInfo.pInstrument);
		}
	}

	MarketDataService::getInstance().unregisterQuoteRequestListener(this);
	OrderService::getInstance().unregisterTradeListener(this);

	LOG4CPLUS_INFO(_logger, "等待市场留单撤掉...");

	bool allOrderTerminated = true;
	{
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}

		for (auto& insInfo : _positionList)
		{
			if (insInfo.pInstrument->tradingStatus == InstrumentTradingStatus::Trading)
			{
				if (!doCancelAllQuote(insInfo))
				{
					allOrderTerminated = false;
				}
			}
			else
			{
				switch (getSimpleOrderStatus(insInfo.pPreQuote))
				{
				case SimpleOrderStatus::Ready:
				case SimpleOrderStatus::Terminated:
					break;
				default:
					allOrderTerminated = false;
					break;
				}
				switch (getSimpleOrderStatus(insInfo.pQuote))
				{
				case SimpleOrderStatus::Ready:
				case SimpleOrderStatus::Terminated:
					break;
				default:
					allOrderTerminated = false;
					break;
				}
			}
		}
	}

    if (allOrderTerminated)
    {
        _positionList.clear();
        _positionMap.clear();
        _baseInstrumentGroups.clear();

        LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    }

	for (auto& insInfo : _positionList)
	{
        if (insInfo.pInstrument)
        {
            DatabaseManager::getInstance().updateInstrument(*insInfo.pInstrument);
        }
	}
	return allOrderTerminated;
}

void AutoCloseQuotingAdjustStrategy::onTrade(Trade const& trade_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(trade_));
		if (retries >= MAX_SEND_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger, "将Trade(" << trade_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将Trade推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void AutoCloseQuotingAdjustStrategy::onQuoteRequest(const QuoteRequest& quoteRequest_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_quoteRequestQueue.try_enqueue(quoteRequest_));
		if (retries >= MAX_SEND_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger, "将QuoteRequest(" << quoteRequest_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将QuoteRequest推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将QuoteRequest推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void AutoCloseQuotingAdjustStrategy::onQuote(Quote const& quote_)
{
	try
	{
		if (quote_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(quote_));
		if (retries >= MAX_SEND_RETRIES)
		{
			LOG4CPLUS_ERROR(_logger, "将Quote(" << quote_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将Quote推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将Quote推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}

void AutoCloseQuotingAdjustStrategy::processQuoteRequests()
{
	QuoteRequest quoteRequest;
	while (_quoteRequestQueue.try_dequeue(quoteRequest))
	{
		if (auto it = _positionMap.find(quoteRequest.instrumentId); it != _positionMap.end())
		{
			auto& insInfo = *it->second;
			if (strcmp(quoteRequest.quoteRequestId, insInfo.recentQuoteRequest.quoteRequestId) != 0)
			{
				insInfo.quoteRequestOccuredFlag = true;
				insInfo.recentQuoteRequest = quoteRequest;
				LOG4CPLUS_INFO(_logger, "Instrument to quoteRequest:" << quoteRequest.instrumentId << ", quoteRequestId:" << quoteRequest.quoteRequestId);
			}
		}
	}
}

void AutoCloseQuotingAdjustStrategy::processMarketDatas()
{
	while (auto marketData = _marketDataReader.read())
    {
		if (!marketData->pInstrument) continue;
		if (auto it = _positionMap.find(marketData->pInstrument->instrumentId); it != _positionMap.end())
		{
			it->second->marketData = *marketData;
			
			LOG4CPLUS_INFO(_logger, "MarketData got:" << ::toString(*marketData) << ", market total position=" << marketData->pInstrument->marketTotalPos);
		}
	}
}

void AutoCloseQuotingAdjustStrategy::processMessage(Quote const& quote_)
{
	Quote quote = quote_;
	{
		if (auto it = _positionMap.find(quote.instrumentId); it != _positionMap.end())
		{
			auto& insInfo = *it->second;
			if (insInfo.pQuote && quote.strategyLocalId == insInfo.pQuote->strategyLocalId)
			{
				quote.bidSide.volumeTraded = max(quote.bidSide.volumeTraded, insInfo.pQuote->bidSide.volumeTraded);
				quote.askSide.volumeTraded = max(quote.askSide.volumeTraded, insInfo.pQuote->askSide.volumeTraded);
				auto newTradedVolume = quote.bidSide.volumeTraded - quote.askSide.volumeTraded;
				auto oldTradedVolume = insInfo.pQuote->bidSide.volumeTraded - insInfo.pQuote->askSide.volumeTraded;
				insInfo.totalTradedVolumeFromOrderQuote += newTradedVolume - oldTradedVolume;
				*insInfo.pQuote = quote;
				LOG4CPLUS_DEBUG(_logger, "Quote回报[" << quote << "]");
			}
			else if (insInfo.pPreQuote && quote.strategyLocalId == insInfo.pPreQuote->strategyLocalId)
			{
				quote.bidSide.volumeTraded = max(quote.bidSide.volumeTraded, insInfo.pPreQuote->bidSide.volumeTraded);
				quote.askSide.volumeTraded = max(quote.askSide.volumeTraded, insInfo.pPreQuote->askSide.volumeTraded);
				auto newTradedVolume = quote.bidSide.volumeTraded - quote.askSide.volumeTraded;
				auto oldTradedVolume = insInfo.pPreQuote->bidSide.volumeTraded - insInfo.pPreQuote->askSide.volumeTraded;
				insInfo.totalTradedVolumeFromOrderQuote += newTradedVolume - oldTradedVolume;
				*insInfo.pPreQuote = quote;
				if (getSimpleOrderStatus(insInfo.pPreQuote) == SimpleOrderStatus::Terminated)
				{
					insInfo.pPreQuote = nullptr;
				}
				LOG4CPLUS_DEBUG(_logger, "PreQuote回报[" << quote << "]");
				switch (getSimpleOrderStatus(insInfo.pPreQuote))
				{
				case SimpleOrderStatus::Terminated:
					insInfo.pPreQuote = nullptr;
					break;
				default:
					break;
				}
			}
		}
	}
}

void AutoCloseQuotingAdjustStrategy::processMessage(Order const& order_)
{
	Order order = order_;
	{
		if (auto it = _positionMap.find(order.instrumentId); it != _positionMap.end())
		{
			auto& insInfo = *it->second;
			if (order.matchCondition == MatchCondition::FAK && order.orderStatus == OrderStatus::DELETED)
			{
				switch (order.longShort)
				{
				case LONG_:
					for (int i = 0; i < MaxMarketDataLevel; ++i)
					{
						if (auto& ask = insInfo.marketData.asks[i]; ask && order.price >= ask->price)
						{
							for (int j = i; j < MaxMarketDataLevel - 1; ++j)
							{
								insInfo.marketData.asks[j] = insInfo.marketData.asks[j + 1];
							}
							insInfo.marketData.asks[MaxMarketDataLevel - 1].reset();
						}
					}
					break;
				case SHORT_:
					for (int i = 0; i < MaxMarketDataLevel; ++i)
					{
						if (auto& bid = insInfo.marketData.bids[i]; bid && order.price <= bid->price)
						{
							for (int j = i; j < MaxMarketDataLevel - 1; ++j)
							{
								insInfo.marketData.bids[j] = insInfo.marketData.bids[j + 1];
							}
							insInfo.marketData.bids[MaxMarketDataLevel - 1].reset();
						}
					}
					break;
				default:
					break;
				}
			}
			if (insInfo.pCloseOrder && order.strategyLocalId == insInfo.pCloseOrder->strategyLocalId)
			{
				order.volumeTraded = max(order.volumeTraded, insInfo.pCloseOrder->volumeTraded);
				switch (order.longShort)
				{
				case LONG_:
					insInfo.totalTradedVolumeFromOrderQuote += order.volumeTraded - insInfo.pCloseOrder->volumeTraded;
					break;
				case SHORT_:
					insInfo.totalTradedVolumeFromOrderQuote -= order.volumeTraded - insInfo.pCloseOrder->volumeTraded;
					break;
				default:
					break;
				}
				*insInfo.pCloseOrder = order;
				LOG4CPLUS_DEBUG(_logger, "Order回报[" << order << "]");
			}
		}
	}
}

void AutoCloseQuotingAdjustStrategy::processMessage(Trade const& trade_)
{
	Trade trade = trade_;
	{
		if (auto it = _positionMap.find(trade.instrumentId); it != _positionMap.end())
		{
			auto& insInfo = *it->second;
			if (insInfo.internalQuoteIds.find(trade.strategyLocalId) != insInfo.internalQuoteIds.end())
			{
				// 在此处触发成交事件
				insInfo.tradeEventFlag = true;
				insInfo.statisticTrade(trade);
			}
			else if (insInfo.internalOrderIds.find(trade.strategyLocalId) != insInfo.internalOrderIds.end())
			{
				insInfo.statisticTrade(trade);
			}
			switch (trade.longShort)
			{
			case LONG_:
				insInfo.position += trade.volumeTraded;
				break;
			case SHORT_:
				insInfo.position -= trade.volumeTraded;
				break;
			default:
				break;
			}
			LOG4CPLUS_INFO(_logger, "Trade回报[" << trade << "]");
		}
	}
}

void AutoCloseQuotingAdjustStrategy::doStrategyJobs()
{
	processQuoteRequests();
	processMarketDatas();

    Feed feed;
    while (_feedQueue.try_dequeue(feed))
    {
        std::visit([this](auto&& arg){processMessage(arg);}, feed);
    }
	strategyMain();
}

void AutoCloseQuotingAdjustStrategy::strategyMain()
{
	try
	{
		updateSpread();
		autoCheckMandateSpeed();
		
		quote();
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
	}
	catch (char const* e)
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

void AutoCloseQuotingAdjustStrategy::quote()
{
	for (auto& pair : _baseInstrumentGroups)
	{
		auto& baseGroupInfo = pair.second;
		if (baseGroupInfo.pCurve
			&& baseGroupInfo.pCurve->shouldAutoFitCurve()
			&& !VolatilityService::getInstance().getDisableAutoFit()
			&& !baseGroupInfo.pCurve->isJustFitted())
		{
			for (auto& pInsInfo : baseGroupInfo.positions)
			{
				auto& instrument = *pInsInfo->pInstrument;
				if (instrument.instrumentType != InstrumentType::Options) continue;

				instrument.errorId[_level] = ERROR_ID_CURVE_NOT_FITTED;
				instrument.bidSideTradingFlag[_level] = 0;
				instrument.askSideTradingFlag[_level] = 0;
			}
		}
	}
	for (auto& insInfo : _positionList)
	{
		auto& instrument = *insInfo.pInstrument;

		if (instrument.tradingStatus == InstrumentTradingStatus::Trading)
		{
			while (!autoCloseEventLogicChain(insInfo));
			while (!quoteRequestEventLogicChain(insInfo));
		}
		else
		{
			instrument.errorId[_level] = ERROR_ID_MARKET_CLOSED;
		}
	}
}

void AutoCloseQuotingAdjustStrategy::setOptionOffset(BaseInstrumentGroup& groupInfo_)
{
	double vega = groupInfo_.vega - _targetVega;
	VolatilityType volOffset = 0;
	if (vega > _vegaFadeLowerBound)
	{
		volOffset = (-min(vega, _vegaFadeUpperBound) + _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset;
	}
	else if (vega < -_vegaFadeLowerBound)
	{
		volOffset = (-max(vega, -_vegaFadeUpperBound) - _vegaFadeLowerBound) / (_vegaFadeUpperBound - _vegaFadeLowerBound) * _maxVolOffset;
	}
	for (auto pExpiry : groupInfo_.expiries)
	{
		pExpiry->volOffset = volOffset;
	}
}

void AutoCloseQuotingAdjustStrategy::updateSpread()
{
	for (auto& pair : _baseInstrumentGroups)
	{
		auto& baseGroupInfo = pair.second;
		double cashDelta = 0;
		double vega = 0;
		for (auto pInsInfo : baseGroupInfo.positions)	
		{
			auto& positionInfo = *pInsInfo;
			auto& instrument = *positionInfo.pInstrument;

			auto S0 = OptionPricingUtility::getS0(instrument);
			cashDelta += instrument.skewCashDelta * S0 * instrument.instrumentMultiplier * positionInfo.position;
			vega += instrument.vega * instrument.instrumentMultiplier * positionInfo.position;

			if (instrument.instrumentType == InstrumentType::Options)
			{
				positionInfo.setOptionSpread(_maxSpreadThreshold);
			}
		}
		baseGroupInfo.cashDelta = cashDelta;
		baseGroupInfo.vega = vega;

		if (baseGroupInfo.pureExpiry)
		{
			setOptionOffset(baseGroupInfo);
		}
	}
}

void AutoCloseQuotingAdjustStrategy::autoCheckMandateSpeed()
{
	auto nowTime = steady_clock::now();
	if (nowTime - _lastClearSecondMandateCountTime > 1s)
	{
		_lastClearSecondMandateCountTime = nowTime;
		for (auto& insInfo : _positionList)
		{
			insInfo.secondMandateCount = 0;
		}
	}
	else
	{
		for (auto& insInfo : _positionList)
		{
			if (insInfo.secondMandateCount > _secondMandateSpeedLimit)
			{
				insInfo.pInstrument->bidSideTradingFlag[_level] = 0;
				insInfo.pInstrument->askSideTradingFlag[_level] = 0;
				insInfo.pInstrument->errorId[_level] = ErrorId::ERROR_ID_SPEED_LIMIT;
				insInfo.secondMandateCount = 0;
			}
		}
	}
	if (nowTime - _lastClearMinuteMandateCountTime > 1min)
	{
		_lastClearMinuteMandateCountTime = nowTime;
		for (auto& insInfo : _positionList)
		{
			insInfo.minuteMandateCount = 0;
		}
	}
	else
	{
		for (auto& insInfo : _positionList)
		{
			if (insInfo.minuteMandateCount > _minuteMandateSpeedLimit)
			{
				insInfo.pInstrument->bidSideTradingFlag[_level] = 0;
				insInfo.pInstrument->askSideTradingFlag[_level] = 0;
				insInfo.pInstrument->errorId[_level] = ErrorId::ERROR_ID_SPEED_LIMIT;
				insInfo.minuteMandateCount = 0;
			}
		}
	}
}

void AutoCloseQuotingAdjustStrategy::fadePosition(InstrumentInfo& insInfo_)
{
    float faderBaseVolume = _faderBaseVolume;
    auto pInstrument = insInfo_.pInstrument;
    if (pInstrument && faderBaseVolume != 0)
    {
        VolumeType netVolumeTraded = pInstrument->netVolumeTraded;
        int multiplier = round(netVolumeTraded / faderBaseVolume);
        double positionFader = -insInfo_.minimumTick * multiplier;
        // auto positionFader = -multiplier;
        pInstrument->bidFader = positionFader;
        pInstrument->askFader = positionFader;
        insInfo_.positionFader = positionFader;
    }
}

// 成功时置pQuote
bool AutoCloseQuotingAdjustStrategy::doSendQuote(InstrumentInfo& insInfo_)
{
	auto pInstrument = insInfo_.pInstrument;
	if (insInfo_.pQuote)
	{
		pInstrument->errorId[_level] = ERROR_ID_INVALID_QUOTE_STATUS;
		return false;
	}

	int lots = pInstrument->lots[_level];
	if (lots <= 0)
	{
		pInstrument->errorId[_level] = ERROR_ID_INVALID_QUOTE;
		return false;
	}

	Quote quote;
	quote.quoteStatus = PENDING_ADD;

	quote.askSide.orderStatus = PENDING_ADD;
	quote.askSide.price = *pInstrument->suggestedAskPrice[_level];
	quote.askSide.volumeOriginalTotal = lots;
	
    //LOG4CPLUS_INFO(_logger, " MAX_RES: instrumentId=" << pInstrument->instrumentId << ", bidPrice=" << *pInstrument->suggestedBidPrice[_level] << ", askPrice=" << *pInstrument->suggestedAskPrice[_level] << ", bidMarketPrice=" << pInstrument->pMarketData->bids[0]->price << ", askMarketPrice=" << pInstrument->pMarketData->asks[0]->price << ", vol:" << pInstrument->theoreticalVolatility << ", S:" << OptionPricingUtility::getS(*pInstrument) << ", Narrow S:"  << OptionPricingUtility::getNarrowS(*pInstrument) << ", get theo:" << OptionPricingUtility::getTheoreticalPrice(*pInstrument) << " theo:" << pInstrument->theoreticalPrice << ", bidVol:" << pInstrument->bidImpliedVolatility << ", askVol:" << pInstrument->askImpliedVolatility);

	if (auto suggestedBidPrice = pInstrument->suggestedBidPrice[_level]; suggestedBidPrice)
	{
		quote.bidSide.orderStatus = PENDING_ADD;
		quote.bidSide.price = *suggestedBidPrice;
		quote.bidSide.volumeOriginalTotal = lots;
		if (quote.bidSide.price >= quote.askSide.price)
		{
			pInstrument->errorId[_level] = ERROR_ID_INVALID_PRICE;
			return false;
		}
	}
	else
	{
		quote.bidSide.orderStatus = READY;
		quote.bidSide.price = 0;
		quote.bidSide.volumeOriginalTotal = 0;
	}

	auto ocBid = getOpenClose(pInstrument, LONG_, quote.bidSide.volumeOriginalTotal);
	auto ocAsk = getOpenClose(pInstrument, SHORT_, quote.askSide.volumeOriginalTotal);
	quote.bidSide.openClose = ocBid;
	quote.askSide.openClose = ocAsk;
	quote.bidSide.volumeTotal = quote.bidSide.volumeOriginalTotal;
	quote.askSide.volumeTotal = quote.askSide.volumeOriginalTotal;
	if (quote.bidSide.volumeOriginalTotal == 0
        && quote.askSide.volumeOriginalTotal == 0) 
    {
        pInstrument->errorId[_level] = ERROR_ID_INVALID_QUOTE;
        return false;
    }
	quote.bidSide.volumeTraded = 0;
	quote.askSide.volumeTraded = 0;
	STRCPY(quote.instrumentId, pInstrument->instrumentId);
    quote.pInstrument = pInstrument;
	quote.level = _level;
	quote.strategyId = _strategyId;
	quote.portfolioId = _portfolioId;
	quote.orderMotive = OrderMotive::MarketMaking;
	quote.exchangeId = pInstrument->exchangeId;
	quote.prevInternalId = insInfo_.pPreQuote ? insInfo_.pPreQuote->internalId : -1;
	STRCPY(quote.comments, "QuoteRsp");
	STRCPY(quote.quoteRequestId, insInfo_.recentQuoteRequest.quoteRequestId);

	quote.delta = pInstrument->skewCashDelta;
	quote.vega = pInstrument->vega;
	quote.theoreticalPrice = pInstrument->theoreticalPrice;
	quote.volatility = pInstrument->theoreticalVolatility;
	if (auto pBaseInstrument = pInstrument->pBaseInstrument; pBaseInstrument)
	{
		switch (pBaseInstrument->instrumentType)
		{
		case InstrumentType::Consolidate:
			if (auto pRefInstrument = pBaseInstrument->pRefInstrument; pRefInstrument)
			{
				quote.basePrice = OptionPricingUtility::getNarrowS0(*pRefInstrument);
				quote.basis = OptionPricingUtility::getNarrowS0(*pInstrument) - quote.basePrice + (pInstrument->pExpiry ? pInstrument->pExpiry->baseOffset.load() : NAN);
			}
			else
			{
				quote.basePrice = OptionPricingUtility::getNarrowS0(*pInstrument);
				quote.basis = pInstrument->pExpiry ? pInstrument->pExpiry->baseOffset.load() : NAN;
			}
			break;
		case InstrumentType::Futures:
		default:
			quote.basePrice = OptionPricingUtility::getNarrowS0(*pInstrument);
			quote.basis = pInstrument->pExpiry ? pInstrument->pExpiry->baseOffset.load() : NAN;
			break;
		}

		double panicMultiplier = pInstrument->pExpiry->panicModeMultiplier;
		double spreadManualMultiplier = pInstrument->pExpiry->spreadManualMultiplier;
		switch (pInstrument->isCall)
		{
		case CALL:
			if (pInstrument->pBaseInstrument->pMarketData) {
				quote.bidSide.basePrice = pInstrument->pBaseInstrument->pMarketData->bids[0]->price + (pInstrument->baseBidSpread[_level] * panicMultiplier * spreadManualMultiplier * pInstrument->bidForwardVolumeMultiplier + pInstrument->pExpiry->baseOffset + pInstrument->offsetAdjustment) * pInstrument->baseInstrumentMultiplier;
				quote.askSide.basePrice = pInstrument->pBaseInstrument->pMarketData->asks[0]->price + (pInstrument->baseAskSpread[_level] * panicMultiplier * spreadManualMultiplier * pInstrument->askForwardVolumeMultiplier + pInstrument->pExpiry->baseOffset + pInstrument->offsetAdjustment) * pInstrument->baseInstrumentMultiplier;
			}
			break;
		case PUT:
			if (pInstrument->pBaseInstrument->pMarketData) {
				quote.bidSide.basePrice = pInstrument->pBaseInstrument->pMarketData->asks[0]->price + (-pInstrument->baseBidSpread[_level] * panicMultiplier * spreadManualMultiplier * pInstrument->bidForwardVolumeMultiplier + pInstrument->pExpiry->baseOffset + pInstrument->offsetAdjustment) * pInstrument->baseInstrumentMultiplier;
				quote.askSide.basePrice = pInstrument->pBaseInstrument->pMarketData->bids[0]->price + (-pInstrument->baseAskSpread[_level] * panicMultiplier * spreadManualMultiplier * pInstrument->askForwardVolumeMultiplier + pInstrument->pExpiry->baseOffset + pInstrument->offsetAdjustment) * pInstrument->baseInstrumentMultiplier;
			}
			break;
		default:
			break;
		}
	}
	else
	{
		quote.basePrice = NAN;
		quote.basis = NAN;
		quote.bidSide.basePrice = NAN;
		quote.askSide.basePrice = NAN;
	}

	int64_t internalQuoteId = orderIdGenerator++;
	quote.strategyLocalId = internalQuoteId;
	quote.sender = this;
	Quote& finQuote = _quoteFeedsByInternalQuoteId[internalQuoteId] = quote;
	if (sendQuote(finQuote))
	{
		insInfo_.pQuote = &finQuote;
		insInfo_.internalQuoteIds.insert(finQuote.strategyLocalId);

		insInfo_.secondMandateCount++;
		insInfo_.minuteMandateCount++;

		if (ocBid == CLOSE)
		{
			pInstrument->totalClosableShortPosition -= finQuote.bidSide.volumeOriginalTotal;
		}
		else if (ocBid == CLOSE_TODAY)
		{
			pInstrument->totalClosableShortPosition -= finQuote.bidSide.volumeOriginalTotal;
			pInstrument->todayClosableShortPosition -= finQuote.bidSide.volumeOriginalTotal;
		}
		if (ocAsk == CLOSE)
		{
			pInstrument->totalClosableLongPosition -= finQuote.askSide.volumeOriginalTotal;
		}
		else if (ocAsk == CLOSE_TODAY)
		{
			pInstrument->totalClosableLongPosition -= finQuote.askSide.volumeOriginalTotal;
			pInstrument->todayClosableLongPosition -= finQuote.askSide.volumeOriginalTotal;
		}
		pInstrument->errorId[_level] = ERROR_ID_NO_ERROR;
		return true;
	}
	else
	{
		pInstrument->errorId[_level] = ERROR_ID_SEND_QUOTE_ERROR;
		return false;
	}
}

bool AutoCloseQuotingAdjustStrategy::sendOrder(Order& order_)
{
	LOG4CPLUS_INFO(_logger, "sendOrder:" << order_);
	return Strategy::sendOrder(order_);
}

bool AutoCloseQuotingAdjustStrategy::sendQuote(Quote& quote_)
{
	LOG4CPLUS_INFO(_logger, "sendQuote:" << quote_);
    if (NULL != quote_.pInstrument)
    {
        quote_.timeOfMarketDataAtSend = quote_.pInstrument->marketDataRecvOriginTime;
    }

    CreateQuoteRequest request;
    request.quote = quote_;
	return OrderService::getInstance().pushMessage(request);
}

bool AutoCloseQuotingAdjustStrategy::deleteQuote(Quote& quote_)
{
	LOG4CPLUS_INFO(_logger, "deleteQuote:" << quote_);
	quote_.quoteStatus = PENDING_DELETE;
    CancelQuoteRequest request(quote_);
	return OrderService::getInstance().pushMessage(request);
}

bool AutoCloseQuotingAdjustStrategy::doCancelAllQuote(InstrumentInfo& insInfo_)
{
	switch (getSimpleOrderStatus(insInfo_.pPreQuote))
	{
	case SimpleOrderStatus::ExchangeOrder:
		if (deleteQuote(*insInfo_.pPreQuote))
		{
			insInfo_.secondMandateCount++;
			insInfo_.minuteMandateCount++;
		}
		break;
	case SimpleOrderStatus::Terminated:
		insInfo_.pPreQuote = nullptr;
		break;
	default:
		break;
	}

	switch (getSimpleOrderStatus(insInfo_.pQuote))
	{
	case SimpleOrderStatus::ExchangeOrder:
		if (deleteQuote(*insInfo_.pQuote))
		{
			insInfo_.secondMandateCount++;
			insInfo_.minuteMandateCount++;
		}
		break;
	case SimpleOrderStatus::Terminated:
		insInfo_.pQuote = nullptr;
		insInfo_.pQuote = insInfo_.pPreQuote;
		break;
	default:
		break;
	}

	return !insInfo_.pPreQuote && !insInfo_.pQuote;
}

bool AutoCloseQuotingAdjustStrategy::doSendCloseOrder(InstrumentInfo& insInfo_)
{
	if (insInfo_.pCloseOrder) return false;

	// 如果没有勾选autoclose 不进行close操作
	if (!_autoCloseFlag) return false;

	auto& instrument = *insInfo_.pInstrument;
	double tick = instrument.minimumTick;

	Order order;
	if (insInfo_.totalTradedVolumeFromTrade > 0)
	{
        PriceType minSellPrice = round((insInfo_.tradedPrice - _autoCloseMaxTick * tick) / tick) * tick;
		if (minSellPrice > instrument.upperLimit)
		{
			return false;
		}
		order.price = max<PriceType>(minSellPrice, instrument.lowerLimit);
		order.volumeOriginalTotal = insInfo_.totalTradedVolumeFromTrade;
		order.longShort = SHORT_;
	}
	else if (insInfo_.totalTradedVolumeFromTrade < 0)
	{
		PriceType maxBuyPrice = round((insInfo_.tradedPrice + _autoCloseMaxTick * tick) / tick) * tick;
		if (maxBuyPrice < instrument.lowerLimit)
		{
			return false;
		}
		order.price = min<PriceType>(maxBuyPrice, instrument.upperLimit);
		order.volumeOriginalTotal = -insInfo_.totalTradedVolumeFromTrade;
		order.longShort = LONG_;
	}
	else
	{
		return false;
	}

	order.orderStatus = OrderStatus::PENDING_ADD;
	order.openClose = getOpenClose(&instrument, order.longShort, order.volumeOriginalTotal);
	STRCPY(order.instrumentId, instrument.instrumentId);
    order.pInstrument = insInfo_.pInstrument;
	order.orderType = LIMIT;
	order.matchCondition = FAK;
	order.exchangeId = instrument.exchangeId;
	STRCPY(order.comments, "AutoClose");

	order.delta = instrument.skewCashDelta;
	order.vega = instrument.vega;
	order.theoreticalPrice = instrument.theoreticalPrice;
	order.volatility = instrument.theoreticalVolatility;
	if (auto pBaseInstrument = instrument.pBaseInstrument; pBaseInstrument)
	{
		switch (pBaseInstrument->instrumentType)
		{
		case InstrumentType::Consolidate:
			if (auto pRefInstrument = pBaseInstrument->pRefInstrument; pRefInstrument)
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(*pRefInstrument);
				order.basis = OptionPricingUtility::getNarrowS0(instrument) - order.basePrice + (instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN);
			}
			else
			{
				order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
				order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			}
			break;
		case InstrumentType::Futures:
		default:
			order.basePrice = OptionPricingUtility::getNarrowS0(instrument);
			order.basis = instrument.pExpiry ? instrument.pExpiry->baseOffset.load() : NAN;
			break;
		}
	}
	else
	{
		order.basePrice = NAN;
		order.basis = NAN;
	}

	int64_t internalOrderId = orderIdGenerator++;
	order.strategyLocalId = internalOrderId;
	order.orderMotive = OrderMotive::Hedge;
	Order& finOrder = _orderFeedsByInternalOrderId[internalOrderId] = order;
	if (sendOrder(finOrder))
	{
		insInfo_.pCloseOrder = &finOrder;
		insInfo_.internalOrderIds.insert(internalOrderId);
		return true;
	}
	else
	{
		return false;
	}
}

bool AutoCloseQuotingAdjustStrategy::quoteRequestEventLogicChain(InstrumentInfo& insInfo_)
{
	switch (insInfo_.quoteResponseStatus)
	{
	case QuoteRequestEventLogicChain::Ready:
		if (insInfo_.quoteRequestOccuredFlag)
		{
			insInfo_.quoteRequestOccuredFlag = false;
			auto& instrument = *insInfo_.pInstrument;
			if (instrument.isResponding && instrument.instrumentType == InstrumentType::Options)
			{
				LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: Ready to StrategicWaitForMarketPrice: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
				auto nowTime = chrono::steady_clock::now();
				insInfo_.responseWaitExpiryTime = nowTime + static_cast<std::chrono::seconds>(_responseDelaySec);
				insInfo_.responseLatestStartTime = nowTime + static_cast<std::chrono::seconds>(_responseLatestStartTime);
				insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::StrategicWaitForMarketPrice;
				return false;
			}
		}
		break;
	case QuoteRequestEventLogicChain::StrategicWaitForMarketPrice:
	{
		auto& instrument = *insInfo_.pInstrument;
		auto nowTime = steady_clock::now();
		if (nowTime > insInfo_.responseLatestStartTime)
		{
			LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: StrategicWaitForMarketPrice to Ready: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::Ready;
			return false;
		}
		if (nowTime > insInfo_.responseWaitExpiryTime)
		{
			LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: StrategicWaitForMarketPrice to QuoteResponse: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.responseRemainingMilliSec = static_cast<std::chrono::seconds>(_responseKeepSec);
			insInfo_.responseExpiryTime = nowTime + insInfo_.responseRemainingMilliSec;
			insInfo_.responseValidMilliSec = static_cast<std::chrono::seconds>(0);
			insInfo_.totalTradedVolumeFromTrade = 0;
			insInfo_.totalTradedVolumeFromOrderQuote = 0;
			insInfo_.quoteStartTime.reset();
			insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::QuoteResponse;
			return false;
		}
	}
	break;
	case QuoteRequestEventLogicChain::QuoteResponse:
	{
		auto& instrument = *insInfo_.pInstrument;
		auto nowTime = steady_clock::now();
		if (nowTime > insInfo_.responseExpiryTime)
		{
			LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: QuoteResponse to TimeExpired: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::TimeExpired;
			return false;
		}
        fadePosition(insInfo_);
		auto [suggestedBidPrice, suggestedAskPrice] = PriceManager::getInstance().calcPrices(instrument, _level);
		if (suggestedBidPrice)
		{
            suggestedBidPrice = *suggestedBidPrice + insInfo_.positionFader; 
			suggestedBidPrice = min<PriceType>(*suggestedBidPrice, instrument.upperLimit);
			if (*suggestedBidPrice < instrument.lowerLimit)
			{
				suggestedBidPrice = nullopt;
			}
		}
		if (suggestedAskPrice)
		{
            suggestedAskPrice = *suggestedAskPrice + insInfo_.positionFader;
			suggestedAskPrice = max<PriceType>(*suggestedAskPrice, instrument.lowerLimit);
			if (*suggestedAskPrice > instrument.upperLimit)
			{
				suggestedAskPrice = nullopt;
			}
		}
		instrument.suggestedBidPrice[_level] = suggestedBidPrice;
		instrument.suggestedAskPrice[_level] = suggestedAskPrice;
        switch (getSimpleOrderStatus(insInfo_.pQuote))
		{
		case SimpleOrderStatus::Ready:
			if (insInfo_.checkCanSend() && doSendQuote(insInfo_))
			{
				LOG4CPLUS_INFO(_logger, "QuoteResponse: instrumentId=" << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId << ", suggestedBidPrice=" << suggestedBidPrice.value_or(-1) << ", suggestedAskPrice=" << suggestedAskPrice.value_or(-1));
			}
			break;
		case SimpleOrderStatus::ExchangeOrder:
			if (!insInfo_.quoteStartTime)
			{
				insInfo_.quoteStartTime = nowTime;
				insInfo_.responseExpiryTime = nowTime + insInfo_.responseRemainingMilliSec;
			}
			if (insInfo_.checkTraded())
			{
				LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: QuoteResponse to ResponseFilled: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
				insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::ResponseFilled;
				return false;
			}
			if (insInfo_.checkNeedDelete())
			{
				if (!_isQuoteDeleteRequired
					&& !insInfo_.checkDCESingleQuote()
					&& insInfo_.checkCanSend()
					&& insInfo_.doCounterReset())
				{
					if (!doSendQuote(insInfo_))
					{
						insInfo_.doReset();//必成功
						doCancelAllQuote(insInfo_);
					}
				}
				else
				{
					doCancelAllQuote(insInfo_);
				}
			}
			break;
		case SimpleOrderStatus::Terminated:
			if (insInfo_.quoteStartTime)
			{
				auto responseLastTime = duration_cast<milliseconds>(nowTime - *insInfo_.quoteStartTime);
				insInfo_.responseValidMilliSec += responseLastTime;
				insInfo_.responseRemainingMilliSec -= responseLastTime;
				insInfo_.quoteStartTime.reset();
			}
			if (insInfo_.checkTraded())
			{
				LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: QuoteResponse to ResponseFilled: " << instrument.instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
				insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::ResponseFilled;
				return false;
			}
			insInfo_.pQuote = nullptr;
			insInfo_.doReset();
			break;
		default:
			break;
		}
	}
	break;
	case QuoteRequestEventLogicChain::ResponseFilled:
		if (doCancelAllQuote(insInfo_))
		{
			insInfo_.recentQuoteRequest.responsedFlag = true;
			OrderService::getInstance().pushMessage(insInfo_.recentQuoteRequest);
			LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: ResponseFilled to Ready: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId << ", totalTradedVolumeFromTrade=" << insInfo_.totalTradedVolumeFromTrade << ", responsedFlag=" << insInfo_.recentQuoteRequest.responsedFlag);
			insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::Ready;
			return false;
		}
		break;
	case QuoteRequestEventLogicChain::TimeExpired:
		if (doCancelAllQuote(insInfo_))
		{
			if (insInfo_.quoteStartTime)
			{
				auto responseLastTime = duration_cast<milliseconds>(steady_clock::now() - *insInfo_.quoteStartTime);
				insInfo_.responseValidMilliSec += responseLastTime;
			}
			if (insInfo_.responseValidMilliSec >= static_cast<std::chrono::seconds>(_obligationSec))
			{
				insInfo_.recentQuoteRequest.responsedFlag = true;
				OrderService::getInstance().pushMessage(insInfo_.recentQuoteRequest);
			}
			else
			{
				LOG4CPLUS_WARN(_logger, "Obligation Not Fulfilled: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId << ", suggestedBidPrice=" << insInfo_.pInstrument->suggestedBidPrice[_level].value_or(-1) << ", suggestedAskPrice=" << insInfo_.pInstrument->suggestedAskPrice[_level].value_or(-1));
			}
			LOG4CPLUS_INFO(_logger, "quoteRequestEventLogicChain: TimeExpired to Ready: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId << ", totalTradedVolume=" << insInfo_.totalTradedVolumeFromTrade << ", responsedFlag=" << insInfo_.recentQuoteRequest.responsedFlag);
			insInfo_.quoteResponseStatus = QuoteRequestEventLogicChain::Ready;
			return false;
		}
		break;
	}
	return true;
}

bool AutoCloseQuotingAdjustStrategy::autoCloseEventLogicChain(InstrumentInfo& insInfo_)
{
	switch (insInfo_.autoCloseStatus)
	{
	case AutoCloseEventLogicChain::Ready:
		if (insInfo_.tradeEventFlag)
		{
			LOG4CPLUS_INFO(_logger, "autoCloseEventLogicChain: Ready to AutoClose: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.autoCloseStatus = AutoCloseEventLogicChain::AutoClose;
			return false;
		}
		break;
	case AutoCloseEventLogicChain::AutoClose:
		if (steady_clock::now() > insInfo_.responseExpiryTime)
		{
			LOG4CPLUS_INFO(_logger, "autoCloseEventLogicChain: AutoClose to AutoCloseExpired: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.autoCloseStatus = AutoCloseEventLogicChain::AutoCloseExpired;
			return false;
		}
		if (!insInfo_.pQuote && !insInfo_.pPreQuote
			&& insInfo_.totalTradedVolumeFromTrade == insInfo_.totalTradedVolumeFromOrderQuote
			&& insInfo_.totalTradedVolumeFromTrade == 0)
		{
			LOG4CPLUS_INFO(_logger, "autoCloseEventLogicChain: AutoClose to AutoCloseExpired: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId);
			insInfo_.autoCloseStatus = AutoCloseEventLogicChain::AutoCloseExpired;
			return false;
		}
		switch (getSimpleOrderStatus(insInfo_.pCloseOrder))
		{
		case SimpleOrderStatus::Ready:
			if (insInfo_.checkCanClose(_autoCloseMaxTick))
			{
				doSendCloseOrder(insInfo_);
			}
			break;
		case SimpleOrderStatus::Terminated:
			insInfo_.pCloseOrder = nullptr;
			break;
		default:
			break;
		}
		break;
	case AutoCloseEventLogicChain::AutoCloseExpired:
		if (getSimpleOrderStatus(insInfo_.pCloseOrder) == SimpleOrderStatus::Terminated)
		{
			insInfo_.pCloseOrder = nullptr;
		}
		if (getSimpleOrderStatus(insInfo_.pCloseOrder) == SimpleOrderStatus::Ready
			&& insInfo_.quoteResponseStatus == QuoteRequestEventLogicChain::Ready)
		{
			LOG4CPLUS_INFO(_logger, "autoCloseEventLogicChain: AutoCloseExpired to Ready: " << insInfo_.pInstrument->instrumentId << ", requestId=" << insInfo_.recentQuoteRequest.quoteRequestId << ", totalTradedVolumeFromTrade=" << insInfo_.totalTradedVolumeFromTrade << ", totalTradedVolumeFromOrderQuote=" << insInfo_.totalTradedVolumeFromOrderQuote);
			insInfo_.tradeEventFlag = false;
			insInfo_.autoCloseStatus = AutoCloseEventLogicChain::Ready;
			return false;
		}
		break;
	}
	return true;
}

OpenClose AutoCloseQuotingAdjustStrategy::getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_)
{
	if (pInstrument_->exchangeId != ExchangeId::SHFE && pInstrument_->exchangeId != ExchangeId::INE)
	{
		switch (longShort_)
		{
		case LONG_:
			return (volume_ > pInstrument_->totalClosableShortPosition) ? OPEN : CLOSE;
		case SHORT_:
			return (volume_ > pInstrument_->totalClosableLongPosition) ? OPEN : CLOSE;
		default:
			break;
		}
	}
	else
	{
		switch (longShort_)
		{
		case LONG_:
			if (volume_ > pInstrument_->totalShortPosition)
				return OPEN;
			else if (volume_ <= pInstrument_->todayClosableShortPosition)
				return CLOSE_TODAY;
			else if (volume_ <= pInstrument_->totalClosableShortPosition - pInstrument_->todayClosableShortPosition)
				return CLOSE;
			else
				return OPEN;
		case SHORT_:
			if (volume_ > pInstrument_->totalLongPosition)
				return OPEN;
			else if (volume_ <= pInstrument_->todayClosableLongPosition)
				return CLOSE_TODAY;
			else if (volume_ <= pInstrument_->totalClosableLongPosition - pInstrument_->todayClosableLongPosition)
				return CLOSE;
			else
				return OPEN;
		default:
			break;
		}
	}
	return OPEN_CLOSE_UNINITIALIZED;
}
