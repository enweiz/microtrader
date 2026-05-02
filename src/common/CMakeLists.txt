add_library(common STATIC
    types.h
    lock_free_ring_buffer.h
    shared_memory.h
    shared_memory.cpp
    logger.h
    logger.cpp
    config_manager.h
    config_manager.cpp
    sqlite_helper.h
    sqlite_helper.cpp
    time_utils.h
    time_utils.cpp
    bookkeeper.h
    bookkeeper.cpp
)
target_include_directories(common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(common PUBLIC sqlite3 spdlog)
