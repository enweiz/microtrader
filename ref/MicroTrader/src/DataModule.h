// DataModule.h : 数据处理模块
//
#pragma once

#include "Common.h"
#ifdef _MSC_VER
#include "api/trade/win/public/ThostFtdcUserApiStruct.h"
#else
#include "api/trade/linux64/public/ThostFtdcUserApiStruct.h"
#endif

struct TPriceVolume
{
	double price;
	int volume;
	int updatetick;
};

// K线
struct RateInfo 
{ 
	time_t ctm;				// 以秒计算19700101到当前时间 
	double open;			// 开盘价
	double low;             // 最低价
	double high;            // 最高价
	double close;           // 收盘价
	double vol;             // 成交量
};

struct TickDataHead
{
	TThostFtdcDateType	TradingDay;						// 交易日
	TThostFtdcInstrumentIDType	InstrumentID;			// 合约代码
	TThostFtdcExchangeIDType	ExchangeID;				// 交易所代码
	TThostFtdcExchangeInstIDType	ExchangeInstID;		// 合约在交易所的代码
	double	PreSettlementPrice;		// 上次结算价
	double	PreClosePrice;			// 昨收盘
	double	PreOpenInterest;		// 昨持仓量
	double	OpenPrice;				// 今开盘
	double	HighestPrice;			// 最高价
	double	LowestPrice;			// 最低价
	double	Turnover;				// 今日总成交金额	
	double	ClosePrice;				// 今收盘
	double	SettlementPrice;		// 本次结算价
	double	UpperLimitPrice;		// 涨停板价
	double	LowerLimitPrice;		// 跌停板价
	double	PreDelta;				// 昨虚实度
	double	CurrDelta;				// 今虚实度
	double	AveragePrice;			// 当日均价
	int		Volume;					// 今日总成交数量
	int		unused[7];				// 将来应用
};

struct TickData
{ 
	time_t  TickTime; 

	int		Volume;			// 该Tick成交量 需要相邻两次Tick相减得到
	double	OpenInterest;	// 持仓量
	double  Turnover;       // 成交金额

	double	LastPrice;		// 最新价	
	double  AvgPrice;       // 该tick的成交均价
	double	BidPrice[5];	// 买价(一~五)
	double	AskPrice[5];	// 卖价(一~五)
	int		BidVolume[5];	// 买量(一~五)	
	int		AskVolume[5];	// 卖量(一~五)
	bool    boDepthData;    // 是否有五档数据
};

time_t StrTimeToTime(const char * pDate, const char * pTime);
time_t DateToTime(char *pDate);

// 数据接口
template <class Type>
class IBaseData	
{
public:
	IBaseData(){};
	~IBaseData(){};

	// idx = 0 表示最后一个数据
	Type operator[] (long idx) const
	{
		Type Res = 0;

		int size = m_Data.size();
		if (idx >= 0 && idx < size)
			Res = m_Data[size-idx-1];

		return Res;
	};

	// idx = 0 表示最后一个数据
	Type & operator[] (long idx)
	{
		int size = m_Data.size();

		if (idx >= 0 && idx < size)
		{
			return m_Data[size - idx - 1];
		}
		else
			return m_Data[size - 1];

	};

	// 检查数组大小，不足的则补足到CheckSize个数据，默认值为val
	void CheckDataSize(int CheckSize,Type val)
	{
		int size = m_Data.size();
		if (size < CheckSize)
		{
			for (int i = 0;i < CheckSize - size;i++ )
				m_Data.push_back(val);
		}
	};
	
	void Push_Back(Type val){m_Data.push_back(val);};
	void Clear(){m_Data.clear();};
	int Size(){return m_Data.size();};
private:
	vector<Type> m_Data;
};


// 指定周期下的K线序列
class IKLine
{
public:
	IKLine(PERIOD val,string Symbol);
	~IKLine();
	// 根据Tick数据更新
	void UpdateKLine(time_t TickTime, double LastPrice, int AddVolume, double dOpenInt);
	// 根据K线数据更新
	void UpdateKLine(time_t TickTime, double open, double high, double low, double close, int volume, double openint);
	// 直接插入一根Bar
	void InsertABar(time_t,double,double,double,double,int,double);
	// 删除数据
	void Clear();
	void PrintKLine();
	/// 把K线数据一次性保存到指定文件中 
	void SaveKLine();
	void SaveKLine(time_t, double, double, double, double, int, double);
public:
	PERIOD m_TFrame;     // K线周期
	time_t m_CurrTime;   // 当前K线的起始时间
public:
	string m_Symbol;
	int Bars;     // 柱子数

	IBaseData<time_t> Time; // 当前K线的时间

	IBaseData<double> Open;       
	IBaseData<double> High;
	IBaseData<double> Low;
	IBaseData<double> Close;

	IBaseData<int> Volume;  // 当前K线成交量
	IBaseData<double> OpenInt; // 当前K线持仓量
private:
	bool m_isNeedSave;
};

typedef vector<RateInfo *> Candles; // 蜡烛图 

// 具有多周期K线序列和Tick数据的期货品种
class CInstrumentData
{
private:
	// 根据Tick数据更新K线序列
	void UpdateKLine(time_t Time,double LastPrice,int AddVolume,double OpenInt);
public:
	CInstrumentData(string InstrumentID);
	virtual ~CInstrumentData();

