#include "Indicators.h"
#include <cmath>

IIndicator::IIndicator()
{
	m_CountedBars = 0;
	m_pKLine = NULL;
}

void IIndicator::RegisterKLine( IKLine * pKLine )
{
	if (!m_pKLine)
	{
		m_pKLine = pKLine;
		// 初始化指标
		Init();
	}
}

int IIndicator::IndicatorCounted() const
{
	if (m_pKLine)	
		return m_CountedBars;
	else 
		return -1;
}

void IIndicator::Run()
{
	if (!m_pKLine) return;
	// 设置指标数组大小与K线数数量一致
	m_Data.CheckDataSize(m_pKLine->Bars, 0);
	Start();
	m_CountedBars = m_pKLine->Bars;
}

int IIndicator::Bars()
{
	return m_Data.Size();
}

double IIndicator::operator[]( long idx )
{
	if (idx >= 0 && idx < m_Data.Size())
		return m_Data[idx];
	return -1;
}

//int IMA::SMA()
//{
//	int limit;
//	int counted_bars = IndicatorCounted();
//	//---- 检验可能出现错误
//	if(counted_bars<0) return(-1);
//	//---- 最后的柱将被重算
//	if(counted_bars>0) counted_bars--;
//
//	limit = m_pKLine->Bars - counted_bars;
//	//---- 主环
//	for(int i=0; i<limit; i++)
//	{
//		double sum = 0;
//		if (i + m_Period - 1 < m_pKLine->Bars)
//		{
//			for (int j = 0; j < m_Period; j++)
//				sum += m_pKLine->Close[i + j];
//		}
//		m_Data[i] = sum / m_Period;
//	}
//	//---- 完成
//	return(0);		
//}

int IMA::Start()
{
	int limit = 0;
	int counted_bars = IndicatorCounted();
	// 检验可能出现错误
	if( counted_bars < 0 ) return(-1);
	// 最后数的柱将被重算
	if( counted_bars > 0 ) counted_bars --;
	
	limit = Bars() - counted_bars;
	
	// 主环
	for (int i = limit - 1; i >= 0; i--)
	{
		if (MODE_EMA != m_method)
			m_Data[i] = GetMa(m_pKLine, m_Period, m_method, m_AppliedPrice, i);
		else
			m_Data[i] = GetEMA(i);			
	}
	
	return 0;
}

double IMA::GetMa( IKLine * pKLine,int period,
				  MA_METHOD ma_method,APPLIED_PRICE applied_price,
				  int shift )
{
	double Result;
	switch(ma_method)
	{
	// 简单移动平均数
	case MODE_SMA:
		switch(applied_price)
		{		 
		case PRICE_CLOSE:   // 平仓价
			Result = SMaUseClose(pKLine,period,shift);
			break;		
		case PRICE_OPEN:    // 开仓价	
			Result = SMaUseOpen(pKLine,period,shift);
			break;		
		case PRICE_HIGH:    // 最高价
			Result = SMaUseHigh(pKLine,period,shift);
			break;
		case PRICE_LOW:	    // 最低价	
			Result = SMaUseLow(pKLine,period,shift);
			break;
		case PRICE_MEDIAN:  // 中间价(high+low)/2.	
			Result = SMaUseMedian(pKLine,period,shift);
			break;
		case PRICE_TYPICAL:	// 典型价格 (high+low+close)/3.	
			Result = SMaUseTypical(pKLine,period,shift);
			break;
		case PRICE_WEIGHTED:// 价格 (high+low+close+close)/4.	
			Result = SMaUseWeighted(pKLine,period,shift);
			break;
		}
		break;  
	// 指数移动平均数
	case MODE_EMA:
		switch(applied_price)
		{		 
		case PRICE_CLOSE:   // 平仓价
			Result = EMaUseClose(pKLine,period,shift);
			break;		
		case PRICE_OPEN:    // 开仓价	
			Result = EMaUseOpen(pKLine,period,shift);
			break;		
		case PRICE_HIGH:    // 最高价
			Result = EMaUseHigh(pKLine,period,shift);
			break;
		case PRICE_LOW:	    // 最低价	
			Result = EMaUseLow(pKLine,period,shift);
			break;
		case PRICE_MEDIAN:  // 中间价(high+low)/2.	
			Result = EMaUseMedian(pKLine,period,shift);
			break;
		case PRICE_TYPICAL:	// 典型价格 (high+low+close)/3.	
			Result = EMaUseTypical(pKLine,period,shift);
			break;
		case PRICE_WEIGHTED:// 价格 (high+low+close+close)/4.	
			Result = EMaUseWeighted(pKLine,period,shift);
			break;
		}
		break;
	// 平滑移动平均数
	case MODE_SMMA:
		switch(applied_price)
		{		 
		case PRICE_CLOSE:   // 平仓价
			Result = SMMAUseClose(pKLine,period,shift);
			break;		
		case PRICE_OPEN:    // 开仓价	
			Result = SMMAUseOpen(pKLine,period,shift);
			break;		
		case PRICE_HIGH:    // 最高价
			Result = SMMAUseHigh(pKLine,period,shift);
			break;
		case PRICE_LOW:	    // 最低价	
			Result = SMMAUseLow(pKLine,period,shift);
			break;
		case PRICE_MEDIAN:  // 中间价(high+low)/2.	
			Result = SMMAUseMedian(pKLine,period,shift);
			break;
		case PRICE_TYPICAL:	// 典型价格 (high+low+close)/3.	
			Result = SMMAUseTypical(pKLine,period,shift);
			break;
		case PRICE_WEIGHTED:// 价格 (high+low+close+close)/4.	
			Result = SMMAUseWeighted(pKLine,period,shift);
			break;
		}
		break;
	// 线性移动平均数
	case MODE_LWMA:
		switch(applied_price)
		{		 
		case PRICE_CLOSE:   // 平仓价
			Result = LWMAUseClose(pKLine,period,shift);
			break;		
		case PRICE_OPEN:    // 开仓价	
			Result = LWMAUseOpen(pKLine,period,shift);
			break;		
		case PRICE_HIGH:    // 最高价
			Result = LWMAUseHigh(pKLine,period,shift);
			break;
		case PRICE_LOW:	    // 最低价	
			Result = LWMAUseLow(pKLine,period,shift);
			break;
		case PRICE_MEDIAN:  // 中间价(high+low)/2.	
			Result = LWMAUseMedian(pKLine,period,shift);
			break;
		case PRICE_TYPICAL:	// 典型价格 (high+low+close)/3.	
			Result = LWMAUseTypical(pKLine,period,shift);
			break;
		case PRICE_WEIGHTED:// 价格 (high+low+close+close)/4.	
			Result = LWMAUseWeighted(pKLine,period,shift);
			break;
		}
		break;
	}

	return Result;
}

