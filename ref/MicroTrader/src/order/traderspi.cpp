#include "traderspi.h"


#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

vector<CThostFtdcOrderField*> orderList;
vector<CThostFtdcTradeField*> tradeList;
//认证函数
int CtpTraderSpi::ReqAuthenticateT()
{
	CThostFtdcReqAuthenticateField req;
	memset(&req, 0, sizeof(req));

	strncpy(req.BrokerID, "66666", sizeof(req.BrokerID));
	strncpy(req.UserID, "00014722", sizeof(req.UserID));
	strncpy(req.AuthCode, "FCSWMKBDD67ROL4N", sizeof(req.AuthCode));
	strncpy(req.UserProductInfo, "Mars", sizeof(req.UserProductInfo));

	cerr << "ReqAuthenticate:" << endl;
	cerr << "BrokerID:" << req.BrokerID << endl;
	cerr << "UserID:" << req.UserID << endl;
	cerr << "AuthCode:" << req.AuthCode << endl;
	cerr << "UserProductInfo:" << req.UserProductInfo << endl;

	int ret = pUserApi->ReqAuthenticate(&req, ++g_RequestId);
	cerr << "Trade-->| Send Authenticate" << ((ret == 0) ? "Success..." : "Failed...") << endl;
	return ret;
}

void CtpTraderSpi::OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pRspAuthenticateField)
		ReqUserLogin(m_pAccount->m_brokerid, m_pAccount->m_investorid, m_pAccount->m_password);
	else
		cerr << "Trade-->| Authenticate Failed!" << endl;

}

void CtpTraderSpi::OnFrontConnected()
{
	bool Authenticate = true;
	if (Authenticate)
		ReqUserLogin(m_pAccount->m_brokerid, m_pAccount->m_investorid, m_pAccount->m_password);
	else
		ReqAuthenticateT();
}

void CtpTraderSpi::ReqUserLogin(TThostFtdcBrokerIDType vAppId, TThostFtdcUserIDType	vUserId, TThostFtdcPasswordType vPasswd)
{
	CThostFtdcReqUserLoginField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.BrokerID, vAppId);
	strcpy(req.UserID, vUserId);
	strcpy(req.Password, vPasswd);

	pUserApi->ReqUserLogin(&req, ++g_RequestId);
}

void CtpTraderSpi::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pRspUserLogin)
	{
		// 保存会话参数	
		m_frontId = pRspUserLogin->FrontID;
		m_sessionId = pRspUserLogin->SessionID;

		char LoginMsg[300];
		snprintf(LoginMsg, sizeof(LoginMsg), "%s[%s]Login Success...", m_pAccount->m_brokername.c_str(), m_pAccount->m_investorid);
		_log(LoginMsg, 0, true);

		strcpy(g_TradingDay, pRspUserLogin->TradingDay);

		// 登陆成功以后查询结算确认单
		if (bIsLast)
			ReqQrySettlementInfoConfirm();
	}
}

void CtpTraderSpi::ReqQrySettlementInfoConfirm()
{
	CThostFtdcQrySettlementInfoConfirmField req;
	memset(&req, 0, sizeof(req));

	strcpy(req.BrokerID, m_pAccount->m_brokerid);
	strcpy(req.InvestorID, m_pAccount->m_investorid);

	pUserApi->ReqQrySettlementInfoConfirm(&req, ++g_RequestId);
}

void CtpTraderSpi::OnRspQrySettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (bIsLast && !IsErrorRspInfo(pRspInfo))
	{
		if (pSettlementInfoConfirm)
		{
			cerr << "[" << m_pAccount->m_investorid << "]SettlementInfoConfirmed...|QrySettlementInfoConfirm..." << endl;
			// m_pDataCenter->SetReadyTrade(true);
			// m_BoReadyTrade = true;
			cout << endl;

			Sleep(3000);
			ReqQryInstrument();
		}
		else
		{
			// 结算单未确认时去确认结算单
			ReqSettlementInfoConfirm();
		}
	}
}

void CtpTraderSpi::ReqSettlementInfoConfirm()
{
	CThostFtdcSettlementInfoConfirmField req;
	memset(&req, 0, sizeof(req));

	strcpy(req.BrokerID, m_pAccount->m_brokerid);
	strcpy(req.InvestorID, m_pAccount->m_investorid);

	pUserApi->ReqSettlementInfoConfirm(&req, ++g_RequestId);
}

void CtpTraderSpi::OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField  *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (bIsLast && !IsErrorRspInfo(pRspInfo) && pSettlementInfoConfirm)
	{
		cerr << "[" << m_pAccount->m_investorid << "]SettlementInfoConfirmed OK...|QrySettlementInfoConfirm..." << endl;
		// m_pDataCenter->SetReadyTrade(true);
		// m_BoReadyTrade = true;

		Sleep(3000);
		ReqQryInstrument();
	}
}

