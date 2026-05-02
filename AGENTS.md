# AGENTS.md

This file provides guidance to Qoder (qoder.com) when working with code in this repository.

## Build System

All commands run from `c:\AlphaMoment` with MinGW64 in PATH:

```bash
# Full build (configure + compile)
build.bat

# Manual configure
cd build && cmake .. -G "MinGW Makefiles" \
    -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe \
    -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe \
    -DCMAKE_BUILD_TYPE=Release

# Manual compile (parallel)
cd build && cmake --build . -j%NUMBER_OF_PROCESSORS%

# Build with tests
cmake .. -DENABLE_TESTS=ON -G "MinGW Makefiles" ...
cmake --build . -j%NUMBER_OF_PROCESSORS

# Run all tests
cd build && ctest

# Run a single test (Catch2 binary)
./build/bin/test_common.exe
./build/bin/test_shared_memory.exe
```

**Toolchain**: `C:\msys64\mingw64\bin\` (GCC 15.2.0, C++17). All executables land in `build/bin/`.

## Architecture Overview

**6 independent Windows processes** communicating through shared memory:

| Process | Role |
|---------|------|
| Manager.exe | Reads SQLite config, creates SHM regions, launches/monitors child processes |
| MDSrv.exe | Connects CTP market data, writes SoA snapshots to SHM |
| TDSrv.exe | Connects CTP trading, routes orders/responses through ring buffers |
| Cli.exe | Standalone REPL: `launch`, `stop`, `show`, `set-config`, `get-config` commands |
| DualMA.exe | Example strategy process, hot-pluggable |
| Grid.exe | Example strategy process, hot-pluggable |

**Data pathways**:
- **Market data** (hot path): MDSrv → `MicroTrader_MD_Data` SHM (SoA) + `MicroTrader_MD_Ring` (events)
- **Order flow** (hot path): Strategy → `MicroTrader_TD_Req` ring → TDSrv → CTP → `MicroTrader_TD_Rsp` ring → Strategy
- **Account/Position**: `MicroTrader_Account` SHM region
- **Control plane**: All via SHM `MicroTrader_Control` region. DolphinDB stream tables planned but not yet active — Manager's DDB connection is stubbed.

**6 named SHM regions** defined in [shared_memory.h](src/common/shared_memory.h:88-93):
- `MicroTrader_Control`, `MicroTrader_MD_Data`, `MicroTrader_MD_Ring`, `MicroTrader_TD_Req`, `MicroTrader_TD_Rsp`, `MicroTrader_Account`

## Key Design Decisions

1. **SoA (Structure of Arrays)** for market data — fields as contiguous arrays of `MAX_INSTRUMENTS=512`, zero-copy reads. Cache-friendly for multi-instrument scans.

2. **Lock-free SPSC ring buffers** — `InterlockedCompareExchange64` CAS, 64-byte cache-line padding. No mutexes on the hot path.

3. **CTP runtime dynamic loading** — MSVC-compiled CTP DLLs are ABI-incompatible with MinGW. `CtpLoader` uses `LoadLibrary`/`GetProcAddress` with MSVC mangled names to resolve `CreateFtdcMdApi`/`CreateFtdcTraderApi`, then calls through COM-style vtables (vtable layout is compatible between MSVC and MinGW). DLLs are deployed via CMake POST_BUILD in [src/manager/CMakeLists.txt](src/manager/CMakeLists.txt:7-22).

4. **Strategy lifecycle**: `on_init` → `on_start` → event loop (`on_quote`, `on_order`, `on_trade`, `on_timer`) → `on_stop`. Strategies are separate .exe processes launched by Manager via `CreateProcess`.

5. **SQLite as single source of truth** — all config in `config/system_config.db` (WAL mode). Manager reads at startup. Hot-reload planned but incomplete (`TODO` in manager.cpp:289).

6. **DolphinDB replaces Redis** — 5 stream tables for control messages (`config_changes`, `strategy_commands`, `param_updates`, `service_status`, `strategy_status`). DDB client is currently a stub.

## Coding Norms

From [ref/CLAUDE.md](ref/CLAUDE.md):
- **Think Before Coding**: Surface assumptions, ask when unclear, present tradeoffs.
- **Simplicity First**: Minimum code to solve the problem. No abstractions for single-use. No speculative features.
- **Surgical Changes**: Touch only what the task requires. Don't "improve" adjacent code. Match existing style.
- **Goal-Driven Execution**: Define verifiable success criteria before implementing.

## Known Gaps (do NOT fix without explicit request)

1. `manager.cpp:36` — `connect_dolphindb()` is commented out
2. `ddb_client.cpp` — stub implementation, not yet connected to real DolphinDB
3. `mdsrv/main.cpp` and `tdsrv/main.cpp` — hardcoded CTP credentials (openctp 7x24 simulation)
4. `manager.cpp:289` — parameter hot-update has `TODO`
5. PlaybackSrv, SimSrv, BacktestSrv — planned but not implemented

## Important Constraints

- **Windows only** — uses Windows File Mapping, `CreateProcess`, Win32 events
- **MinGW64 compiler** — not MSVC (ABI differences matter for CTP loading)
- **No Redis** — the design uses DolphinDB stream tables for IPC; Redis support was explicitly removed
- **UTF-8 encoding** — `chcp 65001` in all .bat scripts; CMake has `/utf-8` for MSVC (not used with MinGW)
- **`ref/` is read-only** — can browse/copy from it but never modify
- **RING_BUFFER_SIZE=4096**, **MAX_INSTRUMENTS=512** in [types.h](src/common/types.h)
