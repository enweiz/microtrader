#include "strategy_context.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <cstring>
#include <algorithm>
#include <cstdio>

namespace MicroTrader {

StrategyContext::StrategyContext(SharedMemoryManager& shm, int strategy_id,
                                  uint32_t source_uid)
    : shm_(shm), strategy_id_(strategy_id), source_uid_(source_uid) {
    shm_.setup_md_view(md_view_);
}

int64_t StrategyContext::now_ns() const {
    return MicroTrader::now_ns();
}

// ---- Account management ----
void StrategyContext::add_account(const std::string& source,
                                   const std::string& account_id) {
    AccountState acct;
    acct.source = source;
    acct.account_id = account_id;
    accounts_.push_back(acct);
    LOG_INFO("Strategy {}: registered account {}/{}", strategy_id_, source, account_id);
}

bool StrategyContext::has_account(const std::string& account_id) const {
    for (const auto& a : accounts_) {
        if (a.account_id == account_id) return true;
    }
    return false;
}

// ---- Subscription ----
void StrategyContext::subscribe(const std::string& source,
                                 const std::vector<std::string>& instruments,
                                 const std::string& exchange_id) {
    (void)source; (void)exchange_id;
    for (const auto& inst : instruments) {
        int idx = get_instrument_index(inst);
        if (idx < 0) {
            if (*md_view_.instrument_count < static_cast<int>(MAX_INSTRUMENTS)) {
                idx = (*md_view_.instrument_count)++;
                symbol_index_[inst] = idx;
                char* id_ptr = md_view_.instrument_ids + idx * MAX_INSTRUMENT_ID_LEN;
                std::memset(id_ptr, 0, MAX_INSTRUMENT_ID_LEN);
                std::strncpy(id_ptr, inst.c_str(), MAX_INSTRUMENT_ID_LEN - 1);
            }
        } else {
            symbol_index_[inst] = idx;
        }
    }
    LOG_INFO("Strategy {}: subscribed to {} instruments from {}",
             strategy_id_, instruments.size(), source);
}

void StrategyContext::subscribe_all(const std::string& source) {
    LOG_INFO("Strategy {}: subscribed to all instruments from {}", strategy_id_, source);
    // In production: this triggers MD connector to subscribe all
}

// ---- Trading ----
uint64_t StrategyContext::insert_order(const std::string& instrument_id,
                                        const std::string& exchange_id,
                                        Side side, Offset offset,
                                        double price, int volume,
                                        PriceType price_type,
                                        HedgeFlag hedge_flag,
                                        TimeCondition time_cond,
                                        VolumeCondition vol_cond) {
    uint64_t order_id = (static_cast<uint64_t>(strategy_id_) << 40)
                       | order_seq_.fetch_add(1);

    int inst_idx = get_instrument_index(instrument_id);
    if (inst_idx < 0) {
        LOG_ERROR("Strategy {}: unknown instrument '{}'", strategy_id_, instrument_id);
        return 0;
    }

    OrderRequest req;
    req.hdr.msg_type = static_cast<uint32_t>(MsgType::MSG_ORDER_INPUT);
    req.hdr.source   = source_uid_;
    req.hdr.dest     = 0; // broadcast to TD
    req.hdr.gen_time_ns = now_ns();
    req.order_id     = order_id;
    req.instrument_index = static_cast<uint16_t>(inst_idx);
    req.side         = side;
    req.offset       = offset;
    req.price        = price;
    req.volume       = volume;
    req.price_type   = price_type;
    req.hedge_flag   = hedge_flag;
    req.time_condition = time_cond;
    req.volume_condition = vol_cond;
    std::snprintf(req.order_ref, sizeof(req.order_ref), "%d", strategy_id_);

    char* req_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_TD_REQ));
    if (!req_base) {
        LOG_ERROR("TD request ring buffer not available");
        return 0;
    }

    auto* ring = reinterpret_cast<LockFreeRingBuffer<OrderRequest, RING_BUFFER_SIZE>*>(req_base);
    if (!ring->push(req)) {
        LOG_ERROR("TD request ring buffer full");
        return 0;
    }

    LOG_INFO("Strategy {}: order {} {} {}@{:.4f} vol={} id={}",
             strategy_id_, instrument_id,
             side == Side::Buy ? "BUY" : "SELL",
             price_type == PriceType::Limit ? "Limit" : "Any",
             price, volume, order_id);

    return order_id;
}

