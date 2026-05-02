/*************************************************************************
    > File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/InstrumentManager.h
    > Author: Zhu Liang
    > Mail: Anonymous
    > Created Time: 2017年09月 4日  9:46:31
 ************************************************************************/
#pragma once

#include <iostream>
#include <map>
#include <atomic>
#include <thread>
#include <memory>
#include <regex>

#include "ommglobals.h"
#include "IPlatformService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "MessagingService.h"
#include "DatabaseManager.h"

using ExpiryKey = std::tuple<ExchangeId, std::string, ExpiryDateType>;

// 若某instrumentIndex对应值为空，则至少应当保证Name[instrumentIndex][0] = '\0'
class InstrumentManager
{
public:
    static InstrumentManager& getInstance()
    {
        static InstrumentManager instance;
        return instance;
    }

    // 初始化与根网的连接，下载新合约，初始化全局变量baseIndex与codeMap，
    // 从数据库读入昨日持仓、价格与当前持仓，在初始化及灾难恢复时调用
    bool initialize();
    void setupInitialValues();

    /* FUN: 将platformService_添加到列表中，下载合约时将从所有已注册的交易所下载；
     *      由各个IPlatformService调用
     * IN : IPlatformService指针
     * OUT:
     */
    void registerTradingPlatform(IPlatformService* pPlatformService_);

    /* FUN: 将platformService_从列表中删除，下载合约时将从所有已注册的交易所下载；
     *      由各个IPlatformService调用
     * IN : IPlatformService指针
     * OUT:
     */
    void unregisterTradingPlatform(IPlatformService* pPlatformService_);

    /// 表示当前是否可进行queryAllInstruments, Update, Delete等操作
    bool isReady() const { return _isReady; }
    bool isRefreshing() const { return _isRefreshing; }
    void downloadInstrumentsOnline();
    void downloadInstruments(InstrumentFilteringCondition);
    bool updateInstrument( Instrument const& instrument_, bool persistToDB_ = false, bool useSyncPersist = false);
    void deleteInstrumentsByCondition(std::vector<std::string> const& instrumentIds_);

	/* FUN: 返回合约结构体
     *      在此定义Instrument的好处（相较全局变量）是可以在get前加锁，
     *      再配合set函数可以实现线程安全的读写
     * 
     *  IN:
     * OUT:
     */
    //Instrument& getInstruments() const; 
    Instrument* getInstruments();
    ExpirySetting* getExpiries();

    /* FUN: 返回当前所有活跃合约数
     *      返回值<=MAX_INSTRUMENT_NUM
     * 
     *  IN:
     * OUT: 合约数
     */
    int getInstrumentsSize() const;
    int getExpiriesSize() const;

    void doPublish();
    void publishInstrument(int index_);
    void publishInstrumentStatics(int index_);
    void publishExpiry(int index_);
    void publishNewInstrument(Instrument const& instrument_);
    void publishNewExpiry(ExpirySetting const& expirySetting_);

    void test_start();
    void test_writeThread1();
    void test_writeThread2();
    void test_readThread();

    // 单例实现规范
    void operator=(InstrumentManager const& ) = delete;
    InstrumentManager(InstrumentManager const& ) = delete;

private:
    InstrumentManager();
    virtual ~InstrumentManager();

	//当日交易日 YYYYMMDD，周一取上周五
	int _tradingDay = 0;

    // 底层函数，用于更新_instruments数组，同时重新生成所有映射；
    // 只被refresh调用，避免其它函数直接使用
    void regenerate(std::vector<DatabaseInstrument> const& instruments_, std::vector<ExpirySetting> const& expiries_);
    // 启动、合约增删时内存及数据库的更新函数
    // instruments_通常是从柜台获得，函数会比较柜台的值与数据库中存储的值，然后更新
    // 对于数据库中存在但柜台中不存在的合约，合约名作特殊处理，对数据库中不存在但柜台中存在的新合约根据ignoreNonExistingValues来决定是否保存新合约
    void refresh();

