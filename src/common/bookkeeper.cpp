#include "bookkeeper.h"
#include <algorithm>
#include <cmath>

namespace MicroTrader {

// ============================================================
// AccountingMethod factory
// ============================================================
AccountingMethod& AccountingMethod::for_instrument(const std::string& inst_id) {
    static StockAccounting stock;
    static FuturesAccounting futures;

    // Simple heuristic: futures have length > 6 (e.g., "IF2406") and no leading digit
    // In production, look up from InstrumentInfo table
    bool is_future = (inst_id.size() >= 5 &&
                      inst_id.find_first_of("0123456789") != 0 &&
                      inst_id[0] >= 'A' && inst_id[0] <= 'Z');
    return is_future ? static_cast<AccountingMethod&>(futures)
                     : static_cast<AccountingMethod&>(stock);
}

// ============================================================
// StockAccounting
// ============================================================
void StockAccounting::apply_trading_day(Position& pos, int64_t /*trading_day*/) {
    pos.yesterday_volume = pos.volume;
    pos.realized_pnl = 0;
    pos.pre_settlement_price = pos.settlement_price;
    pos.settlement_price = pos.last_price;
}

void StockAccounting::apply_order_input(Position& pos, const OrderRequest& input) {
    if (input.side == Side::Buy) {
        pos.frozen_total += input.volume;
    }
}

void StockAccounting::apply_order(Position& pos, const OrderResponse& order) {
    switch (order.status) {
    case OrderStatus::Submitted:
    case OrderStatus::Pending:
    case OrderStatus::PartialFilled:
        break;
    case OrderStatus::Cancelled:
    case OrderStatus::Error:
    case OrderStatus::Lost:
        // Release frozen volume
        pos.frozen_total = std::max<int64_t>(0,
            pos.frozen_total - order.volume_left);
        break;
    case OrderStatus::Filled:
        pos.frozen_total = std::max<int64_t>(0,
            pos.frozen_total - order.filled_volume);
        break;
    default:
        break;
    }
}

void StockAccounting::apply_trade(Position& pos, const TradeRecord& trade,
                                   AccountInfo& acct) {
    double trade_value = trade.price * trade.volume;
    double commission = trade.commission;

    if (trade.side == Side::Buy) {
        if (trade.offset == Offset::Open) {
            double old_cost = pos.avg_open_price * pos.volume;
            pos.volume += trade.volume;
            pos.avg_open_price = is_zero(pos.volume) ? 0
                : (old_cost + trade_value) / pos.volume;
            pos.position_cost_price = pos.avg_open_price;
        }
        acct.frozen_cash -= trade_value + commission;
        acct.avail -= commission;
        acct.accumulated_fee += commission;
    } else {
        // Sell
        if (trade.offset == Offset::Close || trade.offset == Offset::CloseToday) {
            double realized = (trade.price - pos.avg_open_price) * trade.volume - commission;
            pos.volume = std::max<int64_t>(0, pos.volume - trade.volume);
            pos.realized_pnl += realized;
            pos.close_pnl += realized;
            acct.realized_pnl += realized;
            acct.avail += trade_value - commission;
            acct.accumulated_fee += commission;
        }
    }

    pos.last_price = trade.price;
    pos.update_time_ns = trade.trade_time_ns;
    acct.update_time_ns = trade.trade_time_ns;
}

void StockAccounting::update_unrealized_pnl(Position& pos, double last_price) {
    pos.last_price = last_price;
    if (pos.volume > 0) {
        pos.unrealized_pnl = (last_price - pos.avg_open_price) * pos.volume;
    } else {
        pos.unrealized_pnl = 0;
    }
}

// ============================================================
// FuturesAccounting
// ============================================================
void FuturesAccounting::apply_trading_day(Position& pos, int64_t /*trading_day*/) {
    // Daily settlement: mark-to-market
    if (!is_zero(pos.settlement_price) && !is_zero(pos.volume)) {
        double daily_pnl = (pos.settlement_price - pos.pre_settlement_price)
                         * pos.volume * (pos.direction == Direction::Long ? 1 : -1);
        pos.close_pnl += daily_pnl;
        pos.realized_pnl += daily_pnl;
    }
    pos.yesterday_volume = pos.volume;
    pos.pre_settlement_price = pos.settlement_price;
    pos.settlement_price = pos.last_price;
    pos.realized_pnl = 0; // Reset for new day
}

void FuturesAccounting::apply_order_input(Position& pos, const OrderRequest& input) {
    if (input.side == Side::Buy && input.offset == Offset::Open) {
        pos.frozen_total += input.volume;
    } else if (input.side == Side::Sell && input.offset == Offset::Open) {
        pos.frozen_total += input.volume;
    } else if (input.offset == Offset::Close || input.offset == Offset::CloseToday) {
        pos.frozen_total += input.volume;
    }
}

void FuturesAccounting::apply_order(Position& pos, const OrderResponse& order) {
    switch (order.status) {
    case OrderStatus::Cancelled:
    case OrderStatus::Error:
    case OrderStatus::Lost:
        pos.frozen_total = std::max<int64_t>(0,
            pos.frozen_total - order.volume_left);
        break;
    case OrderStatus::Filled:
        pos.frozen_total = std::max<int64_t>(0,
            pos.frozen_total - order.filled_volume);
        break;
    default:
        break;
    }
}

void FuturesAccounting::apply_trade(Position& pos, const TradeRecord& trade,
                                     AccountInfo& acct) {
    double trade_value = trade.price * trade.volume;
    double commission = trade.commission;

    if (trade.offset == Offset::Open) {
        double old_cost = pos.avg_open_price * pos.volume;
        pos.volume += trade.volume;
        pos.avg_open_price = is_zero(pos.volume) ? 0
            : (old_cost + trade_value) / pos.volume;
        pos.position_cost_price = pos.avg_open_price;
        pos.margin += trade_value * 0.1; // Simple 10% margin ratio
        acct.margin += trade_value * 0.1;
        acct.frozen_margin -= pos.margin;
    } else {
        // Close
        double realized = (trade.price - pos.avg_open_price)
                        * trade.volume
                        * (trade.side == Side::Sell ? 1 : -1)
                        * (pos.direction == Direction::Long ? 1 : -1)
                        - commission;
        pos.volume = std::max<int64_t>(0, pos.volume - trade.volume);
        pos.realized_pnl += realized;
        pos.close_pnl += realized;
        pos.margin = std::max(0.0, pos.margin - trade_value * 0.1);
        acct.margin = std::max(0.0, acct.margin - trade_value * 0.1);
        acct.realized_pnl += realized;
        acct.avail += trade_value - commission;
    }

    pos.last_price = trade.price;
    pos.update_time_ns = trade.trade_time_ns;
    acct.update_time_ns = trade.trade_time_ns;
    acct.accumulated_fee += commission;
}

void FuturesAccounting::update_unrealized_pnl(Position& pos, double last_price) {
    pos.last_price = last_price;
    if (pos.volume > 0) {
        double diff = (last_price - pos.avg_open_price)
                     * (pos.direction == Direction::Long ? 1 : -1);
        pos.unrealized_pnl = diff * pos.volume;
        pos.position_pnl = pos.unrealized_pnl;
    } else {
        pos.unrealized_pnl = 0;
        pos.position_pnl = 0;
    }
}

// ============================================================
// Bookkeeper
// ============================================================
Bookkeeper::Bookkeeper() {}

std::string Bookkeeper::make_key(const std::string& inst, Direction dir) const {
    return inst + "|" + (dir == Direction::Long ? "L" : "S");
}

AccountingMethod& Bookkeeper::get_accounting(const std::string& inst_id) {
    return AccountingMethod::for_instrument(inst_id);
}

Position* Bookkeeper::get_position(const std::string& instrument_id, Direction dir) {
    std::lock_guard<std::mutex> lock(mtx_);
    auto key = make_key(instrument_id, dir);
    auto it = positions_.find(key);
    if (it != positions_.end()) {
        return &it->second;
    }
    // Create new position
    Position pos = {};
    std::strncpy(pos.instrument_id, instrument_id.c_str(), MAX_INSTRUMENT_ID_LEN - 1);
    pos.direction = dir;
    auto& ref = positions_[key];
    ref = pos;
    return &ref;
}

AccountInfo* Bookkeeper::get_account(uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = accounts_.find(holder_uid);
    if (it != accounts_.end()) {
        return &it->second;
    }
    AccountInfo acct = {};
    acct.holder_uid = holder_uid;
    acct.initial_equity = 1000000; // Default 1M
    acct.static_equity = acct.initial_equity;
    acct.dynamic_equity = acct.initial_equity;
    acct.avail = acct.initial_equity;
    accounts_[holder_uid] = acct;
    return &accounts_[holder_uid];
}

void Bookkeeper::drop_holder(uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    accounts_.erase(holder_uid);
}

void Bookkeeper::on_order_input(const OrderRequest& input, uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    auto* acct = get_account(holder_uid);

    if (input.side == Side::Buy) {
        double frozen = input.price * input.volume;
        acct->frozen_cash += frozen;
        acct->avail -= frozen;
    }
}

void Bookkeeper::on_order_update(const OrderResponse& order, uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    (void)holder_uid;
    // Position updates handled in on_trade for fills
    // Order cancellation releases frozen funds handled by accounting method
}

void Bookkeeper::on_trade(const TradeRecord& trade, uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    Direction dir = (trade.side == Side::Buy) ? Direction::Long : Direction::Short;
    auto* pos = get_position(trade.instrument_id, dir);
    auto* acct = get_account(holder_uid);

    auto& accounting = get_accounting(trade.instrument_id);
    accounting.apply_trade(*pos, trade, *acct);
    acct->dynamic_equity = acct->static_equity + acct->realized_pnl
                         + acct->unrealized_pnl - acct->accumulated_fee;

    // Notify listeners
    notify_position_listeners(*pos);
}

void Bookkeeper::on_quote(const std::string& instrument_id, double last_price,
                           uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    auto& accounting = get_accounting(instrument_id);

    // Update unrealized PnL for both long and short positions
    {
        auto* long_pos = get_position(instrument_id, Direction::Long);
        accounting.update_unrealized_pnl(*long_pos, last_price);
    }
    {
        auto* short_pos = get_position(instrument_id, Direction::Short);
        accounting.update_unrealized_pnl(*short_pos, last_price);
    }

    auto* acct = get_account(holder_uid);
    acct->unrealized_pnl = get_total_unrealized_pnl(holder_uid);
    acct->dynamic_equity = acct->static_equity + acct->realized_pnl
                         + acct->unrealized_pnl - acct->accumulated_fee;
}

void Bookkeeper::on_trading_day(int64_t trading_day, uint32_t holder_uid) {
    std::lock_guard<std::mutex> lock(mtx_);
    for (auto& kv : positions_) {
        auto& accounting = get_accounting(kv.second.instrument_id);
        accounting.apply_trading_day(kv.second, trading_day);
    }
    auto* acct = get_account(holder_uid);
    acct->realized_pnl = 0; // Reset daily realized
    acct->static_equity = acct->dynamic_equity;
}

// ---- Queries ----
double Bookkeeper::get_total_margin(uint32_t holder_uid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    double total = 0;
    for (const auto& kv : positions_) {
        total += kv.second.margin;
    }
    return total;
}

double Bookkeeper::get_total_unrealized_pnl(uint32_t holder_uid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    double total = 0;
    for (const auto& kv : positions_) {
        total += kv.second.unrealized_pnl;
    }
    (void)holder_uid;
    return total;
}

double Bookkeeper::get_total_realized_pnl(uint32_t holder_uid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    double total = 0;
    for (const auto& kv : positions_) {
        total += kv.second.realized_pnl;
    }
    (void)holder_uid;
    return total;
}

double Bookkeeper::get_available_cash(uint32_t holder_uid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = accounts_.find(holder_uid);
    return (it != accounts_.end()) ? it->second.avail : 0;
}

double Bookkeeper::get_dynamic_equity(uint32_t holder_uid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = accounts_.find(holder_uid);
    return (it != accounts_.end()) ? it->second.dynamic_equity : 0;
}

// ---- Listeners ----
void Bookkeeper::add_position_listener(PositionListener listener) {
    std::lock_guard<std::mutex> lock(mtx_);
    listeners_.push_back(std::move(listener));
}

void Bookkeeper::notify_position_listeners(const Position& pos) {
    for (auto& listener : listeners_) {
        listener(pos);
    }
}

} // namespace MicroTrader
