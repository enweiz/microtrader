file(GLOB SOURCE_FILES *.cpp *.h)
add_library (socket_master ${SOURCE_FILES})

target_link_libraries(socket_master
    nanomsg
)