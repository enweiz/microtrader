#include "DataModule.h"
#include "IniFile.h"
#include <fstream>
//#include <iostream>
//#include <string.h>
//#include <stdlib.h>


//using namespace std;

// 把时间转换为time_t
time_t StrTimeToTime(const char * pDate, const char * pTime)
{
	struct tm t;
	time_t TickTime;

	if (strlen(pDate) == 0)
		pDate = g_TradingDay;

	memset(&t, 0, sizeof(t));
	sscanf(pDate, "%4d%2d%2d", &t.tm_year, &t.tm_mon, &t.tm_mday);
	sscanf(pTime, "%d:%d:%d", &t.tm_hour, &t.tm_min, &t.tm_sec);

	t.tm_mon -= 1;
	t.tm_year -= 1900;

	TickTime = mktime(&t);      // 转换  

	return TickTime;
}

// 把日期转换为time_t
time_t StrTimeToTime_2(char * pDate, char * pTime)
{
	struct tm t;
	time_t TickTime;

	memset(&t, 0, sizeof(t));
	if (pDate)
		sscanf(pDate, "%4d-%2d-%2d", &t.tm_year, &t.tm_mon, &t.tm_mday);
	if (pTime)
		sscanf(pTime, "%d:%d:%d", &t.tm_hour, &t.tm_min, &t.tm_sec);

	t.tm_mon -= 1;
	t.tm_year -= 1900;

	TickTime = mktime(&t);      // 转换  

	return TickTime;
}


void CInstrumentData::PushData(const CThostFtdcDepthMarketDataField *pDepthMarketData)
{
	unsigned int nowtickcout = timeGetTime();
	if (nowtickcout - m_lastgetmdtick < 200 && m_TickHead.Volume >= pDepthMarketData->Volume)
		return;
	m_lastgetmdtick = nowtickcout;

	time_t TickTime = StrTimeToTime((const char *)(pDepthMarketData->TradingDay), (const char *)(pDepthMarketData->UpdateTime));

	int h = TimeHour(TickTime);

	if ((h >= 8 && h <=15) || (h >= 20 && h <=24) || (h >= 0 && h <=2) || g_isSimulation==true)
	{
		TickData * td = new TickData;

		memset(td, 0, sizeof(TickData));

		// Tick时间
		td->TickTime = TickTime;
		// 最新价格
		td->LastPrice = pDepthMarketData->LastPrice;
		// 成交量
		td->Volume = pDepthMarketData->Volume - m_TickHead.Volume;
		// 持仓量
		td->OpenInterest = pDepthMarketData->OpenInterest;
		// 成交金额
		td->Turnover = pDepthMarketData->Turnover;
		// 成交均价
		td->AvgPrice = td->LastPrice;
		if (td->Volume > 0 && m_TickHead.Turnover > 0 && m_valueperstep > 0)
			td->AvgPrice = (td->Turnover - m_TickHead.Turnover) / (td->Volume * m_valueperstep);

		// 卖一到卖五 
		td->AskPrice[0] = pDepthMarketData->AskPrice1;
		if (td->AskPrice[0] > pDepthMarketData->UpperLimitPrice)
			td->AskPrice[0] = pDepthMarketData->UpperLimitPrice + 1;
		//td->AskPrice[1] = pDepthMarketData->AskPrice2;
		//td->AskPrice[2] = pDepthMarketData->AskPrice3;
		//td->AskPrice[3] = pDepthMarketData->AskPrice4;
		//td->AskPrice[4] = pDepthMarketData->AskPrice5;
		// 卖一量到卖五量
		td->AskVolume[0] = pDepthMarketData->AskVolume1;
		if (td->AskVolume[0] > MAX_VOLUME)
			td->AskVolume[0] = MAX_VOLUME;
		//td->AskVolume[1] = pDepthMarketData->AskVolume2;
		//td->AskVolume[2] = pDepthMarketData->AskVolume3;
		//td->AskVolume[3] = pDepthMarketData->AskVolume4;
		//td->AskVolume[4] = pDepthMarketData->AskVolume5;
		// 买一到买五
		td->BidPrice[0] = pDepthMarketData->BidPrice1;
		if (td->BidPrice[0] < pDepthMarketData->LowerLimitPrice || td->BidPrice[0] > pDepthMarketData->UpperLimitPrice)
			td->BidPrice[0] = pDepthMarketData->LowerLimitPrice - 1;
		//td->BidPrice[1] = pDepthMarketData->BidPrice2;
		//td->BidPrice[2] = pDepthMarketData->BidPrice3;
		//td->BidPrice[3] = pDepthMarketData->BidPrice4;
		//td->BidPrice[4] = pDepthMarketData->BidPrice5;
		// 买一量到买五量
		td->BidVolume[0] = pDepthMarketData->BidVolume1;
		if (td->BidVolume[0] > MAX_VOLUME)
			td->BidVolume[0] = MAX_VOLUME;
		//td->BidVolume[1] = pDepthMarketData->BidVolume2;
		//td->BidVolume[2] = pDepthMarketData->BidVolume3;
		//td->BidVolume[3] = pDepthMarketData->BidVolume4;
		//td->BidVolume[4] = pDepthMarketData->BidVolume5;

		m_TickDataArr.push_back(td);
		SaveTickData(td);

		// 更新K线数据
		UpdateKLine(td->TickTime, td->LastPrice, td->Volume, td->OpenInterest);

		if (!m_boInitTickHead)
		{
			m_boInitTickHead = true;
			// 交易日
			strcpy(m_TickHead.TradingDay, pDepthMarketData->TradingDay);
			// 合约代码
			strcpy(m_TickHead.InstrumentID, pDepthMarketData->InstrumentID);
			// 交易所代码
			strcpy(m_TickHead.ExchangeID, pDepthMarketData->ExchangeID);
			// 合约在交易所的代码
			strcpy(m_TickHead.ExchangeInstID, pDepthMarketData->ExchangeInstID);
			// 昨收盘
			m_TickHead.PreClosePrice = pDepthMarketData->PreClosePrice;
			// 昨持仓量
			m_TickHead.PreOpenInterest = pDepthMarketData->PreOpenInterest;
			// 涨停板价
			m_TickHead.UpperLimitPrice = pDepthMarketData->UpperLimitPrice;
			// 跌停板价
			m_TickHead.LowerLimitPrice = pDepthMarketData->LowerLimitPrice;
			// 昨虚实度
			m_TickHead.PreDelta = pDepthMarketData->PreDelta;
			// 今虚实度
			m_TickHead.CurrDelta = pDepthMarketData->CurrDelta;
		}
		// 上次结算价
		m_TickHead.PreSettlementPrice = pDepthMarketData->PreSettlementPrice;
		// 今开盘
		m_TickHead.OpenPrice = pDepthMarketData->OpenPrice;
		// 最高价
		m_TickHead.HighestPrice = pDepthMarketData->HighestPrice;
		// 最低价
		m_TickHead.LowestPrice = pDepthMarketData->LowestPrice;
		// 今日总成交金额
		m_TickHead.Turnover = pDepthMarketData->Turnover;
		// 今收盘
		m_TickHead.ClosePrice = pDepthMarketData->ClosePrice;
		// 本次结算价
		m_TickHead.SettlementPrice = pDepthMarketData->SettlementPrice;
		// 当日均价
		m_TickHead.AveragePrice = pDepthMarketData->AveragePrice;
		// 今日总成交数量
		m_TickHead.Volume = pDepthMarketData->Volume;
		// 今日总成交金额
		m_TickHead.Turnover = pDepthMarketData->Turnover;

		// 更新量价关系
		UpdatePriceVolume(false);

		// 保存五档行情
		//SaveDepthTickData(td);
	}
}