int StrategyContext::cancel_order(uint64_t order_id) {
    OrderRequest req;
    req.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_ORDER_ACTION);
    req.hdr.source      = source_uid_;
    req.hdr.dest        = 0;
    req.hdr.gen_time_ns = now_ns();
    req.order_id        = order_id;
    req.volume          = 0; // cancel signal

    char* req_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_TD_REQ));
    if (!req_base) return -1;

    auto* ring = reinterpret_cast<LockFreeRingBuffer<OrderRequest, RING_BUFFER_SIZE>*>(req_base);
    ring->push(req);
    return 0;
}

int StrategyContext::cancel_all_orders() {
    return cancel_order(0); // 0 = cancel all
}

// ---- Market data queries ----
QuoteSnapshot StrategyContext::get_quote(const std::string& instrument) const {
    QuoteSnapshot snap = {};
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    if (idx < 0) return snap;

    snap.last_price    = md_view_.last_price[idx];
    snap.open_price    = md_view_.open_price[idx];
    snap.high_price    = md_view_.highest_price[idx];
    snap.low_price     = md_view_.lowest_price[idx];
    snap.close_price   = md_view_.close_price[idx];
    snap.upper_limit   = md_view_.upper_limit[idx];
    snap.lower_limit   = md_view_.lower_limit[idx];
    snap.volume        = md_view_.volume[idx];
    snap.turnover      = md_view_.turnover[idx];
    snap.open_interest = md_view_.open_interest[idx];
    snap.update_time_us = md_view_.update_time_us[idx];
    snap.instrument_index = idx;

    for (int i = 0; i < 5; i++) {
        snap.bid_price[i]  = md_view_.bid_price[i][idx];
        snap.ask_price[i]  = md_view_.ask_price[i][idx];
        snap.bid_volume[i] = md_view_.bid_volume[i][idx];
        snap.ask_volume[i] = md_view_.ask_volume[i][idx];
    }

    std::strncpy(snap.instrument_id, instrument.c_str(), sizeof(snap.instrument_id) - 1);
    return snap;
}

double StrategyContext::get_last_price(const std::string& instrument) const {
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    return (idx >= 0) ? md_view_.last_price[idx] : 0.0;
}

double StrategyContext::get_bid_price(const std::string& instrument, int level) const {
    if (level < 0 || level >= 5) return 0.0;
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    return (idx >= 0) ? md_view_.bid_price[level][idx] : 0.0;
}

double StrategyContext::get_ask_price(const std::string& instrument, int level) const {
    if (level < 0 || level >= 5) return 0.0;
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    return (idx >= 0) ? md_view_.ask_price[level][idx] : 0.0;
}

int StrategyContext::get_volume(const std::string& instrument) const {
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    return (idx >= 0) ? md_view_.volume[idx] : 0;
}

double StrategyContext::get_open_interest(const std::string& instrument) const {
    int idx = const_cast<StrategyContext*>(this)->get_instrument_index(instrument);
    return (idx >= 0) ? md_view_.open_interest[idx] : 0.0;
}

// ---- Position and account queries ----
double StrategyContext::get_position_volume(const std::string& instrument,
                                              Direction dir) const {
    std::lock_guard<std::mutex> lock(book_mutex_);
    auto it = positions_.find(instrument);
    if (it != positions_.end()) {
        return (dir == Direction::Long) ? it->second.long_vol : it->second.short_vol;
    }
    return 0;
}

