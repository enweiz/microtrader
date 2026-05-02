#pragma once

#include "MarketData/IMarketDataSourceListener.h"
#include "MarketData/IMarketdataSource.h"

#include "ThostFtdcUserApiStruct.h"
#include "ommglobals.h"
#include "functions.h"
#include "IQuoteRequestListener.h"
#include "MessagePublisher.h"
#include "LockFreeQueue.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

// 大数组新增
#include "BroadcastChannel.h"
#include "ShmBroadcastChannel.h"

#include <atomic>
#include <regex>
#include <mutex>
#include <condition_variable>
#include <shared_mutex>
#include <vector>
#include <future>

using namespace std;

// 由于行情订阅要求合约代码故此服务依赖于InstrumentManager初始化
// 行情数组的大小待评估 各个交易所每日的行情数量
class MarketDataService :
	public IMarketdataSourceListener,
	public BroadcastChannel<MarketData, 1 << 26>
	// 新增继承BroadcastChannel MarketDataService就成为了数据源，并提供消费者接口
	// 从各个行情源收行情 入大数组 提供消费者接口消费数据
{
    using MarketDataChannel = ShmBroadcastChannel<MarketData, 1 << 23>;
    struct BroadcastChannelName
    {
        std::string name;
        bool isfuture = true;
        MarketDataChannel* pChannel = nullptr;
        ShmBroadcastChannel<MarketData, 1 << 23>::Reader reader;
    };
private:
	log4cplus::Logger _logger;

	unordered_map<int, IMarketdataSource*> _marketdataSourceMap;
	vector<MarketDataConfig> _mdSourceConfigs;

	unordered_map<string, InstrumentTradingStatus> _tradingStatusByUnderlying;
	unordered_map<ExchangeId, InstrumentTradingStatus> _tradingStatusByExchange;
	mutable shared_mutex _tradingStatusMutex;

	//询价监听对象
	array<IQuoteRequestListener*, MAX_MESSAGE_LISTENER_NUM> _pQuoteRequestListeners{};
	std::atomic<int> _quoteRequestListenerSize{ 0 };

	// 剔除自己的单后的行情数据
	std::unique_ptr<MarketData[]> _marketDataNoSelfOrderArray;
	int _numOfMarketDataNoSelfOrder = 0;
    bool _isSnap = false;
    // BroadcastChannel begin
    bool _enableBroadcast = false;
    bool _isMulticastRunning = true;
    std::future<void> _multicastMarketDataFuture;
    std::future<void> _marketDataTimeOutFuture;
	uint64_t _mdTimeStamp = 0;
    std::vector<BroadcastChannelName> shmNames;
    // BroadcastChannel end
private:
	MarketDataService();
	virtual ~MarketDataService();

	void initMaketDataSource();
	void loadMarketDataConfig();
    IMarketdataSource* getMarketDataSource(int sourceid);

public:
	static MarketDataService& getInstance();
	// Singleton Implementation
	void operator=(MarketDataService const&) = delete;
	MarketDataService(MarketDataService const&) = delete;

	void initialize();
	bool start();
	void stop();
	void restart();
    void runReadBroadcastChannel();
    void runMarketDataTimeOut();
    void handleMd(const MarketData* pMd);

	InstrumentTradingStatus getTradingStatus(ExchangeId exchangeId_, string underlyingId_);
	void setTradingStatus(string underlyingId_, ExchangeId exchangeId_, InstrumentTradingStatus tradingStatus_);

	bool registerQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);
	bool unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_);

	void onAddInstrument(Instrument const& instrument);
	void onRemoveInstrument(Instrument const& instrument);

	// cffex新增
	void updateDynamicBase(BaseInfo* pBaseInfo_);
	PriceType getImbaMid(PriceType bidPrice1_, VolumeType bidVolume1_, PriceType askPrice1_, VolumeType askVolume1_, double step_, PriceType tickSize_);
	// cffex新增end

public:
	//实现 IMarketdataSourceListener接口
	virtual void onRtnMarketData(const SourceMarketDataDef& nMktdata);
	virtual void onRtnMarketData(const SourceMarketDataDefMD& nMktdata);

	virtual void onRtnForQuoteData(const QuoteRequest& nRfqdata);
};
