#include "time_utils.h"
#include <chrono>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <thread>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

namespace {
    LARGE_INTEGER g_frequency = {0, 0};
    bool g_timer_initialized = false;
}

void init_timer() {
    if (!g_timer_initialized) {
        QueryPerformanceFrequency(&g_frequency);
        g_timer_initialized = true;
    }
}

int64_t now_ns() {
    init_timer();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (counter.QuadPart * 1000000000LL) / g_frequency.QuadPart;
}

int64_t now_us() {
    return now_ns() / 1000;
}

int64_t now_ms() {
    return now_ns() / 1000000;
}

std::string time_to_string(int64_t timestamp_ns) {
    if (timestamp_ns == 0) {
        timestamp_ns = now_ns();
    }

    auto ns = timestamp_ns;
    auto sec = ns / 1000000000LL;
    auto nsec = ns % 1000000000LL;

    // Convert to time_t for localtime
    auto tt = static_cast<time_t>(sec);
    std::tm tm_buf;
    localtime_s(&tm_buf, &tt);

    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
        << "." << std::setw(9) << std::setfill('0') << nsec;
    return oss.str();
}

std::string trading_date() {
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf;
    localtime_s(&tm_buf, &tt);

    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y%m%d");
    return oss.str();
}

int current_trade_time() {
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf;
    localtime_s(&tm_buf, &tt);
    return tm_buf.tm_hour * 10000 + tm_buf.tm_min * 100 + tm_buf.tm_sec;
}

void sleep_us(int64_t us) {
    if (us <= 0) return;

    if (us < 1000) {
        // Busy-wait for sub-millisecond
        auto start = now_ns();
        auto target_ns = us * 1000;
        while (now_ns() - start < target_ns) {
            YieldProcessor(); // _mm_pause equivalent
        }
    } else {
        std::this_thread::sleep_for(std::chrono::microseconds(us));
    }
}

} // namespace MicroTrader
