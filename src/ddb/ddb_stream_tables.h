#pragma once

// ============================================================
// DolphinDB Stream Table Name and Schema Constants
// ============================================================

namespace MicroTrader {
namespace DDBStreams {

// Configuration change notifications
constexpr const char* CONFIG_CHANGES    = "config_changes";
// Columns: timestamp, action, section, key, value, source

// Strategy lifecycle commands
constexpr const char* STRATEGY_COMMANDS = "strategy_commands";
// Columns: timestamp, command, strategy_name, params_json, source

// Strategy parameter hot-updates
constexpr const char* PARAM_UPDATES     = "param_updates";
// Columns: timestamp, strategy_name, param_name, new_value

// Service heartbeats
constexpr const char* SERVICE_STATUS    = "service_status";
// Columns: timestamp, service_name, status, pid, info

// Strategy instance status
constexpr const char* STRATEGY_STATUS   = "strategy_status";
// Columns: timestamp, strategy_name, status, pid, uptime_sec, info

// Stream table creation scripts
constexpr const char* CREATE_STREAMS_SQL = R"(
    share streamTable(100:0, `timestamp`action`section`key`value`source,
        [TIMESTAMP,SYMBOL,SYMBOL,SYMBOL,STRING,SYMBOL]) as config_changes;

    share streamTable(100:0, `timestamp`command`strategy_name`params_json`source,
        [TIMESTAMP,SYMBOL,SYMBOL,SYMBOL,STRING,SYMBOL]) as strategy_commands;

    share streamTable(100:0, `timestamp`strategy_name`param_name`new_value,
        [TIMESTAMP,SYMBOL,SYMBOL,STRING]) as param_updates;

    share streamTable(50:0, `timestamp`service_name`status`pid`info,
        [TIMESTAMP,SYMBOL,SYMBOL,INT,STRING]) as service_status;

    share streamTable(100:0, `timestamp`strategy_name`status`pid`uptime_sec`info,
        [TIMESTAMP,SYMBOL,SYMBOL,INT,LONG,STRING]) as strategy_status;
)";

} // namespace DDBStreams
} // namespace MicroTrader
