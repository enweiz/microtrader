# cwPandoraDLL.lib 核心库功能与作用分析

## 一、概述

### 1.1 库的基本信息

**文件名**: `cwPandoraDLL.lib` (Windows) / `libcwPandoraDLL_Linux.a` (Linux)

**类型**: 静态链接库 (.lib/.a)

**位置**: `Interface/lib/Debug/` 和 `Interface/lib/Release/`

**大小**: 约 **2-5 MB** (推测,实际未提供)

**性质**: **闭源二进制库** (源码未开放)

**编译器**: MSVC 2015+ (Windows) / GCC 4.8+ (Linux)

**标准**: C++11

---

### 1.2 库的定位

`cwPandoraDLL.lib` 是 **PandoraTrader 平台的核心库**,是整个量化交易系统的"大脑"和"中枢神经"。它封装了所有核心业务逻辑,向上层用户提供统一的、易用的策略开发接口,向下对接各种交易柜台API。

**在系统中的角色**:

```
┌─────────────────────────────────────────────────┐
│           用户策略层                             │
│    (cwStrategyDemo, cwDualTrust, ...)           │
└───────────────────┬─────────────────────────────┘
                    │ 虚函数调用
┌───────────────────┴─────────────────────────────┐
│      cwPandoraDLL.lib (核心库 - 闭源)         │
│                                               │
│  ┌─────────────────────────────────────────┐   │
│  │     策略框架层                       │   │
│  │  - cwBasicStrategy                 │   │
│  │  - cwBasicKindleStrategy           │   │
│  │  - cwAgentManager                 │   │
│  │  - cwBasicAgent                  │   │
│  └─────────────────────────────────────────┘   │
│                                               │
│  ┌─────────────────────────────────────────┐   │
│  │     SPI接口层 (统一抽象)             │   │
│  │  - cwBasicMdSpi                   │   │
│  │  - cwBasicTradeSpi                │   │
│  │  - cwBasicSimulator               │   │
│  └─────────────────────────────────────────┘   │
│                                               │
│  ┌─────────────────────────────────────────┐   │
│  │     业务逻辑层                       │   │
│  │  - 持仓管理                        │   │
│  │  - 订单管理                        │   │
│  │  - 账户管理                        │   │
│  │  - 风控检查                        │   │
│  │  - 撮合引擎(回测)                  │   │
│  │  - 数据缓存                        │   │
│  └─────────────────────────────────────────┘   │
│                                               │
│  ┌─────────────────────────────────────────┐   │
│  │     工具类层                         │   │
│  │  - cwTickTradeManager             │   │
│  │  - cwProductTradeTime             │   │
│  │  - cwChinaTradingCalendar         │   │
│  │  - cwSettlement                  │   │
│  └─────────────────────────────────────────┘   │
│                                               │
│  ┌─────────────────────────────────────────┐   │
│  │     具体SPI实现 (CTP/模拟等)         │   │
│  │  - cwFtdMdSpi                     │   │
│  │  - cwFtdTradeSpi                  │   │
│  │  - cwSimMdSpi                     │   │
│  │  - cwSimTradeSpi                  │   │
│  │  - cwFemasMdSpi                   │   │
│  │  - cwFemasTradeSpi                │   │
│  └─────────────────────────────────────────┘   │
└───────────────────┬─────────────────────────────┘
                    │ API调用
┌───────────────────┴─────────────────────────────┐
│        第三方API库                              │
│  - CTP API (thosttraderapi_se.dll)           │
│  - CTP API (thostmduserapi_se.dll)            │
│  - QDP API                                    │
│  - Femas API                                  │
└───────────────────────────────────────────────────┘
```

---

## 二、核心功能模块

### 2.1 策略框架层 (Strategy Framework)

#### 2.1.1 cwBasicStrategy - 策略基类

**文件**: `cwBasicStrategy.h`

**功能**: 定义用户策略的核心接口和基础功能

**主要接口**:
```cpp
class cwBasicStrategy
{
public:
    // ========== 核心回调接口 ==========
    // 行情更新 - 最核心的回调
    virtual void PriceUpdate(cwMarketDataPtr pPriceData) = 0;

    // 成交回报
    virtual void OnRtnTrade(cwTradePtr pTrade) = 0;

    // 报单回报
    virtual void OnRtnOrder(cwOrderPtr pOrder, cwOrderPtr pOriginOrder) = 0;

    // 撤单成功
    virtual void OnOrderCanceled(cwOrderPtr pOrder) = 0;

    // 策略就绪
    virtual void OnReady() {};

    // 策略定时器
    virtual void OnStrategyTimer(int iTimerId, const char * szMsg) {};


    // ========== 回测专用回调 ==========
    virtual void OnSimulationBegin(int64_t timeStamp) {};
    virtual void OnSimulationPartEnd(int iSimPartID = 0) {};
    virtual void OnSimulationFinished() {};


    // ========== 查询接口 ==========
    // 获取最新行情
    cwMarketDataPtr GetLastestMarketData(std::string InstrumentID);

    // 获取账户信息
    cwAccountPtr GetAccount();

    // 获取活跃订单
    bool GetActiveOrders(std::map<cwActiveOrderKey, cwOrderPtr>& ActiveOrders);
    bool GetActiveOrders(std::string InstrumentID,
                      std::map<cwActiveOrderKey, cwOrderPtr>& ActiveOrders);

    // 获取所有订单
    bool GetAllOrders(std::map<cwSysOrderKey, cwOrderPtr>& Orders);

    // 获取成交记录
    bool GetTrades(std::map<std::string, cwTradePtr>& trades);

    // 获取持仓
    bool GetPositions(std::map<std::string, cwPositionPtr>& PositionMap);

    // 获取净持仓
    int GetNetPosition(std::string InstrumentID);

    // 获取持仓和挂单(合并查询)
    bool GetPositionsAndActiveOrders(
        std::map<std::string, cwPositionPtr>& PositionMap,
        std::map<cwActiveOrderKey, cwOrderPtr>& ActiveOrders);


    // ========== 交易操作接口 ==========
    // 订阅行情
    void SubScribePrice(std::vector<std::string>& SubscribeInstrument);
    void SubScribePrice(const char * pInstrumentID);
    void UnSubScribePrice(std::vector<std::string>& UnSubscribeInstrument);

    // 设置定时器
    void RemoveTimer(int iTimerId);


    // ========== 合约信息查询 ==========
    // 获取合约数据
    cwInstrumentDataPtr GetInstrumentData(std::string InstrumentID);

    // 获取最小变动价位
    double GetTickSize(const char * szInstrumentID);

    // 获取合约乘数
    double GetMultiplier(const char * szInstrumentID);

    // 获取保证金率
    cwMarginRateDataPtr GetMarginRate(const char * szInstrumentID);

    // 获取手续费率
    cwCommissionRateDataPtr GetCommissionRate(const char * szInstrumentID);

    // 获取产品ID
    char * GetProductID(const char * szInstrumentID);

    // 获取交易所ID
    char * GetExchangeID(const char * szInstrumentID);

    // 获取交易时间段
    bool GetTradeTimeSpace(
        const char * szInstrumentID,
        const char * updatetime,
        cwProductTradeTime::cwTradeTimeSpace& iTradeIndex,
        int& iOpen,
        int& iClose);

    // 获取当前交易日
    cwPandoraTrader::cwDate GetTradingDay();
    const char * GetTradingDayStr();


    // ========== 风控查询 ==========
    // 获取撤单次数
    int GetInstrumentCancelCount(std::string InstrumentID);

    // 获取信息量
    int GetInstrumentDeclarationMsgCount(std::string InstrumentID);

    // 是否已订阅
    bool IsThisStrategySubScribed(std::string InstrumentID);

    // 是否回测模式
    inline bool GetIsSimulation() { return m_bIsSimulation; }


    // ========== 策略配置 ==========
    // 策略名称
    virtual std::string GetStrategyName() { return "BasicStrategy"; }

    // 策略版本
    virtual std::string GetStrategyVersion() { return "V1.0.0_20220820"; }

    // 初始化策略
    virtual void InitialStrategy(const char * pConfigFilePath);

    // 初始化合约数据
    virtual bool InitalInstrumentData(const char * pInstrumentDataFilePath = NULL);


private:
    // ========== 内部使用接口(用户不应直接调用) ==========
    virtual void _SetMdSpi(cwMDAPIType apiType, void * pSpi);
    virtual void _SetTradeSpi(cwTradeAPIType apiType, void *pSpi);
    virtual void _SetIsSimulation(bool IsSimulation = false);

    // 报单函数(内部使用)
    cwOrderPtr _InputLimitOrder(...);
    cwOrderPtr _InputFAKOrder(...);
    cwOrderPtr _InputFOKOrder(...);
    cwOrderPtr _EasyInputOrder(...);
    std::deque<cwOrderPtr> _EasyInputMultiOrder(...);

    bool _CancelOrder(cwOrderPtr& pOrder);

    // 定时器函数(内部使用)
    bool _SetTimer(int iTimerId, int iElapse, const char* szMsg = nullptr);


private:
    // ========== 内部成员变量(封装在库中) ==========
    std::thread                          m_StrategyTimerWorkingThread;
    volatile bool                        m_bStrategyTimerWorkingThreadRun;
    std::unordered_map<int, int>         m_cwTimerElapseMap;
    std::unordered_map<int, std::string>  m_cwTimerId2MsgMap;

    cwProductTradeTime                   m_ProductTradeTime;
    cwPandoraTrader::cwChinaTradingCalendar  m_TradingCalendar;

    std::set<std::string>             m_SubscribedInstrumentSet;
    std::unordered_map<std::string, cwInstrumentDataPtr> m_InstrumentMap;
    std::map<std::string, cwMarketDataPtr>  m_MarketDataMap;

    // 行情数据互斥锁
    cwMUTEX                        m_MarketDataUpdateMutex;

    // 交易SPI对象指针
    void *                           m_pTradeSpi;
    cwTradeAPIType                   m_TradeApiType;

    // 行情SPI对象指针
    void *                           m_pMdSpi;
    cwMDAPIType                      m_MdApiType;
};
```