void CInstrumentData::PushDepthData(const CThostFtdcDepthMarketDataField *pDepthMarketData)
{
	int size = m_TickDataArr.size();

	if (size < 2) return;

	int index = size - 1;

	if (pDepthMarketData->Volume < m_TickHead.Volume)
		index = size - 2;

	TickData * ptickdata = m_TickDataArr[index];

	ptickdata->boDepthData = true;
	ptickdata->BidPrice[1] = pDepthMarketData->BidPrice2;
	ptickdata->BidPrice[2] = pDepthMarketData->BidPrice3;
	ptickdata->BidPrice[3] = pDepthMarketData->BidPrice4;
	ptickdata->BidPrice[4] = pDepthMarketData->BidPrice5;

	ptickdata->BidVolume[1] = pDepthMarketData->BidVolume2;
	ptickdata->BidVolume[2] = pDepthMarketData->BidVolume3;
	ptickdata->BidVolume[3] = pDepthMarketData->BidVolume4;
	ptickdata->BidVolume[4] = pDepthMarketData->BidVolume5;

	ptickdata->AskPrice[1] = pDepthMarketData->AskPrice2;
	ptickdata->AskPrice[2] = pDepthMarketData->AskPrice3;
	ptickdata->AskPrice[3] = pDepthMarketData->AskPrice4;
	ptickdata->AskPrice[4] = pDepthMarketData->AskPrice5;

	ptickdata->AskVolume[1] = pDepthMarketData->AskVolume2;
	ptickdata->AskVolume[2] = pDepthMarketData->AskVolume3;
	ptickdata->AskVolume[3] = pDepthMarketData->AskVolume4;
	ptickdata->AskVolume[4] = pDepthMarketData->AskVolume5;

	// 更新量价关系
	UpdatePriceVolume(true);
}

void CInstrumentData::UpdateKLine(time_t Time, double LastPrice, int AddVolume, double OpenInt)
{
	//int size = m_MultiKLine.size();
	for (int i = ptM1; i <= ptD1; i++)
	{
		IKLine * pLine = m_MultiKLine[i];
		if (pLine)	pLine->UpdateKLine(Time, LastPrice, AddVolume, OpenInt);
	}
}

