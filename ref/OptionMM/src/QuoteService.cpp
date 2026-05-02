#include "unistd.h"
#include "ommglobals.h"
#include "functions.h"
#include "QuoteService.h"
#include "MarketDataService.h"
#include "MessagingService.h"
#include "InstrumentManager.h"
#include "DatabaseManager.h"
#include "RiskService.h"
#include "PriceManager.h"
#include "PortfolioManager.h"
#include "StrategyManager.h"
#include "VolatilityService.h"
#include "LockFreeMPMCQueue.h"
//#include "RootnetService.h"
#include "OptionPricingUtility.h"
#include <ctime>
#include <limits>
#include <chrono>
#include <set>

using namespace std;

QuoteService& QuoteService::getInstance()
{
    static QuoteService instance;
    return instance;
}

QuoteService::QuoteService() : _isUp(false), _isRunning(false)
{
    _logger = log4cplus::Logger::getInstance(stringToTString("QuoteService"));
    _danglingOrders.reserve(1024);
    _danglingTrades.reserve(1024);
    setupMessageProcessor();
}

void QuoteService::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(QUOTE_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

QuoteService::~QuoteService()
{
    shutdown();
}

void QuoteService::initialize()
{
    LOG4CPLUS_INFO(_logger, "订单服务开始初始化……");
    _isUp = true;
	getPostQuoteRequest();
}

void QuoteService::getPostQuoteRequest()
{
	_quoteRequestMap.clear();

	time_t rawtime;
	time(&rawtime);
	auto thisDayInfo = localtime(&rawtime);//注意不可重入
	string start, end;

	if (thisDayInfo->tm_hour > 5 && thisDayInfo->tm_hour < 16)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 15:59:59.999";

		time_t lastTradeDay;
		if (thisDayInfo->tm_wday == 1)
		{
			lastTradeDay = rawtime - 3 * 24 * 3600;
		}
		else
		{
			lastTradeDay = rawtime - 24 * 3600;
		}
		auto lastTradeDayInfo = localtime(&lastTradeDay);
		char lastTradeDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastTradeDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastTradeDayInfo);
		start = string(lastTradeDayTimeString) + " 16:00:00.000";
	}
	else if (thisDayInfo->tm_hour >= 16)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		start = string(thisDayTimeString) + " 16:00:00.000";
		end = string(thisDayTimeString) + " 23:59:59.999";
	}
	else// thisDayInfo->tm_hour <= 5
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 16:00:00.000";

		auto lastDay = rawtime - 24 * 3600;
		auto lastDayInfo = localtime(&lastDay);
		char lastDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastDayInfo);
		start = string(lastDayTimeString) + " 16:00:00.000";
	}

	auto quoteRequests = DatabaseManager::getInstance().queryQuoteRequestsByTime(start, end);
	for (auto& quoteRequest : quoteRequests)
	{
		_quoteRequestMap[quoteRequest.quoteRequestId] = _quoteRequestsCache.size();
		_quoteRequestsCache.push_back(quoteRequest);
	}
}

