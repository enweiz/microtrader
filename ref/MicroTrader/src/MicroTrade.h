#pragma once

#include "md/mdspi.h"
#include "order/traderspi.h"
#include "DataModule.h"
#include "IDataCenter.h"
#include "strategy/strategy.h"
#include "CtpLog.h"
#include <iostream>
using namespace std;

// 主线程阻塞事件
event_handle g_hEvent;
// 行情数据中心
CMarketDataStore G_MarketDataStore;
// TCP行情接口 
CThostFtdcMdApi* G_ptcpMdApi = NULL;
// UDP行情接口 
CThostFtdcMdApi* G_pudpMdApi = NULL;
// TCP行情接口回调
CtpMdSpi* G_ptcpMdSpi = NULL;
// UDP行情接口回调
CtpMdSpi* G_pudpMdSpi = NULL;
// 日志线程
CtpLog* G_CtpLog;

#define MSGLEN 1024
char LOGMSGBUF[MSGLEN];

int OrderSend( string symbol, TRADE_TYPE cmd, double price, int volume, IStrategy* Strategy, int Param, char HedgeFlag)
{
	int ret = -1;

	if (!g_isBackTest)
	{
		CtpTraderSpi* pTraderSpi = G_pDataCenter->GetTraderByAccountNo(Strategy->GetAccountNo());
		if (pTraderSpi && pTraderSpi->IsReady())
		{
			switch(cmd)
			{
			case OP_BUY:				
				ret = pTraderSpi->ReqOrderInsert(symbol, THOST_FTDC_D_Buy, THOST_FTDC_OF_Open, price, volume, HedgeFlag);

				snprintf(LOGMSGBUF, MSGLEN, ",Open,%d,%.3f,%d,%d,%c,%c,%sBuy%s",
					ret, price, volume, os_submit, THOST_FTDC_OF_Open, THOST_FTDC_D_Buy,   
					Strategy->GetStrategyDesc().c_str(), symbol.c_str());
				break;
			case OP_SELL:				
				ret = pTraderSpi->ReqOrderInsert(symbol,THOST_FTDC_D_Sell, THOST_FTDC_OF_Open, price, volume, HedgeFlag);

				snprintf(LOGMSGBUF, MSGLEN, ",Open,%d,%.3f,%d,%d,%c,%c,%sSell%s",
					ret, price, volume, os_submit, THOST_FTDC_OF_Open, THOST_FTDC_D_Sell,   
					Strategy->GetStrategyDesc().c_str(), symbol.c_str());
				break;
			default:
				break;
			}

			if (ret > 0)
			{	
				Strategy->AddOrder(symbol, cmd, price, volume, ret, os_submit, 0);
				G_pDataCenter->AddStrategyOrderMap(Strategy, ret);
			}
			_log(LOGMSGBUF, Strategy->GetStrategyID());
			//cout << "OrderSend:" <<GetTickCount() << endl;
		}		
	}
	else
		Strategy->BackTest_OnOrderOpen(symbol, cmd, price, volume);
	
	return ret;
}

int OrderClose( string symbol, TRADE_TYPE cmd, double price, int volume, IStrategy* Strategy, int Param, char HedgeFlag)
{
	int ret = 0;

	if (!g_isBackTest)
	{
		CtpTraderSpi* pTraderSpi = G_pDataCenter->GetTraderByAccountNo(Strategy->GetAccountNo());
		if (pTraderSpi && pTraderSpi->IsReady())
		{
			switch(cmd)
			{
			case OP_CloseSell:
				ret = pTraderSpi->ReqOrderInsert(symbol, THOST_FTDC_D_Buy, THOST_FTDC_OF_CloseToday, price, volume, HedgeFlag);

				snprintf(LOGMSGBUF, MSGLEN, ",Close,%d,%.3f,%d,%d,%c,%c,%sCloseShort%s",
					ret, price, volume, os_submit, THOST_FTDC_OF_CloseToday, THOST_FTDC_D_Buy,   
					Strategy->GetStrategyDesc().c_str(), symbol.c_str());				
				break;
			case OP_CloseBuy:
				ret = pTraderSpi->ReqOrderInsert(symbol, THOST_FTDC_D_Sell, THOST_FTDC_OF_CloseToday, price, volume, HedgeFlag);

				snprintf(LOGMSGBUF, MSGLEN, ",Close,%d,%.3f,%d,%d,%c,%c,%sCloseLong%s",
					ret, price, volume, os_submit, THOST_FTDC_OF_CloseToday, THOST_FTDC_D_Sell,   
					Strategy->GetStrategyDesc().c_str(), symbol.c_str());
				break;
			default:
				break;
			}

			if (ret > 0)
			{
				Strategy->AddOrder(symbol, cmd, price, volume, ret, os_submit, Param);
				G_pDataCenter->AddStrategyOrderMap(Strategy, ret);
			}
			_log(LOGMSGBUF, Strategy->GetStrategyID());
			//cout << "OrderClose:" <<GetTickCount() << endl;
		}
	}
	else
		Strategy->BackTest_OnOrderClose(Param, price);
	
	return ret;
}

int OrderDelete(CSubmitOrder * pSubmitOrder, IStrategy* Strategy, int Param)
{
	int ret = 0;
	if (!g_isBackTest)
	{
		CtpTraderSpi* pTraderSpi = G_pDataCenter->GetTraderByAccountNo(Strategy->GetAccountNo());
		if (pTraderSpi && pTraderSpi->IsReady() && pSubmitOrder->m_pCtpOrder)
		{
			ret = pTraderSpi->ReqOrderAction(pSubmitOrder->OrderID(), pSubmitOrder->m_pCtpOrder->ExchangeID, 
				pSubmitOrder->m_pCtpOrder->OrderSysID);

			if (ret > 0)
				pSubmitOrder->SetDeleteStatus(ods_canceling);

			snprintf(LOGMSGBUF, MSGLEN, ",CancelOrder,%d,%.3f,%d,%d,%c,%c,%sCancel%s",
				pSubmitOrder->OrderID(), pSubmitOrder->OrderPrice(), pSubmitOrder->OrderLots(), Param,
				pSubmitOrder->m_pCtpOrder->CombOffsetFlag[0], pSubmitOrder->m_pCtpOrder->Direction,
				Strategy->GetStrategyDesc().c_str(), pSubmitOrder->OrderSymbol().c_str());
			_log(LOGMSGBUF, Strategy->GetStrategyID());
			//cout << "OrderDelete:" <<GetTickCount() << endl;
		}
	}
	else
		Strategy->BackTest_OnOrderDelete(pSubmitOrder);

	return ret;
}

void AddIndicators( IIndicator * pInd )
{
	if (pInd)
		G_pDataCenter->AddIndicators(pInd);
}

void AddOrderDelNum(string Instrument)
{
	if (G_pDataCenter)
		G_pDataCenter->AddDelNum(Instrument);
}

int GetOrderDelNum(string Instrument)
{
	if (G_pDataCenter)
		return G_pDataCenter->GetDelNum(Instrument);

	return 0;
}