#pragma once

#include "../common/shared_memory.h"
#include "../ctp/td_spi.h"
#include <atomic>
#include <thread>

namespace MicroTrader {

class TdService {
public:
    TdService();
    ~TdService();

    int run(const std::string& front_addr,
            const std::string& broker_id,
            const std::string& user_id,
            const std::string& password);

    void stop();

private:
    SharedMemoryManager shm_;
    std::unique_ptr<CtpTraderSpi> td_spi_;
    std::atomic<bool> running_{false};
    std::thread order_thread_;
    std::thread heartbeat_thread_;

    void order_processing_loop();
    void heartbeat_loop();
};

} // namespace MicroTrader