void CInstrumentData::UpdateKLine(time_t Time, double open, double high, double low, double close, int volume, double openint)
{
	//int size = m_MultiKLine.size();
	for (int i = ptM1; i <= ptD1; i++)
	{
		IKLine * pLine = m_MultiKLine[i];
		if (pLine)	pLine->UpdateKLine(Time, open, high, low, close, volume, openint);
	}
}

CInstrumentData::CInstrumentData(string InstrumentID)
{
	m_InstrumentID = InstrumentID;
	m_boInitTickHead = false;
	memset(&m_TickHead, 0, sizeof(m_TickHead));

	for (int i = ptM1; i <= ptTest; i++)
	{
		IKLine * pLine = new IKLine(cPeriodArr[i], InstrumentID);
		m_MultiKLine.push_back(pLine);
	}

	char Directory[100];
	snprintf(Directory, sizeof(Directory), "TickData/%s", m_InstrumentID.c_str());

	CheckExistDirectory(Directory);
}

CInstrumentData::~CInstrumentData()
{
	// 清空Tick数据
	int size = m_TickDataArr.size();
	int i = 0;
	for (i = 0; i < size; i++)
	{
		TickData * pData = m_TickDataArr[i];
		if (pData)	delete pData;
	}
	// 清空K线数据
	size = m_MultiKLine.size();
	for (i = 0; i < size; i++)
	{
		IKLine * pLine = m_MultiKLine[i];
		if (pLine)	delete pLine;
	}
}

IKLine * CInstrumentData::GetKLine(PERIOD_TYPE ptPeriod)
{
	IKLine * pLine = NULL;
	int size = m_MultiKLine.size();

	if (ptPeriod >= 0 && ptPeriod < size)
		pLine = m_MultiKLine[ptPeriod];

	return pLine;
}

int CInstrumentData::iBars(PERIOD_TYPE ptPeriod)
{
	int nBar = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nBar = pLine->Bars;

	return nBar;
}

double CInstrumentData::iOpen(PERIOD_TYPE ptPeriod, int shift)
{
	double nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->Open[shift];

	return nRes;
}

double CInstrumentData::iHigh(PERIOD_TYPE ptPeriod, int shift)
{
	double nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->High[shift];

	return nRes;
}

double CInstrumentData::iLow(PERIOD_TYPE ptPeriod, int shift)
{
	double nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->Low[shift];

	return nRes;
}

double CInstrumentData::iClose(PERIOD_TYPE ptPeriod, int shift)
{
	double nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->Close[shift];

	return nRes;
}

int CInstrumentData::iVolume(PERIOD_TYPE ptPeriod, int shift)
{
	int nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->Volume[shift];

	return nRes;
}

double CInstrumentData::iOpenInt(PERIOD_TYPE ptPeriod, int shift)
{
	double nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->OpenInt[shift];

	return nRes;
}

time_t CInstrumentData::iTime(PERIOD_TYPE ptPeriod, int shift)
{
	time_t nRes = 0;
	IKLine * pLine = GetKLine(ptPeriod);

	if (pLine) nRes = pLine->Time[shift];

	return nRes;
}

void CInstrumentData::ClearTickData()
{
	// 清空Tick数据
	int size = m_TickDataArr.size();
	int i = 0;
	for (i = 0; i < size; i++)
	{
		TickData * pData = m_TickDataArr[i];
		if (pData)	delete pData;
	}
	m_boInitTickHead = false;
}

void CInstrumentData::SaveTickData(TickData * pData)
{
	ofstream fout;

	char filename[100];
	char Data[512] = { 0 };

	snprintf(filename, sizeof(filename), "TickData/%s/%s%s.csv", m_InstrumentID.c_str(), m_InstrumentID.c_str(), g_TradingDay);

	fout.open(filename, ios_base::app);
	string strtime = TimeToStr1(pData->TickTime);

	snprintf(Data, sizeof(Data), "%s,%u,%.3f,%.3f,%.3f,%d,%d,%d,%.0f,%.4f,%.4f",
		strtime.c_str(), timeGetTime(),
		pData->LastPrice, pData->BidPrice[0], pData->AskPrice[0],
		pData->Volume, pData->BidVolume[0], pData->AskVolume[0], pData->OpenInterest, pData->Turnover / 10000, pData->AvgPrice);

	fout << Data << endl;

	fout.flush();
	fout.close();
}

void CInstrumentData::SaveDepthTickData(TickData * pData)
{
	ofstream fout;

	char filename[100];
	char Data[512] = { 0 };

	double bidprice[5];
	int bidvolume[5];
	double askprice[5];
	int askvolume[5];

	snprintf(filename, sizeof(filename), "TickData/%s/%s%s_5.csv", m_InstrumentID.c_str(), m_InstrumentID.c_str(), g_TradingDay);

	fout.open(filename, ios_base::app);
	string strtime = TimeToStr1(pData->TickTime);

	bidprice[0] = pData->BidPrice[0];
	bidvolume[0] = pData->BidVolume[0];
	askprice[0] = pData->AskPrice[0];
	askvolume[0] = pData->AskVolume[0];

	for (int i = 1; i < 5; i++)
	{
		bidprice[i] = bidprice[i - 1] - m_minspread;
		bidvolume[i] = GetVolumeByPrice(bidprice[i]);
		askprice[i] = askprice[i - 1] + m_minspread;
		askvolume[i] = GetVolumeByPrice(askprice[i]);
	}

	snprintf(Data, sizeof(Data), "%s,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
		strtime.c_str(), timeGetTime(), pData->LastPrice,
		bidprice[0], bidprice[1], bidprice[2], bidprice[3], bidprice[4],
		askprice[0], askprice[1], askprice[2], askprice[3], askprice[4],
		pData->Volume, bidvolume[0], bidvolume[1], bidvolume[2], bidvolume[3], bidvolume[4],
		askvolume[0], askvolume[1], askvolume[2], askvolume[3], askvolume[4]);

	fout << Data << endl;

	fout.flush();
	fout.close();
}


