# KungFu HFT System - Business Module Functionality Document

## Overview

This document provides detailed analysis of all business modules in the KungFu high-frequency trading system, including their responsibilities, key components, interactions, and implementation patterns.

---

## 1. Strategy Engine (Wingchun)

The strategy engine is the core execution environment where quantitative trading strategies run. It provides event-driven infrastructure, account management, order entry, and real-time position tracking.

### 1.1 Strategy Interface

**File**: `framework/core/src/include/kungfu/wingchun/strategy/strategy.h`

The `Strategy` class defines the contract that all trading strategies must implement. Strategies can be written in C++ or Python.

#### Lifecycle Methods

These methods are called at specific points in the strategy's lifecycle:

**pre_start()**
- Called before strategy initialization begins
- Use for: Initial configuration, reading parameters
- Context not yet available
- Cannot place orders or subscribe to data

**post_start()**
- Called after strategy fully initialized
- Use for: Final setup, initial market data requests
- Context fully available
- Can place orders and subscribe to data

**pre_stop()**
- Called before strategy shutdown begins
- Use for: Graceful cleanup, cancel pending orders
- Context still available
- Should not place new orders

**post_stop()**
- Called after strategy fully stopped
- Use for: Final logging, resource release
- Context no longer available

**on_trading_day(int64_t current_nano, int32_t trading_day)**
- Triggered when trading day changes
- Parameters:
  - `current_nano`: Current timestamp in nanoseconds
  - `trading_day`: New trading day as integer (YYYYMMDD)
- Use for: Day-initialization, resetting daily counters

#### Market Data Event Handlers

**on_quote(const Quote& quote, const location_ptr& location)**
- Called when Level-1 market snapshot received
- Most frequently called handler (multiple times per second per instrument)
- Parameters:
  - `quote`: Quote data structure with bid/ask prices and volumes
  - `location`: Source location (which MD adapter sent this)
- Use for: Primary strategy decision-making, signal generation

**on_tree(const Tree& tree, const location_ptr& location)**
- Called when Level-2 enhanced market data received
- Includes depth-weighted averages and total volumes
- Use for: Advanced order book analysis, depth-based strategies

**on_bar(const Bar& bar, const location_ptr& location)**
- Called when OHLCV bar completed
- Configurable time intervals (1min, 5min, etc.)
- Use for: Technical analysis, trend-following strategies

**on_entrust(const Entrust& entrust, const location_ptr& location)**
- Called for tick-by-tick order flow data
- Shows each order entering exchange matching engine
- Use for: Order flow analysis, market microstructure strategies

**on_transaction(const Transaction& transaction, const location_ptr& location)**
- Called for tick-by-tick trade data
- Shows each executed trade with buyer/seller flags
- Use for: Trade flow analysis, volume analysis

#### Order Management Event Handlers

**on_order(const Order& order, const location_ptr& location)**
- Called when order state changes
- Parameters:
  - `order`: Updated order with current status
  - `location`: Source (TD adapter that reported update)
- States received: Submitted, Pending, PartialFilled, Filled, Cancelled, Error
- Use for: Order tracking, fill monitoring, error handling

**on_trade(const Trade& trade, const location_ptr& location)**
- Called when order partially or fully fills
- Parameters:
  - `trade`: Trade execution details (price, volume, commission)
  - `location`: Source TD adapter
- Use for: Position tracking, P&L calculation, execution quality analysis

**on_order_action_error(const OrderActionError& error, const location_ptr& location)**
- Called when order cancellation/modification fails
- Parameters:
  - `error`: Error code and message
  - `location`: Source TD adapter
- Use for: Error recovery, retry logic

#### Historical Data Event Handlers

**on_history_order(const HistoryOrder& order, const location_ptr& location)**
- Called for each historical order in query response
- May be called multiple times for paginated results
- Check `order.is_last` to detect end of results

**on_history_trade(const HistoryTrade& trade, const location_ptr& location)**
- Called for each historical trade in query response
- May be called multiple times for paginated results

**on_history_order_error(int32_t error_id, const std::string& error_msg, const location_ptr& location)**
- Called if historical order query fails

**on_history_trade_error(int32_t error_id, const std::string& error_msg, const location_ptr& location)**
- Called if historical trade query fails

#### Account Synchronization Handlers

**on_position_sync_reset(const location_ptr& location)**
- Called when position sync begins for a location
- Use for: Preparing to receive position updates

**on_asset_sync_reset(const location_ptr& location)**
- Called when asset sync begins for a location
- Use for: Preparing to receive asset updates

**on_asset_margin_sync_reset(const location_ptr& location)**
- Called when margin account sync begins
- Use for: Preparing to receive margin account updates

#### Connection State Handlers

**on_deregister(const Deregister& deregister, const location_ptr& location)**
- Called when a component disconnects
- Parameters:
  - `deregister`: Deregistration details
  - `location`: Component that disconnected
- Use for: Handling broker disconnections, graceful degradation

**on_broker_state_change(const BrokerStateUpdate& update, const location_ptr& location)**
- Called when broker connection state changes
- States: Pending, Idle, DisConnected, Connected, LoggedIn, LoginFailed, Ready
- Use for: Monitoring broker connectivity, triggering actions when ready

#### Custom Data Handler

**on_custom_data(int32_t msg_type, const uint8_t* data, size_t data_len, const location_ptr& location)**
- Called for user-defined message types
- Parameters:
  - `msg_type`: Custom message type identifier
  - `data`: Raw data pointer
  - `data_len`: Data length in bytes
  - `location`: Source location
- Use for: Inter-strategy communication, custom data feeds

### 1.2 Context Interface

**File**: `framework/core/src/include/kungfu/wingchun/strategy/context.h`

The `Context` abstract class provides the strategy's interface to the trading system. All strategy actions go through Context.

#### Time Management

**now() const → int64_t**
- Returns current system time in nanoseconds
- Use for: Timestamp calculations, latency measurement

**add_timer(int64_t time_point, std::function<void(int64_t)> callback) → timer_ptr**
- Schedule one-time callback at specific time
- Parameters:
  - `time_point`: Absolute time in nanoseconds
  - `callback`: Function to execute
- Returns: Timer handle for cancellation
- Use for: Scheduled order submission, timeout handling

**add_time_interval(int64_t interval, std::function<void(int64_t)> callback) → timer_ptr**
- Schedule repeating callback at fixed intervals
- Parameters:
  - `interval`: Interval in nanoseconds (e.g., 60e9 for 1 minute)
  - `callback`: Function to execute
- Returns: Timer handle for cancellation
- Use for: Periodic rebalancing, heartbeat checks, regular data queries

#### Account Management

**add_account(uint32_t source, const std::string& account) → bool**
- Register a trading account for use by strategy
- Parameters:
  - `source`: Location UID of TD adapter
  - `account`: Account ID string
- Returns: True if successful
- Use for: Multi-account strategies, account selection

#### Market Data Subscription

**subscribe(const std::vector<InstrumentKey>& instruments, 
           MarketType market_type = MarketType::All,
           SubscribeInstrumentType instrument_type = SubscribeInstrumentType::All,
           SubscribeDataType data_type = SubscribeDataType::Snapshot) → bool**
- Subscribe to market data for specific instruments
- Parameters:
  - `instruments`: List of instrument keys to subscribe
  - `market_type`: Filter by market/exchange (default: all)
  - `instrument_type`: Filter by instrument type (default: all)
  - `data_type`: Type of data (Snapshot, Tree, Transaction, Entrust)
- Returns: True if subscription successful
- Use for: Selective data subscription to reduce processing load

**subscribe_all(MarketType market_type = MarketType::All,
               SubscribeInstrumentType instrument_type = SubscribeInstrumentType::All,
               SubscribeDataType data_type = SubscribeDataType::Snapshot) → bool**
- Subscribe to all instruments matching filters
- Use for: Market-wide strategies, index arbitrage
- Warning: High data volume, use filters to limit

#### Order Entry

**insert_order(const std::string& instrument_id,
              const std::string& exchange_id,
              uint32_t source,
              const std::string& account_id,
              double price,
              int64_t volume,
              PriceType price_type,
              Side side,
              Offset offset = Offset::Open,
              HedgeFlag hedge_flag = HedgeFlag::Speculation,
              VolumeCondition volume_condition = VolumeCondition::Any,
              TimeCondition time_condition = TimeCondition::GFD,
              uint64_t block_id = 0) → uint64_t**

Place a single order.

**Parameters**:
- `instrument_id`: Contract/symbol ID
- `exchange_id`: Exchange ID
- `source`: TD adapter location UID
- `account_id`: Account to trade from
- `price`: Limit price (0 for market orders)
- `volume`: Number of shares/lots
- `price_type`: Limit, Market, FAK, FOK, etc.
- `side`: Buy, Sell, etc.
- `offset`: Open, Close, CloseToday, CloseYesterday
- `hedge_flag`: Speculation, Arbitrage, Hedge, Covered
- `volume_condition`: Any, Min, All
- `time_condition`: IOC, GFD, GTC
- `block_id`: Block trade ID (0 if not block trade)

**Returns**: Unique order_id for tracking

**Usage Example**:
```cpp
uint64_t order_id = context->insert_order(
    "600519", "SSE", td_uid, "account123",
    1800.0, 100, PriceType::Limit, Side::Buy
);
```

**insert_batch_orders(const std::vector<OrderInput>& orders) → std::vector<uint64_t>**
- Submit multiple orders atomically
- Parameters: Vector of OrderInput structures
- Returns: Vector of order_ids
- Use for: Basket execution, multi-leg strategies

**insert_array_orders(const OrderInput* orders, size_t count) → std::vector<uint64_t>**
- Submit array of orders (C-style interface)
- More efficient for large batches
- Parameters: Pointer to OrderInput array and count

