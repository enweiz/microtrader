// Common.h : 常用数据类型
//
#ifndef COMMON_H_
#define COMMON_H_

#include "stdio.h"
#include "time.h"
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <iostream>
#include <cmath>
#include "CtpLog.h"

#include <string.h>
#include "Event.h"
using namespace std;

#define MAX_PIRCE   10000000
#define MAX_VOLUME  500000000


#ifdef _WIN32
	#include <windows.h>
	#include <direct.h>
	#include <io.h> //_access 所需头文件
	
	#define sprintf	 sprintf_s
	#define snprintf _snprintf_s
	#define vsnprintf vsnprintf_s
	#define strncpy(str2, str1, size)  strcpy_s((str2), (size), (str1))  //strncpy_s
	#define strcpy strcpy_s
	#define sscanf sscanf_s
	#define strtok_r strtok_s
	
	//#define localtime localtime_s
#else
	#include <unistd.h>//_access 所需头文件
	#include <sys/mman.h>
	#include <sys/time.h>

	unsigned int timeGetTime();
	typedef unsigned long int DWORD;
	#define _countof(_Array)  (sizeof(_Array) / sizeof(_Array[0]))
	#define PAUSE printf("Press Enter key to continue..."); fgetc(stdin);
	#define ZeroMemory(Destination,Length) memset((Destination),0,(Length))
	#define byte unsigned char
	#define Sleep(num) usleep(num*1000)
#endif



enum PERIOD_TYPE
{
	ptM1 = 0,		// 1  分钟
	ptM2 = 1,       // 2  分钟
	ptM3,     	// 3  分钟 
	ptM5,		// 5  分钟 
	ptM15,		// 15 分钟 
	ptM30,		// 30 分钟
	ptH1,		// 1  小时 
	ptH2,		// 2  小时
	ptH4,		// 4  小时 
	ptD1,		// 每天 
	ptTest      // 用于回测的K线，多为1分钟线
};

enum PERIOD
{
	PERIOD_M1     = 1,		// 1  分钟
	PERIOD_M2     = 2,     	// 2  分钟
	PERIOD_M3     = 3,     	// 3  分钟 
	PERIOD_M5     = 5,		// 5  分钟 
	PERIOD_M15    = 15,		// 15 分钟 
	PERIOD_M30    = 30,		// 30 分钟
	PERIOD_H1     = 60,		// 1  小时 
	PERIOD_H2     = 120,	// 2  小时
	PERIOD_H4     = 240,	// 4  小时 
	PERIOD_D1	  = 1440	// 每天 
};

enum MA_METHOD 
{
	MODE_SMA = 0,  // 简单移动平均数
	MODE_EMA,	   // 指数移动平均数
	MODE_SMMA,	   // 平滑移动平均数
	MODE_LWMA      // 线性移动平均数
};

enum APPLIED_PRICE
{
	PRICE_CLOSE = 0,	// 平仓价 
	PRICE_OPEN,			// 开仓价 
	PRICE_HIGH,			// 最高价 
	PRICE_LOW,			// 最低价 
	PRICE_MEDIAN,		// 中间价(high+low)/2. 
	PRICE_TYPICAL,		// 典型价格 (high+low+close)/3. 
	PRICE_WEIGHTED		// 价格 (high+low+close+close)/4. 
};

enum TRADE_TYPE 
{
	OP_NONE      = 0,    // 无操作
	OP_BUY       = 1,	 // 买进
	OP_SELL      = 2,	 // 卖出
	OP_BUYSTOP   = 4,    // 追买(条件单，最新价大于等于条件价时入场做多)
	OP_SELLSTOP  = 8,    // 追卖(条件单，最新价小于等于条件价时入场做空)
	OP_CloseBuy  = 16,   // 买平
	OP_CloseSell = 32,    // 卖平
	OP_ALL       = OP_BUY | OP_SELL | OP_BUYSTOP | OP_SELLSTOP | OP_CloseBuy | OP_CloseSell 
};

