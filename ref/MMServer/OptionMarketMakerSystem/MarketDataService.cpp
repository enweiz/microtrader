#include "MarketDataService.h"
#include "InstrumentManager.h"
#include "IInstrumentConsolidator.h"
#include "OptionPricingUtility.h"
#include "QuoteService.h"
#include "DatabaseManager.h"
#include "EsunnyService.h"
#include "TradingTimeManager.h"
#include "ClientService.h"

//#define CONFIGURU_IMPLEMENTATION 1
#include "configuru.hpp"
#include "MarketData/MarketDataSourceCtp.h"
#include "MarketData/MarketDataSourceEsunny.h"
#include "MarketData/MarketDataSourceMQ.h"
#include "MarketData/MarketDataSourceDceLevel2.h"
#include "MarketData/MarketDataSourceTcpshm.h"
#include <atomic>
#include <sstream>
#include <exception>
#include <limits>
#include <chrono>
#include <cassert>
#include <ctime>

using namespace std;

string toString(MarketData const& marketData_)
{
	stringstream ss;
	ss << "instrumentId" << LEVEL_3_DELIMINATOR << marketData_.instrumentId << LEVEL_2_DELIMINATOR;
	int level = 1;
	for (auto priceVolume : marketData_.bids)
	{
		if (!priceVolume) break;
		ss << "Bid" << level << "Price" << LEVEL_3_DELIMINATOR << priceVolume->price << LEVEL_2_DELIMINATOR
			<< "Bid" << level << "Volume" << LEVEL_3_DELIMINATOR << priceVolume->volume << LEVEL_2_DELIMINATOR;
		++level;
	}
	level = 1;
	for (auto priceVolume : marketData_.asks)
	{
		if (!priceVolume) break;
		ss << "Ask" << level << "Price" << LEVEL_3_DELIMINATOR << priceVolume->price << LEVEL_2_DELIMINATOR
			<< "Ask" << level << "Volume" << LEVEL_3_DELIMINATOR << priceVolume->volume << LEVEL_2_DELIMINATOR;
		++level;
	}
	ss << "lastPriceOnMarket" << LEVEL_3_DELIMINATOR << marketData_.lastPriceOnMarket << LEVEL_2_DELIMINATOR;
	ss << "upperLimit" << LEVEL_3_DELIMINATOR << marketData_.upperLimit << LEVEL_2_DELIMINATOR;
	ss << "lowerLimit" << LEVEL_3_DELIMINATOR << marketData_.lowerLimit << LEVEL_2_DELIMINATOR;
	ss << "tradedVolume" << LEVEL_3_DELIMINATOR << marketData_.tradedVolume << LEVEL_2_DELIMINATOR;
	ss << "turnover" << LEVEL_3_DELIMINATOR << static_cast<int64_t>(marketData_.turnover) << LEVEL_2_DELIMINATOR;
	ss << "tradingStatus" << LEVEL_3_DELIMINATOR << INSTRUMENT_TRADING_STATUS[static_cast<int>(marketData_.tradingStatus)];
	return ss.str();
}

MarketDataService& MarketDataService::getInstance()
{
	static MarketDataService instance;
	return instance;
}

MarketDataService::MarketDataService()
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	
	initMaketDataSource();
}

MarketDataService::~MarketDataService()
{
	//stop();
}

void MarketDataService::initMaketDataSource()
{
	//SOURCEID作为行情源唯一标识
	//SOURCEID 1:MQ, 2:CTP, 4:Esunny, 8:DCELevel2

	_marketdataSourceMap[1] = new MarketDataSourceMQ();
	_marketdataSourceMap[2] = new MarketDataSourceCtp();
	_marketdataSourceMap[4] = new MarketDataSourceEsunny();
	_marketdataSourceMap[8] = new MarketDataSourceDceLevel2();
	//_marketdataSourceMap[16] = new MarketDataSourceTcpshm();
}

