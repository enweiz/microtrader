add_library(broker INTERFACE
    broker.h
)
target_include_directories(broker INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(broker INTERFACE common)