**insert_basket_order(uint32_t basket_uid, 
                     uint32_t source,
                     const std::string& account_id,
                     Side side,
                     PriceType price_type,
                     PriceLevel price_level,
                     double price_offset,
                     int64_t volume,
                     BasketOrderCalculationMode calc_mode) → uint64_t**
- Execute basket order across multiple instruments
- Parameters:
  - `basket_uid`: Pre-defined basket ID
  - `price_level`: Reference price (Bid1, Ask1, Last, etc.)
  - `price_offset`: Offset from reference price
  - `calc_mode`: Static or Dynamic quantity calculation
- Use for: ETF arbitrage, index replication, portfolio rebalancing

**cancel_order(uint64_t order_id, uint32_t source) → uint64_t**
- Cancel an existing order
- Parameters:
  - `order_id`: Order to cancel
  - `source`: TD adapter location UID
- Returns: Order action ID for tracking
- Use for: Order management, risk control

#### Position Control

**is_book_held() const → bool**
- Check if book persistence is enabled
- Returns: True if positions persist across restarts

**hold_book(bool hold) → void**
- Enable/disable book persistence
- Parameter: `hold` - True to persist, false to discard on exit
- Use for: Temporary strategies that shouldn't affect persistent state

**is_positions_mirrored() const → bool**
- Check if position mirroring is enabled
- Returns: True if strategy mirrors account positions

**hold_positions(bool hold) → void**
- Enable/disable position mirroring from accounts
- Parameter: `hold` - True to mirror, false to track independently
- Use for: Strategies that want independent position tracking

**bypass_accounting(bool bypass) → void**
- Enable/disable automatic bookkeeping
- Parameter: `bypass` - True to skip automatic accounting
- Use for: Strategies managing their own position tracking

#### History Queries

**req_history_order(uint32_t source, const std::string& account_id) → void**
- Request historical orders from broker
- Parameters:
  - `source`: TD adapter location UID
  - `account_id`: Account to query
- Results delivered via `on_history_order()` callbacks

**req_history_trade(uint32_t source, const std::string& account_id) → void**
- Request historical trades from broker
- Parameters same as req_history_order
- Results delivered via `on_history_trade()` callbacks

### 1.3 RuntimeContext Implementation

**File**: `framework/core/src/libkungfu/wingchun/strategy/runtime.cpp`

`RuntimeContext` is the concrete implementation of Context for live trading.

#### Components

**broker::PassiveClient broker_client_**
- Manages broker connections
- Tracks which accounts are ready for trading
- Handles subscriptions to market data
- Filters events based on subscription state

**book::Bookkeeper bookkeeper_**
- Maintains real-time position and asset tracking
- Applies accounting rules automatically
- Syncs with broker-reported positions periodically
- Notified on every order/trade event

**basketorder::BasketOrderEngine basketorder_engine_**
- Manages basket order execution
- Creates child orders for each instrument
- Tracks execution progress
- Handles dynamic recalculation if enabled

**location_map md_locations_**
- Map of subscribed market data sources
- Tracks which instruments subscribed from which MD adapters

**location_map td_locations_**
- Map of enrolled trading accounts
- Tracks which TD adapters strategy can trade through

#### Order Flow Implementation

When strategy calls `insert_order()`:

1. **Validation**: Check if account is ready via `broker_client_.is_ready(source)`
2. **Instrument Type Lookup**: Query instrument type from Bookkeeper's instrument map
3. **OrderInput Creation**: 
   - Generate unique order_id from frame UID
   - Populate all order parameters
   - Set insert_time to current nanosecond timestamp
4. **Journal Write**: Write OrderInput to TD writer journal
5. **Bookkeeper Notification**: Call `bookkeeper_.on_order_input()` to freeze funds
6. **Return**: Return order_id to strategy for tracking

**Order ID Generation**:
```cpp
uint64_t order_id = make_order_id(writer_->uid(), home_->uid());
```
Combines writer UID and home UID to ensure global uniqueness.

#### Cancel Order Logic

When strategy calls `cancel_order()`:

1. **Extract Account**: Decode account location UID from order_id (upper 32 bits XOR home UID)
2. **OrderAction Creation**:
   - Set action_flag to Cancel
   - Copy original order_id
   - Generate unique order_action_id
3. **Journal Write**: Write OrderAction to TD writer
4. **Return**: Return order_action_id for tracking

### 1.4 Runner Orchestration

**File**: `framework/core/src/libkungfu/wingchun/strategy/runner.cpp`

The `Runner` orchestrates strategy execution as an `apprentice` process.

#### Responsibilities

**Multi-Strategy Management**
- Can run multiple strategies in same process
- Each strategy gets own Context instance
- Strategies share broker connections and bookkeeper

**RuntimeContext Creation**
- Creates and configures RuntimeContext for each strategy
- Injects dependencies (broker client, bookkeeper, basket engine)
- Sets up location maps for MD and TD sources

**Event Stream Subscription**
- Subscribes to all relevant journals using RxCpp
- Sets up event routing with filtering
- Manages subscription lifecycle

**Event Dispatching**
- Routes events to appropriate strategy handlers
- Uses RxCpp operators for filtering and transformation
- Ensures thread-safe event delivery

**Startup Synchronization**
- Coordinates with Ledger service for position initialization
- Waits for broker connections before activating strategies
- Handles position mirroring requests

#### Event Routing Pattern

Uses RxCpp reactive streams for declarative event routing:

```cpp
// Route Quote events to strategy's on_quote handler
events_ | is_own<Quote>(broker_client_) | 
    $$(invoke(&Strategy::on_quote, quote, location));

// Route Order events to strategy's on_order handler  
events_ | is_own<Order>(broker_client_) |
    $$(invoke(&Strategy::on_order, order, location));
```

**is_own<> Template**:
- Filters events based on subscription state
- Ensures strategies only receive data for instruments they've subscribed to
- Checks instrument_id and exchange_id against subscription list

**$$ Operator**:
- RxCpp subscription operator
- Invokes strategy method with event data
- Handles error propagation

#### Startup Sequence

**Phase 1: pre_start()**
```cpp
for (auto& strategy : strategies_) {
    strategy->pre_start();
}
```
- Strategies configure accounts and subscriptions
- No events flowing yet
- Strategies call `context->add_account()` and `context->subscribe()`

**Phase 2: enable(context)**
```cpp
context->enable();
```
- Initializes broker client with enrolled accounts
- Sets up bookkeeper with accounting methods
- Configures basket order engine
- Prepares for event reception

**Phase 3: prepare()**
```cpp
context->prepare();
```
- Waits for broker connections to reach Ready state
- Requests positions from Ledger if mirroring enabled
- Sends special requests:
  - `KeepPositionsRequest` - Temporarily save existing positions
  - `ResetBookRequest` - Clear stale book data
  - `MirrorPositionsRequest` - Request position mirroring
  - `AssetRequest` - Request current asset state
  - `PositionRequest` - Request current positions
- Waits for `PositionEnd` signal indicating all positions received

**Phase 4: post_start()**
```cpp
for (auto& strategy : strategies_) {
    strategy->post_start();
}
```
- Activates event routing
- Strategies begin receiving market data and order updates
- Strategies can now place orders

### 1.5 BacktestContext

**File**: `framework/core/src/include/kungfu/wingchun/strategy/backtest.h`

**Current Status**: Stub implementation - all methods return no-ops or zeros.

```cpp
int64_t BacktestContext::now() const { return 0; }
uint64_t BacktestContext::insert_order(...) { return 0; }
bool BacktestContext::cancel_order(...) { return false; }
```

**Intended Functionality**:

The backtest context would need to provide:

1. **Historical Data Replay**
   - Load journal files from historical sessions
   - Replay events in timestamp order
   - Control replay speed (real-time or accelerated)

2. **Simulated Order Matching**
   - Fill simulation engine
   - Support different fill models:
     - Immediate fill at quoted price
     - Partial fill based on volume
     - Slippage modeling
     - Market impact modeling

3. **Virtual Position/PnL Tracking**
   - Maintain virtual books
   - Calculate hypothetical P&L
   - Track performance metrics

4. **Deterministic Timing**
   - Control clock for reproducibility
   - Support time-travel for debugging
   - Pause/resume capability

5. **Performance Metrics**
   - Sharpe ratio
   - Maximum drawdown
   - Win rate
   - Profit factor
   - Average win/loss

**Implementation Gap**: Actual backtesting functionality appears to be implemented elsewhere (likely in a separate backtest runner that replays journal data through strategies). The `BacktestContext` serves as a placeholder interface.

---

## 2. Broker/Market Data Connector System

The broker system provides pluggable adapters for connecting to different trading venues and market data providers. This allows the core system to remain broker-agnostic while supporting unlimited broker integrations.

### 2.1 Extension System Design

**File**: `framework/core/src/include/kungfu/wingchun/extension.h`

The extension system uses pybind11 macros to register broker implementations as Python modules.

#### Extension Registration Macros

**KUNGFU_DEFINE_MD(MarketDataType)**
- Registers a market data connector
- Exposes factory function to create MD instances
- Example: `KUNGFU_DEFINE_MD(XTPMarketData)`

**KUNGFU_DEFINE_TD(TraderType)**
- Registers a trader/order execution connector
- Exposes factory function to create TD instances
- Example: `KUNGFU_DEFINE_TD(XTPTrader)`

**KUNGFU_DEFINE_STRATEGY(StrategyType)**
- Registers a strategy template
- Allows packaging strategies as extensions
- Example: `KUNGFU_DEFINE_STRATEGY(MyStrategy)`

**KUNGFU_DEFINE_SERVICE(ServiceType)**
- Registers a system service
- For background services like basket order engines
- Example: `KUNGFU_DEFINE_SERVICE(BasketService)`