void MarketDataService::loadMarketDataConfig()
{
	auto cfg = configuru::parse_file("configmarketdata.json", configuru::JSON);

	for (auto& arrhq : cfg["hqsources"].as_array())
	{
		string enable = (string)arrhq["enable"];

		if (enable != "true")
		{
			continue;
		}

		MarketDataConfig mdconfig;

		mdconfig.sourceId = (int)arrhq["sourceid"];
		mdconfig.sourceDes = (string)arrhq["sourcename"];
		mdconfig.addr = (string)arrhq["addr"];
		mdconfig.port = (int)arrhq["port"];
		mdconfig.username= (string)arrhq["username"];
		mdconfig.passwd= (string)arrhq["password"];
		mdconfig.topic= (string)arrhq["topic"];
		
		mdconfig.bSubsMarketdata = false;
		mdconfig.bSubsRfq = false;
		string bsubsmd= (string)arrhq["subsmktdata"];
		string bsubsrfq = (string)arrhq["subsrfq"];
		
		if (bsubsmd=="true")
		{
			mdconfig.bSubsMarketdata = true;
		}
		
		if (bsubsrfq=="true")
		{
			mdconfig.bSubsRfq = true;
		}

		_mdSourceConfigs.push_back(mdconfig);

        if(mdconfig.sourceId == 16)
	        _marketdataSourceMap[16] = new MarketDataSourceTcpshm(mdconfig.username + getLocalTimeSec());
		LOG4CPLUS_INFO(_logger, "加载行情源: " << mdconfig.sourceDes << ", Addr:" << mdconfig.addr <<", Port:"<< mdconfig.port);
	}
}

IMarketdataSource* MarketDataService::getMarketDataSource(int sourceid)
{
	auto it = _marketdataSourceMap.find(sourceid);
	if (it != _marketdataSourceMap.end())
	{
		return it->second;
	}
	else
	{
		return nullptr;
	}
}

void MarketDataService::initialize()
{
	try
	{
		loadMarketDataConfig();
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "加载行情源配置文件出错" << e.what());
		
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "加载行情源配置文件出错.异常信息:无.");
	}
}

void MarketDataService::restart()
{
	stop();
	start();
}

void MarketDataService::start()
{
	try
	{
		for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
		{
			MarketDataConfig mdconfig = _mdSourceConfigs[i];

			IMarketdataSource *pMdSource = getMarketDataSource(mdconfig.sourceId);

			if (pMdSource)
			{
				pMdSource->registerMdSourceListener(this);
                
				pMdSource->startHQ(mdconfig);
			}
		}
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务启动出现异常" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务启动出现异常.异常信息:无.");
	}
}

void MarketDataService::stop()
{
	try
	{
		for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
		{
			MarketDataConfig mdconfig = _mdSourceConfigs[i];

			IMarketdataSource *pMdSource = getMarketDataSource(mdconfig.sourceId);

			if (pMdSource)
			{
				pMdSource->stopHQ();
			}
		}
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务停止出现异常" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务停止出现异常.异常信息:无.");
	}
}

InstrumentTradingStatus MarketDataService::getTradingStatus(ExchangeId exchangeId_, string underlyingId_)
{
	shared_lock<shared_mutex> lck(_tradingStatusMutex);
	auto it = _tradingStatusByUnderlying.find(underlyingId_);
	if (it != _tradingStatusByUnderlying.end())
	{
		return it->second;
	}
	else
	{
		auto it2 = _tradingStatusByExchange.find(exchangeId_);
		if (it2 != _tradingStatusByExchange.end())
		{
			return it2->second;
		}
		else
		{
			return InstrumentTradingStatus::Unknown;
		}
	}
}

void MarketDataService::setTradingStatus(string underlyingId_, ExchangeId exchangeId_, InstrumentTradingStatus tradingStatus_)
{
	unique_lock<shared_mutex> lck(_tradingStatusMutex);
	if (underlyingId_ == "")
	{
		_tradingStatusByExchange[exchangeId_] = tradingStatus_;
	}
	else
	{
		_tradingStatusByUnderlying[underlyingId_] = tradingStatus_;
	}
}

