#include "DemoStrategy.h"

DemoStrategy::DemoStrategy()
{
	m_StrategyDesc = "DemoStrategy";

	m_sellPrice = -1;
	m_buyPrice = -1;
	m_lastdelsec = 0;
	m_lastclosesec = 0;
}

bool DemoStrategy::Init(CIniFile* pFlie, string KeyID)
{
	if (pFlie && KeyID != "")
	{
		m_configKey = KeyID;

		m_backprice = pFlie->GetValueF(KeyID, "backprice", 10);
		m_stopprice = pFlie->GetValueF(KeyID, "stopprice", 10);
		m_staytime = pFlie->GetValueI(KeyID, "staytime", 1);
		m_vol = pFlie->GetValueI(KeyID, "vol", 1);

		cout << "[Init]" << m_StrategyDesc << endl;
		cout << "回撤点数:" << m_backprice << " 止损点数:" << m_stopprice << endl;
		cout << "staytime:" << m_staytime << " 开仓手数:" << m_vol << endl;
		return true;
	}

	return false;
}

void DemoStrategy::ReadTradeCmd()
{
	CIniFile IniFlie;

	IniFlie.SetPath("Config/strategy.ini");

	if (!IniFlie.ReadFile())
		return;

	if (IniFlie.FindKey(m_configKey) != CIniFile::noID)
	{
		m_backprice = IniFlie.GetValueF(m_configKey, "backprice", 5);
		m_stopprice = IniFlie.GetValueF(m_configKey, "stopprice", 5);
		m_staytime = IniFlie.GetValueI(m_configKey, "staytime", 50);
		m_vol = IniFlie.GetValueI(m_configKey, "vol", 1);
		string mode = IniFlie.GetValue(m_configKey, "mode");

		if (mode == "buy") m_TradeCmd = TC_BUY;
		else if (mode == "sell") m_TradeCmd = TC_SELL;
		else if (mode == "del") m_TradeCmd = TC_DEL;
		else m_TradeCmd = TC_UNKNOW;
	}
}

void DemoStrategy::AfterOrderDelete(CSubmitOrder * pSubmitOrder)
{
	if (m_TradeCmd == TC_DEL) return;

	double askprice = m_pInstrument->GetAskPrice();
	double bidprice = m_pInstrument->GetBidPrice();

	int vol = pSubmitOrder->OrderLots();

	switch (pSubmitOrder->OrderType())
	{
	case OP_BUY:
		OrderSend(pSubmitOrder->OrderSymbol(), OP_BUY, askprice, vol, this, 1);
		break;
	case OP_SELL:
		OrderSend(pSubmitOrder->OrderSymbol(), OP_SELL, bidprice, vol, this, 1);
		break;
	default:
		break;
	}
}

int DemoStrategy::Start()
{
	if (!CheckInTradeTime())
		return 0;

	// 读取文件内容
	ReadTradeCmd();
	// 移动止损并且对符合条件的持仓进行平仓
	CheckTradedOrders();
	// 撤单
	CheckWaitingOrders();

	time_t nowsec = GetNow();
	switch (m_TradeCmd)
	{
	case TC_DEL:
		// 强制撤单
		if (nowsec - m_lastdelsec >= 3)
		{
			DeleteOrder(OP_ALL);
			m_lastdelsec = nowsec;
		}
		break;
	case TC_BUY:
		// 开仓做多
		DoBuy();
		break;
	case TC_SELL:
		// 开仓做空
		DoSell();
		break;
	default:
		break;
	}
	return 0;
}

