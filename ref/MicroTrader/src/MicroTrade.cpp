#include "MicroTrade.h"
#include "Common.h"

//#include "md/depthmduserapi.h"
//
//void OnDepthMarketDataCallBack(int ident, void * pdata, void * perrdata, int errcode, bool islast)
//{
//	switch(ident)
//	{
//	case cbt_OnUserLogin:
//		cout << "五档行情服务器登陆成功" << errcode << endl;
//		SubscribeMarketData(g_depthinstrument);
//		break;
//	case cbt_OnRspSubMarketData:
//		if ( errcode == 0)
//			cout << "五档" << g_depthinstrument << "订阅成功" << endl;
//		else
//			cout << "五档" << g_depthinstrument << "订阅失败" << endl;
//		break;
//	case cbf_OnRtnDepthMarketData:
//		if (pdata)
//			G_pDataCenter->AddTickData((CThostFtdcDepthMarketDataField *)pdata, true);
//		break;
//	}
//}
//
//bool IsValidClient()
//{
//	CIniFile IniFlie;
//
//	IniFlie.SetPath("C:\\WINDOWS\\license.ini");
//
//	if(IniFlie.ReadFile() && IniFlie.FindKey("license") != CIniFile::noID)
//	{
//		string SerialNumber = IniFlie.GetValue("license", "SN");
//		if (SerialNumber == "31332263F980F55E5666F5997321F5B8")
//			return true;
//	}
//
//	return false;
//}
//
//void SetAppCurrentDir()
//{
//	char szCurPath[MAX_PATH] = {0};//定义一个字符串数据，长度为MAX_PATH ,MAX_PATH是预定义的宏，一般是个数字常量如256
//
//	GetModuleFileName(NULL, szCurPath, MAX_PATH);
//
//	char* p = szCurPath;
//	while(strchr(p,'\\'))
//	{
//		p = strchr(p,'\\');
//		p++;
//	}
//	*p = '\0';
//
//	SetCurrentDirectory(szCurPath);
//}

int main(int argc, const char* argv[])
{
	cerr << "/*-----------------------LinuxCTP FutrueTradeSystem-----------------------------*/" << endl;
	//SetAppCurrentDir();
	CheckExistDirectory("TickData");
	CheckExistDirectory("TradingLog");
	CheckExistDirectory("Config");
	CheckExistDirectory("MarketData");
	CheckExistDirectory("udpmd");
	CheckExistDirectory("History");
	CheckExistDirectory("td");
	CheckExistDirectory("tcpmd");
	/*-----------------------Create Log Threads------------------------------------*/
	G_CtpLog = new CtpLog();
	G_CtpLog->Start();
	/*-----------------------Create data processing threads-------------------------------*/
	G_pDataCenter = new IDataCenter(&G_MarketDataStore);
	G_pDataCenter->Start();
	g_isBackTest = false;
	bool AutoReadConfig = false;

	if (!g_isBackTest)
	{
		g_hEvent = event_create(true, false);
		event_wait(g_hEvent);
		event_reset(g_hEvent);
		G_pDataCenter->InitAccounts();
		Sleep(1000);
		/*-----------------------Initialize TCP MarketData Receiving Threads -----------------------------*/
		cout << "/*-----------------------Initialize TCP MarketData-----------------------------*/" << endl;
		G_ptcpMdApi = CThostFtdcMdApi::CreateFtdcMdApi("tcpmd/");
		G_ptcpMdSpi = new CtpMdSpi(G_ptcpMdApi,G_pDataCenter);                // 创建回调处理类对象MdSpi
		G_ptcpMdApi->RegisterSpi(G_ptcpMdSpi);                                // 注册事件类
		G_ptcpMdApi->RegisterFront(g_tcpmdFront);		                   // 注册行情前置地址 	
		G_ptcpMdApi->Init();                                               // 接口线程启动, 开始工作
		/*-----------------------初始化UDP行情接收线程-----------------------------*/
		if (strlen(g_udpmdFront) > 0)
		{
			Sleep(200);
			cout << "/*-----------------------Initialize UDP MarketData Receiving Threads-----------------------------*/" << endl;
			G_pudpMdApi = CThostFtdcMdApi::CreateFtdcMdApi("udpmd/", true);
			G_pudpMdSpi = new CtpMdSpi(G_pudpMdApi,G_pDataCenter);            
			G_pudpMdApi->RegisterSpi(G_pudpMdSpi);                             
			G_pudpMdApi->RegisterFront(g_udpmdFront);		                   
			G_pudpMdApi->Init();                                               
		}	
		/*-----------------------创建五档行情接口--------------------------------*/
		if (strlen(g_depthinstrument) > 0)
		{
			//Sleep(1000);
			//cout << "/*-----------------------创建五档行情接口---------------------------*/" << endl;
			//CreateDepthMdApi("000312", "000312", OnDepthMarketDataCallBack);
		}
		/*-----------------------------------------------------------------------*/

		// ......
		// 这里可以循环检查配置文件有没有更新，如果有更新可以立马更新参数
		while (AutoReadConfig)
			Sleep(1000);

		/*-----------------------等待接口线程退出-----------------------------------*/
		G_ptcpMdApi->Join();

		/*-----------------------释放各种对象-----------------------------------*/
		if(G_ptcpMdApi)
			G_ptcpMdApi->Release();   // 接口对象释放

		if (G_pudpMdApi)
			G_pudpMdApi->Release();
		/*----------------------------------------------------------------------*/
	}
	else
	{
		G_pDataCenter->BackTest_Init();
		string TickFileName;
		cout << "输入需要回测的合约名:";
		string strInstrument;
		cin >> strInstrument;
		cout << "输入需要回测的Tick数据(文件名):";
		while(cin >> TickFileName)
		{
			G_pDataCenter->BackTest_LoadTickData(strInstrument, TickFileName);
			G_pDataCenter->BackTest_Run();
			cout << "继续输入Tick数据(文件名):";
		}
	}

	return 0;
	
}