**核心作用**:
1. ✅ **定义策略开发接口** - 用户只需继承并实现虚函数
2. ✅ **封装底层细节** - 用户不需要关心CTP API细节
3. ✅ **提供查询功能** - 账户、持仓、订单、合约等信息一键查询
4. ✅ **提供交易功能** - 统一的下单、撤单接口
5. ✅ **管理策略生命周期** - 初始化、就绪、定时器等
6. ✅ **风控查询** - 撤单次数、信息量等

---

#### 2.1.2 cwBasicKindleStrategy - K线策略基类

**功能**: 扩展 cwBasicStrategy,增加K线数据处理能力

**主要功能**:
- K线数据订阅和管理
- K线数据缓存
- K线回调接口
- 支持多种时间周期(1分钟、5分钟、15分钟、30分钟、1小时等)

**主要接口**:
```cpp
class cwBasicKindleStrategy : public cwBasicStrategy
{
public:
    // K线数据结构
    struct cwKindleStick
    {
        int64_t     StartTime;    // 开始时间戳
        int64_t     EndTime;      // 结束时间戳
        double      OpenPrice;    // 开盘价
        double      HighestPrice; // 最高价
        double      LowestPrice;  // 最低价
        double      ClosePrice;   // 收盘价
        int32_t     Volume;       // 成交量
        double      Turnover;     // 成交额
    };

    typedef std::shared_ptr<cwKindleStick> cwKindleStickPtr;
    typedef std::deque<cwKindleStickPtr> cwKindleSeriesPtr;

    // K线生成回调
    virtual void OnBar(bool bFinished, int iTimeScale,
                    cwKindleSeriesPtr pKindleSeries) {};

    // 获取K线数据
    cwKindleSeriesPtr GetKindleSeries(std::string InstrumentID, int iTimeScale);

    // 支持的时间周期
    // 60=1分钟, 300=5分钟, 900=15分钟, 1800=30分钟,
    // 3600=1小时, 14400=4小时, 86400=1天
};
```

**核心作用**:
- ✅ 简化K线策略开发
- ✅ 自动K线数据聚合
- ✅ 多时间周期支持
- ✅ K线历史数据管理

---

#### 2.1.3 cwAgentManager - 代理管理器

**文件**: `cwAgentManager.h`

**功能**: 管理多个Agent,支持多代理模式

**核心功能**:
- Agent注册/注销
- 订单路由(根据InstrumentID路由到对应Agent)
- Agent级别的持仓和订单管理
- 独占模式(一个合约只能有一个Agent)

**主要接口**:
```cpp
class cwAgentManager
{
public:
    // ========== 注册/注销 ==========
    // 注册Agent
    int RegisterAgent(std::string instrumentid, cwBasicAgent * pAgent,
                    bool bMonopoly = false);

    // 注销Agent
    int UnRegisterAgent(std::string instrumentid, int iAgentId);
    int UnRegisterAgent(int iAgentId);

    // 检查是否有Agent
    virtual bool HasAgent(std::string instrumentid);


    // ========== 交易操作(通过Agent) ==========
    // 下单
    cwOrderPtr InputLimitOrder(int agentid, ...);
    cwOrderPtr InputFAKOrder(int agentid, ...);
    cwOrderPtr InputFOKOrder(int agentid, ...);
    cwOrderPtr EasyInputOrder(int agentid, ...);
    std::deque<cwOrderPtr> EasyInputMultiOrder(int agentid, ...);

    // 撤单
    bool CancelOrder(int agentid, cwOrderPtr pOrder);


    // ========== 查询操作(通过Agent) ==========
    // 获取最新行情
    cwMarketDataPtr GetLastestMarketData(std::string InstrumentID);

    // 获取持仓和挂单
    bool GetPositionsAndActiveOrders(
        std::map<std::string, cwPositionPtr>& PositionMap,
        std::map<cwActiveOrderKey, cwOrderPtr>& ActiveOrders);

    // 获取交易时间段
    bool GetTradeTimeSpace(...);

    // 获取最小变动价位
    double GetTickSize(const char * szInstrumentID);


    // ========== 内部回调(系统使用) ==========
    virtual void _PriceUpdate(cwMarketDataPtr pPriceData);
    virtual void _OnRtnTrade(cwTradePtr pTrade);
    virtual void _OnRtnOrder(cwOrderPtr pOrder, cwOrderPtr pOriginOrder);
    virtual void _OnOrderCanceled(cwOrderPtr pOrder);
    virtual void _OnRspOrderInsert(cwOrderPtr pOrder, cwRspInfoPtr pRspInfo);
    virtual void _OnRspOrderCancel(cwOrderPtr pOrder, cwRspInfoPtr pRspInfo);


private:
    // Agent容器
    struct cwAgentContainer
    {
        int                     MonopolyAgentID;    // 独占Agent ID
        cwBasicAgent *           pMonopolyAgent;    // 独占Agent指针
        std::unordered_map<int, cwBasicAgent *> pAgentMap; // Agent映射
    };

    // 数据结构
    cwBasicKindleStrategy *                        m_pBasicStrategy;
    std::unordered_map<int, cwBasicAgent *>         m_TotalAgentMap;         // 所有Agent
    std::unordered_map<std::string, cwAgentContainerPtr> m_AgentContainerMap; // 按合约分组
    std::unordered_map<std::string, int>          m_OrderRefToAgentIDMap; // 订单→Agent映射

    std::atomic<int>                             m_iAgentID;     // Agent ID生成器
};
```

