CC=g++

OLD_CFLAGS= -O2 -Wall -Weffc++ -pedantic -pedantic-errors -Wextra -Waggregate-return -Wcast-align -Wcast-qual -Wconversion -Wdisabled-optimization -Wfloat-equal -Wformat=2 -Wformat-nonliteral -Wformat-security -Wformat-y2k -Wimplicit -Wimport -Winit-self -Winline -Winvalid-pch -Wlong-long -Wmissing-field-initializers -Wmissing-format-attribute -Wmissing-include-dirs -Wmissing-noreturn -Wpacked -Wpadded -Wpointer-arith -Wredundant-decls -Wshadow -Wstack-protector -Wstrict-aliasing=2 -Wswitch-default -Wswitch-enum -Wunreachable-code -Wunused -Wunused-parameter -Wvariadic-macros -Wwrite-strings -Wswitch-break

CFLAGS= -std=c++17 -Wall -pthread -O3 -Wimplicit-fallthrough
MAKEFLAGS+=--quiet

OUT_DIR=./Output
OBJ_DIR=./build
POGS_ROOT=./Dependencies/pogs/src
MM_TIME=`date +%Y%m%d%H%M`
MM_LOGBAK=log$(MM_TIME)

ESUNNY_API_DIR=./Dependencies/TapAPI_20190606_V9/api
SRCDIR=./OptionMarketMakerSystem
STRATEGYDIR=$(SRCDIR)/Strategies
MARKETDATADIR=$(SRCDIR)/MarketData
VPATH=$(SRCDIR)/

MM_INCLUDES= -I./Dependencies/dceLevel2/include/ -I/usr/local/ctp_api_se/include/ -I/usr/local/log4cplus-2.0.0/include -I/usr/local/ActiveMQ-CPP/include/ -I/usr/local/apr/include/apr-1/ -I/usr/local/aprutil/include/apr-1/ -I/usr/local/apr-iconv/include/apr-1/ -I./Dependencies/rapidxml-1.13/include/ -I./Dependencies/instantclient-12.2/include/ -I./Dependencies/Configuru-master/ -I$(SRCDIR) -I$(MKLROOT)/include/ -I$(STRATEGYDIR)/ -I./Dependencies/pogs/src/include/ -I$(ESUNNY_API_DIR)/include/
MM_INCLUDES += -I$(MARKETDATADIR)/

MM_LIBS_DIRS= -L/usr/local/log4cplus-2.0.0/lib/ -L/usr/local/ActiveMQ-CPP/lib/ -L/usr/local/apr/./lib/ -L/usr/local/aprutil/lib/ -L/usr/local/apr-iconv/lib/ -L/usr/local/lib/ -L/usr/local/ctp_api_se/lib/ -L/usr/./lib64/ -I/lib64 -L${MKLROOT}/lib/intel64_lin -L./Dependencies/src/build -L$(ESUNNY_API_DIR)/lib/linux -L./Dependencies/dceLevel2/lib/

MM_LIBS= -lSQLiteCpp -lsqlite3 -lapr-1 -llog4cplus -lactivemq-cpp \
	-l:thostmduserapi_se.so -l:thosttraderapi_se.so -lmkl_intel_lp64 -lmkl_sequential -lmkl_core -lstdc++ -ldl -lm -lcrypto -lt2sdk -lcpp_redis -ltacopie -lrt -lTapQuoteAPI -lTapTradeAPI -llevel2Api

#MM_DEFS=-DUSE_LINUX -DMEASURE_ROOTNET_PERFORMANCE
MM_DEFS=-DUSE_LINUX 