bool QuoteService::unregisterQuoteListener(IQuoteListener* pQuoteListener_)
{
    LOG4CPLUS_INFO(_logger, "准备取消注册Quote事件回调……");
    auto it = find(_pQuoteListeners.begin(), _pQuoteListeners.end(), pQuoteListener_);
    if (it != _pQuoteListeners.end())
    {
        *it = nullptr;
        LOG4CPLUS_INFO(_logger, "已成功取消注册Quote事件回调函数！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "无法取消注册Quote事件回调函数！");
        return false;
    }
}

bool QuoteService::registerQuoteListener(IQuoteListener* pQuoteListener_)
{
    LOG4CPLUS_INFO(_logger, "准备注册Quote事件回调……");
    if (pQuoteListener_ != nullptr)
    {
        size_t currentSize = _quoteListenerSize++;
        if (currentSize >= _pQuoteListeners.size())
        {
            LOG4CPLUS_ERROR(_logger, "Quote订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
            return false;
        }
        _pQuoteListeners[currentSize] = pQuoteListener_;
        LOG4CPLUS_INFO(_logger, "Quote事件回调函数注册成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "Quote事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
}


bool QuoteService::unregisterTradeListener(ITradeListener* pTradeListener_)
{
    LOG4CPLUS_INFO(_logger, "准备取消注册成交事件回调……");
    auto it = find(_pTradeListeners.begin(), _pTradeListeners.end(), pTradeListener_);
    if (it != _pTradeListeners.end())
    {
        *it = nullptr;
        LOG4CPLUS_INFO(_logger, "已成功取消注册成交事件回调函数！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "无法取消注册成交事件回调函数！");
        return false;
    }
}

bool QuoteService::registerTradeListener(ITradeListener* pTradeListener_)
{
    LOG4CPLUS_INFO(_logger, "准备注册成交事件回调……");
    if (pTradeListener_ != nullptr)
    {
        size_t currentSize = _tradeListenerSize++;
        if (currentSize >= _pTradeListeners.size())
        {
            LOG4CPLUS_ERROR(_logger, "成交订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
            return false;
        }
        _pTradeListeners[currentSize] = pTradeListener_;
        LOG4CPLUS_INFO(_logger, "成交事件回调函数注册成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "成交事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
}

bool QuoteService::unregisterOrderListener(IOrderListener* pOrderListener_)
{
    LOG4CPLUS_INFO(_logger, "准备取消注册委托事件回调……");
    auto it = find(_pOrderListeners.begin(), _pOrderListeners.end(), pOrderListener_);
    if (it != _pOrderListeners.end())
    {
        *it = nullptr;
        LOG4CPLUS_INFO(_logger, "已成功取消注册委托事件回调函数！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "无法取消注册委托事件回调函数！");
        return false;
    }
}

bool QuoteService::registerOrderListener(IOrderListener* pOrderListener_)
{
    LOG4CPLUS_INFO(_logger, "准备注册委托事件回调……");
    if (pOrderListener_ != nullptr)
    {
        size_t currentSize = _orderListenerSize++;
        if (currentSize >= _pOrderListeners.size())
        {
            LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
            return false;
        }
        _pOrderListeners[currentSize] = pOrderListener_;
        LOG4CPLUS_INFO(_logger, "委托事件回调函数注册成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "委托事件回调函数无法注册！因为回调函数指针是空！");
        return false;
    }
}

bool QuoteService::registerQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_)
{
	LOG4CPLUS_INFO(_logger, "准备注册询价事件回调……");
	if (pQuoteRequestListener_ != nullptr)
	{
		size_t currentSize = _quoteRequestListenerSize++;
		if (currentSize >= _pQuoteRequestListeners.size())
		{
			LOG4CPLUS_ERROR(_logger, "询价订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
			return false;
		}
		_pQuoteRequestListeners[currentSize] = pQuoteRequestListener_;
		LOG4CPLUS_INFO(_logger, "询价事件回调函数注册成功！");
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "询价事件回调函数无法注册！因为回调函数指针是空！");
		return false;
	}
}

bool QuoteService::unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_)
{
	LOG4CPLUS_INFO(_logger, "准备取消注册询价事件回调……");
	auto it = find(_pQuoteRequestListeners.begin(), _pQuoteRequestListeners.end(), pQuoteRequestListener_);
	if (it != _pQuoteRequestListeners.end())
	{
		*it = nullptr;
		LOG4CPLUS_INFO(_logger, "已成功取消注册询价事件回调函数！");
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "无法取消注册询价事件回调函数！");
		return false;
	}
}

inline void QuoteService::runQuoting(Instrument& instrument, int level_, bool quoteDeleteRequired_)
{
    auto &priceManager = PriceManager::getInstance();
	if (instrument.quoteRequestId[0] != 0)
	{
		strcpy(instrument.quoteRequestId, "");
	}
    switch (instrument.quoteStatus[level_])
    {
    case PENDING_ADD:
    case PENDING_DELETE:
        break;
    case PARTIAL_FILLED:
    case EXCHANGE_ORDER:
	{
		if (isAuction(instrument))
		{
			break;
		}
		assert(_bidOrdersMap.find(getMapKey(instrument.bidInternalId[level_])) != _bidOrdersMap.end());
		assert(_askOrdersMap.find(getMapKey(instrument.askInternalId[level_])) != _askOrdersMap.end());

		auto priceSpread = priceManager.calcPrices(instrument, level_);
		instrument.suggestedBidPrice[level_] = priceSpread.first;
		instrument.suggestedAskPrice[level_] = priceSpread.second;
		//instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
		//instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);
		if (instrument.bidSideTraded[level_] < instrument.bidSideTradesAllowed[level_]
			&& instrument.askSideTraded[level_] < instrument.askSideTradesAllowed[level_]
			&& instrument.bidSideTradedToClear[level_] < instrument.bidSideTradesAutoClearAllowed[level_]
			&& instrument.askSideTradedToClear[level_] < instrument.askSideTradesAutoClearAllowed[level_]
			&& !instrument.activeAvoidFlag)
		{
			if (priceManager.needChange(instrument, level_, LONG_)
				|| priceManager.needChange(instrument, level_, SHORT_))
			{
				if (quoteDeleteRequired_
					|| !instrument.suggestedBidPrice[level_]
					|| !instrument.suggestedAskPrice[level_]
					|| *instrument.suggestedBidPrice[level_] < instrument.lowerLimit
					|| *instrument.suggestedAskPrice[level_] > instrument.upperLimit
					)
				{
					deleteQuoteByInstrument(instrument, level_);
				}
				else
				{
					sendQuoteByInstrument(instrument, level_);
				}
			}
		}
		else
		{
			deleteQuoteByInstrument(instrument, level_);
		}
	}
        break;  
    case INSERT_FAILED:
    case FILLED:
    case DELETED:
    case PARTIAL_DELETED:
    case READY:
	{
		if (instrument.bidSideTraded[level_] >= instrument.bidSideTradesAllowed[level_]
			|| instrument.askSideTraded[level_] >= instrument.askSideTradesAllowed[level_]
			|| instrument.bidSideTradedToClear[level_] >= instrument.bidSideTradesAutoClearAllowed[level_]
			|| instrument.askSideTradedToClear[level_] >= instrument.askSideTradesAutoClearAllowed[level_]
			|| instrument.activeAvoidFlag)
		{
			break;
		}
		auto priceSpread = priceManager.calcPrices(instrument, level_);
		instrument.suggestedBidPrice[level_] = priceSpread.first;
		instrument.suggestedAskPrice[level_] = priceSpread.second;
		/*instrument.suggestedBidPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::LONG_);
		instrument.suggestedAskPrice[level_] = priceManager.calcPrice(instrument, level_, LongShort::SHORT_);*/
		sendQuoteByInstrument(instrument, level_);
	}
        break;  
    case DELETE_FAILED:
    default:
        LOG4CPLUS_ERROR(_logger, "FATAL ERROR!!!" << LEVEL_2_DELIMINATOR
                << "instrumentId" << LEVEL_3_DELIMINATOR << instrument.instrumentId << LEVEL_2_DELIMINATOR
                << "level" << LEVEL_3_DELIMINATOR << level_ << LEVEL_2_DELIMINATOR
                << "quoteStatus" << LEVEL_3_DELIMINATOR << ORDER_STATUS[(int)instrument.quoteStatus[level_]]);
        LOG4CPLUS_ERROR(_logger, "程序将终止！");
        _isRunning = false;
        break;  
    }
}

void QuoteService::runResponding(Instrument& instrument_, int level_, bool quoteDeleteRequired_)
{
    using namespace std::chrono;
    auto &priceManager = PriceManager::getInstance();
    switch(instrument_.quoteResponseStatus)
    {
    case QuoteResponseStatus::WaitingForRequest:
        switch(instrument_.quoteStatus[level_])
        {
        case EXCHANGE_ORDER:
        case PARTIAL_FILLED:
            deleteQuoteByInstrument(instrument_, level_);
            LOG4CPLUS_INFO(_logger, "Leftover Quote, Deleting: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
            break;
        default:
            break;
        }
        break;
	case QuoteResponseStatus::StrategicWaitForMarketPrice:
	{
		auto nowTime = steady_clock::now();
		if (nowTime > instrument_.responseLatestStartTime)
		{
			instrument_.quoteResponseStatus = QuoteResponseStatus::WaitingForRequest;
			//strcpy(instrument_.quoteRequestId, "");
			LOG4CPLUS_INFO(_logger, "Return to WaitingForRequest: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId
				<< ", hedgingFlag=" << instrument_.hedgingFlag);
		}
		else if (nowTime > instrument_.responseWaitExpiryTime && !instrument_.hedgingFlag)
		{
			instrument_.quoteResponseStatus = QuoteResponseStatus::RequestGet;
			LOG4CPLUS_INFO(_logger, "Start handling to RequestGet: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
		}
	}
		break;
    case QuoteResponseStatus::RequestGet:
        switch(instrument_.quoteStatus[level_])
        {
        case EXCHANGE_ORDER:
        case PARTIAL_FILLED:
            deleteQuoteByInstrument(instrument_, level_);
            LOG4CPLUS_INFO(_logger, "Leftover Quote, Deleting: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
			break;
        case PENDING_DELETE:
        case PENDING_ADD:
            break;
        case FILLED:
        case PARTIAL_DELETED:
        case DELETED:
        case INSERT_FAILED:
        case READY:
		{
			if (instrument_.bidSideTraded[level_] >= instrument_.bidSideTradesAllowed[level_]
				|| instrument_.askSideTraded[level_] >= instrument_.askSideTradesAllowed[level_]
				|| instrument_.bidSideTradedToClear[level_] >= instrument_.bidSideTradesAutoClearAllowed[level_]
				|| instrument_.askSideTradedToClear[level_] >= instrument_.askSideTradesAutoClearAllowed[level_]
				|| instrument_.activeAvoidFlag)
			{
				break;
			}
			if (steady_clock::now() > instrument_.responseLatestStartTime)
			{
				LOG4CPLUS_INFO(_logger, "Waited so long, return to WaitingForRequest: instrumentId=" << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
				instrument_.quoteResponseStatus = QuoteResponseStatus::WaitingForRequest;
				//strcpy(instrument_.quoteRequestId, "");
				break;
			}
			instrument_.responseRemainingSec = instrument_.obligatedResponseSec;
			auto priceSpread = priceManager.calcPrices(instrument_, level_);
			instrument_.suggestedBidPrice[level_] = priceSpread.first;
			instrument_.suggestedAskPrice[level_] = priceSpread.second;
			if (!OptionPricingUtility::isObligationOK(instrument_, level_))
			{
				LOG4CPLUS_INFO(_logger, "Responding Price not fullfill obligation, continue waiting: instrumentId=" << instrument_.instrumentId << ", suggestBid=" << *(instrument_.suggestedBidPrice[level_]) << ", suggestAsk=" << *(instrument_.suggestedAskPrice[level_]));
				break;
			}
			sendQuoteByInstrument(instrument_, level_);
			instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseOn;
			LOG4CPLUS_INFO(_logger, "Start Responding: instrumentId=" << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId << ", suggestedBidPrice=" << *priceSpread.first << ", suggestedAskPrice=" << *priceSpread.second);
		}
			break;
        default:
            assert(false);
            break;
        }
        break;
    case QuoteResponseStatus::ResponseOn:
        switch(instrument_.quoteStatus[level_])
        {
        case FILLED:
		{
			auto& quoteRequest = _quoteRequestsCache[_quoteRequestMap[instrument_.quoteRequestId]];
			if (!quoteRequest.responsedFlag)
			{
				quoteRequest.responsedFlag = true;
				DatabaseManager::getInstance().syncUpdateQuoteRequest(quoteRequest);
				if (!_quoteRequestsToPublishQueue.try_enqueue(quoteRequest))
				{
					LOG4CPLUS_ERROR(_logger, "Failed push quoteRequest to publish queue:" << quoteRequest);
				}
			}
			instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseFilled;
			LOG4CPLUS_INFO(_logger, "Response Filled: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
		}
            break;
        case EXCHANGE_ORDER:
        case PARTIAL_FILLED:
		{
			auto& quoteRequest = _quoteRequestsCache[_quoteRequestMap[instrument_.quoteRequestId]];
			if (!quoteRequest.responsedFlag)
			{
				quoteRequest.responsedFlag = true;
				DatabaseManager::getInstance().syncUpdateQuoteRequest(quoteRequest);
				if (!_quoteRequestsToPublishQueue.try_enqueue(quoteRequest))
				{
					LOG4CPLUS_ERROR(_logger, "Failed push quoteRequest to publish queue:" << quoteRequest);
				}
			}
			if (instrument_.bidVolume[level_] < instrument_.bidQuantity[level_]
				|| instrument_.askVolume[level_] < instrument_.askQuantity[level_])
			{
				instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseFilled;
				LOG4CPLUS_INFO(_logger, "Response Filled: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
				break;
			}
			instrument_.responseExpiryTime = steady_clock::now() + instrument_.responseRemainingSec;
			instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseOnMarket;
			LOG4CPLUS_INFO(_logger, "Response OnMarket: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
		}
            break;
		case DELETED:
        case INSERT_FAILED:
            instrument_.quoteResponseStatus = QuoteResponseStatus::RequestGet;
            LOG4CPLUS_INFO(_logger, "Response Failed: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
			break;
        default:
            break;
        }
        break;
    case QuoteResponseStatus::ResponseOnMarket:
        if (steady_clock::now() > instrument_.responseExpiryTime)
        {
            instrument_.quoteResponseStatus = QuoteResponseStatus::TimeExpired;
			//strcpy(instrument_.quoteRequestId, "");
            LOG4CPLUS_INFO(_logger, "Response Expired: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
            break;
        }
        switch(instrument_.quoteStatus[level_])
        {
        case FILLED:
            instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseFilled;
            LOG4CPLUS_INFO(_logger, "Response Filled: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
            break;
        case EXCHANGE_ORDER:
        case PARTIAL_FILLED:
            if (isAuction(instrument_))
            {
                break;
            }
            if (instrument_.bidVolume[level_] < instrument_.bidQuantity[level_]
                    || instrument_.askVolume[level_] < instrument_.askQuantity[level_])
            {
                instrument_.quoteResponseStatus = QuoteResponseStatus::ResponseFilled;
                LOG4CPLUS_INFO(_logger, "Response Filled: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
                break;
            }
            assert(_bidOrdersMap.find(getMapKey(instrument_.bidInternalId[level_])) != _bidOrdersMap.end());
            assert(_askOrdersMap.find(getMapKey(instrument_.askInternalId[level_])) != _askOrdersMap.end());

            switch(instrument_.exchangeId)
            {
            case CFFEX:
                if (instrument_.bidSideTraded[level_] >= instrument_.bidSideTradesAllowed[level_]
                    || instrument_.askSideTraded[level_] >= instrument_.askSideTradesAllowed[level_])
                {
                    deleteQuoteByInstrument(instrument_, level_);
                }
                break;
            default:
			{
				auto priceSpread = priceManager.calcPrices(instrument_, level_);
				instrument_.suggestedBidPrice[level_] = priceSpread.first;
				instrument_.suggestedAskPrice[level_] = priceSpread.second;
				if (instrument_.bidSideTraded[level_] < instrument_.bidSideTradesAllowed[level_]
					&& instrument_.askSideTraded[level_] < instrument_.askSideTradesAllowed[level_]
					&& instrument_.bidSideTradedToClear[level_] < instrument_.bidSideTradesAutoClearAllowed[level_]
					&& instrument_.askSideTradedToClear[level_] < instrument_.askSideTradesAutoClearAllowed[level_]
					&& !instrument_.activeAvoidFlag)
				{
					if (priceManager.needChange(instrument_, level_, LONG_)
						|| priceManager.needChange(instrument_, level_, SHORT_))
					{
						if (quoteDeleteRequired_ 
							|| !instrument_.suggestedBidPrice[level_]
							|| !instrument_.suggestedAskPrice[level_]
							|| instrument_.suggestedBidPrice[level_] < instrument_.lowerLimit
							|| instrument_.suggestedAskPrice[level_] > instrument_.upperLimit
							)
						{
							deleteQuoteByInstrument(instrument_, level_);
							instrument_.responseRemainingSec = duration_cast<seconds>(instrument_.responseExpiryTime - steady_clock::now());
						}
						else
						{
							sendQuoteByInstrument(instrument_, level_);
						}
					}
				}
				else
				{
					deleteQuoteByInstrument(instrument_, level_);
				}
			}
			break;
        }
            break;  
        case DELETED:
        case PARTIAL_DELETED:
            instrument_.quoteResponseStatus = QuoteResponseStatus::RequestGet;
            LOG4CPLUS_INFO(_logger, "Response Deleted: " << instrument_.instrumentId << ", requestId=" << instrument_.quoteRequestId);
			break;
        default:
            break;
        }
        break;
    case QuoteResponseStatus::ResponseFilled:
    case QuoteResponseStatus::TimeExpired:
        switch(instrument_.quoteStatus[level_])
        {
        case EXCHANGE_ORDER:
        case PARTIAL_FILLED:
            deleteQuoteByInstrument(instrument_, level_);
            break;
        case DELETED:
        case PARTIAL_DELETED:
        case FILLED:
            instrument_.quoteResponseStatus = QuoteResponseStatus::WaitingForRequest;
            break;
        case PENDING_DELETE:
		case PENDING_ADD:
		case INSERT_FAILED:
            break;
        default:
			LOG4CPLUS_FATAL(_logger, "Wrong Status When Time Expired! instrumentId=" << instrument_.instrumentId
				<< ", requestId=" << instrument_.quoteRequestId << ", quoteStatus=" << instrument_.quoteStatus[level_]);
            assert(false);
            break;
        }
        break;
    default:
        break;
    }
}

void QuoteService::run()
{
    try
    {
        for (;;)
        {
            // FTDC/RootnetService是否available不在此判断
            // 虽然当这些Service不available时可能会导致循环无效地下撤单，
            // 但由于这些Service下撤单时会判断是否available，故是安全的
            if (_isRunning && InstrumentManager::getInstance().isReady())
            {
                int size = InstrumentManager::getInstance().getInstrumentsSize();
                Instrument* instruments = InstrumentManager::getInstance().getInstruments();
                _danglingOrders.clear();
                _danglingTrades.clear();
                processUpdatingQuotes();
                processQuoteFeeds();
                processOrderFeeds();
                processTradeFeeds();
                processQuoteRequests();
                for (auto order : _danglingOrders)
                {
                    pushOrder(order);
                }
                for (auto trade : _danglingTrades)
                {
                    pushTrade(trade);
                }

				processSendQuotes();
				processDeleteQuotes();

				if (_urgencyDeleteFlag)
				{
					doDeleteAllManualQuotes();
					_urgencyDeleteFlag = false;
				}

				for (int i = 0; i < size; i++)
                {
                    Instrument& instrument = instruments[i];
                    if (instrument.isDeleted == 1 || instrument.instrumentId[0] == '\0' ) continue;
                    for (int j = 0; j < MAX_LEVEL; j++)
                    {
                        auto strategy = instrument.pStrategy[j];
                        if (!strategy)
                        {
                            instrument.errorId[j] = ERROR_ID_NO_STRATEGY;
                            continue;
                        }
                        if (strategy->getPriceSuggestor() == NO_SUGGESTOR || strategy->getPriceSuggestor() == SUGGESTOR_UNINITIALIZED) 
                        {
                            instrument.errorId[j] = ERROR_ID_NO_PRICESUGGESTOR;
                            continue;
                        }
                        if (!strategy->getIsQuoting() || !strategy->useQuoteService() || instrument.instrumentType == InstrumentType::Futures)
                        {
                            continue;
                        }

                        int portfolioId = strategy->getPortfolioId();
                        if (portfolioId < 0 || portfolioId >= MAXIMUM_PORTFOLIO_NUM)
                        {
                            instrument.errorId[j] = ERROR_ID_NO_PORTFOLIO;
                            continue;
                        }
                        IPlatformService* platformService = instrument.platformService;
                        if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM || !platformService->isLive())
                        {
                            instrument.errorId[j] = ERROR_ID_PLATFORM_NOT_AVAILABLE;
                            continue;
                        }
                        if (!instrument.pBaseInstrument)
                        {
                            continue;
                        }

                        InstrumentTradingStatus instrumentStatus = instrument.tradingStatus;
                        switch(instrumentStatus)
                        {
                            case InstrumentTradingStatus::PreStart:
                            case InstrumentTradingStatus::MidBreak:
                            case InstrumentTradingStatus::Close:
                            case InstrumentTradingStatus::Unknown:
                                //Not Trading Time
                                instrument.errorId[j] = ERROR_ID_MARKET_CLOSED;
                                continue;
                            default:
                                break;
                        }

                        if ( !(instrument.instrumentType == InstrumentType::Futures) &&
							(instrument.pCurve == nullptr
                            || (instrument.pCurve->shouldAutoFitCurve()
                                && !instrument.pCurve->isJustFitted())))
                        {
							if (instrument.bidSideTradingFlag[j] || instrument.askSideTradingFlag[j])
							{
								if (!instrument.pCurve)
								{
									LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
										<< ", pCurve=null");
								}
								else
								{
									LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
										<< ", pCurve=valid, shouldAutoFitCurve=" << instrument.pCurve->shouldAutoFitCurve()
										<< ", isJustFitted=" << instrument.pCurve->isJustFitted());
								}
							}

                            instrument.errorId[j] = ERROR_ID_CURVE_NOT_FITTED;
                            instrument.bidSideTradingFlag[j] = 0;
                            instrument.askSideTradingFlag[j] = 0;
                        }
                        else if (instrument.retries[j] >= instrument.maxRetries[j])
                        {
							if (instrument.bidSideTradingFlag[j] || instrument.askSideTradingFlag[j])
							{
								LOG4CPLUS_DEBUG(_logger, "合约弹开: instrumentId=" << instrument.instrumentId
									<< ", retries" << instrument.retries[j] << ", maxRetries=" << instrument.maxRetries[j]);
							}

                            instrument.bidSideTradingFlag[j] = 0;
                            instrument.askSideTradingFlag[j] = 0;
                        }
                        else
                        {
                            instrument.errorId[j] = ERROR_ID_NO_ERROR;
                        }

                        if (instrument.bidSideTradingFlag[j] && instrument.askSideTradingFlag[j] && strategy->isRunning())
                        {
                            if (!instrument.isResponding)
                            {
                                runQuoting(instrument, j, strategy->isQuoteDeleteRequired());
                            }
                            else
                            {
                                runResponding(instrument, j, strategy->isQuoteDeleteRequired());
                            }
                        }
                        else
                        {
                            switch (instrument.quoteStatus[j])
                            {
                            case PENDING_ADD:
                            case PENDING_DELETE:
                            case INSERT_FAILED:
                            case FILLED:
                            case DELETED:
                            case PARTIAL_DELETED:
                            case READY:
                                break;
                            case PARTIAL_FILLED:
                            case EXCHANGE_ORDER:
                                if (isAuction(instrument))
                                {
                                    break;
                                }
                                deleteQuoteByInstrument(instrument, j);
                                break;
                            case DELETE_FAILED:
                            default:
                                LOG4CPLUS_ERROR(_logger, "FATAL ERROR!!!" << LEVEL_2_DELIMINATOR
                                        << "instrumentIndex" << LEVEL_3_DELIMINATOR << i << LEVEL_2_DELIMINATOR
                                        << "instrumentId" << LEVEL_3_DELIMINATOR << instrument.instrumentId << LEVEL_2_DELIMINATOR
                                        << "level" << LEVEL_3_DELIMINATOR << j << LEVEL_2_DELIMINATOR
                                        << "quoteStatus" << LEVEL_3_DELIMINATOR << ORDER_STATUS[(int)instrument.quoteStatus[j]]);
                                LOG4CPLUS_ERROR(_logger, "程序将终止！");
                                _isRunning = false;
                                break;
                            }
                        }
                    }
                }
            }
            else 
            {
                if (!_isRunning)
                {
                    break;  
                }
            }
        }
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "主循环core dump!!!!程序将退出！");
    }
}

// 在委托回报线程调用
void QuoteService::pushTrade(Trade const& trade_)
{
    LOG4CPLUS_INFO(_logger, "收到成交回报：" << trade_);
    if (!_tradeQueue.enqueue(trade_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

// 在委托回报线程调用
void QuoteService::pushOrder(Order const& order_)
{
    //LOG4CPLUS_INFO(_logger, "收到委托回报：" << order_);
    if (!_orderResponseQueue.enqueue(order_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

void QuoteService::pushQuote(Quote const& quote_)
{
    //LOG4CPLUS_INFO(_logger, "收到Quote回报：" << quote_);
    if (!_quoteResponseQueue.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

void QuoteService::pushQuoteRequest(QuoteRequest const& quoteRequest_)
{
    //LOG4CPLUS_INFO(_logger, "收到询价请求：" << quoteRequest_);
	_quoteRequestMap[quoteRequest_.quoteRequestId] = _quoteRequestsCache.size();
	_quoteRequestsCache.push_back(quoteRequest_);
	DatabaseManager::getInstance().syncInsertQuoteRequest(quoteRequest_);
    if (!_quoteRequestQueue.enqueue(quoteRequest_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

void QuoteService::processTradeFeeds()
{
    Trade trade;
    while (_tradeQueue.try_dequeue(trade))
    {
        LOG4CPLUS_INFO(_logger, "开始处理成交回报：" << trade);
        doTradeFeed(trade);
    }
}

void QuoteService::processOrderFeeds()
{
    Order order;
    while (_orderResponseQueue.try_dequeue(order))
    {
        LOG4CPLUS_INFO(_logger, "开始处理委托回报：" << order);
        doOrderFeed(order);
    }
}


void QuoteService::processQuoteFeeds()
{
    Quote quote;
    while (_quoteResponseQueue.try_dequeue(quote))
    {
        LOG4CPLUS_INFO(_logger, "开始处理Quote回报：" << quote);
        doQuoteFeed(quote);
    }
}

void QuoteService::processQuoteRequests()
{
    QuoteRequest quoteRequest;
    while (_quoteRequestQueue.try_dequeue(quoteRequest))
    {
        LOG4CPLUS_INFO(_logger, "开始处理询价请求：" << quoteRequest);
        doQuoteRequest(quoteRequest);
        if (!_quoteRequestsToPublishQueue.try_enqueue(quoteRequest))
        {
            LOG4CPLUS_ERROR(_logger, "Failed push quoteRequest to publish queue:" << quoteRequest);
        }
    }
}

void QuoteService::processSendQuotes()
{
	Quote quote;
	while (_sendQuoteQueue.try_dequeue(quote))
	{
		LOG4CPLUS_INFO(_logger, "开始处理Quote发单请求：" << quote);
		sendQuote(quote);
	}
}

void QuoteService::processDeleteQuotes()
{
	Quote quote;
	while (_deleteQuoteQueue.try_dequeue(quote))
	{
		LOG4CPLUS_INFO(_logger, "开始处理Quote撤单请求：" << quote);
		deleteQuote(quote);
	}
}

bool QuoteService::pushSendQuote(Quote const& quote_)
{
	if (!_sendQuoteQueue.try_enqueue(quote_))
	{
		LOG4CPLUS_ERROR(_logger, "Failed push send quote to queue:" << quote_);
		return false;
	}
	return true;
}

bool QuoteService::pushDeleteQuote(Quote const& quote_)
{
	if (!_deleteQuoteQueue.try_enqueue(quote_))
	{
		LOG4CPLUS_ERROR(_logger, "Failed push delete quote to queue:" << quote_);
		return false;
	}
	return true;
}

void QuoteService::doOrderFeed(Order & orderResponse_, bool isInternalFeed_)
{
    if (InstrumentManager::getInstance().isReady() == false)
    {
        // TODO SEND OUT
        LOG4CPLUS_ERROR(_logger, "Order处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
        exit(1);//return;
    }
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentIndex = hashInstrumentId(orderResponse_.instrumentId);
    Instrument& instrument = instruments[instrumentIndex];
    // 关于internalOrderId及orderId何时为空：
    // 1. 正常的委托回报，internalOrderId为空，orderId不为空，此时可以根据_orderIdToInternalOrderIdMap找到internalOrderId，进而getMapKey
    // 2. 下单失败回报，internalOrderId不为空，orderResponse_.orderId为-1，此时可以getMapKey，且_ordersMap[key].orderId=-1，故sanity check没问题
    // 3. 撤单失败回报，internalOrderId与orderId都不为空
    // 4. 无论saveOrder在哪做，下单后在根网给orderId之前（或主循环还未processSavingOrder前）交易所回报已回来
    //    此时internalOrderId为空且orderIdToInternalOrderIdMap无此orderId
    switch(orderResponse_.longShort)
    {
    case LONG_:
        if (orderResponse_.internalOrderId == UNINITIALIZED_INT)
        {
            auto it = _bidOrderIdToInternalOrderIdMap.find(orderResponse_.orderId);
            if (it == _bidOrderIdToInternalOrderIdMap.end())
            {
                if (isConsistentWithCurrentOrder(orderResponse_))
                {
                    _danglingOrders.push_back(orderResponse_);
                    LOG4CPLUS_FATAL(_logger, "Push response back to queue:" << orderResponse_);
                }
                else
                {
                    LOG4CPLUS_FATAL(_logger, "找不到internalOrderId[" << orderResponse_ << "]");
                }
                return;
            }
            orderResponse_.internalOrderId = it->second;
        }
        break;
    case SHORT_:
        if (orderResponse_.internalOrderId == UNINITIALIZED_INT)
        {
            auto it = _askOrderIdToInternalOrderIdMap.find(orderResponse_.orderId);
            if (it == _askOrderIdToInternalOrderIdMap.end())
            {
                if (isConsistentWithCurrentOrder(orderResponse_))
                {
                    _danglingOrders.push_back(orderResponse_);
                    LOG4CPLUS_FATAL(_logger, "Push response back to queue:" << orderResponse_);
                }
                else
                {
                    LOG4CPLUS_FATAL(_logger, "找不到internalOrderId[" << orderResponse_ << "]");
                }
                return;
            }
            orderResponse_.internalOrderId = it->second;
        }
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "OrderResponse discared due to no long short[" << orderResponse_ << "]");
        return;
    }
    uint64_t key = getMapKey(orderResponse_);

    auto& ordersMap = orderResponse_.longShort == LONG_ ? _bidOrdersMap : _askOrdersMap;
    // 注意_ordersMap线程安全
    // 下面判断不可能是true
    if (ordersMap.find(key) == ordersMap.end())
    {
        // TODO SEND OUT
        LOG4CPLUS_FATAL(_logger, "Order回报[" << orderResponse_ << "]不在order map中! key=" << key);
        //exit(1);//return;
        return;
    }
    Order& order = ordersMap[key];
    //LOG4CPLUS_INFO(_logger, "找到原Order: key=" << key << ", order=[" << order << "]");
    if (order.orderStatus == INSERT_FAILED && orderResponse_.orderStatus != INSERT_FAILED) 
    {
        LOG4CPLUS_FATAL(_logger, "状态为InsertFailed的Order单收到非InsetFailed回报...");
        exit(1);
    }
    switch(order.orderStatus)
    {
    case FILLED:
    case DELETED:
    case INSERT_FAILED:
        LOG4CPLUS_INFO(_logger, "Order已终结,不再处理新的回报。Order[" << order << "]");
        return;
    default:
        break;
    }
    // 在所有本地有记录的order中找到了对应的order，对于CTP来说,由于非本次登录session的回报已经被过滤掉，所以internalId和交易所order是一一对应的
    // 在找到本地Order之后需要更新三个部分：1.Order和衍生Order的交易所报单号 2. 剩余挂单数量 3.Order和衍生Order的状态
    // 更新order(order)Id, 如果是非交易所回报，则orderId<=0，如果是交易所回报，则orderId需要通过orderResponse保持一致，故每次都更新
    if (orderResponse_.orderId[0] != '\0')
    {
        strcpy(order.orderId, orderResponse_.orderId);
    }

    // 更新剩余数量,如果当前回报的剩余数量少于现有的本地数量,那么当前回报更新，所以以回报和本地记录中剩余数量更少的为准
    // 这里依赖于bid(ask)VolumeTotal的未初始化小于0，否则则有错误
    if (orderResponse_.volumeTotal >= 0 && order.volumeTotal > orderResponse_.volumeTotal)
    {
        order.volumeTotal = orderResponse_.volumeTotal;
    }
    if (orderResponse_.volumeTraded >= 0 && order.volumeTraded < orderResponse_.volumeTraded)
    {
        order.volumeTraded = orderResponse_.volumeTraded;
    }

    // 更新orderStatus
    switch (orderResponse_.orderStatus)
    {
    // 撤单失败
    // 撤单只有在中间状态（即部成或已报状态）时才会发出（虽然发出后可能单子就成了终结状态）
    // 故失败后可根据成交情况来修该orderStatus
    // 这里分正常撤废（即单子已终结再撤）与出错撤废（即某地方出错了）
    case DELETE_FAILED:
		STRCPY(order.errorMessage, orderResponse_.errorMessage);
        if (order.orderStatus == PENDING_ADD)
        {
            LOG4CPLUS_FATAL(_logger, "PendingAdd的单子收到DeleteFailed的回报...");
            exit(1);
        }
        if (order.volumeTotal == 0 && order.volumeTraded == order.volumeOriginalTotal)
        {
            order.orderStatus = FILLED;
            LOG4CPLUS_INFO(_logger, "Order撤废[" << order << "]置状态为已成.");
        }
        else if (order.volumeTotal == 0)
        {
            order.orderStatus = DELETED;
            LOG4CPLUS_INFO(_logger, "Order撤废[" << order << "]置状态为已撤.");
        }
        else
        {
            order.orderStatus = EXCHANGE_ORDER;
            LOG4CPLUS_INFO(_logger, "Order撤废[" << order << "]置状态为已报.");
        }  
        if(order.sourceId == SOURCE_MMSYSTEM || order.sourceId == SOURCE_AUTO_TRADING){
            ++instrument.retries[order.level];
		    if (instrument.retries[order.level] >= instrument.maxRetries[order.level])
		    {
			    publishOrder(order);
		    }
        }else{
            publishOrder(order);
        }
        break;  
    case INSERT_FAILED:
        order.orderStatus = orderResponse_.orderStatus;
        STRCPY(order.errorMessage, orderResponse_.errorMessage);
        switch (order.longShort) 
        {
        case LONG_:
            if (order.openClose == CLOSE)
            {
                instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal;
      //          LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
      //                  << "]张总卖持仓, 当前总卖持仓[" << instrument.totalShortPosition
      //                  << "],当前可平总卖持仓[" << instrument.totalClosableShortPosition
						//<< "],当前可平总己方卖持仓[" << instrument.totalClosableSelfShortPosition << "]");
            }
            else if (order.openClose == CLOSE_TODAY) 
            {
                instrument.totalClosableShortPosition += order.volumeOriginalTotal;
                instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal;
      //          LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
      //                  << "]张总卖持仓, 当前总卖持仓[" << instrument.totalShortPosition
      //                  << "],当前可平总卖持仓[" << instrument.totalClosableShortPosition
						//<< "],当前可平总己方卖持仓[" << instrument.totalClosableSelfShortPosition << "]");
                instrument.todayClosableShortPosition += order.volumeOriginalTotal;
                //LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
                //        << "]张今日卖持仓, 当前今日卖持仓[" << instrument.todayShortPosition
                //        << "],当前可平今日卖持仓[" << instrument.todayClosableShortPosition << "]");
            }
            break;
        case SHORT_:
            if (order.openClose == CLOSE) 
            {
                instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal;
      //          LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
      //                  << "]张总买持仓, 当前总买持仓[" << instrument.totalLongPosition
      //                  << "],当前可平总买持仓[" << instrument.totalClosableLongPosition
						//<< "],当前可平总己方买持仓[" << instrument.totalClosableSelfLongPosition << "]");
            }
            else if (order.openClose == CLOSE_TODAY) 
            {
                instrument.totalClosableLongPosition += order.volumeOriginalTotal;
                instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal;
      //          LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
      //                  << "]张总买持仓, 当前总买持仓[" << instrument.totalLongPosition
      //                  << "],当前可平总买持仓[" << instrument.totalClosableLongPosition
						//<< "],当前可平总己方买持仓[" << instrument.totalClosableSelfLongPosition << "]");
                instrument.todayClosableLongPosition += order.volumeOriginalTotal;
                //LOG4CPLUS_DEBUG(_logger, instrument.instrumentId << "委托报废, 释放[" << order.volumeOriginalTotal 
                //        << "]张今日买持仓, 当前今日买持仓[" << instrument.todayLongPosition
                //        << "],当前可平今日买持仓[" << instrument.todayClosableLongPosition << "]");
            }
            break;
        default:
            break;
        }
        LOG4CPLUS_INFO(_logger, "Order报废:" << order);
        if(order.sourceId == SOURCE_MMSYSTEM ||order.sourceId == SOURCE_AUTO_TRADING){
            ++instrument.retries[order.level]; 
		    if (instrument.retries[order.level] >= instrument.maxRetries[order.level])
		    {
		        publishOrder(order);
		    }
        }else{
            publishOrder(order);
        }
        break;
    case PARTIAL_DELETED:
    case DELETED:
        order.orderStatus = orderResponse_.orderStatus;
		order.lastUpdateTime = orderResponse_.lastUpdateTime;
        switch (order.longShort)
        {
        case LONG_:
            if (order.openClose == CLOSE)
            {
                instrument.totalClosableShortPosition += order.volumeOriginalTotal - order.volumeTraded;
                instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal - order.volumeTraded;
     //           LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded
					//<< "]张总卖持仓, 当前总卖持仓[" << instrument.totalShortPosition
					//<< "],当前可平总卖持仓[" << instrument.totalClosableShortPosition
					//<< "],当前可平总己方卖持仓[" << instrument.totalClosableSelfShortPosition << "]");
            }
            else if (order.openClose == CLOSE_TODAY) 
            {
                instrument.totalClosableShortPosition += order.volumeOriginalTotal - order.volumeTraded;
                instrument.totalClosableSelfShortPosition += order.volumeOriginalTotal - order.volumeTraded;
     //           LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded
					//<< "]张总卖持仓, 当前总卖持仓[" << instrument.totalShortPosition
					//<< "],当前可平总卖持仓[" << instrument.totalClosableShortPosition
					//<< "],当前可平总己方卖持仓[" << instrument.totalClosableSelfShortPosition << "]");
                instrument.todayClosableShortPosition += order.volumeOriginalTotal - order.volumeTraded;
                //LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded
                //        << "]张今日卖持仓, 当前今日卖持仓[" << instrument.todayShortPosition 
                //        << "],当前可平今日卖持仓[" << instrument.todayClosableShortPosition << "]");
            }
            break;
        case SHORT_:
            if (order.openClose == CLOSE) 
            {
                instrument.totalClosableLongPosition += order.volumeOriginalTotal - order.volumeTraded;
                instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal - order.volumeTraded;
      //          LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded 
      //                  << "]张总买持仓, 当前总买持仓[" << instrument.totalLongPosition
      //                  << "],当前可平总买持仓[" << instrument.totalClosableLongPosition
						//<< "],当前可平总己方买持仓[" << instrument.totalClosableSelfLongPosition << "]");
            }
            else if (order.openClose == CLOSE_TODAY) 
            {
                instrument.totalClosableLongPosition += order.volumeOriginalTotal - order.volumeTraded;
                instrument.totalClosableSelfLongPosition += order.volumeOriginalTotal - order.volumeTraded;
      //          LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded 
      //                  << "]张总买持仓, 当前总买持仓[" << instrument.totalLongPosition
      //                  << "],当前可平总买持仓[" << instrument.totalClosableLongPosition
						//<< "],当前可平总己方买持仓[" << instrument.totalClosableSelfLongPosition << "]");
                instrument.todayClosableLongPosition += order.volumeOriginalTotal - order.volumeTraded;
                //LOG4CPLUS_DEBUG(_logger, "委托撤单, 释放[" << order.volumeOriginalTotal << " - " << order.volumeTraded
                //        << "]张今日买持仓, 当前今日买持仓[" << instrument.todayLongPosition
                //        << "],当前可平今日买持仓[" << instrument.todayClosableLongPosition << "]");
            }
            break;
        default:
            break;
        }
        LOG4CPLUS_INFO(_logger, "Order已撤:" << order);
        break;
    case FILLED:
        order.orderStatus = orderResponse_.orderStatus;
		order.lastTradedTime = orderResponse_.lastTradedTime;
        LOG4CPLUS_INFO(_logger, "Order已成:" << order);
        break;
    case PARTIAL_FILLED:
    case EXCHANGE_ORDER:
        if (order.orderStatus == PENDING_DELETE)
        {
            LOG4CPLUS_INFO(_logger, "Order已报：状态被忽略因为PendingDelete...");
            break;
        }
        order.orderStatus = orderResponse_.orderStatus;
		order.lastUpdateTime = orderResponse_.lastUpdateTime;
		order.lastTradedTime = orderResponse_.lastTradedTime;
        LOG4CPLUS_INFO(_logger, "Order已报:" << orderResponse_);
        // 撤单可平数量更新，放在OrderFeed中进行
        break;  
    default:
        LOG4CPLUS_ERROR(_logger, "无法处理的Order状态！" << orderResponse_);
        break;
    }
    // TODO 更新Quote
    if (!isInternalFeed_ && order.correlatedQuoteId != UNINITIALIZED_UINT64T)
    {
        if (_quotesMap.find(order.correlatedQuoteId) == _quotesMap.end())
        {
            LOG4CPLUS_FATAL(_logger, "Order对应的Quote不存在");
            exit(1);
        }
        Quote quote;
        strcpy(quote.quoteId, _quotesMap[quote.internalQuoteId].quoteId);
        quote.instrumentId = order.instrumentId;
        quote.internalQuoteId = order.correlatedQuoteId;
        quote.level = order.level;
        switch(order.orderStatus)
        {
            case FILLED:
                quote.quoteStatus = EXCHANGE_ORDER;
                break;
            default:
                quote.quoteStatus = order.orderStatus;
                break;
        }
        if (order.longShort == LONG_)
        {
            quote.bidInternalOrderId = order.internalOrderId;
            strcpy(quote.bidOrderId, order.orderId);
            quote.bidVolumeTotal = order.volumeTotal;
            quote.bidVolumeTraded = order.volumeTraded;
            quote.bidOrderStatus = order.orderStatus;
        }
        else if (order.longShort == SHORT_)
        {
            quote.askInternalOrderId = order.internalOrderId;
            strcpy(quote.askOrderId, order.orderId);
            quote.askVolumeTotal = order.volumeTotal;
            quote.askVolumeTraded = order.volumeTraded;
            quote.askOrderStatus = order.orderStatus;
        }
		//LOG4CPLUS_INFO(_logger, "开始处理衍生Quote回报：" << quote);
        doQuoteFeed(quote, true);
    }

    for (size_t i = 0; i < _orderListenerSize; ++i)
    {
        IOrderListener* pOrderListener = _pOrderListeners[i];
        if (pOrderListener)
            pOrderListener->onOrder(order);
    }
    
    if (order.sourceId == SOURCE_MANUAL)
    {   
        return;
    }

    if (order.sourceId != SOURCE_MMSYSTEM)
    {
        LOG4CPLUS_FATAL(_logger, "Order回报[" << orderResponse_ << "]不是做市单.");
        //return;
        exit(1);
    }
    int level = order.level;
    int newId = order.internalOrderId;
    int oldId = order.longShort == LONG_ ? instrument.bidInternalId[level] : instrument.askInternalId[level];

    if ((level < 0 || level >= MAX_LEVEL))
    {
        LOG4CPLUS_FATAL(_logger, "委托[" << orderResponse_ << "]是做市单但level[" << level << "]超出范围[0," << MAX_LEVEL - 1 << "]");
        exit(1);
    }
    if (newId > oldId)
    {
        // 发单时instrument的internalOrderId会更新到最新，所以不可能出现这样的情况，
        // 若出现就说明什么地方将instrument.internalOrderId又置回了原来的旧的值，所以是严重的错误
        LOG4CPLUS_FATAL(_logger, "回报[" << orderResponse_ << "]中OrderId(" << newId << ")新于合约缓存OrderId(" << oldId << ")！");
        exit(1);//return;
    }
    else if (newId == oldId)
    {
        if (order.longShort == LONG_)
        {
            strcpy(instrument.bidSideOrderId[level], order.orderId);
            instrument.bidVolume[level] = order.volumeTotal;
            instrument.bidSideStatus[level] = order.orderStatus;
            if (order.volumeTotal != instrument.bidVolume[level]
                    || order.orderPrice != instrument.bidOrderPrice[level]
                    || strcmp(order.orderId, instrument.bidSideOrderId[level])
                    || order.volumeOriginalTotal != instrument.bidQuantity[level])
            {
                LOG4CPLUS_FATAL(_logger, "orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
                        << "[" << order.volumeTotal << "] vs [" << instrument.bidVolume[level] << "]"
                        << "[" << order.orderPrice << "] vs [" << instrument.bidOrderPrice[level] << "]"
                        << "[" << order.orderId << "] vs [" << instrument.bidSideOrderId[level] << "]"
                        << "[" << order.volumeOriginalTotal << "] vs [" << instrument.bidQuantity[level] << "]");
                exit(1);//return;
            }
        }
        else
        {
            strcpy(instrument.askSideOrderId[level], order.orderId);
            instrument.askVolume[level] = order.volumeTotal;
            instrument.askSideStatus[level] = order.orderStatus;
            if (order.volumeTotal != instrument.askVolume[level]
                    || order.orderPrice != instrument.askOrderPrice[level]
                    || strcmp(order.orderId, instrument.askSideOrderId[level])
                    || order.volumeOriginalTotal != instrument.askQuantity[level])
            {
                LOG4CPLUS_FATAL(_logger, "orderMap中Order[" << order << "]与instrument[" << toString(instrument) << "]中信息不匹配！"
                        << "[" << order.volumeTotal << "] vs [" << instrument.askVolume[level] << "]"
                        << "[" << order.orderPrice << "] vs [" << instrument.askOrderPrice[level] << "]"
                        << "[" << order.orderId << "] vs [" << instrument.askSideOrderId[level] << "]"
                        << "[" << order.volumeOriginalTotal << "] vs [" << instrument.askQuantity[level] << "]");
                exit(1);//return;
            }
        }

        // 以下Sanity check
        // order中信息应与orderResponse中信息基本一致；
        // newId=oldId时order中信息应与Instrument中信息完全一致
    }
    else
    {
        LOG4CPLUS_INFO(_logger, "Order回报的internalOrderId(" << newId 
                << "小于Instrument(" << instrument.instrumentId << ")第(" << level << ")层中的internalOrderId(" << oldId << ")"
                << ", 忽略该回报...");
        return;
    }
}

void QuoteService::doQuoteFeed(Quote & quoteResponse_, bool isInternalFeed_)
{
    if (InstrumentManager::getInstance().isReady() == false)
    {
        // TODO SEND OUT
        LOG4CPLUS_ERROR(_logger, "委托处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
        exit(1);//return;
    }
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentIndex = hashInstrumentId(quoteResponse_.instrumentId);
    Instrument& instrument = instruments[instrumentIndex];
    // 关于internalOrderId及orderId何时为空：
    // 1. 正常的委托回报，internalOrderId为空，orderId不为空，此时可以根据_orderIdToInternalOrderIdMap找到internalOrderId，进而getMapKey
    // 2. 下单失败回报，internalOrderId不为空，quoteResponse_.orderId为-1，此时可以getMapKey，且_ordersMap[key].orderId=-1，故sanity check没问题
    // 3. 撤单失败回报，internalOrderId与orderId都不为空
    // 4. 无论saveOrder在哪做，下单后在根网给orderId之前（或主循环还未processSavingOrder前）交易所回报已回来
    //    此时internalOrderId为空且orderIdToInternalOrderIdMap无此orderId
    if (quoteResponse_.internalQuoteId == UNINITIALIZED_INT)
    {
        LOG4CPLUS_FATAL(_logger, "Quote回报没有internalQuoteId[" << quoteResponse_ << "]");
        exit(1);
    }
    uint64_t key = getMapKey(quoteResponse_);

    // 注意_ordersMap线程安全
    // 下面判断不可能是true
    if (_quotesMap.find(key) == _quotesMap.end())
    {
        // TODO SEND OUT
        LOG4CPLUS_FATAL(_logger, "Quote回报[" << quoteResponse_ << "]不在quote map中！");
        exit(1);//return;
    }
    Quote& quote = _quotesMap[key];
    //LOG4CPLUS_INFO(_logger, "找到原Quote: key=" << key << ", quote=[" << quote << "]");
	if (quoteResponse_.quoteStatus == ERROR_STATUS)
	{
		if (quote.quoteStatus == PENDING_DELETE)
		{
			quoteResponse_.quoteStatus = DELETE_FAILED;
		}
		else if (quote.quoteStatus == PENDING_ADD)
		{
			quoteResponse_.quoteStatus = INSERT_FAILED;
		}
		else
		{
			LOG4CPLUS_INFO(_logger, "状态为ErrorStatus的QuoteResponse回报的原Quote不是pending状态, quote[" << quote << "], quoteResponse[" << quoteResponse_ << "]");
			return;
		}
	}
    if (quote.quoteStatus == INSERT_FAILED && quoteResponse_.quoteStatus != INSERT_FAILED) 
    {
        LOG4CPLUS_FATAL(_logger, "状态为InsertFailed的Quote单收到非InsertFailed回报...");
        exit(1);
    }
    switch(quote.quoteStatus)
    {
        case FILLED:
        case INSERT_FAILED:
            LOG4CPLUS_INFO(_logger, "Quote已终结,不再处理新的回报。Quote[" << quote << "]");
            return;
		case DELETED:
			if (quoteResponse_.quoteStatus != DELETED)
			{
				LOG4CPLUS_INFO(_logger, "Quote已终结,不再处理新的回报。Quote[" << quote << "]");
				return;
			}
        default:
            break;
    }
    // 在所有本地有记录的quote中找到了对应的quote，对于CTP来说,由于非本次登录session的回报已经被过滤掉，所以internalId和交易所quote是一一对应的
    // 在找到本地Quote之后需要更新三个部分：1.Quote和衍生Order的交易所报单号 2. 剩余挂单数量 3.Quote和衍生Order的状态
    // 更新quote(order)Id, 如果是非交易所回报，则quoteId<=0，如果是交易所回报，则quoteId需要通过quoteResponse保持一致，故每次都更新
    if (quoteResponse_.quoteId[0] != '\0')
    {
        strcpy(quote.quoteId, quoteResponse_.quoteId);
    }
    if (quoteResponse_.bidOrderId[0] != '\0')
    {
        strcpy(quote.bidOrderId, quoteResponse_.bidOrderId);
    }
    if (quoteResponse_.askOrderId[0] != '\0')
    {
        strcpy(quote.askOrderId, quoteResponse_.askOrderId);
    }

	if (instrument.platformId == ESUNNY)
	{
        if(quoteResponse_.sourceId == SOURCE_MMSYSTEM || quoteResponse_.sourceId == SOURCE_AUTO_TRADING)
        {
            if (quoteResponse_.internalQuoteId == instrument.internalQuoteId[quote.level])
		    {
			    LOG4CPLUS_INFO(_logger, "开始更新Quote[" << quoteResponse_ << "]的quoteId！");

			    strcpy(instrument.quoteId[quote.level], quoteResponse_.quoteId);
			    strcpy(instrument.bidSideOrderId[quote.level], quoteResponse_.bidOrderId);
			    strcpy(instrument.askSideOrderId[quote.level], quoteResponse_.askOrderId);
            }
        }
		if (quoteResponse_.quoteId[0] != '\0') _quoteIdToInternalQuoteIdMap[quote.quoteId] = key;
		if (quoteResponse_.bidOrderId[0] != '\0') _bidOrderIdToInternalOrderIdMap[quote.bidOrderId] = quote.bidInternalOrderId;
		if (quoteResponse_.askOrderId[0] != '\0') _askOrderIdToInternalOrderIdMap[quote.askOrderId] = quote.askInternalOrderId;
		
	}

    // 更新剩余数量,如果当前回报的剩余数量少于现有的本地数量,那么当前回报更新，所以以回报和本地记录中剩余数量更少的为准
    // 这里依赖于bid(ask)VolumeTotal的未初始化小于0，否则则有错误
    if (quoteResponse_.bidVolumeTotal >= 0 && quote.bidVolumeTotal > quoteResponse_.bidVolumeTotal)
    {
        quote.bidVolumeTotal = quoteResponse_.bidVolumeTotal;
    }
    if (quoteResponse_.bidVolumeTraded >= 0 && quote.bidVolumeTraded < quoteResponse_.bidVolumeTraded)
    {
        quote.bidVolumeTraded = quoteResponse_.bidVolumeTraded;
    }
    if (quoteResponse_.askVolumeTotal >= 0 && quote.askVolumeTotal > quoteResponse_.askVolumeTotal)
    {
        quote.askVolumeTotal = quoteResponse_.askVolumeTotal;
    }
    if (quoteResponse_.askVolumeTraded >= 0 && quote.askVolumeTraded < quoteResponse_.askVolumeTraded)
    {
        quote.askVolumeTraded = quoteResponse_.askVolumeTraded;
    }

    // 更新quoteStatus
    if (quote.bidVolumeOriginalTotal == 0)
    {
        quote.bidOrderStatus = READY;
    }
    else if (quote.bidVolumeTraded == quote.bidVolumeOriginalTotal)
    {
        quote.bidOrderStatus = FILLED;
    }
    else if (quote.bidVolumeTotal == 0)
    {
        quote.bidOrderStatus = DELETED;
    }

    if (quote.askVolumeOriginalTotal == 0)
    {
        quote.askOrderStatus = READY;
    }
    else if (quote.askVolumeTraded == quote.askVolumeOriginalTotal)
    {
        quote.askOrderStatus = FILLED;
    }
    else if (quote.askVolumeTotal == 0)
    {
        quote.askOrderStatus = DELETED;
    }

    if (quote.bidOrderStatus == READY && quote.askOrderStatus == READY)
    {
        quote.quoteStatus = READY;
    }
    else if ((quote.askOrderStatus == READY || quote.askOrderStatus == FILLED) && (quote.bidOrderStatus == READY || quote.bidOrderStatus == FILLED))
    {
        quote.quoteStatus = FILLED;
        if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = FILLED;
        if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = FILLED;
        LOG4CPLUS_INFO(_logger, "Quote两腿已经全部成交[" << quote << "]" << "置状态为已成");
    }
    else if (quote.askOrderStatus == DELETED || quote.bidOrderStatus == DELETED)
    {
		//LOG4CPLUS_INFO(_logger, "撤单数加1：原quote状态=" << quote.quoteStatus);
		instrument.totalCancelCount += 1;

        quote.quoteStatus = DELETED;
        if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = DELETED;
        if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = DELETED;
        LOG4CPLUS_INFO(_logger, "Quote其中一腿已撤单[" << quote << "]" << "置状态为已撤");
    }
    else
    {
        switch (quoteResponse_.quoteStatus)
        {
        case INSERT_FAILED:
			// 这里隐含的假设是如果INSERT_FAILED，那么下单一定失败，如果后续还有委托回报，则发生严重错误
			quote.quoteStatus = INSERT_FAILED;
			if (!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = INSERT_FAILED;
			if (!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = INSERT_FAILED;
			STRCPY(quote.errorMessage, quoteResponse_.errorMessage);
			LOG4CPLUS_INFO(_logger, "Quote报废[" << quote);
            break;  
            // 撤单失败
            // 撤单只有在中间状态（即部成或已报状态）时才会发出（虽然发出后可能单子就成了终结状态）
            // 故失败后可根据成交情况来修该orderStatus
            // 这里分正常撤废（即单子已终结再撤）与出错撤废（即某地方出错了）
        case DELETE_FAILED:
            LOG4CPLUS_INFO(_logger, "开始处理撤废回报[" << quoteResponse_ << "]……");
            if (quote.quoteStatus == PENDING_ADD)
            {
                LOG4CPLUS_FATAL(_logger, "PendingAdd的单子收到DeleteFailed的回报...");
                exit(1);
            }
            if (quote.bidVolumeTraded == quote.bidVolumeOriginalTotal && quote.askVolumeTraded == quote.askVolumeOriginalTotal)
            {
                quote.quoteStatus = FILLED;
                quote.bidOrderStatus = FILLED;
                quote.askOrderStatus = FILLED;
                LOG4CPLUS_INFO(_logger, "Quote撤废[" << quote << "]置状态为已成...");
            }
            else if (quote.bidVolumeTotal == 0 && quote.askVolumeTotal == 0)
            {
                quote.quoteStatus = DELETED;
                quote.bidOrderStatus = DELETED;
                quote.askOrderStatus = DELETED;
                LOG4CPLUS_INFO(_logger, "Quote撤废[" << quote << "]置状态为已撤...");
            }
            else
            {
                quote.quoteStatus = EXCHANGE_ORDER;
                if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = EXCHANGE_ORDER;
                if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = EXCHANGE_ORDER;
                LOG4CPLUS_INFO(_logger, "Quote撤废[" << quote << "]置状态为已报...");
            }
            break;
        case PARTIAL_FILLED:
        case EXCHANGE_ORDER:
            if (quote.quoteStatus == PENDING_DELETE)
            {
                LOG4CPLUS_INFO(_logger, "Quote已报：状态被忽略因为PendingDelete...");
                break;
            }
			if (quote.quoteStatus == QuoteStatus::PENDING_ADD)
			{
				//LOG4CPLUS_INFO(_logger, "报单数加2：原quote状态=" << quote.quoteStatus);
				instrument.totalSendCount += 2;
				instrument.selfOrderSentVolume += quote.bidVolumeOriginalTotal + quote.askVolumeOriginalTotal;
			}
            quote.prevInternalQuoteId = -1;
            quote.quoteStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = quoteResponse_.quoteStatus;
			quote.insertTime = quoteResponse_.insertTime;
            LOG4CPLUS_INFO(_logger,  "Quote已报:" << quote);
            break;
        case DELETED:
			if (quote.quoteStatus == QuoteStatus::PENDING_ADD)
			{
				//LOG4CPLUS_INFO(_logger, "报单数加2：原quote状态=" << quote.quoteStatus);
				instrument.totalSendCount += 2;
				instrument.selfOrderSentVolume += quote.bidVolumeOriginalTotal + quote.askVolumeOriginalTotal;
			}
			else
			{
				//LOG4CPLUS_INFO(_logger, "撤单数加1：原quote状态=" << quote.quoteStatus);
				instrument.totalCancelCount += 1;
			}
            quote.quoteStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = quoteResponse_.quoteStatus;
			quote.cancelTime = quoteResponse_.cancelTime;
			LOG4CPLUS_INFO(_logger,  "Quote已撤:" << quote);
            break;
        case FILLED:
			if (quote.quoteStatus == QuoteStatus::PENDING_ADD)
			{
				//LOG4CPLUS_INFO(_logger, "报单数加2：原quote状态=" << quote.quoteStatus);
				instrument.totalSendCount += 2;
				instrument.selfOrderSentVolume += quote.bidVolumeOriginalTotal + quote.askVolumeOriginalTotal;
			}
            quote.prevInternalQuoteId = -1;
            quote.quoteStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.bidOrderStatus)) quote.bidOrderStatus = quoteResponse_.quoteStatus;
            if(!isFinalStatus(quote.askOrderStatus)) quote.askOrderStatus = quoteResponse_.quoteStatus;
			quote.lastTradedTime = quoteResponse_.lastTradedTime;
            LOG4CPLUS_INFO(_logger,  "Quote已成:" << quote);
            // 撤单可平数量更新，放在OrderFeed中进行
            break;  
        default:
            LOG4CPLUS_ERROR(_logger, "无法识别的Quote状态！" << quoteResponse_);
            break;
        }
    }
    //if (quote.platformId == ROOTNET) RootnetService::getInstance().enqueuePriceTableUpdate(quote);
    
    if (!isInternalFeed_ && (quote.quoteStatus == INSERT_FAILED || quote.platformId == ESUNNY))
    {
        auto orderPair = getDerivedOrders(quote);
        //LOG4CPLUS_INFO(_logger, "开始处理衍生委托回报：" << orderPair.first);
        doOrderFeed(orderPair.first, true);
        //LOG4CPLUS_INFO(_logger, "开始处理衍生委托回报：" << orderPair.second);
        doOrderFeed(orderPair.second, true);
    }
    for (size_t i = 0; i < _quoteListenerSize; ++i)
    {
        IQuoteListener* pQuoteListener = _pQuoteListeners[i];
        if (pQuoteListener)
            pQuoteListener->onQuote(quote);
    }
    
    if (quote.sourceId != SOURCE_MMSYSTEM && quote.sourceId != SOURCE_AUTO_TRADING )
    {
        if(quote.sourceId == SOURCE_MANUAL){
            publishQuote(quote);
            return;
        }else{
            LOG4CPLUS_FATAL(_logger, "Quote回报[" << quoteResponse_ << "]不是做市单.");
            //return;
            exit(1);
        }
    }

    int level = quote.level;
    int newId = quote.internalQuoteId;
    int oldId = instrument.internalQuoteId[level];
    if ((level < 0 || level >= MAX_LEVEL))
    {
        instrument.errorId[level] = ERROR_ID_ORDER_FEED_SANITY_CHECK_FAILED;
        LOG4CPLUS_FATAL(_logger, "委托[" << quoteResponse_ << "]是做市单但level[" << level << "]超出范围[0," << MAX_LEVEL - 1 << "]");
        exit(1);
    }
    if (newId > oldId)
    {
        // 发单时instrument的internalQuoteId会更新到最新，所以不可能出现这样的情况，
        // 若出现就说明什么地方将instrument.internalQuoteId又置回了原来的旧的值，所以是严重的错误
        LOG4CPLUS_FATAL(_logger, "回报[" << quoteResponse_ << "]中QuoteId(" << newId << ")新于合约缓存QuoteId(" << oldId << ")！");
        exit(1);//return;
    }
    else if (newId == oldId)
    {
        switch(quote.quoteStatus)
        {
        case INSERT_FAILED:
        case DELETED:
            if (quote.prevInternalQuoteId != -1)
            {
                auto const& oldQuote = _quotesMap[quote.prevInternalQuoteId];
                instrument.bidSideStatus[level] = oldQuote.bidOrderStatus;
                instrument.askSideStatus[level] = oldQuote.askOrderStatus;
                instrument.quoteStatus[level] = oldQuote.quoteStatus;
                instrument.bidQuantity[level] = oldQuote.bidVolumeOriginalTotal;
                instrument.askQuantity[level] = oldQuote.askVolumeOriginalTotal;
                instrument.bidVolume[level] = oldQuote.bidVolumeTotal;
                instrument.askVolume[level] = oldQuote.askVolumeTotal;
                instrument.bidOrderPrice[level] = oldQuote.bidOrderPrice;
                instrument.askOrderPrice[level] = oldQuote.askOrderPrice;
                instrument.bidInternalId[level] = oldQuote.bidInternalOrderId;
                instrument.askInternalId[level] = oldQuote.askInternalOrderId;
                instrument.internalQuoteId[level] = oldQuote.internalQuoteId;
				STRCPY(instrument.bidSideOrderId[level], oldQuote.bidOrderId);
				STRCPY(instrument.askSideOrderId[level], oldQuote.askOrderId);
				STRCPY(instrument.quoteId[level], oldQuote.quoteId);
            }
            else
            {
                STRCPY(instrument.quoteId[level], quote.quoteId);
                instrument.quoteStatus[level] = quote.quoteStatus;
                instrument.bidSideStatus[level] = quote.bidOrderStatus;
                instrument.askSideStatus[level] = quote.askOrderStatus;
            }
            break;
        default:
            STRCPY(instrument.quoteId[level], quote.quoteId);
            instrument.quoteStatus[level] = quote.quoteStatus;
            instrument.bidSideStatus[level] = quote.bidOrderStatus;
            instrument.askSideStatus[level] = quote.askOrderStatus;
            break;
        }
    }
    else
    {
        LOG4CPLUS_INFO(_logger, "Quote回报的internalQuoteId(" << quote.internalQuoteId 
                << "小于Instrument(" << instrument.instrumentId << ")第(" << level << ")层中的internalQuoteId(" << instrument.internalQuoteId[level] << ")"
                << ", 忽略该回报...");
        return;
    }
}

// 以下函数仅可在主线程调用，否则线程不安全
void QuoteService::doTradeFeed(Trade & trade_, bool isInternalId_)
{
    // 1. Sanity check
    // 2. 找到原委托，补portfolio,strategy,source等信息
    // 3. Update long/askSideTraded和totalLong/ShortPosition
    // 4. 通知RiskService更新Risk
    // 5. Persist to DB
    // 6. publish
    // 7. 调用ITradeListener注册的回调

    // 此段代码须与doOrderFeed中保持一致
    if (InstrumentManager::getInstance().isReady() == false)
    {
        // TODO SEND OUT
        LOG4CPLUS_ERROR(_logger, "成交处理中止！合约列表正重新初始化，预计后续状态将不可控，建议重启服务器！");
        exit(1);//return;
    }
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    Instrument& instrument = instruments[hashInstrumentId(trade_.instrumentId)];
    // 关于internalOrderId及orderId何时为空：
    // 1. 正常的委托回报，internalOrderId为空，orderId不为空，此时可以根据_orderIdToInternalOrderIdMap找到internalOrderId，进而getMapKey
    // 2. 下单失败回报，internalOrderId不为空，trade_.orderId为-1，此时可以getMapKey，且_ordersMap[key].orderId=-1，故sanity check没问题
    // 3. 撤单失败回报，internalOrderId与orderId都不为空
    // 4. 无论saveOrder在哪做，下单后在根网给orderId之前（或主循环还未processSavingOrder前）交易所回报已回来
    //    此时internalOrderId为空且orderIdToInternalOrderIdMap无此orderId
    switch(trade_.longShort)
    {
    case LONG_:
        if (trade_.internalOrderId == UNINITIALIZED_INT) 
        {
            auto it = _bidOrderIdToInternalOrderIdMap.find(trade_.orderId);
            if (it == _bidOrderIdToInternalOrderIdMap.end())
            {
                if (isConsistentWithCurrentOrder(trade_))
                {
                    _danglingTrades.push_back(trade_);
                    LOG4CPLUS_INFO(_logger, "Push trade back to dangling trades:" << trade_);
                }
                else
                {
                    LOG4CPLUS_WARN(_logger, "trade找不到internalOrderId[" << trade_ << "]");
                }
                return;
            }
            trade_.internalOrderId = it->second;
        }
        break;
    case SHORT_:
        if (trade_.internalOrderId == UNINITIALIZED_INT) 
        {
            auto it = _askOrderIdToInternalOrderIdMap.find(trade_.orderId);
            if (it == _askOrderIdToInternalOrderIdMap.end())
            {
                if (isConsistentWithCurrentOrder(trade_))
                {
                    _danglingTrades.push_back(trade_);
                    LOG4CPLUS_INFO(_logger, "Push trade back to dangling trades:" << trade_);
                }
                else
                {
                    LOG4CPLUS_WARN(_logger, "trade找不到internalOrderId[" << trade_ << "]");
                }
                return;
            }
            trade_.internalOrderId = it->second;
        }
        break;
    default:
        LOG4CPLUS_ERROR(_logger, "Trade discarded due to no long short[" << trade_ << "]");
        return;
    }
    uint64_t key = getMapKey(trade_);
    // 注意_ordersMap线程安全
    // 下面判断不可能是true
    switch(trade_.longShort)
    {
    case LONG_:
    case SHORT_:
        break;
    default:
        assert(false);
        break;
    }
    auto& ordersMap = trade_.longShort == LONG_ ? _bidOrdersMap : _askOrdersMap;
    if (ordersMap.find(key) == ordersMap.end())
    {
        // TODO SEND OUT
        LOG4CPLUS_FATAL(_logger, "FATAL ERROR! 成交回报[" << trade_ << "]不在order map中! key=" << key);
        //exit(1);
        return;
    }
    Order& order = ordersMap[key];
    int level = order.level;
    bool isMM = (order.sourceId == SOURCE_MMSYSTEM || order.sourceId == SOURCE_AUTO_TRADING);
    trade_.portfolioId = order.portfolioId;
    trade_.strategyId = order.strategyId;
    trade_.openClose = order.openClose;
    trade_.tradedBasePrice = order.basePrice + (trade_.tradedPrice - order.orderPrice) / ((double)instrument.skewCashDelta / DOUBLE_MULTIPLIER);
    trade_.delta = OptionPricingUtility::getDelta(instrument);
	strcpy(trade_.comments, order.comments);
    if (!isMM)
    {
        LOG4CPLUS_FATAL(_logger, "成交不是做市单[" << trade_ << "]");
    }
    LOG4CPLUS_INFO(_logger, "AT/自动单[" << trade_ << "]原委托找到！是" << instrument.instrumentId << "的第" << level << "层单！现开始更新持仓！");
    if (isMM)
        doPostTradeJobs(instrument, trade_, level);
    else
        doPostTradeJobs(instrument, trade_);
}

void QuoteService::doQuoteRequest(QuoteRequest const& quoteRequest_)
{
    auto instrumentIndex = hashInstrumentId(quoteRequest_.instrumentId);
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
    {
        LOG4CPLUS_WARN(_logger, "Unknown instrument in quoteRequest:" << quoteRequest_.instrumentId);
        return;
    }
    auto& instrument = instruments[instrumentIndex];
	if (instrument.isResponding)
	{
		instrument.quoteResponseStatus = QuoteResponseStatus::StrategicWaitForMarketPrice;
		auto nowTime = chrono::steady_clock::now();
		instrument.responseWaitExpiryTime = nowTime + instrument.maxResponseDelaySec;
		instrument.responseLatestStartTime = nowTime + static_cast<std::chrono::seconds>(20);
		LOG4CPLUS_INFO(_logger, "Instrument to quoteRequest:" << quoteRequest_.instrumentId << ", quoteRequestId:" << quoteRequest_.quoteRequestId);
		strcpy(instrument.quoteRequestId, quoteRequest_.quoteRequestId);
	}
	for (size_t i = 0; i < _quoteRequestListenerSize; ++i)
	{
		IQuoteRequestListener* pQuoteRequestListener = _pQuoteRequestListeners[i];
		if (pQuoteRequestListener)
			pQuoteRequestListener->onQuoteRequest(quoteRequest_);
	}
}

void QuoteService::doPostTradeJobs(Instrument& instrument_, Trade& trade_, int level_)
{
    bool success = false;
    int tries = 0;
    if (trade_.longShort == LONG_)
    {
		if (level_ >= 0 && level_ < MAX_LEVEL)
		{
			instrument_.bidSideTraded[level_] += trade_.volumeTraded;
			instrument_.bidSideTradedToClear[level_] += trade_.volumeTraded;
		}
        instrument_.netVolumeTraded += trade_.volumeTraded;
        if (trade_.openClose == OPEN)
        {
            instrument_.totalLongPosition += trade_.volumeTraded;
            instrument_.todayLongPosition += trade_.volumeTraded;

            instrument_.todayClosableLongPosition += trade_.volumeTraded;
            instrument_.totalClosableLongPosition += trade_.volumeTraded;
            instrument_.totalClosableSelfLongPosition += trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE || trade_.openClose == FORCE_CLOSE)
        {
            instrument_.totalShortPosition -= trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE_TODAY)
        {
            instrument_.todayShortPosition -= trade_.volumeTraded;
            instrument_.totalShortPosition -= trade_.volumeTraded;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "成交没有开平信息. Trade:" << toString(trade_));
        }
        while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
        {
            success = RiskService::getInstance().updatePosition(trade_.volumeTraded, 0,
                trade_.tradedPrice, 0, trade_.portfolioId, hashInstrumentId(trade_.instrumentId),
                trade_.exchangeId);
        }
    }
    else
    {
		if (level_ >= 0 && level_ < MAX_LEVEL)
		{
			instrument_.askSideTraded[level_] += trade_.volumeTraded;
			instrument_.askSideTradedToClear[level_] += trade_.volumeTraded;
		}
        instrument_.netVolumeTraded -= trade_.volumeTraded;
        if (trade_.openClose == OPEN)
        {
            instrument_.totalShortPosition += trade_.volumeTraded;
            instrument_.todayShortPosition += trade_.volumeTraded;

            instrument_.todayClosableShortPosition += trade_.volumeTraded;
            instrument_.totalClosableShortPosition += trade_.volumeTraded;
            instrument_.totalClosableSelfShortPosition += trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE || trade_.openClose == FORCE_CLOSE)
        {
            instrument_.totalLongPosition -= trade_.volumeTraded;
        }
        else if (trade_.openClose == CLOSE_TODAY)
        {
            instrument_.todayLongPosition -= trade_.volumeTraded;
            instrument_.totalLongPosition -= trade_.volumeTraded;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "成交没有开平信息. Trade:" << toString(trade_));
        }
        while (!success && tries++ <= MAX_ENQUEUE_RETRIES)
        {
            success = RiskService::getInstance().updatePosition(0, trade_.volumeTraded, 0,
                trade_.tradedPrice, trade_.portfolioId, hashInstrumentId(trade_.instrumentId),
                trade_.exchangeId);
        }
    }
    if (success)
    {
        LOG4CPLUS_INFO(_logger, "成交" << trade_ << "已enqueue，等Risk Service处理！");
    }
    else
    {
        //TODO: SEND OUT
        LOG4CPLUS_ERROR(_logger, "成交" << trade_ << "enqueue失败！");
    }
    for (size_t i = 0; i < _tradeListenerSize; ++i)
    {
        ITradeListener* pTradeListener = _pTradeListeners[i];
        if (pTradeListener)
            pTradeListener->onTrade(trade_);
    }
}

void QuoteService::waitForShutdown()
{
    if (_quoteThread.joinable()) _quoteThread.join();
    while (_isUp == true) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

void QuoteService::shutdown()
{
    if (_isUp == false)
    {
        LOG4CPLUS_INFO(_logger, "Quote Service已关闭！");
        return;
    }
    string msg = "Quote Service准备关机！";
    std::cerr << msg << std::endl;
    LOG4CPLUS_INFO(_logger, msg);
	stop();
    if (deleteAll() == false)
    {
        LOG4CPLUS_ERROR(_logger, "无法关闭Quote Service，因为撤单失败！");
        return;
    }
	stop();
    // 10秒钟等撤单回报
    std::this_thread::sleep_for(std::chrono::seconds(10));
    while (true)
    {
        Trade trade;
        bool flag = _tradeQueue.try_dequeue(trade);
        if (flag == true)
        {
            try
            {
                doTradeFeed(trade);
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "处理成交[" << trade << "]时出错！");
            }
        }
        else
        {
            break;
        }
    }
    while (true)
    {
        Order order;
        bool flag = _orderResponseQueue.try_dequeue(order);
        if (flag == true)
        {
            try
            {
                doOrderFeed(order);
            }
            catch(...)
            {
                LOG4CPLUS_ERROR(_logger, "处理委托[" << order << "]时出错！");
            }
        }
        else
        {
            break;
        }
    }
    _isUp = false;
}

bool QuoteService::deleteAll()
{
	try
	{
		LOG4CPLUS_INFO(_logger, "开始全撤！");
		//if (stop())
		//{
		if (InstrumentManager::getInstance().isReady())
		{
			int size = InstrumentManager::getInstance().getInstrumentsSize();
			Instrument* instruments = InstrumentManager::getInstance().getInstruments();
			for (auto it = _quotesMap.begin(); it != _quotesMap.end(); it++)
			{
				switch (it->second.quoteStatus)
				{
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					break;
				default:
					continue;
				}
				int i = hashInstrumentId(it->second.instrumentId);
				if (i < 0 || i >= size)
				{
					LOG4CPLUS_ERROR(_logger, "程序停止撤单时出错，Quote的instrumentId未知[" << it->second << "]");
					continue;
				}
				IPlatformService* platformService = instruments[i].platformService;
				if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM)
				{
					// 不返回，继续撤！
					LOG4CPLUS_ERROR(_logger, "无法对" << instruments[i].instrumentId << "撤单，因为没有指定柜台！");
				}
				else
				{
					deleteQuote(it->second, platformService);
				}
			}
			return true;
		}
		else
		{
			LOG4CPLUS_ERROR(_logger, "全部撤单失败！因为Instrument Manager is not ready!");
			return false;
		}
		//}
		//else
		//{
		//    LOG4CPLUS_INFO(_logger, "全部撤单失败！因为无法停止下单主循环！");
		//}
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "全部撤单失败！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "全部撤单失败！");
	}
	return false;
}

void QuoteService::deleteAllManualQuotes()
{
	_urgencyDeleteFlag = true;
}

bool QuoteService::doDeleteAllManualQuotes()
{
    try
    {
        LOG4CPLUS_INFO(_logger, "开始全撤手动单！");
        if (InstrumentManager::getInstance().isReady())
        {
            int size = InstrumentManager::getInstance().getInstrumentsSize();
            Instrument* instruments = InstrumentManager::getInstance().getInstruments();
            for (auto it = _quotesMap.begin(); it != _quotesMap.end(); it++)
            {
				if (it->second.sourceId != SOURCE_MANUAL) continue;
				switch (it->second.quoteStatus)
				{
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
					break;
				default:
					continue;
				}
                int i = hashInstrumentId(it->second.instrumentId);
                if (i < 0 || i >= size)
                {
                    LOG4CPLUS_ERROR(_logger, "程序停止撤单时出错，Quote的instrumentId未知[" << it->second << "]" );
                    continue;
                }
                IPlatformService* platformService = instruments[i].platformService;
                if (platformService == nullptr || platformService->getPlatformId() == UNKNOWN_PLATFORM)
                {
                    // 不返回，继续撤！
                    LOG4CPLUS_ERROR(_logger, "无法对" << instruments[i].instrumentId << "撤单，因为没有指定柜台！");
                }
                else
                {
                    deleteQuote(it->second, platformService);
                }
            }
            return true;
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "全部撤单失败！因为Instrument Manager is not ready!");
            return false;
        }
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "全部撤单失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "全部撤单失败！");
    }
    return false;
}

bool QuoteService::start(bool restartIfRunning_)
{
    try
    {
        if (_isRunning && !restartIfRunning_) return true;
        if (stop())
        {
            _isRunning = true;
            _quoteThread = thread(&QuoteService::run, this);
            _messageProcessFlag = true;
            _messageFuture = async(launch::async, &QuoteService::doMessage, this);
            LOG4CPLUS_INFO(_logger, "下单主循环启动成功！");
            return true;
        }
        else
        {
            LOG4CPLUS_INFO(_logger, "下单主循环启动失败！因为无法停止之前的服务！");
        }
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环启动失败！");
    }
    return false;
}

bool QuoteService::stop()
{
    try
    {
        _isRunning = false;
        if (_quoteThread.joinable()) _quoteThread.join();
        LOG4CPLUS_INFO(_logger, "下单主循环停止成功！");
        return true;
    }
    catch(const exception &e)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "下单主循环停止失败！");
    }
    return false;
}

void QuoteService::deleteQuote(Quote & quote_, IPlatformService *platformService_)
{
	auto bidKey = getMapKey(quote_.bidInternalOrderId);
	auto askKey = getMapKey(quote_.askInternalOrderId);
	if (_bidOrdersMap.find(bidKey) == _bidOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuote找不到对应order: bidKey=" << bidKey << ", quote=[" << quote_ << "]");
		return;
	}
	if (_askOrdersMap.find(askKey) == _askOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuote找不到对应order: askKey=" << askKey << ", quote=[" << quote_ << "]");
		return;
	}

    Order& bidOrder = _bidOrdersMap[bidKey];
    Order& askOrder = _askOrdersMap[askKey];
    quote_.quoteStatus = PENDING_DELETE;
    switch(bidOrder.orderStatus)
    {
        case FILLED:
            break;
        default:
            bidOrder.orderStatus = PENDING_DELETE;
            break;
    }
    switch(askOrder.orderStatus)
    {
        case FILLED:
            break;
        default:
            askOrder.orderStatus = PENDING_DELETE;
            break;
    }
    LOG4CPLUS_DEBUG(_logger, "准备撤单[" << quote_ << "]……");
	platformService_->deleteQuote(quote_);
}

void QuoteService::sendQuoteByInstrument(Instrument & instrument_, int level_)
{
    Quote quote;
    int tick = (instrument_.minimumTick * instrument_.minTickMultiplier + 0.5);
    quote.quoteStatus = PENDING_ADD;

	auto strategy = instrument_.pStrategy[level_];
	if (!strategy)
	{
		instrument_.errorId[level_] = ERROR_ID_NO_STRATEGY;
		return;
	}

    if (!instrument_.suggestedBidPrice[level_] || !instrument_.suggestedAskPrice[level_])
    {
        instrument_.errorId[level_] = ERROR_ID_INVALID_PRICE;
        return;
    }

    if (isAuction(instrument_))
    {
        quote.bidVolumeOriginalTotal = 1;
        quote.askVolumeOriginalTotal = 1;
        quote.bidOrderPrice = max<int>(instrument_.lowerLimit, min<int>(instrument_.upperLimit - tick, *instrument_.suggestedBidPrice[level_]));
        quote.askOrderPrice = min<int>(instrument_.upperLimit, max<int>(instrument_.lowerLimit + tick, *instrument_.suggestedAskPrice[level_]));
        quote.bidOrderStatus = PENDING_ADD;
        quote.askOrderStatus = PENDING_ADD;
    }
    else
    {
        quote.bidOrderPrice = *instrument_.suggestedBidPrice[level_];
        quote.askOrderPrice = *instrument_.suggestedAskPrice[level_];
        if (quote.bidOrderPrice < instrument_.lowerLimit)
        {
			if (instrument_.exchangeId == ExchangeId::CZCE || instrument_.exchangeId == ExchangeId::SHFE) return;
            quote.bidVolumeOriginalTotal = 0;
            quote.bidOrderStatus = READY;
        }
        else
        {
            quote.bidVolumeOriginalTotal = instrument_.lots[level_];
            quote.bidOrderStatus = PENDING_ADD;
        }
        if (quote.askOrderPrice > instrument_.upperLimit)
        {
			if (instrument_.exchangeId == ExchangeId::CZCE || instrument_.exchangeId == ExchangeId::SHFE) return;
            quote.askVolumeOriginalTotal = 0;
            quote.askOrderStatus = READY;
        }
        else
        {
            quote.askVolumeOriginalTotal = instrument_.lots[level_];
            quote.askOrderStatus = PENDING_ADD;
        }
    }

	OpenClose ocBid;
	if (instrument_.exchangeId == SHFE)
	{
		if (quote.bidVolumeOriginalTotal > instrument_.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
		{
			ocBid = OPEN;
		}
		else if (quote.bidVolumeOriginalTotal <= instrument_.todayClosableShortPosition)
		{
			ocBid = CLOSE_TODAY;
		}
		else if (quote.bidVolumeOriginalTotal <= instrument_.totalClosableShortPosition - instrument_.todayClosableShortPosition)
		{
			ocBid = CLOSE;
		}
		else
		{
			ocBid = OPEN;
		}
	}
	else
	{
		ocBid = (quote.bidVolumeOriginalTotal <= instrument_.totalClosableShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
	}

    if (ocBid == CLOSE)
    {
        instrument_.totalClosableShortPosition -= quote.bidVolumeOriginalTotal;
        instrument_.totalClosableSelfShortPosition -= quote.bidVolumeOriginalTotal;
    }
    else if (ocBid == CLOSE_TODAY)
    {
        instrument_.totalClosableShortPosition -= quote.bidVolumeOriginalTotal;
        instrument_.todayClosableShortPosition -= quote.bidVolumeOriginalTotal;
		instrument_.totalClosableSelfShortPosition -= quote.bidVolumeOriginalTotal;
    }

	OpenClose ocAsk;
	if (instrument_.exchangeId == SHFE)
	{
		if (quote.askVolumeOriginalTotal > instrument_.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
		{
			ocAsk = OPEN;
		}
		else if (quote.askVolumeOriginalTotal <= instrument_.todayClosableLongPosition)
		{
			ocAsk = CLOSE_TODAY;
		}
		else if (quote.askVolumeOriginalTotal <= instrument_.totalClosableLongPosition - instrument_.todayClosableLongPosition)
		{
			ocAsk = CLOSE;
		}
		else
		{
			ocAsk = OPEN;
		}
	}
	else
	{
		ocAsk = (quote.askVolumeOriginalTotal <= instrument_.totalClosableLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
	}
	if (ocAsk == CLOSE)
    {
        instrument_.totalClosableLongPosition -= quote.askVolumeOriginalTotal;
        instrument_.totalClosableSelfLongPosition -= quote.askVolumeOriginalTotal;
    }
    else if (ocAsk == CLOSE_TODAY)
    {
        instrument_.totalClosableLongPosition -= quote.askVolumeOriginalTotal;
        instrument_.todayClosableLongPosition -= quote.askVolumeOriginalTotal;
		instrument_.totalClosableSelfLongPosition -= quote.askVolumeOriginalTotal;
    }
    //LOG4CPLUS_DEBUG(_logger, "InstrumentId=" << instrument_.instrumentId 
    //        << ", todayLongOpen=" << instrument_.todayLongPosition 
    //        << ", todayClosableLongOpen=" << instrument_.todayClosableLongPosition 
    //        << ", todayShortOpen=" << instrument_.todayShortPosition
    //        << ", todayClosableShortOpen=" << instrument_.todayClosableShortPosition
    //        << ", totalLongPosition=" << instrument_.totalLongPosition
    //        << ", totalClosableLongPosition=" << instrument_.totalClosableLongPosition
    //        << ", totalClosableSelfLongPosition=" << instrument_.totalClosableSelfLongPosition
    //        << ", totalShortPosition=" << instrument_.totalShortPosition
    //        << ", totalClosableShortPosition=" << instrument_.totalClosableShortPosition
    //        << ", totalClosableSelfShortPosition=" << instrument_.totalClosableSelfShortPosition
    //        << ", bidVolume=" << quote.bidVolumeOriginalTotal
    //        << ", askVolume=" << quote.askVolumeOriginalTotal
    //        << ", MAX_OUTSTANGING=" << MAX_OUTSTANDING_POSITION_THRESHOLD
    //        << ", ocBid=" << ocBid
    //        << ", ocAsk=" << ocAsk);
    quote.bidOpenClose = ocBid;
    quote.askOpenClose = ocAsk;

    quote.bidVolumeTotal = quote.bidVolumeOriginalTotal;
    quote.askVolumeTotal = quote.askVolumeOriginalTotal;
    quote.bidVolumeTraded = 0;
    quote.askVolumeTraded = 0;
    quote.instrumentId = instrument_.instrumentId;
    quote.level = level_;
    quote.strategyId = strategy->getId();
    quote.portfolioId = strategy->getPortfolioId();
    quote.platformId = instrument_.platformService->getPlatformId();
    quote.sourceId = SOURCE_MMSYSTEM;
	strcpy(quote.comments, "MM");
	quote.internalQuoteId = (orderIdGenerator += 3) - 3;
	quote.askInternalOrderId = quote.internalQuoteId + 1;
    quote.bidInternalOrderId = quote.internalQuoteId + 2;
    quote.exchangeId = instrument_.exchangeId;

	double panicMultiplier = (double)instrument_.pExpiry->panicModeMultiplier / DOUBLE_MULTIPLIER;
	double spreadManualMultiplier = (double)instrument_.pExpiry->spreadManualMultiplier / DOUBLE_MULTIPLIER;
    switch (instrument_.isCall)
    {
    case CALL:
		quote.baseBidPrice = instrument_.pBaseInstrument->bid1PriceOnMarket + (instrument_.baseBidSpread[level_] * panicMultiplier * spreadManualMultiplier + instrument_.pExpiry->baseOffset + instrument_.offsetAdjustment) * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier / instrument_.minTickMultiplier + 0.5;
        quote.baseAskPrice = instrument_.pBaseInstrument->ask1PriceOnMarket + (instrument_.baseAskSpread[level_] * panicMultiplier * spreadManualMultiplier + instrument_.pExpiry->baseOffset + instrument_.offsetAdjustment) * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier / instrument_.minTickMultiplier + 0.5;
        break;
    case PUT:
        quote.baseAskPrice = instrument_.pBaseInstrument->bid1PriceOnMarket + (-instrument_.baseAskSpread[level_] * panicMultiplier * spreadManualMultiplier + instrument_.pExpiry->baseOffset + instrument_.offsetAdjustment) * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier / instrument_.minTickMultiplier + 0.5;
        quote.baseBidPrice = instrument_.pBaseInstrument->ask1PriceOnMarket + (-instrument_.baseBidSpread[level_] * panicMultiplier * spreadManualMultiplier + instrument_.pExpiry->baseOffset + instrument_.offsetAdjustment) * instrument_.baseInstrumentMultiplier * instrument_.pBaseInstrument->minTickMultiplier / instrument_.minTickMultiplier + 0.5;
        break;
    default:
        break;
    }
    STRCPY(quote.quoteRequestId, instrument_.quoteRequestId);
    switch (instrument_.quoteStatus[level_])
    {
    case EXCHANGE_ORDER:
    case PARTIAL_FILLED:
        quote.prevInternalQuoteId = instrument_.internalQuoteId[level_];
        break;
    default:
        quote.prevInternalQuoteId = -1;
        break;
    }

    auto orderPair = getDerivedOrders(quote);
    Order bidOrder = orderPair.first;
    Order askOrder = orderPair.second;

    LOG4CPLUS_DEBUG(_logger, "准备下单[" << quote << "]……");
    //LOG4CPLUS_DEBUG(_logger, "准备下单插入衍生单： bidOrder=[" << bidOrder << "], askOrder=[" << askOrder << "]");
    _quotesMap[getMapKey(quote)] = quote;
    _bidOrdersMap[getMapKey(bidOrder)] = bidOrder;
    _askOrdersMap[getMapKey(askOrder)] = askOrder;

	if (_quotesMap.find(getMapKey(quote)) == _quotesMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "未能成功插入quoteMap: quote=[" << quote << "], key=[" << getMapKey(quote) << "]");
	}
	if (_bidOrdersMap.find(getMapKey(bidOrder)) == _bidOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "未能成功插入bidOrderMap: bidOrder=[" << bidOrder << "], key=[" << getMapKey(bidOrder) << "]");
	}
	if (_askOrdersMap.find(getMapKey(askOrder)) == _askOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "未能成功插入askOrderMap: askOrder=[" << askOrder << "], key=[" << getMapKey(askOrder) << "]");
	}

    instrument_.bidSideStatus[level_] = quote.bidOrderStatus;
    instrument_.askSideStatus[level_] = quote.askOrderStatus;
    instrument_.quoteStatus[level_] = quote.quoteStatus;
    instrument_.bidQuantity[level_] = quote.bidVolumeOriginalTotal;
    instrument_.askQuantity[level_] = quote.askVolumeOriginalTotal;
    instrument_.bidVolume[level_] = quote.bidVolumeTotal;
    instrument_.askVolume[level_] = quote.askVolumeTotal;
    instrument_.bidOrderPrice[level_] = quote.bidOrderPrice;
    instrument_.askOrderPrice[level_] = quote.askOrderPrice;
    instrument_.bidInternalId[level_] = quote.bidInternalOrderId;
    instrument_.askInternalId[level_] = quote.askInternalOrderId;
    instrument_.internalQuoteId[level_] = quote.internalQuoteId;
    strcpy(instrument_.bidSideOrderId[level_], quote.bidOrderId);
    strcpy(instrument_.askSideOrderId[level_], quote.askOrderId);
    strcpy(instrument_.quoteId[level_], quote.quoteId);

    if (!instrument_.platformService->sendQuote(quote) == Success)
    {
		LOG4CPLUS_DEBUG(_logger, "下单失败[" << quote << "]");
        _quotesMap.erase(getMapKey(quote));
        _bidOrdersMap.erase(getMapKey(bidOrder));
        _askOrdersMap.erase(getMapKey(askOrder));
    }
}

void QuoteService::deleteQuoteByInstrument(Instrument & instrument_, int level_)
{
    Quote& quote = _quotesMap[getMapKey(instrument_.internalQuoteId[level_])];

	auto bidKey = getMapKey(quote.bidInternalOrderId);
	auto askKey = getMapKey(quote.askInternalOrderId);
	if (_bidOrdersMap.find(bidKey) == _bidOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuoteByInstrument找不到对应order: bidKey=" << bidKey << ", quote=[" << quote << "]");
		return;
	}
	if (_askOrdersMap.find(askKey) == _askOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuoteByInstrument找不到对应order: askKey=" << askKey << ", quote=[" << quote << "]");
		return;
	}

    Order& bidOrder = _bidOrdersMap[bidKey];
    Order& askOrder = _askOrdersMap[askKey];
    QuoteStatus oldStatus = quote.quoteStatus;
    quote.quoteStatus = PENDING_DELETE;
    instrument_.quoteStatus[level_] = quote.quoteStatus;
    switch(instrument_.bidSideStatus[level_])
    {
        case FILLED:
        case DELETED:
        case PARTIAL_DELETED:
        case INSERT_FAILED:
        case READY:
            break;
        default:
            instrument_.bidSideStatus[level_] = PENDING_DELETE;
            quote.bidOrderStatus = PENDING_DELETE;
            bidOrder.orderStatus = PENDING_DELETE;
            break;
    }
    switch(instrument_.askSideStatus[level_])
    {
        case FILLED:
        case DELETED:
        case PARTIAL_DELETED:
        case INSERT_FAILED:
        case READY:
            break;
        default:
            instrument_.askSideStatus[level_] = PENDING_DELETE;
            quote.askOrderStatus = PENDING_DELETE;
            askOrder.orderStatus = PENDING_DELETE;
            break;
    }
    LOG4CPLUS_DEBUG(_logger, "准备撤单[" << quote << "]……");
	if (instrument_.platformService->deleteQuote(quote) != Success)
	{
		quote.quoteStatus = oldStatus;
	}
}

bool QuoteService::sendQuote(Quote & quote_)
{
	if (!InstrumentManager::getInstance().isReady()) return false;
	auto instruments = InstrumentManager::getInstance().getInstruments();
    auto index = hashInstrumentId(quote_.instrumentId);
    if (index < 0 || index > InstrumentManager::getInstance().getInstrumentsSize()) return false;
	auto& instrument = instruments[index];
	auto level = quote_.level;

	OpenClose ocBid = OPEN;
	OpenClose ocAsk = OPEN;
    quote_.platformId = instrument.platformService->getPlatformId();
    if(quote_.sourceId == SOURCE_MANUAL && quote_.bidOpenClose != OPEN){
	    if (instrument.exchangeId == SHFE)
	    {
		    if (quote_.bidVolumeOriginalTotal > instrument.totalShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
		    {
			    ocBid = OPEN;
		    }
		    else if (quote_.bidVolumeOriginalTotal <= instrument.todayClosableShortPosition)
		    {
			    ocBid = CLOSE_TODAY;
		    }
		    else if (quote_.bidVolumeOriginalTotal <= instrument.totalClosableShortPosition - instrument.todayClosableShortPosition)
		    {
			    ocBid = CLOSE;
		    }
		    else
		    {
			    ocBid = OPEN;
		    }
	    }
	    else
	    {
            if( quote_.bidVolumeOriginalTotal == 0){
                ocBid = OPEN;
            }else{
		        ocBid = (quote_.bidVolumeOriginalTotal <= instrument.totalClosableShortPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
	        }
        }
        quote_.bidOpenClose = ocBid;
    }


    if(quote_.sourceId == SOURCE_MANUAL && quote_.askOpenClose != OPEN){
	    if (instrument.exchangeId == SHFE)
	    {
		    if (quote_.askVolumeOriginalTotal > instrument.totalLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD)
		    {
			    ocAsk = OPEN;
		    }
		    else if (quote_.askVolumeOriginalTotal <= instrument.todayClosableLongPosition)
		    {
			    ocAsk = CLOSE_TODAY;
		    }
		    else if (quote_.askVolumeOriginalTotal <= instrument.totalClosableLongPosition - instrument.todayClosableLongPosition)
		    {
			    ocAsk = CLOSE;
		    }
		    else
		    {
			    ocAsk = OPEN;
	    	}
	    }
	    else
	    {
		    if(quote_.askVolumeOriginalTotal == 0){
                ocAsk = OPEN;
            }else{
                ocAsk = (quote_.askVolumeOriginalTotal <= instrument.totalClosableLongPosition - MAX_OUTSTANDING_POSITION_THRESHOLD) ? CLOSE : OPEN;
	        }
        }
        quote_.askOpenClose = ocAsk;
    }

	auto orderPair = getDerivedOrders(quote_);
	Order bidOrder = orderPair.first;
	Order askOrder = orderPair.second;

	LOG4CPLUS_DEBUG(_logger, "准备下单[" << quote_ << "]……");
	//LOG4CPLUS_DEBUG(_logger, "准备下单插入衍生单： bidOrder=[" << bidOrder << "], askOrder=[" << askOrder << "]");
	_quotesMap[getMapKey(quote_)] = quote_;
	_bidOrdersMap[getMapKey(bidOrder)] = bidOrder;
	_askOrdersMap[getMapKey(askOrder)] = askOrder;

	if (_quotesMap.find(getMapKey(quote_)) == _quotesMap.end())
	{
	    LOG4CPLUS_FATAL(_logger, "未能成功插入quoteMap: quote=[" << quote_ << "], key=[" << getMapKey(quote_) << "]");
	}
	if (_bidOrdersMap.find(getMapKey(bidOrder)) == _bidOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "未能成功插入bidOrderMap: bidOrder=[" << bidOrder << "], key=[" << getMapKey(bidOrder) << "]");
	}
	if (_askOrdersMap.find(getMapKey(askOrder)) == _askOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "未能成功插入askOrderMap: askOrder=[" << askOrder << "], key=[" << getMapKey(askOrder) << "]");
	}
    
    if(quote_.sourceId == SOURCE_MMSYSTEM || quote_.sourceId == SOURCE_AUTO_TRADING){
	    instrument.suggestedBidPrice[level] = quote_.bidOrderPrice;
	    instrument.suggestedAskPrice[level] = quote_.askOrderPrice;
	    instrument.bidSideStatus[level] = quote_.bidOrderStatus;
	    instrument.askSideStatus[level] = quote_.askOrderStatus;
	    instrument.quoteStatus[level] = quote_.quoteStatus;
	    instrument.bidQuantity[level] = quote_.bidVolumeOriginalTotal;
	    instrument.askQuantity[level] = quote_.askVolumeOriginalTotal;
	    instrument.bidVolume[level] = quote_.bidVolumeTotal;
	    instrument.askVolume[level] = quote_.askVolumeTotal;
	    instrument.bidOrderPrice[level] = quote_.bidOrderPrice;
	    instrument.askOrderPrice[level] = quote_.askOrderPrice;
	    instrument.bidInternalId[level] = quote_.bidInternalOrderId;
	    instrument.askInternalId[level] = quote_.askInternalOrderId;
	    instrument.internalQuoteId[level] = quote_.internalQuoteId;
	    strcpy(instrument.bidSideOrderId[level], quote_.bidOrderId);
	    strcpy(instrument.askSideOrderId[level], quote_.askOrderId);
	    strcpy(instrument.quoteId[level], quote_.quoteId);
    }
    if ( instrument.platformService == nullptr ){
		LOG4CPLUS_DEBUG(_logger, "下单失败[" << quote_ << "]");
        return false;
    }
    if (!instrument.platformService->sendQuote(quote_) == Success)
	{
		LOG4CPLUS_DEBUG(_logger, "下单失败[" << quote_ << "]");
		_quotesMap.erase(getMapKey(quote_));
		_bidOrdersMap.erase(getMapKey(bidOrder));
		_askOrdersMap.erase(getMapKey(askOrder));
		return false;
	}
	else
	{
	    LOG4CPLUS_DEBUG(_logger, "下单成功[" << quote_ << "]");
        if(quote_.sourceId == SOURCE_MANUAL)
        {
            if (ocBid == CLOSE)
            {
                instrument.totalClosableShortPosition -= quote_.bidVolumeOriginalTotal;
                instrument.totalClosableSelfShortPosition -= quote_.bidVolumeOriginalTotal;
            }
            else if (ocBid == CLOSE_TODAY)
            {
                instrument.totalClosableShortPosition -= quote_.bidVolumeOriginalTotal;
                instrument.todayClosableShortPosition -= quote_.bidVolumeOriginalTotal;
		        instrument.totalClosableSelfShortPosition -= quote_.bidVolumeOriginalTotal;
            }
	        if (ocAsk == CLOSE)
            {
                instrument.totalClosableLongPosition -= quote_.askVolumeOriginalTotal;
                instrument.totalClosableSelfLongPosition -= quote_.askVolumeOriginalTotal;
            }
            else if (ocAsk == CLOSE_TODAY)
            {
                instrument.totalClosableLongPosition -= quote_.askVolumeOriginalTotal;
                instrument.todayClosableLongPosition -= quote_.askVolumeOriginalTotal;
		        instrument.totalClosableSelfLongPosition -= quote_.askVolumeOriginalTotal;
            }
        }
		return true;
	}
}

bool QuoteService::deleteQuote(Quote const& quote_)
{
	if (!InstrumentManager::getInstance().isReady()) return false;
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto& instrument = instruments[hashInstrumentId(quote_.instrumentId)];
	auto level = quote_.level;

	Quote& quote = _quotesMap[getMapKey(quote_.internalQuoteId)];

	auto bidKey = getMapKey(quote.bidInternalOrderId);
	auto askKey = getMapKey(quote.askInternalOrderId);
	if (_bidOrdersMap.find(bidKey) == _bidOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuote找不到对应order: bidKey=" << bidKey << ", quote=[" << quote << "]");
		return false;
	}
	if (_askOrdersMap.find(askKey) == _askOrdersMap.end())
	{
		LOG4CPLUS_FATAL(_logger, "deleteQuote找不到对应order: askKey=" << askKey << ", quote=[" << quote << "]");
		return false;
	}

	Order& bidOrder = _bidOrdersMap[bidKey];
	Order& askOrder = _askOrdersMap[askKey];
	QuoteStatus oldStatus = quote.quoteStatus;
	quote.quoteStatus = PENDING_DELETE;
	
    if(quote.sourceId == SOURCE_MMSYSTEM ||quote.sourceId == SOURCE_AUTO_TRADING)
    {
        instrument.quoteStatus[level] = quote.quoteStatus;
	    switch (instrument.bidSideStatus[level])
	    {
	    case FILLED:
	    case DELETED:
	    case PARTIAL_DELETED:
	    case INSERT_FAILED:
	    case READY:
		    break;
	    default:
		    instrument.bidSideStatus[level] = PENDING_DELETE;
		    quote.bidOrderStatus = PENDING_DELETE;
		    bidOrder.orderStatus = PENDING_DELETE;
		    break;
	    }
	    switch (instrument.askSideStatus[level])
	    {
	    case FILLED:
	    case DELETED:
	    case PARTIAL_DELETED:
	    case INSERT_FAILED:
	    case READY:
		    break;
	    default:
		    instrument.askSideStatus[level] = PENDING_DELETE;
		    quote.askOrderStatus = PENDING_DELETE;
		    askOrder.orderStatus = PENDING_DELETE;
		    break;
	    }
    }else if(quote.sourceId == SOURCE_MANUAL)
    {
	    switch (quote.bidOrderStatus)
	    {
	    case FILLED:
	    case DELETED:
	    case PARTIAL_DELETED:
	    case INSERT_FAILED:
	    case READY:
		    break;
	    default:
		    quote.bidOrderStatus = PENDING_DELETE;
		    bidOrder.orderStatus = PENDING_DELETE;
		    break;
	    }
	    switch (quote.askOrderStatus)
	    {
	    case FILLED:
	    case DELETED:
	    case PARTIAL_DELETED:
	    case INSERT_FAILED:
	    case READY:
		    break;
	    default:
		    quote.askOrderStatus = PENDING_DELETE;
		    askOrder.orderStatus = PENDING_DELETE;
		    break;
	    }
    }else{ 
	    LOG4CPLUS_DEBUG(_logger, "SourceId错误[" << quote << "]……");
    }
	LOG4CPLUS_DEBUG(_logger, "准备撤单[" << quote << "]……");
	if (instrument.platformService->deleteQuote(quote) != Success)
	{
		quote.quoteStatus = oldStatus;
		return false;
	}
	else
	{
		return true;
	}
}

void QuoteService::updateQuoteId(Quote const& quote_)
{
    //LOG4CPLUS_INFO(_logger, "收到更新Quote的请求：" << quote_);
    if (!_quoteIdsToUpdate.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

void QuoteService::processUpdatingQuotes()
{
    Quote quote;
    if (!InstrumentManager::getInstance().isReady()) return;
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    while (_quoteIdsToUpdate.try_dequeue(quote))
    {
        LOG4CPLUS_INFO(_logger, "开始更新Quote[" << quote << "]的quoteId！");
        int key = getMapKey(quote);
        if (_quotesMap.find(key) == _quotesMap.end())
        {
            return;
        }
        auto &localQuote = _quotesMap[key];
        strcpy(localQuote.quoteId, quote.quoteId);
        strcpy(localQuote.bidOrderId, quote.bidOrderId);
        strcpy(localQuote.askOrderId, quote.askOrderId);
        Instrument& instrument = instruments[hashInstrumentId(quote.instrumentId)];
        if (quote.internalQuoteId == instrument.internalQuoteId[localQuote.level])
        {
            strcpy(instrument.quoteId[localQuote.level], quote.quoteId);
            strcpy(instrument.bidSideOrderId[localQuote.level], quote.bidOrderId);
            strcpy(instrument.askSideOrderId[localQuote.level], quote.askOrderId);
            if (quote.quoteId[0] != '\0') _quoteIdToInternalQuoteIdMap[localQuote.quoteId] = key;
            if (quote.bidOrderId[0] != '\0') _bidOrderIdToInternalOrderIdMap[localQuote.bidOrderId] = quote.bidInternalOrderId;
            if (quote.askOrderId[0] != '\0') _askOrderIdToInternalOrderIdMap[localQuote.askOrderId] = quote.askInternalOrderId;
        }
    }
}

inline
bool QuoteService::isAuction(Instrument const& instrument_)
{
    return instrument_.tradingStatus == InstrumentTradingStatus::OpenAuction
        ||instrument_.tradingStatus == InstrumentTradingStatus::SupervisedStop
        ||instrument_.tradingStatus == InstrumentTradingStatus::CloseAuction;
}
bool QuoteService::isConsistentWithCurrentOrder(Order const& orderResponse)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto index = hashInstrumentId(orderResponse.instrumentId);
    if (index < 0 || index > InstrumentManager::getInstance().getInstrumentsSize()) return false;
    Instrument& instrument = instruments[index];
    switch(orderResponse.longShort)
    {
        case LONG_:
            for (int level = 0; level < MAX_LEVEL; ++level)
            {
                if (instrument.bidSideStatus[level] == PENDING_ADD 
                        && instrument.bidOrderPrice[level] == orderResponse.orderPrice 
                        && instrument.bidQuantity[level] == orderResponse.volumeOriginalTotal)
                {
                    return true;
                }
            }
            break;
        case SHORT_:
            for (int level = 0; level < MAX_LEVEL; ++level)
            {
                if (instrument.askSideStatus[level] == PENDING_ADD 
                        && instrument.askOrderPrice[level] == orderResponse.orderPrice 
                        && instrument.askQuantity[level] == orderResponse.volumeOriginalTotal)
                {
                    return true;
                }
            }
            break;
        default:
            return false;
    }
    return false;
}

bool QuoteService::isConsistentWithCurrentOrder(Trade const& trade_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();
    auto index = hashInstrumentId(trade_.instrumentId);
    if (index < 0 || index > InstrumentManager::getInstance().getInstrumentsSize()) return false;
    Instrument& instrument = instruments[index];
    switch(trade_.longShort)
    {
        case LONG_:
            for (int level = 0; level < MAX_LEVEL; ++level)
            {
                if (instrument.bidSideStatus[level] == PENDING_ADD)
                {
                    return true;
                }
            }
            break;
        case SHORT_:
            for (int level = 0; level < MAX_LEVEL; ++level)
            {
                if (instrument.askSideStatus[level] == PENDING_ADD)
                {
                    return true;
                }
            }
            break;
        default:
            return false;
    }
    return false;
}

bool QuoteService::isFinalStatus(OrderStatus status_)
{
    switch(status_)
    {
        case DELETED:
        case FILLED:
        case INSERT_FAILED:
        case PARTIAL_DELETED:
        case READY:
            return true;
        default:
            return false;
    }
}

void QuoteService::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_ALL_QUOTE_REQUESTS:
            handleQueryAllQuoteRequestsRequest(mapMessage);
            break;
        case MANUAL_SEND_QUOTE:
            handleManualSendQuoteRequest(mapMessage);
            break;
        case MANUAL_DELETE_QUOTE:
            handleManualDeleteQuoteRequest(mapMessage);
            break;
        case QUERY_ALL_MANUAL_QUOTES:
            handleQueryAllManualQuotesRequest(mapMessage);
            break;
        default:
            break;
    }
}

void QuoteService::handleManualDeleteQuoteRequest(MapMessage const* mapMessage_)
{
    try
    {
        uint64_t internalQuoteId = mapMessage_->getInt("internalQuoteId");
        if (_quotesMap.find(internalQuoteId) != _quotesMap.end())
        {
            Quote quote = _quotesMap[internalQuoteId];
            quote.quoteStatus = PENDING_DELETE;
            pushDeleteQuote(quote);
        }
        else
        {
            LOG4CPLUS_ERROR(_logger, "No quote with ID(" << internalQuoteId<< ") in QuotesMap");
        }
    }
    catch (CMSException const& e)
    {
        LOG4CPLUS_ERROR(_logger, "CMSException when process DeleteOrderRequest: " << e.what());        
    }
}

void QuoteService::handleQueryAllManualQuotesRequest(MapMessage const* mapMessage_)
{
    try
    {
        unique_ptr<Destination> tmpDest(mapMessage_->getCMSReplyTo()->clone());
        for (auto const& pair : _quotesMap)
        {
            auto const& quote = pair.second;
            if(quote.sourceId != SOURCE_MANUAL) continue;
            switch(quote.quoteStatus)
            {
                case PENDING_ADD:
                case PENDING_DELETE:
                case EXCHANGE_ORDER:
                case PARTIAL_FILLED:
                    {
                        unique_ptr<MapMessage> message(_session->createMapMessage());
                        message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
                        message->setByteProperty("Type", (unsigned char)QUERY_ALL_MANUAL_QUOTES);
                        message->setCMSCorrelationID(mapMessage_->getCMSMessageID());
                        message->setBoolean("IsLast", false);
                        toMapMessage(quote, message);
                        _producer->send(tmpDest.get(), message.get());
                        LOG4CPLUS_INFO(_logger, "Publish All Manual Quotes[" << toString(message.get()) << "]");
                    }
                    break;
                default:
                    break;
            }
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_MANUAL_QUOTES);
        message->setCMSCorrelationID(mapMessage_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send all manual quotes:" << e.what());
    }
}


void QuoteService::publishQuoteRequest(QuoteRequest const& quoteRequest_)
{
    unique_ptr<MapMessage> message(_session->createMapMessage());
    message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
    message->setByteProperty("Type", (unsigned char)PUBLISH_QUOTE_REQUEST);
    toMapMessage(quoteRequest_, message);
    _producer->send(_destinationS2C.get(), message.get());
    LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(message.get()) << "]");
}

bool QuoteService::toMapMessage(QuoteRequest const& quoteRequest_, unique_ptr<MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成QuoteRequest消息失败，创建的message为空");
        return false;
    }
    message_->setString("instrumentId", quoteRequest_.instrumentId);
    message_->setString("quoteRequestId", quoteRequest_.quoteRequestId);
    message_->setString("requestedTime", quoteRequest_.exchangeTime);
	message_->setBoolean("responsedFlag", quoteRequest_.responsedFlag);
    return true;
}

void QuoteService::handleManualSendQuoteRequest(MapMessage const* message_)
{
    try{
        Quote quote;
        quote.instrumentId = message_->getString("instrumentId");
        quote.exchangeId = static_cast<ExchangeId>(message_->getByte("exchangeId"));
        quote.askOrderPrice = message_->getInt("askOrderPrice");
        quote.bidOrderPrice = message_->getInt("bidOrderPrice");
		quote.bidVolumeOriginalTotal = message_->getInt("bidVolumeOriginalTotal");
		quote.askVolumeOriginalTotal = message_->getInt("askVolumeOriginalTotal");
		quote.askVolumeTotal = quote.askVolumeOriginalTotal;
		quote.bidVolumeTotal = quote.bidVolumeOriginalTotal;
		quote.askVolumeTraded = 0;
		quote.bidVolumeTraded = 0;
		quote.askOpenClose = static_cast<OpenClose>(message_->getByte("askOpenClose"));
		quote.bidOpenClose = static_cast<OpenClose>(message_->getByte("bidOpenClose"));
		quote.askOrderStatus = PENDING_ADD;
		quote.bidOrderStatus = PENDING_ADD;
		quote.quoteStatus = PENDING_ADD;
		quote.sourceId = SOURCE_MANUAL;
		strcpy(quote.comments, "Manual");
		quote.internalQuoteId = (orderIdGenerator += 3) - 3;
		quote.askInternalOrderId = quote.internalQuoteId + 1;
		quote.bidInternalOrderId = quote.internalQuoteId + 2;
		quote.portfolioId = message_->getInt("portfolioId");
		pushSendQuote(quote);
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, "CMSException when process SendQuoteRequest: " << e.what());
    }
}

void QuoteService::handleQueryAllQuoteRequestsRequest(MapMessage const* message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (auto const& quoteRequest : _quoteRequestsCache)
        {
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_ALL_QUOTE_REQUESTS);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
            toMapMessage(quoteRequest, message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Quote Requests[" << toString(message.get()) << "]");
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_ALL_QUOTE_REQUESTS);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send quote requests snapshot:" << e.what());
    }
}

void QuoteService::doMessage()
{
    QuoteRequest quoteRequest;
    while (_messageProcessFlag)
    {
        unique_ptr<Message> message(_consumer->receiveNoWait());
        if (message) onMessage(message.get());
        while (_quoteRequestsToPublishQueue.try_dequeue(quoteRequest))
        {
            publishQuoteRequest(quoteRequest);
        }
        this_thread::sleep_for(1ms);
    }
}

bool QuoteService::toMapMessage(Order const& order_, unique_ptr<MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Order消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", order_.instrumentId);
	message_->setString("orderId", order_.orderId);
	message_->setInt("orderPrice", order_.orderPrice);
	message_->setInt("volumeOriginalTotal", order_.volumeOriginalTotal);
	message_->setInt("volumeTotal", order_.volumeTotal);
	message_->setInt("volumeTraded", order_.volumeTraded);
	message_->setByte("longShort", (unsigned char)order_.longShort);
	message_->setByte("openClose", (unsigned char)order_.openClose);
	message_->setByte("orderType", (unsigned char)order_.orderType);
	message_->setByte("matchCondition", (unsigned char)order_.matchCondition);
	message_->setByte("orderStatus", (unsigned char)order_.orderStatus);
	message_->setByte("sourceId", (unsigned char)order_.sourceId);
	message_->setByte("platformId", (unsigned char)order_.platformId);
	message_->setInt("internalOrderId", order_.internalOrderId);
	message_->setInt("correlatedQuoteId", order_.correlatedQuoteId);
	message_->setInt("portfolioId", order_.portfolioId);
	message_->setString("errorMessage", order_.errorMessage);
	message_->setInt("strategyId", order_.strategyId);
	message_->setInt("level", order_.level);
	message_->setByte("exchangeId", (unsigned char)order_.exchangeId);
	message_->setLong("tradeTime", order_.lastTradedTime);
	message_->setLong("updateTime", order_.lastUpdateTime);
	return true;
}

void QuoteService::publishOrder(Order const& order_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)ORDER_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_ORDER);
	toMapMessage(order_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Order Message[" << toString(message.get()) << "]");
}

bool QuoteService::toMapMessage(Quote const& quote_, unique_ptr<MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成Quote消息失败，创建的message为空");
		return false;
	}
	message_->setString("instrumentId", quote_.instrumentId);
	message_->setString("quoteId", quote_.quoteId);
	message_->setInt("askOrderPrice", quote_.askOrderPrice);
	message_->setInt("bidOrderPrice", quote_.bidOrderPrice);
	message_->setInt("askVolumeOriginalTotal", quote_.askVolumeOriginalTotal);
	message_->setInt("bidVolumeOriginalTotal", quote_.bidVolumeOriginalTotal);
	message_->setInt("askVolumeTotal", quote_.askVolumeTotal);
	message_->setInt("bidVolumeTotal", quote_.bidVolumeTotal);
	message_->setInt("askVolumeTraded", quote_.askVolumeTraded);
	message_->setInt("bidVolumeTraded", quote_.bidVolumeTraded);
	message_->setByte("askOpenClose", (unsigned char)quote_.askOpenClose);
	message_->setByte("bidOpenClose", (unsigned char)quote_.bidOpenClose);
	message_->setByte("askOrderStatus", (unsigned char)quote_.askOrderStatus);
	message_->setByte("bidOrderStatus", (unsigned char)quote_.bidOrderStatus);
	message_->setByte("quoteStatus", (unsigned char)quote_.quoteStatus);
	message_->setByte("sourceId", (unsigned char)quote_.sourceId);
	message_->setByte("platformId", (unsigned char)quote_.platformId);
	message_->setInt("askInternalOrderId", quote_.askInternalOrderId);
	message_->setInt("bidInternalOrderId", quote_.bidInternalOrderId);
	message_->setInt("internalQuoteId", quote_.internalQuoteId);
	message_->setInt("portfolioId", quote_.portfolioId);
	message_->setString("errorMessage", quote_.errorMessage);
	message_->setInt("strategyId", quote_.strategyId);
	message_->setInt("level", quote_.level);
	message_->setByte("exchangeId", (unsigned char)quote_.exchangeId);
	message_->setLong("tradeTime", quote_.lastTradedTime);
	return true;
}

void QuoteService::publishQuote(Quote const& quote_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)QUOTE_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_MANUAL_QUOTE);
	toMapMessage(quote_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Quote Message[" << toString(message.get()) << "]");
}
