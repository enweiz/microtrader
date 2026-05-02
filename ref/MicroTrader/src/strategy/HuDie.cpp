#include "HuDie.h"

CHuDie::CHuDie()
{
	m_StrategyDesc = "蝴蝶";
}

bool CHuDie::Init(CIniFile* pFlie, string KeyID)
{

	if (IStrategy::Init(pFlie, KeyID))
	{

		// 每次挂单数量
		m_volume = pFlie->GetValueI(KeyID, "volume", 1);
		// 当前tick成交量大于等于该值才操作
		m_minvolume = pFlie->GetValueI(KeyID, "minvolume", 500);

		m_volf1 = pFlie->GetValueI(KeyID, "volf1", 5);
		m_volf2 = pFlie->GetValueI(KeyID, "volf2", 50);

		cout << "开仓手数(volume):" << m_volume << endl;
		cout << "开仓成交量(大于等于minvolume):" << m_minvolume << endl;
		cout << "量参1:(volf1):" << m_volf1 << endl;
		cout << "量参2:(volf2):" << m_volf2 << endl;

		return true;
	}

	return false;
}

int CHuDie::Start()
{
	// 如果不在交易时段内，撤销所有挂单，平掉所有仓位，直接退出
	//cout<<"检查时间:"<<endl;
	if (!CheckInTradeTime())
	{
		// 撤掉所有挂单
		DeleteOrder(OP_ALL);
		// 市价平掉所有持仓
		CloseAllOrder();

		return 0;
	}
	// 1.计算开仓方向和开仓价格
	CheckMarketData();
	// 2.撤单
	CheckWaitingOders();
	// 3.操作持仓
	CheckTradedOrders();
	// 4.开仓
	OpenOrders();
	return 0;
}

// 计算开仓方向和开仓价格
void CHuDie::CheckMarketData()
{
	unsigned int nowtick = m_pInstrument->GetTickNum();
	//cout<<"nowtick:"<<nowtick<<endl;
	if (nowtick < 2) return;
	if (nowtick != m_lastchecktickidx)
	{
		//cout<<"nowtick2:"<<nowtick<<endl;
		m_lastchecktickidx = nowtick;
		m_opendir = 0;                        // 开仓方向置0
		m_signalprice = -1;                     // 开仓价格设置为-1

		TickData * pnowtick = m_pInstrument->GetTickDataByIdx(nowtick);

		if (pnowtick->Volume >= m_minvolume)  // 当前tick成交量大于设定值时开仓
		{
			TickData * ppretick = m_pInstrument->GetTickDataByIdx(nowtick - 1);

			double prebidprice = ppretick->BidPrice[0];
			double preaskprice = ppretick->AskPrice[0];

			double nowbidprice = pnowtick->BidPrice[0];
			double nowaskprice = pnowtick->AskPrice[0];

			double minspread = m_pInstrument->m_minspread;

			int nowbidvol = pnowtick->BidVolume[0];
			int nowaskvol = pnowtick->AskVolume[0];
			cout << "买价:" << prebidprice << endl;
			// 当前Tick成交均价大于前一个tick的卖一价 则做多
			if (pnowtick->AvgPrice > preaskprice - 0.1 * minspread)
				m_opendir = 1;
			// 当前Tick成交均价小于前一个tick的买一价 则做空
			else if (pnowtick->AvgPrice < prebidprice + 0.1 * minspread)
				m_opendir = 2;

			// 如果有方向性，则计算开仓价格
			switch (m_opendir)
			{
				// 做多
			case 1:
				m_signalprice = nowbidprice + minspread;

				if (smallerthan(nowbidprice + nowaskprice, preaskprice + prebidprice) || // 当前tick相对于前一个tick下跌
					nowaskvol > m_volf1 * nowbidvol || nowbidvol < m_volf2)
					m_signalprice = nowbidprice;

				break;
				// 做空
			case 2:
				m_signalprice = nowaskprice - minspread;

				if (largerthan(nowbidprice + nowaskprice, preaskprice + prebidprice) || // 当前tick相对于前一个tick上涨
					nowbidvol > m_volf1 * nowaskvol || nowaskvol < m_volf2)
					m_signalprice = nowaskprice;

				break;
			}
		}
	}
}

double CHuDie::GetClosePrice(CTradedOrder * pTradedOrder)
{
	if (!pTradedOrder) return -1;

	double minspread = m_pInstrument->m_minspread;
	// 买一价
	double bidprice = m_pInstrument->GetBidPrice();
	// 卖一价
	double askprice = m_pInstrument->GetAskPrice();
	// 买一量
	int bidvol = m_pInstrument->GetBidVolume();
	// 卖一量
	int askvol = m_pInstrument->GetAskVolume();
	// 止损价
	double stopprice = pTradedOrder->OrderStopLoss();

	double closeprice = m_closeprice;
	switch (pTradedOrder->OrderType())
	{
	case OP_BUY:
		// 止损设置
		if (bidprice < stopprice)
		{
			closeprice = askprice;
			if (askvol > bidvol)
				closeprice = askprice - minspread;
			else if (bidvol > 3 * askvol)
				closeprice = askprice + minspread;
		}

		if (smallerthan(closeprice, m_closeprice))
			m_closeprice = closeprice;
		break;
	case OP_SELL:
		// 止损设置
		if (askprice > stopprice)
		{
			closeprice = bidprice;
			if (bidvol > askvol)
				closeprice = bidprice + minspread;
			else if (askvol > 3 * bidvol)
				closeprice = bidprice - minspread;
		}

		if (largerthan(closeprice, m_closeprice))
			m_closeprice = closeprice;
		break;
	default:
		break;
	}

	return m_closeprice;
}

void CHuDie::OpenOrders()
{
	if (!m_openfailed && m_signalprice > 0 && m_opendir != 0 &&
		m_WaitingOrderLst.size() == 0 && m_TradedOrderLst.size() == 0 &&
		m_totalprofit > -1500 && GetOrderDelNum(m_pInstrument->GetSymbol()) < m_limitdelnum)
	{
		m_opentickidx = m_pInstrument->GetTickNum();
		m_openprice = m_signalprice;
		switch (m_opendir)
		{
		case 1:
			OrderSend(m_pInstrument->GetSymbol(), OP_BUY, m_openprice, m_volume, this, 1);
			m_closeprice = m_openprice + m_pInstrument->m_minspread;
			break;
		case 2:
			OrderSend(m_pInstrument->GetSymbol(), OP_SELL, m_openprice, m_volume, this, 1);
			m_closeprice = m_openprice - m_pInstrument->m_minspread;
			break;
		default:
			break;
		}
	}
}

void CHuDie::AfterOrderOpen(CTradedOrder * pTradedOrder)
{
	if (!pTradedOrder) return;

	double minspread = m_pInstrument->m_minspread;
	double stopprice = m_openprice;

	switch (pTradedOrder->OrderType())
	{
	case OP_BUY:
		stopprice = m_openprice - 1.5 * minspread;
		break;
	case OP_SELL:
		stopprice = m_openprice + 1.5 * minspread;
		break;
	default:
		break;
	}
	pTradedOrder->SetStopLoss(stopprice);
}