MM_SRCS = $(SRCDIR)/functions.cpp $(SRCDIR)/InstrumentManager.cpp $(SRCDIR)/DatabaseManager.cpp $(SRCDIR)/FTDCService.cpp $(SRCDIR)/MarketDataService.cpp $(SRCDIR)/MessagingService.cpp $(SRCDIR)/OptionMarketMakerSystem.cpp $(SRCDIR)/OrderService.cpp $(SRCDIR)/PortfolioManager.cpp $(SRCDIR)/PriceManager.cpp $(SRCDIR)/RiskService.cpp $(SRCDIR)/PostTradeService.cpp $(SRCDIR)/VolatilityService.cpp $(SRCDIR)/Strategy.cpp $(SRCDIR)/OptionPricingUtility.cpp $(SRCDIR)/VolatilityCurveBase.cpp $(SRCDIR)/StrategyManager.cpp $(SRCDIR)/QuoteService.cpp  $(SRCDIR)/YieldCurveManager.cpp $(SRCDIR)/WingCurveBase.cpp $(SRCDIR)/WingCurve.cpp $(SRCDIR)/AverageOffsetCurveBase.cpp $(SRCDIR)/LocalLinearModelCurve.cpp  $(SRCDIR)/ClientService.cpp $(SRCDIR)/CombineCurve.cpp $(SRCDIR)/RiskControllerManager.cpp $(SRCDIR)/OptionSyntheticConsolidator.cpp $(SRCDIR)/RiskControlModule.cpp $(SRCDIR)/TradingTimeManager.cpp $(SRCDIR)/MarketImpliedCurve.cpp $(SRCDIR)/WeightedAverageCurve.cpp $(SRCDIR)/VcFittedWingCurve.cpp $(SRCDIR)/EnhancedWingCurveVC.cpp $(SRCDIR)/EnhancedWingCurveVCSC.cpp $(SRCDIR)/EsunnyService.cpp $(SRCDIR)/RestrainedMarketImpliedCurve.cpp

STRATEGY_SRCS=$(STRATEGYDIR)/AutoTradingWithStopLoss.cpp $(STRATEGYDIR)/PairStrategy.cpp $(STRATEGYDIR)/ButterflyStrategy.cpp $(STRATEGYDIR)/BoxStrategy.cpp $(STRATEGYDIR)/QuoteResponseStrategy.cpp $(STRATEGYDIR)/AveragePriceStrategy.cpp $(STRATEGYDIR)/DeltaAdjustedAveragePriceStrategy.cpp $(STRATEGYDIR)/ScreenedAveragePriceStrategy.cpp $(STRATEGYDIR)/DeltaHedgedQuotingStrategy.cpp $(STRATEGYDIR)/PositionBuildStrategy.cpp $(STRATEGYDIR)/ReBalanceStrategy.cpp $(STRATEGYDIR)/getTrendAnalysis.cpp $(STRATEGYDIR)/QuotingSpreadAdjustStrategy.cpp $(STRATEGYDIR)/QuotingAdjustStrategy.cpp $(STRATEGYDIR)/FutureHedgeQuotingAdjustStrategy.cpp $(STRATEGYDIR)/SpikeDetectionStrategy.cpp $(STRATEGYDIR)/FutureMarketMakingStrategy.cpp $(STRATEGYDIR)/FutureMarketMakingQuoteStrategy.cpp $(STRATEGYDIR)/LimitFishingStrategy.cpp $(STRATEGYDIR)/AutoCloseQuotingAdjustStrategy.cpp $(STRATEGYDIR)/FutureHedgeQuotingAdjustStrategy4M.cpp $(STRATEGYDIR)/EnhancedFutureHedgeQuotingAdjustStrategy.cpp $(STRATEGYDIR)/EnhancedFutureHedgeDetectQuotingAdjustStrategy.cpp $(STRATEGYDIR)/EnhancedFutureHedgeDetectActiveQuotingAdjustStrategy.cpp

MARKETDATA_SRCS=$(MARKETDATADIR)/MarketDataSourceCtp.cpp $(MARKETDATADIR)/MarketDataSourceDceLevel2.cpp $(MARKETDATADIR)/MarketDataSourceEsunny.cpp $(MARKETDATADIR)/MarketDataSourceMQ.cpp