#### Extension Loading Process

1. **Discovery**: Extensions discovered via `getExtensionDirs()` utility
2. **Build**: Extension compiled as Python module (.pyd on Windows, .so on Linux/macOS)
3. **Packaging**: Built extensions copied to `app/kungfu-extensions/` during packaging
4. **Loading**: At runtime, extensions loaded via Python import or dlopen
5. **Registration**: Pybind11 module initialization registers factories
6. **Instantiation**: Instances created per account configuration

#### Extension Configuration Schema

Each extension has a `package.json` with `kungfuConfig` metadata:

```json
{
  "kungfuConfig": {
    "key": "xtp",
    "name": "XTP",
    "config": {
      "td": {
        "type": ["stock"],
        "settings": [
          {
            "key": "account_id",
            "type": "str",
            "required": true,
            "primary": true
          },
          {
            "key": "password",
            "type": "password"
          },
          {
            "key": "ip",
            "type": "str",
            "required": true
          },
          {
            "key": "port",
            "type": "int",
            "required": true
          }
        ]
      },
      "md": {
        "type": ["stock"],
        "settings": [
          {
            "key": "ip",
            "type": "str",
            "required": true
          },
          {
            "key": "port",
            "type": "int",
            "required": true
          }
        ]
      }
    },
    "language": {
      "zh-CN": {
        "name": "中泰证券XTP"
      },
      "en-US": {
        "name": "XTP Broker"
      }
    }
  },
  "kungfuBuild": {
    "cpp": {
      "target": "bind/python",
      "links": {
        "windows": ["xtptraderapi", "xtpquoteapi"],
        "linux": ["xtptraderapi", "xtpquoteapi"]
      }
    }
  }
}
```

**Configuration Fields**:
- `key`: Unique extension identifier
- `name`: Display name
- `config.td`: Trader configuration schema
- `config.md`: Market data configuration schema
- `config.settings`: Array of setting definitions with:
  - `key`: Setting name
  - `type`: Data type (str, int, float, password)
  - `required`: Whether setting is mandatory
  - `primary`: Whether this identifies the account
- `language`: Localized names
- `kungfuBuild.cpp.links`: External libraries to link

### 2.2 Broker Base Classes

#### BrokerVendor

**File**: `framework/core/src/include/kungfu/wingchun/broker/broker.h`

Abstract base class for broker processes. Extends `apprentice` to integrate with the process model.

**Responsibilities**:
- Manage broker lifecycle (start, running, exit)
- Provide `BrokerService` instance for business logic
- Handle broker state notifications
- Coordinate with master process

**Key Methods**:
```cpp
virtual void on_start() override;
virtual void on_exit() override;
virtual void on_trading_day(int64_t current_nano, int32_t trading_day) override;
```

**Lifecycle**:
1. Master spawns broker apprentice process
2. BrokerVendor::on_start() called
3. Creates BrokerService instance
4. BrokerService initializes vendor API
5. On login success, updates state to Ready
6. Process runs until shutdown signal
7. BrokerVendor::on_exit() called for cleanup

#### BrokerService

Base class for broker business logic.

**Responsibilities**:
- Maintain broker state machine
- Provide write access to journals
- Timer management
- Configuration access
- Vendor API integration

**Broker State Machine**:
```
Pending → Idle → DisConnected → Connected → LoggedIn → Ready
                                       ↓
                                   LoginFailed
```

**State Transitions**:
- `Pending`: Initial state, preparing to connect
- `Idle`: Not connected, waiting for trigger
- `DisConnected`: Connection lost
- `Connected`: TCP connection established
- `LoggedIn`: Successfully authenticated
- `Ready`: Ready for trading (final state)
- `LoginFailed`: Authentication failed (terminal state)

**Key Methods**:
```cpp
void update_broker_state(BrokerState state);
writer_ptr get_writer(uint32_t dest);
void add_timer(int64_t interval, std::function<void()> callback);
const std::string& get_config(const std::string& key);
```

### 2.3 Market Data Adapter

**File**: `framework/core/src/include/kungfu/wingchun/broker/marketdata.h`

Interface for market data connectors. Implementations connect to broker/exchange market data APIs and publish Quote/Tree/Entrust/Transaction data.

#### Interface Methods

**subscribe(const vector<InstrumentKey>& instruments) → bool**
- Subscribe to market data for specified instruments
- Called when strategies request subscriptions
- Instruments accumulated until `try_subscribe()` called
- Returns: True if subscription successful

**unsubscribe(const vector<InstrumentKey>& instruments) → bool**
- Unsubscribe from market data
- Less commonly used (most strategies subscribe once at startup)

**subscribe_custom(const CustomSubscribe& custom) → bool**
- Subscribe with custom filters
- Supports market type, instrument type, data type filtering
- Used for specialized subscriptions (e.g., only futures, only transactions)

**subscribe_all() → bool** (Optional)
- Subscribe to entire market
- Useful for market-wide strategies
- May be rejected by brokers due to bandwidth constraints

#### Subscription Workflow

1. **Accumulation Phase**:
   - Strategies call `context->subscribe(instruments)`
   - RuntimeContext writes InstrumentKey to journal
   - MD adapter receives and accumulates in `instruments_to_subscribe_`

2. **Subscription Trigger**:
   - When broker state becomes Ready
   - MD adapter calls `try_subscribe()` with accumulated instruments

3. **API Subscription**:
   - MD adapter converts InstrumentKey to broker-specific format
   - Calls broker API subscribe method
   - Waits for acknowledgment

4. **Data Publication**:
   - Broker pushes market data via callbacks
   - MD adapter converts to Longfist format (Quote, Tree, etc.)
   - Writes to MD journal for strategies to consume

#### Example: XTP Market Data Implementation

```cpp
class XTPMarketData : public MarketData {
private:
    XTP::API::QuoteApi* api_;
    
public:
    bool subscribe(const vector<InstrumentKey>& instruments) override {
        // Accumulate instruments
        instruments_to_subscribe_.insert(
            instruments_to_subscribe_.end(),
            instruments.begin(),
            instruments.end()
        );
        return true;
    }
    
    bool try_subscribe() {
        // Convert to XTP format
        vector<const char*> xtp_instruments;
        for (auto& inst : instruments_to_subscribe_) {
            xtp_instruments.push_back(inst.instrument_id.data());
        }
        
        // Subscribe via XTP API
        int result = api_->SubscribeMarketData(
            xtp_instruments.data(),
            xtp_instruments.size()
        );
        
        return result == 0;
    }
    
    // XTP callback - invoked when quote received
    void OnDepthMarketData(XTPMD* md) {
        // Convert XTP format to Longfist Quote
        Quote quote;
        strncpy(quote.instrument_id, md->ticker, INSTRUMENT_ID_LEN);
        quote.last_price = md->last_price;
        quote.volume = md->total_volume_trade;
        // ... copy all fields
        
        // Write to journal
        writer_->write(quote);
    }
};
```

### 2.4 Trader Adapter

**File**: `framework/core/src/include/kungfu/wingchun/broker/trader.h`

Interface for order execution connectors. Implementations connect to broker trading APIs and handle order placement, cancellation, and execution reporting.

#### Interface Methods

**insert_order(const event_ptr<OrderInput>& order_input) → bool**
- Execute an order
- Called when strategy places order
- Must convert OrderInput to broker format
- Must write Order acknowledgment to journal
- Returns: True if order accepted by broker

**cancel_order(const event_ptr<OrderAction>& order_action) → bool**
- Cancel an existing order
- Called when strategy requests cancellation
- Must map Kungfu order_id to broker order ID
- Must write OrderAction acknowledgment
- Returns: True if cancellation accepted

**req_position() → bool**
- Request current positions from broker
- Called during startup synchronization
- Should write Position records followed by PositionEnd
- Returns: True if request sent

**req_account() → bool**
- Request current asset state from broker
- Called during startup synchronization
- Should write Asset record
- Returns: True if request sent

**req_order_trade() → bool**
- Request outstanding orders and trades
- Called for order recovery after restart
- Should write Order and Trade records for incomplete orders
- Returns: True if request sent

**req_history_order(const event_ptr<HistoryQuery>& query) → bool** (Optional)
- Query historical orders
- Supports date range queries
- Results delivered via on_history_order callbacks
- Returns: True if query sent

**req_history_trade(const event_ptr<HistoryQuery>& query) → bool** (Optional)
- Query historical trades
- Similar to req_history_order
- Returns: True if query sent

#### Internal State Management

**OrderMap orders_**
- Maps order_id → Order state
- Tracks all active orders
- Updated on every order event
- Used for order recovery on restart

**OrderActionMap actions_**
- Maps order_action_id → OrderAction state
- Tracks pending cancellations
- Cleared when acknowledgment received

**TradeMap trades_**
- Maps trade_id → Trade record
- Tracks all executions
- Used for deduplication (prevent double-processing)

**block_messages_**
- Stores block trade information
- Linked to orders via block_id

**order_inputs_**
- Tracks batch order submissions
- Maps strategy UID → list of OrderInputs
- Used for batch order status tracking

#### Risk Management Features

**Self-Deal Detection** (`self_deal_detect_`)
- Detects when strategy trades against itself
- Prevents accidental wash trades
- Configurable per strategy

**Order Recovery** (`recover()`)
- Rebuilds order state after restart
- Queries broker for incomplete orders
- Maps broker order IDs back to Kungfu order_ids
- Essential for fault tolerance

**Asset/Position Sync Enablement**
- Flags to enable periodic sync requests
- `enable_asset_sync()`: Request asset updates every minute
- `enable_positions_sync()`: Request position updates every minute
- Prevents drift between local and broker state

### 2.5 Client Connection Management

**File**: `framework/core/src/include/kungfu/wingchun/broker/client.h`

