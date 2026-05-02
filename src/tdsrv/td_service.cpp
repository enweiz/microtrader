#include "td_service.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <chrono>

namespace MicroTrader {

TdService::TdService() = default;

TdService::~TdService() {
    stop();
}

int TdService::run(const std::string& front_addr,
                    const std::string& broker_id,
                    const std::string& user_id,
                    const std::string& password) {
    init_logger("TDSrv");
    LOG_INFO("=== MicroTrader Trading Service starting ===");

    // Open existing shared memory
    if (!shm_.open_all_regions()) {
        LOG_ERROR("Failed to open shared memory");
        return 1;
    }

    // Create and initialize CTP Trader SPI
    td_spi_ = std::make_unique<CtpTraderSpi>(shm_);
    if (!td_spi_->init(front_addr, broker_id, user_id, password)) {
        LOG_ERROR("Failed to initialize CTP TD API");
        return 1;
    }

    // Wait for login
    LOG_INFO("Waiting for CTP TD login...");
    int retry = 0;
    while (!td_spi_->is_logged_in() && retry < 60) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        retry++;
    }

    if (!td_spi_->is_logged_in()) {
        LOG_ERROR("CTP TD login timeout");
        return 1;
    }

    // Start threads
    running_ = true;
    order_thread_ = std::thread(&TdService::order_processing_loop, this);
    heartbeat_thread_ = std::thread(&TdService::heartbeat_loop, this);

    // Block on API event loop
    LOG_INFO("TDSrv entering API event loop");
    if (td_spi_->api()) {
        td_spi_->api()->Join();
    }

    LOG_INFO("TDSrv shutting down");
    return 0;
}

void TdService::stop() {
    running_ = false;
    if (order_thread_.joinable()) order_thread_.join();
    if (heartbeat_thread_.joinable()) heartbeat_thread_.join();
    shutdown_logger();
}

void TdService::order_processing_loop() {
    LOG_INFO("TDSrv order processing thread started");
    while (running_) {
        if (td_spi_) {
            td_spi_->process_orders();
        }
        sleep_us(1000); // 1ms polling interval
    }
}

void TdService::heartbeat_loop() {
    LOG_INFO("TDSrv heartbeat thread started");
    while (running_) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        // TODO: Write heartbeat to DolphinDB
    }
}

} // namespace MicroTrader