**核心作用**:
- ✅ 支持多策略并行运行
- ✅ 按合约隔离不同策略
- ✅ 独占模式避免冲突
- ✅ Agent级别的订单和持仓管理
- ✅ 简化复杂策略开发(如配对交易、多合约策略)

---

#### 2.1.4 cwBasicAgent - 代理基类

**文件**: `cwBasicAgent.h`

**功能**: Agent基类,与cwBasicStrategy类似的接口

**主要接口**:
```cpp
class cwBasicAgent
{
public:
    // ========== 核心回调 ==========
    virtual void PriceUpdate(cwMarketDataPtr pPriceData) {};
    virtual void OnRtnTrade(cwTradePtr pTrade) {};
    virtual void OnRtnOrder(cwOrderPtr pOrder, cwOrderPtr pOriginOrder) {};
    virtual void OnOrderCanceled(cwOrderPtr pOrder) {};
    virtual void OnRspOrderInsert(cwOrderPtr pOrder, cwRspInfoPtr pRspInfo) {};
    virtual void OnRspOrderCancel(cwOrderPtr pOrder, cwRspInfoPtr pRspInfo) {};


    // ========== 交易操作 ==========
    // 下单
    cwOrderPtr InputLimitOrder(...);
    cwOrderPtr InputFAKOrder(...);
    cwOrderPtr InputFOKOrder(...);
    cwOrderPtr EasyInputOrder(...);
    std::deque<cwOrderPtr> EasyInputMultiOrder(...);

    // 撤单
    bool CancelOrder(cwOrderPtr pOrder);


    // ========== 查询操作 ==========
    // 获取最新行情
    cwMarketDataPtr GetLastestMarketData(std::string InstrumentID);

    // 获取持仓和挂单
    bool GetPositionsAndActiveOrders(
        std::map<std::string, cwPositionPtr>& PositionMap,
        std::map<cwActiveOrderKey, cwOrderPtr>& ActiveOrders);

    // 获取净持仓和挂单
    bool GetNetPositionAndActiveOrders(
        std::string InstrumentID,
        int & iPosition,
        std::map<cwActiveOrderKey, cwOrderPtr> & ActiveOrders);

    // 获取交易时间段
    bool GetTradeTimeSpace(...);

    // 获取最小变动价位
    double GetTickSize(const char * szInstrumentID);


    // ========== Agent状态管理 ==========
    // 设置Agent工作状态
    void SetAgentWorking(bool bWork);

    // 获取Agent工作状态
    bool GetAgentWorking();


private:
    // ========== 内部成员 ==========
    bool                                      m_bAgentWorking;  // 工作状态
    bool                                      m_bMonopoly;      // 是否独占
    int                                       m_iAgentId;       // Agent ID
    cwAgentManager *                          m_pAgentManager;  // 管理器指针
    std::string                               m_strInstrumentID;// 关联的合约
};
```

**核心作用**:
- ✅ 与cwBasicStrategy类似的接口
- ✅ 支持细粒度的策略控制
- ✅ 可以有多个Agent管理不同合约
- ✅ 独占模式防止冲突

---

### 2.2 SPI接口层 (SPI Interface Layer)

#### 2.2.1 cwBasicMdSpi - 行情SPI基类

**文件**: `cwBasicMdSpi.h`

**功能**: 行情SPI的统一抽象基类

**主要接口**:
```cpp
class cwBasicMdSpi
{
public:
    enum PriceServerStatus
    {
        Status_UnConnected = 0,
        Status_Connected,
        Status_Logined
    };

    // ========== 构造/析构 ==========
    cwBasicMdSpi(cwMDAPIType apiType);
    virtual ~cwBasicMdSpi();


    // ========== 订阅接口 ==========
    // 订阅行情
    virtual void SubscribeMarketData(std::vector<std::string>& SubscribeInstrument) = 0;

    // 取消订阅
    virtual void UnSubscribeMarketData(std::vector<std::string>& UnSubscribeInstrument) = 0;

    // 订阅所有(部分API支持)
    virtual void SubscribeMarketDataAll(bool bAll);


    // ========== 连接管理 ==========
    // 连接服务器
    virtual void Connect(const char * pFront) = 0;

    // 断开连接
    virtual void DisConnect() = 0;

    // 设置登录信息
    void SetUserLoginField(cwFtdcBrokerIDType BrokerID,
                        cwFtdcUserIDType UserID,
                        cwFtdcPasswordType PassWord);

    // 等待结束
    void WaitForFinish();


    // ========== 状态查询 ==========
    inline PriceServerStatus GetCurrentStatus() { return m_CurrentStatus; }

    inline const char * GetCurrentStatusString() { /* 实现略 */ }

    inline int GetMarketDataDequeSize() { return (int)m_DepthMarketDataDeque.size(); }


    // ========== 查询接口 ==========
    // 获取最新行情
    inline cwMarketDataPtr GetLastestMarketData(std::string InstrumentID)
    {
        cwAUTOMUTEX mt(m_MarketDataUpdateMutex, true);
        auto it = m_LastestMarketDataMap.find(InstrumentID);
        if (it != m_LastestMarketDataMap.end()
            && it->second.get() != NULL)
        {
            return it->second;
        }
        return cwMarketDataPtr();
    }


    // ========== 策略注册 ==========
    virtual void RegisterTradeSPI(cwBasicTradeSpi * pTradeSpi) {};
    virtual void RegisterStrategy(cwBasicStrategy * pStrategy) {};


    // ========== 内部回调(子类实现) ==========
    virtual void _OnRtnDepthMarketData(cwMarketDataPtr pMarketData) = 0;
    virtual void _OnFrontConnected() = 0;
    virtual void _OnFrontDisconnected(int nReason) = 0;
    virtual void _OnRspUserLogin(cwRspInfoPtr pRspInfo) = 0;


protected:
    // ========== 内部成员变量 ==========
    std::unordered_map<std::string, cwMarketDataPtr>  m_LastestMarketDataMap;  // 最新行情缓存
    std::deque<cwMarketDataPtr>                     m_DepthMarketDataDeque;  // 行情队列
    cwMUTEX                                          m_MarketDataUpdateMutex; // 互斥锁

    PriceServerStatus                                m_CurrentStatus;    // 当前状态

    cwBasicTradeSpi *                              m_pTradeSpi;         // 交易SPI指针
    cwBasicStrategy *                              m_pStrategy;         // 策略指针

    cwMDAPIType                                    m_MdApiType;         // API类型

    // 登录信息
    cwFtdcBrokerIDType                            m_szBrokerID;
    cwFtdcUserIDType                             m_szUserID;
    cwFtdcPasswordType                            m_szPassWord;
};
```

**核心作用**:
- ✅ 统一不同行情API的接口
- ✅ 行情数据缓存和管理
- ✅ 行情订阅和取消订阅
- ✅ 连接状态管理
- ✅ 与策略层的接口适配

---

#### 2.2.2 cwBasicTradeSpi - 交易SPI基类

**文件**: `cwBasicTradeSpi.h`

**功能**: 交易SPI的统一抽象基类

