# Tests CMakeLists
# Build with: cmake -DENABLE_TESTS=ON ..

add_executable(test_all
    test_common.cpp
    test_shared_memory.cpp
    test_lock_free_queue.cpp
    test_strategy_base.cpp
    test_integration.cpp
    ${CMAKE_SOURCE_DIR}/third_party/Catch2/catch_amalgamated.cpp
)

target_include_directories(test_all PRIVATE
    ${CMAKE_SOURCE_DIR}/src/common
    ${CMAKE_SOURCE_DIR}/src/strategy
    ${CMAKE_SOURCE_DIR}/third_party/Catch2
)

target_link_libraries(test_all PRIVATE common strategy)