The Client hierarchy manages connections between components (strategies, brokers, services).

#### Resume Policies

Control where to resume reading from journal after restart. Critical for preventing duplicate processing and ensuring continuity.

**StatelessResumePolicy**
- Resume from broker checkin time
- Used for: System services that don't maintain state
- Rationale: Services can reprocess from when broker became available

**ContinuousResumePolicy**
- Resume from last active time
- Used for: Components that need continuous data
- Rationale: No gaps in data processing

**IntradayResumePolicy**
- Resume from max(last_active_time, today_start)
- Used for: Strategies
- Rationale: Strategies care about current day's data, but also need any missed data from earlier today

**FromNowResumePolicy**
- Resume from current time
- Used for: PassiveClient by default
- Rationale: Only care about new data going forward

#### Client Types

**AutoClient**

Automatically connects to ALL brokers and strategies without explicit enrollment.

**Characteristics**:
- Connects MD and TD locations unconditionally
- Does NOT issue subscriptions (assumes all data is relevant)
- Used by: Ledger, Risk, Watcher services
- Resume policy: Typically StatelessResumePolicy

**Use Case**: System services that need to see everything happening in the system.

**SilentAutoClient**

Extends AutoClient but suppresses renew/sync operations.

**Characteristics**:
- Same as AutoClient plus:
- Does not send instrument subscriptions to MD adapters
- Does not request asset/position sync from TD adapters
- Assumes all seen instruments are already subscribed

**Use Case**: Monitoring services that observe but don't interact.

**PassiveClient**

Only connects to explicitly enrolled accounts/MD sources.

**Characteristics**:
- Tracks subscriptions per MD location
- Issues subscriptions when brokers become ready
- Supports `subscribe_all()` with filtering
- Used by: Strategies
- Resume policy: FromNowResumePolicy or IntradayResumePolicy

**Subscription Filtering**:
```cpp
subscribe_all(
    MarketType::SSE,                    // Only Shanghai Stock Exchange
    SubscribeInstrumentType::Stock,     // Only stocks
    SubscribeDataType::Snapshot         // Only Level-1 snapshots
);
```

**Use Case**: Strategies that want selective data consumption to reduce processing load.

#### Connection Flow

1. **Registration Detection**:
   - Client receives `Register` event for new broker
   - Extracts location UID, category, mode

2. **Resume Time Calculation**:
   - Based on resume policy
   - Queries session history for last activity

3. **Permission Request**:
   - Calls `request_read_from(broker_uid, resume_time)`
   - Calls `request_write_to(destinations)` if needed

4. **State Monitoring**:
   - Monitors `BrokerStateUpdate` messages
   - Waits for state to reach `Ready`

5. **On Ready**:
   - **For MD**: Calls `renew()` to send accumulated instrument keys
   - **For TD**: Calls `sync()` to request asset/position/order data

6. **Active Connection**:
   - Begins receiving events from broker
   - Routes events to subscribers

### 2.6 XTP Trader Implementation Example

**File**: `extensions/xtp/src/python/xtp/trader_xtp.cpp`

Demonstrates real-world broker integration with XTP (中泰证券).

#### Login Process

```cpp
bool XTPTrader::login() {
    // Create XTP Trader API instance
    api_ = XTP::API::TraderApi::CreateTraderApi(
        client_id_,
        runtime_folder_.c_str()
    );
    
    // Set callbacks
    api_->RegisterSpi(this);
    
    // Login to XTP
    session_id_ = api_->Login(
        ip_.c_str(),
        port_,
        account_id_.c_str(),
        password_.c_str(),
        protocol_
    );
    
    if (session_id_ > 0) {
        update_broker_state(BrokerState::LoggedIn);
        // Wait for OnConnected callback
        return true;
    } else {
        update_broker_state(BrokerState::LoginFailed);
        return false;
    }
}

// XTP callback - connection established
void XTPTrader::OnConnected() {
    update_broker_state(BrokerState::Connected);
}

// XTP callback - login response
void XTPTrader::OnLoginResponse(XTPLoginResponse* rsp) {
    if (rsp->error_id == 0) {
        update_broker_state(BrokerState::Ready);
        SPDLOG_INFO("XTP login successful");
    } else {
        update_broker_state(BrokerState::LoginFailed);
        SPDLOG_ERROR("XTP login failed: {}", rsp->error_msg);
    }
}
```

#### Order Insertion Workflow

```cpp
bool XTPTrader::insert_order(const event_ptr<OrderInput>& order_input) {
    // Convert Kungfu OrderInput to XTP format
    XTPOrderInsert xtp_order;
    memset(&xtp_order, 0, sizeof(xtp_order));
    
    strncpy(xtp_order.ticker, order_input->instrument_id.data(), 16);
    xtp_order.market = to_xtp_market(order_input->exchange_id.data());
    xtp_order.price = order_input->limit_price;
    xtp_order.quantity = order_input->volume;
    xtp_order.side = to_xtp_side(order_input->side);
    xtp_order.price_type = to_xtp_price_type(order_input->price_type);
    
    // Submit to XTP
    uint64_t order_xtp_id = api_->InsertOrder(&xtp_order, session_id_);
    
    if (order_xtp_id > 0) {
        // Map Kungfu order_id ↔ XTP order_xtp_id
        order_id_map_[order_input->order_id] = order_xtp_id;
        xtp_id_map_[order_xtp_id] = order_input->order_id;
        
        // Write Order with Pending status
        Order order;
        order.order_id = order_input->order_id;
        strncpy(order.external_order_id, std::to_string(order_xtp_id).c_str(), 32);
        order.status = OrderStatus::Pending;
        order.insert_time = order_input->insert_time;
        // ... copy other fields
        
        writer_->write(order);
        
        return true;
    } else {
        // Write Order with Error status
        Order order;
        order.order_id = order_input->order_id;
        order.status = OrderStatus::Error;
        order.error_id = api_->GetLastError();
        strncpy(order.error_msg, api_->GetErrorMsg(), 256);
        
        writer_->write(order);
        
        return false;
    }
}
```

#### Order Updates (OnOrderEvent)

```cpp
void XTPTrader::OnOrderEvent(XTPOrderInfo* order_info) {
    // Lookup Kungfu order_id from XTP order_xtp_id
    auto it = xtp_id_map_.find(order_info->order_xtp_id);
    if (it == xtp_id_map_.end()) {
        SPDLOG_WARN("Unknown XTP order: {}", order_info->order_xtp_id);
        return;
    }
    
    uint64_t order_id = it->second;
    
    // Update order state
    Order order;
    order.order_id = order_id;
    strncpy(order.external_order_id, 
            std::to_string(order_info->order_xtp_id).c_str(), 32);
    order.status = to_kungfu_status(order_info->order_status);
    order.volume_left = order_info->quantity_left;
    order.update_time = current_time_nanos();
    
    // Handle errors
    if (order_info->error_id != 0) {
        order.error_id = order_info->error_id;
        strncpy(order.error_msg, order_info->error_msg, 256);
    }
    
    // Write updated Order to journal
    writer_->write(order);
    
    // Update internal state
    orders_[order_id] = order;
}
```

#### Trade Execution (OnTradeEvent)

```cpp
void XTPTrader::OnTradeEvent(XTPTradeReport* trade_info) {
    // Deduplicate by exec_id to prevent double-processing
    std::string exec_id = trade_info->exec_id;
    if (processed_trades_.count(exec_id)) {
        SPDLOG_WARN("Duplicate trade: {}", exec_id);
        return;
    }
    processed_trades_.insert(exec_id);
    
    // Lookup Kungfu order_id
    auto it = xtp_id_map_.find(trade_info->order_xtp_id);
    if (it == xtp_id_map_.end()) {
        return;
    }
    
    uint64_t order_id = it->second;
    
    // Create Trade record
    Trade trade;
    trade.trade_id = make_trade_id(writer_->uid());
    trade.order_id = order_id;
    strncpy(trade.external_order_id,
            std::to_string(trade_info->order_xtp_id).c_str(), 32);
    strncpy(trade.external_trade_id, trade_info->exec_id, 32);
    trade.trade_time = trade_info->trade_time;
    trade.price = trade_info->price;
    trade.volume = trade_info->quantity;
    trade.side = to_kungfu_side(trade_info->side);
    
    // Calculate commission
    trade.commission = trade_info->fee;
    
    // Write Trade to journal
    writer_->write(trade);
    
    // Update order's volume_left and status
    Order& order = orders_[order_id];
    order.volume_left -= trade.volume;
    if (order.volume_left == 0) {
        order.status = OrderStatus::Filled;
    } else {
        order.status = OrderStatus::PartialFilledActive;
    }
    order.update_time = current_time_nanos();
    
    // Write updated Order
    writer_->write(order);
}
```

#### Position/Account Sync

```cpp
bool XTPTrader::req_position() {
    // Request positions from XTP
    api_->QueryPositions(session_id_);
    return true;
}

// XTP callback - position data
void XTPTrader::OnQueryPosition(XTPQueryStkRsp* position, 
                                 XTPRequestInfo* request_info, 
                                 bool is_last) {
    if (position) {
        // Convert to Longfist Position
        Position pos;
        strncpy(pos.instrument_id, position->ticker, 32);
        strncpy(pos.exchange_id, to_kungfu_exchange(position->market), 16);
        pos.direction = position->position_direction == XTP_POSITION_DIRECTION_LONG 
                       ? Direction::Long : Direction::Short;
        pos.volume = position->total_qty;
        pos.yesterday_volume = position->yesterday_position;
        pos.avg_open_price = position->avg_price;
        pos.last_price = position->market_value / position->total_qty;
        pos.update_time = current_time_nanos();
        
        // Write to journal
        writer_->write(pos);
    }
    
    if (is_last) {
        // Write PositionEnd marker
        PositionEnd pos_end;
        pos_end.holder_uid = holder_uid_;
        writer_->write(pos_end);
        
        // Enable position sync
        enable_positions_sync();
    }
}

bool XTPTrader::req_account() {
    // Request account assets from XTP
    api_->QueryAsset(session_id_);
    return true;
}

// XTP callback - asset data
void XTPTrader::OnQueryAsset(XTPQueryAssetRsp* asset, 
                              XTPRequestInfo* request_info) {
    if (asset) {
        // Convert to Longfist Asset
        Asset ast;
        ast.avail = asset->buyable_amount;
        ast.market_value = asset->market_value;
        ast.static_equity = asset->total_asset;
        ast.dynamic_equity = asset->total_asset;
        ast.frozen_cash = asset->freeze_amount;
        ast.update_time = current_time_nanos();
        
        // Write to journal
        writer_->write(ast);
        
        // Enable asset sync
        enable_asset_sync();
    }
}
```

