/*************************************************************************
    > File Name: /home/zhuliang/d/SVN/RootNetTest/RootNetTest/test.cpp
    > Author: Zhu Liang
    > Mail: Anonymous
    > Created Time: 2017年08月22日 16:06:13
 ************************************************************************/
#pragma once


#include "ommglobals.h"
#include "functions.h"
#include "LockFreeMPMCQueue.h"
#include <atomic>
#include <thread>
#include <future>
#include <unordered_map>
#include <variant>
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
//#include <jni.h>
#include "JNIManager.h"
#include "IPlatformService.h"
#include "RiskControlModule.h"
#include "Package.h"

using namespace std;
using namespace GWDPApi;

/*
 * TODO: 1. 记日志
 *       2. 用configuration
 *       3. 异常处理
 */
class RootnetService : public IPlatformService
{
    using OrderQuote = std::variant<Order, Quote>;
private:
    RiskControlModule _riskControlModule;
    std::atomic<bool> _runningFlags[MAX_SENDORDER_THREAD_FOR_ROOTNET];
    thread _threads[MAX_SENDORDER_THREAD_FOR_ROOTNET];

    log4cplus::Logger _logger;

public:
    static RootnetService& getInstance();
    // 允许抛异常，异常由调用者负责处理
    void start();
    // 允许抛异常，异常由调用者负责处理
    void astop();
    // 允许抛异常，异常由调用者负责处理
    void stop();
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType sendOrder(Order const& order);
    ReturnType sendQuote(Quote const& quote);
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType deleteOrder(Order const& order);
    ReturnType deleteQuote(Quote const& quote);
    // 此函数允许抛异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments();
    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId();
    // 此函数不抛异常
    bool isLive() { return _liveThreads > 0; }
    // 允许抛异常，异常由调用者负责处理
    bool canHandle(Instrument const& instrument_);

    // 单例实现规范
    void operator=(RootnetService const& ) = delete;
    RootnetService(RootnetService const& ) = delete;

    // 允许抛异常，由外层start函数处理
    // 只被start函数调用
    void startListeningTradesOrders();
    void enqueuePriceTableUpdate(Order const& order_);
    void enqueuePriceTableUpdate(Quote const& order_);

private:
    RootnetService();
    // 析构函数允许抛异常，异常由Main函数负责处理
    virtual ~RootnetService();
    std::atomic<unsigned int> _liveThreads;
    // 此函数不抛异常，异常由ReturnType返回
    ReturnType login(char* result_, CPackage *pPkg_);
    // 为保证偶尔的出错不影响后续撤单，此函数不抛异常，异常由ReturnType返回
    ReturnType deleteFuturesOrder(Order &order_, CPackage *pPkg_, Instrument const& instrument_);
    ReturnType deleteFuturesQuote(Quote &quote_, CPackage *pPkg_);
    ReturnType sendFuturesOrder(Order& order_, CPackage *pPkg_, Instrument const& instrument_);
    ReturnType sendFuturesQuote(Quote& quote_, CPackage *pPkg_);
    ReturnType sendSingleSideFuturesQuote(Quote& quote_, LongShort longShort_, CPackage *pPkg_);
    ReturnType deleteStockOrder(Order &order_, CPackage *pPkg_, Instrument const& instrument_);
    ReturnType sendStockOrder(Order& order_, CPackage *pPkg_, Instrument const& instrument_);
    ReturnType sendOrder(Order& order_, CPackage *pPkg_);
    ReturnType deleteOrder(Order& order_, CPackage *pPkg_);
    // 此函数允许抛异常，异常由调用者处理
    std::vector<std::pair<std::string, std::string>> queryAllStockCodes(CPackage*);
    // 此函数允许抛异常，异常由调用者处理
    Instrument getStockInfo(CPackage*,  string const& code, string const& exchange);
    // 此函数允许抛异常，异常由调用者处理
    std::vector<Instrument> getAllOptionsInfo(CPackage*);
    // 允许抛异常，可能是
    //     1. 根网初始化或登录不成功
    //     2. 根网销毁不成功
    //     3. _orderQueue操作异常，此情况应很少发生，若发生则比较严重，程序不应再继续
    //  只被start函数调用，异常处理由start函数负责
    void processSendingOrders(int k);

    void processOrderQuote(Order & order_, CPackage* pPkg_);
    void processOrderQuote(Quote & quote_, CPackage* pPkg_);
};

