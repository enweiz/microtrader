#pragma once

#include "../common/shared_memory.h"
#include "../ctp/md_spi.h"
#include <string>
#include <vector>
#include <atomic>
#include <thread>

namespace MicroTrader {

class MdService {
public:
    MdService();
    ~MdService();

    int run(const std::string& front_addr,
            const std::string& broker_id,
            const std::string& user_id,
            const std::string& password);

    void stop();

private:
    SharedMemoryManager shm_;
    std::unique_ptr<CtpMdSpi> md_spi_;
    std::atomic<bool> running_{false};
    std::thread heartbeat_thread_;

    void heartbeat_loop();
};

} // namespace MicroTrader
