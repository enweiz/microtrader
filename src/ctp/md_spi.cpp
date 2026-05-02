#include "md_spi.h"
#include "ctp_loader.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <cstring>
#include <algorithm>

namespace MicroTrader {

CtpMdSpi::CtpMdSpi(SharedMemoryManager& shm) : shm_(shm) {}

bool CtpMdSpi::init(const std::string& front_addr,
                     const std::string& broker_id,
                     const std::string& investor_id,
                     const std::string& password) {
    front_addr_ = front_addr;
    broker_id_ = broker_id;
    investor_id_ = investor_id;
    password_ = password;

    // Create market data API (dynamically loaded from DLL)
    api_ = CtpLoader::instance().createMdApi("./flow/md/");
    if (!api_) {
        LOG_ERROR("Failed to create CTP Market Data API");
        return false;
    }

    // Register SPI
    api_->RegisterSpi(this);

    // Register front
    api_->RegisterFront(const_cast<char*>(front_addr_.c_str()));

    // Initialize
    api_->Init();

    LOG_INFO("CTP MdSpi initialized, connecting to {}", front_addr_);
    return true;
}

bool CtpMdSpi::subscribe_instruments(const std::vector<std::string>& instruments) {
    if (!is_logged_in_) {
        LOG_ERROR("Cannot subscribe: not logged in");
        return false;
    }

    // Setup MdDataView from shared memory
    shm_.setup_md_view(md_view_);

    // Build instrument ID list
    size_t total_len = 0;
    for (const auto& inst : instruments) {
        total_len += inst.size() + 1; // +1 for ';' or null
    }

    std::string inst_list;
    inst_list.reserve(total_len);
    for (size_t i = 0; i < instruments.size() && i < MAX_INSTRUMENTS; i++) {
        if (i > 0) inst_list += ";";
        inst_list += instruments[i];

        // Register symbol → index
        symbol_to_index_[instruments[i]] = static_cast<int>(i);

        // Write instrument ID to SHM
        char* id_ptr = md_view_.instrument_ids + i * MAX_INSTRUMENT_ID_LEN;
        std::memset(id_ptr, 0, MAX_INSTRUMENT_ID_LEN);
        std::strncpy(id_ptr, instruments[i].c_str(), MAX_INSTRUMENT_ID_LEN - 1);
    }

    // Update instrument count in SHM
    *md_view_.instrument_count = static_cast<int>(instruments.size());

    // Build char* array for CTP API
    std::vector<char*> inst_ptrs;
    for (auto& inst : instruments) {
        inst_ptrs.push_back(const_cast<char*>(inst.c_str()));
    }

    // Subscribe
    int ret = api_->SubscribeMarketData(
        inst_ptrs.data(),
        static_cast<int>(instruments.size())
    );

    LOG_INFO("Subscribed to {} instruments", instruments.size());
    return ret == 0;
}

void CtpMdSpi::OnFrontConnected() {
    LOG_INFO("CTP MD front connected");

    // Login
    CThostFtdcReqUserLoginField login_req = {};
    std::strncpy(login_req.BrokerID, broker_id_.c_str(), sizeof(login_req.BrokerID) - 1);
    std::strncpy(login_req.UserID, investor_id_.c_str(), sizeof(login_req.UserID) - 1);
    std::strncpy(login_req.Password, password_.c_str(), sizeof(login_req.Password) - 1);

    int ret = api_->ReqUserLogin(&login_req, ++request_id_);
    LOG_INFO("Login request sent, ret={}", ret);
}

void CtpMdSpi::OnFrontDisconnected(int nReason) {
    LOG_WARN("CTP MD front disconnected, reason={}", nReason);
    is_connected_ = false;
    is_logged_in_ = false;
}

void CtpMdSpi::OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin,
                               CThostFtdcRspInfoField* pRspInfo,
                               int nRequestID, bool bIsLast) {
    if (pRspInfo && pRspInfo->ErrorID != 0) {
        LOG_ERROR("MD login failed: [{}/{}] {}",
                  pRspInfo->ErrorID, pRspInfo->ErrorMsg, nRequestID);
        return;
    }

    is_logged_in_ = true;
    is_connected_ = true;
    LOG_INFO("CTP MD login successful. Trading day: {}",
             pRspUserLogin ? pRspUserLogin->TradingDay : "unknown");
}

