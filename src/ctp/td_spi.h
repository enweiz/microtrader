#pragma once

#include "../../tts/ThostFtdcTraderApi.h"
#include "../common/shared_memory.h"
#include "../common/lock_free_ring_buffer.h"
#include "../common/types.h"
#include <string>
#include <atomic>
#include <unordered_map>

namespace MicroTrader {

// ============================================================
// CtpTraderSpi - Trading SPI implementation
//
// Connects to CTP trading front, processes order requests from
// shared memory ring buffer, and writes execution reports back.
// ============================================================
class CtpTraderSpi : public CThostFtdcTraderSpi {
public:
    CtpTraderSpi(SharedMemoryManager& shm);
    ~CtpTraderSpi() = default;

    // Initialize and login
    bool init(const std::string& front_addr,
              const std::string& broker_id,
              const std::string& investor_id,
              const std::string& password);

    // Process pending order requests (call in main loop)
    void process_orders();

    // Query positions and account
    void query_positions();
    void query_account();

    // Get the API instance
    CThostFtdcTraderApi* api() { return api_; }

    // CTP callback overrides
    void OnFrontConnected() override;
    void OnFrontDisconnected(int nReason) override;
    void OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin,
                        CThostFtdcRspInfoField* pRspInfo,
                        int nRequestID, bool bIsLast) override;
    void OnRspOrderInsert(CThostFtdcInputOrderField* pInputOrder,
                          CThostFtdcRspInfoField* pRspInfo,
                          int nRequestID, bool bIsLast) override;
    void OnRtnOrder(CThostFtdcOrderField* pOrder) override;
    void OnRtnTrade(CThostFtdcTradeField* pTrade) override;
    void OnRspOrderAction(CThostFtdcInputOrderActionField* pInputOrderAction,
                           CThostFtdcRspInfoField* pRspInfo,
                           int nRequestID, bool bIsLast) override;
    void OnRspQryInvestorPosition(CThostFtdcInvestorPositionField* pInvestorPosition,
                                   CThostFtdcRspInfoField* pRspInfo,
                                   int nRequestID, bool bIsLast) override;
    void OnRspQryTradingAccount(CThostFtdcTradingAccountField* pTradingAccount,
                                 CThostFtdcRspInfoField* pRspInfo,
                                 int nRequestID, bool bIsLast) override;
    void OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;

    // Status
    bool is_logged_in() const { return is_logged_in_; }
    int front_id() const { return front_id_; }
    int session_id() const { return session_id_; }

private:
    SharedMemoryManager& shm_;
    CThostFtdcTraderApi* api_ = nullptr;

    std::string front_addr_;
    std::string broker_id_;
    std::string investor_id_;
    std::string password_;

    bool is_connected_ = false;
    bool is_logged_in_ = false;
    bool settlement_confirmed_ = false;

    int front_id_ = 0;
    int session_id_ = 0;
    int request_id_ = 0;
    std::atomic<int> order_ref_{1};

    // Order ID → Strategy tracking
    struct OrderTrack {
        uint64_t strategy_order_id;
        std::string instrument;
    };
    std::unordered_map<int, OrderTrack> order_track_;

    // Write response to ring buffer
    void push_order_response(const OrderResponse& resp);

    // Build next order ref string
    std::string next_order_ref_str();

    // Build next unique order ID
    uint64_t next_order_id() {
        return (static_cast<uint64_t>(session_id_) << 48) |
               (static_cast<uint64_t>(front_id_) << 32) |
               static_cast<uint64_t>(order_ref_.fetch_add(1));
    }

    // Check if instrument is in SHM registry
    int get_instrument_index(const std::string& symbol) const;
};

} // namespace MicroTrader
