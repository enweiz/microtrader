#pragma once

#include "../../tts/ThostFtdcMdApi.h"
#include "../common/shared_memory.h"
#include "../common/lock_free_ring_buffer.h"
#include "../common/types.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace MicroTrader {

// ============================================================
// CtpMdSpi - Market Data SPI implementation
//
// Connects to CTP market data front, subscribes to instruments,
// and writes tick data directly into shared memory SoA layout.
// ============================================================
class CtpMdSpi : public CThostFtdcMdSpi {
public:
    CtpMdSpi(SharedMemoryManager& shm);
    ~CtpMdSpi() = default;

    // Initialize and login
    bool init(const std::string& front_addr,
              const std::string& broker_id,
              const std::string& investor_id,
              const std::string& password);

    // Subscribe to instruments
    bool subscribe_instruments(const std::vector<std::string>& instruments);

    // Get the CTP API instance
    CThostFtdcMdApi* api() { return api_; }

    // CTP callback overrides
    void OnFrontConnected() override;
    void OnFrontDisconnected(int nReason) override;
    void OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin,
                        CThostFtdcRspInfoField* pRspInfo,
                        int nRequestID, bool bIsLast) override;
    void OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) override;
    void OnRspSubMarketData(CThostFtdcSpecificInstrumentField* pSpecificInstrument,
                            CThostFtdcRspInfoField* pRspInfo,
                            int nRequestID, bool bIsLast) override;
    void OnRtnDepthMarketData(CThostFtdcDepthMarketDataField* pDepthMarketData) override;

    // Status
    bool is_logged_in() const { return is_logged_in_; }
    int instrument_count() const { return static_cast<int>(symbol_to_index_.size()); }

    // Get instrument index by symbol (returns -1 if not found)
    int get_instrument_index(const std::string& symbol) const;

private:
    SharedMemoryManager& shm_;
    CThostFtdcMdApi* api_ = nullptr;
    MdDataView md_view_;

    std::string front_addr_;
    std::string broker_id_;
    std::string investor_id_;
    std::string password_;

    bool is_connected_ = false;
    bool is_logged_in_ = false;
    int request_id_ = 0;

    // Symbol → SoA index mapping
    std::unordered_map<std::string, int> symbol_to_index_;

    // Bridge: push QuoteEvent to ring buffer
    void push_quote_event(uint16_t inst_index, uint16_t flags);
};

} // namespace MicroTrader