    void onMessage(cms::Message const* message_);
    void setupMessageProcessor();
    void startPublish();
    void stopPublish();
    void send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_);
    bool toMapMessage(Instrument const& instrument_, std::unique_ptr<cms::MapMessage> &message_);
    bool toMapMessage(ExpirySetting const& expiry_, std::unique_ptr<cms::MapMessage> &message_);

    void handleUpdateInstrumentRequest(cms::MapMessage const* message_);
    void handleUpdateExpiryRequest(cms::MapMessage const* message_);
    void handleAddInstrumentRequest(cms::MapMessage const* message_);
    void handleQueryAllInstrumentsRequest(cms::MapMessage const* message_);
    void handleQueryAllExchangeAndUnderlyingsRequest(cms::MapMessage const* message_);
    void handleDownloadInstrumentByConditionRequest(cms::MapMessage const* message_);
    void handleDeleteInstrumentByConditionRequest(cms::MapMessage const* message_);
    void handleCleanupExpiredInstrumentsRequest(cms::MapMessage const* message_);
    
    // Instrument与内部结构的互相转换帮助函数
    bool translateToInstrument(DatabaseInstrument const& inst, Instrument& instrument_);

	ExpirySetting* _expiries;
	std::map<ExpiryKey, int> _expiriesMap;
	std::map<ExpiryKey, std::set<int>> _expiriesToInstrumentIdSetsMap;
    Instrument* _instruments;
    std::map<PlatformId, IPlatformService*> _platformServices;
	
	int _expirySize;
    int _size;
    bool _isPublishing;
    std::thread _publishThread;
    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;
    std::unordered_map<std::string, int> _deletedInstrumentMap;

    // *********************************** 重要 *************************************************************************
    // ******************************************************************************************************************
    // 1. _isUpdating用于update或delete等操作的函数间互斥，但无法与读写操作互斥；
    // 2. _isRefreshing仅用于refresh（更准确是在regenerate中）同一时刻无法重复调用，同样无法与读写互斥
    // 3. _isReady只是代表当前时刻Instruments数组是否已可以被使用，但它无法保证使用者在看到_isReady=true后后续的调用
    //    是否是安全的，因为很可能，使用者刚看到isReady()=true，客户可能就重新download了一下导致所有Instruments重新生成
    //    所以虽然很多使用Instruments的使用者在使用前会调用isReady()，但其实这并没有很大作用，
    // 4. TODO: 关于_isReady与_isRefreshing间互斥，要靠在Instrument重新生成前必须关闭所有Service，待重新生成后再重启所有服务，
    //    这样就可以做到调用者看到isReady()=true后的后续操作是安全的，因为InstrumentManager会等待所有服务完成当前操作后再
    //    关闭这些服务
    // 5. 关于_isUpdating与_isReady互斥，这里主要涉及update与delete，后者更接近refresh函数，因为delete完后会调用refresh
    //    所以只要处理好refresh和_isReady，删除操作的问题就解决了；对于前者，因为各服务在运行中更新Instrument是必不可少的，所以
    //    应该允许，由于更新操作不改变_instruments数组结构故逻辑上不会有大问题，唯一可能的问题是线程安全，Instrument结构的注释说明
    //    如何处理这问题
    // ******************************************************************************************************************
    // ******************************************************************************************************************
    std::atomic<bool> _isReady;
    std::atomic<bool> _isRefreshing;
    std::atomic<bool> _isUpdating;
    log4cplus::Logger _logger;
    std::unique_ptr<Instrument[]> _cachedInstruments;
    std::unique_ptr<ExpirySetting[]> _cachedExpiries;
    std::regex _bidTradedRegex{"bdtd([0-9]+)"};
    std::regex _askTradedRegex{"aktd([0-9]+)"};
    std::regex _askTradedToClearRegex{"astc([0-9]+)"};
    std::regex _bidTradedToClearRegex{"bstc([0-9]+)"};
    std::regex _bidAllowedRegex{"bdal([0-9]+)"};
    std::regex _askAllowedRegex{"akal([0-9]+)"};
    std::regex _askAutoClearAllowedRegex{"aaca([0-9]+)"};
    std::regex _bidAutoClearAllowedRegex{"baca([0-9]+)"};
    std::regex _btFlagRegex{"btfl([0-9]+)"};
    std::regex _atFlagRegex{"atfl([0-9]+)"};
    std::regex _sensitivityRegex{"sstv([0-9]+)"};
    std::regex _lotsRegex{"lots([0-9]+)"};
    //std::regex _priceSuggestorRegex{"priceSuggestor([0-9]+)"};
    std::regex _voBidRegex{"vobd([0-9]+)"};
    std::regex _voAskRegex{"voak([0-9]+)"};
    std::regex _boBidRegex{"bobd([0-9]+)"};
    std::regex _boAskRegex{"boak([0-9]+)"};
    std::regex _retriesRegex{"rtrs([0-9]+)"};
    std::regex _maxRetriesRegex{"mart([0-9]+)"};
};

