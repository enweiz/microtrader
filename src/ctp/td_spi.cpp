#include "td_spi.h"
#include "ctp_loader.h"
#include "../common/logger.h"
#include "../common/time_utils.h"
#include <cstring>
#include <cstdio>

namespace MicroTrader {

CtpTraderSpi::CtpTraderSpi(SharedMemoryManager& shm) : shm_(shm) {}

bool CtpTraderSpi::init(const std::string& front_addr,
                         const std::string& broker_id,
                         const std::string& investor_id,
                         const std::string& password) {
    front_addr_ = front_addr;
    broker_id_ = broker_id;
    investor_id_ = investor_id;
    password_ = password;

    // Create trading API (dynamically loaded from DLL)
    api_ = CtpLoader::instance().createTraderApi("./flow/td/");
    if (!api_) {
        LOG_ERROR("Failed to create CTP Trading API");
        return false;
    }

    // Register SPI
    api_->RegisterSpi(this);

    // Subscribe private topics
    api_->SubscribePrivateTopic(THOST_TERT_QUICK);
    api_->SubscribePublicTopic(THOST_TERT_QUICK);

    // Register front
    api_->RegisterFront(const_cast<char*>(front_addr_.c_str()));

    // Initialize
    api_->Init();

    LOG_INFO("CTP TraderSpi initialized, connecting to {}", front_addr_);
    return true;
}

void CtpTraderSpi::process_orders() {
    if (!is_logged_in_ || !settlement_confirmed_) return;

    // Access order request ring buffer
    char* req_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_TD_REQ));
    if (!req_base) return;

    auto* req_ring = reinterpret_cast<LockFreeRingBuffer<OrderRequest, RING_BUFFER_SIZE>*>(req_base);

    OrderRequest req;
    while (req_ring->pop(req)) {
        // Build CTP order field
        CThostFtdcInputOrderField order = {};
        std::strncpy(order.BrokerID, broker_id_.c_str(), sizeof(order.BrokerID) - 1);
        std::strncpy(order.InvestorID, investor_id_.c_str(), sizeof(order.InvestorID) - 1);

        // Get instrument ID from SHM
        std::string inst_id;
        char* md_base = static_cast<char*>(shm_.get_region_ptr(
            SharedMemoryManager::REGION_MD_DATA));
        if (md_base && req.instrument_index < MAX_INSTRUMENTS) {
            char* id_ptr = md_base + ShmLayout::OFFSET_INSTRUMENT_IDS
                           + req.instrument_index * MAX_INSTRUMENT_ID_LEN;
            inst_id = std::string(id_ptr, ::strnlen(id_ptr, MAX_INSTRUMENT_ID_LEN));
        }
        std::strncpy(order.InstrumentID, inst_id.c_str(), sizeof(order.InstrumentID) - 1);

        // Direction
        order.Direction = (req.side == Side::Buy) ? THOST_FTDC_D_Buy : THOST_FTDC_D_Sell;

        // Offset
        switch (req.offset) {
            case Offset::Open:          order.CombOffsetFlag[0] = THOST_FTDC_OF_Open; break;
            case Offset::Close:         order.CombOffsetFlag[0] = THOST_FTDC_OF_Close; break;
            case Offset::CloseToday:    order.CombOffsetFlag[0] = THOST_FTDC_OF_CloseToday; break;
            case Offset::CloseYesterday: order.CombOffsetFlag[0] = THOST_FTDC_OF_CloseYesterday; break;
            default:                    order.CombOffsetFlag[0] = THOST_FTDC_OF_Open; break;
        }

        // Price type
        order.OrderPriceType = (req.price_type == PriceType::Any)
            ? THOST_FTDC_OPT_AnyPrice : THOST_FTDC_OPT_LimitPrice;
        order.LimitPrice = req.price;

        // Volume
        order.VolumeTotalOriginal = req.volume;

        // Hedge flag
        order.CombHedgeFlag[0] = THOST_FTDC_HF_Speculation;

        // Time condition
        order.TimeCondition = THOST_FTDC_TC_GFD; // Good for day
        order.VolumeCondition = THOST_FTDC_VC_AV; // Any volume
        order.MinVolume = 1;
        order.ContingentCondition = THOST_FTDC_CC_Immediately;
        order.ForceCloseReason = THOST_FTDC_FCC_NotForceClose;
        order.IsAutoSuspend = 0;
        order.UserForceClose = 0;

        // Order ref
        std::string ord_ref = next_order_ref_str();
        std::strncpy(order.OrderRef, ord_ref.c_str(), sizeof(order.OrderRef) - 1);

        // Send order
        int ret = api_->ReqOrderInsert(&order, ++request_id_);

        // Track order
        int ord_ref_int = order_ref_.load() - 1;
        OrderTrack track;
        track.strategy_order_id = req.order_id;
        track.instrument = inst_id;
        order_track_[ord_ref_int] = track;

        LOG_INFO("Order request: {} {} {} {}@{:.4f} vol={} ref={} ret={}",
                 inst_id,
                 req.side == Side::Buy ? "BUY" : "SELL",
                 req.offset == Offset::Open ? "Open" : "Close",
                 req.price_type == PriceType::Any ? "Any" : "Limit",
                 req.price, req.volume, ord_ref, ret);

        // If failed, push response immediately
        if (ret != 0) {
            OrderResponse resp;
            resp.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_ORDER);
            resp.hdr.source      = 3;
            resp.hdr.dest        = 0;
            resp.hdr.gen_time_ns = now_ns();
            resp.order_id = req.order_id;
            resp.status = OrderStatus::Error;
            resp.filled_price = 0;
            resp.filled_volume = 0;
            resp.volume_left = req.volume;
            std::snprintf(resp.order_sys_id, sizeof(resp.order_sys_id), "ERR_%d", ret);
            resp.order_ref = ord_ref_int;
            resp.front_id = front_id_;
            resp.session_id = session_id_;
            push_order_response(resp);
        }
    }
}

