#pragma once

#include "datatypes.h"
#include "functions.h"
#include <thread>
#include <memory>
#include <queue>
#include <unordered_map>
#include <variant>
#include <mutex>
#include "MessagingService.h"
#include "ITradeListener.h"
#include "IRiskListener.h"
#include "IOrderListener.h"
#include "IQuoteListener.h"
#include "LockFreeQueue.h"
#include "DatabaseManager.h"
#include "MarketDataService.h"
#include "StrategyLogService.h"

using Feed = std::variant<Order,
     Quote,
     CreateQuoteResponse,
     CancelQuoteResponse,
     Trade
     >;

class Strategy : 
    public ITradeListener, 
    public IRiskListener, 
    public IOrderListener,
    public IQuoteListener
{
	friend class StrategyManager;
	friend class StrategyGroup;
public:
	Strategy() {}
	// virtual ~Strategy() = default;
	virtual ~Strategy() {
		if (_thread != nullptr && _thread->joinable()) _thread->join();
		_thread = nullptr;
	}
	Strategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_, bool userQuoteService_,
		bool isQuoteDeleteRequired, bool beGrouped_ = false, int groupId_ = -1, bool isAffinity_ = false, MessagingService* pMessagingService_ = nullptr);

	// 复制构造函数仅可用于std容器复制用途，故此时thread必为nullptr
	Strategy(const Strategy& strategy_) = delete;
	Strategy& operator=(const Strategy& other) = delete;

	// 开启线程运行策略
	bool start();
	// 停止策略线程
	bool stop();

	void setAppliedInstrumentsIndices(std::set<int> appliedInstruments_) { _appliedInstruments = appliedInstruments_; }
	std::set<int> getAppliedInstrumentsIndices() const { return _appliedInstruments; }

	// 判断策略是否在运行
	bool isRunning() const { return _isRunning; }

	// 将strategy类信息转化为string
	std::string toString() const;

	// 将参数信息转换为字符串
	virtual std::string getParameters() const { return _parameterString; }
	// 用参数字符串设定参数
	virtual void setParameters(std::string const& parameters_) { _parameterString = parameters_; }
	// 在策略运行中快捷更新参数
	virtual void setQuickParameters(std::string const& parameters_) {}
	// 策略执行主函数
	virtual void strategyMain() {}

	// 获取参数名称（可以加入类型）
	std::string getParameterNameList();

	// 获取策略ID
	void setId(int strategyId_) { _strategyId = strategyId_; }
	int getId() const { return _strategyId; }

	// 获取下单LEVEL
	bool setLevel(int level_)
	{
		if (level_ >= MAX_LEVEL) return false;
		_level = level_;
		return true;
	}
	int getLevel() const { return _level; }

	void setIsQuoting(bool isQuoting_)
	{
		_isQuotingStrategy = isQuoting_;
	}
	int getIsQuoting() const { return _isQuotingStrategy; }

	void setIsQuoteDeleteRequired(bool quoteDeleteRequired_)
	{
		_isQuoteDeleteRequired = quoteDeleteRequired_;
	}
	bool isQuoteDeleteRequired() const { return _isQuoteDeleteRequired; }
	bool isAffinity() const { return _isAffinity; }

	// 获取策略类型
	StrategyTypeId getTypeId() const { return _strategyTypeId; }
	void setTypeId(StrategyTypeId strategyTypeId_) { _strategyTypeId = strategyTypeId_; }

	void setComments(std::string const& comments) { _comments = comments; }
	std::string getComments() const { return _comments; }

	bool isAlive() const { return _isAlive; }
	bool useQuoteService() const { return _useQuote; }
	void makeAlive() { _isAlive = true; }
	void makeDead() { _isAlive = false; }
	bool beGrouped() const { return _beGrouped; }
	int getGroupId() const { return _groupId; }

	// 获取策略定价引擎ID
	PriceSuggestor getPriceSuggestor() const { return _priceSuggestor; }
	// 修改策略定价引擎ID
	void setPriceSuggestor(PriceSuggestor priceSuggestor_) { _priceSuggestor = priceSuggestor_; }
	// 获取持仓组合ID
	int getPortfolioId() const { return _portfolioId; }
	// 修改持仓组合ID
	void setPortfolioId(int portfolioId_) { _portfolioId = portfolioId_; }
	// 获取策略状态
	StrategyStatus getStrategyStatus() const { return _strategyStatus.load(); }
	// 修改策略状态
	void setStrategyStatus(StrategyStatus strategyStatus_) { _strategyStatus = strategyStatus_; }

	void onTrade(Trade const& trade_) override;
	void onRisk(Risk const& risk_) override;
	void onOrder(Order const& order_) override;
    void onQuote(Quote const& quote_) override;

	//dev修改
    void onQuoteResponse(CreateQuoteResponse const& rsp_) override;
    void onQuoteResponse(CancelQuoteResponse const& rsp_) override;
	//dev修改end
	bool sendOrder(Order& order_);
    bool sendOrderWithoutFeedBack(Order& order_);
	Order* sendOrderWithoutInternalOrderId(Order& order_, int level_, bool MMflag = true);//为了尽量减少由于多线程策略独立发单造成的InternalOrderId不满足递增关系的冲突所用的函数

	bool deleteOrder(Order& order_);

    bool sendQuote(Quote & quote_);
    bool deleteQuote(InternalOrderIdType internalQuoteId_);

	//dev新增
	bool deleteQuote(InternalOrderIdType internalQuoteId_, Quote & quote_);
	//dev新增end

	DatabaseStrategy getDatabaseStrategy();

	bool dependStart();
	bool dependStop();


