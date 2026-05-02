#pragma once

#include "../common/shared_memory.h"
#include "../common/lock_free_ring_buffer.h"
#include "../common/types.h"
#include "strategy.h"
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <unordered_map>
#include <mutex>

namespace MicroTrader {

// ============================================================
// StrategyContext - Enhanced bridge (kungfu wingchun style)
//
// Strategies interact with the system exclusively through this.
// ============================================================
class StrategyContext {
public:
    StrategyContext(SharedMemoryManager& shm, int strategy_id,
                    uint32_t source_uid = 0);
    ~StrategyContext() = default;

    // ============================================================
    // Account management (pre_start phase)
    // ============================================================
    /// Register a trading account for this strategy.
    /// Must be called in pre_start().
    void add_account(const std::string& source, const std::string& account_id);

    /// Check if an account is registered.
    bool has_account(const std::string& account_id) const;

    // ============================================================
    // Subscription management (pre_start phase)
    // ============================================================
    /// Subscribe to specific instruments from an MD source.
    void subscribe(const std::string& source,
                   const std::vector<std::string>& instruments,
                   const std::string& exchange_id = "");

    /// Subscribe to all instruments from an MD source.
    void subscribe_all(const std::string& source);

    // ============================================================
    // Trading operations
    // ============================================================
    /// Submit an order. Returns order_id (>0 on success).
    uint64_t insert_order(const std::string& instrument_id,
                          const std::string& exchange_id,
                          Side side,
                          Offset offset,
                          double price,
                          int volume,
                          PriceType price_type = PriceType::Limit,
                          HedgeFlag hedge_flag = HedgeFlag::Speculation,
                          TimeCondition time_cond = TimeCondition::GFD,
                          VolumeCondition vol_cond = VolumeCondition::Any);

    /// Cancel an order.
    int cancel_order(uint64_t order_id);

    /// Cancel all outstanding orders.
    int cancel_all_orders();

    // ============================================================
    // Market data queries (zero-copy from SHM SoA)
    // ============================================================
    QuoteSnapshot get_quote(const std::string& instrument) const;

    double get_last_price(const std::string& instrument) const;
    double get_bid_price(const std::string& instrument, int level = 0) const;
    double get_ask_price(const std::string& instrument, int level = 0) const;
    int    get_volume(const std::string& instrument) const;
    double get_open_interest(const std::string& instrument) const;

    // ============================================================
    // Position and account queries
    // ============================================================
    double get_position_volume(const std::string& instrument,
                                Direction dir = Direction::Long) const;
    double get_available_cash() const;
    double get_margin_used() const;
    AccountInfo get_account_info() const;

    // ============================================================
    // Instrument info
    // ============================================================
    int get_instrument_index(const std::string& instrument) const;
    bool has_instrument(const std::string& instrument) const;

    // ============================================================
    // Timer management
    // ============================================================
    int add_timer(int interval_ms, std::function<void()> callback);
    void remove_timer(int timer_id);
    void process_timers(int64_t now_ns);

    // ============================================================
    // Poll pending order and trade updates (called by runner)
    // ============================================================
    void poll_order_updates(std::function<void(const OrderUpdate&)> handler);
    void poll_trade_reports(std::function<void(const TradeReport&)> handler);

    // ============================================================
    // State management
    // ============================================================
    int64_t now_ns() const;
    uint32_t source_uid() const { return source_uid_; }
    int strategy_id() const { return strategy_id_; }

    // Bookkeeping access (for Bookkeeper integration)
    void set_available_cash(double cash);
    void set_position(const std::string& instrument, Direction dir,
                       int64_t volume, double avg_price);

private:
    SharedMemoryManager& shm_;
    int strategy_id_;
    uint32_t source_uid_;
    std::atomic<uint64_t> order_seq_{1};
    MdDataView md_view_;
    mutable std::mutex book_mutex_;

    // Account state
    struct AccountState {
        std::string source;
        std::string account_id;
    };
    std::vector<AccountState> accounts_;

    // Position book (simple: just volume tracking)
    struct SimplePosition {
        int64_t long_vol = 0;
        int64_t short_vol = 0;
        double avg_long_price = 0;
        double avg_short_price = 0;
    };
    std::unordered_map<std::string, SimplePosition> positions_;
    double available_cash_ = 0;
    double margin_used_ = 0;

    // Timer
    struct Timer {
        int id;
        int interval_ms;
        std::function<void()> callback;
        int64_t last_fire_ns;
    };
    std::vector<Timer> timers_;
    int next_timer_id_ = 1;

    // Instrument index cache
    std::unordered_map<std::string, int> symbol_index_;
};

} // namespace MicroTrader