int CInstrumentData::LoadKLineFromFile(string FileName, PERIOD_TYPE ptPeriod)
{
	char Aline[100];
	char StrDate[15], strTime[10];
	float dOpen, dClose, dHigh, dLow, dOpenInt;
	int nVolume, loadnum = 0;

	IKLine * pLine = GetKLine(ptPeriod);

	ifstream fin(FileName.c_str());

	if (pLine)
	{
		while (fin.getline(Aline, _countof(Aline)))
		{
#ifdef _MSC_VER
			sscanf(Aline, "%s%5s,%f,%f,%f,%f,%d,%f", StrDate, _countof(StrDate), strTime, _countof(strTime),
				&dOpen, &dHigh, &dLow, &dClose, &nVolume, &dOpenInt);
#else
			sscanf(Aline, "%s%5s,%f,%f,%f,%f,%d,%f", StrDate, strTime,&dOpen, &dHigh, &dLow, &dClose, &nVolume, &dOpenInt);
#endif
			 
			time_t nTime = StrTimeToTime_2(StrDate, strTime);

			pLine->InsertABar(nTime, dOpen, dHigh, dLow, dClose, nVolume, dOpenInt);

			loadnum++;
			if (loadnum % 1000 == 0)
				cout << "\rLoaded Bars:" << loadnum << "...";
		}
		cout << "\rLoaded Bars:" << loadnum << "   " << endl;
		cout << "Total Bars:" << pLine->Bars << endl;
	}

	fin.close();
	return 0;
}

void CInstrumentData::LoadTickData(string filename)
{
	char Aline[100];
	char strTime[10];
	float lastprice, bidprice, askprice;
	int lastvol, bidvol, askvol, loadnum = 0;

	ifstream fin(filename.c_str());

	while (fin.getline(Aline, _countof(Aline)))
	{
#ifdef _MSC_VER
		sscanf(Aline, "%8s,%f,%f,%f,%d,%d,%d", strTime, _countof(strTime), &lastprice, &bidprice, &askprice, &lastvol, &bidvol, &askvol);
#else
		sscanf(Aline, "%8s,%f,%f,%f,%d,%d,%d", strTime, &lastprice, &bidprice, &askprice, &lastvol, &bidvol, &askvol);
#endif		

		time_t nTime = StrTimeToTime("20130308", strTime);

		TickData * pData = new TickData;

		pData->AskPrice[0] = askprice;
		pData->BidPrice[0] = bidprice;
		pData->AskVolume[0] = askvol;
		pData->BidVolume[0] = bidvol;
		pData->LastPrice = lastprice;
		pData->Volume = lastvol;
		pData->TickTime = nTime;

		m_TickDataArr.push_back(pData);

		loadnum++;
		if (loadnum % 1000 == 0)
			cout << "\rLoaded Ticks:" << loadnum << "...";
	}
	cout << "\rLoaded Ticks:" << loadnum << "   " << endl;
	cout << "Total Ticks:" << m_TickDataArr.size() << endl;

	fin.close();
}

void CInstrumentData::ClearKLine()
{
	for (int i = ptM1; i <= ptD1; i++)
	{
		IKLine * pLine = m_MultiKLine[i];
		if (pLine)	pLine->Clear();
	}
}

void CInstrumentData::SaveKLineToFile()
{
}

double CInstrumentData::GetBidPrice(int idx)
{
	int size = m_TickDataArr.size();
	if (size <= 0) return -1;

	TickData * pData = m_TickDataArr[size - 1];

	if (pData)
	{
		if (idx == 0)
			return pData->BidPrice[0];
		else if (idx > 0 && idx < 5 && pData->boDepthData)
		{
			double price = normalizedouble(pData->BidPrice[idx], m_minspread);
			return price;
		}
	}

	return -1;
}

double CInstrumentData::GetAskPrice(int idx)
{
	int size = m_TickDataArr.size();
	if (size <= 0) return -1;

	TickData * pData = m_TickDataArr[size - 1];

	if (pData)
	{
		if (idx == 0)
			return pData->AskPrice[0];
		else if (idx > 0 && idx < 5 && pData->boDepthData)
		{
			double price = normalizedouble(pData->AskPrice[idx], m_minspread);
			return price;
		}
	}

	return -1;
}