void MarketDataService::onAddInstrument(Instrument const& instrument_)
{
	char instrumentId[32];
	strcpy(instrumentId, instrument_.instrumentId);
	char* ppInstrumentId[1];
	ppInstrumentId[0] = instrumentId;

	for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
	{
		MarketDataConfig mdconfig = _mdSourceConfigs[i];

		IMarketdataSource *pMdSource = getMarketDataSource(mdconfig.sourceId);

		if (pMdSource)
		{
			if (mdconfig.bSubsMarketdata)
			{
				pMdSource->subsMarketData(ppInstrumentId,1);
			}

			if (mdconfig.bSubsRfq)
			{
				pMdSource->subsRequestForQuote(ppInstrumentId, 1);
			}
		}
	}

	unique_lock<shared_mutex> lck(_marketDataPublisherMutex);
	_marketDataPublisher.try_emplace(instrument_.instrumentId);
}

void MarketDataService::onRemoveInstrument(Instrument const& instrument_)
{
	char instrumentId[32];
	strcpy(instrumentId, instrument_.instrumentId);
	char* ppInstrumentId[1];
	ppInstrumentId[0] = instrumentId;

	for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
	{
		MarketDataConfig mdconfig = _mdSourceConfigs[i];

		IMarketdataSource *pMdSource = getMarketDataSource(mdconfig.sourceId);

		if (pMdSource)
		{
			if (mdconfig.bSubsMarketdata)
			{
				pMdSource->unsubsMarketData(ppInstrumentId, 1);
			}

			if (mdconfig.bSubsRfq)
			{
				pMdSource->unsubsRequestForQuote(ppInstrumentId, 1);
			}
		}
	}

	unique_lock<shared_mutex> lck(_marketDataPublisherMutex);
	_marketDataPublisher.erase(instrument_.instrumentId);
}

bool MarketDataService::unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_)
{
	LOG4CPLUS_INFO(_logger, "准备取消注册询价请求事件回调……");
	auto it = find(_pQuoteRequestListeners.begin(), _pQuoteRequestListeners.end(), pQuoteRequestListener_);
	if (it != _pQuoteRequestListeners.end())
	{
		*it = nullptr;
		LOG4CPLUS_INFO(_logger, "已成功取消注册询价请求事件回调函数！");
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "无法取消注册询价请求事件回调函数！");
		return false;
	}
}

bool MarketDataService::registerQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_)
{
	LOG4CPLUS_INFO(_logger, "准备注册询价请求事件回调……");
	if (pQuoteRequestListener_ != nullptr)
	{
		size_t currentSize = _quoteRequestListenerSize++;
		if (currentSize >= _pQuoteRequestListeners.size())
		{
			LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
			return false;
		}
		_pQuoteRequestListeners[currentSize] = pQuoteRequestListener_;
		LOG4CPLUS_INFO(_logger, "询价请求事件回调函数注册成功！");
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "询价请求事件回调函数无法注册！因为回调函数指针是空！");
		return false;
	}
}

void MarketDataService::subscribeMarketData(MarketDataSubscriber subscriber_, string const& instrumentId_)
{
	if (!subscriber_) return;
	shared_lock<shared_mutex> lck(_marketDataPublisherMutex);
	auto it = _marketDataPublisher.find(instrumentId_);
	if (it == _marketDataPublisher.end())
	{
		return;
	}
	auto& marketDataPublisher = it->second;
	lck.unlock();
	marketDataPublisher.addSubscriber(subscriber_);
	subscriber_->onMessage(marketDataPublisher.getSnapshot());
}

void MarketDataService::subscribeMarketData(MarketDataSubscriber subscriber_)
{
	if (!subscriber_) return;
	shared_lock<shared_mutex> lck(_marketDataPublisherMutex);
	for (auto &pair : _marketDataPublisher)
	{
		auto& marketDataPublisher = pair.second;
		marketDataPublisher.addSubscriber(subscriber_);
		subscriber_->onMessage(marketDataPublisher.getSnapshot());
	}
}

