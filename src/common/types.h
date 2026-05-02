#pragma once

#include <cstdint>
#include <cstddef>

namespace MicroTrader {

// ============================================================
// Constants
// ============================================================
constexpr size_t MAX_INSTRUMENTS         = 512;
constexpr size_t MAX_ORDER_BOOK_DEPTH     = 5;
constexpr size_t MAX_INSTRUMENT_ID_LEN    = 32;
constexpr size_t MAX_ORDER_SYS_ID_LEN     = 32;
constexpr size_t MAX_EXCHANGE_ID_LEN      = 16;
constexpr size_t MAX_TRADING_DAY_LEN      = 9;
constexpr size_t RING_BUFFER_SIZE         = 4096;
constexpr size_t STRATEGY_RING_SIZE       = 1024;

// ============================================================
// Enums (aligned with kungfu longfist conventions)
// ============================================================

enum class Side : uint8_t        { Buy = 0, Sell = 1, Unknown = 99 };
enum class Offset : uint8_t      { Open = 0, Close = 1, CloseToday = 2, CloseYesterday = 3 };
enum class OrderStatus : uint8_t {
    Unknown = 0, Submitted = 1, Pending = 2, Cancelled = 3,
    Error = 4, Filled = 5, PartialFilled = 6, Lost = 7
};
enum class PriceType : uint8_t   { Limit = 0, Any = 1, FakBest5 = 2, Fak = 3, Fok = 4 };
enum class HedgeFlag : uint8_t   { Speculation = 0, Arbitrage = 1, Hedge = 2 };
enum class TimeCondition : uint8_t { IOC = 0, GFD = 1, GTC = 2 };
enum class VolumeCondition : uint8_t { Any = 0, Min = 1, All = 2 };
enum class Direction : uint8_t   { Long = 0, Short = 1 };
enum class LedgerCategory : uint8_t { Unknown = 0, Equity = 1, Future = 2, Option = 3 };
enum class MsgType : uint32_t {
    // Market data
    MSG_QUOTE        = 101,
    MSG_ENTRUST      = 102,
    MSG_TRANSACTION  = 103,
    MSG_BAR          = 110,
    // Order flow
    MSG_ORDER_INPUT  = 201,
    MSG_ORDER_ACTION = 202,
    MSG_ORDER        = 203,
    MSG_TRADE        = 204,
    MSG_POSITION     = 205,
    // System
    MSG_HEARTBEAT    = 301,
    MSG_STRATEGY_STATE = 302,
};

// ============================================================
// Enhanced Ring Buffer Event Types (with msg_type/source/dest)
// ============================================================

// Frame header for all ring buffer events
struct FrameHeader {
    uint32_t msg_type;       // MsgType enum
    uint32_t source;         // Source UID (process × 1000 + instance)
    uint32_t dest;           // Destination UID (0 = broadcast)
    int64_t  gen_time_ns;    // Generation timestamp (ns)
};

// Market data update event
struct QuoteEvent {
    FrameHeader hdr;
    uint16_t instrument_index;
    uint16_t flags;           // Bit 0: is_depth update
};

// Order request (Strategy → TDSrv)
struct OrderRequest {
    FrameHeader hdr;
    uint64_t    order_id;
    uint16_t    instrument_index;
    Side        side;
    Offset      offset;
    double      price;
    int         volume;
    PriceType   price_type;
    HedgeFlag   hedge_flag;
    TimeCondition time_condition;
    VolumeCondition volume_condition;
    char        order_ref[16];
};

// Order response / execution report (TDSrv → Strategy)
struct OrderResponse {
    FrameHeader hdr;
    uint64_t    order_id;
    OrderStatus status;
    double      filled_price;
    int         filled_volume;
    int         volume_left;
    char        order_sys_id[MAX_ORDER_SYS_ID_LEN];
    int         order_ref;
    int         front_id;
    int         session_id;
};

// ============================================================
// Trading Data Structures (aligned with kungfu longfist)
// ============================================================

// Position at instrument level
struct Position {
    int64_t     update_time_ns;
    uint32_t    holder_uid;          // Strategy or account ID
    char        instrument_id[MAX_INSTRUMENT_ID_LEN];
    char        exchange_id[MAX_EXCHANGE_ID_LEN];
    Direction   direction;           // Long / Short
    int64_t     volume;
    int64_t     yesterday_volume;
    int64_t     frozen_total;        // Frozen (pending orders)
    int64_t     frozen_yesterday;
    double      last_price;
    double      avg_open_price;      // Average open cost
    double      position_cost_price; // Cost basis
    double      pre_settlement_price;
    double      settlement_price;
    double      margin;              // Used margin
    double      position_pnl;        // Position PnL
    double      close_pnl;           // Closed PnL
    double      realized_pnl;        // Realized PnL today
    double      unrealized_pnl;      // Unrealized PnL
};

// Account asset snapshot
struct AccountInfo {
    int64_t     update_time_ns;
    uint32_t    holder_uid;
    LedgerCategory ledger_category;
    double      initial_equity;      // Starting equity
    double      static_equity;       // Static equity (no PnL)
    double      dynamic_equity;      // Dynamic equity (with PnL)
    double      realized_pnl;
    double      unrealized_pnl;
    double      avail;               // Available funds
    double      market_value;        // Market value of holdings
    double      margin;              // Total margin used
    double      accumulated_fee;     // Total fees today
    double      intraday_fee;
    double      frozen_cash;         // Frozen for pending buys
    double      frozen_margin;       // Frozen margin
    double      frozen_fee;          // Frozen fees
    double      position_pnl;
    double      close_pnl;
};

// Trade execution record
struct TradeRecord {
    FrameHeader hdr;
    uint64_t    trade_id;
    uint64_t    order_id;
    char        instrument_id[MAX_INSTRUMENT_ID_LEN];
    char        exchange_id[MAX_EXCHANGE_ID_LEN];
    char        external_trade_id[MAX_ORDER_SYS_ID_LEN];
    int64_t     trade_time_ns;
    Side        side;
    Offset      offset;
    HedgeFlag   hedge_flag;
    double      price;
    int64_t     volume;
    double      tax;
    double      commission;
};

// Instrument metadata
struct InstrumentInfo {
    char        instrument_id[MAX_INSTRUMENT_ID_LEN];
    char        exchange_id[MAX_EXCHANGE_ID_LEN];
    char        product_id[8];
    double      price_tick;          // Minimum price increment
    int         volume_multiple;     // Lot size
    int         max_order_vol;       // Max order volume
    int         max_market_order_vol;
    double      upper_limit_price;
    double      lower_limit_price;
    int64_t     create_date;         // YYYYMMDD
    int64_t     expire_date;
    bool        is_trading;          // Currently tradable
};

// ============================================================
// Service heartbeat (with enhanced header)
// ============================================================

struct ServiceHeartbeat {
    FrameHeader hdr;
    char        service_name[32];
    char        status[16];          // "running", "stopped", "error"
    int         pid;
    char        info[256];
};

// Strategy status
struct StrategyStatus {
    FrameHeader hdr;
    char        strategy_name[32];
    char        status[16];
    int         pid;
    int64_t     uptime_sec;
    char        info[256];
};

// ============================================================
// SoA Field Offsets (used with MicroTrader_MD_Data region)
// ============================================================
struct ShmLayout {
    // Price fields
    static constexpr size_t OFFSET_LAST_PRICE       = 0;
    static constexpr size_t SIZE_LAST_PRICE         = MAX_INSTRUMENTS * sizeof(double);