**主要接口**:
```cpp
class cwBasicTradeSpi
{
public:
    enum TradeServerStatus
    {
        Status_UnConnected = 0,
        Status_Connected,
        Status_Logined,
        Status_Initial,
        Status_Normal
    };

    // ========== 构造/析构 ==========
    cwBasicTradeSpi(cwTradeAPIType apiType);
    cwBasicTradeSpi(cwTradeAPIType apiType, const char * pLogFileName);
    ~cwBasicTradeSpi();


    // ========== 策略注册 ==========
    virtual void RegisterBasicStrategy(cwBasicStrategy * pBasicStrategy,
                                    void * pSpi = NULL) = 0;


    // ========== 连接管理 ==========
    // 连接服务器
    virtual void Connect(const char * pFront) = 0;

    // 断开连接
    virtual void DisConnect() = 0;

    // 设置登录信息
    void SetUserLoginField(cwFtdcBrokerIDType BrokerID,
                        cwFtdcUserIDType UserID,
                        cwFtdcPasswordType PassWord,
                        cwFtdcProductInfoType ProductInfo);

    // 设置认证信息(CTP 6.5.1+)
    void SetAuthenticateInfo(cwFtdcAppIDType AppID,
                           cwFtdcPasswordType AuthCode);

    // 保存合约信息到文件
    void SetSaveInstrumentDataToFile(bool bSave);

    // 断线退出
    void SetDisConnectExit(bool bExit);

    // 等待结束
    void WaitForFinish();


    // ========== 状态查询 ==========
    inline TradeServerStatus GetCurrentStatus() { return m_CurrentStatus; }

    inline const char * GetCurrentStatusString() { /* 实现略 */ }


    // ========== 查询接口 ==========
    // 获取账户信息
    inline cwAccountPtr GetAccount() { return m_pAccount; }

    // 获取持仓
    inline std::map<std::string, cwPositionPtr> GetPosition(bool ClearChangedFlag = true);

    // 获取活跃订单
    inline std::map<cwActiveOrderKey, cwOrderPtr> GetActiveOrders(bool ClearChangedFlag = true);

    // 获取所有订单
    inline std::map<cwSysOrderKey, cwOrderPtr> GetAllOrders(bool ClearChangedFlag = true);


    // ========== 交易操作(通过策略) ==========
    // 下单(由策略调用)
    virtual cwOrderPtr ReqOrderInsert(cwOrderPtr pOrder) = 0;

    // 撤单(由策略调用)
    virtual int CancelOrder(cwOrderPtr pOrder) = 0;


    // ========== 内部回调(子类实现) ==========
    virtual void _OnRtnOrder(cwOrderPtr pOrder, cwOrderPtr pOriginOrder) = 0;
    virtual void _OnRtnTrade(cwTradePtr pTrade) = 0;
    virtual void _OnOrderCanceled(cwOrderPtr pOrder) = 0;
    virtual void _OnFrontConnected() = 0;
    virtual void _OnFrontDisconnected(int nReason) = 0;
    virtual void _OnRspUserLogin(cwRspInfoPtr pRspInfo) = 0;
    virtual void _OnRspQryTradingAccount(cwAccountPtr pAccount) = 0;
    virtual void _OnRspQryInvestorPosition(
        std::map<std::string, cwPositionPtr>& PositionMap) = 0;


protected:
    // ========== 内部成员变量 ==========
    // 账户信息
    cwAccountPtr                          m_pAccount;

    // 持仓信息
    std::map<std::string, cwPositionPtr>   m_PositionMap;
    cwMUTEX                               m_PositionMutex;

    // 订单信息
    std::map<cwActiveOrderKey, cwOrderPtr>    m_ActiveOrders;  // 活跃订单
    std::map<cwSysOrderKey, cwOrderPtr>       m_AllOrders;     // 所有订单
    cwMUTEX                                m_OrderMutex;

    // 交易API类型
    cwTradeAPIType                        m_TradeApiType;

    // 策略指针
    cwBasicStrategy *                      m_pStrategy;

    // 状态
    TradeServerStatus                      m_CurrentStatus;

    // 登录信息
    cwFtdcBrokerIDType                    m_szBrokerID;
    cwFtdcUserIDType                     m_szUserID;
    cwFtdcPasswordType                    m_szPassWord;
    cwFtdcProductInfoType                m_szProductInfo;
    cwFtdcAppIDType                      m_szAppID;
    cwFtdcPasswordType                    m_szAuthCode;
};
```

**核心作用**:
- ✅ 统一不同交易API的接口
- ✅ 订单管理和状态跟踪
- ✅ 持仓管理和同步
- ✅ 账户信息管理
- ✅ 与策略层的接口适配
- ✅ 风控检查(撤单次数、自成交等)

---

#### 2.2.3 cwBasicSimulator - 模拟器基类

**功能**: 回测模拟器的基础抽象

**主要接口**:
```cpp
class cwBasicSimulator
{
public:
    virtual ~cwBasicSimulator() {}

    // ========== 模拟器接口 ==========
    // 初始化模拟器
    virtual void InitialSimulator(const char * pConfigFilePath) = 0;

    // 开始模拟
    virtual bool SimulationStart() = 0;

    // 只回放数据不提供交易功能
    virtual bool NoTradingSimulationStart() = 0;

    // 启动行情服务
    virtual bool StartMarketDataServer() = 0;

    // 设置行情SPI
    virtual void SetMdSpi(void * pMdSpi) = 0;

    // 设置交易SPI
    virtual void SetTradeSpi(void * pTradeSpi) = 0;


    // ========== 查询接口 ==========
    virtual cwPandoraTrader::cwDate GetTradingDay() = 0;
};
```

**核心作用**:
- ✅ 提供回测模拟的统一接口
- ✅ 抽象不同模拟实现(历史数据回放、实时模拟等)
- ✅ 与实盘API保持一致性

---

### 2.3 具体SPI实现 (Concrete SPI Implementations)

#### 2.3.1 cwFtdMdSpi - CTP行情SPI

**文件**: `cwFtdMdSpi.h`

**继承**: `cwBasicMdSpi`

**功能**: 封装CTP行情API (CThostFtdcMdApi)

**核心实现**:
```cpp
class cwFtdMdSpi : public CThostFtdcMdSpi, public cwBasicMdSpi
{
public:
    // ========== 实现CTP SPI回调 ==========
    // 连接成功
    virtual void OnFrontConnected() override;

    // 连接断开
    virtual void OnFrontDisconnected(int nReason) override;

    // 登录响应
    virtual void OnRspUserLogin(
        CThostFtdcRspUserLoginField *pRspUserLoginField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 行情回调 - 最核心!
    virtual void OnRtnDepthMarketData(
        CThostFtdcDepthMarketDataField *pDepthMarketDataField) override;

    // ========== 实现cwBasicMdSpi虚函数 ==========
    virtual void SubscribeMarketData(std::vector<std::string>& SubscribeInstrument) override;

    virtual void UnSubscribeMarketData(std::vector<std::string>& UnSubscribeInstrument) override;

    virtual void Connect(const char * pFront) override;

    virtual void DisConnect() override;

    virtual void RegisterStrategy(cwBasicStrategy * pStrategy) override;

    virtual void _OnRtnDepthMarketData(cwMarketDataPtr pMarketData) override;


private:
    // CTP API对象
    CThostFtdcMdApi * m_pMdApi;

    // CTP SPI对象指针
    CThostFtdcMdSpi * m_pMdSpi;

    // 订阅合约列表
    std::vector<std::string> m_SubscribeInstrument;
};
```

