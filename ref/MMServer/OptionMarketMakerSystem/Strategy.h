#pragma once

#include "datatypes.h"
#include "functions.h"
#include <thread>
#include <memory>
#include <queue>
#include <unordered_map>
#include "MessagingService.h"
#include "ITradeListener.h"
#include "IRiskListener.h"
#include "IOrderListener.h"
#include "LockFreeMPMCQueue.h"
#include "DatabaseManager.h"

class Strategy : public ITradeListener, public IRiskListener, public IOrderListener
{
    friend class StrategyManager;
public:
    Strategy() {}
	virtual ~Strategy() = default;
    Strategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_, 
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_, bool userQuoteService_,
            bool isQuoteDeleteRequired, MessagingService* pMessagingService_ = nullptr);

    // 复制构造函数仅可用于std容器复制用途，故此时thread必为nullptr
    Strategy(const Strategy &strategy_) = delete;
    Strategy& operator=(const Strategy& other) = delete;

    // 开启线程运行策略
    bool start();
    // 停止策略线程
    bool stop();

    // 将策略配置在指定的合约上
    bool applyToInstrument(const std::vector<int> &instrumentList_);

    void setAppliedInstrumentsIndices(std::set<int> appliedInstruments_) { _appliedInstruments = appliedInstruments_; }
    std::set<int> getAppliedInstrumentsIndices() const { return _appliedInstruments; }

    // 判断策略是否在运行
    bool isRunning() const { return _isRunning; }

    // 将strategy类信息转化为string 
    std::string toString() const;

    // 将参数信息转换为字符串
    virtual std::string getParameters() const{ return _parameterString;}
    // 用参数字符串设定参数
    virtual void setParameters(std::string const& parameters_) {_parameterString = parameters_;}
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
    int getLevel() const {return _level;}

    void setIsQuoting(bool isQuoting_) 
    {
        _isQuotingStrategy = isQuoting_;
    }
    int getIsQuoting() const {return _isQuotingStrategy;}

    void setIsQuoteDeleteRequired(bool quoteDeleteRequired_) 
    {
        _isQuoteDeleteRequired = quoteDeleteRequired_;
    }
    bool isQuoteDeleteRequired() const {return _isQuoteDeleteRequired;}

    // 获取策略类型
    StrategyTypeId getTypeId() const { return _strategyTypeId;}
    void setTypeId(StrategyTypeId strategyTypeId_) { _strategyTypeId = strategyTypeId_;}

    void setComments(std::string const& comments) { _comments = comments; }
    std::string getComments() const             { return _comments; }

    bool isAlive() const                  { return _isAlive; }
    bool useQuoteService() const                  { return _useQuote; }
    void makeAlive() { _isAlive = true; }
    void makeDead() { _isAlive = false; }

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

    bool sendOrder(int instrumentIndex_, int price_, int quantity_, LongShort longShort_, OpenClose openCLose_, 
        ExchangeId exchangeId_, OrderType orderType_, MatchCondition matchCondition_, int internalOrderId_);
    bool sendOrder(Order & order_);
    bool sendOrder(Order & order_, int level_);
	Order* sendOrderWithoutInternalOrderId(Order& order_, int level_, bool MMflag = true);//为了尽量减少由于多线程策略独立发单造成的InternalOrderId不满足递增关系的冲突所用的函数
    bool deleteOrder(Order & order_);

	DatabaseStrategy getDatabaseStrategy();
	bool syncDatabase();

protected:
    int                                 _strategyId                      = UNINITIALIZED_INT;
    std::atomic<PriceSuggestor>         _priceSuggestor                  = SUGGESTOR_UNINITIALIZED;
    std::atomic<int>                    _portfolioId                     = UNINITIALIZED_INT;
    StrategyTypeId                      _strategyTypeId;
    std::atomic<bool>                   _isAlive                         = false;
    std::atomic<StrategyStatus>         _strategyStatus{STRATEGY_STATUS_UNINITIALIZED};
    std::string                         _comments;
    std::atomic<bool>                   _canDoStart;
    std::atomic<bool>                   _canDoStop;
    std::atomic<bool>                   _isRunning{false};
    std::set<int>                       _appliedInstruments;                                   //应用该策略的合约列表
    std::string                         _parameterString;
    int                                 _level                           = UNINITIALIZED_INT;
    std::atomic<bool>                   _isQuotingStrategy;
    std::atomic<bool>                   _useQuote;
    std::atomic<bool>                   _isQuoteDeleteRequired;
    MessagingService*                   _pMessagingService               = nullptr;
    std::string                         _strategyName;
    std::string                         _loggerName;
    std::shared_ptr<std::thread>        _thread;
    log4cplus::Logger                   _logger;
    LockFreeMPMCQueue<Trade>            _tradeFeedQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Order>            _orderFeedQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<Risk>             _riskQueue{MAX_QUEUE_LENGTH};
    std::map<int64_t, std::queue<Trade>>    _tradeFeedByInstrument;
    std::unordered_map<int64_t, Order>      _orderFeedsByInternalOrderId;
    std::unordered_map<std::string, Risk>       _riskMapCache;
	std::vector<std::string>			_parameterNameList;

    virtual void doStrategyJobs();
    virtual bool initStrategyJobs();
    virtual bool cleanUpStrategyJobs();
    void run();
    void processTrades();
    virtual void processOrders();
    virtual void processRisks();
};