protected:
	int                                 _strategyId = UNINITIALIZED_INT;
	std::atomic<PriceSuggestor>         _priceSuggestor = SUGGESTOR_UNINITIALIZED;
	std::atomic<int>                    _portfolioId = UNINITIALIZED_INT;
	StrategyTypeId                      _strategyTypeId;
	std::atomic<bool>                   _isAlive = false;
	std::atomic<StrategyStatus>         _strategyStatus{ STRATEGY_STATUS_UNINITIALIZED };
	std::string                         _comments;
	std::atomic<bool>                   _canDoStart;
	std::atomic<bool>                   _canDoStop;
	std::atomic<bool>                   _isRunning{ false };
	std::set<int>                       _appliedInstruments;                                   //应用该策略的合约列表
	std::string                         _parameterString;
	int                                 _level = UNINITIALIZED_INT;
	std::atomic<bool>                   _isQuotingStrategy;
	std::atomic<bool>                   _useQuote;
	std::atomic<bool>                   _isQuoteDeleteRequired;
	bool								_beGrouped{ false };
	int									_groupId = -1;
	bool								_isAffinity{ false };
	MessagingService* _pMessagingService = nullptr;
	std::string                         _strategyName;
	std::string                         _loggerName;
	std::shared_ptr<std::thread>        _thread;
	log4cplus::Logger                   _logger;
    int                                 _strategy_log_level = OMM_INFO_LOG_LEVEL;
	std::chrono::system_clock::time_point _lastStopStrategyTime;
	int                                   _stopStrategyCount{0};
	
	LockFreeSPSCQueue<Risk>             _riskQueue{4096};
	LockFreeSPSCQueue<Feed>             _feedQueue{4096};
    std::map<int64_t, std::queue<Trade>>    _tradeFeedByInstrument;
	std::unordered_map<int64_t, Order>      _orderFeedsByInternalOrderId;
	std::unordered_map<std::string, Risk>       _riskMapCache;
	std::vector<std::string>			_parameterNameList;
    int _cpuId = -1;

    TriggerEvent _currentTriggerEvent = TriggerEvent::None;
    uint64_t _eventTriggerTime = 0;

	virtual void doStrategyJobs();
	virtual bool initStrategyJobs();
	virtual bool cleanUpStrategyJobs();
	void run();
    inline void updateLogLevel()
    {
        if (_strategy_log_level != STRATEGY_LOG_LEVEL)
        {
            if (OMM_INFO_LOG_LEVEL == STRATEGY_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
            }
            else if (OMM_WARN_LOG_LEVEL == STRATEGY_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
            }
            else if (OMM_ERROR_LOG_LEVEL == STRATEGY_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
            }
            else if (OMM_FATAL_LOG_LEVEL == STRATEGY_LOG_LEVEL)
            {
                _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
            }
            else
            {
                _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
            }
            _strategy_log_level = STRATEGY_LOG_LEVEL;
        }
    }

public:
    virtual void processMessage(Trade const& trade_);
    virtual void processMessage(Order const& order_);
    virtual void processMessage(Quote const& quote_);
    virtual void processMessage(CreateQuoteResponse const& rsp_);
    virtual void processMessage(CancelQuoteResponse const& rsp_);
	virtual void processRisks();

private:
    // 线程绑核
    int _cpu_affinity_num = -1;
};

class StrategyGroup
{
public:
	StrategyGroup() {}
	virtual ~StrategyGroup() {
		if (_thread != nullptr && _thread->joinable()) _thread->join();
		_thread = nullptr;
	}
	StrategyGroup(int id_);

	void startStrategy(int strategyId_, std::shared_ptr<Strategy> pStrategy_);
	void stopStrategy(int strategyId_);
    bool isStrategyStopped(int strategyId_);

protected:
	int _strategyGroupId = UNINITIALIZED_INT;
	std::unordered_map<int, std::shared_ptr<Strategy>> _appliedStrategyMap;
	std::shared_ptr<std::thread> _thread;
	log4cplus::Logger _logger;

	std::atomic<bool> _groupIsRunning = false;
	void run();
	void doStrategyGroupJob();

private:
    // 线程绑核
    int _cpu_affinity_num = -1;
    int _strategy_log_level = OMM_INFO_LOG_LEVEL;
    bool _isAffinity = false;

	enum class StrategyGroupMandate : unsigned char
	{
		START_STRATEGY,
		STOP_STRATEGY,

		UNINITIALIZED,
	};

	struct StrategyGroupMessage
	{
		StrategyGroupMandate mandate = StrategyGroupMandate::UNINITIALIZED;
		std::shared_ptr<Strategy> pStrategy = nullptr;
		int strategyId = -1;
	};
	LockFreeMPMCQueue<StrategyGroupMessage> _strategyGroupMessageQueue{ MAX_QUEUE_LENGTH };
	void onStrategyGroupMessage(StrategyGroupMessage newMessage_);
	void doStartStrategy(int strategyId_, std::shared_ptr<Strategy> pStrategy_);
	void doStopStrategy(int strategyId_);
    inline void updateLogLevel()
    {
        if (_strategy_log_level != STRATEGY_LOG_LEVEL)
        {
            for (auto it = _appliedStrategyMap.begin(); it != _appliedStrategyMap.end(); ++it)
            {
                auto pStrategy = it->second;
                pStrategy->updateLogLevel();
            }
            _strategy_log_level = STRATEGY_LOG_LEVEL;
        }
    }
};
