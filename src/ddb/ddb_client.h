#pragma once

#include <string>
#include <functional>
#include <unordered_map>
#include <vector>
#include <atomic>
#include <thread>
#include <memory>

namespace MicroTrader {

// ============================================================
// DDBStreamValue - type-erased value for DolphinDB data
// ============================================================
struct DDBStreamValue {
    enum Type { TYPE_INT, TYPE_LONG, TYPE_DOUBLE, TYPE_STRING, TYPE_TIMESTAMP };
    Type type = TYPE_INT;
    union {
        int     int_val;
        int64_t long_val;
        double  double_val;
    };
    std::string str_val;

    DDBStreamValue() : type(TYPE_INT), int_val(0) {}
};

// Helper constructors
inline DDBStreamValue make_ddb_str(const std::string& s) {
    DDBStreamValue v; v.type = DDBStreamValue::TYPE_STRING; v.str_val = s; return v;
}
inline DDBStreamValue make_ddb_int(int i) {
    DDBStreamValue v; v.type = DDBStreamValue::TYPE_INT; v.int_val = i; return v;
}
inline DDBStreamValue make_ddb_long(int64_t l) {
    DDBStreamValue v; v.type = DDBStreamValue::TYPE_LONG; v.long_val = l; return v;
}
inline DDBStreamValue make_ddb_double(double d) {
    DDBStreamValue v; v.type = DDBStreamValue::TYPE_DOUBLE; v.double_val = d; return v;
}

using DDBRow = std::unordered_map<std::string, DDBStreamValue>;
using DDBRowList = std::vector<DDBRow>;

// ============================================================
// DDBClient - DolphinDB C++ API wrapper (stub for initial build,
// will be replaced with real DolphinDB API integration)
// ============================================================
class DDBClient {
public:
    DDBClient();
    ~DDBClient();

    // Disable copy
    DDBClient(const DDBClient&) = delete;
    DDBClient& operator=(const DDBClient&) = delete;

    // Connect to DolphinDB server
    bool connect(const std::string& host, int port,
                 const std::string& user, const std::string& password);

    // Disconnect
    void disconnect();

    // Subscribe to a stream table
    using StreamCallback = std::function<void(const std::string& table_name,
                                               const DDBRowList& rows)>;
    bool subscribe(const std::string& table_name, StreamCallback callback,
                   int64_t offset = -1);

    // Unsubscribe
    void unsubscribe(const std::string& table_name);

    // Write a row to a stream table
    bool write_stream(const std::string& table_name, const DDBRow& row);

    // Check connection health
    bool is_connected() const { return connected_; }

    // Process pending messages (call in main loop)
    void poll();

private:
    bool connected_ = false;
    std::string host_;
    int port_ = 0;
    std::string user_;
    std::string password_;

    // Stub: simple message queue for testing
    struct SubEntry {
        StreamCallback callback;
        std::vector<DDBRowList> pending;
    };
    std::unordered_map<std::string, SubEntry> subscriptions_;

    // Background polling thread
    std::atomic<bool> running_{false};
    std::unique_ptr<std::thread> poll_thread_;
    void poll_thread_func();
};

} // namespace MicroTrader
