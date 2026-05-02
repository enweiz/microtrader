#include "mdspi.h"
#include <iostream>
#include <vector>

using namespace std;
#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

int Num = 0;

void CtpMdSpi::OnRspError(CThostFtdcRspInfoField *pRspInfo,
		int nRequestID, bool bIsLast)
{
	IsErrorRspInfo(pRspInfo);
}

void CtpMdSpi::OnFrontDisconnected(int nReason)
{
	cerr << "MD<--| Disconnected..." << " ErrCode =" << nReason << endl;
}
		
void CtpMdSpi::OnHeartBeatWarning(int nTimeLapse)
{
	cerr << "MD<--| HeartBeat(TimeOut)Warning..." << " TimerLapse = " << nTimeLapse << endl;
}

void CtpMdSpi::OnFrontConnected()
{
	//cerr << "行情<--| 连接前置机成功..."<<endl;
	ReqUserLogin(g_mdBrokerID, g_mdInvestorID, g_mdPassWord);
}

void CtpMdSpi::ReqUserLogin(TThostFtdcBrokerIDType	appId,
	        TThostFtdcUserIDType	userId,	TThostFtdcPasswordType	passwd)
{
	CThostFtdcReqUserLoginField req;
	memset(&req, 0, sizeof(req));

	strcpy(req.BrokerID, appId);
	strcpy(req.UserID, userId);
	strcpy(req.Password, passwd);
	
	int ret = pUserApi->ReqUserLogin(&req, ++ g_RequestId);

	cerr << "MD-->| ReqUserLogin" << ((ret == 0) ? "Success..." : "Faild...") << endl;
}

void CtpMdSpi::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin,
		CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (!IsErrorRspInfo(pRspInfo) && pRspUserLogin)
		cerr << "MarketSever Login Success..." << endl;

	if(bIsLast)
	{
		char tmpInstruments[1024] = {0};
		//strcpy_s(tmpInstruments, sizeof(tmpInstruments), g_Instruments);
		strncpy(tmpInstruments, g_Instruments, sizeof(tmpInstruments));
		SubscribeMarketData(tmpInstruments);
	}
}

void CtpMdSpi::SubscribeMarketData(char* instIdList)
{
	vector<char* > list;
	char *token = strtok(instIdList, ",");
	while( token != NULL )
	{
		list.push_back(token); 
		token = strtok(NULL, ",");
	}

	unsigned int len = list.size();
	char** pInstId = new char* [len];  
	for(unsigned int i=0; i<len;i++)  pInstId[i]=list[i]; 
	
	int ret = pUserApi->SubscribeMarketData(pInstId, len);
	
	cerr << "MD-->| Send MarketData subscriptions" << ((ret == 0) ? "Success..." : "Faild...") << endl;
}

void CtpMdSpi::OnRspSubMarketData(
         CThostFtdcSpecificInstrumentField *pSpecificInstrument, 
         CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (pSpecificInstrument)
		cerr << pSpecificInstrument->InstrumentID << "Subscriptions Success..." << endl;
}

void CtpMdSpi::OnRspUnSubMarketData(
             CThostFtdcSpecificInstrumentField *pSpecificInstrument,
             CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
	if (pSpecificInstrument)
		cerr << "MD<--| Cancel" << pSpecificInstrument->InstrumentID << "Subscriptions Success..." << endl;
}

void CtpMdSpi::OnRtnDepthMarketData(
             CThostFtdcDepthMarketDataField *pDepthMarketData)
{
	if (m_pDataCenter)
		m_pDataCenter->AddTickData(pDepthMarketData, false);	
}

bool CtpMdSpi::IsErrorRspInfo(CThostFtdcRspInfoField *pRspInfo)
{	
	bool ret = ((pRspInfo) && (pRspInfo->ErrorID != 0));
	
	if (ret)
		cerr << "MD<--| ErrorMsg:" << pRspInfo->ErrorMsg << endl;

	return ret;
}