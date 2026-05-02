#include "LimitFishingStrategy.h"
#include "../InstrumentManager.h"

using namespace std;

LimitFishingStrategy::LimitFishingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_)
{
	setParameters(parameters_);
}

std::string LimitFishingStrategy::getParameters() const
{
	stringstream ss;
	ss << _fishingVolume
		<< _delimeter << _MAWindow
		<< _delimeter << _protectRatio;
	return ss.str();
}

void LimitFishingStrategy::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;

		auto oldMAWindow = _MAWindow;

		getline(ss, value, _delimeter);
		if (!ss) return;
		_fishingVolume = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_MAWindow = stoi(value);
		getline(ss, value, _delimeter);
		if (!ss) return;
		_protectRatio = stod(value);

		if (_MAWindow != oldMAWindow)
		{
			for (auto pair : _instrumentBook)
			{
				auto& instrumentInfo = pair.second;
				delete instrumentInfo.askPrices;
				delete instrumentInfo.bidPrices;
				instrumentInfo.askPrices = new CircleMemory(_MAWindow);
				instrumentInfo.bidPrices = new CircleMemory(_MAWindow);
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

bool LimitFishingStrategy::initStrategyJobs()
{
	LOG4CPLUS_INFO(_logger, "Start init strategy...");
	OrderService::getInstance().registerOrderListener(this);
	Instrument* instruments = InstrumentManager::getInstance().getInstruments();
	auto appliedInstruments = _appliedInstruments;
	_instrumentBook.clear();
	for (auto index : appliedInstruments)
	{
		Instrument* pInstrument = &instruments[index];
		if (pInstrument->instrumentType == InstrumentType::Consolidate) continue;
		MarketDataService::getInstance().subscribeMarketData(this, pInstrument->instrumentId);
		auto& instrumentInfo = _instrumentBook[pInstrument->instrumentId];
		instrumentInfo.pInstrument = pInstrument;
		instrumentInfo.askPrices = new CircleMemory(_MAWindow);
		instrumentInfo.bidPrices = new CircleMemory(_MAWindow);
    }
    LOG4CPLUS_INFO(_logger, "Finish init strategy...");
    return true;
}

bool LimitFishingStrategy::cleanUpStrategyJobs()
{
    LOG4CPLUS_INFO(_logger, "Start cleaning up strategy...");
	while (true)
	{
		bool allOrderTerminated = true;
		for (auto& pair : _instrumentBook)
		{
			InstrumentInfo& instrumentInfo = pair.second;
			if (instrumentInfo.downLimitOrder)
			{
				auto& bidOrder = *instrumentInfo.downLimitOrder;
				switch (bidOrder.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
				case DELETE_FAILED:
					allOrderTerminated = false;
					deleteOrder(bidOrder);
					break;
				default:
					instrumentInfo.downLimitOrder = nullptr;
					break;
				}
			}
			else
			{
				instrumentInfo.bidFishingStatus = FishingStatus::Ready;
			}
			if (instrumentInfo.upLimitOrder)
			{
				auto& askOrder = *instrumentInfo.upLimitOrder;
				switch (askOrder.orderStatus)
				{
				case PENDING_ADD:
				case PENDING_DELETE:
					allOrderTerminated = false;
					break;
				case EXCHANGE_ORDER:
				case PARTIAL_FILLED:
				case DELETE_FAILED:
					allOrderTerminated = false;
					deleteOrder(askOrder);
					break;
				default:
					instrumentInfo.upLimitOrder = nullptr;
					break;
				}
			}
			else
			{
				instrumentInfo.askFishingStatus = FishingStatus::Ready;
			}
		}
		processOrders();
		if (allOrderTerminated) break;
	}
	for (auto pair : _instrumentBook)
	{
		auto& instrumentInfo = pair.second;
		delete instrumentInfo.askPrices;
		delete instrumentInfo.bidPrices;
	}
	_instrumentBook.clear();
	MarketDataService::getInstance().unsubscribeMarketData(this);
	OrderService::getInstance().unregisterOrderListener(this);
    LOG4CPLUS_INFO(_logger, "Finish cleaning up strategy...");
    return true;
}

void LimitFishingStrategy::strategyMain()
{
    try
    {
		processMarketDatas();
		for (auto& pair : _instrumentBook)
		{
			InstrumentInfo& instrumentInfo = pair.second;
			Instrument* pInstrument = instrumentInfo.pInstrument;

			if (pInstrument->bidSideTradingFlag[_level] == 0)
			{
				if (instrumentInfo.downLimitOrder)
				{
					auto& bidOrder = *instrumentInfo.downLimitOrder;
					switch (bidOrder.orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
					case DELETE_FAILED:
						LOG4CPLUS_INFO(_logger, "Bid side trading flag is 0. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						deleteOrder(bidOrder);
						break;
					default:
						instrumentInfo.downLimitOrder = nullptr;
						break;
					}
				}
				else
				{
					instrumentInfo.bidFishingStatus = FishingStatus::Ready;
				}
			}
			else
			{
				switch (instrumentInfo.bidFishingStatus)
				{
				case FishingStatus::Ready:
				{
					if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level])
					{
						pInstrument->bidSideTradingFlag[_level] = 0;
						break;
					}
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
					{
						pInstrument->bidSideTradingFlag[_level] = 0;
						break;
					}
					auto bidMA = instrumentInfo.bidPrices->getMAPrice();
					if (!bidMA) break;

					int downLimitPrice = pInstrument->lowerLimit;
					LOG4CPLUS_DEBUG(_logger, "Bid: instrumentId= " << pInstrument->instrumentId << ", bidMA=" << *bidMA << ", downLimitPrice=" << downLimitPrice);
					if (downLimitPrice*(1.0 + _protectRatio * 0.01) <= *bidMA)
					{
						int64_t internalOrderId = orderIdGenerator++;
						Order &order = _orderFeedsByInternalOrderId[internalOrderId];
						order.instrumentId = pInstrument->instrumentId;
						order.orderPrice = pInstrument->lowerLimit;
						order.volumeOriginalTotal = _fishingVolume;
						order.longShort = LONG_;
						order.openClose = OPEN;
						order.orderType = LIMIT;
						order.matchCondition = GFD;
						order.exchangeId = pInstrument->exchangeId;
						order.internalOrderId = internalOrderId;
						order.basePrice = order.orderPrice;
						instrumentInfo.downLimitOrder = &order;
						sendOrder(order);
						instrumentInfo.bidFishingStatus = FishingStatus::PendingFish;
						LOG4CPLUS_INFO(_logger, "Send Bid: instrumentId= " << pInstrument->instrumentId << ", bidMA=" << *bidMA << ", downLimitPrice=" << downLimitPrice);
					}
				}
				break;
				case FishingStatus::PendingFish:
					switch (instrumentInfo.downLimitOrder->orderStatus)
					{
					case PENDING_ADD:
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						instrumentInfo.bidFishingStatus = FishingStatus::Fishing;
						LOG4CPLUS_INFO(_logger, "Bid ExchangeOrder: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					case FILLED:
						pInstrument->bidSideTradingFlag[_level] = 0;
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					case INSERT_FAILED:
					case DELETED:
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid InsertFailed: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Bid Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", Status=" << instrumentInfo.downLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::Fishing:
					switch (instrumentInfo.downLimitOrder->orderStatus)
					{
					case FILLED:
						pInstrument->bidSideTradingFlag[_level] = 0;
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (pInstrument->bidSideTraded[_level] >= pInstrument->bidSideTradesAllowed[_level])
						{
							LOG4CPLUS_INFO(_logger, "Traded Full. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
							pInstrument->bidSideTradingFlag[_level] = 0;
							instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						}
						else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
						{
							LOG4CPLUS_INFO(_logger, "Retries Full. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
							pInstrument->bidSideTradingFlag[_level] = 0;
							instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						}
						else// if (!instrumentInfo.bidPrices->getMAPrice())
						{
							auto bidMA = instrumentInfo.bidPrices->getMAPrice();
							if (!bidMA)
							{
								LOG4CPLUS_INFO(_logger, "No bidMA Price. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
								deleteOrder(*instrumentInfo.downLimitOrder);
								instrumentInfo.bidFishingStatus = FishingStatus::PendingAvoid;
							}
							else
							{
								int downLimitPrice = pInstrument->lowerLimit;
								LOG4CPLUS_DEBUG(_logger, "Price down. Avoid Order. instrumentId= " << pInstrument->instrumentId
									<< ", bidMA=" << *bidMA << ", downLimit=" << downLimitPrice);
								if (downLimitPrice*(1.0 + _protectRatio * 0.01) > *bidMA)
								{
									LOG4CPLUS_INFO(_logger, "Price down. Avoid Order. instrumentId= " << pInstrument->instrumentId
										<< ", bidMA=" << *bidMA << ", downLimit=" << downLimitPrice);
									deleteOrder(*instrumentInfo.downLimitOrder);
									instrumentInfo.bidFishingStatus = FishingStatus::PendingAvoid;
								}
							}
						}
						break;
					case INSERT_FAILED:
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid InsertFailed After ExchangeOrder: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", order=" << instrumentInfo.downLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::PendingAvoid:
					switch (instrumentInfo.downLimitOrder->orderStatus)
					{
					case PENDING_DELETE:
						break;
					case DELETE_FAILED:
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						LOG4CPLUS_INFO(_logger, "Bid Delete Failed: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						deleteOrder(*instrumentInfo.downLimitOrder);
						instrumentInfo.bidFishingStatus = FishingStatus::PendingAvoid;
						break;
					case DELETED:
						instrumentInfo.bidFishingStatus = FishingStatus::Avoiding;
						LOG4CPLUS_INFO(_logger, "Bid Deleted: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					case FILLED:
						pInstrument->bidSideTradingFlag[_level] = 0;
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", order=" << instrumentInfo.downLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::Avoiding:
				{
					auto bidMA = instrumentInfo.bidPrices->getMAPrice();
					if (!bidMA) break;
					int downLimitPrice = pInstrument->lowerLimit;
					LOG4CPLUS_DEBUG(_logger, "Price down. Avoiding: instrumentId= " << pInstrument->instrumentId
						<< ", bidMA=" << *bidMA << ", downLimit=" << downLimitPrice);
					if (downLimitPrice*(1.0 + _protectRatio * 0.01) <= *bidMA)
					{
						instrumentInfo.bidFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Bid Ready: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.downLimitOrder);
					}
				}
				break;
				default:
					break;
				}
			}

			if (pInstrument->askSideTradingFlag[_level] == 0)
			{
				if (instrumentInfo.upLimitOrder)
				{
					auto& askOrder = *instrumentInfo.upLimitOrder;
					switch (askOrder.orderStatus)
					{
					case PENDING_ADD:
					case PENDING_DELETE:
						break;
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
					case DELETE_FAILED:
						LOG4CPLUS_INFO(_logger, "Ask side trading flag is 0. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						deleteOrder(askOrder);
						break;
					default:
						instrumentInfo.upLimitOrder = nullptr;
						break;
					}
				}
				else
				{
					instrumentInfo.askFishingStatus = FishingStatus::Ready;
				}
			}
			else
			{
				switch (instrumentInfo.askFishingStatus)
				{
				case FishingStatus::Ready:
				{
					if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
					{
						pInstrument->askSideTradingFlag[_level] = 0;
						break;
					}
					if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
					{
						pInstrument->askSideTradingFlag[_level] = 0;
						break;
					}
					auto askMA = instrumentInfo.askPrices->getMAPrice();
					if (!askMA) break;

					int upLimitPrice = pInstrument->upperLimit;
					LOG4CPLUS_DEBUG(_logger, "Ask: instrumentId= " << pInstrument->instrumentId << ", askMA=" << *askMA << ", upLimitPrice=" << upLimitPrice);
					if (upLimitPrice*(1.0 - _protectRatio * 0.01) >= *askMA)
					{
						int64_t internalOrderId = orderIdGenerator++;
						Order &order = _orderFeedsByInternalOrderId[internalOrderId];
						order.instrumentId = pInstrument->instrumentId;
						order.orderPrice = pInstrument->upperLimit;
						order.volumeOriginalTotal = _fishingVolume;
						order.longShort = SHORT_;
						order.openClose = OPEN;
						order.orderType = LIMIT;
						order.matchCondition = GFD;
						order.exchangeId = pInstrument->exchangeId;
						order.internalOrderId = internalOrderId;
						order.basePrice = order.orderPrice;
						instrumentInfo.upLimitOrder = &order;
						sendOrder(order);
						instrumentInfo.askFishingStatus = FishingStatus::PendingFish;
						LOG4CPLUS_INFO(_logger, "Send Ask: instrumentId= " << pInstrument->instrumentId << ", askMA=" << *askMA << ", upLimitPrice=" << upLimitPrice);
					}
				}
				break;
				case FishingStatus::PendingFish:
					switch (instrumentInfo.upLimitOrder->orderStatus)
					{
					case PENDING_ADD:
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						instrumentInfo.askFishingStatus = FishingStatus::Fishing;
						LOG4CPLUS_INFO(_logger, "Ask ExchangeOrder: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					case FILLED:
						pInstrument->askSideTradingFlag[_level] = 0;
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					case INSERT_FAILED:
					case DELETED:
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask InsertFailed: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", order=" << instrumentInfo.upLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::Fishing:
					switch (instrumentInfo.upLimitOrder->orderStatus)
					{
					case FILLED:
						pInstrument->askSideTradingFlag[_level] = 0;
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					case PARTIAL_FILLED:
					case EXCHANGE_ORDER:
						if (pInstrument->askSideTraded[_level] >= pInstrument->askSideTradesAllowed[_level])
						{
							LOG4CPLUS_INFO(_logger, "Traded Full. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=");
							pInstrument->askSideTradingFlag[_level] = 0;
							instrumentInfo.askFishingStatus = FishingStatus::Ready;
						}
						else if (pInstrument->retries[_level] >= pInstrument->maxRetries[_level])
						{
							LOG4CPLUS_INFO(_logger, "Retries Full. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=");
							pInstrument->askSideTradingFlag[_level] = 0;
							instrumentInfo.askFishingStatus = FishingStatus::Ready;
						}
						else
						{
							auto askMA = instrumentInfo.askPrices->getMAPrice();
							if (!askMA)
							{
								LOG4CPLUS_INFO(_logger, "No askMA Price. Deleting Order. instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
								deleteOrder(*instrumentInfo.upLimitOrder);
								instrumentInfo.askFishingStatus = FishingStatus::PendingAvoid;
							}
							else
							{
								int upLimitPrice = pInstrument->upperLimit;
								LOG4CPLUS_DEBUG(_logger, "Price up. Avoid Order. instrumentId= " << pInstrument->instrumentId
									<< ", askMA=" << *askMA << ", upLimit=" << upLimitPrice);
								if (upLimitPrice*(1.0 - _protectRatio * 0.01) < *askMA)
								{
									LOG4CPLUS_INFO(_logger, "Price up. Avoid Order. instrumentId= " << pInstrument->instrumentId
										<< ", askMA=" << *askMA << ", upLimit=" << upLimitPrice);
									deleteOrder(*instrumentInfo.upLimitOrder);
									instrumentInfo.askFishingStatus = FishingStatus::PendingAvoid;
								}
							}
						}
						break;
					case INSERT_FAILED:
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask InsertFailed After ExchangeOrder: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", order=" << instrumentInfo.upLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::PendingAvoid:
					switch (instrumentInfo.upLimitOrder->orderStatus)
					{
					case PENDING_DELETE:
						break;
					case DELETE_FAILED:
					case EXCHANGE_ORDER:
					case PARTIAL_FILLED:
						LOG4CPLUS_INFO(_logger, "Ask Delete Failed: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						deleteOrder(*instrumentInfo.upLimitOrder);
						instrumentInfo.askFishingStatus = FishingStatus::PendingAvoid;
						break;
					case DELETED:
						instrumentInfo.askFishingStatus = FishingStatus::Avoiding;
						LOG4CPLUS_INFO(_logger, "Ask Deleted: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					case FILLED:
						pInstrument->askSideTradingFlag[_level] = 0;
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask Filled: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
						break;
					default:
						LOG4CPLUS_FATAL(_logger, "Unknown Order Status: instrumentId= " << pInstrument->instrumentId << ", order=" << instrumentInfo.upLimitOrder->orderStatus);
						assert(false);
						break;
					}
					break;
				case FishingStatus::Avoiding:
				{
					auto askMA = instrumentInfo.askPrices->getMAPrice();
					if (!askMA) break;
					int upLimitPrice = pInstrument->upperLimit;
					LOG4CPLUS_DEBUG(_logger, "Ask Ready: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
					if (upLimitPrice*(1.0 - _protectRatio * 0.01) >= *askMA)
					{
						instrumentInfo.askFishingStatus = FishingStatus::Ready;
						LOG4CPLUS_INFO(_logger, "Ask Ready: instrumentId= " << pInstrument->instrumentId << ", order=" << *instrumentInfo.upLimitOrder);
					}
				}
				break;
				default:
					break;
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

void LimitFishingStrategy::processMarketDatas()
{
	MarketData marketData;
	while (_marketDataQueue.try_dequeue(marketData))
	{
		auto it = _instrumentBook.find(marketData.instrumentId);
		if (it != _instrumentBook.end())
		{
			auto& instrumentInfo = it->second;
			if (marketData.bids[0])
			{
				instrumentInfo.bidPrices->insertPrice(marketData.bids[0]->price);
			}
			else
			{
				instrumentInfo.bidPrices->insertPrice(nullopt);
			}
			if (marketData.asks[0])
			{
				instrumentInfo.askPrices->insertPrice(marketData.asks[0]->price);
			}
			else
			{
				instrumentInfo.askPrices->insertPrice(nullopt);
			}
			LOG4CPLUS_DEBUG(_logger, "DataGet[instrumentId: " << instrumentInfo.pInstrument->instrumentId
				<< ", bidPrices:{" << instrumentInfo.bidPrices->getPrices()
				<< "}, askPrices:{" << instrumentInfo.askPrices->getPrices() << "}");
		}
		//cout << "行情： " << ::toString(marketData) << endl;
	}
}

void LimitFishingStrategy::onMessage(MarketData const& marketData_)
{
	try
	{
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_marketDataQueue.try_enqueue(marketData_));
		if (retries >= MAX_SEND_RETRIES)
			LOG4CPLUS_ERROR(_logger, "将MarketData(" << ::toString(marketData_) << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
		else
			LOG4CPLUS_DEBUG(_logger, "行情： " << ::toString(marketData_));
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "将MarketData推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "将MarketData推入队列(" << _strategyId << ")时出现异常.异常信息:无");
	}
}