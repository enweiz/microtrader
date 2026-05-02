#include "ommglobals.h"
#include "functions.h"

#include <log4cplus/logger.h>
#include <log4cplus/fileappender.h>
#include <log4cplus/asyncappender.h>
#include <log4cplus/loggingmacros.h>
#include <log4cplus/configurator.h>

#include "OrderService.h"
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
#include "PersistenceService.h"
#include "TimeService.h"
#include "StrategyLogService.h"

#if (defined _USE_CTP) || (defined _USE_CTP_MINI2)
#include "FTDCService.h"
#endif

#ifdef _USE_ESUNNY
#include "EsunnyService.h"
#endif

#ifdef _USE_ESUNNY_V10
#include "DstarService.h"
#endif

#ifdef _USE_CTP
#include "TcpShmService.h"
#endif

#ifdef _USE_YD
#include "YDService.h"
#endif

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
#include "repo_version.h"

using namespace std;
using namespace log4cplus;

#define RED     "\033[31m"      /* Red */
#define WHITE   "\033[37m"      /* White */

 std::atomic<bool> IS_RUNNING = false;

void sighandler(int signum)
{
	cout << "Caught signal:" << signum << endl;

	// 刷库移到OrderService::getInstance().stopOnUnexpectedExit()调用的shotdown()里面做

	// 显示停止各个服务，以指定服务停止的顺序
	bool stopSuccess = true;
	bool ret = PostTradeService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = OrderService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = StrategyManager::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = ClientService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = RiskControllerManager::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	// YieldCurveManager and PortfolioManager 的析构函数什么事都没做。
	ret = VolatilityService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = RiskService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = PersistenceService::PersistenceService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = InstrumentManager::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = StrategyLogService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	// MarketDataService的析构函数什么事都没做。
	#ifdef _USE_CTP_MINI2
		if (CTP_TRADE_API_AVAILABLE_FLAG)
		{
			ret = FTDCService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	#ifdef _USE_CTP
		if (CTP_TRADE_API_AVAILABLE_FLAG)
		{
			ret = FTDCService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	#ifdef _USE_ESUNNY
		if (ESUNNY_TRADE_API_AVAILABLE_FLAG)
		{
			ret = EsunnyService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	#ifdef _USE_ESUNNY_V10
		if (DSTAR_TRADE_API_AVAILABLE_FLAG)
		{
			ret = DstarService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	#ifdef _USE_YD
		if (YD_TRADE_API_AVAILABLE_FLAG)
		{
			ret = YDService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	#ifdef _USE_CTP
		if (TCPSHM_TRADE_API_AVAILABLE_FLAG)
		{
			ret = TcpShmService::getInstance().stopOnUnexpectedExit();
			stopSuccess  = stopSuccess && ret;
		}
	#endif

	// TimeService和TradingTimeManager未定义析构函数
	ret = MessagingService::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	ret = DatabaseManager::getInstance().stopOnUnexpectedExit();
	stopSuccess  = stopSuccess && ret;
	
	if(ret)
	{
		cout << "程序以指定顺序正确停止运行" << endl;
	}else{
		cout << "程序意外停止，且未能以指定顺序停止运行" << endl;
	}

    // exit(1);
	IS_RUNNING = false;
}

int main()
{
    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

	IS_RUNNING = true;

	try
	{
		printf("version: %s\n", REPO_VERSION);
		printf("date: %s\n", REPO_DATE);
		printf("hash: %s\n", REPO_HASH);

		static_assert(is_shared_ptr<std::shared_ptr<Strategy>>::value, "");
		static_assert(!is_shared_ptr<int>::value, "");

		log4cplus::initialize();

		initializeLogger("OrderService", 20 * 1048576, 20);
		initializeLogger("Main", 20 * 1048576, 1);
		initializeLogger("DatabaseManager", 20 * 1048576, 10);
		initializeLogger("PortfolioManager", 20 * 1048576, 1);

		initializeLogger("InstrumentManager", 200 * 1048576, 10);
		initializeLogger("MessagingService", 200 * 1048576, 20);
		initializeLogger("MarketDataService", 200 * 1048576, 20);

		initializeLogger("FTDCService", 50 * 1048576, 20);
#ifdef _USE_CTP
		initializeLogger("TcpShmService", 20 * 1048576, 20);
#endif
        
#ifdef _USE_ESUNNY
		initializeLogger("EsunnyService", 20 * 1048576, 20);
#endif

#ifdef _USE_ESUNNY_V10
		initializeLogger("DstarService", 50 * 1048576, 20);
#endif
#ifdef _USE_YD
		initializeLogger("YDService", 200 * 1048576, 20);
#endif

		initializeLogger("RiskService", 200 * 1048576, 20);
		initializeLogger("VolatilityService", 100 * 1048576, 20);
		initializeLogger("VolPrint", 100 * 1048576, 20);

		initializeLogger("Parser", 20 * 1048576, 10);
		initializeLogger("OptionPricing", 200 * 1048576, 20);
		initializeLogger("ClientService", 20 * 1048576, 1);

		initializeLogger("StrategyManager", 20 * 1048576, 10);
		initializeLogger("MarketDataRecords", 100 * 1048576, 10);
		initializeLogger("RiskControllerManager", 20 * 1048576, 1);

		initializeLogger("TimeService", 20 * 1048576, 1);
		initializeLogger("PersistenceService", 200 * 1048576, 20);
		initializeLogger("StrategyLogService", 20 * 1048576, 10);

		logger = Logger::getInstance(stringToTString("Main"));
		optionPricingLogger = Logger::getInstance(stringToTString("OptionPricing"));

		loadConfigurationJSON("config.json");
		loadTradeApiConfigurationJSON("configtradeapi.json");

		if (DatabaseManager::getInstance().initialize() == false)
		{
			LOG4CPLUS_ERROR(logger, "数据库服务初始化失败！系统将退出……");
			return 1;
		}

		cout << "POTS system ver. 1.0.200.20221129-dev合并" << endl;
		cout << "System is Starting..." << endl;

		activemq::library::ActiveMQCPP::initializeLibrary();

		// TODO: 用配置文件
		// failover保证MQ断开后会重连
		cout << "Starting MessagingService..." << endl;
		MessagingService::getInstance().start();
		TradingTimeManager::getInstance();

		cout << "Initializing TimeService..." << endl;
		TimeService::getInstance().initialize(chrono::system_clock::now(), "holidays.json");

		cout << "Starting RiskService..." << endl;
		RiskService::getInstance().initialize(RISK_CALCULATION_INTERVAL, RISK_PUBLISH_INTERVAL);

#ifdef _USE_CTP_MINI2
		if (CTP_TRADE_API_AVAILABLE_FLAG)
		{
			cout << "FTDC: mini2" << endl;
			IPlatformService& ftdcExchangeService = FTDCService::getInstance();
			cout << "Starting FTDCService..." << endl;
            cout << RED << "INVESTOR_ID:" << INVESTOR_ID  << WHITE << endl; 
			ftdcExchangeService.start();
		}
#endif

#ifdef _USE_CTP
		if (CTP_TRADE_API_AVAILABLE_FLAG)
		{
			cout << "FTDC: traditional" << endl;
			IPlatformService& ftdcExchangeService = FTDCService::getInstance();
			cout << "Starting FTDCService..." << endl;
            cout << RED << "INVESTOR_ID:" << INVESTOR_ID  << WHITE << endl; 
			ftdcExchangeService.start();
		}
#endif

#ifdef _USE_ESUNNY
		if (ESUNNY_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& esunnyService = EsunnyService::getInstance();
			cout << "Starting EsunnyService..." << endl;
            cout << RED << "ESUNNY_USERNAME:" << ESUNNY_USERNAME << WHITE << endl; 
            esunnyService.start();
		}
#endif

#ifdef _USE_ESUNNY_V10
		if (DSTAR_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& dstarService = DstarService::getInstance();
			cout << "Starting EsunnyV10 Service..." << endl;
            cout << RED << "ESUNNYV10_USERNAME:" << DSTAR_ACCOUNTNO << WHITE << endl; 
            dstarService.start();
		}
#endif

#ifdef _USE_YD
		if (YD_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& ydService = YDService::getInstance();
			cout << "Starting yd Service..." << endl;
            cout << RED << "YD_USERNAME:" << YD_USERNAME << WHITE << endl; 
            ydService.start();
		}
#endif

#ifdef _USE_CTP
		if (TCPSHM_TRADE_API_AVAILABLE_FLAG)
		{
			IPlatformService& tcpshmService = TcpShmService::getInstance();
			cout << "Starting TcpShmService..." << endl;
			tcpshmService.start();
		}
#endif

		cout << "Initializing MarketDataService..." << endl;
		MarketDataService::getInstance().initialize();
		cout << "Starting MarketDataService..." << endl;
		if(MarketDataService::getInstance().start() == false)
        {
			LOG4CPLUS_ERROR(logger, "MarketDataService初始化失败！程序退出！");
			std::cerr << "MarketDataService start failed. Exit now." << std::endl;
			return -1;
        }

		cout << "Starting StrategyLogService..." << endl;
		StrategyLogService::getInstance().start();

		cout << "Starting InstrumentManager..." << endl;
		if (InstrumentManager::getInstance().initialize() == false)
		{
			LOG4CPLUS_ERROR(logger, "InstrumentManager初始化失败！程序退出！");
			std::cerr << "Instrument Manager start failed. Exit now." << std::endl;
			return -1;
		}

        if (PERSIST_ENABLE)
		{
            cout << "Starting PersistenceService..." << endl;
			if (PersistenceService::PersistenceService::getInstance().start() == false)
			{
				LOG4CPLUS_ERROR(logger, "InstrumentManager初始化失败！程序退出！");
				std::cerr << "Instrument Manager start failed. Exit now." << std::endl;
				return -1;
			}
        } else {
            cout << "Don't initializing PersistenceService..." << endl;
        }

		cout << "Starting RiskService..." << endl;
		if (RiskService::getInstance().start() == false)
		{
			LOG4CPLUS_ERROR(logger, "RiskService 初始化失败！程序退出！");
			std::cerr << "RiskService start failed. Exit now." << std::endl;
			return -1;
		}

		// 只有期权才启动定价引擎 但是初始化还要进行  客户端有交互
		//dev适配 挪动位置
		cout << "Starting VolatilityService..." << endl;
		VolatilityService::getInstance().initialize(100);
		//dev适配 挪动位置end

		if (VolatilityService::getInstance().start() == false)
		{
			LOG4CPLUS_ERROR(logger, "VolatilityService 初始化失败！程序退出！");
			std::cerr << "VolatilityService start failed. Exit now." << std::endl;
			return -1;
		}

		cout << "Starting PortfolioManager..." << endl;
		PortfolioManager::getInstance().initialize();

		cout << "Starting RiskControllerManager..." << endl;
		RiskControllerManager::getInstance().initialize();

		cout << "Starting ClientService..." << endl;
		if (ClientService::getInstance().start() == false)
		{
			LOG4CPLUS_ERROR(logger, "ClientService 初始化失败！程序退出！");
			std::cerr << "ClientService start failed. Exit now." << std::endl;
			return -1;
		}

		cout << "Initializing StrategyManager..." << endl;
		if (false == StrategyManager::getInstance().initialize())
		{
			LOG4CPLUS_ERROR(logger, "StrategyManager初始化失败！程序退出！");
			std::cerr << "Strategy Manager start failed. Exit now." << std::endl;
			return -1;
		}

		cout << "Starting StrategyManager PublishThread..." << endl;
		if (false == StrategyManager::getInstance().startPublishThread(true))
		{
			LOG4CPLUS_ERROR(logger, "StrategyManager PublishThread 失败！程序退出！");
			std::cerr << "StrategyManager PublishThread failed. Exit now." << std::endl;
			return -1;
		}

		cout << "Initializing OrderService..." << endl;
		OrderService::getInstance().initialize();
		cout << "Starting OrderService..." << endl;

		if (OrderService::getInstance().start(true) == false)
		{
			LOG4CPLUS_ERROR(logger, "OrderService 初始化失败！程序退出！");
			std::cerr << "OrderService start failed. Exit now." << std::endl;
			return -1;
		}

		cout << "Initializing PostTradeService..." << endl;
		PostTradeService::getInstance().initialize();
		cout << "Starting PostTradeService..." << endl;
		PostTradeService::getInstance().start();

        // 系统整体起来后执行撤留单
        InstrumentManager::getInstance().deleteOutOfControlOrdersRequest();
		cout << "System has started successfully." << endl;

		while (IS_RUNNING)
		{
			this_thread::sleep_for(1s);
            reloadLogJSON("config.json");
		}

		cout << "结束main函数循环" << endl;
	}
	catch (InternalErrorCode e)
	{
		switch (e)
		{
		// case JVM_INITIALIZATION_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "无法初始化JVM！系统将退出！");
		// 	break;
		// case JAVA_CALLBACK_REGISTRATION_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "无法注册JAVA回报处理函数！系统将退出！");
		// 	break;
		// case JAVA_GENERAL_ERROR:
		// 	LOG4CPLUS_ERROR(logger, "JAVA函数出错！系统将退出！");
		// 	break;
		// case ROOTNET_LOGIN_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网登陆出错！系统将退出！");
		// 	break;
		// case ROOTNET_CPACKAGEOBJ_INITIALIZATION_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网CPackage对象无法初始化！系统将退出！");
		// 	break;
		// case ROOTNET_CPACKAGEOBJ_DESTROY_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网CPackage对象无法销毁！系统将退出！");
		// 	break;
		// case ROOTNET_SENDORDER_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网下单失败！系统将退出！");
		// 	break;
		// case ROOTNET_EXCHANGE_MESSAGE_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网交互失败！系统将退出！");
		// 	break;
		// case ROOTNET_DOWNLOAD_INSTRUMENTS_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "根网下载合约失败！系统将退出！");
		// 	break;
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

		// case MQ_INITIALIZATION_FAILURE:
		// 	LOG4CPLUS_ERROR(logger, "无法初始化MQ！系统将退出！");
		// 	break;
		// case MQ_INITIALIZATION_ERROR:
		// 	LOG4CPLUS_ERROR(logger, "初始化MQ时出错！系统将退出！");
		// 	break;

		case DSTAR_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化易盛v10时出错！系统将退出！");
			break;
		case MESSAGE_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化消息服务出错！系统将退出！");
			break;
		case MARKET_DATA_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化行情服务时出错！系统将退出！");
			break;
		case RISK_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化risk模块时出错！系统将退出！");
			break;
		case CLIENT_INIT_ERROR:
			LOG4CPLUS_ERROR(logger, "初始化客户端模块时出错！系统将退出！");
			break;
		case STRATEGY_INIT_ERROR:
			LOG4CPLUS_ERROR(logger, "初始化策略模块时出错！系统将退出！");
			break;
		case ORDER_INIT_ERROR:
			LOG4CPLUS_ERROR(logger, "初始化报单模块时出错！系统将退出！");
			break;
		case TIME_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化时间服务时出错！系统将退出！");
			break;
		case FTDC_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化FTDC时出错！系统将退出！");
			break;
		case YD_INIT_FAILURE:
			LOG4CPLUS_ERROR(logger, "初始化YD时出错！系统将退出！");
			break;
		case STRATEGY_LOG_INIT_ERROR:
			LOG4CPLUS_ERROR(logger, "初始化策略日志时出错！系统将退出！");
			break;
			

		case UNKNOWN_ERROR:
		default:
			LOG4CPLUS_ERROR(logger, "未知错误！系统将退出！");
			break;
		}
	}
	catch (exception& e)
	{
		cout << "出错！原因：" << e.what() << endl;
		LOG4CPLUS_ERROR(logger, "出错！原因：" << e.what());
	}
	catch (...)
	{
		cout << "出错！" << endl;
		LOG4CPLUS_ERROR(logger, "出错！");
	}
	return 0;
}
