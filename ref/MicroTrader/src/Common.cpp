#include "Common.h"
#include <float.h>
#include <sys/stat.h>//mkdir 头文件

#ifdef _MSC_VER
#include "api/trade/win/public/ThostFtdcUserApiStruct.h"
#else
#include "api/trade/linux64/public/ThostFtdcUserApiStruct.h"
#endif

//#include <string.h>


char g_Instruments[1024];
char g_mdBrokerID[11];
char g_mdInvestorID[13];
char g_mdPassWord[41];

// tcp行情前置机地址
char g_tcpmdFront[100];
// udp行情前置机地址
char g_udpmdFront[100];
// 要订阅的五档行情
char g_depthinstrument[100] = { 0 };

char g_TradingDay[9] = { 0 };
int g_RequestId;     //请求编号
int g_OrderRef;      // 报单引用
bool g_isBackTest = false;
bool g_isSimulation = true;


#ifdef _MSC_VER
int TimeHour(time_t t)
{
	struct tm RetTm;
	int Ret = -1;
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
		Ret = RetTm.tm_hour;
	return Ret;
}

int TimeMinute(time_t t)
{
	struct tm RetTm;
	int Ret = -1;
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
		Ret = RetTm.tm_min;
	return Ret;
}

int TimeSecond(time_t t)
{
	struct tm RetTm;
	int Ret = -1;
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
		Ret = RetTm.tm_sec;
	return Ret;
}

string TimeToStr(time_t t)
{
	struct tm RetTm;
	string Ret = "";
	char  strtime[40];
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
	{
		strftime(strtime, sizeof(strtime), "%Y-%m-%d %H:%M", &RetTm);
		Ret = strtime;
	}
	return Ret;

}

std::string TimeToStr1(time_t t)
{
	struct tm RetTm;
	string Ret = "";
	char  strtime[40];
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
	{
		strftime(strtime, sizeof(strtime), "%H:%M:%S", &RetTm);
		Ret = strtime;
	}
	return Ret;
}
int MilliSecondOfDay()
{
	time_t t = time(NULL);
	struct tm RetTm;
	int Ret = -1;
	errno_t err;

	err = localtime_s(&RetTm, &t);
	if (!err)
		Ret = (RetTm.tm_hour * 3600 + RetTm.tm_min * 60 + RetTm.tm_sec) * 1000;
	return Ret;
}

std::string GetNowDate()
{
	struct tm RetTm;
	string Ret = "";
	char  strtime[40];
	errno_t err;

	time_t now_time;
	now_time = time(NULL);

	err = localtime_s(&RetTm, &now_time);
	if (!err)
	{
		strftime(strtime, sizeof(strtime), "%Y%m%d", &RetTm);
		Ret = strtime;
	}
	return Ret;
}

std::string GetNowTime()
{
	struct tm RetTm;
	string Ret = "";
	char  strtime[40];
	errno_t err;

	time_t now_time;
	now_time = time(NULL);

	err = localtime_s(&RetTm, &now_time);
	if (!err)
	{
		strftime(strtime, sizeof(strtime), "%H:%M:%S", &RetTm);
		Ret = strtime;
	}
	return Ret;
}
#else
int TimeHour(time_t t)
{
	time_t timep = t;
	time(&timep);
	char tmp[64];
	strftime(tmp, sizeof(tmp), "%H", localtime(&timep));
	return atoi(tmp);
}

int TimeMinute(time_t t)
{
	time_t timep = t;
	time(&timep);
	char tmp[64];
	strftime(tmp, sizeof(tmp), "%M", localtime(&timep));
	return atoi(tmp);
}

int TimeSecond(time_t t)
{
	time_t timep = t;
	time(&timep);
	char tmp[64];
	strftime(tmp, sizeof(tmp), "%S", localtime(&timep));
	return atoi(tmp);
}

string TimeToStr(time_t t)
{
	time_t timep = t;
	time(&timep);
	char tmp[64];
	strftime(tmp, sizeof(tmp), "%Y-%m-%d %H:%M", localtime(&timep));
	return tmp;
}

std::string TimeToStr1(time_t t)
{
	time_t timep = t;
	time(&timep);
	char tmp[64];
	strftime(tmp, sizeof(tmp), "%Y-%m-%d %H:%M:%S", localtime(&timep));
	return tmp;
}
int MilliSecondOfDay()
{
	struct timeval tv;
	struct timezone tz;
	//struct tm *t;

	gettimeofday(&tv, &tz);
	// t = localtime(&tv.tv_sec);
	return tv.tv_usec;
}

string GetTime()
{
	struct timeval tv;
	struct timezone tz;
	struct tm *t;

	gettimeofday(&tv, &tz);
	t = localtime(&tv.tv_sec);
	//printf("time_now:%d-%d-%d %d:%d:%d.%ld\n", 1900+t->tm_year, 1+t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, tv.tv_usec);

	char date[60] = { 0 };
	sprintf(date, "%d-%d-%d %d:%d:%d.%ld", 1900 + t->tm_year, 1 + t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, tv.tv_usec);
	return std::string(date);
}

