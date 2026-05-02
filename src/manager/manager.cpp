#include "manager.h"
#include "process_monitor.h"
#include "strategy_launcher.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <thread>
#include <chrono>
#include <algorithm>

namespace MicroTrader {

Manager::Manager() = default;

Manager::~Manager() {
    shutdown();
}

int Manager::run() {
    init_logger("Manager");
    LOG_INFO("=== MicroTrader Manager starting ===");

    // 1. Load configuration
    std::string db_path = "config/system_config.db";
    if (!load_configuration(db_path)) {
        LOG_ERROR("Failed to load configuration");
        return 1;
    }

    // 2. Create shared memory
    if (!create_shared_memory()) {
        LOG_ERROR("Failed to create shared memory");
        return 1;
    }

    // 3. Connect to DolphinDB
    // connect_dolphindb();  // Enable when DolphinDB is available

    // 4. Launch services (MDSrv, TDSrv)
    LOG_INFO("Launching services...");
    if (!launch_service("MDSrv", "MDSrv.exe")) {
        LOG_ERROR("Failed to launch MDSrv");
        return 1;
    }
    if (!launch_service("TDSrv", "TDSrv.exe")) {
        LOG_ERROR("Failed to launch TDSrv");
        return 1;
    }

    // Wait for services to initialize
    std::this_thread::sleep_for(std::chrono::seconds(3));

    // 5. Launch strategies
    launch_strategies();

    // 6. Main event loop
    LOG_INFO("Manager entering main event loop");
    running_ = true;

    int64_t last_heartbeat = now_ns();

    while (running_) {
        // Check process health every 2 seconds
        auto now = now_ns();
        if (now - last_heartbeat > 2000000000LL) { // 2 seconds
            check_process_health();
            send_heartbeats();
            last_heartbeat = now;
        }

        // Process DolphinDB messages (stub - handles local callbacks)
        ddb_.poll();

        // Handle pending strategy commands from DDB
        // (Processed via callbacks in handle_strategy_command)

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    LOG_INFO("Manager shutting down");
    return 0;
}

void Manager::shutdown() {
    running_ = false;
    ddb_.disconnect();
    shm_.close_all();
    shutdown_logger();
}

bool Manager::load_configuration(const std::string& db_path) {
    // Initialize schema if DB doesn't exist
    config_mgr_.init_schema(db_path);

    // Load all config
    return config_mgr_.load_all(db_path, config_);
}

bool Manager::create_shared_memory() {
    LOG_INFO("Creating shared memory regions...");

    if (!shm_.create_all_regions(config_.max_instruments)) {
        return false;
    }

    // Setup SoA view and initialize instrument IDs from config
    MdDataView view;
    if (!shm_.setup_md_view(view)) {
        return false;
    }

    *view.instrument_count = 0;

    LOG_INFO("Shared memory created: {} regions", "6");
    return true;
}

bool Manager::connect_dolphindb() {
    LOG_INFO("Connecting to DolphinDB...");

    if (!ddb_.connect(config_.ddb_host, config_.ddb_port,
                       config_.ddb_user, config_.ddb_password)) {
        LOG_WARN("Failed to connect to DolphinDB (non-fatal, continuing)");
        return false;
    }

    // Subscribe to control streams
    ddb_.subscribe("strategy_commands",
        [this](const std::string& table, const DDBRowList& rows) {
            handle_strategy_command(rows);
        });

    ddb_.subscribe("config_changes",
        [this](const std::string& table, const DDBRowList& rows) {
            handle_config_change(rows);
        });

    ddb_.subscribe("param_updates",
        [this](const std::string& table, const DDBRowList& rows) {
            handle_param_update(rows);
        });

    LOG_INFO("DolphinDB connected and subscriptions active");
    return true;
}

bool Manager::launch_service(const std::string& name, const std::string& exe_path) {
    LOG_INFO("Launching service: {} ({})", name, exe_path);

    std::string cmdline = exe_path;
    ProcessInfo info;
    info.name = name;
    info.exe_path = exe_path;
    info.auto_restart = true;

    if (!start_process(cmdline, info)) {
        LOG_ERROR("Failed to start service: {}", name);
        return false;
    }

    processes_.push_back(info);
    LOG_INFO("Service '{}' started, PID={}", name, info.pid);
    return true;
}

bool Manager::launch_strategies() {
    // Read strategies from SQLite
    auto entries = config_mgr_.get_all_strategies("config/system_config.db");

    for (const auto& entry : entries) {
        if (entry.status == "running" || entry.status == "pending_launch") {
            LOG_INFO("Launching strategy: {} ({})", entry.name, entry.exe_path);

            StrategyLauncher launcher(shm_);
            int pid = launcher.launch(entry);
            if (pid > 0) {
                config_mgr_.update_strategy_status(
                    "config/system_config.db", entry.name, "running", pid);
            } else {
                config_mgr_.update_strategy_status(
                    "config/system_config.db", entry.name, "crashed", 0);
            }
        }
    }
    return true;
}

bool Manager::start_process(const std::string& cmdline, ProcessInfo& info) {
    STARTUPINFOA si = {};
    si.cb = sizeof(si);

    PROCESS_INFORMATION pi = {};

    BOOL success = CreateProcessA(
        nullptr,
        const_cast<char*>(cmdline.c_str()),
        nullptr, nullptr,
        FALSE,
        CREATE_NEW_CONSOLE,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (!success) {
        LOG_ERROR("CreateProcess failed: {} (error={})", cmdline, GetLastError());
        return false;
    }

    info.handle = pi.hProcess;
    info.pid = pi.dwProcessId;

    CloseHandle(pi.hThread); // Don't need thread handle
    return true;
}

void Manager::check_process_health() {
    ProcessMonitor::check_all(processes_);
}

void Manager::send_heartbeats() {
    // Write service_status to DolphinDB
    DDBRow row;

    row["timestamp"] = make_ddb_long(0);
    row["service_name"] = make_ddb_str("Manager");
    row["status"] = make_ddb_str("running");
    row["pid"] = make_ddb_int(0);
    row["info"] = make_ddb_str("OK");

    ddb_.write_stream("service_status", row);
}

// ============================================================
// DolphinDB command handlers
// ============================================================

void Manager::handle_strategy_command(const DDBRowList& rows) {
    for (const auto& row : rows) {
        std::string command;
        std::string strategy_name;

        for (const auto& [key, val] : row) {
            if (key == "command" && val.type == DDBStreamValue::TYPE_STRING)
                command = val.str_val;
            if (key == "strategy_name" && val.type == DDBStreamValue::TYPE_STRING)
                strategy_name = val.str_val;
        }

        LOG_INFO("Strategy command: {} {}", command, strategy_name);

        if (command == "launch") {
            auto entries = config_mgr_.get_all_strategies("config/system_config.db");
            for (auto& entry : entries) {
                if (entry.name == strategy_name) {
                    StrategyLauncher launcher(shm_);
                    int pid = launcher.launch(entry);
                    if (pid > 0) {
                        config_mgr_.update_strategy_status(
                            "config/system_config.db", strategy_name, "running", pid);
                    }
                    break;
                }
            }
        }
        else if (command == "stop") {
            // Find and terminate the strategy process
            for (auto it = processes_.begin(); it != processes_.end(); ++it) {
                if (it->name == strategy_name) {
                    TerminateProcess(it->handle, 0);
                    CloseHandle(it->handle);
                    processes_.erase(it);
                    config_mgr_.update_strategy_status(
                        "config/system_config.db", strategy_name, "idle", 0);
                    break;
                }
            }
        }
    }
}

void Manager::handle_config_change(const DDBRowList& rows) {
    for (const auto& row : rows) {
        LOG_INFO("Config change notification received, reloading");
        config_mgr_.load_all("config/system_config.db", config_);
    }
}

void Manager::handle_param_update(const DDBRowList& rows) {
    // Strategy parameter hot-update: write to SHM control area for strategy to read
    for (const auto& row : rows) {
        LOG_INFO("Param update received");
        // TODO: Write param to SHM control area for strategy polling
    }
}

} // namespace MicroTrader
