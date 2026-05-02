#include "MarketDataService.h"
#include "InstrumentManager.h"
#include "OptionPricingUtility.h"
#include "DatabaseManager.h"
#include "EsunnyService.h"
#include "TradingTimeManager.h"
#include "ClientService.h"
#include "OrderService.h"

#include "configuru.hpp"

#if (defined _USE_CTP) || (defined _USE_CTP_MINI2)
#include "MarketData/MarketDataSourceCtp.h"
#endif

#if (defined _USE_ESUNNY) || (defined _USE_ESUNNY_V10)  
#include "MarketData/MarketDataSourceEsunny.h"
#endif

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
using namespace std::chrono;

MarketDataService& MarketDataService::getInstance()
{
	static MarketDataService instance;
	return instance;
}

MarketDataService::MarketDataService() : _marketDataNoSelfOrderArray(new MarketData[MAX_INSTRUMENT_NUM])
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));

    if (OMM_INFO_LOG_LEVEL == MARKETDATA_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    }
    else if (OMM_WARN_LOG_LEVEL == MARKETDATA_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    }
    else if (OMM_ERROR_LOG_LEVEL == MARKETDATA_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    }
    else if (OMM_FATAL_LOG_LEVEL == MARKETDATA_LOG_LEVEL)
    {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    }
    else
    {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }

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
#if (defined _USE_CTP) || (defined _USE_CTP_MINI2)
	_marketdataSourceMap[2] = new MarketDataSourceCtp();
    _marketdataSourceMap[8] = new MarketDataSourceDceLevel2();
	//_marketdataSourceMap[16] = new MarketDataSourceTcpshm();
	_marketdataSourceMap[32] = new MarketDataSourceCtp();
#endif

#if (defined _USE_ESUNNY) || (defined _USE_ESUNNY_V10)  
	_marketdataSourceMap[4] = new MarketDataSourceEsunny();
#endif

}

void MarketDataService::loadMarketDataConfig()
{
	auto cfg = configuru::parse_file("configmarketdata.json", configuru::FORGIVING);

    if(cfg.has_key("broadcast")){
        for(auto& shmname : cfg["broadcast"].as_array()){
            string enable_broadcast = (string)shmname["enable"];
            if (enable_broadcast == "true" || enable_broadcast == "TRUE") {
                BroadcastChannelName bcName;
                bcName.name = (string)shmname["shmname"];
                string isFuture = (string)shmname["isfuture"];
                if (isFuture == "true" || isFuture == "TRUE") {
                    bcName.isfuture = true;
                }else{
                    bcName.isfuture = false;
                }
                shmNames.push_back(bcName);
                _enableBroadcast = true;
                LOG4CPLUS_WARN(_logger, "name:" << bcName.name << " " << bcName.isfuture);
            }
        }
    }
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
		mdconfig.username = (string)arrhq["username"];
		mdconfig.passwd = (string)arrhq["password"];
		mdconfig.topic = (string)arrhq["topic"];

		mdconfig.bSubsMarketdata = false;
		mdconfig.bSubsRfq = false;
		string bsubsmd = (string)arrhq["subsmktdata"];
		string bsubsrfq = (string)arrhq["subsrfq"];

		if (bsubsmd == "true")
		{
			mdconfig.bSubsMarketdata = true;
		}

		if (bsubsrfq == "true")
		{
			mdconfig.bSubsRfq = true;
		}

		_mdSourceConfigs.push_back(mdconfig);

		if (mdconfig.sourceId == 16)
			_marketdataSourceMap[16] = new MarketDataSourceTcpshm(mdconfig.username + getLocalTimeSec(), mdconfig.username);
		LOG4CPLUS_WARN(_logger, "加载行情源: " << mdconfig.sourceDes << ", Addr:" << mdconfig.addr << ", Port:" << mdconfig.port);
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
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "加载行情源配置文件出错" << e.what());
		throw InternalErrorCode::MARKET_DATA_INIT_FAILURE;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "加载行情源配置文件出错.异常信息:无.");
		throw InternalErrorCode::MARKET_DATA_INIT_FAILURE;
	}
}

void MarketDataService::restart()
{
	stop();
	start();
}