int CInstrumentData::GetBidVolume(int idx)
{
	int size = m_TickDataArr.size();
	if (size <= 0) return -1;

	TickData * pData = m_TickDataArr[size - 1];

	if (pData)
	{
		if (idx == 0)
			return pData->BidVolume[0];
		else if (idx > 0 && idx < 5 && pData->boDepthData)
			return pData->BidVolume[idx];
	}

	return 0;
}

int CInstrumentData::GetAskVolume(int idx)
{
	int size = m_TickDataArr.size();
	if (size <= 0) return -1;

	TickData * pData = m_TickDataArr[size - 1];

	if (pData)
	{
		if (idx == 0)
			return pData->AskVolume[0];
		else if (idx > 0 && idx < 5 && pData->boDepthData)
			return pData->AskVolume[idx];
	}

	return 0;
}

double CInstrumentData::GetUpperLimitPrice()
{
	double price = -1;
	if (m_boInitTickHead)
		price = m_TickHead.UpperLimitPrice;

	return price;
}

double CInstrumentData::GetLowerLimitPrice()
{
	double price = -1;
	if (m_boInitTickHead)
		price = m_TickHead.LowerLimitPrice;

	return price;
}

time_t CInstrumentData::GetTickDataTime()
{
	int size = m_TickDataArr.size();
	if (size <= 0) return 0;

	TickData * pData = m_TickDataArr[size - 1];

	time_t t = 0;
	if (pData)
		t = pData->TickTime;
	return t;
}

int CInstrumentData::LoadKLine()
{
	char Aline[100];
	char StrDate[15], strTime[10];
	float dOpen, dClose, dHigh, dLow, dOpenInt;
	int nVolume, loadnum = 0;

	string FileName = m_InstrumentID;
	FileName = "MarketData/" + FileName + "1.csv";

	ifstream fin(FileName.c_str());

	while (fin.getline(Aline, _countof(Aline)))
	{
#ifdef _MSC_VER
		sscanf(Aline, "%s%5s,%f,%f,%f,%f,%d,%f", StrDate, _countof(StrDate), strTime, _countof(strTime), &dOpen, &dHigh, &dLow, &dClose, &nVolume, &dOpenInt);
#else
		sscanf(Aline, "%s%5s,%f,%f,%f,%f,%d,%f", StrDate, strTime, &dOpen, &dHigh, &dLow, &dClose, &nVolume, &dOpenInt);
#endif	

		time_t nTime = StrTimeToTime_2(StrDate, strTime);

		UpdateKLine(nTime, dOpen, dHigh, dLow, dClose, nVolume, dOpenInt);
		loadnum++;
	}

	fin.close();
	return loadnum;
}

double CInstrumentData::GetLastPrice(int shift)
{
	int size = m_TickDataArr.size();
	if (size <= 0 || shift < 0) return -1;

	TickData * pData = NULL;
	if (shift <= size - 1)
		pData = m_TickDataArr[size - shift - 1];
	else
		pData = m_TickDataArr[0];

	double price = -1;
	if (pData)
		price = pData->LastPrice;
	return price;
}

int CInstrumentData::GetLastVolume(int shift)
{
	int size = m_TickDataArr.size();
	if (size <= 0 || shift < 0) return -1;

	TickData * pData = NULL;
	if (shift <= size - 1)
		pData = m_TickDataArr[size - shift - 1];
	else
		pData = m_TickDataArr[0];

	int lstvolume = 0;
	if (pData)
		lstvolume = pData->Volume;
	return lstvolume;
}

int CInstrumentData::GetTickNum()
{
	return m_TickDataArr.size();
}

void CInstrumentData::BackTestTickData()
{
	int TickIdx = 0;
	int MaxTickNum = m_TickDataArr.size();

	ofstream fout;
	char Data[200] = { 0 };
	fout.open("backtest.csv");

	for (; TickIdx < MaxTickNum; TickIdx++)
	{
		if (TickIdx % 1000 == 0)
			cout << "\rLoaded Ticks:" << TickIdx << "...";
		TickData * pData = m_TickDataArr[TickIdx];
		if (pData)
		{
			double bidprice = pData->BidPrice[0];
			double askprice = pData->AskPrice[0];
			double lastprice = pData->LastPrice;
			double openprice;
			if (askprice - bidprice > 0.7)
			{
				double avgprice = 0;
				for (int i = 0; i < 40; i++)
				{
					int idx = TickIdx - i;
					if (idx < 0)
						idx = 0;

					TickData * pPreData = m_TickDataArr[idx];
					avgprice += pPreData->LastPrice;
				}
				avgprice = avgprice / 40;

				double maxprofit = 0;
				double maxloss = 5000;
				double backlast;

				for (int j = TickIdx + 1; j <= TickIdx + 10; j++)
				{
					if (j < MaxTickNum)
					{
						TickData * pbackData = m_TickDataArr[j];
						double backbid = pbackData->BidPrice[0];
						double backask = pbackData->AskPrice[0];

						if (lastprice - avgprice > 0)
						{
							if (backask > maxprofit)
								maxprofit = backask;

							if (backbid < maxloss)
								maxloss = backbid;

							backlast = backbid;
						}
						else
						{
							if (backbid < maxloss)
								maxloss = backbid;

							if (backask > maxprofit)
								maxprofit = backask;

							backlast = backask;
						}
					}
				}

				string strtime = TimeToStr1(pData->TickTime);
				if (lastprice - avgprice > 0)
				{
					openprice = bidprice + 0.2;
					snprintf(Data, sizeof(Data), "%s,0,%.3f,%.3f,%.3f,%.3f",
						strtime.c_str(), openprice, maxprofit, maxloss, backlast);
				}
				else
				{
					openprice = askprice - 0.2;
					snprintf(Data, sizeof(Data), "%s,1,%.3f,%.3f,%.3f,%.3f",
						strtime.c_str(), openprice, maxloss, maxprofit, backlast);
				}

				fout << Data << endl;



			}
		}
	}

	cout << "Done!" << endl;
	fout.flush();
	fout.close();
}

