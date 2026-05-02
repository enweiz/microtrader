file(GLOB SOURCE_FILES *.cpp *.h)
add_library(monitor ${SOURCE_FILES})

target_link_libraries(monitor
    socket_master
)