#include "dual_ma_strategy.h"
#include "../../common/logger.h"
#include <cmath>
#include <cstring>

namespace MicroTrader {

DualMAStrategy::DualMAStrategy(const std::string& name, int id)
    : Strategy(name, id) {}

void DualMAStrategy::pre_start(StrategyContext* ctx) {
    ctx->add_account("ctp", "default");
    LOG_INFO("DualMA '{}': registered accounts (short={} long={} vol={})",
             name_, ma_short_period_, ma_long_period_, trade_volume_);
}

void DualMAStrategy::post_start(StrategyContext* ctx) {
    (void)ctx;
    LOG_INFO("DualMA '{}': started and ready", name_);
}

void DualMAStrategy::pre_stop(StrategyContext* ctx) {
    LOG_INFO("DualMA '{}': winding down", name_);
    if (position_ != PosState::NONE && !instrument_.empty()) {
        ctx->cancel_all_orders();
    }
}

void DualMAStrategy::post_stop(StrategyContext* ctx) {
    (void)ctx;
    LOG_INFO("DualMA '{}': fully stopped", name_);
}

void DualMAStrategy::on_quote(StrategyContext* ctx, const QuoteSnapshot& quote) {
    if (instrument_.empty() && std::strlen(quote.instrument_id) > 0) {
        instrument_ = quote.instrument_id;
        LOG_INFO("DualMA: tracking instrument {}", instrument_);
    }

    if (quote.instrument_id != instrument_) return;

    kline_.update(quote.last_price, quote.volume,
                  quote.open_interest, quote.update_time_us);

    if (kline_.has_bar(PeriodType::M1, ma_long_period_)) {
        check_signals(ctx, quote);
    }
}

void DualMAStrategy::on_order(StrategyContext* ctx, const OrderUpdate& order) {
    (void)ctx;
    LOG_INFO("DualMA: order update id={} status={} filled={} left={}",
             order.order_id, static_cast<int>(order.status),
             order.filled_volume, order.volume_left);
}

void DualMAStrategy::on_trade(StrategyContext* ctx, const TradeReport& trade) {
    (void)ctx;
    LOG_INFO("DualMA: trade {}@{:.4f} vol={}",
             trade.side == Side::Buy ? "BUY" : "SELL",
             trade.price, trade.volume);

    if (trade.side == Side::Buy) {
        position_volume_ += trade.volume;
        if (position_volume_ > 0) position_ = PosState::LONG;
    } else {
        position_volume_ -= trade.volume;
        if (position_volume_ <= 0) {
            position_volume_ = 0;
            position_ = PosState::NONE;
        }
    }
}

void DualMAStrategy::on_tick(StrategyContext* ctx) {
    (void)ctx;
}

double DualMAStrategy::calc_ma(int period) const {
    double sum = 0;
    int count = 0;
    for (int i = 0; i < period; i++) {
        if (kline_.has_bar(PeriodType::M1, i)) {
            KLineBar bar = kline_.get_bar(PeriodType::M1, i);
            sum += bar.close;
            count++;
        }
    }
    return (count > 0) ? sum / count : 0;
}

void DualMAStrategy::check_signals(StrategyContext* ctx, const QuoteSnapshot& quote) {
    double ma_short = calc_ma(ma_short_period_);
    double ma_long = calc_ma(ma_long_period_);

    if (ma_short <= 0 || ma_long <= 0) return;

    if (prev_ma_short_ > 0 && prev_ma_long_ > 0) {
        bool golden_cross = (prev_ma_short_ <= prev_ma_long_ && ma_short > ma_long);
        bool death_cross  = (prev_ma_short_ >= prev_ma_long_ && ma_short < ma_long);

        if (golden_cross && position_ == PosState::NONE) {
            LOG_INFO("DualMA: GOLDEN CROSS! MA{} ({:.4f}) > MA{} ({:.4f})",
                     ma_short_period_, ma_short, ma_long_period_, ma_long);

            double price = quote.ask_price[0];
            if (price <= 0) price = quote.last_price;

            ctx->insert_order(instrument_, "", Side::Buy, Offset::Open,
                              price, trade_volume_, PriceType::Limit);
        }
        else if (death_cross && position_ == PosState::LONG) {
            LOG_INFO("DualMA: DEATH CROSS! MA{} ({:.4f}) < MA{} ({:.4f})",
                     ma_short_period_, ma_short, ma_long_period_, ma_long);

            double price = quote.bid_price[0];
            if (price <= 0) price = quote.last_price;

            ctx->insert_order(instrument_, "", Side::Sell, Offset::Close,
                              price, position_volume_, PriceType::Limit);
        }
    }

    prev_ma_short_ = ma_short;
    prev_ma_long_ = ma_long;
}

} // namespace MicroTrader
