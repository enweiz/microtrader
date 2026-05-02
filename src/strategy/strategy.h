#pragma once

#include "../common/types.h"
#include <string>
#include <vector>
#include <functional>

namespace MicroTrader {

// Forward declaration
class StrategyContext;

// ============================================================
// Convenience types for strategy implementations
// ============================================================
struct QuoteSnapshot {
    double   last_price;
    double   bid_price[5];
    double   ask_price[5];
    int      bid_volume[5];
    int      ask_volume[5];
    double   open_price;
    double   high_price;
    double   low_price;
    double   close_price;
    double   upper_limit;
    double   lower_limit;
    int      volume;
    double   turnover;
    double   open_interest;
    int64_t  update_time_us;
    char     instrument_id[32];
    char     exchange_id[16];
    int      instrument_index;
};

struct OrderUpdate {
    uint64_t    order_id;
    std::string instrument_id;
    std::string exchange_id;
    std::string order_sys_id;
    OrderStatus status;
    int         volume_left;
    int         filled_volume;
    double      filled_price;
    int64_t     update_time_ns;
};

struct TradeReport {
    uint64_t    order_id;
    uint64_t    trade_id;
    std::string instrument_id;
    std::string exchange_id;
    std::string trade_id_str;
    Side        side;
    Offset      offset;
    double      price;
    int         volume;
    double      commission;
    int64_t     trade_time_ns;
};

struct BarData {
    std::string instrument_id;
    int64_t     start_time_ns;
    int64_t     end_time_ns;
    double      open;
    double      high;
    double      low;
    double      close;
    int64_t     volume;
    int         tick_count;
};

// ============================================================
// Strategy - Abstract base class with kungfu-inspired lifecycle
// ============================================================
class Strategy {
public:
    explicit Strategy(const std::string& name, int id = 0);
    virtual ~Strategy() = default;

    // ---- Lifecycle (in order of execution) ----

    /// Called once after construction, before any initialization.
    /// Should be used to register accounts and subscribe instruments.
    virtual void pre_start(StrategyContext* ctx) {}

    /// Called after all initialization is complete and positions are synced.
    /// The strategy is now ready to trade.
    virtual void post_start(StrategyContext* ctx) {}

    /// Called when the strategy is about to stop.
    /// Cancel orders, close positions here.
    virtual void pre_stop(StrategyContext* ctx) {}

    /// Called after the strategy has fully stopped.
    /// Cleanup resources here.
    virtual void post_stop(StrategyContext* ctx) {}

    // ---- Trading day ----
    virtual void on_trading_day(StrategyContext* ctx, const std::string& trading_day) {}

    // ---- Market data ----
    virtual void on_quote(StrategyContext* ctx, const QuoteSnapshot& quote) {}
    virtual void on_bar(StrategyContext* ctx, const BarData& bar) {}
    virtual void on_tick(StrategyContext* ctx) {}

    // ---- Order/trade callbacks ----
    virtual void on_order(StrategyContext* ctx, const OrderUpdate& order) {}
    virtual void on_trade(StrategyContext* ctx, const TradeReport& trade) {}

    // ---- Position and account ----
    virtual void on_position_update(StrategyContext* ctx, const Position& pos) {}
    virtual void on_account_update(StrategyContext* ctx, const AccountInfo& acc) {}

    // ---- Timers ----
    virtual void on_timer(StrategyContext* ctx, int timer_id) {}

    // ---- Parameters ----
    virtual void on_param_update(StrategyContext* ctx,
                                  const std::string& key,
                                  const std::string& value) {}

    // Accessors
    const std::string& name() const { return name_; }
    int id() const { return id_; }
    bool is_running() const { return running_; }
    void set_running(bool v) { running_ = v; }

protected:
    std::string name_;
    int id_;
    bool running_ = false;
};

} // namespace MicroTrader
