#include "kline_aggregator.h"
#include <algorithm>
#include <cmath>

namespace MicroTrader {

KLineAggregator::KLineAggregator() {
    // Initialize all frames with their periods in seconds
    FrameData* f = frames_;
    f[0].period_sec = static_cast<int64_t>(PeriodType::M1);
    f[1].period_sec = static_cast<int64_t>(PeriodType::M5);
    f[2].period_sec = static_cast<int64_t>(PeriodType::M15);
    f[3].period_sec = static_cast<int64_t>(PeriodType::M30);
    f[4].period_sec = static_cast<int64_t>(PeriodType::H1);
    f[5].period_sec = static_cast<int64_t>(PeriodType::H2);
    f[6].period_sec = static_cast<int64_t>(PeriodType::H4);
    f[7].period_sec = static_cast<int64_t>(PeriodType::D1);
}

int KLineAggregator::frame_index(PeriodType p) const {
    switch (p) {
        case PeriodType::M1:  return 0;
        case PeriodType::M5:  return 1;
        case PeriodType::M15: return 2;
        case PeriodType::M30: return 3;
        case PeriodType::H1:  return 4;
        case PeriodType::H2:  return 5;
        case PeriodType::H4:  return 6;
        case PeriodType::D1:  return 7;
    }
    return 0;
}

bool KLineAggregator::update(double last_price, int volume,
                              double open_interest, int64_t timestamp_us) {
    int64_t timestamp_sec = timestamp_us / 1000000;
    bool any_completed = false;

    for (int i = 0; i < 8; i++) {
        FrameData& f = frames_[i];
        int64_t bar_start = (timestamp_sec / f.period_sec) * f.period_sec;

        if (f.current_start_sec == 0) {
            // First bar
            f.current_start_sec = bar_start;
            f.current.open = last_price;
            f.current.high = last_price;
            f.current.low = last_price;
            f.current.close = last_price;
            f.current.volume = volume;
            f.current.open_interest = open_interest;
            f.current.timestamp_sec = bar_start;
        }
        else if (bar_start > f.current_start_sec) {
            // New bar period started
            complete_bar(static_cast<PeriodType>(f.period_sec));
            any_completed = true;

            // Open new bar (inherit last close as open)
            f.current_start_sec = bar_start;
            f.current.open = last_price;
            f.current.high = last_price;
            f.current.low = last_price;
            f.current.close = last_price;
            f.current.volume = volume;
            f.current.open_interest = open_interest;
            f.current.timestamp_sec = bar_start;
        }
        else {
            // Same bar - update
            f.current.high = std::max(f.current.high, last_price);
            f.current.low = std::min(f.current.low, last_price);
            f.current.close = last_price;
            f.current.volume += volume;
            f.current.open_interest = open_interest;
        }
    }

    return any_completed;
}

void KLineAggregator::complete_bar(PeriodType period) {
    int idx = frame_index(period);
    FrameData& f = frames_[idx];

    KLineBar completed = f.current;
    f.bars.push_back(completed);

    // Keep max 1000 bars
    if (f.bars.size() > 1000) {
        f.bars.erase(f.bars.begin());
    }
}

std::vector<KLineBar> KLineAggregator::get_bars(PeriodType period, int count) const {
    const FrameData& f = frames_[frame_index(period)];

    std::vector<KLineBar> result;
    size_t total = f.bars.size() + 1; // +1 for current bar

    size_t start = (total > static_cast<size_t>(count)) ? total - count : 0;
    for (size_t i = start; i < f.bars.size(); i++) {
        result.push_back(f.bars[i]);
    }

    // Always include current bar (if started)
    if (f.current_start_sec > 0 && result.size() < static_cast<size_t>(count)) {
        result.push_back(f.current);
    }

    return result;
}

KLineBar KLineAggregator::get_bar(PeriodType period, int index) const {
    int idx = frame_index(period);
    const FrameData& f = frames_[idx];

    // index 0 = current bar, 1 = last completed, etc.
    if (index == 0 && f.current_start_sec > 0) {
        return f.current;
    }

    int hist_idx = static_cast<int>(f.bars.size()) - index;
    if (hist_idx >= 0 && hist_idx < static_cast<int>(f.bars.size())) {
        return f.bars[hist_idx];
    }

    return KLineBar{};
}

bool KLineAggregator::has_bar(PeriodType period, int index) const {
    int idx = frame_index(period);
    const FrameData& f = frames_[idx];

    if (index == 0) {
        return f.current_start_sec > 0;
    }

    int hist_idx = static_cast<int>(f.bars.size()) - index;
    return hist_idx >= 0 && hist_idx < static_cast<int>(f.bars.size());
}

void KLineAggregator::reset() {
    for (int i = 0; i < 8; i++) {
        frames_[i] = FrameData{};
    }
}

} // namespace MicroTrader