    static constexpr size_t OFFSET_BID_PRICE        = SIZE_LAST_PRICE;
    static constexpr size_t SIZE_BID_PRICE          = MAX_ORDER_BOOK_DEPTH * MAX_INSTRUMENTS * sizeof(double);

    static constexpr size_t OFFSET_ASK_PRICE        = OFFSET_BID_PRICE + SIZE_BID_PRICE;
    static constexpr size_t SIZE_ASK_PRICE          = MAX_ORDER_BOOK_DEPTH * MAX_INSTRUMENTS * sizeof(double);

    static constexpr size_t OFFSET_BID_VOLUME       = OFFSET_ASK_PRICE + SIZE_ASK_PRICE;
    static constexpr size_t SIZE_BID_VOLUME         = MAX_ORDER_BOOK_DEPTH * MAX_INSTRUMENTS * sizeof(int);

    static constexpr size_t OFFSET_ASK_VOLUME       = OFFSET_BID_VOLUME + SIZE_BID_VOLUME;
    static constexpr size_t SIZE_ASK_VOLUME         = MAX_ORDER_BOOK_DEPTH * MAX_INSTRUMENTS * sizeof(int);

    // OHLCV fields
    static constexpr size_t OFFSET_OPEN_PRICE       = OFFSET_ASK_VOLUME + SIZE_ASK_VOLUME;
    static constexpr size_t OFFSET_HIGHEST_PRICE    = OFFSET_OPEN_PRICE + SIZE_LAST_PRICE;
    static constexpr size_t OFFSET_LOWEST_PRICE     = OFFSET_HIGHEST_PRICE + SIZE_LAST_PRICE;
    static constexpr size_t OFFSET_CLOSE_PRICE      = OFFSET_LOWEST_PRICE + SIZE_LAST_PRICE;
    static constexpr size_t OFFSET_UPPER_LIMIT      = OFFSET_CLOSE_PRICE + SIZE_LAST_PRICE;
    static constexpr size_t OFFSET_LOWER_LIMIT      = OFFSET_UPPER_LIMIT + SIZE_LAST_PRICE;