void CtpTraderSpi::query_positions() {
    if (!is_logged_in_) return;
    CThostFtdcQryInvestorPositionField pos = {};
    std::strncpy(pos.BrokerID, broker_id_.c_str(), sizeof(pos.BrokerID) - 1);
    std::strncpy(pos.InvestorID, investor_id_.c_str(), sizeof(pos.InvestorID) - 1);
    api_->ReqQryInvestorPosition(&pos, ++request_id_);
}

void CtpTraderSpi::query_account() {
    if (!is_logged_in_) return;
    CThostFtdcQryTradingAccountField acc = {};
    std::strncpy(acc.BrokerID, broker_id_.c_str(), sizeof(acc.BrokerID) - 1);
    std::strncpy(acc.InvestorID, investor_id_.c_str(), sizeof(acc.InvestorID) - 1);
    api_->ReqQryTradingAccount(&acc, ++request_id_);
}

// ============================================================
// CTP Callback implementations
// ============================================================

void CtpTraderSpi::OnFrontConnected() {
    LOG_INFO("CTP TD front connected");
    is_connected_ = true;

    CThostFtdcReqUserLoginField login_req = {};
    std::strncpy(login_req.BrokerID, broker_id_.c_str(), sizeof(login_req.BrokerID) - 1);
    std::strncpy(login_req.UserID, investor_id_.c_str(), sizeof(login_req.UserID) - 1);
    std::strncpy(login_req.Password, password_.c_str(), sizeof(login_req.Password) - 1);

    api_->ReqUserLogin(&login_req, ++request_id_);
}

void CtpTraderSpi::OnFrontDisconnected(int nReason) {
    LOG_WARN("CTP TD front disconnected, reason={}", nReason);
    is_connected_ = false;
    is_logged_in_ = false;
}

void CtpTraderSpi::OnRspUserLogin(CThostFtdcRspUserLoginField* pRspUserLogin,
                                   CThostFtdcRspInfoField* pRspInfo,
                                   int nRequestID, bool bIsLast) {
    if (pRspInfo && pRspInfo->ErrorID != 0) {
        LOG_ERROR("TD login failed: [{}/{}] {}",
                  pRspInfo->ErrorID, pRspInfo->ErrorMsg, nRequestID);
        return;
    }

    is_logged_in_ = true;
    if (pRspUserLogin) {
        front_id_ = pRspUserLogin->FrontID;
        session_id_ = pRspUserLogin->SessionID;
        LOG_INFO("CTP TD login OK. Trading day={} FrontID={} SessionID={}",
                 pRspUserLogin->TradingDay, front_id_, session_id_);
    }

    // Confirm settlement
    CThostFtdcSettlementInfoConfirmField confirm = {};
    std::strncpy(confirm.BrokerID, broker_id_.c_str(), sizeof(confirm.BrokerID) - 1);
    std::strncpy(confirm.InvestorID, investor_id_.c_str(), sizeof(confirm.InvestorID) - 1);
    api_->ReqSettlementInfoConfirm(&confirm, ++request_id_);
    settlement_confirmed_ = true;

    // Query initial positions
    query_positions();
    query_account();
}

