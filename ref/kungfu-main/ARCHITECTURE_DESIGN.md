# KungFu HFT System - Architecture Design Document

## 1. Executive Summary

### 1.1 Project Overview

**KungFu (功夫核心库)** is an open-source, ultra-low-latency trading execution system specifically designed for quantitative traders. The system provides microsecond-level response times with nanosecond-precision timestamps for real-time trading data storage and post-trade analysis.

**Version:** 2.4.77  
**License:** Apache License 2.0  
**Repository:** https://github.com/kungfu-trader/kungfu.git

### 1.2 Key Features

- **Ultra-Low Latency Trading**: Microsecond-level system response with nanosecond timestamp precision
- **Multi-Language Strategy Support**: Native support for Python 3 and C++ strategy development
- **Cross-Platform Compatibility**: Runs on Windows, macOS, and Linux
- **GUI-Based Operations**: Electron-based desktop application for strategy management and monitoring
- **Headless API Mode**: Programmatic access without GUI for automated deployments
- **Extensible Broker System**: Plugin architecture supporting multiple trading venues
- **Real-Time Position Tracking**: Automatic bookkeeping with mark-to-market calculations
- **Comprehensive Data Persistence**: Journal-based storage for complete audit trails

### 1.3 Technology Stack Summary

**Backend Core (C++20):**
- Compiler: C++20 compliant compiler
- Build System: CMake (>=3.15), Conan (dependency manager)
- Key Libraries: fmt, nlohmann_json, nng (Nanomsg Next Gen), rxcpp, sqlite3, spdlog, boost::hana, pybind11

**Frontend/UI (Node.js/Electron):**
- Runtime: Node.js (^14.x), Electron 19.1.8
- Framework: Vue.js 3.2.x with Pinia 2.0 (state management)
- UI Library: Ant Design Vue 3.2.16
- Build Tools: Webpack, Babel, TypeScript
- Package Manager: Yarn 1.x with Lerna (monorepo management)

**Python Integration:**
- Version: Python 3.9
- Scientific Stack: NumPy 1.24, Pandas 2.0, SciPy 1.8, statsmodels 0.13.5
- Packaging: Poetry, pipenv, PyInstaller, Nuitka

**Database:**
- Primary: SQLite3 with custom extensions (JSON1, column metadata, preupdate hooks)
- Memory Database: Custom ultra-low-latency time-series database (Yijinjing)

---

## 2. System Architecture Overview

### 2.1 High-Level Component Diagram

```
┌──────────────────────────────────────────────────────────────┐
│                        USER INTERFACE                         │
│  ┌─────────────┐  ┌──────────────┐                          │
│  │ Electron    │  │ CLI (TUI)    │                          │
│  │ Desktop App │  │ Terminal UI  │                          │
│  └──────┬──────┘  └──────────────┘                          │
│         │ IPC / Remote                                      │
│  ┌──────▼──────┐                                             │
│  │ Renderer    │  Vue.js + Pinia + Ant Design               │
│  │ (Vue App)   │  Monaco Editor, Charts, Logs               │
│  └──────┬──────┘                                             │
└─────────┼────────────────────────────────────────────────────┘
          │ N-API Bindings (drone.node / kungfu_node.node)
┌─────────▼────────────────────────────────────────────────────┐
│                   JAVASCRIPT API LAYER                        │
│  @kungfu-trader/kungfu-js-api                                │
│  ┌──────────────┐ ┌──────────────┐ ┌──────────────────┐     │
│  │ Process Mgmt │ │ Strategy API │ │ Config Manager   │     │
│  │ (PM2)        │ │ Deployment   │ │ User Preferences │     │
│  └──────────────┘ └──────────────┘ └──────────────────┘     │
└─────────┬────────────────────────────────────────────────────┘
          │ Native Bindings
┌─────────▼────────────────────────────────────────────────────┐
│                     C++ CORE LIBRARY                          │
│                      libkungfu.so/dll                         │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  WINGCHUN (咏春) - Strategy Execution Engine         │   │
│  │  ┌──────────┐ ┌──────────┐ ┌──────────┐            │   │
│  │  │ Strategy │ │ Broker   │ │ Service  │            │   │
│  │  │ Runtime  │ │ Adapters │ │ Plugins  │            │   │
│  │  └──────────┘ └──────────┘ └──────────┘            │   │
│  └──────────────────────────────────────────────────────┘   │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  YIJINJING (易筋经) - Memory Database & IPC          │   │
│  │  ┌──────────┐ ┌──────────┐ ┌──────────┐            │   │
│  │  │ Journals │ │ Cache    │ │ Nanomsg  │            │   │
│  │  │ (mmap)   │ │ (SQLite) │ │ Sockets  │            │   │
│  │  └──────────┘ └──────────┘ └──────────┘            │   │
│  └──────────────────────────────────────────────────────┘   │
│  ┌──────────────────────────────────────────────────────┐   │
│  │  LONGFIST (长拳) - Data Type Definitions             │   │
│  │  Orders, Trades, Positions, Market Data              │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────┬────────────────────────────────────────────────────┘
          │ Python Bindings (pybind11)
┌─────────▼────────────────────────────────────────────────────┐
│                   PYTHON ECOSYSTEM                            │
│  ┌──────────────┐ ┌──────────────┐ ┌──────────────────┐     │
│  │ Strategies   │ │ Extensions   │ │ Data Analysis    │     │
│  │ (RxCpp)      │ │ (sim, xtp)   │ │ (numpy, pandas)  │     │
│  └──────────────┘ └──────────────┘ └──────────────────┘     │
└──────────────────────────────────────────────────────────────┘
```