std::string GetNowDate()
{
	struct timeval tv;
	struct timezone tz;
	struct tm *t;

	gettimeofday(&tv, &tz);
	t = localtime(&tv.tv_sec);
	//printf("time_now:%d-%d-%d %d:%d:%d.%ld\n", 1900+t->tm_year, 1+t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, tv.tv_usec);

	char date[60] = { 0 };
	sprintf(date, "%d-%d-%d", 1900 + t->tm_year, 1 + t->tm_mon, t->tm_mday);
	return std::string(date);
}

std::string GetNowTime()
{
	struct timeval tv;
	struct timezone tz;
	struct tm *t;

	gettimeofday(&tv, &tz);
	t = localtime(&tv.tv_sec);
	//printf("time_now:%d-%d-%d %d:%d:%d.%ld\n", 1900+t->tm_year, 1+t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, tv.tv_usec);

	char date[60] = { 0 };
	sprintf(date, "%d-%d-%d %d:%d:%d.%ld", 1900 + t->tm_year, 1 + t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, tv.tv_usec);
	return std::string(date);
}

#endif




OrderStatus GetLocalStatus(char ctpStatus)
{
	OrderStatus ret = os_unknown;

	switch (ctpStatus)
	{
		/// 全部成交
	case THOST_FTDC_OST_AllTraded:
		ret = os_alltraded;
		break;
		/// 部分成交还在队列中
	case THOST_FTDC_OST_PartTradedQueueing:
		ret = os_parttraded_in;
		break;
		/// 部分成交不在队列中
	case THOST_FTDC_OST_PartTradedNotQueueing:
		ret = os_parttraded_out;
		break;
		/// 未成交还在队列中
	case THOST_FTDC_OST_NoTradeQueueing:
		ret = os_notrade_in;
		break;
		/// 未成交不在队列中
	case THOST_FTDC_OST_NoTradeNotQueueing:
		ret = os_notrade_out;
		break;
		/// 撤单
	case THOST_FTDC_OST_Canceled:
		ret = os_canceled;
		break;
		/// 尚未触发
	case THOST_FTDC_OST_NotTouched:
		ret = os_suspend;
		break;
		/// 已触发
	case THOST_FTDC_OST_Touched:
		ret = os_active;
		break;
	}
	return ret;
}

void _log(string logmsg, int fileid, bool boScreen)
{
	if (boScreen)
		cout << logmsg << endl;

	G_CtpLog->AddLogMsg(logmsg, fileid);
}



int TradeIDToInt(char* pBuf)
{
	int ret = 0;

	unsigned int Len = strlen(pBuf);

	if (Len <= 0 || Len > sizeof(TThostFtdcTradeIDType)) return -1;

	if (Len <= 9)
		ret = atoi(pBuf);
	else
		ret = atoi(&pBuf[Len - 9]);

	return ret;
}

bool ValidPrice(double price)
{
	if (price > 0 && price < DBL_MAX)
		return true;

	return false;
}

time_t GetNow()
{
	return time(NULL);
}

bool equal(double val1, double val2)
{
	return (fabs(val1 - val2) < 0.00001);
}

bool largerthan(double val1, double val2)
{
	return (val1 - val2 > 0.00001);
}

bool smallerthan(double val1, double val2)
{
	return (val1 - val2 < -0.00001);
}

double normalizedouble(double val, double minspread)
{
	double ret = val;
	if (minspread > 0)
	{
		int num = int((val + minspread / 2) / minspread);
		ret = num * minspread;
	}

	return ret;
}

double _min(double val1, double val2)
{
	if (smallerthan(val1, val2))
		return val1;

	return val2;
}

double _max(double val1, double val2)
{
	if (largerthan(val1, val2))
		return val1;

	return val2;
}



#ifdef __linux
unsigned int timeGetTime()
{
	unsigned int uptime = 0;
	struct timespec on;
	if (clock_gettime(CLOCK_MONOTONIC, &on) == 0)
		uptime = on.tv_sec * 1000 + on.tv_nsec / 1000000;
	return uptime;
}

// 创建服务器需要的相关文件夹
void CheckExistDirectory(string dir)  //char *sPathName
{
	char DirName[256];
	strcpy(DirName, dir.c_str());
	int i, len = strlen(DirName);
	if (DirName[len - 1] != '/')
		strcat(DirName, "/");
	len = strlen(DirName);
	for (i = 1; i<len; i++)
	{
		if (DirName[i] == '/')
		{
			DirName[i] = 0;
			//if(access(DirName,NULL) != 0)      
			//{      
			//    if(mkdir(DirName,0777) == -1)      
			//    {       
			//        perror("mkdir error");       
			//        return -1;       
			//    }      
			//}
			int a = access(DirName, F_OK);
			if (a == -1)
			{
				mkdir(DirName, 0755);
			}
			DirName[i] = '/';
		}
	}
}
#else
// 创建服务器需要的相关文件夹
void CheckExistDirectory(string dir)
{
	struct _stat fileStat;
	if (!((_stat(dir.c_str(), &fileStat) == 0) && (fileStat.st_mode & _S_IFDIR)))
		_mkdir(dir.c_str());
}
#endif  


