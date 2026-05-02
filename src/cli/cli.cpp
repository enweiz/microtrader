#include "cli.h"
#include "commands.h"
#include "../common/logger.h"
#include <iostream>
#include <sstream>
#include <algorithm>

namespace MicroTrader {

CLI::CLI() {
    register_commands();
}

CLI::~CLI() {
    ddb_.disconnect();
}

int CLI::run() {
    init_logger("Cli", "log", "info");
    std::cout << "============================================" << std::endl;
    std::cout << "  MicroTrader CLI v1.0" << std::endl;
    std::cout << "  Type 'help' for available commands" << std::endl;
    std::cout << "============================================" << std::endl;

    connect();

    std::string line;
    while (true) {
        std::cout << std::endl << "MicroTrader> ";
        if (!std::getline(std::cin, line)) break;

        auto tokens = tokenize(line);
        if (tokens.empty()) continue;

        std::string cmd = tokens[0];
        std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::tolower);

        if (cmd == "exit" || cmd == "quit") {
            std::cout << "Goodbye." << std::endl;
            break;
        }

        auto it = commands_.find(cmd);
        if (it != commands_.end()) {
            it->second(tokens);
        } else {
            std::cout << "Unknown command: " << cmd << std::endl;
            std::cout << "Type 'help' for available commands." << std::endl;
        }
    }

    return 0;
}

void CLI::register_commands() {
    commands_["launch"]    = [this](auto& a) { cmd_launch(a); };
    commands_["stop"]      = [this](auto& a) { cmd_stop(a); };
    commands_["show"]      = [this](auto& a) { cmd_show(a); };
    commands_["set-config"]= [this](auto& a) { cmd_set_config(a); };
    commands_["get-config"]= [this](auto& a) { cmd_get_config(a); };
    commands_["reload"]    = [this](auto& a) { cmd_reload(a); };
    commands_["list"]      = [this](auto& a) { cmd_list_strategies(a); };
    commands_["help"]      = [this](auto& a) { cmd_help(a); };
}

std::vector<std::string> CLI::tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

bool CLI::connect() {
    if (ddb_.connect("localhost", 8848, "Admin", "123456")) {
        std::cout << "DolphinDB connected: localhost:8848" << std::endl;
        connected_ = true;
        return true;
    } else {
        std::cout << "Warning: DolphinDB not available (offline mode)" << std::endl;
        return false;
    }
}

// ============================================================
// Command handlers
// ============================================================

void CLI::cmd_launch(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cout << "Usage: launch <strategy_name> [exe_path]" << std::endl;
        return;
    }

    std::string name = args[1];
    std::string exe_path = (args.size() >= 3) ? args[2] : name + ".exe";

    ConfigManager::StrategyEntry entry;
    entry.name = name;
    entry.exe_path = exe_path;
    entry.status = "pending_launch";

    config_.add_strategy(db_path_, entry);

    // Notify Manager via DolphinDB
    if (connected_) {
        DDBRow row;
        row["command"] = make_ddb_str("launch");
        row["strategy_name"] = make_ddb_str(name);
        ddb_.write_stream("strategy_commands", row);
    }

    std::cout << "Strategy '" << name << "' registered for launch." << std::endl;
}

void CLI::cmd_stop(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cout << "Usage: stop <strategy_name>" << std::endl;
        return;
    }

    std::string name = args[1];
    config_.update_strategy_status(db_path_, name, "stopping", 0);

    if (connected_) {
        DDBRow row;
        row["command"] = make_ddb_str("stop");
        row["strategy_name"] = make_ddb_str(name);
        ddb_.write_stream("strategy_commands", row);
    }

    std::cout << "Stop command sent for strategy '" << name << "'." << std::endl;
}

void CLI::cmd_show(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cout << "Usage: show <status|strategies|instruments>" << std::endl;
        return;
    }

    std::string what = args[1];
    std::transform(what.begin(), what.end(), what.begin(), ::tolower);

    if (what == "status") {
        std::cout << "Service Status:" << std::endl;
        std::cout << "  Manager: checking..." << std::endl;
        std::cout << "  MDSrv: checking..." << std::endl;
        std::cout << "  TDSrv: checking..." << std::endl;
        std::cout << std::endl;

        auto strategies = config_.get_all_strategies(db_path_);
        std::cout << "Strategy Status:" << std::endl;
        for (const auto& s : strategies) {
            std::cout << "  " << s.name << " ["
                      << s.status << "]"
                      << (s.pid > 0 ? " PID=" + std::to_string(s.pid) : "")
                      << std::endl;
        }
    }
    else if (what == "strategies" || what == "instruments") {
        cmd_list_strategies(args);
    }
    else {
        std::cout << "Unknown show target: " << what << std::endl;
    }
}

void CLI::cmd_set_config(const std::vector<std::string>& args) {
    if (args.size() < 4) {
        std::cout << "Usage: set-config <section> <key> <value>" << std::endl;
        return;
    }

    config_.set_config(db_path_, args[1], args[2], args[3]);

    if (connected_) {
        DDBRow row;
        row["action"]  = make_ddb_str("update");
        row["section"] = make_ddb_str(args[1]);
        row["key"]     = make_ddb_str(args[2]);
        row["value"]   = make_ddb_str(args[3]);
        ddb_.write_stream("config_changes", row);
    }

    std::cout << "Config: " << args[1] << "." << args[2] << " = " << args[3] << std::endl;
}

void CLI::cmd_get_config(const std::vector<std::string>& args) {
    if (args.size() < 3) {
        std::cout << "Usage: get-config <section> <key>" << std::endl;
        return;
    }

    std::string value = config_.get_config(db_path_, args[1], args[2], "<not set>");
    std::cout << args[1] << "." << args[2] << " = " << value << std::endl;
}

void CLI::cmd_reload(const std::vector<std::string>& args) {
    if (connected_) {
        DDBRow row;
        row["action"] = make_ddb_str("reload");
        ddb_.write_stream("config_changes", row);
    }
    std::cout << "Config reload notification sent." << std::endl;
}

void CLI::cmd_list_strategies(const std::vector<std::string>& args) {
    auto strategies = config_.get_all_strategies(db_path_);

    if (strategies.empty()) {
        std::cout << "No strategies registered." << std::endl;
        return;
    }

    std::cout << "Strategies:" << std::endl;
    std::cout << "  ID  Name        Status      PID   Instruments" << std::endl;
    std::cout << "  ------------------------------------------------" << std::endl;
    for (const auto& s : strategies) {
        std::cout << "  " << s.id
                  << "  " << s.name
                  << "  " << s.status
                  << "  " << s.pid
                  << "  " << s.instruments << std::endl;
    }
}

void CLI::cmd_help(const std::vector<std::string>& args) {
    std::cout << "Available commands:" << std::endl;
    std::cout << "  launch <name> [exe_path]  - Register and launch a strategy" << std::endl;
    std::cout << "  stop <name>               - Stop a running strategy" << std::endl;
    std::cout << "  show status               - Show system status" << std::endl;
    std::cout << "  show strategies           - List all strategies" << std::endl;
    std::cout << "  set-config <s> <k> <v>    - Update configuration" << std::endl;
    std::cout << "  get-config <s> <k>        - Get configuration value" << std::endl;
    std::cout << "  list strategies           - List all strategies" << std::endl;
    std::cout << "  reload                    - Reload configuration" << std::endl;
    std::cout << "  exit / quit               - Exit CLI" << std::endl;
}

} // namespace MicroTrader
