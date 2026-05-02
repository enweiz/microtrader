#pragma once

#include "../common/config_manager.h"
#include "../ddb/ddb_client.h"
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>

namespace MicroTrader {

// ============================================================
// CLI - Interactive command-line interface
//
// Commands:
//   launch <name>         - Start a strategy
//   stop <name>           - Stop a strategy
//   show status           - Display service/strategy status
//   show strategies       - List registered strategies
//   set-config <s> <k> <v>- Update configuration
//   get-config <s> <k>    - Read configuration value
//   reload                - Trigger config reload
//   exit / quit           - Exit CLI
// ============================================================
class CLI {
public:
    CLI();
    ~CLI();

    // Run REPL loop
    int run();

private:
    ConfigManager config_;
    DDBClient ddb_;
    std::string db_path_ = "config/system_config.db";

    bool connected_ = false;

    // Command registry
    using CommandHandler = std::function<void(const std::vector<std::string>&)>;
    std::unordered_map<std::string, CommandHandler> commands_;

    void register_commands();
    std::vector<std::string> tokenize(const std::string& line);

    // Command handlers
    void cmd_launch(const std::vector<std::string>& args);
    void cmd_stop(const std::vector<std::string>& args);
    void cmd_show(const std::vector<std::string>& args);
    void cmd_set_config(const std::vector<std::string>& args);
    void cmd_get_config(const std::vector<std::string>& args);
    void cmd_reload(const std::vector<std::string>& args);
    void cmd_list_strategies(const std::vector<std::string>& args);
    void cmd_help(const std::vector<std::string>& args);

    // Connect to DolphinDB
    bool connect();
};

} // namespace MicroTrader