double IMA::SMaUseClose(IKLine * pKLine,int period,int shift)
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += pKLine->Close[i];
	
	return (sum / period);
}

double IMA::SMaUseOpen( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += pKLine->Open[i];

	return (sum / period);
}

double IMA::SMaUseHigh( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += pKLine->High[i];

	return (sum / period);
}

double IMA::SMaUseLow( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += pKLine->Low[i];

	return (sum / period);
}

double IMA::SMaUseMedian( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += (pKLine->High[i] + pKLine->Low[i]) / 2 ;

	return (sum / period);
}

double IMA::SMaUseTypical( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += (pKLine->High[i] + pKLine->Low[i] + pKLine->Close[i]) / 3 ;

	return (sum / period);
}

double IMA::SMaUseWeighted( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double sum = 0;
	for (int i = shift; i < period + shift; i++)
		sum += (pKLine->High[i] + pKLine->Low[i] + 2 * pKLine->Close[i]) / 4 ;

	return (sum / period);
}

double IMA::EMaUseClose( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (shift >= pKLine->Bars) return -1;
	if (shift == pKLine->Bars - 1 ) return pKLine->Close[shift];
	
	return pKLine->Close[shift] * 2 / (period + 1) + EMaUseClose(pKLine, period, shift+1) * (period - 1) / (period + 1);
}