### 2.2 Three Core Modules

The KungFu system is built around three main C++ modules, named after Chinese martial arts:

#### **Longfist (长拳) - Data Layer**
- **Purpose**: Financial trading data format definitions
- **Location**: `framework/core/src/include/kungfu/longfist/`
- **Responsibilities**:
  - Define all trading-related data structures (orders, trades, positions, quotes)
  - Provide serialization support for C++, Python, JavaScript, and SQLite
  - Manage enumerations for trading modes, order states, instrument types
  - Enable compile-time reflection via Boost.Hana metaprogramming

#### **Yijinjing (易筋经) - Storage Engine**
- **Purpose**: Ultra-low-latency time-series memory database
- **Location**: `framework/core/src/include/kungfu/yijinjing/`
- **Responsibilities**:
  - Memory-mapped journal files for persistent event storage
  - Ring queue implementation for high-performance data buffering
  - Frame/page architecture for organized data storage
  - Socket communication (epoll on Linux, kqueue on macOS, IOCP on Windows)
  - Session management and indexing
  - SQLite-backed caching with custom ORM

#### **Wingchun (咏春) - Strategy Engine**
- **Purpose**: Strategy execution engine
- **Location**: `framework/core/src/include/kungfu/wingchun/`
- **Responsibilities**:
  - Real-time position and account tracking
  - Book/accounting management with polymorphic accounting methods
  - Broker abstraction layer (market data + trader interfaces)
  - Strategy context and runtime management
  - Backtesting support (stub implementation)
  - Basket order handling
  - Ledger service for transaction tracking

### 2.3 Multi-Language Architecture

The system employs a hybrid language architecture optimized for different concerns:

**C++ (Performance-Critical Core):**
- All core logic (Longfist, Yijinjing, Wingchun)
- Native module bindings for Node.js and Python
- Broker adapter implementations
- Achieves microsecond-level latency

**Python (Strategy Development):**
- Strategy implementation via RxCpp reactive streams
- Access to scientific computing libraries (NumPy, Pandas)
- Extension development for new brokers
- Rapid prototyping and backtesting

**JavaScript/TypeScript (User Interface):**
- Electron desktop application
- Vue.js frontend with reactive state management
- CLI tools for terminal-based operations
- Process management and deployment automation

### 2.4 Cross-Platform Support

The system supports three major platforms with platform-specific optimizations:

**Windows:**
- NSIS installer + portable ZIP distribution
- IOCP for async I/O
- Visual Studio ClangCL toolchain support

**macOS:**
- DMG + ZIP with notarization support
- kqueue for async I/O
- Code signing and hardened runtime

**Linux:**
- RPM + AppImage + ZIP distribution
- epoll for async I/O
- systemd integration for production deployments

---

## 3. Application Architecture

### 3.1 Desktop Application (Electron)

The desktop application uses **Electron 19.1.8** with a classic main/renderer process separation.

#### Main Process Architecture

**Location**: `framework/app/src/main/`

**Responsibilities**:
- Application lifecycle management (startup, shutdown, updates)
- Window management (creation, sizing, positioning)
- IPC communication with renderer processes
- Native module initialization
- Auto-update handling