TickData * CInstrumentData::GetTickDataByIdx(int idx)
{
	int size = m_TickDataArr.size();
	if (idx <= 0 || idx > size) return NULL;

	return m_TickDataArr[idx - 1];
}

double CInstrumentData::GetDayAmplitude()
{
	return (m_TickHead.HighestPrice - m_TickHead.LowestPrice);
}

void CInstrumentData::BackTest_PushData(const TickData * psrcData)
{
	TickData * td = new TickData;

	*td = *psrcData;
	m_TickDataArr.push_back(td);
	// 更新K线数据
	UpdateKLine(td->TickTime, td->LastPrice, td->Volume, 0);
}

double CInstrumentData::GetPreSettlementPrice()
{
	return m_TickHead.PreSettlementPrice;
}

double CInstrumentData::GetOpenPrice()
{
	return m_TickHead.OpenPrice;
}

double CInstrumentData::GetAvgPriceByTick(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return -1;

	double sumprice = 0;

	for (int i = 0; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];
		sumprice += pData->LastPrice;
	}

	return (sumprice / period);
}

double CInstrumentData::GetLastPriceAmplitude(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return 0;

	double highestprice = 0;
	double lowestprice = 0;

	for (int i = 0; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 0)
		{
			highestprice = pData->LastPrice;
			lowestprice = pData->LastPrice;
			continue;
		}

		if (pData->LastPrice > highestprice)
			highestprice = pData->LastPrice;

		if (pData->LastPrice < lowestprice)
			lowestprice = pData->LastPrice;
	}

	return (highestprice - lowestprice);
}

double CInstrumentData::GetBidAmplitude(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return 0;

	double highestprice = 0;
	double lowestprice = 0;

	for (int i = 0; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 0)
		{
			highestprice = pData->BidPrice[0];
			lowestprice = pData->BidPrice[0];
			continue;
		}

		if (pData->BidPrice[0] > highestprice)
			highestprice = pData->BidPrice[0];

		if (pData->BidPrice[0] < lowestprice)
			lowestprice = pData->BidPrice[0];
	}

	return (highestprice - lowestprice);
}

double CInstrumentData::GetAskAmplitude(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return 0;

	double highestprice = 0;
	double lowestprice = 0;

	for (int i = 0; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 0)
		{
			highestprice = pData->AskPrice[0];
			lowestprice = pData->AskPrice[0];
			continue;
		}

		if (pData->AskPrice[0] > highestprice)
			highestprice = pData->AskPrice[0];

		if (pData->AskPrice[0] < lowestprice)
			lowestprice = pData->AskPrice[0];
	}

	return (highestprice - lowestprice);
}

double CInstrumentData::GetHighestBid(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return -1;

	double highestprice = 0;

	for (int i = 1; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 1)
		{
			highestprice = pData->BidPrice[0];
			continue;
		}

		if (pData->BidPrice[0] > highestprice)
			highestprice = pData->BidPrice[0];
	}

	return highestprice;
}

double CInstrumentData::GetLowestBid(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return -1;

	double lowestprice = 0;

	for (int i = 1; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 1)
		{
			lowestprice = pData->BidPrice[0];
			continue;
		}

		if (pData->BidPrice[0] < lowestprice)
			lowestprice = pData->BidPrice[0];
	}

	return lowestprice;
}

double CInstrumentData::GetHighestAsk(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return -1;

	double highestprice = 0;

	for (int i = 1; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 1)
		{
			highestprice = pData->AskPrice[0];
			continue;
		}

		if (pData->AskPrice[0] > highestprice)
			highestprice = pData->AskPrice[0];
	}

	return highestprice;
}

double CInstrumentData::GetLowestAsk(int period)
{
	int size = m_TickDataArr.size();
	if (period <= 0 || period > size) return -1;

	double lowestprice = 0;

	for (int i = 1; i < period; i++)
	{
		TickData * pData = m_TickDataArr[size - i - 1];

		if (i == 1)
		{
			lowestprice = pData->AskPrice[0];
			continue;
		}

		if (pData->AskPrice[0] < lowestprice)
			lowestprice = pData->AskPrice[0];
	}

	return lowestprice;
}