MM_OBJS=$(MM_SRCS:$(SRCDIR)/%.cpp=$(OBJ_DIR)/%.o)
STRATEGY_OBJS=$(patsubst $(STRATEGYDIR)/%,$(OBJ_DIR)/%,$(STRATEGY_SRCS:.cpp=.o))
MARKETDATA_OBJS=$(patsubst $(MARKETDATADIR)/%,$(OBJ_DIR)/%,$(MARKETDATA_SRCS:.cpp=.o))
MM_DEPS:=$(MM_OBJS:%.o=%.d)
STRATEGY_DEPS:=$(STRATEGY_OBJS:%.o=%.d)
MARKETDATA_DEPS:=$(MARKETDATA_OBJS:%.o=%.d)

OMM: $(MM_OBJS) $(STRATEGY_OBJS) $(MARKETDATA_OBJS)
	$(info Linking objects... $(MM_OBJS) $(STRATEGY_OBJS) $(MARKETDATA_OBJS))
	$(CC) $(CFLAGS) $(MM_INCLUDES) $(MM_LIBS_DIRS) $(MM_DEFS) -o $@ $(MM_OBJS) $(STRATEGY_OBJS) $(MARKETDATA_OBJS) $(POGS_ROOT)/build/pogs.a $(MM_LIBS)
	mv $@ $(OUT_DIR)/
	cp -f $(SRCDIR)/config.json $(OUT_DIR)/
	cp -f $(SRCDIR)/configmarketdata.json $(OUT_DIR)/
	cp -f $(SRCDIR)/configtradeapi.json $(OUT_DIR)/
	cp -f $(SRCDIR)/runOMM.sh .
	cp -f $(SRCDIR)/copy_head.lua $(OUT_DIR)/
	cp -f $(ESUNNY_API_DIR)/lib/linux/*so $(OUT_DIR)/
	cp -f ./Dependencies/dceLevel2/lib/*.so $(OUT_DIR)/
	cp -f /usr/local/ctp_api_se/lib/*so $(OUT_DIR)/
-include $(MM_DEPS)
-include $(STRATEGY_DEPS)
-include $(MARKETDATA_DEPS)

$(OBJ_DIR)/%.o:$(SRCDIR)/%.cpp
	$(info Compiling $<)
	$(CC) -c $(CFLAGS) -MMD -MP $< -o $@ $(MM_INCLUDES) $(MM_DEFS)
$(OBJ_DIR)/%.o:$(STRATEGYDIR)/%.cpp
	$(info Compiling $<)
	$(CC) -c $(CFLAGS) -MMD -MP $< -o $@ $(MM_INCLUDES) $(MM_DEFS)
$(OBJ_DIR)/%.o:$(MARKETDATADIR)/%.cpp
	$(info Compiling $<)
	$(CC) -c $(CFLAGS) -MMD -MP $< -o $@ $(MM_INCLUDES) $(MM_DEFS)

.PHONY: clean

clean: 
	rm -f $(MM_OBJS) $(STRATEGY_OBJS) $(MARKETDATA_OBJS) $(MM_DEPS) $(STRATEGY_DEPS) $(MARKETDATA_DEPS) $(OUT_DIR)/OMM

cleanlog:
	mkdir $(OUT_DIR)/$(MM_LOGBAK)
	mv $(OUT_DIR)/*.log* $(OUT_DIR)/$(MM_LOGBAK)/
	mv $(OUT_DIR)/log $(OUT_DIR)/$(MM_LOGBAK)/
	tar -cf $(OUT_DIR)/$(MM_LOGBAK).tar $(OUT_DIR)/$(MM_LOGBAK)
	gzip $(OUT_DIR)/$(MM_LOGBAK).tar
	rm -rf $(OUT_DIR)/$(MM_LOGBAK)/
	rm -rf $(OUT_DIR)/*.con
	mv $(OUT_DIR)/$(MM_LOGBAK).tar.gz ./logbak/

deletelog:
	rm -rf $(OUT_DIR)/*.log*
	rm -rf $(OUT_DIR)/log/*.*

rebuilddatabase:
	sqlite3 Output/OptionMM.db < OptionMarketMakerSystem/database_schema.sql