bool MarketDataService::start()
{
    if(_enableBroadcast)
    {
        for(auto &bc : shmNames){
            int fd = shm_open(bc.name.c_str(), O_RDONLY, 0);
            if (fd < 0){
                LOG4CPLUS_ERROR(_logger, "shm open failed." << bc.name);
                stop();
                return false;
            }
            size_t len = sizeof(MarketDataChannel);
            void* addr = mmap(0, len, PROT_READ | PROT_EXEC, MAP_SHARED, fd, 0);
            if (!addr){
                LOG4CPLUS_ERROR(_logger, "invalid mmap address.");
                stop();
                return false;
            } 
            bc.pChannel = static_cast<MarketDataChannel*>(addr);
            bc.reader = bc.pChannel->getReader();
            LOG4CPLUS_WARN(_logger, "name:" << bc.name << " " << bc.isfuture);
        }
        _multicastMarketDataFuture = std::async(std::launch::async, &MarketDataService::runReadBroadcastChannel, this);
        _marketDataTimeOutFuture = std::async(std::launch::async, &MarketDataService::runMarketDataTimeOut,this);
    }
	try
	{
		for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
		{
			MarketDataConfig mdconfig = _mdSourceConfigs[i];

			IMarketdataSource* pMdSource = getMarketDataSource(mdconfig.sourceId);

			if (pMdSource)
			{
				pMdSource->registerMdSourceListener(this);

				pMdSource->startHQ(mdconfig);
				//订阅firstpacket
				char* ppInstrumentId[1];
                char first[31] = "firstpacket";
				ppInstrumentId[0] = first;
				pMdSource->subsMarketData(ppInstrumentId, 1);
			}
		}
        return true;
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务启动出现异常" << e.what());
		throw InternalErrorCode::MARKET_DATA_INIT_FAILURE;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情服务启动出现异常.异常信息:无.");
		throw InternalErrorCode::MARKET_DATA_INIT_FAILURE;
	}
}

void MarketDataService::runMarketDataTimeOut()
{
    InstrumentTradingStatus _lastTradingStatus = InstrumentTradingStatus::Unknown;
    while (_isMulticastRunning){
        sleep(2);
        InstrumentTradingStatus _tradingStatus = InstrumentTradingStatus::Unknown;
        for (auto& pair : _tradingStatusByUnderlying){
            if(pair.second == InstrumentTradingStatus::Trading){
                _tradingStatus = InstrumentTradingStatus::Trading;
            }
        }
        if(_tradingStatus != InstrumentTradingStatus::Trading || _lastTradingStatus != InstrumentTradingStatus::Trading) {
            _lastTradingStatus = _tradingStatus;
            continue;
        }
        _lastTradingStatus = _tradingStatus;
        uint64_t timeStamp = getNowTimeNs();
        uint64_t mdTimeStamp = _mdTimeStamp;
        if( (timeStamp > mdTimeStamp) &&(timeStamp - mdTimeStamp > 2000000000)){ 
            LOG4CPLUS_INFO(_logger, "BroadcastChannel Disconnected");
            cout << "BroadcastChannel 行情超时断开!" << timeStamp << " " << _mdTimeStamp << endl;
            ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
            break;
        }
    }
}

void MarketDataService::runReadBroadcastChannel()
{
    if (MD_SERVICE_CPU_AFFINITY_NUM > 0) cpupin(MD_SERVICE_CPU_AFFINITY_NUM);
    for(auto &bc : shmNames){
        if (auto pMd = bc.reader.readLast(); pMd){
            handleMd(pMd);
        }
    }
    while (_isMulticastRunning){
        for(auto &bc : shmNames){
            if(bc.isfuture == true){
                auto pMd = bc.reader.read();
                while(pMd){
                    handleMd(pMd);
                    pMd = bc.reader.read();
                }
           }else{
                if (auto pMd = bc.reader.read(); pMd){
                    handleMd(pMd);
                }
           }
        }
    }
    LOG4CPLUS_INFO(_logger, "BroadcastChannel End!");
}

