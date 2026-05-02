#pragma once

#include "manager.h"
#include "../common/logger.h"
#include <algorithm>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

class ProcessMonitor {
public:
    // Check all tracked processes, remove dead ones, restart if configured
    static void check_all(std::vector<Manager::ProcessInfo>& processes) {
        for (auto it = processes.begin(); it != processes.end();) {
            DWORD exit_code = 0;
            if (GetExitCodeProcess(it->handle, &exit_code)) {
                if (exit_code != STILL_ACTIVE) {
                    LOG_WARN("Process '{}' (PID={}) exited with code {}",
                             it->name, it->pid, exit_code);

                    CloseHandle(it->handle);

                    // Auto-restart if configured
                    if (it->auto_restart && it->restart_count < 5) {
                        LOG_INFO("Auto-restarting '{}'", it->name);
                        restart_process(*it);
                        ++it;
                    } else {
                        it = processes.erase(it);
                    }
                    continue;
                }
            }
            ++it;
        }
    }

private:
    static void restart_process(Manager::ProcessInfo& info) {
        STARTUPINFOA si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};

        BOOL success = CreateProcessA(
            nullptr,
            const_cast<char*>(info.exe_path.c_str()),
            nullptr, nullptr,
            FALSE,
            CREATE_NEW_CONSOLE,
            nullptr,
            nullptr,
            &si,
            &pi
        );

        if (success) {
            info.handle = pi.hProcess;
            info.pid = pi.dwProcessId;
            info.restart_count++;
            CloseHandle(pi.hThread);
            LOG_INFO("Restarted '{}', new PID={}", info.name, info.pid);
        } else {
            LOG_ERROR("Failed to restart '{}': error={}", info.name, GetLastError());
        }
    }
};

} // namespace MicroTrader