**Key Files**:
- `index.ts` / `index.dev.ts` - Main entry points
- Uses `@electron/remote` for renderer-to-main interactions

#### Renderer Process (Vue.js + Pinia)

**Location**: `framework/app/src/renderer/`

**Technology Stack**:
- **Vue.js 3.2** - Reactive UI framework
- **Pinia 2.0** - State management (Vuex successor)
- **Ant Design Vue 3.2** - UI component library
- **Monaco Editor** - Code editor for strategy development

**Pages/Features**:
- Dashboard - System overview and monitoring
- Code Editor - Strategy development environment
- Log Viewer - Real-time log streaming
- Settings - Configuration management
- Account Management - Broker credential management
- Strategy Deployment - Launch and monitor strategies

**Theme**: Dark theme with custom color scheme optimized for trading environments

#### IPC Communication Patterns

**Request-Response Pattern**:
```typescript
// Renderer side
const result = await ipcRenderer.invoke('ipc-emit-{name}', data);

// Main side
ipcMain.handle('ipc-emit-{name}', async (event, data) => {
  // Process request
  return result;
});
```

**Timeout Handling**: 5-second default timeout for IPC calls

**File**: `/framework/app/src/renderer/ipcMsg/emitter.ts`

### 3.2 CLI Tools

The CLI provides terminal-based interaction for users who prefer command-line operations or need to run in headless environments.

**Location**: `framework/cli/`

**Technology Stack**:
- **blessed** - Terminal user interface (TUI) library
- **commander** - Command-line argument parsing
- **inquirer** - Interactive prompts

**Features**:
- Same core functionality as GUI but in terminal form
- Scriptable for automation
- Lower resource usage than full GUI

**Entry Point**: `/framework/cli/lib/index.js`

### 3.3 API Layer Design

The JavaScript/TypeScript API (`@kungfu-trader/kungfu-js-api`) serves as the bridge between UI and C++ core.

**Location**: `framework/api/`

**Architecture Components**:

```
┌─────────────────────┐
│   Electron App      │
│   (Vue.js UI)       │
└──────────┬──────────┘
           │ IPC / Remote
┌──────────▼──────────┐
│   JS API Layer      │
│  (kungfu-js-api)    │
├─────────────────────┤
│ • Process Utils     │
│ • PM2 Integration   │
│ • Strategy Mgmt     │
│ • Config Management │
└──────────┬──────────┘
           │ N-API Bindings
┌──────────▼──────────┐
│   C++ Core          │
│  (libkungfu)        │
└─────────────────────┘
```

**Key Modules**:
- `processUtils.ts` - Process lifecycle management
- `pm2Custom.ts` - PM2 process manager integration for production deployments
- `strategy/` - Strategy deployment, monitoring, and control
- `toolkit/` - Build utilities and webpack helpers

---

## 4. Core C++ Architecture

### 4.1 Longfist (长拳) - Data Layer

**Location**: `framework/core/src/include/kungfu/longfist/`

**Purpose**: Centralized data type definitions for all financial trading concepts.

**Key Components**:

#### Data Type Definitions (`types.h`)
Defines 50+ packed structs representing trading entities:
- Infrastructure: `frame_header`, `page_header`, `Config`, `Location`, `Register`, `Session`
- Market Data: `Instrument`, `Quote`, `Tree`, `Bar`, `Entrust`, `Transaction`
- Orders & Trades: `OrderInput`, `Order`, `Trade`, `OrderAction`, `BlockMessage`
- Positions & Assets: `Position`, `Asset`, `AssetMargin`
- Basket Orders: `Basket`, `BasketInstrument`, `BasketOrder`
- Utilities: `OrderStat`, `RiskSetting`, `TimeValue`, `TimeKeyValue`

#### Enumerations (`enums.h`)
Defines all system enums:
- System: `mode`, `category`, `layout`
- Market: `MarketType`, `SubscribeDataType`, `SubscribeInstrumentType`
- Trading: `InstrumentType`, `Side`, `Offset`, `HedgeFlag`, `PriceType`, `OrderStatus`, etc.

#### Serialization Support
- **C++**: Direct memory layout via `KF_DEFINE_PACK_TYPE` macro
- **Python**: Exposed via pybind11 bindings
- **JavaScript**: Exposed via N-API bindings
- **SQLite**: Automatic schema generation via sqlite_orm

