#include "strategy_runner.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <cstring>
#include <chrono>
#include <thread>

namespace MicroTrader {

StrategyRunner::StrategyRunner() = default;

StrategyRunner::~StrategyRunner() {
    stop();
}

int StrategyRunner::run(Strategy* strategy,
                         const std::vector<std::string>& subscribed_instruments) {
    LOG_INFO("StrategyRunner starting for strategy '{}' (id={})",
             strategy->name(), strategy->id());

    // Open shared memory
    if (!shm_.open_all_regions()) {
        LOG_ERROR("Failed to open shared memory");
        return 1;
    }

    // Create strategy context
    StrategyContext ctx(shm_, strategy->id(),
                         static_cast<uint32_t>(strategy->id() * 1000));

    // ---- Lifecycle: pre_start ----
    // Strategy registers accounts and subscriptions here
    LOG_INFO("pre_start: registering strategy '{}'", strategy->name());
    strategy->pre_start(&ctx);

    // Subscribe to instruments
    ctx.subscribe("ctp", subscribed_instruments);

    // ---- Lifecycle: start ----
    LOG_INFO("post_start: strategy '{}' ready", strategy->name());
    strategy->post_start(&ctx);

    // Main event loop
    running_ = true;
    last_tick_ns_ = now_ns();
    int tick_count = 0;

    LOG_INFO("Strategy '{}' entering main loop", strategy->name());
    strategy->set_running(true);

    while (running_) {
        int64_t now = now_ns();

        // Poll market data quotes
        poll_quotes(strategy, &ctx);

        // Poll order and trade updates
        poll_order_responses(strategy, &ctx);

        // Process timers
        ctx.process_timers(now);

        // Periodic on_tick (every ~10ms)
        if (now - last_tick_ns_ > 10000000LL) {
            strategy->on_tick(&ctx);
            last_tick_ns_ = now;
            tick_count++;
        }

        // Yield to avoid 100% CPU
        std::this_thread::yield();
    }

    // ---- Lifecycle: pre_stop ----
    LOG_INFO("pre_stop: strategy '{}' winding down", strategy->name());
    strategy->pre_stop(&ctx);

    // ---- Lifecycle: post_stop ----
    LOG_INFO("Strategy '{}' stopping ({} ticks processed)", strategy->name(), tick_count);
    strategy->set_running(false);
    strategy->post_stop(&ctx);

    return 0;
}

void StrategyRunner::stop() {
    running_ = false;
}

void StrategyRunner::poll_quotes(Strategy* strategy, StrategyContext* ctx) {
    char* ring_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_MD_RING));
    if (!ring_base) return;

    auto* ring = reinterpret_cast<LockFreeRingBuffer<QuoteEvent, RING_BUFFER_SIZE>*>(ring_base);

    QuoteEvent event;
    while (ring->pop(event)) {
        // Get instrument ID from index
        char* md_base = static_cast<char*>(shm_.get_region_ptr(
            SharedMemoryManager::REGION_MD_DATA));
        if (md_base && event.instrument_index < MAX_INSTRUMENTS) {
            char* id_ptr = md_base + ShmLayout::OFFSET_INSTRUMENT_IDS
                           + event.instrument_index * MAX_INSTRUMENT_ID_LEN;
            std::string symbol(id_ptr, ::strnlen(id_ptr, MAX_INSTRUMENT_ID_LEN));

            if (!symbol.empty()) {
                QuoteSnapshot snap = ctx->get_quote(symbol);
                strategy->on_quote(ctx, snap);
            }
        }
    }
}

void StrategyRunner::poll_order_responses(Strategy* strategy, StrategyContext* ctx) {
    ctx->poll_order_updates([strategy, ctx](const OrderUpdate& update) {
        strategy->on_order(ctx, update);

        // If partially or fully filled, also report as trade
        if ((update.status == OrderStatus::PartialFilled ||
             update.status == OrderStatus::Filled) && update.filled_volume > 0) {
            TradeReport trade;
            trade.order_id     = update.order_id;
            trade.instrument_id = update.instrument_id;
            trade.side         = Side::Buy; // TODO: track direction
            trade.price        = update.filled_price;
            trade.volume       = update.filled_volume;
            trade.trade_time_ns = update.update_time_ns;
            strategy->on_trade(ctx, trade);
        }
    });
}

bool StrategyRunner::parse_args(int argc, char* argv[],
                                 std::string& strategy_name,
                                 int& strategy_id,
                                 std::vector<std::string>& instruments) {
    for (int i = 1; i < argc; i++) {
        std::string arg(argv[i]);

        if (arg.substr(0, 16) == "--strategy-name=") {
            strategy_name = arg.substr(16);
        }
        else if (arg.substr(0, 14) == "--strategy-id=") {
            strategy_id = std::stoi(arg.substr(14));
        }
        else if (arg.substr(0, 14) == "--instruments=") {
            std::string inst_list = arg.substr(14);
            size_t pos = 0;
            while ((pos = inst_list.find(',')) != std::string::npos) {
                instruments.push_back(inst_list.substr(0, pos));
                inst_list.erase(0, pos + 1);
            }
            if (!inst_list.empty()) {
                instruments.push_back(inst_list);
            }
        }
    }
    return true;
}

} // namespace MicroTrader
