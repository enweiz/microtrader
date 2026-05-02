cmake_minimum_required(VERSION 3.20)
project(MicroTrader VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# UTF-8 support
if(WIN32)
    add_compile_options("$<$<C_COMPILER_ID:MSVC>:/utf-8>")
    add_compile_options("$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
endif()

# CTP API headers
include_directories(${CMAKE_SOURCE_DIR}/tts)

# Third-party library paths
set(SQLITE3_DIR ${CMAKE_SOURCE_DIR}/third_party)
set(SPDLOG_DIR ${CMAKE_SOURCE_DIR}/third_party/spdlog)
set(CATCH2_DIR ${CMAKE_SOURCE_DIR}/third_party/Catch2)

# Build third-party
add_subdirectory(third_party)

# Source modules
add_subdirectory(src/common)
add_subdirectory(src/ddb)
add_subdirectory(src/ctp)
add_subdirectory(src/broker)
add_subdirectory(src/manager)
add_subdirectory(src/mdsrv)
add_subdirectory(src/tdsrv)
add_subdirectory(src/strategy)
add_subdirectory(src/strategies)
add_subdirectory(src/cli)

# Tests
option(ENABLE_TESTS "Build Catch2 tests" OFF)
if(ENABLE_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