**核心作用**:
- ✅ 封装CTP行情API
- ✅ 实现行情订阅
- ✅ 转换CTP数据格式到统一格式
- ✅ 管理CTP连接状态

---

#### 2.3.2 cwFtdTradeSpi - CTP交易SPI

**文件**: `cwFtdTradeSpi.h`

**继承**: `CThostFtdcTraderSpi`, `cwBasicTradeSpi`

**功能**: 封装CTP交易API (CThostFtdcTraderApi)

**核心实现**:
```cpp
class cwFtdTradeSpi : public CThostFtdcTraderSpi, public cwBasicTradeSpi
{
public:
    // ========== 实现CTP交易SPI回调 ==========
    // 连接成功
    virtual void OnFrontConnected() override;

    // 连接断开
    virtual void OnFrontDisconnected(int nReason) override;

    // 登录响应
    virtual void OnRspUserLogin(
        CThostFtdcRspUserLoginField *pRspUserLoginField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 报单响应
    virtual void OnRspOrderInsert(
        CThostFtdcInputOrderField *pInputOrderField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 报单回报
    virtual void OnRtnOrder(CThostFtdcOrderField *pOrder) override;

    // 成交回报
    virtual void OnRtnTrade(CThostFtdcTradeField *pTrade) override;

    // 撤单响应
    virtual void OnRspOrderAction(
        CThostFtdcInputOrderActionField *pInputOrderActionField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 错误回报
    virtual void OnRspError(CThostFtdcRspInfoField *pRspInfo,
                           int nRequestID,
                           bool bIsLast) override;

    // 查询账户
    virtual void OnRspQryTradingAccount(
        CThostFtdcTradingAccountField *pTradingAccountField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 查询持仓
    virtual void OnRspQryInvestorPosition(
        CThostFtdcInvestorPositionField *pInvestorPositionField,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;

    // 查询订单
    virtual void OnRspQryOrder(
        CThostFtdcOrderField *pOrder,
        CThostFtdcRspInfoField *pRspInfo,
        int nRequestID,
        bool bIsLast) override;


    // ========== 实现cwBasicTradeSpi虚函数 ==========
    virtual void RegisterBasicStrategy(cwBasicStrategy * pBasicStrategy,
                                    void * pSpi = NULL) override;

    virtual void Connect(const char * pFront) override;

    virtual void DisConnect() override;

    virtual cwOrderPtr ReqOrderInsert(cwOrderPtr pOrder) override;

    virtual int CancelOrder(cwOrderPtr pOrder) override;


private:
    // CTP API对象
    CThostFtdcTraderApi * m_pTraderApi;

    // CTP SPI对象指针
    CThostFtdcTraderSpi * m_pTraderSpi;

    // 请求ID生成器
    int m_nRequestID;
};
```

**核心作用**:
- ✅ 封装CTP交易API
- ✅ 实现报单/撤单
- ✅ 转换CTP数据格式到统一格式
- ✅ 管理订单状态
- ✅ 同步账户/持仓信息
- ✅ 风控检查(撤单限制、自成交检查)

---

#### 2.3.3 cwSimMdSpi - 模拟行情SPI

**文件**: `cwSimMdSpi.h`

**继承**: `cwBasicMdSpi`

**功能**: 回测模拟行情SPI

**核心作用**:
- ✅ 从历史文件读取行情
- ✅ 支持CSV和二进制格式
- ✅ 模拟行情推送
- ✅ 与实盘API保持一致性

---

#### 2.3.4 cwSimTradeSpi - 模拟交易SPI

**文件**: `cwSimTradeSpi.h`

**继承**: `cwBasicTradeSpi`

**功能**: 回测模拟交易SPI + 撮合引擎

**核心作用**:
- ✅ 模拟报单处理
- ✅ 实现撮合引擎
- ✅ 生成模拟成交
- ✅ 维护模拟持仓
- ✅ 与实盘API保持一致性

---

#### 2.3.5 cwFemasMdSpi / cwFemasTradeSpi - Femas SPI

**继承**: `cwBasicMdSpi` / `cwBasicTradeSpi`

**功能**: 封装飞马(Femas)交易所API

**核心作用**:
- ✅ 支持Femas交易所
- ✅ 与CTP保持一致性
- ✅ 可切换API无需修改策略

---

### 2.4 模拟器实现 (Simulator Implementation)

#### 2.4.1 cwPegasusSimulator - 潘多拉回测引擎

**文件**: `cwPegasusSimulator.h`

**继承**: `cwBasicSimulator`

**功能**: 完整的Tick级别回测模拟引擎

**核心功能**:
```cpp
class cwPegasusSimulator : public cwBasicSimulator
{
public:
    // ========== 初始化 ==========
    cwPegasusSimulator();
    ~cwPegasusSimulator();

    // 初始化模拟器
    void InitialSimulator(const char * pConfigFilePath) override;

    // 自定义数据解析
    void InitialSimulator(
        const char * pConfigFilePath,
        bool(*pParserTickDataRow)(CsvRow* pRow, cwMarketDataPtr& pData));


    // ========== 启动 ==========
    // 开始模拟
    bool SimulationStart() override;

    // 只回放数据
    bool NoTradingSimulationStart();

    // 启动行情服务
    virtual bool StartMarketDataServer() override;


    // ========== 查询请求 ==========
    // 查询合约
    virtual int ReqQryInstrument();

    // 查询持仓
    virtual int ReqQryPosition();

    // 查询订单
    virtual int ReqQryOrders();

    // 查询成交
    virtual int ReqQryTrades();


    // ========== 交易请求 ==========
    // 报单
    virtual int ReqOrderInsert(cwOrderPtr pOrder);

    // 撤单
    virtual int CancelOrder(cwOrderPtr pOrder);


    // ========== 查询接口 ==========
    // 获取交易日
    virtual cwPandoraTrader::cwDate GetTradingDay() override;

    // 获取订单
    cwOrderPtr GetOrder(cwOrderPtr pOrder);

    // 获取成交
    cwTradePtr GetTrade(cwOrderPtr pOrder, double dTradePrice, int iTradeCnt = 1);


    // ========== 自定义数据接口 ==========
    // 添加自定义数据
    int AddCustomData(cwMarketDataPtr pData,
                     bool bSimulationPartEnd = false,
                     bool bSimulationFinish = false,
                     int SimPartID = 0);

    int GetCustomDataDequeSize();


    // ========== 公开成员 ==========
    // 回测引擎状态
    cwFtdcDateType                    m_CurrentTradingDay;      // 交易日
    cwFtdcDateType                    m_CurrentActionDay;       // 自然日
    cwFtdcTimeType                    m_CurrentSimulationTime;   // 模拟时间
    volatile bool                      m_bSimulationFinished;     // 回测结束
    cwSettlement                      m_cwSettlement;           // 结算模块

    // 模拟器名称
    std::string                        m_strSimulatorName;

    // Tick交易管理器
    cwTickTradeManager                 m_cwTickManager;


private:
    // ========== 回测类型 ==========
    enum SIMTYPE : int
    {
        type_CSV_file = 0,          // CSV文件
        type_BIN_file,               // 二进制文件
        type_CSV_List_file,          // CSV序列文件
        type_BIN_List_file,          // 二进制序列文件
        type_DB,                    // 数据库
        type_REAL_Time_Quote,        // 实时行情
        type_Custom_Quote            // 用户自定义数据
    };

    SIMTYPE                            m_SimType;


    // ========== 数据源管理 ==========
    // 历史数据文件列表
    std::deque<HisMarketData>        m_HisMarketDataDeque;

    // 行情数据队列
    std::deque<cwMarketDataPtr>    m_MarketDataDeque;


    // ========== 撮合引擎 ==========
    // 限价订单簿
    std::map<double, std::deque<cwOrderPtr>>   m_BuyLimitOrderBook;  // 买单
    std::map<double, std::deque<cwOrderPtr>>   m_SellLimitOrderBook; // 卖单

    // 订单映射
    std::map<cwActiveOrderKey, cwOrderPtr>      m_OrderMap;


    // ========== 撮合核心 ==========
    // 撮合函数
    void MatchEngine(cwMarketDataPtr pMarketData);

    // 限价单撮合
    void MatchLimitOrder(cwMarketDataPtr pMarketData);

    // 市价单撮合
    void MatchMarketOrder(cwOrderPtr pOrder);

    // 生成成交
    cwTradePtr GenerateTrade(cwOrderPtr pOrder, double dTradePrice, int iTradeCnt);
};
```

