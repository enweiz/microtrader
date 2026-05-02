#include "ommglobals.h"
#include "functions.h"

#include <log4cplus/logger.h>
#include <log4cplus/fileappender.h>
#include <log4cplus/asyncappender.h>
#include <log4cplus/loggingmacros.h>
#include <log4cplus/configurator.h>

#include "OrderService.h"
#include "QuoteService.h"
#include "RiskService.h"
#include "VolatilityService.h"
#include "StrategyManager.h"
#include "MessagingService.h"
#include "MarketDataService.h"
#include "InstrumentManager.h"
#include "PortfolioManager.h"
#include "DatabaseManager.h"
#include "PostTradeService.h"
#include "IPlatformService.h"

#include "FTDCService.h"
#include "EsunnyService.h"
//#include "HundsunService.h"
//#include "HundsunO32Service.h"
//#include "RootnetService.h"

#include "YieldCurveManager.h"
#include "ClientService.h"
#include "RiskControllerManager.h"
#include "TradingTimeManager.h"
#include "ctpl.h"

#include <sstream>
#include <cstring>
#include <iostream>
#include <fstream>
#include <memory>
#include <string>

#include <chrono>
#include <thread>
#include <decaf/lang/Thread.h>
#include <fstream>

using namespace std;
using namespace log4cplus;