#### Boost.Hana Metaprogramming
Enables compile-time reflection for:
- Automatic field iteration
- JSON serialization/deserialization
- Primary key extraction
- Type-safe database queries

### 4.2 Yijinjing (易筋经) - Storage Engine

**Location**: `framework/core/src/include/kungfu/yijinjing/`

**Purpose**: Ultra-low-latency time-series memory database optimized for financial trading data.

**Key Features**:

#### Memory-Mapped Journal Files
- Continuous memory access abstraction for zero-copy reads
- Page-based organization (configurable size: 1MB - 128MB)
- Frame-based message structure with nanosecond timestamps
- Persistent across restarts for replay/debugging

**Page Sizes by Category**:
- Market Data (MD) to non-public destinations: 128 MB
- Trading (TD) / Strategy to non-public destinations: 16 MB
- Default: 1 MB

#### Journal File Structure
```
Journal Directory/
├── page_0.journal      (Circular buffer)
├── page_1.journal
├── page_2.journal
└── ...
```

**Memory Layout per Page**:
```
[Page Header]
[Frame 1 Header][Frame 1 Data]
[Frame 2 Header][Frame 2 Data]
...
[Frame N Header][Frame N Data]
```

#### Ring Queue Cache
- Lock-free circular buffer for real-time state caching
- SQLite ORM backend for persistence
- Bank abstraction for organized storage by data type

#### Socket Communication
- Platform-specific async I/O:
  - Linux: epoll
  - macOS: kqueue
  - Windows: IOCP
- Publisher/subscriber pattern for real-time data distribution

#### Session Management
- Tracks trading sessions with begin/end times
- Frame counting and data size tracking
- Enables time-range queries for historical analysis

#### SQLite-Backed Caching
- Automatic schema generation from C++ structs
- Three storage types:
  - **ProfileStoragePtr**: Perpetual data (Config, Instrument, Commission)
  - **SessionStoragePtr**: Session-scoped data
  - **StateStoragePtr**: Runtime state with timestamps (Order, Trade, Position, Asset)

### 4.3 Wingchun (咏春) - Strategy Engine

**Location**: `framework/core/src/include/kungfu/wingchun/`

**Purpose**: Strategy execution engine providing real-time trading infrastructure.

**Key Components**:

#### Strategy Interface
Defines the contract for all trading strategies:
- Lifecycle methods: `pre_start()`, `post_start()`, `pre_stop()`, `post_stop()`
- Event handlers: `on_quote()`, `on_order()`, `on_trade()`, etc.
- Access to Context for order entry and account management

#### Context Interface
Provides strategy's interface to the trading system:
- Time management: `now()`, `add_timer()`, `add_time_interval()`
- Account management: `add_account()`
- Market data subscription: `subscribe()`, `subscribe_all()`
- Order entry: `insert_order()`, `cancel_order()`, batch operations
- Position control: book persistence, position mirroring
- History queries: `req_history_order()`, `req_history_trade()`

#### RuntimeContext Implementation
Concrete implementation for live trading:
- Manages broker connections via `PassiveClient`
- Maintains position/account state via `Bookkeeper`
- Handles basket orders via `BasketOrderEngine`
- Routes events to strategies using RxCpp filters

#### Book Structure
Represents complete account/strategy state:
```cpp
struct Book {
  const CommissionMap &commissions;
  const InstrumentMap &instruments;
  Asset asset;
  AssetMargin asset_margin;
  PositionMap long_positions;
  PositionMap short_positions;
  OrderInputMap order_inputs;
  OrderMap orders;
  TradeMap trades;
};
```

#### Polymorphic Accounting
Different accounting rules by instrument type:
- StockAccountingMethod: T+1 settlement, no margin for longs
- FutureAccountingMethod: Mark-to-market, margin requirements
- RepoAccountingMethod: Accrued interest calculations
- CryptoAccountingMethod: 24/7 trading, different fee structures

#### Ledger Service
Central source of truth for all trading state:
- Tracks order statistics (latency metrics, VWAP)
- Persists position/asset snapshots
- Periodic sync requests to brokers
- Position management (keep, rebuild, mirror)

---

## 5. Runtime Architecture

### 5.1 Process Model

The system uses a **Master-Apprentice pattern** inspired by martial arts terminology.

#### Process Types

**Master** (`practice::master`):
- Central coordinator for a trading session
- Manages timer tasks and heartbeat
- Maintains location registry
- Publishes trading day information
- Coordinates cache synchronization

