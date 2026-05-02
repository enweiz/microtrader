#include <catch_amalgamated.hpp>
#include "../src/common/types.h"
#include "../src/common/time_utils.h"
#include "../src/common/sqlite_helper.h"
#include <cstdio>

using namespace MicroTrader;

TEST_CASE("Time utilities", "[common]") {
    init_timer();

    SECTION("now_ns returns positive value") {
        int64_t t = now_ns();
        REQUIRE(t > 0);
    }

    SECTION("now_us is consistent with now_ns") {
        int64_t ns = now_ns();
        int64_t us = now_us();
        REQUIRE(us == ns / 1000);
    }

    SECTION("trading_date returns YYYYMMDD format") {
        std::string date = trading_date();
        REQUIRE(date.length() == 8);
        REQUIRE(std::stoi(date) > 20240000);
    }

    SECTION("current_trade_time is in valid range") {
        int tt = current_trade_time();
        // HHMMSS format
        REQUIRE(tt >= 0);
        REQUIRE(tt <= 235959);
    }
}

TEST_CASE("SQLite helper", "[common]") {
    const char* db_path = "test_temp.db";

    // Clean up from previous runs
    std::remove(db_path);

    SECTION("Open and create table") {
        SqliteDB db;
        REQUIRE(db.open(db_path));

        REQUIRE(db.exec("CREATE TABLE test (id INTEGER PRIMARY KEY, name TEXT)"));
        REQUIRE(db.table_exists("test"));
    }

    SECTION("Insert and query") {
        SqliteDB db;
        REQUIRE(db.open(db_path));

        db.exec("CREATE TABLE IF NOT EXISTS items (id INTEGER PRIMARY KEY, value INTEGER)");

        auto stmt = db.prepare("INSERT INTO items (value) VALUES (?)");
        REQUIRE(stmt.is_valid());
        stmt.bind_int(1, 42);
        while (stmt.step()) {}

        stmt = db.prepare("SELECT value FROM items WHERE id = ?");
        stmt.bind_int(1, 1);
        REQUIRE(stmt.step());
        REQUIRE(stmt.col_int(0) == 42);

        REQUIRE(db.last_insert_rowid() == 1);
    }

    SECTION("Transaction rollback") {
        SqliteDB db;
        REQUIRE(db.open(db_path));

        db.exec("CREATE TABLE IF NOT EXISTS tx_test (id INTEGER PRIMARY KEY, val INTEGER)");
        db.begin_transaction();
        db.exec("INSERT INTO tx_test (val) VALUES (100)");
        db.rollback_transaction();

        auto stmt = db.prepare("SELECT COUNT(*) FROM tx_test");
        stmt.step();
        REQUIRE(stmt.col_int(0) == 0);
    }

    // Cleanup
    std::remove(db_path);
}

TEST_CASE("SoA layout", "[common]") {
    SECTION("Offsets are sequential") {
        REQUIRE(ShmLayout::OFFSET_LAST_PRICE == 0);
        REQUIRE(ShmLayout::OFFSET_BID_PRICE == ShmLayout::SIZE_LAST_PRICE);
        REQUIRE(ShmLayout::TOTAL_SIZE > 0);
    }

    SECTION("Instrument IDs space") {
        REQUIRE(MAX_INSTRUMENTS == 512);
        REQUIRE(MAX_INSTRUMENT_ID_LEN == 32);
        REQUIRE(ShmLayout::SIZE_INSTRUMENT_IDS == 512 * 32);
    }
}
