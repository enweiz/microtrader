#pragma once

#include "ommglobals.h"
#include "functions.h"
#include "InstrumentManager.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <unordered_map>
#include <map>

class PriceManager
{
public:
    static PriceManager& getInstance();

    // 计算发单价格
    // 此函数不抛异常，异常由日志记录，同时返回-1
    std::optional<PriceType> calcPrice(Instrument const& instrument_, int level_, LongShort longShort_);
    std::pair<std::optional<PriceType>, std::optional<PriceType>> calcPrices(Instrument& instrument_, int level_);

    // 检查发单价格是否合法
    // 此函数不抛异常，异常由日志记录，同时返回false
    CheckPriceResult checkPrice(int price_, int instrumentIndex_, LongShort longShort_);

    // 检查是否须要重新发单
    // 允许抛异常，异常由调用者负责处理
    bool needChange(Instrument const& instrument_, int level_, LongShort longShort_);

    // 单例实现规范
    void operator=(PriceManager const& ) = delete;
    PriceManager(PriceManager const& ) = delete;

private:
    PriceManager();
    virtual ~PriceManager();
    int hashKey(int instrumentIndex_, int level_, LongShort ls_) { return (instrumentIndex_ * (MAX_LEVEL + 1) + level_ - 1) * 2 + (ls_ == LONG_?0 : 1); }

    int getMaxObligationBid(Instrument const& instrument_);
    int getMaxObligationAsk(Instrument const& instrument_);
    log4cplus::Logger _logger;
    std::unordered_map<int, int> lastPrices;
};