void CtpTraderSpi::ReqQryInstrument(TThostFtdcInstrumentIDType instId)
{
	CThostFtdcQryInstrumentField req;
	memset(&req, 0, sizeof(req));

	strcpy(req.InstrumentID, instId);//为空表示查询所有合约

	int ret = pUserApi->ReqQryInstrument(&req, ++g_RequestId);
	cerr << "TD-->| Send ReqQryInstrument..." << ((ret == 0) ? "Success" : "Faild") << endl;
}
void CtpTraderSpi::ReqQryInstrument()
{
	CThostFtdcQryInstrumentField req;
	memset(&req, 0, sizeof(req));

	int ret = pUserApi->ReqQryInstrument(&req, ++g_RequestId);
	cerr << "TD-->| Send ReqQryAllInstrument..." << ((ret == 0) ? "Success" : "Faild") << endl;
}

void CtpTraderSpi::OnRspQryInstrument(CThostFtdcInstrumentField *pInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pInstrument)
	{
		if (m_pDataCenter->m_FirstReqQryInstrument)
		{
			m_pDataCenter->AddInstrumentMsg(pInstrument);
		}

	}

	if (bIsLast)
	{
		m_pDataCenter->m_FirstReqQryInstrument = false;
		m_pDataCenter->SetReadyTrade(true);
		m_BoReadyTrade = true;
	}





}

void CtpTraderSpi::ReqQryTradingAccount()
{
	CThostFtdcQryTradingAccountField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.BrokerID, m_pAccount->m_brokerid);
	strcpy(req.InvestorID, m_pAccount->m_investorid);
	int ret = pUserApi->ReqQryTradingAccount(&req, ++g_RequestId);
	cerr << " TD--> | Send QryTradingAccount..." << ((ret == 0) ? "Success" : "Faild") << endl;
}

void CtpTraderSpi::OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pTradingAccount)
	{
		cerr << " 响应 | 权益:" << pTradingAccount->Balance
			<< " 可用:" << pTradingAccount->Available
			<< " 保证金:" << pTradingAccount->CurrMargin
			<< " 平仓盈亏:" << pTradingAccount->CloseProfit
			<< " 持仓盈亏" << pTradingAccount->PositionProfit
			<< " 手续费:" << pTradingAccount->Commission
			<< " 冻结保证金:" << pTradingAccount->FrozenMargin
			//<<" 冻结手续费:"<<pTradingAccount->FrozenCommission 
			<< endl;
	}
}

void CtpTraderSpi::ReqQryInvestorPosition(TThostFtdcInstrumentIDType instId)
{
	CThostFtdcQryInvestorPositionField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.BrokerID, m_pAccount->m_brokerid);
	strcpy(req.InvestorID, m_pAccount->m_investorid);
	strcpy(req.InstrumentID, instId);
	int ret = pUserApi->ReqQryInvestorPosition(&req, ++g_RequestId);
	cerr << " TD--> | Send QryInvestorPosition..." << ((ret == 0) ? "Success" : "Faild") << endl;
}

void CtpTraderSpi::OnRspQryInvestorPosition(CThostFtdcInvestorPositionField *pInvestorPosition, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pInvestorPosition) {/*
														 cerr<<" 响应 | 合约:"<<pInvestorPosition->InstrumentID
														 <<" 方向:"<<MapDirection(pInvestorPosition->PosiDirection-2,false)
														 <<" 总持仓:"<<pInvestorPosition->Position
														 <<" 昨仓:"<<pInvestorPosition->YdPosition
														 <<" 今仓:"<<pInvestorPosition->TodayPosition
														 <<" 持仓盈亏:"<<pInvestorPosition->PositionProfit
														 <<" 保证金:"<<pInvestorPosition->UseMargin<<endl;*/
	}
	//if(bIsLast) SetEvent(g_hEvent);	
}