void MarketDataService::unsubscribeMarketData(MarketDataSubscriber subscriber_, string const& instrumentId_)
{
	if (!subscriber_) return;
	shared_lock<shared_mutex> lck(_marketDataPublisherMutex);
	auto it = _marketDataPublisher.find(instrumentId_);
	if (it == _marketDataPublisher.end())
	{
		return;
	}
	auto& marketDataPublisher = it->second;
	lck.unlock();
	marketDataPublisher.removeSubscriber(subscriber_);
}

void MarketDataService::unsubscribeMarketData(MarketDataSubscriber subscriber_)
{
	if (!subscriber_) return;
	shared_lock<shared_mutex> lck(_marketDataPublisherMutex);
	for (auto &pair : _marketDataPublisher)
	{
		auto& marketDataPublisher = pair.second;
		marketDataPublisher.removeSubscriber(subscriber_);
	}
}

void MarketDataService::publishMarketData(Instrument const& instrument_)
{
	MarketData marketData;
	marketData.instrumentId = instrument_.instrumentId;

	if (instrument_.bid1VolumeOnMarket > 0)
		marketData.bids[0] = { static_cast<PriceType>(instrument_.bid1PriceOnMarket), static_cast<VolumeType>(instrument_.bid1VolumeOnMarket) };
	if (instrument_.bid2VolumeOnMarket > 0)
		marketData.bids[1] = { static_cast<PriceType>(instrument_.bid2PriceOnMarket), static_cast<VolumeType>(instrument_.bid2VolumeOnMarket) };
	if (instrument_.bid3VolumeOnMarket > 0)
		marketData.bids[2] = { static_cast<PriceType>(instrument_.bid3PriceOnMarket), static_cast<VolumeType>(instrument_.bid3VolumeOnMarket) };
	if (instrument_.bid4VolumeOnMarket > 0)
		marketData.bids[3] = { static_cast<PriceType>(instrument_.bid4PriceOnMarket), static_cast<VolumeType>(instrument_.bid4VolumeOnMarket) };
	if (instrument_.bid5VolumeOnMarket > 0)
		marketData.bids[4] = { static_cast<PriceType>(instrument_.bid5PriceOnMarket), static_cast<VolumeType>(instrument_.bid5VolumeOnMarket) };
	if (instrument_.ask1VolumeOnMarket > 0)
		marketData.asks[0] = { static_cast<PriceType>(instrument_.ask1PriceOnMarket), static_cast<VolumeType>(instrument_.ask1VolumeOnMarket) };
	if (instrument_.ask2VolumeOnMarket > 0)
		marketData.asks[1] = { static_cast<PriceType>(instrument_.ask2PriceOnMarket), static_cast<VolumeType>(instrument_.ask2VolumeOnMarket) };
	if (instrument_.ask3VolumeOnMarket > 0)
		marketData.asks[2] = { static_cast<PriceType>(instrument_.ask3PriceOnMarket), static_cast<VolumeType>(instrument_.ask3VolumeOnMarket) };
	if (instrument_.ask4VolumeOnMarket > 0)
		marketData.asks[3] = { static_cast<PriceType>(instrument_.ask4PriceOnMarket), static_cast<VolumeType>(instrument_.ask4VolumeOnMarket) };
	if (instrument_.ask5VolumeOnMarket > 0)
		marketData.asks[4] = { static_cast<PriceType>(instrument_.ask5PriceOnMarket), static_cast<VolumeType>(instrument_.ask5VolumeOnMarket) };

	marketData.lastPriceOnMarket = static_cast<PriceType>(instrument_.lastPriceOnMarket);
	marketData.upperLimit = static_cast<PriceType>(instrument_.upperLimit);
	marketData.lowerLimit = static_cast<PriceType>(instrument_.lowerLimit);
	marketData.tradedVolume = static_cast<VolumeType>(instrument_.marketVolume);
	marketData.turnover = instrument_.marketTurnover;
	marketData.tradingStatus = instrument_.tradingStatus;
	
	LOG4CPLUS_INFO(_logger, "MarketData[" << toString(marketData) << "]");

	shared_lock<shared_mutex> lck(_marketDataPublisherMutex);
	auto it = _marketDataPublisher.find(instrument_.instrumentId);
	if (it == _marketDataPublisher.end())
	{
		return;
	}
	auto& marketDataPublisher = it->second;
	lck.unlock();
	marketDataPublisher.setSnapshot(marketData);
	marketDataPublisher.publish(marketData);
}

