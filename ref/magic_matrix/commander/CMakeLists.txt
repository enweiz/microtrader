file(GLOB SOURCE_FILES *.cpp *.h)


add_executable(commander ${SOURCE_FILES})
target_link_libraries(commander
    ${LIBARY_FILES}
    readline
)