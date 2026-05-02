add_executable(Cli
    main.cpp
    cli.cpp
    commands.cpp
)
target_link_libraries(Cli PRIVATE common ddb)
