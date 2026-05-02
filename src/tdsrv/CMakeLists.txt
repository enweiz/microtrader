add_executable(TDSrv
    main.cpp
    td_service.cpp
)
target_link_libraries(TDSrv PRIVATE common ctp_wrapper)
