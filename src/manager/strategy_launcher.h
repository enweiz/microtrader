#pragma once

#include "../common/shared_memory.h"
#include "../common/config_manager.h"
#include <string>
#include <sstream>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

class StrategyLauncher {
public:
    explicit StrategyLauncher(SharedMemoryManager& shm) : shm_(shm) {}

    // Launch a strategy process. Returns PID, or -1 on failure.
    int launch(const ConfigManager::StrategyEntry& entry) {
        std::string cmdline = build_cmdline(entry);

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
            return -1;
        }

        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);

        return static_cast<int>(pi.dwProcessId);
    }

private:
    SharedMemoryManager& shm_;

    std::string build_cmdline(const ConfigManager::StrategyEntry& entry) {
        std::ostringstream cmd;
        cmd << entry.exe_path;
        cmd << " --shm-md-data=" << SharedMemoryManager::REGION_MD_DATA;
        cmd << " --shm-md-ring=" << SharedMemoryManager::REGION_MD_RING;
        cmd << " --shm-td-req=" << SharedMemoryManager::REGION_TD_REQ;
        cmd << " --shm-td-rsp=" << SharedMemoryManager::REGION_TD_RSP;
        cmd << " --shm-account=" << SharedMemoryManager::REGION_ACCOUNT;
        cmd << " --strategy-name=" << entry.name;
        cmd << " --strategy-id=" << entry.id;

        if (!entry.instruments.empty()) {
            cmd << " --instruments=" << entry.instruments;
        }

        if (!entry.params_json.empty()) {
            cmd << " --params=" << entry.params_json;
        }

        return cmd.str();
    }
};

} // namespace MicroTrader