void MarketDataService::handleMd(const MarketData* pMd)
{
	if (!InstrumentManager::getInstance().isReady() || pMd == nullptr) return;
    if (ENABLE_FIRST_PACKET){
        if (strcmp(pMd->instrumentId, "firstpacket") == 0) {
            write([&](MarketData& marketData)
                {
                    STRNCPY(marketData.instrumentId, pMd->instrumentId, sizeof(marketData.instrumentId));
                });
            return;
        }
    }
    _mdTimeStamp = getNowTimeNs();
    //LOG4CPLUS_ERROR(_logger,"MD:" << pMd->instrumentId << " last:" << pMd->lastPrice << " bid0:" << pMd->bids[0]->price << " bid0v:"  << pMd->bids[0]->volume << " ask:"  << pMd->asks[0]->price << " ask0v:"  << pMd->asks[0]->volume <<  " ask1:"  << pMd->asks[1]->price << " ask1v:"  << pMd->asks[1]->volume << " bid1:"  << pMd->bids[1]->price << " bid1v:"  << pMd->bids[1]->volume  << " delay:" << _mdTimeStamp - pMd->timeStamp);
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    int instrumentIndex = hashInstrumentId(string(pMd->instrumentId));
    if (instrumentIndex < 0) return;

    auto& instrument = instruments[instrumentIndex];

    if (0 != pMd->timeStamp) {
        instrument.marketDataRecvOriginTime = pMd->timeStamp;
    }
    else {
        instrument.marketDataRecvOriginTime = _mdTimeStamp;
    }
    instrument.marketTime = pMd->lastupdateTime;

    if (pMd->upperLimitPrice > 0.0) {
        instrument.upperLimit = pMd->upperLimitPrice;
    }
    if (pMd->lowerLimitPrice > 0.0) {
        instrument.lowerLimit = pMd->lowerLimitPrice;
    }

    if (pMd->preclosePrice > 0.0) {
        instrument.preclosePrice = pMd->preclosePrice;
    }
    if (pMd->presettlePrice > 0.0) {
        instrument.presettlePrice = pMd->presettlePrice;
    }

    if (pMd->totalPosition > 0) {
        instrument.marketTotalPos = pMd->totalPosition;
    }

    write([&](MarketData& marketData)
    {
        for(int i = 0;i < 5;i++)
        {
			marketData.bids[i] = PriceVolume();
			marketData.asks[i] = PriceVolume();
            //marketData = *pMd;
			if (pMd->bids[i]->volume > 0){
				marketData.bids[i]->price = pMd->bids[i]->price;
				marketData.bids[i]->volume = pMd->bids[i]->volume;
			} else {
				marketData.bids[i]->price = 0;
				marketData.bids[i]->volume = 0;
			}

			if (marketData.bids[i]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[i]->price = NAN;
			}

			if (pMd->asks[i]->volume > 0){
				marketData.asks[i]->price = pMd->asks[i]->price;
				marketData.asks[i]->volume = pMd->asks[i]->volume;
			} else {
				marketData.asks[i]->price = 0;
				marketData.asks[i]->volume = 0;
			}
			if (marketData.asks[i]->price < EPSILON_FOR_EQUALITY_COMPARISON){
				marketData.asks[i]->price = NAN;
			}
        }
        if (pMd->tradedVolume > 0){
            marketData.tradedVolume = pMd->tradedVolume;
        }
        if (pMd->turnover > 0.0){
            marketData.turnover = pMd->turnover;
        }
        if (pMd->lastPrice > 0){
			marketData.lastPrice = pMd->lastPrice;
		}
        
        // pInstrument是在此处进行的赋值
        // 所以行情数据的消费者 应该不需要担心pInstrument 为nullptr的场景
        marketData.pInstrument = &instrument;
        //marketData.timeStamp = std::chrono::steady_clock::now();
        marketData.timeStamp = _mdTimeStamp;
        // 期权进行上一幅行情的保存
        if (!RISK_FUTURE_MODE)
        {
            if (instrument.pMarketData != nullptr)
            {
                // 保留一下上一幅行情
                instrument.pLastMarketData = instrument.pMarketData;
            }
        }
        // 期权进行上一幅行情的保存 end
        
        instrument.pMarketData = &marketData;

        // 期权进行动态base的计算
        if (!RISK_FUTURE_MODE)
        {
            if (auto pBaseInfo = marketData.pInstrument->pBaseInfo; pBaseInfo)
            {
                updateDynamicBase(pBaseInfo);
            }
        }
        //LOG4CPLUS_ERROR(_logger,"MD:" << marketData.instrumentId << " last:" << marketData.lastPrice << " bid0:" << marketData.bids[0]->price << " bid0v:"  << marketData.bids[0]->volume << " ask:"  << marketData.asks[0]->price << " ask0v:"  << marketData.asks[0]->volume);
        //LOG4CPLUS_ERROR(_logger,toString(marketData));
    });    
}

void MarketDataService::stop()
{
    if(_enableBroadcast)
    {
        _isMulticastRunning = false;
        if(_multicastMarketDataFuture.valid()) _multicastMarketDataFuture.get();
        if(_marketDataTimeOutFuture.valid()) _marketDataTimeOutFuture.get();
    }
	try
	{
		for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
		{
			MarketDataConfig mdconfig = _mdSourceConfigs[i];

			IMarketdataSource* pMdSource = getMarketDataSource(mdconfig.sourceId);

			if (pMdSource)
			{
				pMdSource->stopHQ();
			}
		}
	}
	catch (const exception& e)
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
	STRCPY(instrumentId, instrument_.instrumentId);
	char* ppInstrumentId[1];
	ppInstrumentId[0] = instrumentId;

	for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
	{
		MarketDataConfig mdconfig = _mdSourceConfigs[i];

		IMarketdataSource* pMdSource = getMarketDataSource(mdconfig.sourceId);

		if (pMdSource)
		{
			if (mdconfig.bSubsRfq)
			{
				pMdSource->subsRequestForQuote(ppInstrumentId, 1);
				//利用询价的CTP行情实例订阅一次再取消订阅，从快照数据中获取所有合约涨跌停价
                if(mdconfig.sourceId == 2 && mdconfig.bSubsMarketdata == false){
                    _isSnap = true;
                    pMdSource->subsMarketData(ppInstrumentId, 1);
                    std::this_thread::sleep_for(std::chrono::microseconds(100));
                    pMdSource->unsubsMarketData(ppInstrumentId, 1);
                }
			}
			if (mdconfig.bSubsMarketdata)
			{
				pMdSource->subsMarketData(ppInstrumentId, 1);
			}
		}
	}
}

