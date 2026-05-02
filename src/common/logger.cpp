#include "logger.h"
#include <spdlog/spdlog.h>
#include <spdlog/async.h>
#include <spdlog/sinks/daily_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <filesystem>
#include <memory>

namespace MicroTrader {

void init_logger(const std::string& name,
                 const std::string& log_dir,
                 const std::string& log_level) {
    try {
        // Ensure log directory exists
        std::filesystem::create_directories(log_dir);

        // Get log level
        auto level = spdlog::level::info;
        if (log_level == "trace") level = spdlog::level::trace;
        else if (log_level == "debug") level = spdlog::level::debug;
        else if (log_level == "warn")  level = spdlog::level::warn;
        else if (log_level == "error") level = spdlog::level::err;
        else if (log_level == "critical") level = spdlog::level::critical;

        // Create sinks
        auto daily_sink = std::make_shared<spdlog::sinks::daily_file_sink_mt>(
            log_dir + "/" + name + ".log", 0, 0, false, 5);

        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

        // Configure thread pool for async logging
        spdlog::init_thread_pool(8192, 1);

        // Create async logger
        auto logger = std::make_shared<spdlog::async_logger>(
            name,
            spdlog::sinks_init_list{daily_sink, console_sink},
            spdlog::thread_pool(),
            spdlog::async_overflow_policy::block
        );

        logger->set_level(level);
        logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%n] [%^%l%$] %v");
        logger->flush_on(spdlog::level::info);

        spdlog::register_logger(logger);
        spdlog::set_default_logger(logger);

    } catch (const std::exception& e) {
        // Fallback: use basic console logger
        spdlog::set_level(spdlog::level::info);
        spdlog::set_pattern("[%H:%M:%S.%e] [%n] [%^%l%$] %v");
        spdlog::error("Failed to initialize file logger: {}", e.what());
    }
}

void shutdown_logger() {
    spdlog::shutdown();
}

} // namespace MicroTrader