#### Recovery Mechanism

```cpp
void XTPTrader::on_recover() {
    // Rebuild order_id mappings from persisted external_order_id
    auto orders = reader_->read_all<Order>();
    for (auto& order : orders) {
        if (order.status != OrderStatus::Filled && 
            order.status != OrderStatus::Cancelled) {
            
            uint64_t order_xtp_id = std::stoull(order.external_order_id);
            order_id_map_[order.order_id] = order_xtp_id;
            xtp_id_map_[order_xtp_id] = order.order_id;
            orders_[order.order_id] = order;
        }
    }
    
    SPDLOG_INFO("Recovered {} outstanding orders", orders_.size());
}

bool XTPTrader::req_order_trade() {
    // Query incomplete orders from previous session
    api_->QueryOrders(session_id_);
    return true;
}
```

---

## 3. Position Tracking & Risk Management

The position tracking system maintains real-time views of account and strategy positions, applying instrument-specific accounting rules and reconciling with broker-reported state.

### 3.1 Book Structure

**File**: `framework/core/src/include/kungfu/wingchun/book/book.h`

The `Book` represents a complete account or strategy state in memory.

#### Components

```cpp
struct Book {
    const CommissionMap &commissions;   // Fee schedules by product hash
    const InstrumentMap &instruments;   // Instrument definitions by hash
    
    Asset asset;                        // Current asset state
    AssetMargin asset_margin;           // Margin account details (if applicable)
    
    PositionMap long_positions;         // Long positions by instrument hash
    PositionMap short_positions;        // Short positions by instrument hash
    
    OrderInputMap order_inputs;         // Pending order inputs (not yet submitted)
    OrderMap orders;                    // Active/completed orders by order_id
    TradeMap trades;                    // Trade history by trade_id
};
```

#### Map Types and Key Conventions

**CommissionMap**: `unordered_map<uint32_t, Commission>`
- Key: `hash_str_32(product_id)` - 32-bit hash of product ID string
- Used for: Looking up commission rates by product

**InstrumentMap**: `unordered_map<uint32_t, Instrument>`
- Key: `hash_instrument(exchange_id, instrument_id)` - Combined hash
- Used for: Fast instrument lookups

**PositionMap**: `unordered_map<uint32_t, Position>`
- Key: Same as InstrumentMap (instrument hash)
- Separate maps for long and short positions
- Positions created lazily on first access

**OrderMap**: `unordered_map<uint64_t, Order>`
- Key: `order_id` (globally unique)
- Tracks all orders ever placed

**TradeMap**: `unordered_map<uint64_t, Trade>`
- Key: `trade_id` (globally unique)
- Tracks all executions

#### Key Operations

**get_position(direction, exchange_id, instrument_id)**
```cpp
Position& Book::get_position(Direction direction,
                              const char* exchange_id,
                              const char* instrument_id) {
    uint32_t hash = hash_instrument(exchange_id, instrument_id);
    PositionMap& positions = (direction == Direction::Long) 
                             ? long_positions : short_positions;
    
    // Lazy creation if doesn't exist
    if (positions.find(hash) == positions.end()) {
        Position pos;
        pos.direction = direction;
        strncpy(pos.instrument_id, instrument_id, 32);
        strncpy(pos.exchange_id, exchange_id, 16);
        pos.volume = 0;
        pos.yesterday_volume = 0;
        // ... initialize all fields to zero
        positions[hash] = pos;
    }
    
    return positions[hash];
}
```

**has_long_position_volume(exchange_id, instrument_id)**
```cpp
bool Book::has_long_position_volume(const char* exchange_id,
                                     const char* instrument_id) {
    uint32_t hash = hash_instrument(exchange_id, instrument_id);
    auto it = long_positions.find(hash);
    return (it != long_positions.end() && it->second.volume > 0);
}
```

**mirror_position_from(other_book)**
```cpp
void Book::mirror_position_from(const Book& other) {
    // Reset current positions
    long_positions.clear();
    short_positions.clear();
    
    // Copy from other book
    for (auto& [hash, position] : other.long_positions) {
        long_positions[hash] = position;
    }
    for (auto& [hash, position] : other.short_positions) {
        short_positions[hash] = position;
    }
    
    // Recalculate assets
    update();
}
```

**update()** - Recalculate Asset from Positions
```cpp
void Book::update() {
    double market_value = 0;
    double unrealized_pnl = 0;
    
    // Calculate market value and P&L for all positions
    for (auto& [hash, position] : long_positions) {
        if (position.volume > 0) {
            double instrument_value = position.volume * 
                                      position.last_price *
                                      get_exchange_rate(position);
            market_value += instrument_value;
            
            double cost_basis = position.volume * 
                               position.avg_open_price *
                               get_exchange_rate(position);
            unrealized_pnl += (instrument_value - cost_basis);
        }
    }
    
    // Short positions have opposite P&L
    for (auto& [hash, position] : short_positions) {
        if (position.volume > 0) {
            double instrument_value = position.volume * 
                                      position.last_price *
                                      get_exchange_rate(position);
            market_value += instrument_value;
            
            // Short profit when price goes down
            double cost_basis = position.volume * 
                               position.avg_open_price *
                               get_exchange_rate(position);
            unrealized_pnl += (cost_basis - instrument_value);
        }
    }
    
    // Update asset
    asset.market_value = market_value;
    asset.unrealized_pnl = unrealized_pnl;
    asset.dynamic_equity = asset.static_equity + 
                          asset.realized_pnl + 
                          unrealized_pnl;
}
```

### 3.2 Accounting Methods

**File**: `framework/core/src/include/kungfu/wingchun/book/accounting.h`

Polymorphic accounting rules by instrument type. Different instruments have different settlement rules, margin requirements, and fee structures.

#### Default Setup

```cpp
// In Bookkeeper constructor
accounting_methods_[InstrumentType::Stock] = make_shared<StockAccountingMethod>();
accounting_methods_[InstrumentType::Bond] = make_shared<StockAccountingMethod>();
accounting_methods_[InstrumentType::Fund] = make_shared<StockAccountingMethod>();
accounting_methods_[InstrumentType::TechStock] = make_shared<StockAccountingMethod>();
accounting_methods_[InstrumentType::Index] = make_shared<StockAccountingMethod>();

accounting_methods_[InstrumentType::Future] = make_shared<FutureAccountingMethod>();
accounting_methods_[InstrumentType::StockOption] = make_shared<FutureAccountingMethod>();
accounting_methods_[InstrumentType::Warrant] = make_shared<FutureAccountingMethod>();
accounting_methods_[InstrumentType::Iopt] = make_shared<FutureAccountingMethod>();

accounting_methods_[InstrumentType::Repo] = make_shared<RepoAccountingMethod>();
accounting_methods_[InstrumentType::Crypto] = make_shared<CryptoAccountingMethod>();
```

#### Accounting Method Interface

```cpp
class AccountingMethod {
public:
    virtual void apply_quote(Book& book, const Quote& quote) = 0;
    virtual void apply_order_input(Book& book, const OrderInput& order_input) = 0;
    virtual void apply_order(Book& book, const Order& order) = 0;
    virtual void apply_trade(Book& book, const Trade& trade) = 0;
    virtual void update_position(Book& book, Position& position) = 0;
};
```

#### StockAccountingMethod

