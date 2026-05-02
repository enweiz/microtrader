#include "config_manager.h"
#include "logger.h"
#include <sstream>

namespace MicroTrader {

bool ConfigManager::init_schema(const std::string& db_path) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    // System config table
    db.exec(R"(
        CREATE TABLE IF NOT EXISTS system_config (
            section      TEXT NOT NULL,
            key          TEXT NOT NULL,
            value        TEXT NOT NULL,
            description  TEXT,
            updated_at   TEXT DEFAULT (datetime('now','localtime')),
            PRIMARY KEY (section, key)
        )
    )");

    // Strategies table
    db.exec(R"(
        CREATE TABLE IF NOT EXISTS strategies (
            id           INTEGER PRIMARY KEY AUTOINCREMENT,
            name         TEXT NOT NULL UNIQUE,
            exe_path     TEXT NOT NULL,
            status       TEXT DEFAULT 'idle',
            instruments  TEXT,
            params_json  TEXT,
            pid          INTEGER DEFAULT 0,
            launched_at  TEXT,
            updated_at   TEXT DEFAULT (datetime('now','localtime'))
        )
    )");

    // Instruments table
    db.exec(R"(
        CREATE TABLE IF NOT EXISTS instruments (
            instrument_id   TEXT PRIMARY KEY,
            exchange_id     TEXT,
            product_id      TEXT,
            product_name    TEXT,
            price_tick      REAL,
            volume_multiple INTEGER,
            max_order_vol   INTEGER,
            upper_limit     REAL,
            lower_limit     REAL,
            updated_at      TEXT DEFAULT (datetime('now','localtime'))
        )
    )");

    // Order log table
    db.exec(R"(
        CREATE TABLE IF NOT EXISTS order_log (
            id              INTEGER PRIMARY KEY AUTOINCREMENT,
            strategy_name   TEXT,
            instrument_id   TEXT,
            direction       TEXT,
            offset_flag     TEXT,
            price           REAL,
            volume          INTEGER,
            status          TEXT,
            order_sys_id    TEXT,
            created_at      TEXT DEFAULT (datetime('now','localtime'))
        )
    )");

    LOG_INFO("SQLite schema initialized");
    return true;
}

bool ConfigManager::load_all(const std::string& db_path, GlobalConfig& config) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare("SELECT section, key, value FROM system_config ORDER BY section, key");
    if (!stmt.is_valid()) {
        // Table might not exist yet
        init_schema(db_path);
        // Insert defaults
        insert_defaults(db_path);
        return true; // defaults are already set in config struct
    }

    while (stmt.step()) {
        std::string section = stmt.col_text(0);
        std::string key     = stmt.col_text(1);
        std::string value   = stmt.col_text(2);
        apply_config_value(section, key, value, config);
    }

    LOG_INFO("Configuration loaded from {}", db_path);
    return true;
}

bool ConfigManager::insert_defaults(const std::string& db_path) {
    // Insert default config values
    set_config(db_path, "md", "broker_id", "9999");
    set_config(db_path, "md", "front_addr", "tcp://trading.openctp.cn:30011");
    set_config(db_path, "md", "user_id", "18413");
    set_config(db_path, "md", "password", "123456");

    set_config(db_path, "td", "front_addr", "tcp://trading.openctp.cn:30001");
    set_config(db_path, "td", "user_id", "17797");

    set_config(db_path, "system", "password", "123456");
    set_config(db_path, "shm", "max_instruments", "512");
    set_config(db_path, "shm", "ring_buffer_size", "4096");

    set_config(db_path, "ddb", "host", "localhost");
    set_config(db_path, "ddb", "port", "8848");
    set_config(db_path, "ddb", "user", "Admin");
    set_config(db_path, "ddb", "password", "123456");

    set_config(db_path, "log", "level", "info");
    set_config(db_path, "log", "dir", "log");

    return true;
}

bool ConfigManager::reload_section(const std::string& db_path,
                                    const std::string& section,
                                    GlobalConfig& config) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare(
        "SELECT key, value FROM system_config WHERE section=?");
    stmt.bind_text(1, section);

    while (stmt.step()) {
        apply_config_value(section, stmt.col_text(0), stmt.col_text(1), config);
    }

    LOG_INFO("Reloaded config section '{}'", section);
    return true;
}

bool ConfigManager::set_config(const std::string& db_path,
                                const std::string& section,
                                const std::string& key,
                                const std::string& value) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare(
        "INSERT OR REPLACE INTO system_config (section, key, value) VALUES (?, ?, ?)");
    if (!stmt.is_valid()) return false;

    stmt.bind_text(1, section);
    stmt.bind_text(2, key);
    stmt.bind_text(3, value);

    while (stmt.step()) {} // Execute

    LOG_INFO("Config set: {}.{} = {}", section, key, value);
    return true;
}

