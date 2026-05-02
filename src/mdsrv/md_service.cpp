#include "md_service.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include "../common/config_manager.h"
#include <chrono>

namespace MicroTrader {

MdService::MdService() = default;

MdService::~MdService() {
    stop();
}

int MdService::run(const std::string& front_addr,
                    const std::string& broker_id,
                    const std::string& user_id,
                    const std::string& password) {
    init_logger("MDSrv");
    LOG_INFO("=== MicroTrader MarketData Service starting ===");

    // Open existing shared memory (created by Manager)
    if (!shm_.open_all_regions()) {
        LOG_ERROR("Failed to open shared memory");
        return 1;
    }

    // Setup SoA view
    MdDataView view;
    if (!shm_.setup_md_view(view)) {
        LOG_ERROR("Failed to setup MD view");
        return 1;
    }

    // Create and initialize CTP MD SPI
    md_spi_ = std::make_unique<CtpMdSpi>(shm_);
    if (!md_spi_->init(front_addr, broker_id, user_id, password)) {
        LOG_ERROR("Failed to initialize CTP MD API");
        return 1;
    }

    // Wait for login
    LOG_INFO("Waiting for CTP MD login...");
    int retry = 0;
    while (!md_spi_->is_logged_in() && retry < 60) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        retry++;
    }

    if (!md_spi_->is_logged_in()) {
        LOG_ERROR("CTP MD login timeout");
        return 1;
    }

    // Load instruments from config
    ConfigManager cfg;
    std::string db_path = "config/system_config.db";

    // Read instruments from SQLite
    SqliteDB db;
    std::vector<std::string> instruments;
    if (db.open(db_path)) {
        auto stmt = db.prepare("SELECT instrument_id FROM instruments");
        while (stmt.step()) {
            instruments.push_back(stmt.col_text(0));
        }
    }

    // Fallback: read from SHM instrument list (if Manager populated it)
    if (instruments.empty() && *view.instrument_count > 0) {
        for (int i = 0; i < *view.instrument_count && i < static_cast<int>(MAX_INSTRUMENTS); i++) {
            char* id_ptr = view.instrument_ids + i * MAX_INSTRUMENT_ID_LEN;
            instruments.push_back(std::string(id_ptr));
        }
    }

    // Subscribe to instruments
    if (!instruments.empty()) {
        md_spi_->subscribe_instruments(instruments);
    } else {
        LOG_INFO("No instruments configured, waiting for subscriptions...");
    }

    // Start heartbeat thread
    running_ = true;
    heartbeat_thread_ = std::thread(&MdService::heartbeat_loop, this);

    // Block on API event loop
    LOG_INFO("MDSrv entering API event loop");
    if (md_spi_->api()) {
        md_spi_->api()->Join();
    }

    LOG_INFO("MDSrv shutting down");
    return 0;
}

void MdService::stop() {
    running_ = false;
    if (heartbeat_thread_.joinable()) {
        heartbeat_thread_.join();
    }
    shutdown_logger();
}

void MdService::heartbeat_loop() {
    LOG_INFO("MDSrv heartbeat thread started");
    while (running_) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        // TODO: Write heartbeat to DolphinDB service_status stream table
    }
}

} // namespace MicroTrader