**Apprentice** (`practice::apprentice`):
- Worker processes (brokers, strategies, services)
- Request read/write permissions from master
- Subscribe to data streams
- Self-registration/deregistration
- Examples: MD adapters, TD adapters, strategies, ledger

**Hero** (`practice::hero`):
- Base class for both master and apprentice
- Event loop implementation
- Journal reader/writer management
- Common functionality

#### Inter-Process Communication

**Three-tier IPC Model**:

1. **Electron IPC** (Main ↔ Renderer):
   - Request-response pattern via `ipcRenderer`/`ipcMain`
   - Used for UI operations

2. **Nanomsg Sockets** (C++ Processes):
   - ZeroMQ-like messaging for ultra-low latency
   - Publisher/Subscriber pattern
   - Used for real-time market data and order flow

3. **Shared Memory Journals** (Core IPC):
   - Memory-mapped files for zero-copy data sharing
   - Nanosecond timestamp precision
   - Reader/Writer abstraction
   - Persistent for replay/debugging

#### PM2 Integration

For production deployments:
- Custom PM2 instance with isolated home directory (`~/.pm2`)
- Auto-restart capabilities for trading daemons
- Process monitoring and management
- File: `/framework/api/src/utils/pm2Custom.ts`

### 5.2 Concurrency Model

#### Event-Driven Architecture with RxCpp

**Reactive Streams**:
- RxCpp for composable event processing
- Observable patterns for market data streams
- Backpressure handling via ring buffers
- Declarative event routing:
  ```cpp
  events_ | is_own<Quote>(broker_client_) | 
      $$(invoke(&Strategy::on_quote, quote, location));
  ```

#### Threading Model

- Single-threaded event loops per process
- Lock-free data structures where possible
- Mutex protection only for writer operations
- Platform-specific async I/O:
  - Linux: epoll
  - macOS: kqueue
  - Windows: IOCP

#### Timer System

- High-resolution timers via master process
- Repeatable interval tasks
- Nanosecond precision scheduling
- Used for periodic sync requests, strategy timers

### 5.3 Memory Management

#### Ultra-Low Latency Design

**Memory-Mapped Journals**:
- Continuous memory access abstraction
- Page-based organization
- Frame-based message structure
- Zero-copy reads via direct memory references
- Lazy loading option for historical data

**Ring Queue Cache**:
- Lock-free circular buffer
- Real-time state caching
- SQLite ORM backend for persistence
- Bank abstraction for organized storage

**Optimization Techniques**:
- Selective compiler optimization:
  - Cache code: optimization OFF (debuggability)
  - Core logic: optimization ON (performance)
- Low-latency mode flag bypasses certain checks
- Direct memory access patterns
- Minimal copying via reference returns

---

## 6. Extension/Plugin System

### 6.1 Extension Architecture

The extension system allows adding new brokers and services without modifying core code.

**Extension Structure**:
```
extensions/
├── sim/          # Simulation broker (Python)
│   ├── src/
│   ├── package.json
│   └── dist/sim/
└── xtp/          # XTP broker adapter (C++)
    ├── src/
    ├── package.json
    └── dist/xtp/
```

**Discovery Mechanism**:
- Extensions discovered via `getExtensionDirs()` utility
- Each extension has `package.json` with `kungfuConfig` metadata
- Built extensions copied to `app/kungfu-extensions/` during packaging

**Extension Registration Macros**:
```cpp
KUNGFU_DEFINE_MD(MarketDataType)   // Register market data connector
KUNGFU_DEFINE_TD(TraderType)       // Register trader connector  
KUNGFU_DEFINE_STRATEGY(StrategyType) // Register strategy
KUNGFU_DEFINE_SERVICE(ServiceType) // Register system services
```

### 6.2 Broker Connectors

#### Market Data (MD) Adapter Interface

**File**: `framework/core/src/include/kungfu/wingchun/broker/marketdata.h`

**Interface Methods**:
```cpp
virtual bool subscribe(const vector<InstrumentKey>&) = 0;
virtual bool unsubscribe(const vector<InstrumentKey>&) = 0;
virtual bool subscribe_custom(const CustomSubscribe&);
virtual bool subscribe_all();  // Optional full market subscription
```

**Workflow**:
1. Receive `InstrumentKey` subscriptions from strategies via journal
2. Accumulate in `instruments_to_subscribe_`
3. Call `try_subscribe()` to batch-subscribe with broker API
4. Publish `Quote`/`Tree`/`Entrust`/`Transaction` data to journal

