add_executable(MDSrv
    main.cpp
    md_service.cpp
)
target_link_libraries(MDSrv PRIVATE common ctp_wrapper)
