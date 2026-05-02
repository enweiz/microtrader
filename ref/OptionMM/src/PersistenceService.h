#pragma once
#include "functions.h"
#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "datatypes.h"
#include "Message/gateway_messages.pb.h"
#include <tcpshm/tcpshm_server.h>
#include "datatypes.h"
#include "Message/persist.pb.h"
#include "InstrumentManager.h"

#include <variant>

using namespace std;
using namespace tcpshm;

namespace PersistenceService {

struct PersistLogInfo
{
    PersistLogInfo(string& logInfo_, uint64_t logTime_, const char* fileName_, const uint32_t& lineNum_)
    {
        logInfo = logInfo_;
        logTime = logTime_;
        STRNCPY(fileName, fileName_, sizeof(fileName));
        lineNum = lineNum_;
    }
    string      logInfo;    // 需要持久化的日志
    uint64_t    logTime = 0;   // 日志产生时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
};

template<typename T>
struct DataTypeTraits;

// type值用于和下游通信，标记信息类型
template<>
struct DataTypeTraits<InfluxdbQuote> {
    static const char type_ = QUOTE_MSG_PB;
};
template<>
struct DataTypeTraits<InfluxdbQuoteFeed> {
    static const char type_ = QUOTE_FEED_MSG_PB;
};

template<>
struct DataTypeTraits<InfluxdbOrder> {
    static const char type_ = ORDER_MSG_PB;
};

template<>
struct DataTypeTraits<InfluxdbOrderFeed> {
    static const char type_ = ORDER_FEED_MSG_PB;
};

template<>
struct DataTypeTraits<InfluxdbTrade> {
    static const char type_ = TRADE_MSG_PB;
};
template<>
struct DataTypeTraits<InfluxdbRisk> {
    static const char type_ = RISK_MSG_PB;
};
template<>
struct DataTypeTraits<persist::InfluxdbInstrument> {
    static const char type_ = INSTRUMENT_MSG_PB;
};
template<>
struct DataTypeTraits<persist::InfluxdbPricing> {
    static const char type_ = PRICING_MSG_PB;
};

template<>
struct DataTypeTraits<persist::InfluxdbSviCurveParameters> {
    static const char type_ = CURVE_PARAMETERS_MSG_PB;
};

struct CommonConf
{
    static const uint32_t NameSize = 128;
    static const uint32_t ShmQueueSize = 128 * 1024 * 1024; // must be power of 2
    static const bool ToLittleEndian = true; // set to the endian of majority of the hosts

    using LoginUserData = char;
    using LoginRspUserData = char;
};

struct ServerConf : public CommonConf
{
  static const int64_t NanoInSecond = 1000000000LL;

  static const uint32_t MaxNewConnections = 1000;
  static const uint32_t MaxShmConnsPerGrp = 1000;
  static const uint32_t MaxShmGrps = 1;
  static const uint32_t MaxTcpConnsPerGrp = 1000;
  static const uint32_t MaxTcpGrps = 1;

  // echo server's TcpQueueSize should be larger than that of client if client is in fast mode
  // otherwise server's send queue could be blocked and ack_seq can only be sent through HB which is slow
  static const uint32_t TcpQueueSize = 65536000;       // must be a multiple of 8
  static const uint32_t TcpRecvBufInitSize = 4096000; // must be a multiple of 8
  static const uint32_t TcpRecvBufMaxSize = 8192000;  // must be a multiple of 8
  static const bool TcpNoDelay = true;

  static const int64_t NewConnectionTimeout = 3 * NanoInSecond;
  static const int64_t ConnectionTimeout = 10 * NanoInSecond;
  static const int64_t HeartBeatInverval = 3 * NanoInSecond;

