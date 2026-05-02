#pragma once

#include <string>
#include <cstdint>

namespace MicroTrader {

// ============================================================
// Time utility functions for trading system
// ============================================================

// Get current time in nanoseconds (using QueryPerformanceCounter)
int64_t now_ns();

// Get current time in microseconds
int64_t now_us();

// Get current time in milliseconds
int64_t now_ms();

// Format timestamp as "YYYY-MM-DD HH:MM:SS"
std::string time_to_string(int64_t timestamp_ns = 0);

// Format current date as "YYYYMMDD"
std::string trading_date();

// Format current time as "HHMMSSmmm" (for trade time matching)
int current_trade_time();

// Sleep for specified microseconds (busy-wait for <1ms, Sleep for >=1ms)
void sleep_us(int64_t us);

// Initialise high-resolution timer
void init_timer();

} // namespace MicroTrader
