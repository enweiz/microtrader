#include <catch_amalgamated.hpp>
#include "../src/strategy/strategy.h"
#include "../src/strategy/kline_aggregator.h"

using namespace MicroTrader;

// Mock strategy for testing
class MockStrategy : public Strategy {
public:
    MockStrategy() : Strategy("MockStrategy", 0) {}

    int quote_count = 0;
    int order_count = 0;
    int trade_count = 0;
    QuoteSnapshot last_quote;

    void on_quote(const QuoteSnapshot& quote) override {
        quote_count++;
        last_quote = quote;
    }

    void on_order(const OrderUpdate& order) override {
        order_count++;
    }

    void on_trade(const TradeReport& trade) override {
        trade_count++;
    }
};

TEST_CASE("Strategy lifecycle", "[strategy]") {
    MockStrategy strat;

    SECTION("Construction") {
        REQUIRE(strat.name() == "MockStrategy");
        REQUIRE(strat.id() == 0);
        REQUIRE(strat.context() == nullptr);
    }
}

TEST_CASE("K-line aggregator", "[kline]") {
    KLineAggregator agg;

    SECTION("Initial state") {
        REQUIRE_FALSE(agg.has_bar(PeriodType::M1, 0));
        REQUIRE_FALSE(agg.has_bar(PeriodType::M5, 0));
    }

    SECTION("First bar creation") {
        // Feed one tick
        agg.update(100.0, 1000, 50000, 1000000000LL); // timestamp ~2001-09-09

        REQUIRE(agg.has_bar(PeriodType::M1, 0));

        KLineBar bar = agg.get_bar(PeriodType::M1, 0);
        REQUIRE(bar.open == 100.0);
        REQUIRE(bar.high == 100.0);
        REQUIRE(bar.low == 100.0);
        REQUIRE(bar.close == 100.0);
        REQUIRE(bar.volume == 1000);
    }

    SECTION("Bar update") {
        int64_t t = 1000000000LL; // Start at some second

        agg.update(100.0, 100, 50000, t);
        agg.update(102.0, 200, 50000, t + 1000000); // +1 second
        agg.update(99.0, 150, 50000, t + 2000000);  // +2 seconds
        agg.update(101.0, 100, 50000, t + 3000000); // +3 seconds

        KLineBar bar = agg.get_bar(PeriodType::M1, 0);
        REQUIRE(bar.open == 100.0);
        REQUIRE(bar.high == 102.0);
        REQUIRE(bar.low == 99.0);
        REQUIRE(bar.close == 101.0);
        REQUIRE(bar.volume == 550); // 100+200+150+100
    }

    SECTION("New bar when period crosses") {
        int64_t t = 1000000000LL;

        // Minute 1
        agg.update(100.0, 100, 50000, t);
        agg.update(101.0, 200, 50000, t + 59000000); // +59 seconds (still M1)

        // Minute 2 (crosses period boundary)
        bool completed = agg.update(102.0, 150, 50000, t + 61000000); // +61 seconds
        REQUIRE(completed);

        // Current bar (M2)
        KLineBar current = agg.get_bar(PeriodType::M1, 0);
        REQUIRE(current.open == 102.0);

        // Previous bar (M1)
        KLineBar prev = agg.get_bar(PeriodType::M1, 1);
        REQUIRE(prev.open == 100.0);
        REQUIRE(prev.close == 101.0);
    }

    SECTION("Get bars respects count limit") {
        int64_t t = 0;
        for (int i = 0; i < 100; i++) {
            agg.update(100.0 + i, 100, 50000, t);
            t += 120; // Advance 2 minutes per tick
        }

        auto bars = agg.get_bars(PeriodType::M1, 10);
        REQUIRE(bars.size() <= 10);
    }

    SECTION("Reset clears all data") {
        agg.update(100.0, 100, 50000, 1000000000LL);
        REQUIRE(agg.has_bar(PeriodType::M1, 0));

        agg.reset();
        REQUIRE_FALSE(agg.has_bar(PeriodType::M1, 0));
    }
}
