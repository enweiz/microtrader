#include "Order.h"

COrder::COrder( string symbol,TRADE_TYPE OrderTyp )
{
	m_Symbol = symbol;
	// 定单类型 (OP_SELL or OP_BUY)
	m_OrderTyp = OrderTyp;
	// 定单编号
	m_OrderID = 0;
	// 注释，可以存放策略名
	m_Comment = "";
	// 注释，可以存放策略编号
	m_MagicNumber = 0;
}

CTradedOrder::CTradedOrder( string symbol, TRADE_TYPE OrderTyp, 
						   TThostFtdcPriceType Price, 
						   TThostFtdcVolumeType Volume ):COrder(symbol, OrderTyp)
{
	// 开仓价格
	m_OpenPrice = Price;
	// 开仓时间
	m_OpenTime = 0;
	// 平仓时间
	m_CloseTime = 0;
	// 平仓价格
	m_ClosePrice = 0;
	// 止损价格
	m_StopLoss = 0;
	// 止盈价格
	m_TakeProfit = 0;
	m_isDeleted = false;
	memset(m_Lots, 0, sizeof(m_Lots));
	ChgOrderLots(ocs_total, Volume);
}

void CTradedOrder::CopyATradedOrder( CTradedOrder* pOrder )
{
	// 定单编号
	m_OrderID = pOrder->OrderID();
	// 止损价格
	m_StopLoss = pOrder->OrderStopLoss();
	// 止盈价格
	m_TakeProfit = pOrder->OrderTakeProfit();
	// 注释，可以存放策略名
	m_Comment = pOrder->OrderComment();
	// 注释，可以存放策略编号
	m_MagicNumber = pOrder->OrderMagicNumber();
	// 开仓价格
	m_OpenPrice = pOrder->OrderOpenPrice();
	// 平仓价格
	m_ClosePrice = pOrder->OrderClosePrice();
	// 开仓时间
	m_OpenTime = pOrder->OrderOpenTime();
	m_openticknum = pOrder->OrderOpenTickNum();
	// 平仓时间
	m_CloseTime = pOrder->OrderCloseTime();
	m_closeticknum = pOrder->OrderCloseTickNum();
}

bool CTradedOrder::CanClose()
{
	return (m_Lots[ocs_waitforclose] > 0);
}

int CTradedOrder::OrderLots( OrderCloseStatus status )
{
	return m_Lots[status];
}

void CTradedOrder::ChgOrderLots( OrderCloseStatus status, int vol )
{
	m_Lots[status] += vol;
}

void CTradedOrder::SetOpenTime( time_t t, int ticknum )
{
	m_OpenTime = t;
	m_openticknum = ticknum;
}

void CTradedOrder::SetCloseTime( time_t t, int ticknum )
{
	m_CloseTime = t;
	m_closeticknum = ticknum;
}

CSubmitOrder::CSubmitOrder( string symbol, TRADE_TYPE OrderTyp, 
						   TThostFtdcPriceType Price, 
						   TThostFtdcVolumeType Volume):COrder(symbol, OrderTyp)
{
	// 交易所传过来的Order
	m_pCtpOrder = NULL;
	m_Status = os_unknown;
	m_deleteStatus = ods_waitfordelete;

	m_SubmitPrice = Price;
	m_Lots = Volume;
	m_TradedLots = 0;
	m_orderCreateTick = 0;
}

bool CSubmitOrder::CanDelete()
{
	// 对在交易所队列中的订单进行撤单
	// 优点:不会重复撤单
	// 缺点:只有在单子被交易所接受后才去撤单，单子要是还在期货公司则不会撤单
	return ((m_Status == os_parttraded_in || m_Status == os_notrade_in || m_Status == os_suspend) && m_deleteStatus == ods_waitfordelete);	
}

CSubmitOrder::~CSubmitOrder()
{
	if (m_pCtpOrder)
		delete m_pCtpOrder;
}

void CSubmitOrder::SetCtpOrder( CThostFtdcOrderField * pctporder )
{
	if(!m_pCtpOrder)
		m_pCtpOrder = new CThostFtdcOrderField;

	memcpy(m_pCtpOrder,pctporder,sizeof(CThostFtdcOrderField));
}

void CSubmitOrder::SetOrderTime( time_t t )
{
	m_OrderTime = t;
	m_sendtime = timeGetTime();
}