void MarketDataService::onRemoveInstrument(Instrument const& instrument_)
{
	char instrumentId[32];
	STRCPY(instrumentId, instrument_.instrumentId);
	char* ppInstrumentId[1];
	ppInstrumentId[0] = instrumentId;

	for (size_t i = 0; i < _mdSourceConfigs.size(); i++)
	{
		MarketDataConfig mdconfig = _mdSourceConfigs[i];

		IMarketdataSource* pMdSource = getMarketDataSource(mdconfig.sourceId);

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
}

bool MarketDataService::unregisterQuoteRequestListener(IQuoteRequestListener* pQuoteRequestListener_)
{
	LOG4CPLUS_WARN(_logger, "准备取消注册询价请求事件回调……");
	auto it = find(_pQuoteRequestListeners.begin(), _pQuoteRequestListeners.end(), pQuoteRequestListener_);
	if (it != _pQuoteRequestListeners.end())
	{
		*it = nullptr;
		LOG4CPLUS_WARN(_logger, "已成功取消注册询价请求事件回调函数！");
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
	LOG4CPLUS_WARN(_logger, "准备注册询价请求事件回调……");
	if (pQuoteRequestListener_ != nullptr)
	{
		size_t currentSize = _quoteRequestListenerSize++;
		if (currentSize >= _pQuoteRequestListeners.size())
		{
			LOG4CPLUS_ERROR(_logger, "委托订阅数量超过设定上限,注册失败,需要增大MAX_MESSAGE_LISTENER_NUM...");
			return false;
		}
		_pQuoteRequestListeners[currentSize] = pQuoteRequestListener_;
		LOG4CPLUS_WARN(_logger, "询价请求事件回调函数注册成功！");
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "询价请求事件回调函数无法注册！因为回调函数指针是空！");
		return false;
	}
}

void MarketDataService::onRtnMarketData(const SourceMarketDataDefMD& nMktdata)
{
	try
	{
		if (!InstrumentManager::getInstance().isReady()) return;

		auto timeStamp = getNowTimeNs();

        if (ENABLE_FIRST_PACKET){
            if (strcmp(nMktdata.instrumentId, "firstpacket") == 0) {
                write([&](MarketData& marketData)
                    {
                        STRNCPY(marketData.instrumentId, nMktdata.instrumentId, sizeof(marketData.instrumentId));
                    });
                return;
            }
        }

		Instrument* instruments = InstrumentManager::getInstance().getInstruments();
		int instrumentIndex = hashInstrumentId(string(nMktdata.instrumentId));
		if (instrumentIndex < 0) return;

		auto& instrument = instruments[instrumentIndex];

        if (0 != nMktdata.localTime) {
		    instrument.marketDataRecvOriginTime = nMktdata.localTime;
        }
        else {
		    instrument.marketDataRecvOriginTime = timeStamp;
        }
		instrument.marketTime = nMktdata.lastupdateTime;

		if (nMktdata.upperLimit > 0.0) {
			instrument.upperLimit = nMktdata.upperLimit;
		}
		if (nMktdata.lowerLimit > 0.0) {
			instrument.lowerLimit = nMktdata.lowerLimit;
		}

		if (nMktdata.preclosePrice > 0.0) {
			instrument.preclosePrice = nMktdata.preclosePrice;
		}
		if (nMktdata.presettlePrice > 0.0) {
			instrument.presettlePrice = nMktdata.presettlePrice;
		}

		if (nMktdata.total_pos_ > 0) {
			instrument.marketTotalPos = nMktdata.total_pos_;
		}

        write([&](MarketData& marketData)
			{
			marketData.bids[0] = PriceVolume();
			marketData.bids[1] = PriceVolume();
			marketData.bids[2] = PriceVolume();
			marketData.bids[3] = PriceVolume();
			marketData.bids[4] = PriceVolume();
			marketData.asks[0] = PriceVolume();
			marketData.asks[1] = PriceVolume();
			marketData.asks[2] = PriceVolume();
			marketData.asks[3] = PriceVolume();
			marketData.asks[4] = PriceVolume();
			// 第0组
			if (nMktdata.bidvolumes0 > 0)
			{
				marketData.bids[0]->price = nMktdata.bidprices0;
				marketData.bids[0]->volume = nMktdata.bidvolumes0;
			} else {
				marketData.bids[0]->price = 0;
				marketData.bids[0]->volume = 0;
			}

			if (marketData.bids[0]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[0]->price = NAN;
			}

			if (nMktdata.askvolumes0 > 0)
			{
				marketData.asks[0]->price = nMktdata.askprices0;
				marketData.asks[0]->volume = nMktdata.askvolumes0;
			} else {
				marketData.asks[0]->price = 0;
				marketData.asks[0]->volume = 0;
			}
			if (marketData.asks[0]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[0]->price = NAN;
			}

			// 第1组
			if (nMktdata.bidvolumes1 > 0)
			{
				marketData.bids[1]->price = nMktdata.bidprices1;
				marketData.bids[1]->volume = nMktdata.bidvolumes1;
			} else {
				marketData.bids[1]->price = 0;
				marketData.bids[1]->volume = 0;
			}

			if (marketData.bids[1]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[1]->price = NAN;
			}

			if (nMktdata.askvolumes1 > 0)
			{
				marketData.asks[1]->price = nMktdata.askprices1;
				marketData.asks[1]->volume = nMktdata.askvolumes1;
			} else {
				marketData.asks[1]->price = 0;
				marketData.asks[1]->volume = 0;
			}
			if (marketData.asks[1]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[1]->price = NAN;
			}

			// 第2组
			if (nMktdata.bidvolumes2 > 0)
			{
				marketData.bids[2]->price = nMktdata.bidprices2;
				marketData.bids[2]->volume = nMktdata.bidvolumes2;
			} else {
				marketData.bids[2]->price = 0;
				marketData.bids[2]->volume = 0;
			}

			if (marketData.bids[2]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[2]->price = NAN;
			}

			if (nMktdata.askvolumes2 > 0)
			{
				marketData.asks[2]->price = nMktdata.askprices2;
				marketData.asks[2]->volume = nMktdata.askvolumes2;
			} else {
				marketData.asks[2]->price = 0;
				marketData.asks[2]->volume = 0;
			}
			if (marketData.asks[2]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[2]->price = NAN;
			}

			// 第3组
			if (nMktdata.bidvolumes3 > 0)
			{
				marketData.bids[3]->price = nMktdata.bidprices3;
				marketData.bids[3]->volume = nMktdata.bidvolumes3;
			} else {
				marketData.bids[3]->price = 0;
				marketData.bids[3]->volume = 0;
			}

			if (marketData.bids[3]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[3]->price = NAN;
			}

			if (nMktdata.askvolumes3 > 0)
			{
				marketData.asks[3]->price = nMktdata.askprices3;
				marketData.asks[3]->volume = nMktdata.askvolumes3;
			} else {
				marketData.asks[3]->price = 0;
				marketData.asks[3]->volume = 0;
			}
			if (marketData.asks[3]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[3]->price = NAN;
			}

			// 第4组
			if (nMktdata.bidvolumes4 > 0)
			{
				marketData.bids[4]->price = nMktdata.bidprices4;
				marketData.bids[4]->volume = nMktdata.bidvolumes4;
			} else {
				marketData.bids[4]->price = 0;
				marketData.bids[4]->volume = 0;
			}

			if (marketData.bids[4]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[4]->price = NAN;
			}

			if (nMktdata.askvolumes4 > 0)
			{
				marketData.asks[4]->price = nMktdata.askprices4;
				marketData.asks[4]->volume = nMktdata.askvolumes4;
			} else {
				marketData.asks[4]->price = 0;
				marketData.asks[4]->volume = 0;
			}
			if (marketData.asks[4]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[4]->price = NAN;
			}

			if (nMktdata.tradedVolume > 0)
			{
				marketData.tradedVolume = nMktdata.tradedVolume;
			}
			if (nMktdata.turnover_ > 0.0)
			{
				marketData.turnover = nMktdata.turnover_;
			}
			if (nMktdata.lastprice > 0)
			{
				marketData.lastPrice = nMktdata.lastprice;
			}

            // 大商所行情收取推导量
            if (ExchangeId::DCE == instrument.exchangeId)
            {
                if (nMktdata.bid_order_count1_ > 0)
                {
                    marketData.bidImplyCount[0] = nMktdata.bid_order_count1_;
                }

                if (nMktdata.bid_order_count2_ > 0)
                {
                    marketData.bidImplyCount[1] = nMktdata.bid_order_count2_;
                }

                if (nMktdata.bid_order_count3_ > 0)
                {
                    marketData.bidImplyCount[2] = nMktdata.bid_order_count3_;
                }

                if (nMktdata.bid_order_count4_ > 0)
                {
                    marketData.bidImplyCount[3] = nMktdata.bid_order_count4_;
                }

                if (nMktdata.bid_order_count5_ > 0)
                {
                    marketData.bidImplyCount[4] = nMktdata.bid_order_count5_;
                }

                if (nMktdata.ask_order_count1_ > 0)
                {
                    marketData.askImplyCount[0] = nMktdata.ask_order_count1_;
                }

                if (nMktdata.ask_order_count2_ > 0)
                {
                    marketData.askImplyCount[1] = nMktdata.ask_order_count2_;
                }

                if (nMktdata.ask_order_count3_ > 0)
                {
                    marketData.askImplyCount[2] = nMktdata.ask_order_count3_;
                }

                if (nMktdata.ask_order_count4_ > 0)
                {
                    marketData.askImplyCount[3] = nMktdata.ask_order_count4_;
                }

                if (nMktdata.ask_order_count5_ > 0)
                {
                    marketData.askImplyCount[4] = nMktdata.ask_order_count5_;
                }
            }

			// pInstrument是在此处进行的赋值
			// 所以行情数据的消费者 应该不需要担心pInstrument 为nullptr的场景
			marketData.pInstrument = &instrument;
			marketData.timeStamp = timeStamp;
			// 期权进行上一幅行情的保存
			if (!RISK_FUTURE_MODE)
			{
				if (instrument.pMarketData != nullptr)
				{
					// 保留一下上一幅行情
					instrument.pLastMarketData = instrument.pMarketData;
				}
			}
			// 期权进行上一幅行情的保存 end
			
			instrument.pMarketData = &marketData;

			// 期权进行动态base的计算
			if (!RISK_FUTURE_MODE)
			{
				if (auto pBaseInfo = marketData.pInstrument->pBaseInfo; pBaseInfo)
				{
					updateDynamicBase(pBaseInfo);
				}
			}
			// 期权进行动态base的计算 end
			});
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

void MarketDataService::updateDynamicBase(BaseInfo* pBaseInfo_)
{
    auto pInstrument = pBaseInfo_->pInstrument;
	if (pInstrument == nullptr) return;
    if (auto pBaseMd = pInstrument->pMarketData; pBaseMd && pBaseMd->bids[0]->volume > 0 &&pBaseMd->asks[0]->volume > 0)
    {
        MarketData const& baseMd_ = *pBaseMd;
        double alpha = pBaseInfo_->dynamicBaseAlpha;
        double beta = pBaseInfo_->dynamicBaseBeta;
        double weight = pBaseInfo_->dynamicBaseWeight;
        VolumeType minVol = pBaseInfo_->dynamicBaseMinVolume;
        int dynamicBaseRefWindow = pBaseInfo_->dynamicBaseRefWindow;
        double step = 0.2;

        PriceType bidPrice1 = baseMd_.bids[0]->price;
        VolumeType bidVolume1 = baseMd_.bids[0]->volume;
        PriceType bidPrice2 = baseMd_.bids[1]->price;
        VolumeType bidVolume2 = baseMd_.bids[1]->volume;
        PriceType askPrice1 = baseMd_.asks[0]->price;
        VolumeType askVolume1 = baseMd_.asks[0]->volume;
        PriceType askPrice2 = baseMd_.asks[1]->price;
        VolumeType askVolume2 = baseMd_.asks[1]->volume;


        // 步骤1
        int direct = 0;
        double refVol = 0;
        if (auto pRefMd = pBaseInfo_->dynamicBaseMdBuffer.get(dynamicBaseRefWindow - 1); pRefMd)
        {
            refVol = (baseMd_.tradedVolume - pRefMd->tradedVolume) / static_cast<double>(dynamicBaseRefWindow);
            if (auto pPrevMd = pBaseInfo_->dynamicBaseMdBuffer.get(0); pPrevMd)
            {
                if (baseMd_.tradedVolume > 0 && isfinite(refVol) && refVol > 0)
                {
                    if (pPrevMd->asks[0]->volume != 0 && baseMd_.lastPrice >= pPrevMd->asks[0]->price)
                    {
                        direct = 1;
                    }
                    else if (pPrevMd->bids[0]->volume != 0 && baseMd_.lastPrice <= pPrevMd->bids[0]->price)
                    {
                        direct = -1;
                    }
                }
            }
        }

        // 步骤2
        double bidThreshold = 0.;
        double askThreshold = 0.;
        if (direct == 1)
        {
            askThreshold = refVol * alpha;
            bidThreshold = refVol * beta;
        }
        else if (direct == -1)
        {
            askThreshold = refVol * beta;
            bidThreshold = refVol * alpha;
        }

        // 步骤3
        bool bidFlag = false;
        bool askFlag = false;
        if (direct != 0 && bidThreshold > 0 && bidVolume1 <= max<double>(bidThreshold, minVol))
        {
            bidFlag = true;
        }
        if (direct != 0 && askThreshold > 0 && askVolume1 <= max<double>(askThreshold, minVol))
        {
            askFlag = true;
        }

        // 步骤4
        auto bestBidPrice = bidPrice1;
        auto bestAskPrice = askPrice1;
        auto bestBidVolume = bidVolume1;
        auto bestAskVolume = askVolume1;
        if (bidFlag)
        {
			if (isnan(bidPrice2)) bidPrice2 = 0;
            bestBidPrice = (bidPrice1 * bidVolume1 + bidPrice2 * bidVolume2 * weight) / (bidVolume1 + bidVolume2 * weight);
            bestBidVolume = bidVolume1 + bidVolume2;
        }
        if (askFlag)
        {
			if (isnan(askPrice2)) askPrice2 = 0;
            bestAskPrice = (askPrice1 * askVolume1 + askPrice2 * askVolume2 * weight) / (askVolume1 + askVolume2 * weight);
            bestAskVolume = askVolume1 + askVolume2;
        }
        auto base = getImbaMid(bestBidPrice, bestBidVolume, bestAskPrice, bestAskVolume, step, pInstrument->minimumTick);
        // 步骤5
        pBaseInfo_->prevDynamicBasePrice = pBaseInfo_->dynamicBasePrice;

		pBaseInfo_->dynamicBasePrice = base;
        
		pBaseInfo_->dynamicBaseMdBuffer.push(pBaseMd);

        // 步骤6
        PriceType tickSize = pInstrument->minimumTick;
        PriceType safeBidPrice = pInstrument->lowerLimit;
        PriceType safeAskPrice = pInstrument->upperLimit;
        int bidVolumeThres = refVol;
        int askVolumeThres = refVol;
        int multiplier = 1;
        for (auto const& depth : baseMd_.bids)
        {
            if (bidVolumeThres < 0)
            {
                break;
            }
            else if (depth->volume == 0)
            {
                safeBidPrice -= tickSize * 10 * multiplier;
                ++multiplier;
            }
            else
            {
                safeBidPrice = depth->price;
                bidVolumeThres -= depth->volume;
            }
        }
        multiplier = 1;
        for (auto const& depth : baseMd_.asks)
        {
            if (askVolumeThres < 0)
            {
                break;
            }
            else if (depth->volume == 0)
            {
                safeAskPrice += tickSize * 10 * multiplier;
                ++multiplier;
            }
            else
            {
                safeAskPrice = depth->price;
                askVolumeThres -= depth->volume;
            }
        }
        auto bidSpread = pBaseInfo_->dynamicBasePrice - safeBidPrice;
        auto askSpread = safeAskPrice - pBaseInfo_->dynamicBasePrice;

        if (bidVolumeThres > 0 && refVol > 0)
        {
            pBaseInfo_->dynamicBaseBidSpread = max<PriceType>(bidSpread * (1 + bidVolumeThres / refVol) - pBaseInfo_->spreadAdjust * pInstrument->minimumTick, 0);
        }
        else
        {
            pBaseInfo_->dynamicBaseBidSpread = max<PriceType>(bidSpread - pBaseInfo_->spreadAdjust * pInstrument->minimumTick, 0);
        }
        if (askVolumeThres > 0 && refVol > 0)
        {
            pBaseInfo_->dynamicBaseAskSpread = max<PriceType>(askSpread * (1 + askVolumeThres / refVol) - pBaseInfo_->spreadAdjust * pInstrument->minimumTick, 0);
        }
        else
        {
            pBaseInfo_->dynamicBaseAskSpread = max<PriceType>(askSpread - pBaseInfo_->spreadAdjust * pInstrument->minimumTick, 0);
        }
    }
    else
    {
        pBaseInfo_->prevDynamicBasePrice = pBaseInfo_->dynamicBasePrice;
        pBaseInfo_->dynamicBasePrice = NAN;
    }
}

PriceType MarketDataService::getImbaMid(PriceType bidPrice1_, VolumeType bidVolume1_, PriceType askPrice1_, VolumeType askVolume1_, double step_, PriceType tickSize_)
{
    auto imba = (bidPrice1_ * askVolume1_ + askPrice1_ * bidVolume1_) / (askVolume1_ + bidVolume1_);
    auto mid = (bidPrice1_ + askPrice1_) / 2;
    auto spreadTick = (askPrice1_ - bidPrice1_) / tickSize_;
    auto imbaWeight = max(step_, 1 - (spreadTick - 1) * step_);
    auto imbaMid = imba * imbaWeight + mid * (1 - imbaWeight);
    return imbaMid;
}


void MarketDataService::onRtnMarketData(const SourceMarketDataDef& nMktdata)
{
	try
	{
		if (!InstrumentManager::getInstance().isReady()) return;

		auto timeStamp = getNowTimeNs();

        if (ENABLE_FIRST_PACKET){
            if (strcmp(nMktdata.instrumentId.c_str(), "firstpacket") == 0) {
                write([&](MarketData& marketData)
                    {
                        STRNCPY(marketData.instrumentId, nMktdata.instrumentId.c_str(), sizeof(marketData.instrumentId));
                    });
                return;
            }
        }

		Instrument* instruments = InstrumentManager::getInstance().getInstruments();
		int instrumentIndex = hashInstrumentId(nMktdata.instrumentId);
		if (instrumentIndex < 0) return;
		auto& instrument = instruments[instrumentIndex];

        if (0 != nMktdata.localTime) {
		    instrument.marketDataRecvOriginTime = nMktdata.localTime;
        }
        else {
		    instrument.marketDataRecvOriginTime = timeStamp;
        }
		instrument.marketTime = nMktdata.lastupdateTime;

		if (nMktdata.upperLimit > 0.0) {
			instrument.upperLimit = nMktdata.upperLimit;
		}
		if (nMktdata.lowerLimit > 0.0) {
			instrument.lowerLimit = nMktdata.lowerLimit;
		}

		if (nMktdata.preclosePrice > 0.0) {
			instrument.preclosePrice = nMktdata.preclosePrice;
		}
		if (nMktdata.presettlePrice > 0.0) {
			instrument.presettlePrice = nMktdata.presettlePrice;
		}
		
		if (nMktdata.tradingStatus != InstrumentTradingStatus::Unknown)
		{
			instrument.tradingStatus = nMktdata.tradingStatus;
		}

		// if (nMktdata.total_pos_ > 0) {
		// 	instrument.marketTotalPos = nMktdata.total_pos_;
		// }

        if(_isSnap) return;
        write([&](MarketData& marketData)
			{
			marketData.timeStamp = timeStamp;

			marketData.bids[0] = PriceVolume();
			marketData.bids[1] = PriceVolume();
			marketData.bids[2] = PriceVolume();
			marketData.bids[3] = PriceVolume();
			marketData.bids[4] = PriceVolume();
			marketData.asks[0] = PriceVolume();
			marketData.asks[1] = PriceVolume();
			marketData.asks[2] = PriceVolume();
			marketData.asks[3] = PriceVolume();
			marketData.asks[4] = PriceVolume();
			// 第0组
			if (nMktdata.bidvolumes[0] > 0)
			{
				marketData.bids[0]->price = nMktdata.bidprices[0];
				marketData.bids[0]->volume = nMktdata.bidvolumes[0];
			} else {
				marketData.bids[0]->price = 0;
				marketData.bids[0]->volume = 0;
			}

			if (marketData.bids[0]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[0]->price = NAN;
			}

			if (nMktdata.askvolumes[0] > 0)
			{
				marketData.asks[0]->price = nMktdata.askprices[0];
				marketData.asks[0]->volume = nMktdata.askvolumes[0];
			} else {
				marketData.asks[0]->price = 0;
				marketData.asks[0]->volume = 0;
			}
			if (marketData.asks[0]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[0]->price = NAN;
			}

			// 第1组
			if (nMktdata.bidvolumes[1] > 0)
			{
				marketData.bids[1]->price = nMktdata.bidprices[1];
				marketData.bids[1]->volume = nMktdata.bidvolumes[1];
			} else {
				marketData.bids[1]->price = 0;
				marketData.bids[1]->volume = 0;
			}

			if (marketData.bids[1]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[1]->price = NAN;
			}

			if (nMktdata.askvolumes[1] > 0)
			{
				marketData.asks[1]->price = nMktdata.askprices[1];
				marketData.asks[1]->volume = nMktdata.askvolumes[1];
			} else {
				marketData.asks[1]->price = 0;
				marketData.asks[1]->volume = 0;
			}
			if (marketData.asks[1]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[1]->price = NAN;
			}

			// 第2组
			if (nMktdata.bidvolumes[2] > 0)
			{
				marketData.bids[2]->price = nMktdata.bidprices[2];
				marketData.bids[2]->volume = nMktdata.bidvolumes[2];
			} else {
				marketData.bids[2]->price = 0;
				marketData.bids[2]->volume = 0;
			}

			if (marketData.bids[2]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[2]->price = NAN;
			}

			if (nMktdata.askvolumes[2] > 0)
			{
				marketData.asks[2]->price = nMktdata.askprices[2];
				marketData.asks[2]->volume = nMktdata.askvolumes[2];
			} else {
				marketData.asks[2]->price = 0;
				marketData.asks[2]->volume = 0;
			}
			if (marketData.asks[2]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[2]->price = NAN;
			}

			// 第3组
			if (nMktdata.bidvolumes[3] > 0)
			{
				marketData.bids[3]->price = nMktdata.bidprices[3];
				marketData.bids[3]->volume = nMktdata.bidvolumes[3];
			} else {
				marketData.bids[3]->price = 0;
				marketData.bids[3]->volume = 0;
			}

			if (marketData.bids[3]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[3]->price = NAN;
			}

			if (nMktdata.askvolumes[3] > 0)
			{
				marketData.asks[3]->price = nMktdata.askprices[3];
				marketData.asks[3]->volume = nMktdata.askvolumes[3];
			} else {
				marketData.asks[3]->price = 0;
				marketData.asks[3]->volume = 0;
			}
			if (marketData.asks[3]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[3]->price = NAN;
			}

			// 第4组
			if (nMktdata.bidvolumes[4] > 0)
			{
				marketData.bids[4]->price = nMktdata.bidprices[4];
				marketData.bids[4]->volume = nMktdata.bidvolumes[4];
			} else {
				marketData.bids[4]->price = 0;
				marketData.bids[4]->volume = 0;
			}

			if (marketData.bids[4]->price < EPSILON_FOR_EQUALITY_COMPARISON) {
				marketData.bids[4]->price = NAN;
			}

			if (nMktdata.askvolumes[4] > 0)
			{
				marketData.asks[4]->price = nMktdata.askprices[4];
				marketData.asks[4]->volume = nMktdata.askvolumes[4];
			} else {
				marketData.asks[4]->price = 0;
				marketData.asks[4]->volume = 0;
			}
			if (marketData.asks[4]->price < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				marketData.asks[4]->price = NAN;
			}

			if (nMktdata.tradedVolume > 0)
			{
				marketData.tradedVolume = nMktdata.tradedVolume;
			}
			if (nMktdata.turnover > 0.0)
			{
				marketData.turnover = nMktdata.turnover;
			}
			if (nMktdata.lastprice > 0)
			{
				marketData.lastPrice = nMktdata.lastprice;
			}

			marketData.pInstrument = &instrument;

			// 期权进行上一幅行情的保存
			if (!RISK_FUTURE_MODE)
			{
				if (instrument.pMarketData != nullptr)
				{
					// 保留一下上一幅行情
					instrument.pLastMarketData = instrument.pMarketData;
				}
			}
			// 期权进行上一幅行情的保存 end
			
			instrument.pMarketData = &marketData;

			// 期权进行动态base的计算
			if (!RISK_FUTURE_MODE)
			{
				if (auto pBaseInfo = marketData.pInstrument->pBaseInfo; pBaseInfo)
				{
					updateDynamicBase(pBaseInfo);
				}
			}
			// 期权进行动态base的计算 end
			});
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

		OrderService::getInstance().pushMessage(nRfqdata);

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
