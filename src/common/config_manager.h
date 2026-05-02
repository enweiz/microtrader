#pragma once

#include "sqlite_helper.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace MicroTrader {

// ============================================================
// Global configuration structure
// ============================================================

struct GlobalConfig {
    // MD (Market Data) config
    std::string md_broker_id  = "9999";
    std::string md_front_addr = "tcp://trading.openctp.cn:30011";
    std::string md_user_id    = "18413";
    std::string md_password   = "123456";

    // TD (Trading) config
    std::string td_front_addr = "tcp://trading.openctp.cn:30001";
    std::string td_user_id    = "17797";

    // SHM config
    size_t max_instruments    = 512;
    size_t ring_buffer_size   = 4096;

    // DolphinDB config
    std::string ddb_host      = "localhost";
    int         ddb_port      = 8848;
    std::string ddb_user      = "Admin";
    std::string ddb_password  = "123456";

    // Log config
    std::string log_level     = "info";
    std::string log_dir       = "log";

    // System config
    std::string system_password = "123456";
    bool        auto_restart  = false;
};

// ============================================================
// ConfigManager - reads/writes system_config.db
// ============================================================

class ConfigManager {
public:
    ConfigManager() = default;

    // Load all config from database
    bool load_all(const std::string& db_path, GlobalConfig& config);

    // Reload a specific section
    bool reload_section(const std::string& db_path,
                        const std::string& section,
                        GlobalConfig& config);

    // Update a config key (writes to SQLite)
    bool set_config(const std::string& db_path,
                    const std::string& section,
                    const std::string& key,
                    const std::string& value);

    // Get a config value as string
    std::string get_config(const std::string& db_path,
                           const std::string& section,
                           const std::string& key,
                           const std::string& default_val = "");

    // Initialize database schema (create tables if not exist)
    bool init_schema(const std::string& db_path);

    // Strategy management
    struct StrategyEntry {
        int         id;
        std::string name;
        std::string exe_path;
        std::string status;
        std::string instruments;
        std::string params_json;
        int         pid;
        std::string launched_at;
    };

    std::vector<StrategyEntry> get_all_strategies(const std::string& db_path);
    bool add_strategy(const std::string& db_path, const StrategyEntry& entry);
    bool update_strategy_status(const std::string& db_path,
                                 const std::string& name,
                                 const std::string& status,
                                 int pid = 0);
    bool remove_strategy(const std::string& db_path, const std::string& name);

private:
    bool insert_defaults(const std::string& db_path);
    void apply_config_value(const std::string& section,
                            const std::string& key,
                            const std::string& value,
                            GlobalConfig& config);
};

} // namespace MicroTrader
