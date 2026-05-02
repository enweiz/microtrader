file(GLOB SOURCE_FILES *.cpp *.h)
add_executable(unit_test ${SOURCE_FILES})
target_link_libraries(unit_test
    socket_master
    pthread
)