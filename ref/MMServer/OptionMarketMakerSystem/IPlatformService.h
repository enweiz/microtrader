#pragma once

#include "ommglobals.h"
#include <vector>

class IPlatformService
{
public:
    // 此函数不抛异常，异常由ReturnType返回
    virtual ReturnType sendOrder(Order const& order) = 0;
    virtual ReturnType sendQuote(Quote const& quote) = 0;
    virtual ReturnType sendExec(Exec const& quote) = 0;

    // 此函数不抛异常，异常由ReturnType返回
    virtual ReturnType deleteOrder(Order const& order) = 0;
    virtual ReturnType deleteQuote(Quote const& quote) = 0;
    virtual ReturnType deleteExec(Exec const& quote) = 0;

    // 此函数允许异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    virtual std::vector<Instrument> queryInstruments() = 0;

    // 此函数不抛异常，异常由PlatformId返回
    virtual PlatformId getPlatformId() = 0;

    // 此函数允许异常，异常由调用者处理
    virtual bool canHandle(Instrument const& instrument_) = 0;

    // 此函数允许异常，异常由调用者（main函数）处理
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual bool initialize(){ return false;}

    // 此函数不抛异常
    virtual bool isLive() = 0;
};
