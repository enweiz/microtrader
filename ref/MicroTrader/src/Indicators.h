//////////////////////////////////////////////////////////////////////////
/// Indicators.h 指标类
//////////////////////////////////////////////////////////////////////////
#pragma once

#include "Common.h"
#include "DataModule.h"

class IIndicator
{
public:
	IIndicator();
	virtual ~IIndicator() {};
	// 关联K线序列
	void RegisterKLine(IKLine *);
	// 开始计算指标
	void Run();
	// 取指标对应的值
	double operator[](long idx);
protected:
	// 返回指标已经计算过的柱子数目
	int IndicatorCounted() const;
	// 返回柱数
	int Bars();
private:
	virtual int Start() = 0;
	// 初始化指标
	virtual int Init(){return 0;};
protected:
	IKLine * m_pKLine;
	int m_CountedBars;
	string m_Name;

	IBaseData<double> m_Data;
};

// 移动平均指标
class IMA : public IIndicator
{
public:
	IMA(MA_METHOD method, int Period, APPLIED_PRICE AppliedPrice);
	~IMA();
	static double GetMa(IKLine * pKLine,int period,MA_METHOD ,APPLIED_PRICE ,int shift);
protected:
	double GetEMA(int shift);
	/*-----------------------指数移动平均(EMA)非递归实现------------------------------*/
	double EMaUseClose(int shift);
	double EMaUseOpen(int shift);
	double EMaUseHigh(int shift);
	double EMaUseLow(int shift);
	double EMaUseMedian(int shift);
	double EMaUseTypical(int shift);
	double EMaUseWeighted(int shift);
private:
	/*-----------------------简单移动平均(SMA)----------------------------------------*/
	static double SMaUseClose(IKLine * pKLine,int period,int shift);
	static double SMaUseOpen(IKLine * pKLine,int period,int shift);
	static double SMaUseHigh(IKLine * pKLine,int period,int shift);
	static double SMaUseLow(IKLine * pKLine,int period,int shift);
	static double SMaUseMedian(IKLine * pKLine,int period,int shift);
	static double SMaUseTypical(IKLine * pKLine,int period,int shift);
	static double SMaUseWeighted(IKLine * pKLine,int period,int shift);
	/*-----------------------指数移动平均(EMA)递归实现--------------------------------*/
	static double EMaUseClose(IKLine * pKLine,int period,int shift);
	static double EMaUseOpen(IKLine * pKLine,int period,int shift);
	static double EMaUseHigh(IKLine * pKLine,int period,int shift);
	static double EMaUseLow(IKLine * pKLine,int period,int shift);
	static double EMaUseMedian(IKLine * pKLine,int period,int shift);
	static double EMaUseTypical(IKLine * pKLine,int period,int shift);
	static double EMaUseWeighted(IKLine * pKLine,int period,int shift);
	/*-----------------------平滑移动平均(SMMA)---------------------------------------*/
	static double SMMAUseClose(IKLine * pKLine,int period,int shift);
	static double SMMAUseOpen(IKLine * pKLine,int period,int shift);
	static double SMMAUseHigh(IKLine * pKLine,int period,int shift);
	static double SMMAUseLow(IKLine * pKLine,int period,int shift);
	static double SMMAUseMedian(IKLine * pKLine,int period,int shift);
	static double SMMAUseTypical(IKLine * pKLine,int period,int shift);
	static double SMMAUseWeighted(IKLine * pKLine,int period,int shift);
	/*-----------------------线性移动平均(LWMA)---------------------------------------*/
	static double LWMAUseClose(IKLine * pKLine,int period,int shift);
	static double LWMAUseOpen(IKLine * pKLine,int period,int shift);
	static double LWMAUseHigh(IKLine * pKLine,int period,int shift);
	static double LWMAUseLow(IKLine * pKLine,int period,int shift);
	static double LWMAUseMedian(IKLine * pKLine,int period,int shift);
	static double LWMAUseTypical(IKLine * pKLine,int period,int shift);
	static double LWMAUseWeighted(IKLine * pKLine,int period,int shift);
	virtual int Start();
	virtual int Init();
private:
	// 均线周期
	int m_Period;
	MA_METHOD m_method;
	APPLIED_PRICE m_AppliedPrice;
};

// 真实波动幅度均值
class IATR : public IIndicator
{
public:
	IATR(int period);
	~IATR(){};
private:
	virtual int Start();
private:
	// 均线周期
	int m_Period;
};

class IBAT : public IATR
{
public:
	IBAT(int period, double factor);
	~IBAT(){};

	double GetDnPrice(long idx){return m_DnData[idx];};
	double GetUpPrice(long idx){return m_UpData[idx];};
private:
	virtual int Start();
private:
	double m_factor;
	// 支撑线
	IBaseData<double> m_DnData;
	// 阻力线
	IBaseData<double> m_UpData;
};






