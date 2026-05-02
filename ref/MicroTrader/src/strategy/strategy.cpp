#include "strategy.h"
#include "../IDataCenter.h"
#include <iostream>
#include <fstream>
using namespace std;


int IStrategy::m_StrategyNum = 0;

double sumProfit = 0;

#ifdef __linux
unsigned long GetTickCount()
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
#endif


void IStrategy::Run()
{
	if (m_pInstrument && !m_IsStopped)
	{
		unsigned int nowtick = m_pInstrument->GetTickNum();
		if (m_lastinittick != nowtick)
		{
			m_lastinittick = nowtick;
			m_openfailed = false;
		}
		
		Start();	

		if (m_needsaveprofit)
		{
			unsigned int currtick = GetTickCount();
			if (currtick - m_lastsaveprofittick > 1000)
			{
				m_lastsaveprofittick = currtick;
				m_needsaveprofit = false;

				CIniFile IniFlie;
				IniFlie.SetPath("Config/strategy.ini");

				if( IniFlie.ReadFile() )
				{
					IniFlie.SetValueF(m_configKey, "totalprofit", m_totalprofit);
					IniFlie.SetValueF(m_configKey, "maxprofit", m_maxprofit);
					IniFlie.WriteFile();
				}
			}
		}
	}
}

IStrategy::IStrategy()
{
	m_pInstrument = NULL;
	m_StrategyNum ++;
	m_StrategyID = m_StrategyNum;
	m_TradeCmd = TC_UNKNOW;

	m_maxprofit = 0;
	m_totalprofit = 0;

	m_opentickidx = 0;
	m_lastchecktickidx = 0;

	m_needsaveprofit = true;
	m_stoplossline = 1500;

	m_openfailed = false;
}

IStrategy::~IStrategy()
{
	int size = m_TradeTimes.size();

	int i = 0;
	for (;i < size; i++)
	{
		TradeTime * ptime = m_TradeTimes[i];
		if (ptime)
			delete ptime;
	}
}