**核心作用**:
- ✅ Tick级别精确回测
- ✅ 支持多种历史数据格式
- ✅ 实现撮合引擎
- ✅ 生成模拟成交
- ✅ 维护模拟持仓
- ✅ 结算和盈亏计算

---

### 2.5 业务逻辑层 (Business Logic Layer)

#### 2.5.1 持仓管理 (Position Management)

**核心功能**:
```cpp
// 持仓数据结构
struct cwPositionData
{
    std::string    InstrumentID;  // 合约代码
    int32_t       Position;      // 净持仓
    int32_t       LongPosition;  // 多头持仓
    int32_t       ShortPosition; // 空头持仓
    double        AvgPrice;      // 均价
    double        PositionCost;  // 持仓成本
    double        PositionProfit;// 持仓盈亏
    double        OpenVolume;    // 开仓量
    double        CloseVolume;   // 平仓量
};

// 持仓管理器
class cwPositionManager
{
public:
    // 更新持仓(收到行情时)
    void UpdatePosition(cwMarketDataPtr pMarketData);

    // 更新持仓(成交时)
    void UpdatePosition(cwTradePtr pTrade);

    // 计算持仓盈亏
    void CalculatePositionProfit(cwMarketDataPtr pMarketData);

    // 同步持仓(查询回报)
    void SyncPosition(std::map<std::string, cwPositionPtr>& PositionMap);

    // 获取持仓
    std::map<std::string, cwPositionData> GetAllPositions();

    // 获取净持仓
    int GetNetPosition(std::string InstrumentID);
};
```

**核心作用**:
- ✅ 维护本地持仓状态
- ✅ 计算持仓盈亏
- ✅ 同步柜台持仓数据
- ✅ 支持今仓/昨仓区分
- ✅ 支持多头/空头区分

---

#### 2.5.2 订单管理 (Order Management)

**核心功能**:
```cpp
// 订单管理器
class cwOrderManager
{
public:
    // 添加订单(下单请求)
    cwOrderPtr AddOrder(cwOrderPtr pOrder);

    // 更新订单(报单回报)
    void UpdateOrder(cwOrderPtr pOrder, cwOrderPtr pOriginOrder);

    // 更新订单状态
    void UpdateOrderStatus(cwOrderPtr pOrder, cwFtdcOrderStatusType Status);

    // 移除订单(订单完成)
    void RemoveOrder(cwOrderPtr pOrder);

    // 获取活跃订单
    std::map<cwActiveOrderKey, cwOrderPtr> GetActiveOrders();

    // 获取所有订单
    std::map<cwSysOrderKey, cwOrderPtr> GetAllOrders();

    // 根据OrderRef获取订单
    cwOrderPtr GetOrderByRef(cwActiveOrderKey OrderRef);

    // 根据SysID获取订单
    cwOrderPtr GetOrderBySysID(cwSysOrderKey SysID);

    // 查找相关订单(用于自成交检查)
    std::vector<cwOrderPtr> FindRelatedOrders(
        std::string InstrumentID,
        cwFtdcDirectionType Direction);


    // ========== 风控功能 ==========
    // 撤单次数限制
    bool CheckCancelCount(std::string InstrumentID);

    // 自成交检查
    bool CheckSelfTrade(cwOrderPtr pOrder);

    // 大单检查
    bool CheckLargeOrder(cwOrderPtr pOrder);


private:
    // 订单存储
    std::map<cwActiveOrderKey, cwOrderPtr>    m_ActiveOrders;  // 活跃订单
    std::map<cwSysOrderKey, cwOrderPtr>       m_AllOrders;     // 所有订单

    // 撤单次数统计
    std::map<std::string, int>               m_CancelCountMap;

    // 自成交检测
    std::map<std::string, std::deque<cwOrderPtr>>  m_PendingOrders;
};
```

**核心作用**:
- ✅ 维护所有订单状态
- ✅ 订单生命周期管理
- ✅ 订单路由(CTP/模拟)
- ✅ 撤单次数风控
- ✅ 自成交检查
- ✅ 大单检查

---

#### 2.5.3 账户管理 (Account Management)

**核心功能**:
```cpp
// 账户管理器
class cwAccountManager
{
public:
    // 更新账户信息(查询回报)
    void UpdateAccount(cwAccountPtr pAccount);

    // 计算可用资金
    double CalculateAvailable(cwAccountPtr pAccount);

    // 计算权益
    double CalculateBalance(cwAccountPtr pAccount);

    // 计算持仓盈亏
    double CalculatePositionProfit(std::map<std::string, cwPositionPtr>& PositionMap);

    // 计算平仓盈亏
    double CalculateCloseProfit();

    // 计算总盈亏
    double CalculateTotalProfit();


    // 获取账户信息
    cwAccountPtr GetAccount();

    // 获取可用资金
    double GetAvailable();

    // 获取权益
    double GetBalance();

    // 获取保证金占用
    double GetMargin();

    // 获取手续费
    double GetCommission();
};
```

**核心作用**:
- ✅ 维护账户资金状态
- ✅ 计算各项资金指标
- ✅ 同步柜台账户数据
- ✅ 实时盈亏计算

---

#### 2.5.4 风控管理 (Risk Management)

**核心功能**:
```cpp
// 风控管理器
class cwRiskManager
{
public:
    // ========== 撤单次数风控 ==========
    // 检查撤单次数
    bool CheckCancelCount(std::string InstrumentID);

    // 增加撤单次数
    void IncrementCancelCount(std::string InstrumentID);

    // 重置撤单次数
    void ResetCancelCount(std::string InstrumentID);


    // ========== 自成交检查 ==========
    // 检查自成交风险
    bool CheckSelfTrade(cwOrderPtr pNewOrder);

    // 记录挂单
    void RecordPendingOrder(cwOrderPtr pOrder);

    // 移除挂单
    void RemovePendingOrder(cwOrderPtr pOrder);


    // ========== 资金检查 ==========
    // 检查资金是否充足
    bool CheckSufficientFund(cwOrderPtr pOrder, cwAccountPtr pAccount);

    // 计算所需保证金
    double CalculateRequiredMargin(cwOrderPtr pOrder);


    // ========== 持仓检查 ==========
    // 检查持仓限制
    bool CheckPositionLimit(std::string InstrumentID, int iAddPosition);

    // 检查是否临近交割
    bool CheckDeliveryDate(std::string InstrumentID);


    // ========== 信息量风控 ==========
    // 检查信息量
    bool CheckDeclarationMsg(std::string InstrumentID);

    // 增加信息量
    void IncrementDeclarationMsg(std::string InstrumentID);


private:
    // 撤单次数统计
    std::map<std::string, int>               m_CancelCountMap;

    // 挂单列表(用于自成交检查)
    std::map<std::string,
        std::deque<cwOrderPtr>>               m_PendingOrders;

    // 风控参数
    int                                    m_iMaxCancelPerTick;    // 每Tick最大撤单次数
    int                                    m_iMaxCancelPerDay;     // 每日最大撤单次数
    double                                 m_dMaxPositionRatio;   // 最大持仓比例
};
```

