#pragma once

//////////////////////////////////////////////////////////////////////////
// 2013-10-29 蝴蝶策略描述
// 开仓条件：1.当前有大成交量 2.根据当前成交均价与前一个tick的买卖价关系
// 确定开仓方向(即大单的成交方向) 3.根据当前tick的买卖价和上个tick的买卖
// 价关系以及当前买卖量关系确定开仓价格，止损两跳4.平仓条件……
//////////////////////////////////////////////////////////////////////////

#include "strategy.h"

class CHuDie : public IStrategy
{
public:
	CHuDie();
	virtual bool Init(CIniFile* pFlie, string KeyID);
protected:
	/// 1.计算指标
	void CheckMarketData();
	void OpenOrders();
	virtual void AfterOrderOpen(CTradedOrder * pTradedOrder);
	virtual double GetClosePrice(CTradedOrder * pTradedOrder);
private:
	virtual int Start();
protected:
	// 1.开仓条件:当前tick成交量大于等于该值
	int m_minvolume;
	// 2.量比
	int m_volf1;
	// 3.量参
	int m_volf2;
	// 每次开单的数量
	int m_volume;
private:
	double m_motion;
	// 1.信号方向:0-不开仓1-开多2-开空
	int m_opendir;
	// 2.信号的价格
	double m_signalprice;
	// 开仓价格
	double m_openprice;
	// 平仓价格
	double m_closeprice;
};