double StrategyContext::get_available_cash() const {
    std::lock_guard<std::mutex> lock(book_mutex_);
    return available_cash_;
}

double StrategyContext::get_margin_used() const {
    std::lock_guard<std::mutex> lock(book_mutex_);
    return margin_used_;
}

AccountInfo StrategyContext::get_account_info() const {
    AccountInfo info = {};
    info.holder_uid = source_uid_;
    info.avail = get_available_cash();
    info.margin = get_margin_used();
    return info;
}

void StrategyContext::set_available_cash(double cash) {
    std::lock_guard<std::mutex> lock(book_mutex_);
    available_cash_ = cash;
}

void StrategyContext::set_position(const std::string& instrument, Direction dir,
                                    int64_t volume, double avg_price) {
    std::lock_guard<std::mutex> lock(book_mutex_);
    auto& pos = positions_[instrument];
    if (dir == Direction::Long) {
        pos.long_vol = volume;
        pos.avg_long_price = avg_price;
    } else {
        pos.short_vol = volume;
        pos.avg_short_price = avg_price;
    }
}

// ---- Instrument index ----
int StrategyContext::get_instrument_index(const std::string& instrument) const {
    auto it = symbol_index_.find(instrument);
    if (it != symbol_index_.end()) return it->second;

    int count = *md_view_.instrument_count;
    for (int i = 0; i < count && i < static_cast<int>(MAX_INSTRUMENTS); i++) {
        char* id_ptr = md_view_.instrument_ids + i * MAX_INSTRUMENT_ID_LEN;
        if (std::strcmp(id_ptr, instrument.c_str()) == 0) {
            const_cast<StrategyContext*>(this)->symbol_index_[instrument] = i;
            return i;
        }
    }
    return -1;
}

bool StrategyContext::has_instrument(const std::string& instrument) const {
    return get_instrument_index(instrument) >= 0;
}

// ---- Timers ----
int StrategyContext::add_timer(int interval_ms, std::function<void()> callback) {
    Timer t;
    t.id = next_timer_id_++;
    t.interval_ms = interval_ms;
    t.callback = callback;
    t.last_fire_ns = now_ns();
    timers_.push_back(t);
    return t.id;
}

void StrategyContext::remove_timer(int timer_id) {
    timers_.erase(
        std::remove_if(timers_.begin(), timers_.end(),
                       [timer_id](const Timer& t) { return t.id == timer_id; }),
        timers_.end());
}

void StrategyContext::process_timers(int64_t now) {
    for (auto& timer : timers_) {
        if (now - timer.last_fire_ns >= static_cast<int64_t>(timer.interval_ms) * 1000000LL) {
            timer.callback();
            timer.last_fire_ns = now;
        }
    }
}

// ---- Polling ----
void StrategyContext::poll_order_updates(
    std::function<void(const OrderUpdate&)> handler) {

    char* rsp_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_TD_RSP));
    if (!rsp_base) return;

    auto* rsp_ring = reinterpret_cast<LockFreeRingBuffer<OrderResponse, RING_BUFFER_SIZE>*>(rsp_base);
    OrderResponse resp;
    while (rsp_ring->pop(resp)) {
        uint64_t strat_mask = static_cast<uint64_t>(strategy_id_) << 40;
        if ((resp.order_id >> 40) == static_cast<uint64_t>(strategy_id_)) {
            OrderUpdate update;
            update.order_id     = resp.order_id;
            update.order_sys_id = resp.order_sys_id;
            update.status       = resp.status;
            update.volume_left  = resp.volume_left;
            update.filled_volume = resp.filled_volume;
            update.filled_price = resp.filled_price;
            handler(update);
        }
    }
}

void StrategyContext::poll_trade_reports(
    std::function<void(const TradeReport&)> handler) {
    (void)handler; // Trade reports embedded in OrderResponse for now
}

} // namespace MicroTrader
