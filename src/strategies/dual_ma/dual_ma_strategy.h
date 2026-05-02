#pragma once

#include "../../strategy/strategy.h"
#include "../../strategy/strategy_context.h"
#include "../../strategy/kline_aggregator.h"

namespace MicroTrader {

// ============================================================
// DualMAStrategy - 双均线交叉策略
// ============================================================
class DualMAStrategy : public Strategy {
public:
    DualMAStrategy(const std::string& name, int id);

    void pre_start(StrategyContext* ctx) override;
    void post_start(StrategyContext* ctx) override;
    void pre_stop(StrategyContext* ctx) override;
    void post_stop(StrategyContext* ctx) override;
    void on_quote(StrategyContext* ctx, const QuoteSnapshot& quote) override;
    void on_order(StrategyContext* ctx, const OrderUpdate& order) override;
    void on_trade(StrategyContext* ctx, const TradeReport& trade) override;
    void on_tick(StrategyContext* ctx) override;

    void set_ma_short_period(int period) { ma_short_period_ = period; }
    void set_ma_long_period(int period) { ma_long_period_ = period; }
    void set_trade_volume(int vol) { trade_volume_ = vol; }

private:
    KLineAggregator kline_;
    int ma_short_period_ = 5;
    int ma_long_period_ = 20;
    int trade_volume_ = 1;

    std::string instrument_;

    enum class PosState { NONE, LONG, SHORT };
    PosState position_ = PosState::NONE;
    int position_volume_ = 0;

    double prev_ma_short_ = 0;
    double prev_ma_long_ = 0;

    double calc_ma(int period) const;
    void check_signals(StrategyContext* ctx, const QuoteSnapshot& quote);
};

} // namespace MicroTrader