void CtpTraderSpi::OnRspOrderInsert(CThostFtdcInputOrderField* pInputOrder,
                                     CThostFtdcRspInfoField* pRspInfo,
                                     int nRequestID, bool bIsLast) {
    if (!pInputOrder) return;

    LOG_INFO("OnRspOrderInsert: {} {} {}@{:.4f} vol={} status=[{}/{}]",
             pInputOrder->InstrumentID,
             pInputOrder->Direction == THOST_FTDC_D_Buy ? "BUY" : "SELL",
             pInputOrder->CombOffsetFlag[0] == THOST_FTDC_OF_Open ? "Open" : "Close",
             pInputOrder->LimitPrice,
             pInputOrder->VolumeTotalOriginal,
             pRspInfo ? pRspInfo->ErrorID : 0,
             pRspInfo ? pRspInfo->ErrorMsg : "");

    int ord_ref = std::atoi(pInputOrder->OrderRef);
    auto it = order_track_.find(ord_ref);
    if (it == order_track_.end()) return;

    OrderResponse resp;
    resp.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_ORDER);
    resp.hdr.source      = 3;
    resp.hdr.dest        = 0;
    resp.hdr.gen_time_ns = now_ns();
    resp.order_id = it->second.strategy_order_id;
    resp.order_ref = ord_ref;
    resp.front_id = front_id_;
    resp.session_id = session_id_;

    if (pRspInfo && pRspInfo->ErrorID != 0) {
        resp.status = OrderStatus::Error;
        resp.volume_left = pInputOrder->VolumeTotalOriginal;
        std::snprintf(resp.order_sys_id, sizeof(resp.order_sys_id),
                      "ERR_%d", pRspInfo->ErrorID);
    } else {
        resp.status = OrderStatus::Submitted;
        resp.volume_left = pInputOrder->VolumeTotalOriginal;
    }

    push_order_response(resp);
}

void CtpTraderSpi::OnRtnOrder(CThostFtdcOrderField* pOrder) {
    if (!pOrder) return;

    int ord_ref = std::atoi(pOrder->OrderRef);
    auto it = order_track_.find(ord_ref);
    if (it == order_track_.end()) return;

    OrderResponse resp;
    resp.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_ORDER);
    resp.hdr.source      = 3;
    resp.hdr.dest        = 0;
    resp.hdr.gen_time_ns = now_ns();
    resp.order_id = it->second.strategy_order_id;
    resp.order_ref = ord_ref;
    resp.front_id = front_id_;
    resp.session_id = session_id_;
    std::strncpy(resp.order_sys_id, pOrder->OrderSysID, sizeof(resp.order_sys_id) - 1);

    // Map CTP order status
    switch (pOrder->OrderStatus) {
        case THOST_FTDC_OST_NoTradeQueueing:
        case THOST_FTDC_OST_NoTradeNotQueueing:
            resp.status = OrderStatus::Submitted; break;
        case THOST_FTDC_OST_PartTradedQueueing:
        case THOST_FTDC_OST_PartTradedNotQueueing:
            resp.status = OrderStatus::PartialFilled; break;
        case THOST_FTDC_OST_AllTraded:
            resp.status = OrderStatus::Filled; break;
        case THOST_FTDC_OST_Canceled:
            resp.status = OrderStatus::Cancelled; break;
        default:
            resp.status = OrderStatus::Submitted; break;
    }

    resp.volume_left = pOrder->VolumeTotal - pOrder->VolumeTraded;

    push_order_response(resp);
}

