#pragma once

#include "MarketData/IMarketDataSourceListener.h"
#include "MarketData/IMarketdataSource.h"

#include "ThostFtdcUserApiStruct.h"
#include "ommglobals.h"
#include "functions.h"
//#include "JNIManager.h"
#include "IQuoteRequestListener.h"
#include "MessagePublisher.h"
#include "LockFreeMPMCQueue.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

#include <atomic>
#include <regex>
#include <mutex>
#include <condition_variable>
#include <shared_mutex>
#include <vector>

using namespace std;

constexpr int MaxMarketDataLevel = 5;

struct PriceVolume
{
	PriceType price = 0;
	VolumeType volume = 0;
};

struct MarketData
{
	std::string instrumentId;
	std::array<std::optional<PriceVolume>, MaxMarketDataLevel> bids{};
	std::array<std::optional<PriceVolume>, MaxMarketDataLevel> asks{};
	PriceType lastPriceOnMarket = 0;
	PriceType lowerLimit = 0;
	PriceType upperLimit = 0;
	VolumeType tradedVolume = 0;
	MoneyType turnover = 0;
	InstrumentTradingStatus tradingStatus = InstrumentTradingStatus::Unknown;
};

std::string toString(MarketData const& marketData);

// 由于行情订阅要求合约代码故此服务依赖于InstrumentManager初始化
class MarketDataService: public IMarketdataSourceListener
{
	using MarketDataSubscriber = MessageSubscriber<MarketData>*;

private:
	log4cplus::Logger _logger;

	unordered_map<int, IMarketdataSource*> _marketdataSourceMap;
	vector<MarketDataConfig> _mdSourceConfigs;


	unordered_map<string, InstrumentTradingStatus> _tradingStatusByUnderlying;
	unordered_map<ExchangeId, InstrumentTradingStatus> _tradingStatusByExchange;
	mutable shared_mutex _tradingStatusMutex;

	//行情发布对象
	unordered_map<string, MessagePublisher<MarketData>> _marketDataPublisher;
	mutable shared_mutex _marketDataPublisherMutex;

	//询价监听对象
	array<IQuoteRequestListener*, MAX_MESSAGE_LISTENER_NUM> _pQuoteRequestListeners{};
	std::atomic<int> _quoteRequestListenerSize{0};

private:
	MarketDataService();
	virtual ~MarketDataService();

	void initMaketDataSource();
	void loadMarketDataConfig();
	IMarketdataSource* getMarketDataSource(int sourceid);
	void publishMarketData(Instrument const& instrument_);

public:
	static MarketDataService& getInstance();
	// Singleton Implementation
	void operator=(MarketDataService const&) = delete;
	MarketDataService(MarketDataService const&) = delete;

    void initialize();
	void start();
	void stop();
	void restart();
	
	InstrumentTradingStatus getTradingStatus(ExchangeId exchangeId_,string underlyingId_);
	void setTradingStatus(string underlyingId_, ExchangeId exchangeId_, InstrumentTradingStatus tradingStatus_);

	bool registerQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);
	bool unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);

	void subscribeMarketData(MarketDataSubscriber subscriber_, std::string const& instrumentId_);
	void subscribeMarketData(MarketDataSubscriber subscriber_);
	void unsubscribeMarketData(MarketDataSubscriber subscriber_, std::string const& instrumentId_);
	void unsubscribeMarketData(MarketDataSubscriber subscriber_);

	void onAddInstrument(Instrument const& instrument);
	void onRemoveInstrument(Instrument const& instrument);

public:
	//实现 IMarketdataSourceListener接口
	virtual void onRtnMarketData(const SourceMarketDataDef& nMktdata);

	virtual void onRtnForQuoteData(const QuoteRequest& nRfqdata);
};