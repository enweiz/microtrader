add_library(ctp_wrapper STATIC
    md_spi.h
    md_spi.cpp
    td_spi.h
    td_spi.cpp
    ctp_loader.h
    ctp_loader.cpp
)
target_include_directories(ctp_wrapper PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ctp_wrapper PUBLIC common)