#### Trader (TD) Adapter Interface

**File**: `framework/core/src/include/kungfu/wingchun/broker/trader.h`

**Interface Methods**:
```cpp
virtual bool insert_order(const event_ptr&) = 0;
virtual bool cancel_order(const event_ptr&) = 0;
virtual bool req_position() = 0;
virtual bool req_account() = 0;
virtual bool req_order_trade() = 0;
virtual bool req_history_order(const event_ptr&);
virtual bool req_history_trade(const event_ptr&);
```

**Internal State**:
- `OrderMap orders_` - Track active orders by order_id
- `OrderActionMap actions_` - Track cancel requests
- `TradeMap trades_` - Track executions
- `block_messages_` - Block trade messages
- `order_inputs_` - Batch order tracking per strategy

**Risk Management Features**:
- Self-deal detection (`self_deal_detect_`)
- Order recovery on restart (`recover()`)
- Asset/position sync enablement

#### Client Connection Management

**File**: `framework/core/src/include/kungfu/wingchun/broker/client.h`

**Resume Policies** (control where to resume reading from journal after restart):
- `StatelessResumePolicy` - Resume from broker checkin time (for system services)
- `ContinuousResumePolicy` - Resume from last active time
- `IntradayResumePolicy` - Resume from max(last_active, today_start) - for strategies
- `FromNowResumePolicy` - Resume from current time (default for PassiveClient)

**Client Types**:

**AutoClient**:
- Automatically connects ALL brokers and strategies
- Connects MD and TD locations unconditionally
- Used by Ledger, Risk, Watcher services
- Does NOT issue subscriptions (assumes all data is relevant)

**SilentAutoClient**:
- Extends AutoClient
- Suppresses renew/sync operations
- Assumes all seen instruments are subscribed

**PassiveClient**:
- Only connects explicitly enrolled accounts/MD sources
- Tracks subscriptions per MD location
- Supports `subscribe_all()` with filtering by:
  - Market type (SSE, SZSE, SHFE, etc.)
  - Instrument type (Stock, Future, Bond, etc.)
  - Data type (Snapshot, Tree, Transaction, Entrust)
- Used by strategies for selective data consumption

### 6.3 Example Extensions

#### SIM Extension (Simulation Broker)

**Location**: `extensions/sim/`

**Purpose**: Python-based simulation broker for testing and development.

**Features**:
- Multiple matching modes (reject, pend, cancel, partial fill, etc.)
- No external dependencies
- Useful for strategy testing without real broker connection

#### XTP Extension (中泰证券XTP)

**Location**: `extensions/xtp/`

**Purpose**: C++ integration with XTP trading counter (中泰证券).

**Implementation Highlights**:
- Login process via XTP API
- Order insertion with ID mapping (Kungfu order_id ↔ XTP order_xtp_id)
- Order updates via OnOrderEvent callback
- Trade execution via OnTradeEvent callback with deduplication
- Position/Account sync via OnQueryPosition/OnQueryAsset callbacks
- Recovery mechanism to rebuild order_id mappings on restart

---

## 7. Build and Deployment System

### 7.1 Multi-Platform Build Process

**Build Toolchain Stack**:
```
yarn workspaces (monorepo)
    ↓
Lerna (version management)
    ↓
node-gyp / cmake-js (native compilation)
    ↓
Conan (C++ dependency management)
    ↓
Webpack (JS bundling)
    ↓
Electron Builder (packaging)
```

**Build Pipeline**:
```bash
1. yarn install --frozen-lockfile   # Install JS dependencies
2. pipenv install                    # Python environment setup
3. poetry install                    # Python dependency resolution  
4. conan configure                   # C++ dependency installation
5. cmake build                       # Compile libkungfu (C++)
6. node-gyp link                     # Build Node.js bindings
7. pyinstaller                       # Freeze Python runtime into executable
8. yarn package                      # Create distributable artifacts
```

**Supported Platforms**:
- Windows (x64) - NSIS installer + portable ZIP
- macOS (x64) - DMG + ZIP with notarization support
- Linux (x64) - RPM + AppImage + ZIP

### 7.2 Packaging Strategy

**Electron Builder Configuration** (`/framework/app/lib/electron/config.js`):