void CInstrumentData::Init()
{

	// 导入1分钟行情数据
	int num = LoadKLine();

	char logmsg[100];
	snprintf(logmsg, sizeof(logmsg), "[%s]Load [%d] 1 minute historical data", m_InstrumentID.c_str(), num);
	_log(logmsg, 0, true);

	CIniFile IniFlie;

	IniFlie.SetPath("Config/system.ini");

	if (IniFlie.ReadFile() && IniFlie.FindKey(m_InstrumentID) != CIniFile::noID)
	{
		// 每点价值
		m_valueperstep = IniFlie.GetValueI(m_InstrumentID, "valueperstep", 8888);
		// 商品的最小跳动价格
		m_minspread = IniFlie.GetValueF(m_InstrumentID, "minspread", 1);
	}

	cout << m_InstrumentID << ":Contract multiplier:" << m_valueperstep << "Minimum jump price:" << m_minspread << endl;
}

int CInstrumentData::GetVolumeByPrice(double price, int interval /*= 240*/)
{
	int index = int((price + m_minspread / 2) / m_minspread);

	TPriceVolume * pData = m_mapPriceVolume[index];
	int nowticks = GetTickNum();

	if (pData && nowticks - pData->updatetick < interval)
		return pData->volume;
	else
		return -1;
}

void CInstrumentData::ReSetPriceVolume(double startprice, double endprice)
{
	int nowticks = GetTickNum();
	while (!largerthan(startprice, endprice))
	{
		int index = int((startprice + m_minspread / 2) / m_minspread);

		TPriceVolume * pData = m_mapPriceVolume[index];
		if (NULL == pData)
		{
			pData = new TPriceVolume;
			pData->price = startprice;
			m_mapPriceVolume[index] = pData;
		}

		pData->updatetick = nowticks;
		pData->volume = 0;

		startprice += m_minspread;
	}
}

void CInstrumentData::SetPriceVolume(double price, int volume)
{
	int index = int((price + m_minspread / 2) / m_minspread);

	TPriceVolume * pData = m_mapPriceVolume[index];
	if (NULL == pData)
	{
		pData = new TPriceVolume;
		pData->price = price;
		m_mapPriceVolume[index] = pData;
	}

	pData->updatetick = GetTickNum();
	pData->volume = volume;
}

void CInstrumentData::UpdatePriceVolume(bool boDepth)
{
	int nowticks = GetTickNum();
	if (nowticks < 2) return;

	TickData * pnowtick = GetTickDataByIdx(nowticks);
	TickData * ppretick = GetTickDataByIdx(nowticks - 1);

	double startprice = -1, endprice = -1;

	if (boDepth)
	{
		if (pnowtick->boDepthData && ppretick->boDepthData)
		{
			// 取当前tick与前一个tick买五价的最小值加上一跳
			startprice = _min(pnowtick->BidPrice[4], ppretick->BidPrice[4]) + m_minspread;
			// 取当前tick与前一个tick卖五价的最大值减去一跳
			endprice = _max(pnowtick->AskPrice[4], ppretick->AskPrice[4]) - m_minspread;
		}
	}
	else
	{
		// 取当前tick与前一个tick买一价的最小值加上一跳
		startprice = _min(pnowtick->BidPrice[0], ppretick->BidPrice[0]) + m_minspread;
		// 取当前tick与前一个tick卖一价的最大值减去一跳
		endprice = _max(pnowtick->AskPrice[0], ppretick->AskPrice[0]) - m_minspread;
	}

	if (startprice > 0 && endprice > 0)
		ReSetPriceVolume(startprice, endprice);

	int i = 0;
	if (boDepth)
	{
		if (pnowtick->boDepthData)
		{
			for (i = 0; i < 5; i++)
				SetPriceVolume(pnowtick->BidPrice[i], pnowtick->BidVolume[i]);

			for (i = 0; i < 5; i++)
				SetPriceVolume(pnowtick->AskPrice[i], pnowtick->AskVolume[i]);
		}
	}
	else
	{
		SetPriceVolume(pnowtick->BidPrice[0], pnowtick->BidVolume[0]);
		SetPriceVolume(pnowtick->AskPrice[0], pnowtick->AskVolume[0]);
	}
}

CInstrumentData * CMarketDataStore::GetInstrument(const string InstrumentID)
{

	CInstrumentData * pInstrument = m_mapMarketData[InstrumentID];

	if (pInstrument == NULL)
	{
		pInstrument = new CInstrumentData(InstrumentID);

		if (pInstrument)
		{
			//出错PAUSE;
			pInstrument->Init();

			m_mapMarketData[InstrumentID] = pInstrument;
		}
	}

	return pInstrument;
}

CMarketDataStore::CMarketDataStore()
{

}

CMarketDataStore::~CMarketDataStore()
{

}

IKLine::IKLine(PERIOD val, string Symbol)
{
	m_Symbol = Symbol;
	m_CurrTime = -1;
	m_TFrame = val;
	Bars = 0;

	m_isNeedSave = false;
}