  using ConnectionUserData = char;
};

class PersistenceService;
using TSServer = TcpShmServer<PersistenceService, ServerConf>;

class PersistenceService : public TSServer {
public:
    using Connection = TcpShmConnection<ServerConf>;
    using LoginMsg = LoginMsgTpl<ServerConf>;
    using LoginRspMsg = LoginRspMsgTpl<ServerConf>;

private:
enum class PersistenceMsgType : unsigned char {
    ClientDisconnectMsg,
    Unknown,
};

struct PersistenceInternalMsg {
    PersistenceMsgType msgType = PersistenceMsgType::Unknown; 
    Connection* pConn = NULL;
};

using PersistenceServiceMessage = std::variant<Quote,
        InfluxdbOrder,
        InfluxdbOrderFeed,
        InfluxdbQuote,
        InfluxdbQuoteFeed,
        InfluxdbTrade,
        InfluxdbRisk,
        persist::InfluxdbInstrument,
        persist::InfluxdbSviCurveParameters,
        persist::InfluxdbPricing,
        PersistLogInfo,
        InfluxdbGatewayCreateOrderResponse,
        InfluxdbGatewayCancelOrderResponse,
        InfluxdbGatewayCreateQuoteResponse,
        InfluxdbGatewayCancelQuoteResponse,
        PersistenceInternalMsg
            >;

public:
    static PersistenceService& getInstance();
    bool initialize();
    bool start();
    bool stop();

    void doMessage();

