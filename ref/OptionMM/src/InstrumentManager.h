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
#include "Message/instrument.pb.h"
#include "BroadcastChannel.h"

using ExpiryKey = std::pair<std::string_view, ExpiryDateType>;
template<>
struct std::hash<ExpiryKey>
{
    std::size_t operator()(ExpiryKey const& key_) const noexcept
    {
        std::size_t h1 = std::hash<std::string_view>{}(key_.first);
        std::size_t h2 = std::hash<std::size_t>{}(key_.second.time_since_epoch().count());
        return h1 ^ (h2 << 1);
    }
};

struct NewInstrumentMessage
{
    Instrument* pInstrument = nullptr;
};
struct RemoveInstrumentMessage
{
    Instrument* pInstrument = nullptr;
};
struct NewExpiryMessage
{
    Expiry* pExpiry = nullptr;
};
struct RemoveExpiryMessage
{
    Expiry* pExpiry = nullptr;
};
struct NewBaseInfoMessage
{
    BaseInfo* pBaseInfo = nullptr;
};
struct RemoveBaseInfoMessage
{
    BaseInfo* pBaseInfo = nullptr;
};

using NewInstrumentMessageChannel = BroadcastChannel<NewInstrumentMessage, 16384>;
using RemoveInstrumentMessageChannel = BroadcastChannel<RemoveInstrumentMessage, 16384>;

using NewExpiryMessageChannel = BroadcastChannel<NewExpiryMessage, 1024>;
using RemoveExpiryMessageChannel = BroadcastChannel<RemoveExpiryMessage, 1024>;

using NewBaseInfoMessageChannel = BroadcastChannel<NewBaseInfoMessage, 1024>;
// using RemoveBaseInfoMessageChannel = BroadcastChannel<RemoveBaseInfoMessage, 1024>;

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
	void downloadInstrumentsOnline();
	void downloadInstruments(InstrumentFilteringCondition);
	void deleteInstrumentsByCondition(std::vector<std::string> const& instrumentIds_);

	Instrument* getInstruments();

	/* FUN: 返回当前所有活跃合约数
	 *      返回值<=MAX_INSTRUMENT_NUM
	 *
	 *  IN:
	 * OUT: 合约数
	 */
	int getInstrumentsSize() const;

	void doPublish();
	void publishNewInstrument(Instrument const& instrument_);

    void sendQueryAccountRequest();
    void setAccountAsset(AccountField accountField);
    void publishAccountAsset();

    void deleteOutOfControlOrdersRequest();

    bool sendAbnormalInfo(const AbnormalInfo& info_);
	
    // 单例实现规范
	void operator=(InstrumentManager const&) = delete;
	InstrumentManager(InstrumentManager const&) = delete;

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

	// dev分支新增
	void deleteExpiry(Expiry* pExpiry);
	// 先注释掉 protobuf的协议不同
    // void publishInstruments();
    void publishExpiries();
    void publishBaseInfo(int index_);
    void publishNewExpiry(Expiry const& expiry_);
    void publishNewBaseInfo(BaseInfo const& baseInfo_);

	Expiry* getExpiry(std::string_view productId_, ExpiryDateType expiryDate_) const
    {
        if (_isReady)
        {
            if (auto it = _expiryHash.find(make_pair(productId_, expiryDate_)); it != _expiryHash.end())
            {
                return it->second;
            }
        }
        return nullptr;
    }

    // Instrument* getInstrument(std::string_view instrumentId_) const
    Instrument* getInstrument(std::string instrumentId_) const
    {
        if (_isReady)
        {
            if (auto it = INSTRUMENT_HASH_TABLE.find(instrumentId_); it != INSTRUMENT_HASH_TABLE.end())
            {
                return &_instruments[it->second];
            }
        }
        return nullptr;
    }

	Expiry* getExpiries() const
    {
        return _expiries.get();
    }
    int getNumOfExpiries() const
    {
        return _numOfExpiries;
    }

	// dev分支新增 end

	static inline NewInstrumentMessageChannel newInstrumentMessageChannel;
    static inline RemoveInstrumentMessageChannel removeInstrumentMessageChannel;

    static inline NewExpiryMessageChannel newExpiryMessageChannel;
    static inline RemoveExpiryMessageChannel removeExpiryMessageChannel;

    static inline NewBaseInfoMessageChannel newBaseInfoMessageChannel;
    // static inline RemoveBaseInfoMessageChannel removeBaseInfoMessageChannel;

