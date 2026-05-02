add_library(ddb STATIC
    ddb_client.h
    ddb_client.cpp
    ddb_stream_tables.h
)
target_link_libraries(ddb PUBLIC common)