int CtpTraderSpi::ReqOrderInsert(string symbol, TThostFtdcDirectionType dir, char OP, double price, TThostFtdcVolumeType vol, char HedgeFlag)
{
	CThostFtdcInputOrderField req;
	memset(&req, 0, sizeof(req));

	strncpy(req.BrokerID, m_pAccount->m_brokerid, sizeof(TThostFtdcBrokerIDType));              // 经纪商代码
	strncpy(req.InvestorID, m_pAccount->m_investorid, sizeof(TThostFtdcInvestorIDType));        // 投资者代码	
	strncpy(req.InstrumentID, symbol.c_str(), sizeof(TThostFtdcInstrumentIDType));  // 合约代码	

	char orderRef[100] = { 0 };
	sprintf(orderRef, "%d", ++g_OrderRef);
	strncpy(req.OrderRef, orderRef, sizeof(TThostFtdcOrderRefType));                // 报单引用

																					// 价格
	req.LimitPrice = price;
	if (req.LimitPrice <= 0)
	{
		// 价格类型=市价
		req.OrderPriceType = THOST_FTDC_OPT_AnyPrice;
		// 有效期类型:立即完成，否则撤销
		req.TimeCondition = THOST_FTDC_TC_IOC;
	}
	else
	{
		//价格类型=限价
		req.OrderPriceType = THOST_FTDC_OPT_LimitPrice;
		//有效期类型:当日有效
		req.TimeCondition = THOST_FTDC_TC_GFD;
	}
	// 买卖方向
	req.Direction = dir;
	// 组合开平标志:开仓
	req.CombOffsetFlag[0] = OP;
	// 组合投机套保标志:投机
	req.CombHedgeFlag[0] = HedgeFlag;
	// 数量
	req.VolumeTotalOriginal = vol;
	// 成交量类型:任何数量
	req.VolumeCondition = THOST_FTDC_VC_AV;
	// 最小成交量:1
	req.MinVolume = 1;
	// 触发条件:立即
	req.ContingentCondition = THOST_FTDC_CC_Immediately;

	// 设置条件价格
	//if (ConditionType != THOST_FTDC_CC_Immediately)
	//	req.StopPrice = price;

	// 强平原因:非强平
	req.ForceCloseReason = THOST_FTDC_FCC_NotForceClose;
	// 自动挂起标志:否
	req.IsAutoSuspend = 0;
	// 用户强评标志:否
	req.UserForceClose = 0;

	int ret = pUserApi->ReqOrderInsert(&req, ++g_RequestId);
	if (ret == 0)
		return g_OrderRef;
	else
		return -1;
	//return g_OrderRef;
}

void CtpTraderSpi::OnRspOrderInsert(CThostFtdcInputOrderField * pInputOrder, CThostFtdcRspInfoField * pRspInfo, int nRequestID, bool bIsLast)
{
	if (m_pDataCenter && pInputOrder)
	{
		IsErrorRspInfo(pRspInfo);
		m_pDataCenter->AddTradeMsg(TM_OnRspOrderInsert, pInputOrder, sizeof(CThostFtdcInputOrderField), pRspInfo->ErrorID);
	}
}

void CtpTraderSpi::OnRtnOrder(CThostFtdcOrderField * pOrder)
{
	if (m_pDataCenter)
		m_pDataCenter->AddTradeMsg(TM_OnRtnOrder, pOrder, sizeof(CThostFtdcOrderField), 0);
}

void CtpTraderSpi::OnRtnTrade(CThostFtdcTradeField *pTrade)
{
	if (m_pDataCenter)
		m_pDataCenter->AddTradeMsg(TM_OnRtnTrade, pTrade, sizeof(CThostFtdcTradeField), 0);
}

int CtpTraderSpi::ReqOrderAction(int orderref, char * pExchageId, char * pOrdersysId)
{
	CThostFtdcInputOrderActionField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.BrokerID, m_pAccount->m_brokerid);              // 经纪公司代码	
	strcpy(req.InvestorID, m_pAccount->m_investorid);          // 投资者代码
	req.OrderActionRef = ++g_OrderRef;

	char strorderref[13] = { 0 };
	sprintf(strorderref, "%d", orderref);
	strncpy(req.OrderRef, strorderref, sizeof(TThostFtdcOrderRefType));                // 报单引用	
	req.FrontID = m_frontId;                       // 前置编号	
	req.SessionID = m_sessionId;                   // 会话编号

	strncpy(req.ExchangeID, pExchageId, sizeof(TThostFtdcExchangeIDType));
	strncpy(req.OrderSysID, pOrdersysId, sizeof(TThostFtdcOrderSysIDType));
	req.ActionFlag = THOST_FTDC_AF_Delete;		   // 操作标志 

	int ret = pUserApi->ReqOrderAction(&req, ++g_RequestId);

	if (ret == 0)
		return g_OrderRef;
	else
		return -1;
}