```javascript
{
  asar: false,  // Disabled for native module access
  files: [
    'dist/app/**/*',      // Compiled app
    'dist/cli/**/*',      // CLI tools
    'dist/api/**/*',      // API layer
    'dist/kfs/**/*',      // SDK
    '@kungfu-trader/kungfu-core/lib/*'  // Native modules
  ],
  extraResources: [
    { from: kfcDir, to: 'kfc' },      // Python runtime
    { from: coreDir, to: 'app/dist/public/python' }  // Python wheels
  ]
}
```

**Artifact Naming**:
```
${productName}-${buildVersion}-${os}-${arch}-${channel}.${ext}
Example: Kungfu-2.4.77-win32-x64-production.exe
```

### 7.3 Distribution Mechanism

**Update System**:
- Generic provider pointing to `www.kungfu-trader.com`
- Channel-based updates: `kungfu-update-${channel}`
- Auto-update with progress tracking
- Pre-built binaries hosted at `prebuilt.libkungfu.cc`

**CI/CD Workflows** (`.github/workflows/`):
- `release-new-version.yml` - Automated release on PR merge to alpha/release branches
- Version bumping for major/minor releases
- AWS S3 upload for artifacts
- Integration with Monday.com and Airtable for release tracking

---

## 8. Configuration Management

### 8.1 System Configuration

**Configuration Hierarchy**:

1. **Default Config** (`/framework/app/public/config/kfConfig.json`):
   ```json
   {
     "performance": { 
       "rocket": false, 
       "bypassAccounting": false,
       "bypassTradingData": false
     },
     "system": { 
       "logLevel": "-l info", 
       "autoRestartTd": true, 
       "language": "zh-CN" 
     },
     "trade": { 
       "sound": true, 
       "fatFinger": 0, 
       "close": 100 
     },
     "update": { 
       "isCheckVersion": true 
     }
   }
   ```

2. **User Preferences**: Stored in user home directory
3. **Account Configurations**: Per-broker credentials and settings
4. **Environment Variables**: Runtime overrides (e.g., `KF_STG_GROUP`, `KF_STG_NAME`)

### 8.2 Environment Setup

**Dependency Management**:

- **JavaScript**: Yarn workspaces with frozen lockfile
- **C++**: Conan package manager (dependencies: nng, sqlite3, spdlog, fmt, rxcpp)
- **Python**: Pipenv + Poetry dual management
  - Pipfile for development dependencies
  - pyproject.toml for package metadata

**Python Environment**:
- Python 3.9 target version
- Virtual environments managed by pipenv
- PyInstaller for standalone executable creation
- Custom PyInstaller hooks in `/framework/core/src/python/pyi-hooks/`

### 8.3 Performance Tuning Options

**Configuration Options** (`kfConfig.json`):
```json
{
  "performance": {
    "rocket": false,              // Ultra-fast mode
    "bypassAccounting": false,    // Skip accounting calculations
    "bypassTradingData": false    // Skip data persistence
  }
}
```

**Conan Options** (`/framework/core/conanfile.py`):
```python
options = {
    "log_level": ["trace", "debug", "info", "warning", "error", "critical"],
    "arch": ["x64"],
    "freezer": ["nuitka", "pyinstaller"],
    "vs_toolset": ["auto", "ClangCL"],
    "with_yarn": [True, False]
}
```

---

## 9. Key Design Decisions

### 9.1 Hybrid Language Architecture

**Rationale**:
- **C++** for performance-critical core (nanosecond latency requirements)
- **Python** for strategy development (access to scientific computing ecosystem)
- **JavaScript/TypeScript** for UI (rapid development, Electron ecosystem)
- Clear boundaries via well-defined APIs (N-API, pybind11)

**Trade-offs**:
- Pros: Best tool for each job, leverages existing ecosystems
- Cons: Complexity in build system, multiple language expertise required

### 9.2 Memory-Mapped IPC

**Rationale**:
- Chose shared memory journals over traditional sockets for intra-machine communication
- Enables zero-copy data sharing
- Provides persistence for replay/debugging
- Nanosecond timestamp precision

**Trade-offs**:
- Pros: Ultra-low latency, persistent audit trail, time-travel queries
- Cons: More complex than simple message queues, file system dependencies

### 9.3 Master-Apprentice Process Model

**Rationale**:
- Inspired by martial arts terminology (YiJinJing = muscle change classic)
- Centralized coordination with distributed execution
- Allows independent scaling of components
- Fault isolation between brokers/strategies

