#pragma once

#include "strategy.h"

class DemoStrategy : public IStrategy
{
public:
	DemoStrategy();
	virtual bool Init(CIniFile* pFlie, string KeyID);
protected:
	void ReadTradeCmd();  // 读config\\openorder.txt文件
	virtual void AfterOrderDelete(CSubmitOrder * pSubmitOrder);
private:
	virtual int Start();
	/// 对可平仓的单子进行处理
	virtual void CheckTradedOrders();
	/// 移动止损,删除不复合价格范围的报单
	void CheckWaitingOrders();
	/// 预埋单买入
	void DoBuy();
	/// 预埋单卖出
	void DoSell();
protected:
	double m_backprice;
	double m_stopprice;
	int m_staytime;
	int m_vol;
private:
	time_t m_lastdelsec;
	time_t m_lastclosesec;
private:
	double m_sellPrice;
	double m_buyPrice;
};