void MarketDataService::onRtnMarketData(const SourceMarketDataDef& nMktdata)
{
	try
	{
		if (!InstrumentManager::getInstance().isReady()) return;

		//LOG4CPLUS_INFO(_logger, "instr:" << nMktdata.instrumentId << " price:" << nMktdata.lastprice <<" time:" << nMktdata.lastupdateTime.c_str());
		
		Instrument* instruments = InstrumentManager::getInstance().getInstruments();
		int instrumentIndex = hashInstrumentId(nMktdata.instrumentId);
		if (instrumentIndex < 0) return;
		auto &instrument = instruments[instrumentIndex];
		int multiplier = instrument.minTickMultiplier;

		instrument.followMarketDataRefreshFlag = true;

		if (nMktdata.bidvolumes[0] > 0)
		{
			instrument.bid1PriceOnMarket = (int64_t)(multiplier * nMktdata.bidprices[0] + 0.5);
			instrument.bid1VolumeOnMarket = nMktdata.bidvolumes[0];
		}
		else
		{
			instrument.bid1PriceOnMarket = 0;
			instrument.bid1VolumeOnMarket = 0;
		}
		if (instrument.bid1PriceOnMarket == 0)
		{
			instrument.bid1PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.askvolumes[0] > 0)
		{
			instrument.ask1PriceOnMarket = (int64_t)(multiplier * nMktdata.askprices[0] + 0.5);
			instrument.ask1VolumeOnMarket = nMktdata.askvolumes[0];
		}
		else
		{
			instrument.ask1PriceOnMarket = 0;
			instrument.ask1VolumeOnMarket = 0;
		}
		if (instrument.ask1PriceOnMarket == 0)
		{
			instrument.ask1PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.bidvolumes[1] > 0)
		{
			instrument.bid2PriceOnMarket = (int64_t)(multiplier * nMktdata.bidprices[1] + 0.5);
			instrument.bid2VolumeOnMarket = nMktdata.bidvolumes[1];
		}
		else
		{
			instrument.bid2PriceOnMarket = 0;
			instrument.bid2VolumeOnMarket = 0;
		}
		if (instrument.bid2PriceOnMarket == 0)
		{
			instrument.bid2PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.askvolumes[1] > 0)
		{
			instrument.ask2PriceOnMarket = (int64_t)(multiplier * nMktdata.askprices[1] + 0.5);
			instrument.ask2VolumeOnMarket = nMktdata.askvolumes[1];
		}
		else
		{
			instrument.ask2PriceOnMarket = 0;
			instrument.ask2VolumeOnMarket = 0;
		}
		if (instrument.ask2PriceOnMarket == 0)
		{
			instrument.ask2PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.bidvolumes[2] > 0)
		{
			instrument.bid3PriceOnMarket = (int64_t)(multiplier * nMktdata.bidprices[2] + 0.5);
			instrument.bid3VolumeOnMarket = nMktdata.bidvolumes[2];
		}
		else
		{
			instrument.bid3PriceOnMarket = 0;
			instrument.bid3VolumeOnMarket = 0;
		}
		if (instrument.bid3PriceOnMarket == 0)
		{
			instrument.bid3PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.askvolumes[2] > 0)
		{
			instrument.ask3PriceOnMarket = (int64_t)(multiplier * nMktdata.askprices[2] + 0.5);
			instrument.ask3VolumeOnMarket = nMktdata.askvolumes[2];
		}
		else
		{
			instrument.ask3PriceOnMarket = 0;
			instrument.ask3VolumeOnMarket = 0;
		}
		if (instrument.ask3PriceOnMarket == 0)
		{
			instrument.ask3PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.bidvolumes[3] > 0)
		{
			instrument.bid4PriceOnMarket = (int64_t)(multiplier * nMktdata.bidprices[3] + 0.5);
			instrument.bid4VolumeOnMarket = nMktdata.bidvolumes[3];
		}
		else
		{
			instrument.bid4PriceOnMarket = 0;
			instrument.bid4VolumeOnMarket = 0;
		}
		if (instrument.bid4PriceOnMarket == 0)
		{
			instrument.bid4PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.askvolumes[3] > 0)
		{
			instrument.ask4PriceOnMarket = (int64_t)(multiplier * nMktdata.askprices[3] + 0.5);
			instrument.ask4VolumeOnMarket = nMktdata.askvolumes[3];
		}
		else
		{
			instrument.ask4PriceOnMarket = 0;
			instrument.ask4VolumeOnMarket = 0;
		}
		if (instrument.ask4PriceOnMarket == 0)
		{
			instrument.ask4PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.bidvolumes[4] > 0)
		{
			instrument.bid5PriceOnMarket = (int64_t)(multiplier * nMktdata.bidprices[4] + 0.5);
			instrument.bid5VolumeOnMarket = nMktdata.bidvolumes[4];
		}
		else
		{
			instrument.bid5PriceOnMarket = 0;
			instrument.bid5VolumeOnMarket = 0;
		}
		if (instrument.bid5PriceOnMarket == 0)
		{
			instrument.bid5PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.askvolumes[4] > 0)
		{
			instrument.ask5PriceOnMarket = (int64_t)(multiplier * nMktdata.askprices[4] + 0.5);
			instrument.ask5VolumeOnMarket = nMktdata.askvolumes[4];
		}
		else
		{
			instrument.ask5PriceOnMarket = 0;
			instrument.ask5VolumeOnMarket = 0;
		}
		if (instrument.ask5PriceOnMarket == 0)
		{
			instrument.ask5PriceOnMarket = numeric_limits<int64_t>::lowest();
		}

		if (nMktdata.upperLimit > 0.0)
		{
			instrument.upperLimit = (int64_t)(multiplier * nMktdata.upperLimit + 0.5);
		}
		if (nMktdata.lowerLimit > 0.0)
		{
			instrument.lowerLimit = (int64_t)(multiplier * nMktdata.lowerLimit + 0.5);
		}
		
		if ( nMktdata.preclosePrice>0.0)
		{
			instrument.preclosePrice = (int)(multiplier * nMktdata.preclosePrice + 0.5);
		}
		if (nMktdata.presettlePrice > 0.0)
		{
			instrument.presettlePrice = (int)(multiplier * nMktdata.presettlePrice + 0.5);
		}

		if (nMktdata.tradedVolume > 0)
		{
			instrument.marketVolume = nMktdata.tradedVolume;
		}
		if (nMktdata.turnover > 0.0)
		{
			instrument.marketTurnover = nMktdata.turnover;
		}
		if (nMktdata.lastprice > 0)
		{
			instrument.lastPriceOnMarket = (int)(multiplier * nMktdata.lastprice + 0.5);
		}

		if (nMktdata.tradingStatus!= InstrumentTradingStatus::Unknown)
		{
			instrument.tradingStatus = nMktdata.tradingStatus;
		}

		publishMarketData(instrument);
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因未知！");
	}
}

void MarketDataService::onRtnForQuoteData(const QuoteRequest& nRfqdata)
{
	try
	{
		LOG4CPLUS_INFO(_logger, "QuoteRequest[" << nRfqdata << "]");
		QuoteService::getInstance().pushQuoteRequest(nRfqdata);

		for (int i = 0; i < _quoteRequestListenerSize; ++i)
		{
			IQuoteRequestListener* pQuoteRequestListener = _pQuoteRequestListeners[i];
			if (pQuoteRequestListener)
				pQuoteRequestListener->onQuoteRequest(nRfqdata);
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "询价消息处理出错！原因未知！");
	}
}
