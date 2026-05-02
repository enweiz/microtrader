#pragma once

#include "strategy.h"

class IFUseMa : public IStrategy
{
public:
	IFUseMa();
	~IFUseMa();
	virtual bool Init(CIniFile* pFlie, string KeyID);
protected:
	virtual int Start();
	void CheckTradedOrders();
	void CheckWaitingOders();
	void OpenOrders();
	void AfterOrderOpen(CTradedOrder * pTradedOrder);
protected:
	// 移动止损
	double m_backprice;
	// 突破均线的K线实体超过m_ocdiff时开仓
	double m_ocdiff;
	// 当前K线突破前一根K线最高(最低)m_overstep时买入
	double m_overstep;
	// 报单手数
	int m_vol;
	// EMA指标
	IMA * m_pEmaIdx;
private:
	int m_openbars;
	int m_openticks;
};