#include "ddb_client.h"
#include "logger.h"
#include "time_utils.h"
#include <chrono>

namespace MicroTrader {

DDBClient::DDBClient() = default;

DDBClient::~DDBClient() {
    disconnect();
}

bool DDBClient::connect(const std::string& host, int port,
                         const std::string& user, const std::string& password) {
    host_ = host;
    port_ = port;
    user_ = user;
    password_ = password;

    // Stub: simulate successful connection
    LOG_INFO("DolphinDB client stub: connecting to {}:{} as {}", host, port, user);
    connected_ = true;

    // Start polling thread
    running_ = true;
    poll_thread_ = std::make_unique<std::thread>(&DDBClient::poll_thread_func, this);

    LOG_INFO("DolphinDB client connected (stub mode)");
    return true;
}

void DDBClient::disconnect() {
    if (!connected_) return;

    running_ = false;
    if (poll_thread_ && poll_thread_->joinable()) {
        poll_thread_->join();
    }
    poll_thread_.reset();

    connected_ = false;
    subscriptions_.clear();
    LOG_INFO("DolphinDB client disconnected");
}

bool DDBClient::subscribe(const std::string& table_name, StreamCallback callback,
                           int64_t offset) {
    if (!connected_) {
        LOG_ERROR("Cannot subscribe: not connected");
        return false;
    }

    SubEntry entry;
    entry.callback = callback;
    subscriptions_[table_name] = entry;
    LOG_INFO("Subscribed to stream table '{}'", table_name);
    return true;
}

void DDBClient::unsubscribe(const std::string& table_name) {
    subscriptions_.erase(table_name);
    LOG_INFO("Unsubscribed from stream table '{}'", table_name);
}

bool DDBClient::write_stream(const std::string& table_name, const DDBRow& row) {
    if (!connected_) {
        LOG_ERROR("Cannot write stream: not connected");
        return false;
    }

    // Stub: log the write
    std::string fields;
    for (const auto& [key, val] : row) {
        if (!fields.empty()) fields += ", ";
        fields += key + "=";
        switch (val.type) {
            case DDBStreamValue::TYPE_INT:     fields += std::to_string(val.int_val); break;
            case DDBStreamValue::TYPE_LONG:    fields += std::to_string(val.long_val); break;
            case DDBStreamValue::TYPE_DOUBLE:  fields += std::to_string(val.double_val); break;
            case DDBStreamValue::TYPE_STRING:  fields += val.str_val; break;
            default: fields += "?"; break;
        }
    }
    LOG_DEBUG("DDB write to '{}': {{{}}}", table_name, fields);

    // Push to any local subscribers for stub testing
    auto it = subscriptions_.find(table_name);
    if (it != subscriptions_.end() && it->second.callback) {
        DDBRowList rows;
        rows.push_back(row);
        it->second.pending.push_back(rows);
    }

    return true;
}

void DDBClient::poll() {
    // Process pending messages from all subscriptions
    for (auto& [name, entry] : subscriptions_) {
        while (!entry.pending.empty()) {
            DDBRowList rows = std::move(entry.pending.front());
            entry.pending.erase(entry.pending.begin());
            if (entry.callback) {
                entry.callback(name, rows);
            }
        }
    }
}

void DDBClient::poll_thread_func() {
    LOG_INFO("DDB poll thread started");
    while (running_) {
        poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    LOG_INFO("DDB poll thread stopped");
}

} // namespace MicroTrader