    // Volume / OI fields
    static constexpr size_t OFFSET_VOLUME           = OFFSET_LOWER_LIMIT + SIZE_LAST_PRICE;
    static constexpr size_t OFFSET_TURNOVER         = OFFSET_VOLUME + MAX_INSTRUMENTS * sizeof(int);
    static constexpr size_t OFFSET_OPEN_INTEREST    = OFFSET_TURNOVER + SIZE_LAST_PRICE;

    // Timestamps
    static constexpr size_t OFFSET_UPDATE_TIME_US   = OFFSET_OPEN_INTEREST + SIZE_LAST_PRICE;
    static constexpr size_t SIZE_UPDATE_TIME_US     = MAX_INSTRUMENTS * sizeof(int64_t);

    // Instrument IDs
    static constexpr size_t OFFSET_INSTRUMENT_IDS   = OFFSET_UPDATE_TIME_US + SIZE_UPDATE_TIME_US;
    static constexpr size_t SIZE_INSTRUMENT_IDS     = MAX_INSTRUMENTS * MAX_INSTRUMENT_ID_LEN;

    // Bookkeeping
    static constexpr size_t OFFSET_INSTRUMENT_COUNT = OFFSET_INSTRUMENT_IDS + SIZE_INSTRUMENT_IDS;
    static constexpr size_t SIZE_INSTRUMENT_COUNT   = sizeof(int);

    // Total
    static constexpr size_t TOTAL_SIZE = OFFSET_INSTRUMENT_COUNT + SIZE_INSTRUMENT_COUNT + 64;
};

// ============================================================
// Convenience structures for pointer-based access into SoA
// ============================================================

struct MdDataView {
    double*   last_price;
    double*   bid_price[5];
    double*   ask_price[5];
    int*      bid_volume[5];
    int*      ask_volume[5];
    double*   open_price;
    double*   highest_price;
    double*   lowest_price;
    double*   close_price;
    double*   upper_limit;
    double*   lower_limit;
    int*      volume;
    double*   turnover;
    double*   open_interest;
    int64_t*  update_time_us;
    char*     instrument_ids;
    int*      instrument_count;
};

} // namespace MicroTrader
