#include "StgyIFUseMa.h"

IFUseMa::IFUseMa()
{
	m_StrategyDesc = "IFUseMa";
	m_pEmaIdx = new IMA(MODE_EMA, 24, PRICE_CLOSE);
	AddIndicators(m_pEmaIdx);
}

IFUseMa::~IFUseMa()
{
	delete m_pEmaIdx;
}

bool IFUseMa::Init(CIniFile* pFlie, string KeyID)
{
	if (IStrategy::Init(pFlie, KeyID))
	{
		if (m_pInstrument)
		{
			m_pMainLine = m_pInstrument->GetKLine(ptM2);

			if (m_pEmaIdx)
				m_pEmaIdx->RegisterKLine(m_pMainLine);
		}
		// 移动止损
		m_backprice = pFlie->GetValueF(KeyID, "backprice", 3);
		// 开仓条件一、前一根K线实体超过m_ocdiff 
		m_ocdiff = pFlie->GetValueF(KeyID, "ocdiff", 4.6);
		// 开仓条件二、当前K线收盘小于(大于)前一根k线最低点(最高点)overstep
		m_overstep = pFlie->GetValueF(KeyID, "overstep", 1);
		// 开仓手数
		m_vol = pFlie->GetValueI(KeyID, "vol", 1);

		cout << "开仓手数:" << m_vol << " 移动止损:" << m_backprice << endl;
		cout << "条件一[实体大小]:" << m_ocdiff << " 条件二[突破点数]:" << m_overstep << endl;
		if (m_pMainLine->Bars > 100)
		{
			m_pEmaIdx->Run();
			double eam0 = (*m_pEmaIdx)[0];
			double sma48_0 = IMA::GetMa(m_pMainLine, 48, MODE_SMA, PRICE_CLOSE, 0);
			double sma96_0 = IMA::GetMa(m_pMainLine, 96, MODE_SMA, PRICE_CLOSE, 0);
			double ma = -1;
			if (eam0 > 0 && sma48_0 > 0 && sma96_0 > 0)
				ma = (eam0 + sma48_0 + sma96_0) / 3;

			cout << "当前指标线数值:" << ma << " 当前收盘价:" << m_pMainLine->Close[0] << endl;
		}
		return true;
	}

	return false;
}

int IFUseMa::Start()
{
	// 如果不在交易时段内，撤销所有挂单，平掉所有仓位，直接退出
	if (!CheckInTradeTime())
	{
		// 撤掉所有挂单
		DeleteOrder(OP_ALL);
		// 市价平掉所有持仓
		CloseAllOrder();
		return 0;
	}
	// 1.操作持仓
	CheckTradedOrders();
	// 2.撤单
	CheckWaitingOders();
	// 3.开仓
	OpenOrders();
	return 0;
}

void IFUseMa::CheckTradedOrders()
{
	if (m_TradedOrderLst.size() == 0) return;

	for (unsigned int i = 0; i < m_TradedOrderLst.size(); i++)
	{
		CTradedOrder * pTradedOrder = m_TradedOrderLst[i];
		if (pTradedOrder)
		{
			double askprice = m_pInstrument->GetAskPrice();
			double bidprice = m_pInstrument->GetBidPrice();
			double stopprice = pTradedOrder->OrderStopLoss();

			switch (pTradedOrder->OrderType())
			{
			case OP_BUY:
				if (bidprice - m_backprice > stopprice)
					pTradedOrder->SetStopLoss(bidprice - m_backprice);

				if (bidprice <= stopprice || m_pMainLine->Bars > m_openbars)
				{
					if (pTradedOrder->CanClose())
						OrderClose(pTradedOrder->OrderSymbol(), OP_CloseBuy, bidprice - 0.2, pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
				}
				break;
			case OP_SELL:
				if (askprice + m_backprice < stopprice)
					pTradedOrder->SetStopLoss(askprice + m_backprice);

				if (askprice >= stopprice || m_pMainLine->Bars > m_openbars)
				{
					if (pTradedOrder->CanClose())
						OrderClose(pTradedOrder->OrderSymbol(), OP_CloseSell, askprice + 0.2, pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
				}
				break;
			default:
				break;
			}
		}
	}
}

void IFUseMa::CheckWaitingOders()
{
	if (m_WaitingOrderLst.size() == 0) return;

	for (unsigned int i = 0; i < m_WaitingOrderLst.size(); i++)
	{
		CSubmitOrder * pSubmitOrder = m_WaitingOrderLst[i];
		if (pSubmitOrder && pSubmitOrder->CanDelete())
		{
			if (m_pInstrument->GetTickNum() - m_openticks > 4)
				OrderDelete(pSubmitOrder, this, 1);
		}
	}
}

void IFUseMa::OpenOrders()
{
	if (m_pMainLine->Bars < 100) return;

	if (m_WaitingOrderLst.size() == 0 && m_TradedOrderLst.size() == 0)
	{
		double ema, sma48 = 0, sma96 = 0;
		double MainMa = -1;

		ema = (*m_pEmaIdx)[1];
		sma48 = IMA::GetMa(m_pMainLine, 48, MODE_SMA, PRICE_CLOSE, 1);
		sma96 = IMA::GetMa(m_pMainLine, 96, MODE_SMA, PRICE_CLOSE, 1);

		if (ema > 0 && sma48 > 0 && sma96 > 0)
			MainMa = (ema + sma48 + sma96) / 3;

		double close1 = m_pMainLine->Close[1];
		double open1 = m_pMainLine->Open[1];
		double low1 = m_pMainLine->Low[1];
		double high1 = m_pMainLine->High[1];

		double close0 = m_pMainLine->Close[0];

		if (MainMa > 0 && MainMa > low1 && low1 < high1 && fabs(open1 - close1) >= m_ocdiff)
		{
			double bid = m_pInstrument->GetBidPrice();
			double ask = m_pInstrument->GetAskPrice();

			if (close1 > MainMa && close0 - high1 >= m_overstep) // 做多
			{
				OrderSend(m_pInstrument->GetSymbol(), OP_BUY, ask + 0.2, m_vol, this, 1);
				m_openbars = m_pMainLine->Bars;
				m_openticks = m_pInstrument->GetTickNum();
			}
			else if (close1 < MainMa && low1 - close0 >= m_overstep)
			{
				OrderSend(m_pInstrument->GetSymbol(), OP_SELL, bid - 0.2, m_vol, this, 1);
				m_openbars = m_pMainLine->Bars;
				m_openticks = m_pInstrument->GetTickNum();
			}
		}
	}
}

void IFUseMa::AfterOrderOpen(CTradedOrder * pTradedOrder)
{
	if (!pTradedOrder) return;

	double stoploss;
	double openprice = pTradedOrder->OrderOpenPrice();

	switch (pTradedOrder->OrderType())
	{
	case OP_BUY:
		stoploss = openprice - m_backprice;
		break;
	case OP_SELL:
		stoploss = openprice + m_backprice;
		break;
	default:
		break;
	}
	pTradedOrder->SetStopLoss(stoploss);
}