void IStrategy::CloseOrder( string symbol, double price, TRADE_TYPE cmd )
{
	if (m_TradedOrderLst.size() == 0) return;

	for(unsigned int i = 0; i < m_TradedOrderLst.size(); i ++) 
	{
		CTradedOrder * pTradedOrder = m_TradedOrderLst[i];

		if ( price > 0 && pTradedOrder && pTradedOrder->CanClose())
		{
			if (pTradedOrder->OrderSymbol() == symbol && pTradedOrder->OrderType() == cmd)
			{
				switch(pTradedOrder->OrderType())
				{
				case OP_BUY:
					OrderClose(symbol, OP_CloseBuy, price, pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					break;
				case OP_SELL:
					OrderClose(symbol, OP_CloseSell, price, pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					break;
				default:
					break;
				}
			}			
		}				
	}
}

void IStrategy::CloseAllOrder()
{	
	int i = 0, size = 0;
	// 平掉所有持仓
	size = m_TradedOrderLst.size();
	if (size > 0)
	{
		for (i = size - 1; i >= 0; i--)
		{
			CTradedOrder * pTradedOrder = m_TradedOrderLst[i];
			if (pTradedOrder && pTradedOrder->CanClose())
			{
				CInstrumentData * pInstrument = G_pDataCenter->GetInstrument(pTradedOrder->OrderSymbol());

				double closeprice = 0;
				switch(pTradedOrder->OrderType())
				{
				case OP_SELL:
					if (pInstrument)
						closeprice = pInstrument->GetUpperLimitPrice();

					OrderClose(pTradedOrder->OrderSymbol(), OP_CloseSell, closeprice, 
						pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					break;
				case OP_BUY:
					if (pInstrument)
						closeprice = pInstrument->GetLowerLimitPrice();

					OrderClose(pTradedOrder->OrderSymbol(), OP_CloseBuy, closeprice, 
						pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
					break;
				default:
					break;
				}
			}						
		}
	}
}

void IStrategy::OnOrderOpen(string symbol, TRADE_TYPE TradeType,
							double OpenPrice, double StopLoss, double TakeProfit,
							TThostFtdcVolumeType Volume, int Param)
{
	// 增加新的仓位
	CTradedOrder * pTradedOrder = new CTradedOrder(symbol, TradeType, OpenPrice, Volume);

	if (m_pInstrument)
		pTradedOrder->SetOpenTime(m_pInstrument->iTime(ptM1,0), m_pInstrument->GetTickNum());

	pTradedOrder->m_Comment = m_StrategyDesc;
	pTradedOrder->m_MagicNumber = Param;

	m_TradedOrderLst.push_back(pTradedOrder);

	// 根据策略的不同，在这里设置订单的止损止盈
	AfterOrderOpen(pTradedOrder);
}

void IStrategy::OnOrderClose( string symbol, TRADE_TYPE TradeType, double ClosePrice, TThostFtdcVolumeType Volume )
{
	CTradedOrder * pTradedOrder = NULL;
	vector <CTradedOrder * >::iterator it = m_TradedOrderLst.begin();

	while(it != m_TradedOrderLst.end())
	{
		pTradedOrder = *it;

		// 平掉方向相反的仓位
		if (pTradedOrder->OrderType() != TradeType)
		{
			if (Volume >= pTradedOrder->OrderLots(ocs_waitforclose))
			{
				pTradedOrder->SetClosePrice(ClosePrice);
				if (m_pInstrument)
					pTradedOrder->SetCloseTime(m_pInstrument->iTime(ptM1,0), m_pInstrument->GetTickNum());

				m_HstOrderLst.push_back(pTradedOrder);
				it = m_TradedOrderLst.erase(it);
			}
			else
			{
				CTradedOrder * pHstOrder = new CTradedOrder(pTradedOrder->OrderSymbol(),pTradedOrder->OrderType(),pTradedOrder->OrderOpenPrice(),Volume);
				pHstOrder->SetClosePrice(ClosePrice);
				if (m_pInstrument)
					pHstOrder->SetCloseTime(m_pInstrument->iTime(ptM1,0), m_pInstrument->GetTickNum());

				m_HstOrderLst.push_back(pHstOrder);
				pTradedOrder->ChgOrderLots(ocs_closed, Volume);
				break;
			}		
		}
		else
		{
			it ++;
		}		
	}	
}

void IStrategy::AddOrder( string symbol, TRADE_TYPE tradetype, double price, int volume, int orderref, OrderStatus status, int param )
{
	// 增加新的仓位
	CSubmitOrder * pSubmitOrder = new CSubmitOrder(symbol, tradetype, price, volume);

	pSubmitOrder->SetOrderTime(GetNow());
	pSubmitOrder->m_Comment = m_StrategyDesc;
	pSubmitOrder->SetStatus(status);
	pSubmitOrder->m_OrderID = orderref;
	pSubmitOrder->m_orderCreateTick = m_pInstrument->GetTickNum();

	m_WaitingOrderLst.push_back(pSubmitOrder);

	if (tradetype == OP_CloseBuy || tradetype == OP_CloseSell)
	{
		m_OrderRefMap[orderref] = param;
		CTradedOrder * pTradedOrder = FindTradedOrder(param);
		if (pTradedOrder)
		{
			pTradedOrder->ChgOrderLots(ocs_closing, volume);
			pTradedOrder->ChgOrderLots(ocs_waitforclose, -volume);
		}
	}
}

void IStrategy::OnOrderChg( int orderref, OrderStatus status, int ErrID )
{
	//cout << "OnOrderInsert:" <<GetTickCount() << endl;
	CSubmitOrder * pSubmitOrder = FindWaitingOrder(orderref);

	if (pSubmitOrder && pSubmitOrder->Status() == os_submit)
	{
		pSubmitOrder->SetStatus(status);	
		if(status == os_submit_fail)
		{
			

#ifdef TEST
			int vol = pSubmitOrder->OrderLots();
			char logmsg[300];
			//sprintf_s(logmsg, sizeof(logmsg), ",报败,%d,%.3f,%d,%d", orderref, pSubmitOrder->OrderPrice(), vol, pSubmitOrder->Status());
			snprintf(logmsg, sizeof(logmsg), ",报败,%d,%.3f,%d,%d",
				orderref, pSubmitOrder->OrderPrice(), vol, pSubmitOrder->Status());
			_log(logmsg, m_StrategyID);
#endif

			// 对于平仓的报单如果提交失败则修改持仓状态为可平
			if (pSubmitOrder->OrderType() == OP_CloseBuy || pSubmitOrder->OrderType() == OP_CloseSell)
			{
				int orderid = m_OrderRefMap[orderref];
				
				CTradedOrder * pTradedOrder = FindTradedOrder(orderid);

				if (pTradedOrder)
				{
					DelTradedOrder(orderid);
					cout << "Current Positions:" << m_TradedOrderLst.size() << "ErrorCode:" << ErrID << endl;
					//switch (ErrID)
					//{
					//// 错误代码:30 错误信息:综合交易平台：平仓量超过持仓量
					//case 30:						
					//	DelTradedOrder(orderid);
					//	break;
					//}
				}
				//if (pTradedOrder)
				//{
				//	//pTradedOrder->ChgOrderLots(ocs_waitforclose, vol);
				//	//pTradedOrder->ChgOrderLots(ocs_closing, -vol);
				//}
			}

			DelWaitingOrder(orderref);
		}
	}	
}

// 报单回调
void IStrategy::OnOrderChg( int orderref, CThostFtdcOrderField * pFtdcOrder )
{
	//cout << "OnOrderChg:" <<GetTickCount() << endl;
	if (!pFtdcOrder) return;
	
	CSubmitOrder * pSubmitOrder = FindWaitingOrder(orderref);

	if (pSubmitOrder)
	{
		int vol = pFtdcOrder->VolumeTotal;

		if (vol == 0)
			vol = pFtdcOrder->VolumeTotalOriginal;

		if (pSubmitOrder->Status() != os_suspend && 
			pFtdcOrder->OrderStatus == THOST_FTDC_OST_Canceled) 
			AddOrderDelNum(pSubmitOrder->OrderSymbol());

		pSubmitOrder->SetStatus(GetLocalStatus(pFtdcOrder->OrderStatus));
		pSubmitOrder->SetCtpOrder(pFtdcOrder);
		pSubmitOrder->SetLots(vol);

#ifdef TEST
		char logmsg[300];
		snprintf(logmsg, sizeof(logmsg), ",OnOrder,%d,%.3f,%d,%d,%c,%c,%s", 
			orderref, pFtdcOrder->LimitPrice, vol, pSubmitOrder->Status(),
			pFtdcOrder->CombOffsetFlag[0], pFtdcOrder->Direction, pFtdcOrder->StatusMsg);
		_log(logmsg, m_StrategyID);
#endif
		if (pFtdcOrder->CombOffsetFlag[0] == THOST_FTDC_OF_Open)
		{
			switch(pFtdcOrder->OrderStatus)
			{
			case THOST_FTDC_OST_PartTradedNotQueueing: // 部分成交不在队列中
			case THOST_FTDC_OST_NoTradeNotQueueing:    // 未成交不在队列中
				DelWaitingOrder(orderref);
				break;
			case THOST_FTDC_OST_AllTraded:             // 全部成交
				if (pSubmitOrder->OrderTradedLots() == pFtdcOrder->VolumeTotalOriginal)
					DelWaitingOrder(orderref);
				break;
			case THOST_FTDC_OST_Canceled:              // 撤单
				AfterOrderDelete(pSubmitOrder);
				DelWaitingOrder(orderref);
				break;
			case THOST_FTDC_OST_PartTradedQueueing:    // 部分成交还在队列中				
				break;
			case THOST_FTDC_OST_Touched:               // 已触发 触发时修改报单类型
				if (pSubmitOrder->OrderType() == OP_SELLSTOP)
					pSubmitOrder->m_OrderTyp = OP_SELL;
				else if (pSubmitOrder->OrderType() == OP_BUYSTOP)
					pSubmitOrder->m_OrderTyp = OP_BUY;
				break;
			}	
		} 
		else
		{
			int orderid;
			CTradedOrder * pTradeOrder = NULL;
			// 处理平仓的终结态
			switch(pFtdcOrder->OrderStatus)
			{
			case THOST_FTDC_OST_PartTradedNotQueueing: // 部分成交不在队列中
			case THOST_FTDC_OST_NoTradeNotQueueing:    // 未成交不在队列中
			case THOST_FTDC_OST_Canceled:              // 撤单	
				orderid = m_OrderRefMap[orderref];

				pTradeOrder = FindTradedOrder(orderid);
				if (pTradeOrder)
				{
					pTradeOrder->ChgOrderLots(ocs_waitforclose, vol);
					pTradeOrder->ChgOrderLots(ocs_closing, -vol);
					pTradeOrder->m_isDeleted = true;
				}
				AfterOrderDelete(pSubmitOrder);
				DelWaitingOrder(orderref);
				break;
			case THOST_FTDC_OST_AllTraded:             // 全部成交
				if (pSubmitOrder->OrderTradedLots() == pFtdcOrder->VolumeTotalOriginal)
					DelWaitingOrder(orderref);
				break;
			case THOST_FTDC_OST_PartTradedQueueing:    // 部分成交还在队列中
				pSubmitOrder->SetLots(vol);
				break;
			}
		}		
	}
}

// 撤单 回掉
void IStrategy::OnOrderChg( int orderref, CThostFtdcInputOrderActionField * pFtdcOrder, int param )
{
	//cout << "OnOrderDelete:" <<GetTickCount() << endl;
	CSubmitOrder * pSubmitOrder = FindWaitingOrder(orderref);

	if (pSubmitOrder)
	{
		pSubmitOrder->SetDeleteStatus(((param == 0) ? ods_canceled : ods_waitfordelete));

		char logmsg[100];

		int vol = pSubmitOrder->OrderLots();
		// 撤单成功
		if (param == 0)
		{
			snprintf(logmsg, sizeof(logmsg), ",CancelOK,%d,%.3f,%d,%d", 
			pSubmitOrder->OrderID(), pSubmitOrder->OrderPrice(), vol, pSubmitOrder->Status());
		}
		else // 撤单失败
		{
			snprintf(logmsg, sizeof(logmsg), ",CancelFaild,%d,%.3f,%d,%d", 
			pSubmitOrder->OrderID(), pSubmitOrder->OrderPrice(), vol, pSubmitOrder->Status());
		}
		_log(logmsg, m_StrategyID);
	}	
}

CSubmitOrder * IStrategy::FindWaitingOrder( int orderref )
{
	CSubmitOrder * pSubmitOrder = NULL;
	vector <CSubmitOrder * >::iterator it = m_WaitingOrderLst.begin();

	while(it != m_WaitingOrderLst.end())
	{
		pSubmitOrder = *it;

		if (pSubmitOrder->OrderID() == orderref)
			return pSubmitOrder;
		it ++;
	}
	return NULL;
}

bool IStrategy::DelWaitingOrder( int orderref )
{
	CSubmitOrder * pSubmitOrder = NULL;
	vector <CSubmitOrder * >::iterator it = m_WaitingOrderLst.begin();

	while(it != m_WaitingOrderLst.end())
	{
		pSubmitOrder = *it;

		if (pSubmitOrder->OrderID() == orderref)
		{
			delete pSubmitOrder;
			it = m_WaitingOrderLst.erase(it);
			return true;
		}
		it ++;
	}
	return false;
}

bool IStrategy::DelWaitingOrder( CSubmitOrder * pOrder)
{
	vector <CSubmitOrder * >::iterator it = m_WaitingOrderLst.begin();

	while(it != m_WaitingOrderLst.end())
	{
		if (pOrder == *it)
		{
			delete pOrder;
			it = m_WaitingOrderLst.erase(it);
			return true;
		}
		it ++;
	}
	return false;
}

void IStrategy::OnOrderTraded( int orderref, CThostFtdcTradeField * pTrade )
{
	//cout << "OnOrderTraded:" << GetTickCount() << endl;
	int orderid = orderref;
	if (pTrade->OffsetFlag != THOST_FTDC_OF_Open)
		orderid = m_OrderRefMap[orderref];	// 对于平仓，取对应的orderref

	if (orderid <= 0) return; 
	
	CTradedOrder * pTradedOrder = FindTradedOrder(orderid);

	time_t tradetime = StrTimeToTime((const char *)(pTrade->TradeDate), (const char *)(pTrade->TradeTime));
	int volume = pTrade->Volume;
	double price = pTrade->Price;
	// 对于开仓成功更新持仓列表
	if (pTrade->OffsetFlag == THOST_FTDC_OF_Open)
	{
		if (!pTradedOrder)
		{
			string symbol = pTrade->InstrumentID;	
			TRADE_TYPE tradetype;

			if (pTrade->Direction == THOST_FTDC_D_Buy)
				tradetype = OP_BUY;
			else 
				tradetype = OP_SELL;

			pTradedOrder = new CTradedOrder(symbol, tradetype, price, volume);

			pTradedOrder->SetOpenTime(tradetime, m_pInstrument->GetTickNum());
			pTradedOrder->m_Comment = m_StrategyDesc;

			pTradedOrder->ChgOrderLots(ocs_waitforclose, volume);
			pTradedOrder->m_OrderID = orderid;
			m_TradedOrderLst.push_back(pTradedOrder);		
		}
		else
		{
			pTradedOrder->ChgOrderLots(ocs_total, volume);
			pTradedOrder->ChgOrderLots(ocs_waitforclose, volume);
		}

		//// 根据策略的不同，在这里设置订单的止损止盈
		AfterOrderOpen(pTradedOrder);

		char logmsg[100];
		snprintf(logmsg, sizeof(logmsg), ",OpenOK,%d,%.3f,%d,%d", orderid, price, volume, 0);
		_log(logmsg, m_StrategyID);
	}
	else if (pTradedOrder)
	{
		pTradedOrder->SetCloseTime(tradetime, m_pInstrument->GetTickNum());
		pTradedOrder->SetClosePrice(price);

		pTradedOrder->ChgOrderLots(ocs_closed, volume);
		pTradedOrder->ChgOrderLots(ocs_closing, -volume);
		
		AfterOrderClose(pTradedOrder, volume);

		char logmsg[100];
		snprintf(logmsg, sizeof(logmsg), ",CloseOK,%d,%.3f,%d,%d", orderid, price, volume, 0);
		_log(logmsg, m_StrategyID);
		// 删除已经完成的持仓
		if ( pTradedOrder->OrderLots(ocs_closed) >= pTradedOrder->OrderLots(ocs_total))
			DelTradedOrder(orderid);
	}
	else if(orderid > 0)
	{
		m_OrderRefMap[orderref] = 0;
	}

	// 以下为了防止成交回调跟报单回报的回调顺序不同而设置
	CSubmitOrder * pSubmitOrder = FindWaitingOrder(orderref);

	if (pSubmitOrder)
	{
		pSubmitOrder->AddTradedLots(volume);

		if (pSubmitOrder->Status() == os_alltraded)
			DelWaitingOrder(orderref);
	}
}

CTradedOrder * IStrategy::FindTradedOrder( int orderref )
{
	CTradedOrder * pTradedOrder = NULL;
	vector <CTradedOrder * >::iterator it = m_TradedOrderLst.begin();

	while(it != m_TradedOrderLst.end())
	{
		pTradedOrder = *it;

		if (pTradedOrder->OrderID() == orderref)
			return pTradedOrder;
		it ++;
	}
	return NULL;
}

bool IStrategy::DelTradedOrder( int orderref )
{
	CTradedOrder * pTradedOrder = NULL;
	vector <CTradedOrder * >::iterator it = m_TradedOrderLst.begin();

	while(it != m_TradedOrderLst.end())
	{
		pTradedOrder = *it;

		if (pTradedOrder->OrderID() == orderref)
		{
			delete pTradedOrder;
			it = m_TradedOrderLst.erase(it);
			return true;
		}
		it ++;
	}
	return false;
}

void IStrategy::OnOrderDelete( int orderref, int param )
{
	DelWaitingOrder(orderref);
}

void IStrategy::SetTradeTime( vector<TradeTime *>& arrLimitTimes, string strTime )
{
	int size = strTime.size();
	if (size <= 0) 
		return;

	char * strSrc = new char[size+1];
	//strcpy(strSrc, size+1, strTime.c_str());
	strncpy(strSrc, strTime.c_str(), size + 1);

	char *next_token = NULL;            //保存缓冲块中下一个将被读取的单词的位置 
	char *strToken = strtok_r(strSrc, ";", &next_token);

	while( strToken != NULL )
	{
		int sh = 0, sm = 0, ss = 0, eh = 0, em = 0, es = 0;
		//sscanf_s(strToken,"%d:%d:%d-%d:%d:%d", &sh, &sm, &ss, &eh, &em, &es);
		sscanf(strToken, "%d:%d:%d-%d:%d:%d", &sh, &sm, &ss, &eh, &em, &es);

		TradeTime * ptime = new TradeTime;
		ptime->StartTime = sh * 3600 + sm * 60 + ss;
		ptime->EndTime = eh * 3600 + em * 60 + es;
		arrLimitTimes.push_back(ptime);

		strToken = strtok_r(NULL, ";", &next_token);
	}

	delete[] strSrc;
}

bool IStrategy::CheckInTradeTime()
{
	if (!m_pInstrument) return false;

	time_t nowtime = m_pInstrument->GetTickDataTime();
	int h = TimeHour(nowtime);
	int m = TimeMinute(nowtime);
	int s = TimeSecond(nowtime);
	int now = h * 3600 + m * 60 + s;

	for (unsigned int i = 0; i < m_TradeTimes.size(); i++)
	{
		TradeTime * ptime = m_TradeTimes[i];
		if (now >= ptime->StartTime && now < ptime->EndTime)
			return true;
	}
	return false;
}

bool IStrategy::CheckInOpenTime()
{
	if (!m_pInstrument) return false;

	time_t nowtime = m_pInstrument->GetTickDataTime();
	int h = TimeHour(nowtime);
	int m = TimeMinute(nowtime);
	int s = TimeSecond(nowtime);
	int now = h * 3600 + m * 60 + s;

	for (unsigned int i = 0; i < m_OpenTimes.size(); i++)
	{
		TradeTime * ptime = m_OpenTimes[i];
		if (now >= ptime->StartTime && now < ptime->EndTime)
			return true;
	}
	return false;
}

void IStrategy::DeleteOrder( int OrderType )
{
	int i = 0, size = 0;
	// 撤销OrderType类型挂单
	size = m_WaitingOrderLst.size();
	if (size > 0)
	{
		for (i = size - 1; i >= 0; i--)
		{
			CSubmitOrder * pSubmitOrder = m_WaitingOrderLst[i];
			if (pSubmitOrder && (pSubmitOrder->OrderType() & OrderType))
			{
				if (pSubmitOrder->Status() == os_localorder)
					DelWaitingOrder(pSubmitOrder);
				else if (pSubmitOrder->CanDelete())
					OrderDelete(pSubmitOrder, this, 0);
			}
		}
	}
}

void IStrategy::MergeTradedOrder()
{
	int size = m_TradedOrderLst.size();
	if (size < 2)
		return;

	CTradedOrder * pFatherOrder = m_TradedOrderLst[0];

	for (int i = size - 1; i >= 1; i --)
	{
		CTradedOrder * pSonOrder = m_TradedOrderLst[i];

		if (pFatherOrder->OrderSymbol() == pSonOrder->OrderSymbol() &&
			pFatherOrder->OrderType() == pSonOrder->OrderType())
		{
			int totalvol = pSonOrder->OrderLots(ocs_total);
			int canclosevol = pSonOrder->OrderLots(ocs_waitforclose);
			
			if (totalvol == canclosevol)
			{
				pFatherOrder->ChgOrderLots(ocs_total, totalvol);
				pFatherOrder->ChgOrderLots(ocs_waitforclose, totalvol);
				DelTradedOrder(pSonOrder->OrderID());
			}
		}
	}
}

bool IStrategy::AcceptOrderChg( CThostFtdcOrderField * pFtdcOrder )
{
#ifdef TEST
	char logmsg[300];
	snprintf(logmsg, sizeof(logmsg), ",ExternalOrder,%d,%.3f,%d,%d,%c,%c,%s", 
		pFtdcOrder->BrokerOrderSeq, pFtdcOrder->LimitPrice, pFtdcOrder->VolumeTotal, GetLocalStatus(pFtdcOrder->OrderStatus),
		pFtdcOrder->CombOffsetFlag[0], pFtdcOrder->Direction, pFtdcOrder->StatusMsg);
	_log(logmsg, m_StrategyID);
#endif
	return false;
}

void IStrategy::AfterOrderClose( CTradedOrder * pTradedOrder, int vol )
{
	if (!pTradedOrder) return;

	CTradedOrder * pHstOrder = new CTradedOrder(pTradedOrder->OrderSymbol(),pTradedOrder->OrderType(),
		pTradedOrder->OrderOpenPrice(),vol);

	pHstOrder->CopyATradedOrder(pTradedOrder);
	
	m_HstOrderLst.push_back(pHstOrder);

	// 计算盈亏
	double openprice = pTradedOrder->OrderOpenPrice();
	double closeprice = pTradedOrder->OrderClosePrice();
	double profit = 0;

	switch (pTradedOrder->OrderType())
	{
	case OP_BUY:
		profit = closeprice - openprice;
		break;
	case OP_SELL:
		profit = openprice - closeprice;
		break;
	default:
		break;
	}

	CInstrumentData * pInstrument = G_pDataCenter->GetInstrument(pTradedOrder->OrderSymbol());
	int valuemult = pInstrument->m_valueperstep; 	

	m_totalprofit += (profit * valuemult - m_tax) * vol;

	if (m_totalprofit > m_maxprofit)
		m_maxprofit = m_totalprofit;

	m_needsaveprofit = true;
}

void IStrategy::BackTest_OnOrderDelete( CSubmitOrder * pSubmitOrder )
{
	if (!pSubmitOrder) return;

	int waitorderid = pSubmitOrder->OrderID();
	// 回测不需要考虑平仓平不掉的情况
	/*TRADE_TYPE ordertype = pSubmitOrder->OrderType();
	if ( ordertype == OP_CloseBuy ||  ordertype == OP_CloseSell)
	{
		int tradedorderid = m_OrderRefMap[waitorderid];
		int vol = pSubmitOrder->OrderLots();

		CTradedOrder * pTradeOrder = FindTradedOrder(tradedorderid);
		if (pTradeOrder)
		{
			pTradeOrder->ChgOrderLots(ocs_waitforclose, vol);
			pTradeOrder->ChgOrderLots(ocs_closing, -vol);
		}
	}*/
	DelWaitingOrder(waitorderid);
}

void IStrategy::BackTest_OnOrderClose(int tradedid, double price)
{
	CTradedOrder * pTradedOrder = FindTradedOrder(tradedid);
	if (pTradedOrder)
	{
		pTradedOrder->SetCloseTime(0, m_pInstrument->GetTickNum());
		pTradedOrder->SetClosePrice(price);

		AfterOrderClose(pTradedOrder, pTradedOrder->OrderLots(ocs_total));
		DelTradedOrder(tradedid);
	}
}

void IStrategy::BackTest_OnOrderOpen( string symbol, TRADE_TYPE cmd, double price, int volume )
{
	CTradedOrder * pTradedOrder = new CTradedOrder(symbol, cmd, price, volume);

	pTradedOrder->SetOpenTime(0, m_pInstrument->GetTickNum());
	pTradedOrder->m_Comment = m_StrategyDesc;

	pTradedOrder->ChgOrderLots(ocs_waitforclose, volume);
	pTradedOrder->m_OrderID = g_OrderRef ++;
	m_TradedOrderLst.push_back(pTradedOrder);		
	AfterOrderOpen(pTradedOrder);
}

bool IStrategy::Init( CIniFile* pFlie, string KeyID )
{
	if (pFlie)
	{
		string instr = pFlie->GetValue(KeyID, "instrument");
		m_pInstrument = G_pDataCenter->GetInstrument(instr);

		m_configKey = KeyID;

		// 当前利润
		m_totalprofit = 0;
		// 最大利润
		m_maxprofit = 0;
		if (!G_pDataCenter->IsNewDay())
		{
			m_totalprofit = pFlie->GetValueF(KeyID, "totalprofit", 0);
			m_maxprofit = pFlie->GetValueF(KeyID, "maxprofit", 0);
		}
		m_IsStopped = (pFlie->GetValueI(KeyID, "isstopped", 0) != 0);
		// 每手的交易费用
		m_tax = pFlie->GetValueF(KeyID, "tax", 3.3);
		// 最大撤单次数
		m_limitdelnum = pFlie->GetValueI(KeyID, "limitdelnum", 300);
		// 发出的报单不成交撤单的时间间隔
		m_waitticks = pFlie->GetValueI(KeyID, "waitticks", 1);

		string strTradeTimes = pFlie->GetValue(KeyID, "tradetime");
		SetTradeTime(m_TradeTimes, strTradeTimes);

		string strOpenTimes = pFlie->GetValue(KeyID, "opentime");
		SetTradeTime(m_OpenTimes, strOpenTimes);

		cout << endl;
		cout << m_StrategyNum << ".Initi Strategy:<" << m_StrategyDesc << ">"<< endl;
		cout << "Primary Trade instrument:" << instr << endl;
		cout << "LimitCancelTimes(limitdelnum):" << m_limitdelnum << "TaxByLots(tax):" << m_tax << endl;
		cout << "MaxProfit:" << m_maxprofit << "当前利润:" << m_totalprofit << endl;
		cout << "TradeTimes:" << strTradeTimes << endl;
		if (strOpenTimes != "")
			cout << "OpenTimes:" << strOpenTimes << endl;
		if (m_IsStopped)
			cout << "Strategy Status:STOP......" << strOpenTimes << endl;
		cout << "Time interval for Cancel of open order(waitticks):" << m_waitticks << endl;
		return true;
	}

	return false;
}

void IStrategy::CheckTradedOrders()
{
	if (m_TradedOrderLst.size() == 0) return;

	for(unsigned int i = 0; i < m_TradedOrderLst.size(); i ++) 
	{
		CTradedOrder * pTradedOrder = m_TradedOrderLst[i];

		double closeprice = GetClosePrice(pTradedOrder);

		if ( closeprice > 0 && pTradedOrder && pTradedOrder->CanClose())
		{
			switch(pTradedOrder->OrderType())
			{
			case OP_BUY:
				OrderClose(pTradedOrder->OrderSymbol(), OP_CloseBuy, closeprice, 
					pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
				break;
			case OP_SELL:
				OrderClose(pTradedOrder->OrderSymbol(), OP_CloseSell, closeprice, 
					pTradedOrder->OrderLots(ocs_waitforclose), this, pTradedOrder->OrderID());
				break;
			default:
				break;
			}
		}				
	}
}

void IStrategy::CheckWaitingOders()
{
	if (m_WaitingOrderLst.size() == 0) return;

	for(unsigned int i = 0; i < m_WaitingOrderLst.size(); i++)
	{
		CSubmitOrder * pSubmitOrder = m_WaitingOrderLst[i];
		if (pSubmitOrder && pSubmitOrder->CanDelete())
		{
			double orderprice = pSubmitOrder->OrderPrice();
			bool needdelete;
			int orderid;
			switch(pSubmitOrder->OrderType())
			{
			case OP_SELL:
			case OP_BUY:
				if (m_pInstrument->GetTickNum() - pSubmitOrder->m_orderCreateTick >= m_waitticks)
					OrderDelete(pSubmitOrder, this, 1);
				break;
			case OP_CloseSell:
			case OP_CloseBuy:
				needdelete = true;
				orderid = m_OrderRefMap[pSubmitOrder->OrderID()];

				if (orderid > 0)
				{
					CTradedOrder * pTradeOrder = FindTradedOrder(orderid);
					double closeprice = GetClosePrice(pTradeOrder);

					needdelete = !equal(closeprice, orderprice);
				}

				if (needdelete)
					OrderDelete(pSubmitOrder, this, 0);
				break;
			default:
				break;
			}
		}
	}
}

bool IStrategy::IsAllowOpenOrder()
{
	bool ret = (m_WaitingOrderLst.size() == 0) && (m_TradedOrderLst.size() == 0) && !m_openfailed &&
		(m_totalprofit > -m_stoplossline) && (GetOrderDelNum(m_pInstrument->GetSymbol()) < m_limitdelnum);

	return ret;
}