std::string ConfigManager::get_config(const std::string& db_path,
                                       const std::string& section,
                                       const std::string& key,
                                       const std::string& default_val) {
    SqliteDB db;
    if (!db.open(db_path)) return default_val;

    auto stmt = db.prepare(
        "SELECT value FROM system_config WHERE section=? AND key=?");
    stmt.bind_text(1, section);
    stmt.bind_text(2, key);

    if (stmt.step()) {
        return stmt.col_text(0);
    }
    return default_val;
}

std::vector<ConfigManager::StrategyEntry>
ConfigManager::get_all_strategies(const std::string& db_path) {
    std::vector<StrategyEntry> result;
    SqliteDB db;
    if (!db.open(db_path)) return result;

    auto stmt = db.prepare(
        "SELECT id, name, exe_path, status, instruments, params_json, pid, "
        "COALESCE(launched_at, '') FROM strategies ORDER BY id");

    while (stmt.step()) {
        StrategyEntry entry;
        entry.id = stmt.col_int(0);
        entry.name = stmt.col_text(1);
        entry.exe_path = stmt.col_text(2);
        entry.status = stmt.col_text(3);
        entry.instruments = stmt.col_text(4);
        entry.params_json = stmt.col_text(5);
        entry.pid = stmt.col_int(6);
        entry.launched_at = stmt.col_text(7);
        result.push_back(entry);
    }

    return result;
}

bool ConfigManager::add_strategy(const std::string& db_path,
                                  const StrategyEntry& entry) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare(
        "INSERT OR REPLACE INTO strategies "
        "(name, exe_path, status, instruments, params_json) "
        "VALUES (?, ?, ?, ?, ?)");

    stmt.bind_text(1, entry.name);
    stmt.bind_text(2, entry.exe_path);
    stmt.bind_text(3, entry.status.empty() ? "pending_launch" : entry.status);
    stmt.bind_text(4, entry.instruments);
    stmt.bind_text(5, entry.params_json);

    while (stmt.step()) {}

    LOG_INFO("Strategy '{}' added to database", entry.name);
    return true;
}

bool ConfigManager::update_strategy_status(const std::string& db_path,
                                            const std::string& name,
                                            const std::string& status,
                                            int pid) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare(
        "UPDATE strategies SET status=?, pid=?, "
        "launched_at=CASE WHEN ?='running' THEN datetime('now','localtime') ELSE launched_at END, "
        "updated_at=datetime('now','localtime') WHERE name=?");

    stmt.bind_text(1, status);
    stmt.bind_int(2, pid);
    stmt.bind_text(3, status);
    stmt.bind_text(4, name);

    while (stmt.step()) {}

    return true;
}

bool ConfigManager::remove_strategy(const std::string& db_path,
                                     const std::string& name) {
    SqliteDB db;
    if (!db.open(db_path)) return false;

    auto stmt = db.prepare("DELETE FROM strategies WHERE name=?");
    stmt.bind_text(1, name);

    while (stmt.step()) {}

    LOG_INFO("Strategy '{}' removed from database", name);
    return true;
}

void ConfigManager::apply_config_value(const std::string& section,
                                        const std::string& key,
                                        const std::string& value,
                                        GlobalConfig& config) {
    if (section == "md") {
        if (key == "broker_id") config.md_broker_id = value;
        else if (key == "front_addr") config.md_front_addr = value;
        else if (key == "user_id") config.md_user_id = value;
        else if (key == "password") config.md_password = value;
    }
    else if (section == "td") {
        if (key == "front_addr") config.td_front_addr = value;
        else if (key == "user_id") config.td_user_id = value;
    }
    else if (section == "system") {
        if (key == "password") config.system_password = value;
    }
    else if (section == "shm") {
        if (key == "max_instruments") config.max_instruments = std::stoull(value);
        else if (key == "ring_buffer_size") config.ring_buffer_size = std::stoull(value);
    }
    else if (section == "ddb") {
        if (key == "host") config.ddb_host = value;
        else if (key == "port") config.ddb_port = std::stoi(value);
        else if (key == "user") config.ddb_user = value;
        else if (key == "password") config.ddb_password = value;
    }
    else if (section == "log") {
        if (key == "level") config.log_level = value;
        else if (key == "dir") config.log_dir = value;
    }
}

} // namespace MicroTrader