    template<class T>
    bool sendMsg(Connection* conn, const T& value) {
        if (conn == NULL) {
            return false;
        }
        MsgHeader* header = conn->Alloc(sizeof(T));
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<T>::type_;
        memcpy(header + 1, &value, sizeof(T));
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbQuote& value)
    {
        if (conn == NULL) {
            return false;
        }
        persist::InfluxdbQuote data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_influxdb_time(value.influxdb_time);
        data.set_prev_internalid(value.prevInternalId);
        data.set_internalid(value.internalId);
        data.set_quote_status(value.quoteStatus);
        data.set_instrumentid(value.instrumentId);

        // bid side
        auto bidSide = data.mutable_bid_side();
        bidSide->set_order_price(value.bidSide.price);
        bidSide->set_volume_total(value.bidSide.volumeTotal);
        bidSide->set_volume_original_total(value.bidSide.volumeOriginalTotal);
        bidSide->set_volume_traded(value.bidSide.volumeTraded);
        bidSide->set_order_status(value.bidSide.orderStatus);
        bidSide->set_internalid(value.bidSide.internalId);
        bidSide->set_base_price(value.bidSide.basePrice);
        bidSide->set_open_close(value.bidSide.openClose);

        // ask side
        auto askSide = data.mutable_ask_side();
        askSide->set_order_price(value.askSide.price);
        askSide->set_volume_total(value.askSide.volumeTotal);
        askSide->set_volume_original_total(value.askSide.volumeOriginalTotal);
        askSide->set_volume_traded(value.askSide.volumeTraded);
        askSide->set_order_status(value.askSide.orderStatus);
        askSide->set_internalid(value.askSide.internalId);
        askSide->set_base_price(value.askSide.basePrice);
        askSide->set_open_close(value.askSide.openClose);

        data.set_quote_requestid(value.quoteRequestId);
        data.set_level(value.level);
        data.set_strategyid(value.strategyId);
        data.set_strategy_localid(value.strategyLocalId);
        data.set_portfolioid(value.portfolioId);
        data.set_exchangeid(value.exchangeId);
        data.set_platformid(value.platformId);
        data.set_errormessage(value.errorMessage);
        data.set_comments(value.comments);
        //data.set_theoretical_price(value.quoteTheoreticalPrice);
        //data.set_base_price(value.basePrice);
        //data.set_volatility(value.volatility);
        //data.set_basis(value.basis);
        data.set_errid(static_cast<int>(value.errId));
        data.set_time_marketdata_send(value.timeOfMarketDataAtSend);
        data.set_time_marketdata_delete(value.timeOfMarketDataAtDelete);
        data.set_time_init(value.timeInit);
        data.set_time_send(value.timeSend);
        data.set_time_feed(value.timeFeed);
        data.set_time_delete(value.timeDelete);
        data.set_create_counter_res_time(value.createCounterResponseTime);
        data.set_cancel_counter_res_time(value.cancelCounterResponseTime);

        data.set_time_del_init(value.timeDelInit);
        data.set_time_send_call(value.timeSendCall);
        data.set_time_delete_call(value.timeDeleteCall);
        data.set_create_trigger_time(value.createTriggerTime);
        data.set_create_trigger_event(TriggerEventName[static_cast<int>(value.createTriggerEvent)]);
        data.set_cancel_trigger_time(value.cancelTriggerTime);
        data.set_cancel_trigger_event(TriggerEventName[static_cast<int>(value.cancelTriggerEvent)]);

        data.set_base_price(value.basePrice);
        data.set_min_bid_spread(value.minBidSpread);
        data.set_min_ask_spread(value.minAskSpread);
        data.set_suggested_midprice(value.suggestedMidPrice);
        data.set_base_offset(value.baseOffset);

        data.set_omm_base_instrument_md_time(value.ommBaseInstrumentMdTime);
        data.set_gateway_base_instrument_md_time(value.gatewayBaseInstrumentMdTime);
        data.set_quote_volatility(value.quoteVolatility);
        data.set_theoretical_volatility(value.theoreticalVolatility);

        data.set_dynamic_base_price(value.dynamicBasePrice);
        data.set_base_penalty(value.basePenalty);
        data.set_delta(value.delta);
        data.set_vega(value.vega);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbQuote>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const persist::InfluxdbInstrument& value)
    {
        if (conn == NULL) {
            return false;
        }
        auto messageSize = value.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<persist::InfluxdbInstrument>::type_;
        value.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const persist::InfluxdbSviCurveParameters & value)
    {
        if (conn == NULL) {
            return false;
        }
        auto messageSize = value.ByteSizeLong();
        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<persist::InfluxdbSviCurveParameters>::type_;
        value.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const persist::InfluxdbPricing& value)
    {
        if (conn == NULL) {
            return false;
        }
        auto messageSize = value.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<persist::InfluxdbPricing>::type_;
        value.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbQuoteFeed& value)
    {
        if (conn == NULL) {
            return false;
        }

        persist::InfluxdbQuoteFeed data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_internalid(value.internalId);
        data.set_errid(static_cast<int>(value.errId));
        data.set_time_feed(value.recvTime);

        auto bidSide = data.mutable_bid_side();
        bidSide->set_internalid(value.bidSide.internalId);
        bidSide->set_real_price(value.bidSide.price);
        bidSide->set_volume_total(value.bidSide.volumeTotal);
        bidSide->set_volume_traded(value.bidSide.volumeTraded);
        bidSide->set_order_status(value.bidSide.orderStatus);

        auto askSide = data.mutable_ask_side();
        askSide->set_internalid(value.askSide.internalId);
        askSide->set_real_price(value.askSide.price);
        askSide->set_volume_total(value.askSide.volumeTotal);
        askSide->set_volume_traded(value.askSide.volumeTraded);
        askSide->set_order_status(value.askSide.orderStatus);

        data.set_error_message(value.errorMessage);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbQuoteFeed>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbOrder& value)
    {
        if (conn == NULL) {
            return false;
        }

        persist::InfluxdbOrder data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_influxdb_time(value.influxdb_time);
        data.set_internalid(value.internalId);
        data.set_instrumentid(value.instrumentId);
        data.set_order_price(value.price);
        data.set_volume_original_total(value.volumeOriginalTotal);
        data.set_long_short(value.longShort);
        data.set_open_close(value.openClose);
        data.set_order_type(value.orderType);
        data.set_match_condition(value.matchCondition);
        data.set_level(value.level);
        data.set_strategyid(value.strategyId);
        data.set_strategy_localid(value.strategyLocalId);
        data.set_portfolioid(value.portfolioId);
        data.set_exchangeid(value.exchangeId);
        data.set_sourceid(value.orderMotive);
        data.set_platformid(value.platformId);
        data.set_order_status(value.orderStatus);
        data.set_volume_traded(value.volumeTraded);
        data.set_volume_total(value.volumeTotal);
        data.set_error_message(value.errorMessage);
        data.set_comments(value.comments);
        data.set_baseprice(value.basePrice);
        data.set_volatility(value.volatility);
        data.set_theoretical_price(value.orderTheoreticalPrice);
        data.set_basis(value.basis);
        data.set_errid(static_cast<int>(value.errId));
        data.set_time_marketdata_send(value.timeOfMarketDataAtSend);
        data.set_time_marketdata_delete(value.timeOfMarketDataAtDelete);
        data.set_time_init(value.timeInit);
        data.set_time_send(value.timeSend);
        data.set_time_feed(value.timeFeed);
        data.set_time_delete(value.timeDelete);
        data.set_create_counter_res_time(value.createCounterResponseTime);
        data.set_cancel_counter_res_time(value.cancelCounterResponseTime);

        data.set_time_del_init(value.timeDelInit);
        data.set_time_send_call(value.timeSendCall);
        data.set_time_delete_call(value.timeDeleteCall);
        data.set_create_trigger_time(value.createTriggerTime);
        data.set_create_trigger_event(TriggerEventName[static_cast<int>(value.createTriggerEvent)]);
        data.set_cancel_trigger_time(value.cancelTriggerTime);
        data.set_cancel_trigger_event(TriggerEventName[static_cast<int>(value.cancelTriggerEvent)]);

        data.set_omm_base_instrument_md_time(value.ommBaseInstrumentMdTime);
        data.set_gateway_base_instrument_md_time(value.gatewayBaseInstrumentMdTime);

        data.set_min_bid_spread(value.minBidSpread);
        data.set_min_ask_spread(value.minAskSpread);
        data.set_suggested_midprice(value.suggestedMidPrice);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbOrder>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbOrderFeed& value)
    {
        if (conn == NULL)
        {
            return false;
        }

        persist::InfluxdbOrderFeed data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_internalid(value.internalId);
        data.set_errid(static_cast<int>(value.errId));
        data.set_long_short(value.longShort);
        data.set_order_status(value.orderStatus);
        data.set_volume_traded(value.volumeTraded);
        data.set_volume_total(value.volumeTotal);
        data.set_real_price(value.price);
        data.set_time_feed(value.recvTime);
        data.set_error_message(value.errorMessage);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbOrderFeed>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbTrade& value)
    {
        if (conn == NULL)
        {
            return false;
        }

        persist::InfluxdbTrade data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_influxdb_time(value.influxdb_time);
        data.set_internalid(value.internalId);
        data.set_instrumentid(value.instrumentId);
        data.set_tradeid(value.tradeId);
        data.set_strategyid(value.strategyId);
        data.set_strategy_localid(value.strategyLocalId);
        data.set_portfolioid(value.portfolioId);
        data.set_exchangeid(value.exchangeId);
        data.set_long_short(value.longShort);
        data.set_open_close(value.openClose);
        data.set_volume_traded(value.volumeTraded);
        data.set_traded_price(value.tradedPrice);
        data.set_trade_time(value.tradeTime);
        data.set_isdeleted(value.isDeleted);
        data.set_platformid(value.platformId);
        data.set_delta(value.delta);
        data.set_vega(value.vega);
        data.set_base_price(value.basePriceQuote);
        data.set_traded_base_price(value.basePriceTrade);
        data.set_volatility(value.volatilityQuote);
        data.set_traded_volatility(value.volatilityTrade);
        data.set_theoretical_price(value.theoreticalPriceQuote);
        data.set_theoretical_price_trade(value.theoreticalPriceTrade);
        data.set_basis_quote(value.basisQuote);
        data.set_basis_trade(value.basisTrade);
        data.set_comments(value.comments);
        data.set_exchange_tradeid(value.exchangeTradeId);
        data.set_min_bid_spread(value.minBidSpread);
        data.set_min_ask_spread(value.minAskSpread);

        data.set_trigger_event(TriggerEventName[static_cast<int>(value.triggerEvent)]);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbTrade>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool sendMsg(Connection* conn, const InfluxdbRisk& value)
    {
        if (conn == NULL) {
            return false;
        }

        persist::InfluxdbRisk data;
        data.set_influxdb_note(value.influxdb_note);
        data.set_influxdb_time(value.influxdb_time);
        data.set_portfolioid(value.portfolioId);
        data.set_instrumentid(value.instrumentId);
        data.set_exchangeid(value.exchangeId);

        data.set_skew_cash_delta(value.cashDelta);
        data.set_skew_cash_gamma(value.skewCashGamma);
        data.set_vega(value.vega);
        data.set_theta(value.theta);
        data.set_cash_vanna(value.cashVanna);
        data.set_vomma(value.vomma);
        data.set_cash_charm(value.cashCharm);
        data.set_veta(value.veta);
        data.set_rho(value.rho);
        data.set_cash_color(value.cashColor);
        data.set_speed(value.speed);
        data.set_shadow_delta(value.shadowCashDelta);

        data.set_skew_cash_delta_hedge_vol(value.cashDelta_hedgeVol);
        data.set_skew_cash_gamma_hedge_vol(value.skewCashGamma_hedgeVol);
        data.set_vega_hedge_vol(value.vega_hedgeVol);
        data.set_theta_hedge_vol(value.theta_hedgeVol);
        data.set_cash_vanna_hedge_vol(value.cashVanna_hedgeVol);
        data.set_vomma_hedge_vol(value.vomma_hedgeVol);
        data.set_cash_charm_hedge_vol(value.cashCharm_hedgeVol);
        data.set_veta_hedge_vol(value.veta_hedgeVol);
        data.set_rho_hedge_vol(value.rho_hedgeVol);
        data.set_cash_color_hedge_vol(value.cashColor_hedgeVol);

        data.set_slope(value.slopeRisk);
        data.set_update_time(value.updateTime);
        data.set_long_position(value.longPosition );
        data.set_short_position(value.shortPosition);
        data.set_market_position_pnl(value.marketPositionPnL);
        data.set_market_trading_pnl(value.marketTradingPnL);
        data.set_theoretical_position_pnl(value.theoreticalPositionPnL);
        data.set_theoretical_trading_pnl(value.theoreticalTradingPnL);

        data.set_average_buy_price(value.averageBuyPrice);
        data.set_average_sell_price(value.averageSellPrice);

        data.set_market_price(value.marketPrice);
        data.set_theoretical_price(value.theoreticalPrice);
        data.set_theoretical_base_price(value.theoreticalBasePrice);
        data.set_theoretical_volatility(value.theoreticalVolatility);
        data.set_prev_basis(value.prevBasis);
        data.set_prev_t(value.prevT);

        data.set_reset_time(value.resetTime);
        data.set_delta_after_reset(value.deltaAfterReset);
        data.set_vega_after_reset(value.vegaAfterReset);
        data.set_theoretical_before_reset_position_pnl(value.dayPositionResultTheoretical);

        data.set_delta_at_reset(value.deltaAtReset);
        data.set_basis_delta_at_reset(value.basisDeltaAtReset);
        data.set_gamma_at_reset(value.gammaAtReset);
        data.set_theta_at_reset(value.thetaAtReset);
        data.set_vega_at_reset(value.vegaAtReset);

        data.set_s0_at_reset(value.basePriceAtReset);
        data.set_basis_at_reset(value.basisAtReset);
        data.set_t_at_reset(value.timeToExpiryAtReset);
        data.set_volatility_at_reset(value.volatilityAtReset);

        data.set_pos_delta_result_theoretical(value.dayDeltaPositionResult);
        data.set_pos_basis_result_theoretical(value.dayBasisPositionResult);
        data.set_pos_gamma_result_theoretical(value.dayGammaPositionResult);
        data.set_pos_theta_result_theoretical(value.dayThetaPositionResult);
        data.set_pos_vega_result_theoretical(value.dayVegaPositionResult);
        data.set_pos_residual_resulttheoretical(value.dayResidualPositionResult);

        data.set_delta_position_changed(value.deltaPositionChanged);
        data.set_delta_invested_changed(value.deltaInvestedChanged);
        data.set_basis_position_changed(value.basisPositionChanged);
        data.set_basis_invested_changed(value.basisInvestedChanged);
        data.set_vega_position_changed(value.vegaPositionChanged);
        data.set_vega_invested_changed(value.vegaInvestedChanged);

        data.set_day_spread_result_theoretical(value.daySpreadResult);
        data.set_day_penalty_result(value.dayPenaltyResult);

        data.set_day_delta_result_theoretical(value.dayDeltaTradeResult);
        data.set_day_basis_result_theoretical(value.dayBasisTradeResult);
        data.set_day_vega_result_theoretical(value.dayVegaTradeResult);
        data.set_day_residual_result_theoretical(value.dayResidualTradeResult);
        data.set_theoretical_after_reset_trading_pnl(value.dayTradeResultTheoretical);

        auto messageSize = data.ByteSizeLong();

        MsgHeader* header = conn->Alloc(messageSize);
        if (!header) {
            return false;
        }
        header->msg_type = DataTypeTraits<InfluxdbRisk>::type_;
        data.SerializeToArray(header + 1, messageSize);
        conn->Push();
        return  true;
    }

    bool pushMessage(persist::InfluxdbSviCurveParameters const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(persist::InfluxdbInstrument const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(persist::InfluxdbPricing const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbQuote const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbQuoteFeed const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbOrder const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbOrderFeed const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbTrade const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbRisk const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbGatewayCreateOrderResponse const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbGatewayCancelOrderResponse const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbGatewayCreateQuoteResponse const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(InfluxdbGatewayCancelQuoteResponse const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    bool pushMessage(PersistLogInfo const& message_) {
        int retries = 0;
        while (!_messageQueue.try_enqueue(message_)) {
            if (retries++ > 100) {
                return false;
            }
        }
        return true;
    }

    // Singleton Implementation
    void operator=(PersistenceService const&) = delete;
    PersistenceService(PersistenceService const&) = delete;

    // called with Start()
    // reporting errors on Starting the server
    void OnSystemError(const char* errno_msg, int sys_errno) {
        cout << "System Error: " << errno_msg << " syserrno: " << strerror(sys_errno) << endl;
        LOG4CPLUS_ERROR(_logger, "System Error: " << errno_msg << " syserrno: " << strerror(sys_errno));
    }

    // called by CTL thread
    // if accept the connection, set user_data in login_rsp and return grpid(start from 0) with respect to tcp or shm
    // else set error_msg in login_rsp if possible, and return -1
    // Note that even if we accept it here, there could be other errors on handling the login,
    // so we have to wait OnClientLogon for confirmation
    int OnNewConnection(const struct sockaddr_in& addr, const LoginMsg* login, LoginRspMsg* login_rsp) {
        cout << "New Connection from: " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port)
             << ", name: " << login->client_name << ", use_shm: " << (bool)login->use_shm << endl;
        LOG4CPLUS_ERROR(_logger, "New Connection from: " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port)
             << ", name: " << login->client_name << ", use_shm: " << (bool)login->use_shm);
        // here we simply hash client name to uniformly map to each group
        auto hh = hash<string>{}(string(login->client_name));
        if(login->use_shm) {
            if(ServerConf::MaxShmGrps > 0) {
                return hh % ServerConf::MaxShmGrps;
            }
            else {
                strcpy(login_rsp->error_msg, "Shm disabled");
                return -1;
            }
        }
        else {
            if(ServerConf::MaxTcpGrps > 0) {
                return hh % ServerConf::MaxTcpGrps;
            }
            else {
                strcpy(login_rsp->error_msg, "Tcp disabled");
                return -1;
            }
        }
    }

    // called by CTL thread
    // ptcp or shm files can't be open or are corrupt
    void OnClientFileError(Connection& conn, const char* reason, int sys_errno) {
        cout << "Client file errno, name: " << conn.GetRemoteName() << " reason: " << reason
             << " syserrno: " << strerror(sys_errno) << endl;
        LOG4CPLUS_ERROR(_logger, "Client file errno, name: " << conn.GetRemoteName() << " reason: " << reason
             << " syserrno: " << strerror(sys_errno));
    }

    // called by CTL thread
    // server and client ptcp sequence number don't match, we need to fix it manually
    void OnSeqNumberMismatch(Connection& conn,
                             uint32_t local_ack_seq,
                             uint32_t local_seq_start,
                             uint32_t local_seq_end,
                             uint32_t remote_ack_seq,
                             uint32_t remote_seq_start,
                             uint32_t remote_seq_end) {
        cout << "Client seq number mismatch, name: " << conn.GetRemoteName() << " ptcp file: " << conn.GetPtcpFile()
             << " local_ack_seq: " << local_ack_seq << " local_seq_start: " << local_seq_start
             << " local_seq_end: " << local_seq_end << " remote_ack_seq: " << remote_ack_seq
             << " remote_seq_start: " << remote_seq_start << " remote_seq_end: " << remote_seq_end << endl;
        LOG4CPLUS_ERROR(_logger, "Client seq number mismatch, name: " << conn.GetRemoteName() << " ptcp file: " << conn.GetPtcpFile()
             << " local_ack_seq: " << local_ack_seq << " local_seq_start: " << local_seq_start
             << " local_seq_end: " << local_seq_end << " remote_ack_seq: " << remote_ack_seq
             << " remote_seq_start: " << remote_seq_start << " remote_seq_end: " << remote_seq_end);
    }

    // called by CTL thread
    // confirmation for client logon
    void OnClientLogon(const struct sockaddr_in& addr, Connection& conn) {
        cout << "Client Logon from: " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port)
             << ", name: " << conn.GetRemoteName() << endl;
        LOG4CPLUS_ERROR(_logger, "Client Logon from: " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port)
             << ", name: " << conn.GetRemoteName());
    }

    // called by CTL thread
    // client is disconnected
    void OnClientDisconnected(Connection& conn, const char* reason, int sys_errno) {
        cout << "Client disconnected,.name: " << conn.GetRemoteName() << " reason: " << reason
             << " syserrno: " << strerror(sys_errno) << ", 取消该客户端的所有未完成指令" << endl;
        LOG4CPLUS_ERROR(_logger, "Client disconnected,.name: " << conn.GetRemoteName() << " reason: " << reason
             << " syserrno: " << strerror(sys_errno) << ", 取消该客户端的所有未完成指令");
        // 客户端断开
        PersistenceInternalMsg message;
        message.msgType = PersistenceMsgType::ClientDisconnectMsg;
        message.pConn = &conn;
        pushMessage(message);
    }

    // called by APP thread
    void OnClientMsg(Connection& conn, MsgHeader* recv_header) {
        if (nullptr == recv_header) {
            LOG4CPLUS_FATAL(_logger, "recv_header is null");
            conn.Pop();
            return;
        }

        // void* rpt = (MsgHeader*)recv_header + 1;
        switch(recv_header->msg_type){
            case SUBSCRIBE_ALL_REQUEST:
                {
                    _subAllDataConnSet.insert(&conn);
                    _isSubAll = true;

			        if (InstrumentManager::getInstance().isReady())
                    {
                        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
			            int instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
                        for (int index = 0; index < instrumentsSize; index++)
                        {
                            auto& instrument = instruments[index];
                            if (!pushMsgForPersist(instrument))
                            {
                                LOG4CPLUS_ERROR(_logger, "persist instrument " << instrument.instrumentId << " error");
                            }
                        }
                    }
                    else
                    {
                        LOG4CPLUS_ERROR(_logger, "persist all instrument error");
                    }
                }
                break;
            case UNSUBSCRIBE_ALL_REQUEST:
                {
                    _subAllDataConnSet.erase(&conn);
                    if (_subAllDataConnSet.size() == 0) {
                        _isSubAll = false;
                    }
                }
                break;
            default:
                break;
        }

        // if we call Push() before Pop(), there's a good chance Pop() is not called in case of program crash
        conn.Pop();
    }

    bool isHasSub() {
        return _isSubAll;
    }

    // 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
    PersistenceService(const string& ip_, int port_, const std::string& ptcp_dir, const std::string& name);
    virtual ~PersistenceService();

    void runTcpShmServer();
    void processMsg(const PersistenceServiceMessage& dataMsg_);

    bool pushMessage(PersistenceInternalMsg const& message_) {
        int retries = 0;
        while (!_messageQueue.enqueue(message_)) {
            if (retries++ > 100) {
                LOG4CPLUS_ERROR(_logger, "Push persist message discarded msg type:" << static_cast<int>(message_.msgType));
                return false;
            }
        }
        return true;
    }

private:
    std::string _listenIP;
    int _listenPort;

    std::atomic<bool> _runningFlag = false;

    vector<thread> _runningThreads;

    log4cplus::Logger _logger;

    LockFreeMPMCQueue<PersistenceServiceMessage> _messageQueue{1 << 23};

    // 订阅所有信息的conn set
    std::set<Connection*> _subAllDataConnSet;
    // 是否有订阅所有合约的conn
    bool _isSubAll = false;

    // 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
}