void CtpMdSpi::OnRspError(CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast) {
    if (pRspInfo) {
        LOG_ERROR("MD RspError: [{}/{}] {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg, nRequestID);
    }
}

void CtpMdSpi::OnRspSubMarketData(CThostFtdcSpecificInstrumentField* pSpecificInstrument,
                                   CThostFtdcRspInfoField* pRspInfo,
                                   int nRequestID, bool bIsLast) {
    if (pRspInfo && pRspInfo->ErrorID != 0) {
        LOG_ERROR("Subscribe market data failed: [{}/{}] {} {}",
                  pRspInfo->ErrorID, pRspInfo->ErrorMsg,
                  pSpecificInstrument ? pSpecificInstrument->InstrumentID : "",
                  nRequestID);
    } else if (pSpecificInstrument && bIsLast) {
        LOG_INFO("Market data subscribed: {}", pSpecificInstrument->InstrumentID);
    }
}

void CtpMdSpi::OnRtnDepthMarketData(CThostFtdcDepthMarketDataField* pDepthMarketData) {
    if (!pDepthMarketData || !is_logged_in_) return;

    // Look up instrument index
    std::string symbol(pDepthMarketData->InstrumentID);
    auto it = symbol_to_index_.find(symbol);
    if (it == symbol_to_index_.end()) {
        // Auto-register new symbol if space available
        if (*md_view_.instrument_count < static_cast<int>(MAX_INSTRUMENTS)) {
            int idx = (*md_view_.instrument_count)++;
            symbol_to_index_[symbol] = idx;
            char* id_ptr = md_view_.instrument_ids + idx * MAX_INSTRUMENT_ID_LEN;
            std::memset(id_ptr, 0, MAX_INSTRUMENT_ID_LEN);
            std::strncpy(id_ptr, symbol.c_str(), MAX_INSTRUMENT_ID_LEN - 1);
            it = symbol_to_index_.find(symbol);
        } else {
            return;
        }
    }

    int idx = it->second;

    // Write to SoA layout
    md_view_.last_price[idx]    = pDepthMarketData->LastPrice;
    md_view_.open_price[idx]    = pDepthMarketData->OpenPrice;
    md_view_.highest_price[idx] = pDepthMarketData->HighestPrice;
    md_view_.lowest_price[idx]  = pDepthMarketData->LowestPrice;
    md_view_.close_price[idx]   = pDepthMarketData->ClosePrice;
    md_view_.upper_limit[idx]   = pDepthMarketData->UpperLimitPrice;
    md_view_.lower_limit[idx]   = pDepthMarketData->LowerLimitPrice;
    md_view_.volume[idx]        = pDepthMarketData->Volume;
    md_view_.turnover[idx]      = pDepthMarketData->Turnover;
    md_view_.open_interest[idx] = pDepthMarketData->OpenInterest;
    md_view_.update_time_us[idx] = now_us();

    // Bid depth
    md_view_.bid_price[0][idx] = pDepthMarketData->BidPrice1;
    md_view_.bid_price[1][idx] = pDepthMarketData->BidPrice2;
    md_view_.bid_price[2][idx] = pDepthMarketData->BidPrice3;
    md_view_.bid_price[3][idx] = pDepthMarketData->BidPrice4;
    md_view_.bid_price[4][idx] = pDepthMarketData->BidPrice5;
    md_view_.bid_volume[0][idx] = pDepthMarketData->BidVolume1;
    md_view_.bid_volume[1][idx] = pDepthMarketData->BidVolume2;
    md_view_.bid_volume[2][idx] = pDepthMarketData->BidVolume3;
    md_view_.bid_volume[3][idx] = pDepthMarketData->BidVolume4;
    md_view_.bid_volume[4][idx] = pDepthMarketData->BidVolume5;

    // Ask depth
    md_view_.ask_price[0][idx] = pDepthMarketData->AskPrice1;
    md_view_.ask_price[1][idx] = pDepthMarketData->AskPrice2;
    md_view_.ask_price[2][idx] = pDepthMarketData->AskPrice3;
    md_view_.ask_price[3][idx] = pDepthMarketData->AskPrice4;
    md_view_.ask_price[4][idx] = pDepthMarketData->AskPrice5;
    md_view_.ask_volume[0][idx] = pDepthMarketData->AskVolume1;
    md_view_.ask_volume[1][idx] = pDepthMarketData->AskVolume2;
    md_view_.ask_volume[2][idx] = pDepthMarketData->AskVolume3;
    md_view_.ask_volume[3][idx] = pDepthMarketData->AskVolume4;
    md_view_.ask_volume[4][idx] = pDepthMarketData->AskVolume5;

    // Push quote event to ring buffer
    push_quote_event(static_cast<uint16_t>(idx), 1); // flag=1: depth update
}

void CtpMdSpi::push_quote_event(uint16_t inst_index, uint16_t flags) {
    QuoteEvent event;
    event.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_QUOTE);
    event.hdr.source      = 1;  // MDSrv
    event.hdr.dest        = 0;  // broadcast
    event.hdr.gen_time_ns = now_ns();
    event.instrument_index = inst_index;
    event.flags = flags;

    // Get ring buffer from SHM
    char* ring_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_MD_RING));
    if (!ring_base) return;

    auto* ring = reinterpret_cast<LockFreeRingBuffer<QuoteEvent, RING_BUFFER_SIZE>*>(ring_base);
    ring->push(event);
}

int CtpMdSpi::get_instrument_index(const std::string& symbol) const {
    auto it = symbol_to_index_.find(symbol);
    return (it != symbol_to_index_.end()) ? it->second : -1;
}

} // namespace MicroTrader