int main()
{
    try
    {
        OptionPricingUtilityTest test;
        test.test();
        static_assert(is_shared_ptr<std::shared_ptr<Strategy>>::value, "");
        static_assert(!is_shared_ptr<int>::value, "");

        log4cplus::initialize();

        initializeLogger("OrderService",         100 * 1048576, 100);
        initializeLogger("QuoteService",         100 * 1048576, 100);
        initializeLogger("Main",                 20 * 1048576, 1);
        initializeLogger("JNIManager",           20 * 1048576, 1);
        initializeLogger("PriceManager",         20 * 1048576, 20);
        initializeLogger("DatabaseManager",      20 * 1048576, 10);
        initializeLogger("PortfolioManager",     20 * 1048576, 1);
        initializeLogger("InstrumentManager",    200 * 1048576, 10);
        initializeLogger("MessagingService",     200 * 1048576, 20);
        initializeLogger("MarketDataService",    200 * 1048576, 20);
        initializeLogger("FTDCService",          20 * 1048576, 100);
        initializeLogger("RootnetService",       20 * 1048576, 10);
        initializeLogger("EsunnyService",        20 * 1048576, 100);
        initializeLogger("HundsunO32Service",    20 * 1048576, 100);
        initializeLogger("RiskService",          200 * 1048576, 50);
        initializeLogger("RootnetPerformance",   20 * 1048576, 1);
        initializeLogger("LockfreeQueue",        20 * 1048576, 10);
        initializeLogger("VolatilityCurve",      20 * 1048576, 10);
        initializeLogger("VolatilityService",    100 * 1048576, 100);
        initializeLogger("Parser",               20 * 1048576, 10);
        initializeLogger("OptionPricing",        200 * 1048576, 100);
        initializeLogger("ClientService",        20 * 1048576, 1);
        initializeLogger("StrategyManager",      20 * 1048576, 10);
        initializeLogger("TestingSnapshot",      20 * 1048576, 10);
        initializeLogger("ErrorOrdersAndTrades", 20 * 1048576, 1);
        initializeLogger("MarketDataRecords",    1000 * 1048576, 10);
		initializeLogger("YieldCurveManager",	 20 * 1048576, 1);
		initializeLogger("RiskControllerManager",20 * 1048576, 1);

        logger                     = Logger::getInstance( stringToTString("Main"));
        performanceLogger          = Logger::getInstance( stringToTString("RootnetPerformance"));
        optionPricingLogger        = Logger::getInstance( stringToTString("OptionPricing"));
        jniLogger                  = Logger::getInstance( stringToTString("JNIManager"));
        errorOrdersAndTradesLogger = Logger::getInstance( stringToTString("ErrorOrdersAndTrades"));

        loadConfigurationJSON("config.json");
		loadTradeApiConfigurationJSON("configtradeapi.json");

        if (DatabaseManager::getInstance().initialize() == false)
        {
            LOG4CPLUS_ERROR(logger, "数据库服务初始化失败！系统将退出……");
            return 1;
        }

		cout << "POTS system ver. 1.0.70.20201105-ManualQuote" << endl;
		cout << "System is Starting..." << endl;
		
		cout << "Initializing Holidays..." << endl;
		OptionPricingUtility::initHolidays();

        activemq::library::ActiveMQCPP::initializeLibrary();

        // TODO: 用配置文件
        // failover保证MQ断开后会重连
        cout << "Starting MessagingService..." << endl;
        MessagingService::getInstance().start();
        TradingTimeManager::getInstance();

        cout << "Starting RiskService..." << endl;
        RiskService::getInstance().initialize(RISK_CALCULATION_INTERVAL, RISK_PUBLISH_INTERVAL);
        cout << "Starting VolatilityService..." << endl;
        VolatilityService::getInstance().initialize(100);

		if (CTP_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& ftdcExchangeService = FTDCService::getInstance();
			cout << "Starting FTDCService..." << endl;
			ftdcExchangeService.start();
		}

		if (ESUNNY_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& esunnyService = EsunnyService::getInstance();
			cout << "Starting EsunnyService..." << endl;
			esunnyService.start();
		}

		//if (HUNDSUN_O32_TRADE_API_AVAILABLE_FLAG)
		//{
		//	IPlatformService& hundsunO32Service = HundsunO32Service::getInstance();
		//	cout << "Starting HundsunO32Service..." << endl;
		//	hundsunO32Service.start();
		//}

		//if (HUNDSUN_TRADE_API_AVAILABLE_FLAG)
		//{
		//	IPlatformService& hundsunService = HundsunService::getInstance();
		//	cout << "Initializing HundsunService..." << endl;
		//	if (!hundsunService.initialize())
		//	{
		//		cerr << "Initialize HundsunService failed, exiting..." << endl;
		//		return -1;
		//	}
		//	cout << "Starting HundsunService..." << endl;
		//	hundsunService.start();
		//}

        // 注意，InstrumentManager initialize前应保证所有柜台服务(RootnetService等)已启动
        // 因为InstrumentManager会尝试通过调用柜台服务接口给每个instrument指定一个下单柜台
        // 另外，当直接通过download方式更新Instrument数组时也需要调用柜台服务
        cout << "Initializing MarketDataService..." << endl;
        MarketDataService::getInstance().initialize();
        cout << "Starting MarketDataService..." << endl;
        MarketDataService::getInstance().start();

        cout << "Starting InstrumentManager..." << endl;
        if (InstrumentManager::getInstance().initialize() == false)
        {
            LOG4CPLUS_ERROR(logger, "InstrumentManager初始化失败！程序退出！");
            std::cerr << "Instrument Manager start failed. Exit now." << std::endl;
            return -1;
        }
        cout << "Starting RiskService..." << endl;
        RiskService::getInstance().start();
        cout << "Starting VolatilityService..." << endl;
        VolatilityService::getInstance().start();
        cout << "Starting PortfolioManager..." << endl;
        PortfolioManager::getInstance().initialize();
        cout << "Starting YieldCurveManager..." << endl;
		YieldCurveManager::getInstance().initialize();
		cout << "Starting RiskControllerManager..." << endl;
		RiskControllerManager::getInstance().initialize();
		cout << "Starting ClientService..." << endl;
		ClientService::getInstance().start();

        cout << "Starting StrategyManager..." << endl;
        if (false == StrategyManager::getInstance().initialize())
        {
            LOG4CPLUS_ERROR(logger, "StrategyManager初始化失败！程序退出！");
            std::cerr << "Strategy Manager start failed. Exit now." << std::endl;
            return -1;
        }

        cout << "Initializing OrderService..." << endl;
        OrderService::getInstance().initialize();
        cout << "Starting OrderService..." << endl;
        OrderService::getInstance().start(true);

        cout << "Initializing QuoteService..." << endl;
        QuoteService::getInstance().initialize();
        cout << "Starting QuoteService..." << endl;
        QuoteService::getInstance().start(true);
        
        cout << "Initializing PostTradeService..." << endl;
        PostTradeService::getInstance().initialize();
        cout << "Starting PostTradeService..." << endl;
        PostTradeService::getInstance().start();

		cout << "System has started successfully." << endl;

		while (true)
		{
			this_thread::sleep_for(1s);
		}
        //string input;
        //while (cin >> input)
        //{
        //    if (input == "exit")
        //        break;
        //    this_thread::sleep_for(500ms);
        //}
    }  
    catch(InternalErrorCode e)
    {
        switch (e)
        {
        case JVM_INITIALIZATION_FAILURE:
            LOG4CPLUS_ERROR(logger, "无法初始化JVM！系统将退出！");
            break;  
        case JAVA_CALLBACK_REGISTRATION_FAILURE:
            LOG4CPLUS_ERROR(logger, "无法注册JAVA回报处理函数！系统将退出！");
            break;  
        case JAVA_GENERAL_ERROR:
            LOG4CPLUS_ERROR(logger, "JAVA函数出错！系统将退出！");
            break;  
        case ROOTNET_LOGIN_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网登陆出错！系统将退出！");
            break;  
        case ROOTNET_CPACKAGEOBJ_INITIALIZATION_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网CPackage对象无法初始化！系统将退出！");
            break;  
        case ROOTNET_CPACKAGEOBJ_DESTROY_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网CPackage对象无法销毁！系统将退出！");
            break;  
        case ROOTNET_SENDORDER_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网下单失败！系统将退出！");
            break;  
        case ROOTNET_EXCHANGE_MESSAGE_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网交互失败！系统将退出！");
            break;  
        case ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE:
            LOG4CPLUS_ERROR(logger, "根网下载合约失败！系统将退出！");
            break;  
        case PORTFOLIO_MISSING:
            LOG4CPLUS_ERROR(logger, "无法找到Portfolio！系统将退出！");
            break;  
        case FTDC_SENDORDER_FAILURE:
            LOG4CPLUS_ERROR(logger, "FTDC下单失败！系统将退出！");
            break;  
        case FTDC_NOT_LOGIN:
            LOG4CPLUS_ERROR(logger, "FTDC未登陆！系统将退出！");
            break;  
        case FTDC_BAD_QUERY:
            LOG4CPLUS_ERROR(logger, "FTDC查询失败！系统将退出！");
            break;  
        case FTDC_QUERY_TIMEOUT:
            LOG4CPLUS_ERROR(logger, "FTDC查询超时！系统将退出！");
            break;  
        case FTDC_QUERY_ERROR:
            LOG4CPLUS_ERROR(logger, "FTDC查询出错！系统将退出！");
            break;  
        case INSTRUMENT_FILTERING_INSERT_DB_FAILURE:
            LOG4CPLUS_ERROR(logger, "下载合约时无法写入数据库！系统将退出！");
            break;  
        case INSTRUMENT_FILTERING_ERROR:
            LOG4CPLUS_ERROR(logger, "下载合约时出错！系统将退出！");
            break;  
        case INSTRUMENT_REFRESH_ERROR:
            LOG4CPLUS_ERROR(logger, "无法更新合约列表！系统将退出！");
            break;  
        case MQ_INITIALIZATION_FAILURE:
            LOG4CPLUS_ERROR(logger, "无法初始化MQ！系统将退出！");
            break;  
        case MQ_INITIALIZATION_ERROR:
            LOG4CPLUS_ERROR(logger, "初始化MQ时出错！系统将退出！");
            break;  
        case UNKNOWN_ERROR:
        default:
            LOG4CPLUS_ERROR(logger, "未知错误！系统将退出！");
            break;  
        }
    }
    catch (exception & e)
    {
		cout << "回报处理函数出错！原因：" << e.what() << endl;
        LOG4CPLUS_ERROR(logger, "回报处理函数出错！原因：" << e.what());
    }
    catch(...)
    {
		cout << "出错！" << endl;
        LOG4CPLUS_ERROR(logger, "出错！");
    }
    return 0;
}