IKLine::~IKLine()
{

}

void IKLine::UpdateKLine(time_t TickTime, double LastPrice, int AddVolume, double dOpenInt)
{
	if (-1 == TickTime) return;

	time_t NewIndex = TickTime / (m_TFrame * 60);

	if (m_CurrTime != NewIndex)   // 新增一个柱子
	{
		m_CurrTime = NewIndex;

		Time.Push_Back(TickTime); // 当前K线的开始时间

		Open.Push_Back(LastPrice);
		High.Push_Back(LastPrice);
		Low.Push_Back(LastPrice);
		Close.Push_Back(LastPrice);

		Volume.Push_Back(AddVolume);  // 当前K线成交量
		OpenInt.Push_Back(dOpenInt); // 当前K线持仓量

		Bars++;


		if (m_isNeedSave && m_TFrame == 1)
		{
			if (Bars > 1)
				SaveKLine(Time[1], Open[1], High[1], Low[1], Close[1], Volume[1], OpenInt[1]);

			int h = TimeHour(TickTime);
			int m = TimeMinute(TickTime);
			if (15 == h && 15 == m)
				SaveKLine(Time[0], Open[0], High[0], Low[0], Close[0], Volume[0], OpenInt[0]);
		}

		m_isNeedSave = true;
	}
	else // 修改最新的柱子
	{
		if (LastPrice > High[0]) High[0] = LastPrice;
		if (LastPrice < Low[0]) Low[0] = LastPrice;
		Close[0] = LastPrice;
		Volume[0] = Volume[0] + AddVolume;
		OpenInt[0] = dOpenInt;
	}
}

void IKLine::UpdateKLine(time_t TickTime, double open, double high, double low, double close, int volume, double openint)
{
	if (-1 == TickTime) return;

	time_t NewIndex = TickTime / (m_TFrame * 60);

	if (m_CurrTime != NewIndex)   // 新增一个柱子
	{
		m_CurrTime = NewIndex;

		Time.Push_Back(TickTime); // 当前K线的开始时间

		Open.Push_Back(open);
		High.Push_Back(high);
		Low.Push_Back(low);
		Close.Push_Back(close);

		Volume.Push_Back(volume);  // 当前K线成交量
		OpenInt.Push_Back(openint); // 当前K线持仓量

		Bars++;
	}
	else // 修改最新的柱子
	{
		if (high > High[0]) High[0] = high;
		if (low < Low[0]) Low[0] = low;
		Close[0] = close;
		Volume[0] = Volume[0] + volume;
		OpenInt[0] = openint;
	}
}

void IKLine::InsertABar(time_t nTime, double dOpen, double dHigh, double dLow, double dClose, int nVolume, double dOpenInt)
{
	Time.Push_Back(nTime);
	Open.Push_Back(dOpen);
	High.Push_Back(dHigh);
	Low.Push_Back(dLow);
	Close.Push_Back(dClose);
	Volume.Push_Back(nVolume);
	OpenInt.Push_Back(dOpenInt);
	Bars++;
}

void IKLine::Clear()
{
	Bars = 0;
	Time.Clear();
	Open.Clear();
	High.Clear();
	Low.Clear();
	Close.Clear();
	Volume.Clear();
	OpenInt.Clear();
}

void IKLine::PrintKLine()
{
	cout << endl;
	cout << "BarNum" << Bars << " Period:" << m_TFrame << endl;

	for (int i = Bars - 1; i >= 0; i--)
	{
		cout << " TickTime:" << Time[i] << " Open:" << Open[i] << " High:" << High[i]
			<< " Low:" << Low[i] << " Close:" << Close[i] << endl;
	}

}

void IKLine::SaveKLine()
{
	if (Bars <= 0) return;

	ofstream fout;

	char filename[100];

	snprintf(filename, sizeof(filename), "MarketData/%s%d.csv", m_Symbol.c_str(), m_TFrame);

	fout.open(filename);

	for (int i = Bars - 1; i >= 0; i--)
	{
		fout << TimeToStr(Time[i]) << "," << Open[i] << "," << High[i] << ","
			<< Low[i] << "," << Close[i] << "," << Volume[i] << endl;
	}

	fout.flush();
	fout.close();
}

void IKLine::SaveKLine(time_t nTime, double dOpen, double dHigh, double dLow, double dClose, int nVolume, double dOpenInt)
{
	if (g_isBackTest)
		return;

	ofstream fout;

	char filename[100];
	char Data[200] = { 0 };

	snprintf(filename, sizeof(filename), "MarketData/%s%d.csv", m_Symbol.c_str(), m_TFrame);

	fout.open(filename, ios_base::app);

	string strtime = TimeToStr(nTime);

	snprintf(Data, sizeof(Data), "%s,%.3f,%.3f,%.3f,%.3f,%d,%.0f",
		strtime.c_str(), dOpen, dHigh, dLow, dClose, nVolume, dOpenInt);

	fout << Data << endl;

	fout.flush();
	fout.close();
}
