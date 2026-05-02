file(GLOB SOURCE_FILES *.cpp *.h)

include_directories(
    ../monitor
)



add_executable(magic_matrix ${SOURCE_FILES})
target_link_libraries(magic_matrix
    ${LIBARY_FILES}
    risk
)