	string GetSymbol(){return m_InstrumentID;};
	void Init();
public:
	/*----------------------------------以下操作Tick数据----------------------------------------------*/
	double GetAvgPriceByTick(int period);
	// 清空Tick数据
	void ClearTickData();
	// 保存Tick数据到文件
	void SaveTickData(TickData * pData);
	void SaveDepthTickData(TickData * pData);
	void LoadTickData(string filename);

	// 将数据放入，供市场数据监听模块输入模块使用。
	void PushData(const CThostFtdcDepthMarketDataField *pDepthMarketData);
	void PushDepthData(const CThostFtdcDepthMarketDataField *pDepthMarketData);
	/// 获取最新买价,idx in [0..4] 分别表示买一到买五
	double GetBidPrice(int idx = 0);
	/// 获取最新卖价,idx in [0..4] 分别表示卖一到卖五
	double GetAskPrice(int idx = 0);
	/// 获取最新买量,idx in [0..4] 分别表示买一到买五
	int GetBidVolume(int idx = 0);
	/// 获取最新卖量,idx in [0..4] 分别表示卖一到卖五
	int GetAskVolume(int idx = 0);
	/// 获取当日涨停价
	double GetUpperLimitPrice();
	/// 获取当日跌停价
	double GetLowerLimitPrice();
	/// 获取第shift个Tick的最新价格，0表示当前最新tick最新价
	double GetLastPrice(int shift);
	/// 获取第shift个Tick的成交量，0表示当前最新tick成交量
	int GetLastVolume(int shift);
	/// 获取最新Tick时间，对于活跃品种该时间可以做为服务器时间，
	/// 误差最多1秒，对于非活跃品种该时间不能做为服务器时间
	time_t GetTickDataTime();
	/// 获取Tick的数量
	int GetTickNum();
	/// idx = 0 表示最早的Tick 
	TickData * GetTickDataByIdx(int idx);
	void BackTestTickData();
	// 获取当日振幅
	double GetDayAmplitude();
	// 获取上日结算价
	double GetPreSettlementPrice();
	// 获取今日开盘价
	double GetOpenPrice();
	// 获取period周期内的lastprice振幅
	double GetLastPriceAmplitude(int period); 
	// 获取period周期内的Bid振幅
	double GetBidAmplitude(int period);
	// 获取period周期内的Ask振幅
	double GetAskAmplitude(int period);
	// 获取period周期内的最大Bid
	double GetHighestBid(int period);
	// 获取period周期内的最小Bid
	double GetLowestBid(int period);
	// 获取period周期内的最大Ask
	double GetHighestAsk(int period);
	// 获取period周期内的最小Ask
	double GetLowestAsk(int period);
	// 根据价格取报单的量
	int GetVolumeByPrice(double price, int interval = 240);
protected:
	void UpdatePriceVolume(bool boDepth);
	void SetPriceVolume(double price, int volume);
	// [startprice..endprice]之间的报单量清0
	void ReSetPriceVolume(double startprice, double endprice);
public:
	/*---------------------------回测相关(Begin)--------------------------*/
	void BackTest_PushData(const TickData * psrcData);
	/*---------------------------回测相关(End)----------------------------*/
public:
	/*----------------------------------以下操作K线数据----------------------------------------------*/
	// 清空K线数据
	void ClearKLine();
	// 根据1分钟K线更新大周期K线序列
	void UpdateKLine(time_t Time, double open, double high, double low, double close, int volume, double openint);
	// 从文件中导入K线
	int LoadKLineFromFile(string FileName, PERIOD_TYPE ptPeriod);
	/// 导入上一交易日的1分钟数据
	int LoadKLine();
	// 把K线数据保存到文件
	void SaveKLineToFile();
	// 获取一条K线序列
	IKLine * GetKLine(PERIOD_TYPE ptPeriod);

	// 指定周期下蜡烛图的数量
	int iBars(PERIOD_TYPE ptPeriod);
	// 获取指定周期下的时间
	time_t iTime(PERIOD_TYPE ptPeriod, int shift);
	// 获取指定周期下的开盘价
	double iOpen(PERIOD_TYPE ptPeriod, int shift); 
	// 获取指定周期下的最高价
	double iHigh(PERIOD_TYPE ptPeriod, int shift); 
	// 获取指定周期下的最低价
	double iLow(PERIOD_TYPE ptPeriod, int shift); 
	// 获取指定周期下的收盘价
	double iClose(PERIOD_TYPE ptPeriod, int shift); 
	// 获取指定周期下的成交量
	int iVolume(PERIOD_TYPE ptPeriod, int shift); 
	// 获取指定周期下的持仓量
	double iOpenInt(PERIOD_TYPE ptPeriod, int shift);
public:
	/// 合约乘数
	int m_valueperstep;
	// 商品的最小跳动价格
	double m_minspread;
private:
	unsigned int m_lastgetmdtick;
private:
	// 合约名称
	string m_InstrumentID;		
	/*---------------------Tick 数据------------------------*/
	// 是否已经初始化了TickHead
	bool m_boInitTickHead;
	// Tick 数据头
	TickDataHead m_TickHead;			
	// Tick 数据列表
	vector<TickData *> m_TickDataArr;
	// 量价表
	map<int, TPriceVolume*> m_mapPriceVolume;
	/*---------------------K线 数据-------------------------*/
	// 多周期的K线序列
	vector<IKLine *> m_MultiKLine;
	
};

typedef map<const string, CInstrumentData *> InstrumentDataMap;

class CMarketDataStore
{
public:
	CInstrumentData * GetInstrument(const string InstrumentID);
public:
	CMarketDataStore();
	~CMarketDataStore();
protected:
	InstrumentDataMap m_mapMarketData;
};