enum OrderStatus 
{
	os_submit,				// 本地提交
	os_submit_ok,			// ctp服务器返回提交成功
	os_submit_fail,			// ctp服务器返回提交失败
	os_alltraded,			// 全部成交 (-终结态-)
	os_parttraded_in,		// 部分成交还在队列中
	os_parttraded_out,		// 部分成交不在队列中 (-终结态-)
	os_notrade_in,          // 未成交在队列中 
	os_notrade_out,         // 未成交不在队列中 (-终结态-)
	os_canceled,            // 已撤单 (-终结态-)
	os_suspend,             // 报单挂起态，对应尚未触法
	os_active,              // 激活态，对应已触发
	os_localorder,          // 本地预埋单
	os_unknown              // 未知
};

enum OrderDeleteStatus
{
	ods_waitfordelete,      // 等待撤单
	ods_canceling,          // 已发撤单指令，撤单中
	ods_canceled            // 已撤，撤单成功
};

enum OrderCloseStatus
{
	ocs_total,               // 还未开仓
	ocs_waitforclose,       // 等待平仓
	ocs_closing,            // 已发送平仓指令
	ocs_closed,				// 已平仓
	ocs_max
};

enum TRADE_MSG
{
	TM_OnRspOrderInsert,    // 报单录入(期货公司，CTP前置机响应)
	TM_OnRtnOrder,          // 报单交易所响应
	TM_OnRtnTrade,          // 报单成交
	TM_OnRspOrderAction     // 报单修改响应，目前只有撤单
};

enum TradeCmd         // 指令类型
{
	TC_UNKNOW,		  // 未知指令
	TC_BUY,           // 买指令
	TC_BUYHALF,       // 买一半，最低1手
	TC_SELL,          // 卖指令
	TC_SELLHALF,      // 卖一半，最低1手
	TC_DEL	          // 删除所有挂单，平掉所有持仓
};

enum TREND         // 趋势类型
{
	TREND_UNKNOW,
	TREND_UP,      // 当前分钟最低价在指标线之上，挂多单
	TREND_DOWN,	   // 当前分钟最高价在指标线之下，挂空单
	TREND_CROSS,   // 当前分钟线与指标线相交
};

const enum PERIOD cPeriodArr[ptTest+1] = {PERIOD_M1,PERIOD_M2,PERIOD_M3,PERIOD_M5,PERIOD_M15,PERIOD_M30,PERIOD_H1,PERIOD_H2,PERIOD_H4,PERIOD_D1,PERIOD_M1};

int TimeHour(time_t t);
int TimeMinute(time_t t);
int TimeSecond(time_t t);
int MilliSecondOfDay();
int TradeIDToInt(char* pBuf);
string TimeToStr(time_t t);
string TimeToStr1(time_t t);
string GetNowDate();
string GetNowTime();
time_t GetNow();
OrderStatus GetLocalStatus(char ctpStatus);
void _log(string logmsg, int fileid = 0, bool boScreen = false);
bool ValidPrice(double price);
bool equal(double val1, double val2);
bool largerthan(double val1, double val2);
bool smallerthan(double val1, double val2);
double _min(double val1, double val2);
double _max(double val1, double val2);
double normalizedouble(double val, double minspread);
void CheckExistDirectory(string dir);


//////////////////////////////////////////////////////////////////////////
///此处定义全局变量
//////////////////////////////////////////////////////////////////////////
extern bool g_isBackTest;
extern bool g_isSimulation;
// 日志线程
extern CtpLog* G_CtpLog;

extern char g_Instruments[1024];
extern char g_mdBrokerID[11];
extern char g_mdInvestorID[13];
extern char g_mdPassWord[41];

// tcp行情前置机地址
extern char g_tcpmdFront[100];
// udp行情前置机地址
extern char g_udpmdFront[100];
// 要订阅的五档合约
extern char g_depthinstrument[100];

extern char g_TradingDay[9];
extern int g_RequestId;    //请求编号
extern int g_OrderRef;    // 报单引用

#endif