add_library(strategy STATIC
    strategy.h
    strategy.cpp
    strategy_context.h
    strategy_context.cpp
    strategy_runner.h
    strategy_runner.cpp
    kline_aggregator.h
    kline_aggregator.cpp
)
target_include_directories(strategy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(strategy PUBLIC common)