void DemoStrategy::CheckTradedOrders()
{
	if (m_TradedOrderLst.size() == 0) return;

	//double upperprice = m_pInstrument->GetUpperLimitPrice();
	//double lowerprice = m_pInstrument->GetLowerLimitPrice();
	double askprice = m_pInstrument->GetAskPrice();
	double bidprice = m_pInstrument->GetBidPrice();

	time_t nowsec = GetNow();
	for (unsigned int i = 0; i < m_TradedOrderLst.size(); i++)
	{
		CTradedOrder * pTradedOrder = m_TradedOrderLst[i];

		if (pTradedOrder)
		{
			double stoplossprice = pTradedOrder->OrderStopLoss();

			switch (pTradedOrder->OrderType())
			{
			case OP_SELL:
				// 设置止损值
				if (m_stopprice > 0.00001)
				{
					if (fabs(stoplossprice) < 0.0001 || stoplossprice > askprice + m_stopprice)
					{
						stoplossprice = askprice + m_stopprice;
						pTradedOrder->SetStopLoss(stoplossprice);
					}
				}

				if (nowsec - m_lastclosesec >= 1 && pTradedOrder->CanClose())
				{
					if (m_TradeCmd == TC_DEL || (stoplossprice > 0.0001 && askprice >= stoplossprice))
					{
						OrderClose(pTradedOrder->OrderSymbol(), OP_CloseSell, askprice,
							pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					}
					m_lastclosesec = nowsec;
				}
				break;
			case OP_BUY:
				// 设置止损值
				if (m_stopprice > 0.00001)
				{
					if (fabs(stoplossprice) < 0.0001 || stoplossprice < bidprice - m_stopprice)
					{
						stoplossprice = bidprice - m_stopprice;
						pTradedOrder->SetStopLoss(stoplossprice);
					}
				}

				if (nowsec - m_lastclosesec >= 1 && pTradedOrder->CanClose())
				{
					if (m_TradeCmd == TC_DEL || (stoplossprice > 0.0001 && bidprice <= stoplossprice))
					{
						OrderClose(pTradedOrder->OrderSymbol(), OP_CloseBuy, bidprice,
							pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					}
					m_lastclosesec = nowsec;
				}
				break;
			default:
				break;
			}
		}
	}
}

void DemoStrategy::CheckWaitingOrders()
{
	if (m_WaitingOrderLst.size() == 0) return;

	double upperprice = m_pInstrument->GetUpperLimitPrice();
	double lowerprice = m_pInstrument->GetLowerLimitPrice();
	double askprice = m_pInstrument->GetAskPrice();
	double bidprice = m_pInstrument->GetBidPrice();
	double lastprice = m_pInstrument->GetLastPrice(0);

	time_t nowsec = GetNow();
	int size = m_WaitingOrderLst.size();
	for (int i = size - 1; i >= 0; i--)
	{
		CSubmitOrder * pSubmitOrder = m_WaitingOrderLst[i];
		if (pSubmitOrder)
		{
			double orderprice = pSubmitOrder->OrderPrice();
			int tradedid = 0;
			CTradedOrder * pTradeOrder = NULL;
			//double stoplossprice = 0;
			switch (pSubmitOrder->OrderType())
			{
			case OP_SELL:
			case OP_BUY:
				if (pSubmitOrder->CanDelete() && nowsec - pSubmitOrder->OrderTime() > m_staytime)
					OrderDelete(pSubmitOrder, this, 1);
				break;
			case OP_SELLSTOP:
				if (bidprice - m_sellPrice > m_backprice + 0.0001)
				{
					m_sellPrice = bidprice - m_backprice;

					if (m_sellPrice < lowerprice)
						m_sellPrice = lowerprice;
				}

				// 触发本地预埋单
				if (pSubmitOrder->Status() == os_localorder && lastprice > 0 && lastprice <= m_sellPrice)
				{
					DelWaitingOrder(pSubmitOrder);
					pSubmitOrder = NULL;
					OrderSend(m_pInstrument->GetSymbol(), OP_SELL, m_sellPrice, m_vol, this, 1);
				}
				break;
			case OP_BUYSTOP:
				if (m_buyPrice - askprice > m_backprice + 0.0001)
				{
					m_buyPrice = askprice + m_backprice;

					if (m_buyPrice > upperprice)
						m_buyPrice = upperprice;
				}

				// 触发本地预埋单
				if (pSubmitOrder->Status() == os_localorder && lastprice >= m_buyPrice)
				{
					DelWaitingOrder(pSubmitOrder);
					pSubmitOrder = NULL;
					OrderSend(m_pInstrument->GetSymbol(), OP_BUY, m_buyPrice, m_vol, this, 1);
				}
				break;
			case OP_CloseBuy:
				if (pSubmitOrder->Status() == os_suspend)
				{
					if (bidprice - orderprice > m_stopprice + 0.0001 && pSubmitOrder->CanDelete())
						OrderDelete(pSubmitOrder, this, 1);
				}
				else if (nowsec - pSubmitOrder->OrderTime() > m_staytime)
				{
					tradedid = m_OrderRefMap[pSubmitOrder->OrderID()];
					pTradeOrder = FindTradedOrder(tradedid);
					if (pTradeOrder)
						pTradeOrder->SetStopLoss(bidprice);

					if (pSubmitOrder->CanDelete())
						OrderDelete(pSubmitOrder, this, 1);
				}
				break;
			case OP_CloseSell:
				if (pSubmitOrder->Status() == os_suspend)
				{
					if (orderprice - askprice > m_stopprice + 0.0001 && pSubmitOrder->CanDelete())
						OrderDelete(pSubmitOrder, this, 1);
				}
				else if (nowsec - pSubmitOrder->OrderTime() > m_staytime)
				{
					tradedid = m_OrderRefMap[pSubmitOrder->OrderID()];
					pTradeOrder = FindTradedOrder(tradedid);
					if (pTradeOrder)
						pTradeOrder->SetStopLoss(askprice);

					if (pSubmitOrder->CanDelete())
						OrderDelete(pSubmitOrder, this, 1);
				}
				break;
			default:
				break;
			}
		}
	}
}

void DemoStrategy::DoBuy()
{
	if (m_WaitingOrderLst.size() == 0 && m_TradedOrderLst.size() == 0 &&
		GetOrderDelNum(m_pInstrument->GetSymbol()) < 450)
	{
		double askprice = m_pInstrument->GetAskPrice();
		double upperprice = m_pInstrument->GetUpperLimitPrice();

		if (m_vol > 0)
		{
			if (fabs(m_backprice) < 0.001)
				OrderSend(m_pInstrument->GetSymbol(), OP_BUY, askprice, m_vol, this, 0);
			else
			{
				m_buyPrice = askprice + m_backprice;

				if (m_buyPrice > upperprice)
					m_buyPrice = upperprice;

				// 本地预埋
				AddOrder(m_pInstrument->GetSymbol(), OP_BUYSTOP, m_buyPrice, m_vol, 0, os_localorder, 0);
			}
		}
	}
}

void DemoStrategy::DoSell()
{
	if (m_WaitingOrderLst.size() == 0 && m_TradedOrderLst.size() == 0 &&
		GetOrderDelNum(m_pInstrument->GetSymbol()) < 450)
	{
		double bidprice = m_pInstrument->GetBidPrice();
		double lowerprice = m_pInstrument->GetLowerLimitPrice();
		// 开仓	
		if (m_vol > 0)
		{
			if (fabs(m_backprice) < 0.001)
				OrderSend(m_pInstrument->GetSymbol(), OP_SELL, bidprice, m_vol, this, 1);
			else
			{
				m_sellPrice = bidprice - m_backprice;

				if (m_sellPrice < lowerprice)
					m_sellPrice = lowerprice;

				// 本地预埋
				AddOrder(m_pInstrument->GetSymbol(), OP_SELLSTOP, m_sellPrice, m_vol, 0, os_localorder, 0);
			}
		}
	}
}

