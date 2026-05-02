#pragma once

#include "../common/shared_memory.h"
#include "../common/lock_free_ring_buffer.h"
#include "../common/types.h"
#include "strategy.h"
#include "strategy_context.h"
#include <atomic>
#include <thread>
#include <vector>
#include <functional>

namespace MicroTrader {

// ============================================================
// StrategyRunner - Event loop for a strategy process
//
// Main loop:
//   1. Poll market data ring buffer → dispatch on_quote()
//   2. Poll order updates → dispatch on_order() / on_trade()
//   3. Process timers
//   4. Call on_tick() periodically
// ============================================================
class StrategyRunner {
public:
    StrategyRunner();
    ~StrategyRunner();

    // Run the strategy event loop (blocks until stop is called)
    int run(Strategy* strategy,
            const std::vector<std::string>& subscribed_instruments);

    // Stop the runner
    void stop();

    // Parse command line arguments passed to strategy process
    static bool parse_args(int argc, char* argv[],
                           std::string& strategy_name,
                           int& strategy_id,
                           std::vector<std::string>& instruments);

private:
    SharedMemoryManager shm_;
    std::atomic<bool> running_{false};
    int64_t last_tick_ns_ = 0;

    void poll_quotes(Strategy* strategy, StrategyContext* ctx);
    void poll_order_responses(Strategy* strategy, StrategyContext* ctx);
};

} // namespace MicroTrader
