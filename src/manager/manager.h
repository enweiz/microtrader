#pragma once

#include "../common/shared_memory.h"
#include "../common/config_manager.h"
#include "../ddb/ddb_client.h"
#include <string>
#include <vector>
#include <atomic>
#include <memory>
#include <unordered_map>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

// ============================================================
// Manager - central orchestration service
//
// Startup sequence:
//   1. Load SQLite config
//   2. Create all shared memory regions
//   3. Initialize SoA, write instrument IDs
//   4. Connect to DolphinDB, subscribe to stream tables
//   5. Launch MDSrv, TDSrv, and active strategy processes
//   6. Enter main event loop: monitor processes, handle commands
// ============================================================
class Manager {
public:
    // Process tracking
    struct ProcessInfo {
        HANDLE handle = nullptr;
        DWORD pid = 0;
        std::string name;
        std::string exe_path;
        bool auto_restart = false;
        int restart_count = 0;
    };

    Manager();
    ~Manager();

    // Run the main event loop (blocks until shutdown)
    int run();

    // Shutdown signal
    void shutdown();

private:
    // Global state
    GlobalConfig config_;
    SharedMemoryManager shm_;
    ConfigManager config_mgr_;
    DDBClient ddb_;
    std::atomic<bool> running_{false};

    std::vector<ProcessInfo> processes_;

    // Startup methods
    bool load_configuration(const std::string& db_path);
    bool create_shared_memory();
    bool connect_dolphindb();
    bool launch_service(const std::string& name, const std::string& exe_path);
    bool launch_strategies();

    // Helper methods
    static std::string build_service_cmdline(const std::string& exe_name);
    bool start_process(const std::string& cmdline, ProcessInfo& info);
    void check_process_health();
    void send_heartbeats();

    // DolphinDB command handlers
    void handle_strategy_command(const DDBRowList& rows);
    void handle_config_change(const DDBRowList& rows);
    void handle_param_update(const DDBRowList& rows);
};

} // namespace MicroTrader
