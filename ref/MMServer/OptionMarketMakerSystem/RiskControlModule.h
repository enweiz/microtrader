/*************************************************************************
	> File Name: OptionMarketMakerSystem/RiskControlModlue.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Mon 31 Dec 2018 01:34:17 PM CST
 ************************************************************************/
#pragma once
#include <map>
#include <variant>
#include <future>
#include <atomic>

#include "LockFreeMPMCQueue.h"
#include "datatypes.h"

class RiskControlModule
{
    using OrderQuoteExec = std::variant<Order, Quote, Exec>;
    using PriceTable = std::map<int, std::set<int>>; //map<价格, set<internalOrderId>>
public:
    RiskControlModule();
    ~RiskControlModule();
    bool enqueue(OrderQuoteExec const& orderQuoteExec_) noexcept;
    bool dequeue(OrderQuoteExec & orderQuoteExec_) noexcept;
private:
    LockFreeMPMCQueue<OrderQuoteExec> _preCheckQueue{MAX_QUEUE_LENGTH};
    LockFreeMPMCQueue<OrderQuoteExec> _postCheckQueue{MAX_QUEUE_LENGTH};
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _bidOrderPriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _askOrderPriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _bidQuotePriceTableByInstrument;
    std::array<PriceTable, MAX_INSTRUMENT_NUM> _askQuotePriceTableByInstrument;
    std::future<void> _riskControlFuture;
    std::atomic<bool> _riskControlRunningFlag{false};

    void run() noexcept;
    void doRiskControl(Order & order_) noexcept;
    void doRiskControl(Quote & quote_) noexcept;
    void doRiskControl(Exec & exec_) noexcept;
    bool selfTradeCheck(Order & order_) const noexcept;
    bool selfTradeCheck(Quote & quote_) const noexcept;
    bool riskControlCheck(Order & order_) const noexcept;
    bool riskControlCheck(Quote & quote_) const noexcept;
    bool riskControlCheck(Exec & exec_) const noexcept;
    void updatePriceTable(Order const& order_);
    void updatePriceTable(Quote const& quote_);
};
