#pragma once

#include "strategy_context.h"
#include <vector>
#include <cstdint>

namespace MicroTrader {

// ============================================================
// KLineAggregator - Multi-timeframe K-line builder
//
// Aggregates tick data into 1min, 5min, 15min, 30min,
// 1hour, 2hour, 4hour, and daily K-lines.
// ============================================================

enum class PeriodType {
    M1 = 60,
    M5 = 300,
    M15 = 900,
    M30 = 1800,
    H1 = 3600,
    H2 = 7200,
    H4 = 14400,
    D1 = 86400
};

struct KLineBar {
    double open;
    double high;
    double low;
    double close;
    int    volume;
    double open_interest;
    int64_t timestamp_sec;  // Bar start time (seconds since epoch)
};

class KLineAggregator {
public:
    KLineAggregator();

    // Update with new tick data. Returns true if a new bar completed.
    bool update(double last_price, int volume, double open_interest,
                int64_t timestamp_us);

    // Get the latest N bars
    std::vector<KLineBar> get_bars(PeriodType period, int count = 100) const;

    // Get a single bar by index (0 = latest)
    KLineBar get_bar(PeriodType period, int index = 0) const;

    // Check if bar at index exists
    bool has_bar(PeriodType period, int index = 0) const;

    // Clear all data
    void reset();

private:
    struct FrameData {
        std::vector<KLineBar> bars;
        KLineBar current;
        int64_t current_start_sec = 0;
        int64_t period_sec = 0;
    };

    FrameData frames_[8];  // One per period type
    int frame_index(PeriodType p) const;

    void complete_bar(PeriodType period);
};

} // namespace MicroTrader