**核心作用**:
- ✅ 撤单次数限制
- ✅ 自成交检查和防止
- ✅ 资金充足性检查
- ✅ 持仓限制检查
- ✅ 交割日期检查
- ✅ 信息量风控

---

### 2.6 工具类层 (Utility Layer)

#### 2.6.1 cwTickTradeManager - Tick交易管理器

**文件**: `cwTickTradeManager.h`

**功能**: 统计Tick级别的交易量

**核心功能**:
```cpp
class cwTickTradeManager
{
public:
    // 更新价格
    void UpdatePrice(cwMarketDataPtr pPriceData);

    // 设置合约数据
    void SetInstrumentData(std::unordered_map<std::string, cwInstrumentDataPtr>& InstrumentMap);

    // 获取当前Tick交易量
    std::map<int64_t, int64_t>& GetCurrentTradeMap();

    // 获取当前买入量
    int64_t GetCurrentBuyVolume();

    // 获取当前卖出量
    int64_t GetCurrentSellVolume();

    // 获取总交易量统计
    std::map<int64_t, uint64_t>& GetTotalTradeMap();

    // 获取总交易笔数
    std::map<uint64_t, int64_t>& GetTotalTradeVolumeNumMap();

    // 获取总Tick数
    std::map<uint64_t, uint32_t>& GetTotalTickVolumeNumMap();

    // 获取档位变化
    std::map<uint32_t, uint32_t> GetLevelChange(
        cwMarketDataPtr pPrePriceData,
        cwMarketDataPtr pCurPriceData);

    // 保存统计
    void SaveTotalTradeMap();
    void SaveTotalTradeVolumeNumMap();
    void SaveTotalTickVolumeNumMap();

    // 重置统计
    void Reset();
    void ResetTotalTradeMap();
    void ResetTotalTradeVolumeNumMap();
    void ResetTotalTickVolumeNumMap();


private:
    // 合约数据
    std::unordered_map<std::string, cwInstrumentDataPtr>  m_InstrumentMap;

    // 前一次行情
    std::map<std::string, cwMarketDataPtr>            m_PreMarketDataMap;

    // 当前Tick交易量 (Key:Price*1000, Value:Volume)
    std::map<int64_t, int64_t>                         m_CurrentTradeMap;

    // 当前买入量
    int64_t                                            m_iCurrentBuyVolume;

    // 当前卖出量
    int64_t                                            m_iCurrentSellVolume;

    // 总交易量统计
    std::map<int64_t, uint64_t>                        m_TotalTradeMap;

    // 总交易笔数
    std::map<uint64_t, int64_t>                       m_TotalTradeVolumeNumMap;

    // 总Tick数
    std::map<uint64_t, uint32_t>                      m_TotalTickVolumeNumMap;
};
```

**核心作用**:
- ✅ 统计Tick交易量
- ✅ 统计买卖力量
- ✅ 计算档位变化
- ✅ 历史数据保存

---

#### 2.6.2 cwProductTradeTime - 产品交易时间

**功能**: 管理各期货品种的交易时间段

**核心功能**:
```cpp
class cwProductTradeTime
{
public:
    // 交易时间段枚举
    enum cwTradeTimeSpace : int
    {
        Space_Unknown = 0,
        Space_Night_Open,        // 夜盘开盘
        Space_Night_Trading,     // 夜盘交易中
        Space_Night_Close,       // 夜盘收盘
        Space_Day_Open,          // 日盘开盘
        Space_Day_Trading,       // 日盘交易中
        Space_Day_Close          // 日盘收盘
    };

    // 获取交易时间段
    cwTradeTimeSpace GetTradeTimeSpace(
        const char * szInstrumentID,
        const char * updatetime);

    // 获取距开盘时间(秒)
    int GetSecondsFromOpen(
        const char * szInstrumentID,
        const char * updatetime,
        cwTradeTimeSpace iTradeSpace);

    // 获取距收盘时间(秒)
    int GetSecondsToClose(
        const char * szInstrumentID,
        const char * updatetime,
        cwTradeTimeSpace iTradeSpace);

    // 获取前一时间段间隔
    int GetPreTimeSpaceInterval(
        const char * szInstrumentID,
        cwTradeTimeSpace iTradeSpace);

    // 是否交易时间
    bool IsTradingTime(const char * szInstrumentID, const char * updatetime);


private:
    // 各品种交易时间配置
    std::map<std::string, TradeTimeConfig>  m_TradeTimeMap;
};
```

**核心作用**:
- ✅ 管理各品种交易时间
- ✅ 判断是否交易时间
- ✅ 计算距开盘/收盘时间
- ✅ 支持夜盘+日盘

---

#### 2.6.3 cwChinaTradingCalendar - 中国交易日历

**功能**: 判断交易日

**核心功能**:
```cpp
class cwChinaTradingCalendar
{
public:
    // 判断是否交易日
    bool IsTradingDay(int32_t iDate);

    // 判断是否节假日
    bool IsHoliday(int32_t iDate);

    // 判断是否周末
    bool IsWeekend(int32_t iDate);

    // 获取下一个交易日
    int32_t GetNextTradingDay(int32_t iDate);

    // 获取上一个交易日
    int32_t GetPreviousTradingDay(int32_t iDate);


private:
    // 节假日列表
    std::set<int32_t>  m_HolidaySet;
};
```

**核心作用**:
- ✅ 判断交易日
- ✅ 管理节假日
- ✅ 计算交易日期

---

#### 2.6.4 cwSettlement - 结算模块

**功能**: 回测结算和盈亏计算

**核心功能**:
```cpp
class cwSettlement
{
public:
    // 初始化
    void Initialize();

    // 更新持仓
    void UpdatePosition(cwPositionPtr pPosition);

    // 更新成交
    void UpdateTrade(cwTradePtr pTrade);

    // 每日结算
    void DailySettlement();

    // 计算权益
    double CalculateBalance();

    // 计算可用资金
    double CalculateAvailable();

    // 计算平仓盈亏
    double CalculateCloseProfit();

    // 计算持仓盈亏
    double CalculatePositionProfit(cwMarketDataPtr pMarketData);

    // 计算保证金占用
    double CalculateMargin();

    // 计算手续费
    double CalculateCommission();

    // 重置
    void Reset();


    // 公开成员
    cwFtdcMoneyType        m_dBalance;        // 总权益
    cwFtdcMoneyType        m_dCloseProfit;    // 平仓盈亏
    cwFtdcMoneyType        m_dPositionProfit; // 持仓盈亏
    cwFtdcMoneyType        m_dCommission;    // 手续费
    cwFtdcMoneyType        m_dMargin;         // 保证金
    cwFtdcMoneyType        m_dPreBalance;     // 昨日结算准备金


private:
    // 持仓列表
    std::map<std::string, cwPositionPtr>  m_PositionMap;

    // 成交列表
    std::map<std::string, cwTradePtr>    m_TradeMap;

    // 结算数据
    std::map<int32_t, SettlementData>   m_SettlementDataMap;
};
```

**核心作用**:
- ✅ 计算回测盈亏
- ✅ 每日结算
- ✅ 计算资金指标
- ✅ 统计交易数据

---

## 三、库的主要作用总结

### 3.1 核心作用