**Trade-offs**:
- Pros: Clean separation, fault tolerance, independent deployment
- Cons: IPC overhead, complexity in process lifecycle management

### 9.4 Extension-Based Broker Support

**Rationale**:
- Plugin architecture allows adding new brokers without core changes
- Standardized interface via BrokerVendor/BrokerService
- Both C++ (performance) and Python (rapid development) extension support

**Trade-offs**:
- Pros: Easy to add new brokers, isolate vendor-specific code
- Cons: Abstraction overhead, need to maintain extension SDK

### 9.5 Reactive Programming Model

**Rationale**:
- RxCpp for event stream processing
- Natural fit for market data (continuous streams)
- Composable operators for complex strategies
- Declarative event routing

**Trade-offs**:
- Pros: Flexible, composable, handles backpressure
- Cons: Learning curve, debugging complexity

### 9.6 Ultra-Low Latency Focus

**Design Choices**:
- Nanosecond timestamps throughout
- Lock-free data structures where possible
- Memory-mapped files for persistence
- Selective optimization (cache code unoptimized for debugging, core logic optimized)
- Direct memory access patterns
- Minimal copying via reference returns

**Trade-offs**:
- Pros: Microsecond-level response times
- Cons: Complexity in memory management, platform-specific optimizations

---

## Appendix: Critical Files Reference

### Core Data Structures
- `framework/core/src/include/kungfu/longfist/enums.h` - All enumerations
- `framework/core/src/include/kungfu/longfist/types.h` - All data type definitions
- `framework/core/src/include/kungfu/longfist/longfist.h` - Longfist module header

### Strategy Engine
- `framework/core/src/include/kungfu/wingchun/strategy/strategy.h` - Strategy interface
- `framework/core/src/include/kungfu/wingchun/strategy/context.h` - Context interface
- `framework/core/src/libkungfu/wingchun/strategy/runtime.cpp` - RuntimeContext implementation
- `framework/core/src/libkungfu/wingchun/strategy/runner.cpp` - Runner orchestration
- `framework/core/src/include/kungfu/wingchun/strategy/backtest.h` - BacktestContext

### Broker System
- `framework/core/src/include/kungfu/wingchun/broker/broker.h` - Broker base classes
- `framework/core/src/include/kungfu/wingchun/broker/marketdata.h` - Market data adapter
- `framework/core/src/include/kungfu/wingchun/broker/trader.h` - Trader adapter
- `framework/core/src/include/kungfu/wingchun/broker/client.h` - Client connection management
- `framework/core/src/include/kungfu/wingchun/extension.h` - Extension system

### Position Tracking
- `framework/core/src/include/kungfu/wingchun/book/book.h` - Book structure
- `framework/core/src/include/kungfu/wingchun/book/bookkeeper.h` - Bookkeeper engine
- `framework/core/src/include/kungfu/wingchun/book/accounting.h` - Accounting methods

### Ledger Service
- `framework/core/src/include/kungfu/wingchun/service/ledger.h` - Ledger service

### Storage Engine
- `framework/core/src/include/kungfu/yijinjing/journal/journal.h` - Journal system
- `framework/core/src/include/kungfu/yijinjing/journal/frame.h` - Frame structure
- `framework/core/src/include/kungfu/yijinjing/journal/page.h` - Page structure
- `framework/core/src/include/kungfu/yijinjing/cache/backend.h` - SQLite backend
- `framework/core/src/include/kungfu/yijinjing/cache/ringqueue.h` - Ring queue cache

### Process Model
- `framework/core/src/include/kungfu/yijinjing/practice/master.h` - Master process
- `framework/core/src/include/kungfu/yijinjing/practice/apprentice.h` - Apprentice process
- `framework/core/src/include/kungfu/yijinjing/practice/hero.h` - Base class

### Examples
- `examples/strategy-python-101/` - Python strategy example
- `examples/strategy-cpp-101/` - C++ strategy example
- `extensions/sim/` - Simulation broker extension
- `extensions/xtp/` - XTP broker extension

---

## Notes

- This documentation represents the system as of version 2.4.77
- Some features (particularly backtesting) are stub implementations
- The system is actively developed; check git history for recent changes
- Chinese terminology reflects the martial arts naming convention:
  - 长拳 (Changquan/Longfist) - Data formats
  - 易筋经 (Yijinjing) - Storage engine
  - 咏春 (Wingchun) - Strategy engine