**Characteristics**:
- T+1 settlement (can't sell same-day purchases)
- No margin for long positions (fully paid)
- Short selling restricted (requires special account)
- Commission typically by amount (percentage of turnover)

**apply_trade Implementation**:
```cpp
void StockAccountingMethod::apply_trade(Book& book, const Trade& trade) {
    Position& position = book.get_position(
        trade.side == Side::Buy ? Direction::Long : Direction::Short,
        trade.exchange_id.data(),
        trade.instrument_id.data()
    );
    
    if (trade.side == Side::Buy) {
        // Buying: increase position, update avg price
        double total_cost = position.volume * position.avg_open_price +
                           trade.volume * trade.price;
        position.volume += trade.volume;
        position.avg_open_price = total_cost / position.volume;
        
        // Deduct cash
        book.asset.avail -= (trade.volume * trade.price + trade.commission);
        book.asset.frozen_cash -= (trade.volume * trade.frozen_price);
        
    } else {
        // Selling: decrease position
        position.volume -= trade.volume;
        
        // Add cash
        book.asset.avail += (trade.volume * trade.price - trade.commission);
        book.asset.frozen_cash += (trade.volume * trade.frozen_price);
        
        // Calculate realized P&L
        double cost_basis = trade.volume * position.avg_open_price;
        double proceeds = trade.volume * trade.price;
        book.asset.realized_pnl += (proceeds - cost_basis - trade.commission);
    }
    
    position.position_cost_price = position.avg_open_price;
}
```

#### FutureAccountingMethod

**Characteristics**:
- Mark-to-market daily settlement
- Margin required for both long and short
- T+0 trading (can close same day)
- Different commission for open vs close
- Close today vs close yesterday matters

**apply_trade Implementation**:
```cpp
void FutureAccountingMethod::apply_trade(Book& book, const Trade& trade) {
    Position& position = book.get_position(
        trade.side == Side::Buy ? Direction::Long : Direction::Short,
        trade.exchange_id.data(),
        trade.instrument_id.data()
    );
    
    // Get instrument for margin calculation
    auto& instrument = book.instruments[
        hash_instrument(trade.exchange_id.data(), trade.instrument_id.data())
    ];
    
    if (trade.offset == Offset::Open) {
        // Opening position: increase volume
        double total_cost = position.volume * position.avg_open_price +
                           trade.volume * trade.price;
        position.volume += trade.volume;
        position.avg_open_price = total_cost / position.volume;
        
        // Freeze margin
        double margin_required = trade.volume * trade.price * 
                                instrument.contract_multiplier *
                                (trade.side == Side::Buy ? 
                                 instrument.long_margin_ratio : 
                                 instrument.short_margin_ratio);
        book.asset.frozen_margin += margin_required;
        book.asset.margin += margin_required;
        
    } else {
        // Closing position: decrease volume
        position.volume -= trade.volume;
        
        // Release margin
        double margin_released = trade.volume * position.avg_open_price *
                                instrument.contract_multiplier *
                                (trade.side == Side::Buy ?
                                 instrument.long_margin_ratio :
                                 instrument.short_margin_ratio);
        book.asset.frozen_margin -= margin_released;
        book.asset.margin -= margin_released;
        
        // Calculate realized P&L
        double cost_basis = trade.volume * position.avg_open_price;
        double proceeds = trade.volume * trade.price;
        
        if (trade.side == Side::Sell) {
            // Closing long: profit if price went up
            book.asset.realized_pnl += (proceeds - cost_basis - trade.commission);
        } else {
            // Closing short: profit if price went down
            book.asset.realized_pnl += (cost_basis - proceeds - trade.commission);
        }
    }
}
```

#### RepoAccountingMethod

**Characteristics**:
- Repurchase agreements
- Accrued interest calculations
- Specific to money market instruments

#### CryptoAccountingMethod

**Characteristics**:
- 24/7 trading (no market hours)
- Different fee structures (often maker/taker)
- No settlement delays
- No position limits

### 3.3 Bookkeeper Engine

**File**: `framework/core/src/include/kungfu/wingchun/book/bookkeeper.h`

Central position and account tracking engine. Maintains Books for all accounts and strategies, applies accounting rules, and syncs with broker-reported state.

#### Core Responsibilities

**1. Maintain Books**
- One book per location (account or strategy)
- Books stored in `books_` map keyed by holder_uid
- Created on-demand when first event received

**2. Apply Accounting**
- Routes events to appropriate accounting method based on instrument type
- Updates positions, assets, orders, trades
- Calculates P&L in real-time

**3. Sync with Brokers**
- Receives periodic sync data from brokers
- Compares broker-reported state with local calculations
- Notifies listeners of discrepancies

**4. Position Mirroring**
- Copies account positions to strategy books
- Weighted-average entry prices if strategy already has positions
- Enables strategies to see consolidated view

#### Event Subscriptions

Bookkeeper subscribes to all relevant events using RxCpp:

```cpp
// Update instrument definitions
events | is(Instrument::tag) >> 
    [this](const event_ptr<Instrument>& e) {
        update_instrument(e);
    };

// Update book on market data (for P&L calculation)
events | is_own<Quote>(client_) >>
    [this](const event_ptr<Quote>& e, const location_ptr& loc) {
        try_update_book(e, loc);
    };

// Apply order input (freeze funds)
events | is(OrderInput::tag) >>
    [this](const event_ptr<OrderInput>& e) {
        apply_order_input(e);
    };

// Apply order updates
events | is(Order::tag) >>
    [this](const event_ptr<Order>& e) {
        apply_order(e);
    };

// Apply trade executions
events | is(Trade::tag) >>
    [this](const event_ptr<Trade>& e) {
        apply_trade(e);
    };

// Sync asset from broker
events | fork<Asset>(SYNC, client_) >>
    [this](const event_ptr<Asset>& e, const location_ptr& loc) {
        try_sync_asset(e, loc);
    };

// Sync position from broker
events | fork<Position>(SYNC, client_) >>
    [this](const event_ptr<Position>& e, const location_ptr& loc) {
        try_sync_position(e, loc);
    };

// End of position sync
events | fork<PositionEnd>(SYNC, client_) >>
    [this](const event_ptr<PositionEnd>& e, const location_ptr& loc) {
        try_sync_position_end(e, loc);
    };
```

#### Sync vs Update Pattern

**Update Path** (dest != SYNC):
- Applied immediately to book
- Represents real-time events
- Examples: Orders, trades, quotes

**Sync Path** (dest == SYNC):
- Stored in replica book
- Compared with current book
- Listeners notified of differences
- Examples: Broker-reported positions/assets

```cpp
void Bookkeeper::try_sync_asset(const event_ptr<Asset>& e, 
                                 const location_ptr& loc) {
    uint32_t holder_uid = loc->uid;
    
    // Store in replica
    replica_assets_[holder_uid] = *e;
    
    // Compare with current
    auto it = books_.find(holder_uid);
    if (it != books_.end()) {
        Book& book = it->second;
        
        // Check for discrepancies
        if (abs(book.asset.avail - e->avail) > 0.01 ||
            abs(book.asset.market_value - e->market_value) > 0.01) {
            
            SPDLOG_WARN("Asset discrepancy for {}: local={}, broker={}",
                       holder_uid, book.asset.avail, e->avail);
            
            // Notify listeners (e.g., strategy)
            notify_asset_sync(holder_uid, book.asset, *e);
        }
    }
}
```

#### Position Mirroring Logic

```cpp
void Bookkeeper::mirror_positions(uint32_t strategy_uid) {
    Book& strategy_book = books_[strategy_uid];
    
    // Reset strategy's positions to zero
    strategy_book.long_positions.clear();
    strategy_book.short_positions.clear();
    
    // For each connected account
    for (auto& [account_uid, account_book] : books_) {
        if (is_account_for_strategy(account_uid, strategy_uid)) {
            
            // Copy account positions to strategy
            for (auto& [hash, position] : account_book.long_positions) {
                if (position.volume > 0) {
                    Position& strategy_pos = strategy_book.get_position(
                        Direction::Long,
                        position.exchange_id.data(),
                        position.instrument_id.data()
                    );
                    
                    // If strategy already has position, weighted-average prices
                    if (strategy_pos.volume > 0) {
                        double total_cost = strategy_pos.volume * strategy_pos.avg_open_price +
                                          position.volume * position.avg_open_price;
                        strategy_pos.volume += position.volume;
                        strategy_pos.avg_open_price = total_cost / strategy_pos.volume;
                    } else {
                        strategy_pos = position;
                    }
                }
            }
            
            // Same for short positions...
        }
    }
    
    // Recalculate strategy book
    strategy_book.update();
}
```

#### Thread Safety

**update_book_mutex_**: Protects concurrent book updates
```cpp
std::mutex update_book_mutex_;

void Bookkeeper::apply_trade(const event_ptr<Trade>& e) {
    std::lock_guard<std::mutex> lock(update_book_mutex_);
    
    // ... apply trade logic
}
```

**Bypass Quote Mode**: Quotes can be batched for performance
```cpp
if (bypass_quote_) {
    // Skip P&L updates on every quote
    // Update only on trades or periodic intervals
    return;
}
```

#### Position Guarding

Prevents stale broker data from overwriting newer local calculations:

```cpp
void Bookkeeper::try_sync_position(const event_ptr<Position>& e,
                                    const location_ptr& loc) {
    uint32_t holder_uid = loc->uid;
    
    // Check if positions are guarded
    if (positions_guarded_) {
        // Find existing position
        auto& positions = (e->direction == Direction::Long) ?
                         books_[holder_uid].long_positions :
                         books_[holder_uid].short_positions;
        
        uint32_t hash = hash_instrument(e->exchange_id.data(),
                                        e->instrument_id.data());
        
        auto it = positions.find(hash);
        if (it != positions.end()) {
            Position& local_position = it->second;
            
            // Reject older broker position update
            if (e->update_time < local_position.update_time) {
                SPDLOG_DEBUG("Rejecting stale position update: broker={}, local={}",
                            e->update_time, local_position.update_time);
                return;
            }
        }
    }
    
    // Apply position update
    // ...
}
```

---

## 4. Ledger & Transaction Tracking

The Ledger service acts as the central source of truth for all trading state, maintaining comprehensive audit trails and performance statistics.

### 4.1 Ledger Service

**File**: `framework/core/src/include/kungfu/wingchun/service/ledger.h`

#### Architecture

```cpp
class Ledger : public apprentice {
private:
    broker::AutoClient broker_client_;   // Auto-connects all brokers
    book::Bookkeeper bookkeeper_;        // Position tracking (bypass_quote mode)
    OrderStatMap order_stats_;           // Latency/performance metrics
    BrokerStateMap broker_states_;       // Connection states
    
public:
    void on_start() override;
    void on_exit() override;
    void setup_events() override;
};
```

**Key Characteristics**:
- Runs as system service (category = SYSTEM)
- Auto-connects to all brokers via AutoClient
- Maintains comprehensive order statistics
- Persists position/asset snapshots
- Provides central query point for state

#### Order Statistics Tracking

Tracks order lifecycle timestamps for performance analysis:

```cpp
struct OrderStat {
    uint64_t order_id;                  // Primary Key
    int64_t md_time;                    // Market data timestamp that triggered order
    int64_t input_time;                 // Strategy order insertion time
    int64_t insert_time;                // TD received order time
    int64_t ack_time;                   // Broker acknowledgment time
    int64_t trade_time;                 // First fill time
    double total_price;                 // Total traded value
    double total_volume;                // Total traded volume
    double avg_price;                   // Volume-weighted average price (VWAP)
};
```

**Update Triggers**:

**On OrderInput**:
```cpp
void Ledger::on_order_input(const event_ptr<OrderInput>& e) {
    OrderStat& stat = order_stats_[e->order_id];
    stat.order_id = e->order_id;
    stat.input_time = e->insert_time;
    
    // Write to journal for persistence
    writer_->write(stat);
}
```

**On Order**:
```cpp
void Ledger::on_order(const event_ptr<Order>& e) {
    OrderStat& stat = order_stats_[e->order_id];
    
    if (e->status == OrderStatus::Submitted) {
        stat.insert_time = e->insert_time;
    } else if (e->status == OrderStatus::Pending) {
        stat.ack_time = e->update_time;
    }
    
    writer_->write(stat);
}
```

**On Trade**:
```cpp
void Ledger::on_trade(const event_ptr<Trade>& e) {
    OrderStat& stat = order_stats_[e->order_id];
    
    // Update VWAP
    stat.total_price += e->price * e->volume;
    stat.total_volume += e->volume;
    stat.avg_price = stat.total_price / stat.total_volume;
    
    // Record first trade time
    if (stat.trade_time == 0) {
        stat.trade_time = e->trade_time;
    }
    
    writer_->write(stat);
}
```

**Latency Metrics Derived**:
- Strategy reaction time: `input_time - md_time`
- System overhead: `insert_time - input_time`
- Broker round-trip: `ack_time - insert_time`
- Time to first fill: `trade_time - input_time`
- Total execution time: `trade_time - md_time`

#### Book Persistence

Writes position/asset snapshots to each location's journal:

```cpp
void Ledger::write_book(int64_t trigger_time,
                        uint32_t account_uid,
                        uint32_t strategy_uid,
                        const Book& data) {
    // Update account book
    write_book(account_uid, data);
    
    // Update strategy book if different
    if (strategy_uid != account_uid) {
        write_book(strategy_uid, data);
    }
}

void Ledger::write_book(uint32_t holder_uid, const Book& data) {
    // Write Asset
    Asset asset = data.asset;
    asset.holder_uid = holder_uid;
    asset.update_time = current_time_nanos();
    writer_->write(asset);
    
    // Write all Positions
    for (auto& [hash, position] : data.long_positions) {
        if (position.volume > 0) {
            Position pos = position;
            pos.holder_uid = holder_uid;
            pos.update_time = current_time_nanos();
            writer_->write(pos);
        }
    }
    for (auto& [hash, position] : data.short_positions) {
        if (position.volume > 0) {
            Position pos = position;
            pos.holder_uid = holder_uid;
            pos.update_time = current_time_nanos();
            writer_->write(pos);
        }
    }
    
    // Write PositionEnd marker
    PositionEnd pos_end;
    pos_end.holder_uid = holder_uid;
    writer_->write(pos_end);
}
```

#### Periodic Sync Requests

Every minute, requests fresh data from brokers:

```cpp
void Ledger::on_start() {
    // ... other setup
    
    // Schedule periodic sync
    add_time_interval(60e9, [this](int64_t nano) {  // 60 seconds in nanos
        request_asset_sync(nano);
        request_position_sync(nano);
    });
}

void Ledger::request_asset_sync(int64_t trigger_time) {
    // Write AssetSync marker
    AssetSync sync;
    sync.trigger_time = trigger_time;
    writer_->write(sync);
}

void Ledger::request_position_sync(int64_t trigger_time) {
    // Write PositionSync marker
    PositionSync sync;
    sync.trigger_time = trigger_time;
    writer_->write(sync);
}
```

**Purpose**:
- Detects drift between local and broker state
- Corrects any discrepancies
- Provides regular audit checkpoints

#### Channel Inspection

Monitors inter-process channels to detect new connections:

```cpp
void Ledger::setup_events() {
    // Monitor channel formation
    events | is(Channel::tag) >>
        [this](const event_ptr<Channel>& e) {
            // Join ledgers to TD→Ledger channels
            if (e->dest_id == this->uid()) {
                join_channel(e->source_id);
            }
        };
}
```

#### Position Management Requests

Handles special requests from strategies:

**KeepPositionsRequest**:
```cpp
void Ledger::on_keep_positions(const event_ptr<KeepPositionsRequest>& e) {
    // Temporarily save strategy positions
    saved_positions_[e->strategy_uid] = 
        bookkeeper_.get_book(e->strategy_uid);
    
    SPDLOG_INFO("Saved positions for strategy {}", e->strategy_uid);
}
```

**RebuildPositionsRequest**:
```cpp
void Ledger::on_rebuild_positions(const event_ptr<RebuildPositionsRequest>& e) {
    // Restore previously saved positions
    auto it = saved_positions_.find(e->strategy_uid);
    if (it != saved_positions_.end()) {
        bookkeeper_.restore_book(e->strategy_uid, it->second);
        saved_positions_.erase(it);
        
        SPDLOG_INFO("Restored positions for strategy {}", e->strategy_uid);
    }
}
```

**MirrorPositionsRequest**:
```cpp
void Ledger::on_mirror_positions(const event_ptr<MirrorPositionsRequest>& e) {
    // Delegate to bookkeeper
    bookkeeper_.mirror_positions(e->strategy_uid);
    
    SPDLOG_INFO("Mirrored positions for strategy {}", e->strategy_uid);
}
```

### 4.2 Complete Order Lifecycle

Tracing an order from strategy submission to final fill:

**Step 1: Strategy Places Order**
```cpp
// In strategy code
uint64_t order_id = context->insert_order(
    "600519", "SSE", td_uid, "account123",
    1800.0, 100, PriceType::Limit, Side::Buy
);
```

**Step 2: RuntimeContext Processes**
- Validates account readiness
- Creates OrderInput with unique order_id
- Writes OrderInput to TD journal
- Notifies Bookkeeper to freeze funds
- Returns order_id to strategy

**Step 3: Ledger Receives OrderInput**
- Creates OrderStat record
- Records input_time
- Writes OrderStat to journal
- Updates strategy book (freezes cash)

**Step 4: TD Adapter Reads OrderInput**
- Converts to broker format
- Submits to broker API
- Receives broker order ID
- Writes Order with status=Pending

**Step 5: Broker Acknowledges**
- TD receives OnOrderEvent callback
- Updates Order status
- Writes updated Order to journal

**Step 6: Ledger Receives Order Update**
- Updates OrderStat with ack_time
- Writes updated OrderStat

**Step 7: Strategy Receives on_order()**
- Notified of order state change
- Can track order progress

**Step 8: Broker Executes Trade**
- Order matches on exchange
- Broker sends OnTradeEvent callback

**Step 9: TD Adapter Processes Trade**
- Creates Trade record
- Updates Order volume_left
- Writes both Trade and updated Order

**Step 10: Ledger Receives Trade**
- Updates OrderStat with trade_time and VWAP
- Applies trade to books
- Updates positions and assets

**Step 11: Bookkeeper Applies Trade**
- Updates position volume and avg price
- Deducts commission from asset
- Recalculates P&L

**Step 12: Strategy Receives on_trade()**
- Notified of execution
- Can update strategy state

**Total Latency**: Typically 100 microseconds to 10 milliseconds depending on broker and network.

### 4.3 State Persistence

All state persisted in Yijinjing journals:

**Page Files** (.page):
- Circular buffers with configurable size
- Organized by category (MD, TD, STRATEGY, SYSTEM)
- Nanosecond timestamps for all events

**Frame Structure**:
```
[frame_header][data]
- gen_time: When frame created
- source: Originating location UID
- dest: Destination location UID
- msg_type: Data type tag
- uid: Unique frame identifier
```

**State Bank**:
- In-memory cache of latest state by type/location
- Enables fast queries without scanning journals
- Updated on every write

**Recovery**:
- On restart, calculate resume_time based on policy
- Read journal from resume_time forward
- Rebuild state from event stream
- Query broker for any missed orders/trades

---

## 5. Backtesting Engine

### 5.1 Current Status

**BacktestContext** is currently a stub implementation:

```cpp
class BacktestContext : public Context {
public:
    int64_t now() const override { return 0; }
    uint64_t insert_order(...) override { return 0; }
    bool cancel_order(...) override { return false; }
    // ... all methods are no-ops
};
```

**Implications**:
- Strategies can compile against BacktestContext
- But no actual backtesting occurs
- Actual backtesting likely implemented elsewhere

### 5.2 Intended Design

Based on the architecture, a complete backtesting system would:

**1. Load Historical Data**
```cpp
class BacktestEngine {
    JournalReader history_reader_;
    
    void load_history(const std::string& session_dir) {
        // Load journal pages from historical session
        history_reader_.load(session_dir);
    }
};
```

**2. Replay Events in Order**
```cpp
void BacktestEngine::replay() {
    while (history_reader_.next()) {
        auto event = history_reader_.current();
        
        // Advance simulated clock
        current_time_ = event->gen_time;
        
        // Dispatch to strategy
        dispatch_event(event);
        
        // Process any pending orders
        match_pending_orders();
    }
}
```

**3. Simulate Order Fills**
```cpp
class FillSimulator {
public:
    enum FillModel {
        IMMEDIATE,      // Fill immediately at quoted price
        PARTIAL,        // Partial fill based on volume
        SLIPPAGE,       // Add slippage to price
        MARKET_IMPACT   // Model market impact
    };
    
    Trade simulate_fill(const OrderInput& order,
                       const Quote& quote,
                       FillModel model) {
        // Implementation depends on model
    }
};
```

**4. Track Virtual Positions**
```cpp
class VirtualBookkeeper {
    Book virtual_book_;
    
    void apply_simulated_trade(const Trade& trade) {
        // Same logic as real bookkeeper
        // But operates on virtual book
    }
};
```

**5. Calculate Performance Metrics**
```cpp
class PerformanceAnalyzer {
public:
    struct Metrics {
        double sharpe_ratio;
        double max_drawdown;
        double win_rate;
        double profit_factor;
        double total_return;
        int total_trades;
    };
    
    Metrics calculate(const Book& final_book,
                     const vector<Trade>& trades) {
        // Calculate all metrics
    }
};
```

### 5.3 Required Implementation

To complete backtesting support:

1. **Historical Data Loader**: Read journal files from past sessions
2. **Fill Simulation Engine**: Multiple fill models with realistic assumptions
3. **Virtual Bookkeeper**: Same accounting as live but for hypothetical trades
4. **Timing Controller**: Deterministic clock, pause/resume, speed control
5. **Performance Analyzer**: Comprehensive metrics calculation
6. **Result Exporter**: Export results for further analysis

---

## 6. Risk Management Features

### 6.1 Built-in Risk Controls

**Self-Deal Detection**:
- Detects when strategy trades against itself
- Prevents accidental wash trades
- Configurable per strategy via `self_deal_detect_` flag

**Fat Finger Checks**:
- Configurable threshold in `kfConfig.json`: `"fatFinger": 0`
- Rejects orders with prices far from market
- Prevents catastrophic typos

**Position Limits**:
- Enforced by Bookkeeper
- Can set maximum position size per instrument
- Prevents excessive concentration

**Margin Requirements**:
- Calculated automatically for futures
- Checked before order submission
- Prevents margin violations

**Commission Tracking**:
- Automatically calculated on every trade
- Tracked in Asset and Trade records
- Enables accurate P&L calculation

### 6.2 Risk Settings

**RiskSetting Structure**:
```cpp
struct RiskSetting {
    uint32_t location_uid;              // Per location
    category cat;
    std::string group;
    std::string name;
    mode md;
    std::string value;                  // Risk parameter
};
```

**Examples**:
- Max position size per instrument
- Max daily loss limit
- Max order size
- Max leverage ratio

**Dynamic Updates**:
- Risk settings can be updated at runtime
- Applied immediately to new orders
- Existing positions unaffected

---

## 7. Basket Order Engine

### 7.1 Basket Order Management

**File**: `framework/core/src/include/kungfu/wingchun/basketorder/basketorderengine.h`

Supports executing orders across multiple instruments simultaneously.

#### Basket Types

**Custom Baskets**:
- User-defined groups of instruments
- Arbitrary quantities or proportions
- Use case: Portfolio rebalancing, sector rotation

**ETF Baskets**:
- Matches ETF constituent weights
- Used for ETF arbitrage
- Quantities based on ETF creation/redemption units

#### Volume Types

**Quantity-Based**:
- Fixed number of shares/contracts per instrument
- Example: Buy 100 shares of each stock in basket

**Proportion-Based**:
- Percentage allocation across instruments
- Example: 40% stock A, 30% stock B, 30% stock C
- Quantities calculated based on total order value

#### Calculation Modes

**Static**:
- Quantities fixed at order creation
- Doesn't change even if prices move
- Simpler, predictable execution

**Dynamic**:
- Quantities recalculated based on current prices
- Maintains target proportions despite price changes
- Better for proportion-based baskets

### 7.2 Basket Execution

**Execution Process**:

1. **Basket Definition**:
   ```cpp
   Basket basket;
   basket.id = 1;
   basket.name = "Tech Stocks";
   basket.volume_type = BasketVolumeType::Quantity;
   basket.total_amount = 100;  // 100 shares each
   
   BasketInstrument inst1;
   inst1.basket_uid = 1;
   strncpy(inst1.instrument_id, "600519", 32);
   inst1.volume = 100;
   
   // ... add more instruments
   ```

2. **Order Submission**:
   ```cpp
   uint64_t basket_order_id = context->insert_basket_order(
       1,              // basket_uid
       td_uid,         // source
       "account123",   // account
       Side::Buy,      // side
       PriceType::Limit,
       PriceLevel::Bid1,  // reference price
       -0.01,          // price offset (bid1 - 0.01)
       100,            // total quantity
       BasketOrderCalculationMode::Static
   );
   ```

3. **Child Order Creation**:
   - BasketOrderEngine creates individual OrderInput for each instrument
   - All child orders linked to parent basket order via parent_id
   - Prices calculated from reference level + offset

4. **Parallel Submission**:
   - All child orders submitted simultaneously
   - Each tracked independently

5. **Progress Tracking**:
   - BasketOrder status updated as child orders fill
   - Status: Pending → PartialFilled → Filled

6. **Completion**:
   - When all child orders complete, basket order marked Filled
   - Strategy notified via on_order() callbacks

---

## 8. Bar Data Service

**File**: `framework/core/src/include/kungfu/wingchun/service/bar.h`

Generates OHLCV bars from tick data for technical analysis.

### Functionality

**Bar Generation**:
- Aggregates Quote/Transaction data into bars
- Configurable time intervals (1min, 5min, 15min, 1hour, 1day)
- Calculates OHLCV for each period

**Bar Structure**:
```cpp
struct Bar {
    int64_t start_time;     // Bar start timestamp
    int64_t end_time;       // Bar end timestamp
    double open;            // First price in period
    double high;            // Highest price in period
    double low;             // Lowest price in period
    double close;           // Last price in period
    int64_t volume;         // Total volume in period
    int32_t tick_count;     // Number of ticks in period
};
```

**Calculation**:
- **Open**: First quote's last_price in period
- **High**: Maximum last_price in period
- **Low**: Minimum last_price in period
- **Close**: Last quote's last_price in period
- **Volume**: Sum of volume changes
- **tick_count**: Number of quotes received

**Usage**:
- Technical indicator calculation (MA, MACD, RSI, etc.)
- Chart display
- Lower-frequency strategy inputs

---

## 9. System Services

### 9.1 Watcher Service

**Purpose**: Monitors system health and component status.

**Responsibilities**:
- Track broker connection states
- Monitor strategy health (via StrategyStateUpdate)
- Detect stalled components
- Alert on anomalies

**Implementation**:
- Subscribes to Register/Deregister events
- Monitors BrokerStateUpdate messages
- Tracks last activity time per component
- Generates alerts if component inactive too long

### 9.2 Risk Service

**Purpose**: Real-time risk monitoring and enforcement.

**Responsibilities**:
- Monitor position limits
- Enforce order size limits
- Track portfolio-level risk metrics
- Halt trading if risk limits breached

**Implementation**:
- Subscribes to all Order and Trade events
- Maintains real-time risk dashboard
- Can intercept orders before submission
- Configurable risk rules per strategy/account

---

## 10. Example Strategies

### 10.1 Python Strategy Example

**Directory**: `examples/strategy-python-101/`

**Purpose**: Demonstrates basic Python strategy implementation.

**Key Features**:
- Quote event handling
- Random order generation (for demonstration)
- Basic order management
- Access to numpy/pandas

**Code Pattern**:
```python
from kungfu.wingchun.strategy import Strategy

class MyStrategy(Strategy):
    def on_quote(self, quote, location):
        # React to market data
        if should_buy(quote):
            self.context.insert_order(
                quote.instrument_id,
                quote.exchange_id,
                td_uid,
                account_id,
                quote.ask_price[0],
                100,
                PriceType.Limit,
                Side.Buy
            )
    
    def on_order(self, order, location):
        # Track order status
        print(f"Order {order.order_id} status: {order.status}")
    
    def on_trade(self, trade, location):
        # React to fills
        print(f"Filled {trade.volume} @ {trade.price}")
```

### 10.2 C++ Strategy Example

**Directory**: `examples/strategy-cpp-101/`

**Purpose**: Demonstrates high-performance C++ strategy implementation.

**Key Features**:
- Direct access to context
- Compile-time type safety
- Higher performance than Python
- Suitable for HFT strategies

**Code Pattern**:
```cpp
#include <kungfu/wingchun/strategy/strategy.h>

class MyStrategy : public Strategy {
public:
    void on_quote(const Quote& quote, const location_ptr& location) override {
        SPDLOG_INFO("on quote: {}", quote.to_string());
        
        // Strategy logic here
        if (should_buy(quote)) {
            context()->insert_order(
                quote.instrument_id,
                quote.exchange_id,
                td_uid,
                account_id,
                quote.ask_price[0],
                100,
                PriceType::Limit,
                Side::Buy
            );
        }
    }
    
    void on_order(const Order& order, const location_ptr& location) override {
        SPDLOG_INFO("order update: {}", order.to_string());
    }
    
    void on_trade(const Trade& trade, const location_ptr& location) override {
        SPDLOG_INFO("trade: {}", trade.to_string());
    }
};

// Register strategy
KUNGFU_DEFINE_STRATEGY(MyStrategy)
```

---

## Summary

The KungFu business modules provide a comprehensive, production-grade trading infrastructure with:

✅ **Flexible Strategy Engine** - Event-driven, multi-language support, clean lifecycle management  
✅ **Extensible Broker System** - Plugin architecture isolating vendor-specific code  
✅ **Robust Position Tracking** - Real-time bookkeeping with polymorphic accounting  
✅ **Centralized Ledger** - Complete audit trail and performance analytics  
✅ **Comprehensive Risk Management** - Built-in controls and configurable limits  
✅ **Advanced Order Types** - Basket orders, algorithmic execution support  
✅ **System Monitoring** - Health tracking and risk surveillance  

The modular architecture enables rapid development of new strategies and broker integrations while maintaining ultra-low latency performance and robust risk controls.
