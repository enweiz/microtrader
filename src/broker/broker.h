#pragma once

#include "../common/types.h"
#include <string>
#include <vector>
#include <memory>

namespace MicroTrader {

// ============================================================
// BrokerService - Base class for broker services
// (kungfu wingchun broker pattern)
// ============================================================

/// Broker connection state
enum class BrokerState : uint8_t {
    Unknown     = 0,
    Connecting  = 1,
    Connected   = 2,
    Ready       = 3,
    Disconnected = 4,
    Error       = 5,
};

/// Base class for broker services
class BrokerService {
public:
    virtual ~BrokerService() = default;

    /// Initialize and connect to the broker
    virtual bool init() = 0;

    /// Shutdown and disconnect
    virtual void shutdown() = 0;

    /// Get current connection state
    virtual BrokerState get_state() const = 0;

    /// Get broker name (e.g., "ctp", "sim")
    virtual const std::string& name() const = 0;

    /// Check if ready to accept orders / send data
    bool is_ready() const { return get_state() == BrokerState::Ready; }
};

using BrokerServicePtr = std::shared_ptr<BrokerService>;

// ============================================================
// MarketDataProvider - Abstract interface for market data
// ============================================================

class MarketDataProvider : public BrokerService {
public:
    ~MarketDataProvider() override = default;

    /// Subscribe to specific instruments
    /// @param instruments List of instrument IDs (e.g., ["000001", "600000"])
    /// @param exchange_id Exchange ID (e.g., "SSE", "SZSE", "SHFE")
    /// @return true if subscription was sent successfully
    virtual bool subscribe(const std::vector<std::string>& instruments,
                           const std::string& exchange_id = "") = 0;

    /// Subscribe to all available instruments from this source
    virtual bool subscribe_all() = 0;

    /// Unsubscribe from instruments
    virtual bool unsubscribe(const std::vector<std::string>& instruments) = 0;

    /// Check if an instrument is available from this provider
    virtual bool has_instrument(const std::string& instrument_id) const = 0;

    /// Get instrument metadata
    virtual InstrumentInfo get_instrument(const std::string& instrument_id) const = 0;

    /// Update cached instrument info (called on instrument query response)
    virtual void update_instrument(const InstrumentInfo& info) = 0;
};

using MarketDataProviderPtr = std::shared_ptr<MarketDataProvider>;

// ============================================================
// TraderProvider - Abstract interface for order execution
// ============================================================

class TraderProvider : public BrokerService {
public:
    ~TraderProvider() override = default;

    /// Send an order to the broker
    /// @param req The order request
    /// @param account_id Account to trade under
    /// @return order_id on success, 0 on failure
    virtual uint64_t insert_order(const OrderRequest& req,
                                   const std::string& account_id) = 0;

    /// Cancel an order
    /// @param order_id The order to cancel
    /// @param account_id Account the order belongs to
    /// @return 0 on success, negative on failure
    virtual int cancel_order(uint64_t order_id,
                              const std::string& account_id) = 0;

    /// Request position sync from broker
    /// @param account_id Account to query
    virtual bool req_positions(const std::string& account_id) = 0;

    /// Request account info sync from broker
    /// @param account_id Account to query
    virtual bool req_account_info(const std::string& account_id) = 0;

    /// Get account type supported by this broker
    virtual LedgerCategory get_account_type() const = 0;

    /// Check if self-trade detection is needed
    virtual bool needs_self_trade_detection() const { return false; }

    // ---- Callback registration ----
    using OrderCallback = std::function<void(const OrderResponse&)>;
    using TradeCallback = std::function<void(const TradeRecord&)>;
    using PositionCallback = std::function<void(const Position&)>;
    using AccountCallback = std::function<void(const AccountInfo&)>;
    using StateCallback = std::function<void(BrokerState)>;

    virtual void on_order(OrderCallback cb) = 0;
    virtual void on_trade(TradeCallback cb) = 0;
    virtual void on_position(PositionCallback cb) = 0;
    virtual void on_account(AccountCallback cb) = 0;
    virtual void on_state_change(StateCallback cb) = 0;
};

using TraderProviderPtr = std::shared_ptr<TraderProvider>;

} // namespace MicroTrader
