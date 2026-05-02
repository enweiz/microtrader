#pragma once

#include "types.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <functional>
#include <cstring>

namespace MicroTrader {

// ============================================================
// AccountingMethod - Polymorphic position accounting
// (kungfu wingchun style: different rules per instrument type)
// ============================================================
class AccountingMethod {
public:
    virtual ~AccountingMethod() = default;

    virtual void apply_trading_day(Position& pos, int64_t trading_day) = 0;
    virtual void apply_order_input(Position& pos, const OrderRequest& input) = 0;
    virtual void apply_order(Position& pos, const OrderResponse& order) = 0;
    virtual void apply_trade(Position& pos, const TradeRecord& trade, AccountInfo& acct) = 0;
    virtual void update_unrealized_pnl(Position& pos, double last_price) = 0;

    static AccountingMethod& for_instrument(const std::string& instrument_id);
};

// ============================================================
// StockAccounting - T+1 settlement, cash-based
// ============================================================
class StockAccounting : public AccountingMethod {
public:
    void apply_trading_day(Position& pos, int64_t trading_day) override;
    void apply_order_input(Position& pos, const OrderRequest& input) override;
    void apply_order(Position& pos, const OrderResponse& order) override;
    void apply_trade(Position& pos, const TradeRecord& trade, AccountInfo& acct) override;
    void update_unrealized_pnl(Position& pos, double last_price) override;
};

// ============================================================
// FuturesAccounting - T+0, margin-based, daily settlement
// ============================================================
class FuturesAccounting : public AccountingMethod {
public:
    void apply_trading_day(Position& pos, int64_t trading_day) override;
    void apply_order_input(Position& pos, const OrderRequest& input) override;
    void apply_order(Position& pos, const OrderResponse& order) override;
    void apply_trade(Position& pos, const TradeRecord& trade, AccountInfo& acct) override;
    void update_unrealized_pnl(Position& pos, double last_price) override;
};

// ============================================================
// Bookkeeper - Unified position and asset tracker
// (kungfu wingchun bookkeeper pattern)
// ============================================================
class Bookkeeper {
public:
    Bookkeeper();
    ~Bookkeeper() = default;

    // ---- Book management ----
    /// Get or create position book for an instrument
    Position* get_position(const std::string& instrument_id, Direction dir);

    /// Get overall account info for a holder
    AccountInfo* get_account(uint32_t holder_uid);

    /// Drop all positions for a holder
    void drop_holder(uint32_t holder_uid);

    // ---- Event processing ----
    /// Process a new order input (freeze margin/cash)
    void on_order_input(const OrderRequest& input, uint32_t holder_uid);

    /// Process an order status update
    void on_order_update(const OrderResponse& order, uint32_t holder_uid);

    /// Process a trade execution
    void on_trade(const TradeRecord& trade, uint32_t holder_uid);

    /// Mark-to-market: update unrealized PnL from quote
    void on_quote(const std::string& instrument_id, double last_price,
                  uint32_t holder_uid);

    /// Handle trading day change (settle positions)
    void on_trading_day(int64_t trading_day, uint32_t holder_uid);

    // ---- Queries ----
    double get_total_margin(uint32_t holder_uid) const;
    double get_total_unrealized_pnl(uint32_t holder_uid) const;
    double get_total_realized_pnl(uint32_t holder_uid) const;
    double get_available_cash(uint32_t holder_uid) const;
    double get_dynamic_equity(uint32_t holder_uid) const;

    // ---- Listeners ----
    using PositionListener = std::function<void(const Position&)>;
    void add_position_listener(PositionListener listener);
    void notify_position_listeners(const Position& pos);

private:
    // Key: "instrument_id|direction"
    std::string make_key(const std::string& inst, Direction dir) const;

    mutable std::mutex mtx_;
    std::unordered_map<std::string, Position> positions_;
    std::unordered_map<uint32_t, AccountInfo> accounts_;
    std::vector<PositionListener> listeners_;

    // Accounting methods
    StockAccounting stock_accounting_;
    FuturesAccounting futures_accounting_;

    AccountingMethod& get_accounting(const std::string& inst_id);
};

// ============================================================
// Convenience: float comparison with epsilon
// ============================================================
inline bool is_zero(double v) { return v > -1e-12 && v < 1e-12; }
inline bool is_greater(double a, double b) { return a - b > 1e-12; }
inline bool is_equal(double a, double b) { return std::abs(a - b) < 1e-12; }

} // namespace MicroTrader