private:
	InstrumentManager();
	virtual ~InstrumentManager();

	void regenerateOption(std::vector<DatabaseInstrument> const& instruments_);
	void regenerateFuture(std::vector<DatabaseInstrument> const& instruments_);
	bool refresh();


	void onMessage(cms::Message const* message_);
	void setupMessageProcessor();
	void startPublish();
	void stopPublish();
	bool toMessage(Instrument const& instrument_, InstrumentMessage& instrumentMessage_);

	// dev 分支新增
	bool toMessage(Expiry const& expiry_, ExpiryMessageDev &expiryMessage_);
    bool toMessage(BaseInfo const& baseInfo_, BaseInfoMessage &baseInfoMessage_);
    bool diffMessage(Expiry const& expiry_, Expiry & cachedExpiry_, ExpiryMessageDev& message_);
    bool diffMessage(BaseInfo const& baseInfo_, BaseInfo & cachedBaseInfo_, BaseInfoMessage& message_);

    void handleDeleteBaseInfoRequest(cms::TextMessage const* message_);
    void handleUpdateExpiryRequest(cms::TextMessage const* message_);
    void handleQueryAllExpiriesRequest(cms::MapMessage const* message_);
    void handleUpdateBaseInfoRequest(cms::TextMessage const* message_);
    void handleQueryAllBaseInfoRequest(cms::MapMessage const* message_);
	// dev 分支新增end

	bool diffMessage(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_);

	bool diffMessageMarketData(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_);

	void handleUpdateInstrumentRequest(cms::TextMessage const* message_);
	void handleQueryAllInstrumentsRequest(cms::MapMessage const* message_);
	void handleQueryAllExchangeAndUnderlyingsRequest(cms::MapMessage const* message_);
	void handleDownloadInstrumentByConditionRequest(cms::MapMessage const* message_);
	void handleDeleteInstrumentByConditionRequest(cms::MapMessage const* message_);
	void handleCleanupExpiredInstrumentsRequest(cms::MapMessage const* message_);

	// Instrument与内部结构的互相转换帮助函数
	bool translateToInstrument(DatabaseInstrument const& inst, Instrument& instrument_);
    int setSeatIndex();
    int setIsMM();
	bool diffStaticsMessage(Instrument const& instrument_, Instrument& cachedInstrument_, InstrumentMessage& message_);

	void handleQueryOutOfControlOrderNum();
	void handleDeleteOutOfControlOrdersRequest();

    void handleQueryAbnormalMessage(cms::MapMessage const* message_);

	void checkTradingDay(Instrument& instrument_);

	bool sendAbnormalQueue(const AbnormalInfo& info);
	Instrument* _instruments;
	std::map<PlatformId, IPlatformService*> _platformServices;

	int _numOfExpiries = 0;
    std::unique_ptr<Expiry[]> _expiries;
    int _numOfBaseInfo = 0;
    std::unique_ptr<BaseInfo[]> _baseInfo;
	std::unordered_map<ExpiryKey, Expiry*> _expiryHash;
    std::unique_ptr<Expiry[]> _cachedExpiries;
    std::unique_ptr<BaseInfo[]> _cachedBaseInfo;
	// dev 新增end

	// 期权到期日发生变化的处理
	void checkOptionExpdateChangeAndModify(std::vector<Instrument> const& instruments_);
	// 期权到期日发生变化的处理 end
	void checkFutureExpdateChangeAndModify(std::vector<Instrument> const& instruments_);

	std::regex _underlyingAssetRegex{ "([a-zA-Z]*)([0-9]*)" };

	int _numOfInstruments{0};
	//当日交易日 YYYYMMDD，周一取上周五
	int _tradingDay = 0;
	bool _isPublishing{false};

	std::thread _publishThread;
	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;

	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	std::unordered_map<std::string, int> _deletedInstrumentMap;
	std::atomic<bool> _isReady{false};
	std::atomic<bool> _isUpdating{false};
	log4cplus::Logger _logger;
	std::unique_ptr<Instrument[]> _cachedInstruments;

    std::chrono::system_clock::time_point _lastAccountPublishTime;
    AccountField _accountField;
    bool _accountUpdated = false;

    LockFreeMPMCQueue<AbnormalInfo> _abnormalQueue{1 << 10};
    vector<string> _isMMAbnormalVec;

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
	
	// publish频率控制
	int _countSlow = 0;
	int _countFlushDb = 0;
	int _slowPeriods = 0;
	int _logPeriods = 0;
	// publish频率控制end

	std::unordered_map<ExpDateChangeInfo, int64_t, ExpDateChangeInfoHasher> _expiryChange;
};
