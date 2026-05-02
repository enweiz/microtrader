cmake_minimum_required(VERSION 3.12.2)
project(OMM)

set (CMAKE_BUILD_RPATH ${CMAKE_BINARY_DIR})
set (CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -pthread -Wall -Wimplicit-fallthrough")
set (POGS_ROOT Dependencies/pogs/src)

add_subdirectory(Message)
find_package(Threads)
find_package(Protobuf REQUIRED)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_executable(OMM
OptionMarketMakerSystem/functions.cpp
OptionMarketMakerSystem/InstrumentManager.cpp
OptionMarketMakerSystem/DatabaseManager.cpp
OptionMarketMakerSystem/MarketDataService.cpp
OptionMarketMakerSystem/MessagingService.cpp
OptionMarketMakerSystem/OptionMarketMakerSystem.cpp
OptionMarketMakerSystem/OrderService.cpp
OptionMarketMakerSystem/PortfolioManager.cpp
OptionMarketMakerSystem/PriceManager.cpp
OptionMarketMakerSystem/RiskService.cpp
OptionMarketMakerSystem/PostTradeService.cpp
OptionMarketMakerSystem/VolatilityService.cpp
OptionMarketMakerSystem/Strategy.cpp
OptionMarketMakerSystem/OptionPricingUtility.cpp
OptionMarketMakerSystem/StrategyManager.cpp
OptionMarketMakerSystem/QuoteService.cpp
OptionMarketMakerSystem/YieldCurveManager.cpp
OptionMarketMakerSystem/ClientService.cpp
OptionMarketMakerSystem/RiskControllerManager.cpp
OptionMarketMakerSystem/OptionSyntheticConsolidator.cpp
OptionMarketMakerSystem/RiskControlModule.cpp
OptionMarketMakerSystem/TradingTimeManager.cpp

OptionMarketMakerSystem/FTDCService.cpp
OptionMarketMakerSystem/EsunnyService.cpp

OptionMarketMakerSystem/VolatilityCurveBase.cpp
OptionMarketMakerSystem/WingCurveBase.cpp
OptionMarketMakerSystem/WingCurve.cpp
OptionMarketMakerSystem/AverageOffsetCurveBase.cpp
OptionMarketMakerSystem/LocalLinearModelCurve.cpp
OptionMarketMakerSystem/CombineCurve.cpp
OptionMarketMakerSystem/MarketImpliedCurve.cpp
OptionMarketMakerSystem/WeightedAverageCurve.cpp
OptionMarketMakerSystem/VcFittedWingCurve.cpp
OptionMarketMakerSystem/EnhancedWingCurveVC.cpp
OptionMarketMakerSystem/EnhancedWingCurveVCSC.cpp
OptionMarketMakerSystem/RestrainedMarketImpliedCurve.cpp

OptionMarketMakerSystem/Strategies/AutoTradingWithStopLoss.cpp
OptionMarketMakerSystem/Strategies/PairStrategy.cpp
OptionMarketMakerSystem/Strategies/ButterflyStrategy.cpp
OptionMarketMakerSystem/Strategies/BoxStrategy.cpp
OptionMarketMakerSystem/Strategies/QuoteResponseStrategy.cpp
OptionMarketMakerSystem/Strategies/AveragePriceStrategy.cpp
OptionMarketMakerSystem/Strategies/DeltaAdjustedAveragePriceStrategy.cpp
OptionMarketMakerSystem/Strategies/ScreenedAveragePriceStrategy.cpp
OptionMarketMakerSystem/Strategies/DeltaHedgedQuotingStrategy.cpp
OptionMarketMakerSystem/Strategies/PositionBuildStrategy.cpp
OptionMarketMakerSystem/Strategies/ReBalanceStrategy.cpp
OptionMarketMakerSystem/Strategies/getTrendAnalysis.cpp
OptionMarketMakerSystem/Strategies/QuotingSpreadAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/QuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/FutureHedgeQuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/SpikeDetectionStrategy.cpp
OptionMarketMakerSystem/Strategies/FutureMarketMakingStrategy.cpp
OptionMarketMakerSystem/Strategies/FutureMarketMakingQuoteStrategy.cpp
OptionMarketMakerSystem/Strategies/LimitFishingStrategy.cpp
OptionMarketMakerSystem/Strategies/AutoCloseQuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/FutureHedgeQuotingAdjustStrategy4M.cpp
OptionMarketMakerSystem/Strategies/EnhancedFutureHedgeQuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/EnhancedFutureHedgeDetectQuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy.cpp
OptionMarketMakerSystem/Strategies/FlexibleHedgeFutureMarketMakingStrategy.cpp

OptionMarketMakerSystem/MarketData/MarketDataSourceCtp.cpp
OptionMarketMakerSystem/MarketData/MarketDataSourceDceLevel2.cpp
OptionMarketMakerSystem/MarketData/MarketDataSourceEsunny.cpp
OptionMarketMakerSystem/MarketData/MarketDataSourceMQ.cpp
OptionMarketMakerSystem/MarketData/MarketDataSourceTcpshm.cpp
)

add_custom_command(TARGET OMM POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/config.json ${CMAKE_BINARY_DIR}/
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/configmarketdata.json ${CMAKE_BINARY_DIR}/
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/configtradeapi.json ${CMAKE_BINARY_DIR}/
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/copy_head.lua ${CMAKE_BINARY_DIR}/
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/holidays.ini ${CMAKE_BINARY_DIR}/
        )
add_custom_target(rebuilddatabase
    COMMAND sqlite3 ${CMAKE_BINARY_DIR}/OptionMM.db < ${CMAKE_SOURCE_DIR}/OptionMarketMakerSystem/database_schema.sql
	)
add_custom_target(deletelog
    COMMAND rm -rf ${CMAKE_BINARY_DIR}/*.log*
    COMMAND rm -rf ${CMAKE_BINARY_DIR}/log/*.*
	)

target_include_directories(OMM PUBLIC
/usr/local/ctp_api_se/include/
./Dependencies/dceLevel2/include/
./Dependencies/TapAPI_20190606_V9/api/include/
/usr/local/log4cplus-2.0.0/include/
/usr/local/ActiveMQ-CPP/include/
/usr/local/apr/include/apr-1/
/usr/local/aprutil/include/apr-1/
/usr/local/apr-iconv/include/apr-1/
./Dependencies/rapidxml-1.13/include/
./Dependencies/instantclient-12.2/include/
./Dependencies/Configuru-master/
./Dependencies/pogs/src/include/
$ENV{MKLROOT}/include/
./OptionMarketMakerSystem/
./OptionMarketMakerSystem/Strategies/
./OptionMarketMakerSystem/MarketData/
./Dependencies/
)

find_library(SQLITE_CPP_LIBRARY SQLiteCpp)
find_library(SQLITE3_LIBRARY sqlite3)
find_library(APR_LIBRARY apr-1 HINTS /usr/local/apr/lib/)
find_library(LOGGER_LIBRARY log4cplus HINTS /usr/local/log4cplus-2.0.0/lib/) 
find_library(ACTIVEMQ_LIBRARY activemq-cpp HINTS /usr/local/ActiveMQ-CPP/lib/)
find_library(ESUNNY_QUOTE_API_LIBRARY TapQuoteAPI HINTS Dependencies/TapAPI_20190606_V9/api/lib/linux/)
find_library(ESUNNY_TRADE_API_LIBRARY TapTradeAPI HINTS Dependencies/TapAPI_20190606_V9/api/lib/linux/)
find_library(DCE_LEVEL2_LIBRARY level2Api HINTS Dependencies/dceLevel2/lib/)
find_library(MKL_LP_LIBRARY mkl_intel_lp64 HINTS $ENV{MKLROOT}/lib/intel64_lin/) 
find_library(MKL_SEQUENTIAL_LIBRARY mkl_sequential HINTS $ENV{MKLROOT}/lib/intel64_lin/) 
find_library(MKL_CORE_LIBRARY mkl_core HINTS $ENV{MKLROOT}/lib/intel64_lin/)
find_library(DL_LIBRARY NAMES dl)
find_library(MATH_LIBRARY NAMES m)
find_library(CRYPTO_LIBRARY crypto)
find_library(CPP_REDIS_LIBRARY cpp_redis)
find_library(TACOPIE_LIBRARY tacopie)
find_library(RT_LIBRARY NAMES rt)

add_library(POGS STATIC IMPORTED)
set_target_properties(POGS PROPERTIES IMPORTED_LOCATION ${CMAKE_SOURCE_DIR}/Dependencies/pogs/src/build/pogs.a)
add_library(CTP_MD_LIBRARY STATIC IMPORTED)
set_target_properties(CTP_MD_LIBRARY PROPERTIES IMPORTED_LOCATION /usr/local/ctp_api_se/lib/thostmduserapi_se.so)
add_library(CTP_TRADE_LIBRARY STATIC IMPORTED)
set_target_properties(CTP_TRADE_LIBRARY PROPERTIES IMPORTED_LOCATION /usr/local/ctp_api_se/lib/thosttraderapi_se.so)

target_link_libraries(OMM PUBLIC POGS CTP_MD_LIBRARY CTP_TRADE_LIBRARY ${SQLITE_CPP_LIBRARY} ${SQLITE3_LIBRARY} ${GW_LIBRARY} ${TERMINAL_INFO_LIBRARY} ${ACTIVEMQ_LIBRARY} ${APR_LIBRARY} ${LOGGER_LIBRARY} ${ESUNNY_QUOTE_API_LIBRARY} ${ESUNNY_TRADE_API_LIBRARY} ${DCE_LEVEL2_LIBRARY} ${MKL_LP_LIBRARY} ${MKL_SEQUENTIAL_LIBRARY} ${MKL_CORE_LIBRARY} ${MATH_LIBRARY} ${DL_LIBRARY} ${CRYPTO_LIBRARY} ${T2SDK_LIBRARY} ${CPP_REDIS_LIBRARY} ${TACOPIE_LIBRARY} ${CMAKE_THREAD_LIBS_INIT} ${RT_LIBRARY} proto ${Protobuf_LIBRARIES})
