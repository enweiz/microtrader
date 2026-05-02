#ifndef ORDER_TRADERSPI_H_
#define ORDER_TRADERSPI_H_
#pragma once

#ifdef _MSC_VER
#include "../api/trade/win/public/ThostFtdcTraderApi.h"
#else
#include "../api/trade/linux64/public/ThostFtdcTraderApi.h"
#endif
#include "../IDataCenter.h"
#include "../Common.h"

class IDataCenter;
class CAccount;

class CtpTraderSpi : public CThostFtdcTraderSpi
{
public:
	CtpTraderSpi(CThostFtdcTraderApi* api, IDataCenter* pDC, CAccount* pAccount) :pUserApi(api), m_pDataCenter(pDC), m_pAccount(pAccount) {};

	///当客户端与交易后台建立起通信连接时（还未登录前），该方法被调用。
	virtual void OnFrontConnected();

	///客户端认证响应
	virtual void OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///登录请求响应
	virtual void OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///投资者结算结果确认响应
	virtual void OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///请求查询结算信息确认响应
	virtual void OnRspQrySettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///请求查询合约响应
	virtual void OnRspQryInstrument(CThostFtdcInstrumentField *pInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///请求查询资金账户响应
	virtual void OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///请求查询投资者持仓响应
	virtual void OnRspQryInvestorPosition(CThostFtdcInvestorPositionField *pInvestorPosition, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);


	virtual void OnRspQryInvestorPositionDetail(CThostFtdcInvestorPositionDetailField *pInvestorPositionDetail, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///报单录入请求响应
	virtual void OnRspOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///报单操作请求响应
	virtual void OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///错误应答
	virtual void OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	///当客户端与交易后台通信连接断开时，该方法被调用。当发生这个情况后，API会自动重新连接，客户端可不做处理。
	virtual void OnFrontDisconnected(int nReason);

	///心跳超时警告。当长时间未收到报文时，该方法被调用。
	virtual void OnHeartBeatWarning(int nTimeLapse);

	///报单通知
	virtual void OnRtnOrder(CThostFtdcOrderField *pOrder);

	///成交通知
	virtual void OnRtnTrade(CThostFtdcTradeField *pTrade);

	///合约交易状态通知
	virtual void OnRtnInstrumentStatus(CThostFtdcInstrumentStatusField *pInstrumentStatus);
public:
	///用户登录请求
	void ReqUserLogin(TThostFtdcBrokerIDType appId, TThostFtdcUserIDType userId, TThostFtdcPasswordType	passwd);
	///投资者结算结果确认
	void ReqSettlementInfoConfirm();
	///请求查询结算信息确认
	void ReqQrySettlementInfoConfirm();

	///请求查询合约
	void ReqQryInstrument(TThostFtdcInstrumentIDType instId);
	void ReqQryInstrument();
	///请求查询投资者持仓明细
	void ReqQryInvestorPositionDetail(TThostFtdcInstrumentIDType instId);

	///请求查询资金账户
	void ReqQryTradingAccount();
	///请求查询投资者持仓
	void ReqQryInvestorPosition(TThostFtdcInstrumentIDType instId);
	/// 报单录入请求 dir->Buy:'0',Sell:'1' OP->Open:'0',Close:'1',CloseToday:'3'
	int ReqOrderInsert(string symbol, TThostFtdcDirectionType dir, char OP, double price, TThostFtdcVolumeType vol, char HedgeFlag);
	///报单操作请求
	int ReqOrderAction(int orderref, char * pExchageId, char * pOrdersysId);
	int ReqOrderAction3(int orderref, string InstrumentID, string ExchageID);

	// 是否收到成功的响应
	bool IsErrorRspInfo(CThostFtdcRspInfoField *pRspInfo);
	bool IsReady() { return m_BoReadyTrade; };
	int ReqAuthenticateT();
private:
	CThostFtdcTraderApi* pUserApi;
	IDataCenter * m_pDataCenter;
	CAccount* m_pAccount;
	bool m_BoReadyTrade;
	int  m_frontId;				// 前置编号
	int  m_sessionId;			// 会话编号
};

extern CtpTraderSpi* g_TradeSpi;

#endif