double IMA::EMaUseClose( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return m_pKLine->Close[size - 1];
	else
	{
		double val = m_pKLine->Close[shift];
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseOpen( IKLine * pKLine,int period,int shift )
{
	return -1;		
}

double IMA::EMaUseOpen( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return m_pKLine->Open[size - 1];
	else
	{
		double val = m_pKLine->Open[shift];
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseHigh( IKLine * pKLine,int period,int shift )
{
	return -1;	
}

double IMA::EMaUseHigh( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return m_pKLine->High[size - 1];
	else
	{
		double val = m_pKLine->High[shift];
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseLow( IKLine * pKLine,int period,int shift )
{
	return -1;
}

double IMA::EMaUseLow( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return m_pKLine->Low[size - 1];
	else
	{
		double val = m_pKLine->Low[shift];
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseMedian( IKLine * pKLine,int period,int shift )
{
	return -1;
}

double IMA::EMaUseMedian( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return (m_pKLine->High[size - 1] + m_pKLine->Low[size - 1]) / 2;
	else
	{
		double val = (m_pKLine->High[shift] + m_pKLine->Low[shift]) / 2;
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseTypical( IKLine * pKLine,int period,int shift )
{
	return -1;
}

double IMA::EMaUseTypical( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return (m_pKLine->High[size - 1] + m_pKLine->Low[size - 1] + m_pKLine->Close[size - 1]) / 3 ;
	else
	{
		double val = (m_pKLine->High[shift] + m_pKLine->Low[shift] + m_pKLine->Close[shift]) / 3;
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::EMaUseWeighted( IKLine * pKLine,int period,int shift )
{
	return -1;
}

double IMA::EMaUseWeighted( int shift )
{
	if (!m_pKLine) return -1;

	int size = Bars();
	if (shift >= size - 1)
		return (m_pKLine->High[size - 1] + m_pKLine->Low[size - 1] + 2 * m_pKLine->Close[size - 1]) / 4 ;
	else
	{
		double val = (m_pKLine->High[shift] + m_pKLine->Low[shift] + 2 * m_pKLine->Close[shift]) / 4 ;
		double preval = m_Data[shift + 1];

		return (preval + 2 * (val - preval) / (m_Period + 1));
	}
}

double IMA::SMMAUseClose( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseClose(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + pKLine->Close[shift] / period);
}

double IMA::SMMAUseOpen( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseOpen(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + pKLine->Open[shift] / period);
}

double IMA::SMMAUseHigh( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseHigh(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + pKLine->High[shift] / period);
}

double IMA::SMMAUseLow( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseLow(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + pKLine->Low[shift] / period);
}

double IMA::SMMAUseMedian( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseMedian(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + ((pKLine->High[shift] + pKLine->Low[shift]) / 2) / period);
}

double IMA::SMMAUseTypical( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseTypical(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + ((pKLine->High[shift] + pKLine->Low[shift] + pKLine->Close[shift]) / 3) / period);
}

double IMA::SMMAUseWeighted( IKLine * pKLine,int period,int shift )
{
	double ret = SMaUseWeighted(pKLine, period, shift);
	if (ret < 0) return ret;

	return (ret - ret / period + ((pKLine->High[shift] + pKLine->Low[shift] + 2 * pKLine->Close[shift]) / 4 ) / period);
}

double IMA::LWMAUseClose( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += pKLine->Close[i] * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseOpen( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += pKLine->Open[i] * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseHigh( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += pKLine->High[i] * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseLow( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += pKLine->Low[i] * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseMedian( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += ((pKLine->High[i] + pKLine->Low[i]) / 2) * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseTypical( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += ((pKLine->High[i] + pKLine->Low[i] + pKLine->Close[i]) / 3) * n / m;
		n --;
	}

	return ret;
}

double IMA::LWMAUseWeighted( IKLine * pKLine,int period,int shift )
{
	if (!pKLine) return -1;
	if (period <= 0 || shift < 0) return -1;
	if (pKLine->Bars < period + shift) return -1;

	double ret = 0;
	int m = period * (period + 1) / 2;
	int n = period;

	for (int i = shift; i < period + shift; i++)
	{
		ret += ((pKLine->High[i] + pKLine->Low[i] + 2 * pKLine->Close[i]) / 4) * n / m;
		n --;
	}

	return ret;
}

double IMA::GetEMA( int shift )
{
	double Result = -1;
	switch(m_AppliedPrice)
	{		 
	case PRICE_CLOSE:   // 平仓价
		Result = EMaUseClose(shift);
		break;		
	case PRICE_OPEN:    // 开仓价	
		Result = EMaUseOpen(shift);
		break;		
	case PRICE_HIGH:    // 最高价
		Result = EMaUseHigh(shift);
		break;
	case PRICE_LOW:	    // 最低价	
		Result = EMaUseLow(shift);
		break;
	case PRICE_MEDIAN:  // 中间价(high+low)/2.	
		Result = EMaUseMedian(shift);
		break;
	case PRICE_TYPICAL:	// 典型价格 (high+low+close)/3.	
		Result = EMaUseTypical(shift);
		break;
	case PRICE_WEIGHTED:// 价格 (high+low+close+close)/4.	
		Result = EMaUseWeighted(shift);
		break;
	}
	return Result;
}

IMA::IMA( MA_METHOD method, int Period, APPLIED_PRICE AppliedPrice )
{
	m_Name = "IMA";
	m_Period = Period;
	m_method = method;
	m_AppliedPrice = AppliedPrice;
}

IMA::~IMA()
{

}

int IMA::Init()
{
	return 0;
}

IATR::IATR( int period )
{
	m_Name = "IATR";
	m_Period = period;
}

int IATR::Start()
{
	int limit = 0;
	int counted_bars = IndicatorCounted();
	// 检验可能出现错误
	if( counted_bars < 0 ) return(-1);
	// 最后数的柱将被重算
	if( counted_bars > 0 ) counted_bars --;

	limit = Bars() - counted_bars;

	// 主环
	for (int i = limit - 1; i >= 0; i--)
	{
		// 第一根K线
		if (i == Bars() - 1) continue;

		double p1 = m_pKLine->High[i] - m_pKLine->Low[i];
		double p2 = fabs(m_pKLine->High[i] - m_pKLine->Close[i+1]);
		double p3 = fabs(m_pKLine->Close[i] - m_pKLine->Close[i+1]);

		double maxp = p1;

		if (p2 > maxp) maxp = p2;
		if (p3 > maxp) maxp = p3;

		m_Data[i] = (m_Data[i+1] * (m_Period - 1) + maxp) / m_Period;
	}

	return 0;
}

IBAT::IBAT( int period, double factor ) : IATR(period)
{
	m_Name = "IBAT";
	m_factor = factor;
}

int IBAT::Start()
{
	int limit = 0;
	int counted_bars = IndicatorCounted();
	// 检验可能出现错误
	if( counted_bars < 0 ) return(-1);
	// 最后数的柱将被重算
	if( counted_bars > 0 ) counted_bars --;

	limit = Bars() - counted_bars;

	// 主环
	for (int i = limit - 1; i >= 0; i--)
	{

	}

	return 0;
}