void CtpTraderSpi::OnRtnTrade(CThostFtdcTradeField* pTrade) {
    if (!pTrade) return;

    int ord_ref = std::atoi(pTrade->OrderRef);
    auto it = order_track_.find(ord_ref);
    if (it == order_track_.end()) return;

    OrderResponse resp;
    resp.hdr.msg_type    = static_cast<uint32_t>(MsgType::MSG_TRADE);
    resp.hdr.source      = 3;
    resp.hdr.dest        = 0;
    resp.hdr.gen_time_ns = now_ns();
    resp.order_id = it->second.strategy_order_id;
    resp.status = OrderStatus::PartialFilled;
    resp.filled_price = pTrade->Price;
    resp.filled_volume = pTrade->Volume;
    resp.volume_left = 0; // Will be updated by OnRtnOrder
    resp.order_ref = ord_ref;
    resp.front_id = front_id_;
    resp.session_id = session_id_;
    std::strncpy(resp.order_sys_id, pTrade->OrderSysID, sizeof(resp.order_sys_id) - 1);

    push_order_response(resp);

    LOG_INFO("Trade: {} {}@{:.4f} vol={} tradeid={}",
             pTrade->InstrumentID,
             pTrade->Direction == THOST_FTDC_D_Buy ? "BUY" : "SELL",
             pTrade->Price, pTrade->Volume, pTrade->TradeID);
}

void CtpTraderSpi::OnRspOrderAction(CThostFtdcInputOrderActionField* pInputOrderAction,
                                     CThostFtdcRspInfoField* pRspInfo,
                                     int nRequestID, bool bIsLast) {
    LOG_INFO("OnRspOrderAction: [{}] {}", pRspInfo ? pRspInfo->ErrorID : 0,
             pRspInfo ? pRspInfo->ErrorMsg : "");
}

void CtpTraderSpi::OnRspQryInvestorPosition(CThostFtdcInvestorPositionField* pInvestorPosition,
                                             CThostFtdcRspInfoField* pRspInfo,
                                             int nRequestID, bool bIsLast) {
    if (pInvestorPosition) {
        LOG_INFO("Position: {} Long={} Short={} Total={}",
                 pInvestorPosition->InstrumentID,
                 pInvestorPosition->LongFrozen,
                 pInvestorPosition->ShortFrozen,
                 pInvestorPosition->Position);
    }
}

void CtpTraderSpi::OnRspQryTradingAccount(CThostFtdcTradingAccountField* pTradingAccount,
                                           CThostFtdcRspInfoField* pRspInfo,
                                           int nRequestID, bool bIsLast) {
    if (pTradingAccount) {
        LOG_INFO("Account: Balance={:.2f} Available={:.2f} Margin={:.2f} PnL={:.2f}",
                 pTradingAccount->Balance,
                 pTradingAccount->Available,
                 pTradingAccount->CurrMargin,
                 pTradingAccount->CloseProfit + pTradingAccount->PositionProfit);
    }
}

void CtpTraderSpi::OnRspError(CThostFtdcRspInfoField* pRspInfo,
                               int nRequestID, bool bIsLast) {
    if (pRspInfo) {
        LOG_ERROR("TD RspError: [{}/{}] {}",
                  pRspInfo->ErrorID, pRspInfo->ErrorMsg, nRequestID);
    }
}

// ============================================================
// Private methods
// ============================================================

void CtpTraderSpi::push_order_response(const OrderResponse& resp) {
    char* rsp_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_TD_RSP));
    if (!rsp_base) return;

    auto* rsp_ring = reinterpret_cast<LockFreeRingBuffer<OrderResponse, RING_BUFFER_SIZE>*>(rsp_base);
    rsp_ring->push(resp);
}

std::string CtpTraderSpi::next_order_ref_str() {
    int val = order_ref_.fetch_add(1) % 999999;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%06d", val + 1);
    return std::string(buf);
}

int CtpTraderSpi::get_instrument_index(const std::string& symbol) const {
    char* md_base = static_cast<char*>(shm_.get_region_ptr(
        SharedMemoryManager::REGION_MD_DATA));
    if (!md_base) return -1;

    int count = *reinterpret_cast<int*>(md_base + ShmLayout::OFFSET_INSTRUMENT_COUNT);
    for (int i = 0; i < count && i < static_cast<int>(MAX_INSTRUMENTS); i++) {
        char* id_ptr = md_base + ShmLayout::OFFSET_INSTRUMENT_IDS
                       + i * MAX_INSTRUMENT_ID_LEN;
        if (std::strcmp(id_ptr, symbol.c_str()) == 0) {
            return i;
        }
    }
    return -1;
}

} // namespace MicroTrader