| 作用 | 说明 | 重要性 |
|------|------|--------|
| **统一接口抽象** | 将CTP/QDP/Femas等不同API统一为相同接口 | ⭐⭐⭐⭐⭐ |
| **策略开发框架** | 提供易用的策略开发接口 | ⭐⭐⭐⭐⭐ |
| **业务逻辑封装** | 封装持仓、订单、账户等业务逻辑 | ⭐⭐⭐⭐⭐ |
| **回测引擎** | 提供Tick级别精确回测 | ⭐⭐⭐⭐⭐ |
| **风控管理** | 内置撤单限制、自成交检查等风控 | ⭐⭐⭐⭐ |
| **撮合引擎** | 模拟报单撮合 | ⭐⭐⭐⭐ |
| **数据管理** | 行情、订单、持仓等数据管理 | ⭐⭐⭐⭐ |
| **工具类支持** | 交易时间、交易日历等工具 | ⭐⭐⭐ |
| **线程管理** | 内部线程和同步机制 | ⭐⭐⭐ |
| **内存管理** | 智能指针等内存管理 | ⭐⭐⭐ |

---

### 3.2 对用户的价值

#### 对策略开发者:
1. ✅ **简化开发** - 无需了解CTP API细节
2. ✅ **统一接口** - 策略可在实盘/回测间无缝切换
3. ✅ **快速上手** - 提供Demo策略和示例代码
4. ✅ **降低风险** - 内置风控,避免常见错误
5. ✅ **提高效率** - 专注策略逻辑,而非技术细节

#### 对系统:
1. ✅ **降低耦合** - 策略与CTP API解耦
2. ✅ **易于扩展** - 支持新的API接口
3. ✅ **便于维护** - 业务逻辑集中在库中
4. ✅ **提高稳定性** - 经过实战验证的核心代码
5. ✅ **性能优化** - 内部优化,无需用户关心

---

### 3.3 库的闭源问题

#### 影响:
❌ **无法调试** - 遇到问题无法深入定位
❌ **无法定制** - 无法修改核心逻辑
❌ **无法学习** - 无法学习优秀代码实现
❌ **依赖作者** - Bug修复依赖作者更新
❌ **黑盒使用** - 不了解内部实现

#### 但作者提供了:
✅ **完整的头文件** - 40+个头文件暴露接口
✅ **丰富的注释** - 关键接口有说明
✅ **Demo示例** - 多个策略示例
✅ **配置文件** - XML配置驱动
✅ **社区支持** - QQ群和邮箱

---

## 四、库的调用关系

### 4.1 编译链接

**Windows**:
```cpp
// 在代码中指定链接库
#ifdef _MSC_VER
#pragma comment(lib, "cwPandoraDLL.lib")  // 核心库
#pragma comment(lib, "tinyxml.lib")        // XML解析
#pragma comment(lib, "PandoraStrategy.lib") // 用户策略
#endif
```

**Linux (CMake)**:
```cmake
# CMakeLists.txt
target_link_libraries(PandoraTrader
    libPandoraStrategy.a       # 用户策略
    libcwPandoraDLL_Linux.a    # 核心库
    libTinyXml_Linux.a         # XML解析
    pthread                    # 线程库
)
```

---

### 4.2 运行时加载

**动态依赖**:
```
PandoraDemoStrategyTrader.exe
    ├─ cwPandoraDLL.lib (静态链接)
    ├─ tinyxml.lib (静态链接)
    ├─ PandoraStrategy.lib (静态链接)
    │
    └─ 运行时动态加载
        ├─ thosttraderapi_se.dll (CTP交易API)
        └─ thostmduserapi_se.dll (CTP行情API)
```

---

### 4.3 头文件依赖

```cpp
// PandoraDemoStrategyTrader.cpp
#include "cwFtdMdSpi.h"           // CTP行情SPI
#include "cwFtdTradeSpi.h"        // CTP交易SPI
#include "cwStrategyDemo.h"        // 用户策略(继承cwBasicKindleStrategy)
#include "tinyxml.h"               // XML解析
```

---

## 五、库的核心优势

### 5.1 技术优势

| 优势 | 说明 |
|------|------|
| **高性能** | C++实现,直接调用,极低延时 |
| **跨平台** | Windows/Linux双平台支持 |
| **统一接口** | 实盘/回测/不同API接口统一 |
| **易用性** | 简洁的API,丰富的功能 |
| **稳定性** | 2017年至今稳定运行 |
| **扩展性** | 支持Agent机制,多策略并行 |

---

### 5.2 设计优势

#### 5.2.1 策略与API解耦
```
用户策略 → cwPandoraDLL → CTP API
```
- 策略不依赖CTP细节
- 可轻松切换API
- 便于测试和回测

#### 5.2.2 实盘与回测统一
```
用户策略(同一代码)
    ├── 实盘: cwBasicStrategy
    └── 回测: cwBasicStrategy (同一接口)
```
- 策略代码完全相同
- 回测后直接实盘
- 降低风险

#### 5.2.3 多层抽象
```
用户层      → cwBasicStrategy
    ↓
抽象层      → cwBasicTradeSpi / cwBasicMdSpi
    ↓
具体层      → cwFtdTradeSpi / cwFtdMdSpi / cwSimTradeSpi
    ↓
API层       → CTP API / 模拟器
```

---

## 六、总结

### 6.1 库的定位

`cwPandoraDLL.lib` 是 PandoraTrader 平台的**核心商业库**,是整个量化交易系统的"大脑"。它封装了所有核心业务逻辑,提供统一、易用的策略开发接口。

---

### 6.2 核心功能模块

| 模块 | 类/组件 | 核心功能 |
|------|---------|---------|
| **策略框架** | cwBasicStrategy, cwBasicKindleStrategy, cwAgentManager | 策略开发接口 |
| **SPI抽象** | cwBasicMdSpi, cwBasicTradeSpi, cwBasicSimulator | 统一API接口 |
| **CTP封装** | cwFtdMdSpi, cwFtdTradeSpi | 封装CTP API |
| **模拟器** | cwPegasusSimulator, cwSimMdSpi, cwSimTradeSpi | 回测引擎+撮合 |
| **业务逻辑** | 持仓管理, 订单管理, 账户管理, 风控管理 | 核心业务逻辑 |
| **工具类** | cwTickTradeManager, cwProductTradeTime, cwChinaTradingCalendar, cwSettlement | 辅助工具 |

---

### 6.3 主要作用

1. ✅ **封装底层API** - 屏蔽CTP等API复杂性
2. ✅ **提供统一接口** - 实盘/回测/不同API接口一致
3. ✅ **管理业务逻辑** - 持仓/订单/账户/风控
4. ✅ **提供回测引擎** - Tick级别精确回测
5. ✅ **简化策略开发** - 用户只需关注策略逻辑
6. ✅ **内置风控机制** - 撤单限制、自成交检查
7. ✅ **跨平台支持** - Windows/Linux
8. ✅ **性能优化** - 低延时,适合高频交易

---

### 6.4 重要说明

⚠️ **闭源库**: 源码未开放,为预编译静态库

⚠️ **作者授权**: 核心库代码采用邀请授权机制开放,有C++开发功底的朋友可联系作者

⚠️ **稳定性**: 该库自2017年至今稳定运行,经过实战验证

⚠️ **依赖**: 该库依赖CTP API (thosttraderapi_se.dll, thostmduserapi_se.dll)

⚠️ **开源部分**: Interface/include/ 目录下的40+个头文件全部开放

---

**文档生成时间**: 2026-04-11
**分析依据**: 源代码分析 (PandoraTrader-master)
**分析深度**: 核心库完整分析
