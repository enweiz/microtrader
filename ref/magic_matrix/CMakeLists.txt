cmake_minimum_required(VERSION 3.16)


project(magic_matrix)

SET(CMAKE_CXX_STANDARD 17)

set(CTP_VERSION "v6.3.15")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/app/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/app/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/app/lib)

#remove ZERO_CHECK 、INSTALL 、ALL_BUILD
set(CMAKE_SUPPRESS_REGENERATION true)
set(CMAKE_SKIP_INSTALL_RULES true)

ADD_COMPILE_DEFINITIONS(SPDLOG_ACTIVE_LEVEL)


find_package(Boost 1.66.0 COMPONENTS
    filesystem
    system
    date_time
    REQUIRED
)

IF(UNIX)
    SET(CTP_API_VERSION ${CTP_VERSION}/v6.3.15_20190220_api_tradeapi_se_linux64)
ENDIF()
IF(WIN32)
    SET(CTP_API_VERSION ${CTP_VERSION}/6.3.15_20190220_tradeapi64_se_windows)
ENDIF()

if(WIN32)
    SET(CMAKE_GENERATOR_PLATFORM x64)
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /Od /ZI /utf-8 /w /permissive- /bigobj")
    SET(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    SET(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /IGNORE:4199")
    SET(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} /IGNORE:4199")
	SET(CURE_LIBARY_PATH ${PROJECT_SOURCE_DIR}/deps/curl/lib/windows)
	SET(TBB_LIBARY_PATH  ${PROJECT_SOURCE_DIR}/deps/tbb/lib/vc14)
	SET(CTP_LIBARY_PATH  ${PROJECT_SOURCE_DIR}/broker/ctp/${CTP_API_VERSION}/lib)
    ADD_COMPILE_DEFINITIONS(HAVE_SNPRINTF)
	ADD_COMPILE_DEFINITIONS(BOOST_CONFIG_SUPPRESS_OUTDATED_MESSAGE)

    set(LIBARY_FILES
        common
        db
        strategy
        ctp
        share
        oms
        socket_master

        tbb
        thostmduserapi_se
        thosttraderapi_se
        jsoncpp
        gflags
        future_strategy
        risk
		demo
		backtest
		libcurl
        monitor
    )
endif()

if(UNIX)
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O0 -Wall")
	SET(CMAKE_CXX_FLAGS_DEBUG "$ENV{CXXFLAGS} -O0 -Wall -g -ggdb")
	SET(CMAKE_CXX_FLAGS_RELEASE "$ENV{CXXFLAGS} -O3 -Wall")
	SET(TBB_LIBARY_PATH  ${PROJECT_SOURCE_DIR}/deps/tbb/lib/intel64)
	SET(CTP_LIBARY_PATH  ${PROJECT_SOURCE_DIR}/broker/ctp/${CTP_API_VERSION}/lib)
	set(BUILD_SHARED_LIBS ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    SET(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

    SET(CMAKE_INSTALL_RPATH
    "$ORIGIN/../lib"
    ${CMAKE_BINARY_DIR}/lib
    ${TBB_LIBARY_PATH}
    ${CTP_LIBARY_PATH} 
    )
 
    set(LIBARY_FILES
        common
        db
        strategy
        ctp
        share
        oms
        socket_master
        pthread
        tbb
        boost_filesystem
        boost_system
        boost_date_time
        ctpthostmduserapi
        ctpthosttraderapi
        jsoncpp
        gflags
        demo   
        future_strategy
        risk
        backtest
        curl
        monitor
    )
endif()

INCLUDE_DIRECTORIES(
        #boost
        ${Boost_INCLUDE_DIRS}

        #deps
        ${CMAKE_BINARY_DIR}/deps/nanomsg-1.1.5/include
        ${CMAKE_BINARY_DIR}/deps/gflags/include
        ${CMAKE_BINARY_DIR}/deps/jsoncpp/include
        deps/fmt-5.3.0/include
        deps/json-3.5.0/single_include
        deps/tbb/include
        deps/spdlog-1.3.1/include
		deps/curl/include

        common
        oms
        strategy
        broker
        broker/share
        db
        broker/ctp/${CTP_API_VERSION}/include
        nanomsg
        risk
        demo
		backtest
)

link_directories(
    ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}
    ${CMAKE_BINARY_DIR}/lib
    ${TBB_LIBARY_PATH}
    ${CTP_LIBARY_PATH} 
	${CURE_LIBARY_PATH}
    ${Boost_LIBRARY_DIRS}
    /usr/lib64
)

message (${CMAKE_LIBRARY_OUTPUT_DIRECTORY})

add_subdirectory(deps)
add_subdirectory(nanomsg)
add_subdirectory(db)
add_subdirectory(common)
add_subdirectory(broker)
add_subdirectory(oms)
add_subdirectory(strategy)
add_subdirectory(risk)
add_subdirectory(backtest)
add_subdirectory(monitor)
add_subdirectory(main)
add_subdirectory(commander)