int CtpTraderSpi::ReqOrderAction3(int orderref, string InstrumentID, string ExchageID)
{
	////第二种方法，使用FrontID+SessionID+OrderRef撤单
	//CThostFtdcInputOrderActionField a = { 0 };
	//strcpy_s(a.BrokerID, "9999");
	//strcpy_s(a.InvestorID, "1000001");
	//strcpy_s(a.UserID, "1000001");
	//a.FrontID = 1;   //对应要撤报单的FrontID
	//a.SessionID = -788541;   //对应要撤报单的sessionid
	//strcpy_s(a.OrderRef, "        3");   //对应要撤报单的OrderRef
	//strcpy_s(a.ExchangeID, "SHFE");
	//strcpy_s(a.InstrumentID, "rb1809");

	//ActionFlag = THOST_FTDC_AF_Delete;
	//m_pUserApi->ReqOrderAction(&a, nRequestID++);

	CThostFtdcInputOrderActionField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.BrokerID, m_pAccount->m_brokerid);
	strcpy(req.InvestorID, m_pAccount->m_investorid);
	req.OrderActionRef = ++g_OrderRef;
	char strorderref[13] = { 0 };
	sprintf(strorderref, "%d", orderref);
	strncpy(req.OrderRef, strorderref, sizeof(TThostFtdcOrderRefType));
	req.FrontID = m_frontId;
	req.SessionID = m_sessionId;

	//const char *p1 = ExchageID.c_str();
	const char *p2 = InstrumentID.c_str();
	//strcpy_s(req.ExchangeID, sizeof(TThostFtdcExchangeIDType), p1);
	strncpy(req.InstrumentID, p2, sizeof(TThostFtdcInstrumentIDType));
	req.ActionFlag = THOST_FTDC_AF_Delete;

	int ret = pUserApi->ReqOrderAction(&req, ++g_RequestId);

	if (ret == 0)
		return g_OrderRef;
	else
		return -1;
}

void CtpTraderSpi::OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (m_pDataCenter && pInputOrderAction)
	{
		IsErrorRspInfo(pRspInfo);
		m_pDataCenter->AddTradeMsg(TM_OnRspOrderAction, pInputOrderAction, sizeof(CThostFtdcInputOrderActionField), pRspInfo->ErrorID);
	}
}

void CtpTraderSpi::OnFrontDisconnected(int nReason)
{
	cerr << "TD<--| DisConnected,ErrCode = " << nReason << endl;
	m_pDataCenter->SetReadyTrade(false);
}

void CtpTraderSpi::OnHeartBeatWarning(int nTimeLapse)
{
	cerr << "TD<--| HeartBeat(TimeOut)Warning,TimerLapse = " << nTimeLapse << endl;
}

void CtpTraderSpi::OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	IsErrorRspInfo(pRspInfo);
}

bool CtpTraderSpi::IsErrorRspInfo(CThostFtdcRspInfoField *pRspInfo)
{
	// 如果ErrorID != 0, 说明收到了错误的响应
	bool ret = ((pRspInfo) && (pRspInfo->ErrorID != 0));

	if (ret)
	{
		char logmsg[200];
		snprintf(logmsg, sizeof(logmsg), "TD<--|ErrorCode:%d ErrorMsg:%s ", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
		_log(logmsg, 0, true);
	}
	return ret;
}

void CtpTraderSpi::ReqQryInvestorPositionDetail(TThostFtdcInstrumentIDType instId)
{
	CThostFtdcQryInvestorPositionDetailField req;
	memset(&req, 0, sizeof(req));
	strcpy(req.InstrumentID, instId);//为空表示查询所有合约
	int ret = pUserApi->ReqQryInvestorPositionDetail(&req, ++g_RequestId);
	cerr << "TD<--| SendReqQryInvestorPositionDetail..." << ((ret == 0) ? "Success" : "Faild") << endl;
}

void CtpTraderSpi::OnRspQryInvestorPositionDetail(CThostFtdcInvestorPositionDetailField *pInvestorPositionDetail, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	//if( !IsErrorRspInfo(pRspInfo) &&  pInvestorPositionDetail );/*{
	//	cerr << " 响应 | 合约:" << pInvestorPositionDetail->InstrumentID
	//		 << " 成交编号:"    << pInvestorPositionDetail->TradeID
	//		 << " 方向:"		<< MapDirection(pInvestorPositionDetail->Direction,false)
	//		 << " 数量:"		<< pInvestorPositionDetail->Volume
	//		 << " 开仓价:"		<< pInvestorPositionDetail->OpenPrice 
	//		 << endl;
	//}*/
}

void CtpTraderSpi::OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField *pInstrumentStatus)
{
	char statusmsg[300];
	snprintf(statusmsg, sizeof(statusmsg), "[%s-%s]Status:%c", pInstrumentStatus->ExchangeID, pInstrumentStatus->InstrumentID, pInstrumentStatus->InstrumentStatus);
	_log(statusmsg);
}
