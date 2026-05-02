#pragma once

#include "Thread.h"
#include "DataModule.h"
#include "Common.h"
#include "strategy/strategy.h"
#ifdef _MSC_VER
#include "api/trade/win/public/ThostFtdcUserApiStruct.h"
#else
#include "api/trade/linux64/public/ThostFtdcUserApiStruct.h"
#endif
#include "order/traderspi.h"

#include <mutex>
#include <atomic> 
#include <condition_variable>

// Tick数据节点
struct TickDataNode 
{ 
	CThostFtdcDepthMarketDataField *pDepthMarketData;
	bool bodepth;
	TickDataNode * Next;
};

// TradeMsg数据节点
struct TradeMsgNode 
{ 
	void * pBuff;
	int Bufflen;
	int Param;
	TRADE_MSG MsgIdent;
	TradeMsgNode * Next;
};

class CtpTraderSpi;

class CAccount
{
public:
	CAccount(string brokerid, string brokername, string investorid, string password, string server);
	~CAccount();

	CtpTraderSpi* GetTraderSpi(){return m_ptraderspi;};
	void InitApi();
public:
	string m_brokername;
	char m_brokerid[11];
	char m_investorid[13];
	char m_password[41];
	char m_front[100];
private:
	// 交易接口
	CThostFtdcTraderApi* m_ptraderapi;
	// 交易接口回调
	CtpTraderSpi* m_ptraderspi;
	static int m_AccountNum;
	int m_AccountID;
};

class IDataCenter : public Thread
{
public:
	IDataCenter(CMarketDataStore * pDataStore);
	~IDataCenter();

	void AddTickData(CThostFtdcDepthMarketDataField *pDepthMarketData, bool bodepth);
	void AddTradeMsg(TRADE_MSG Ident, void * pData, int iLen, int nParam);

	//合约信息
	void AddInstrumentMsg(CThostFtdcInstrumentField * pInstrument);
	CThostFtdcInstrumentField* GetInstrumentMsg(string symbol);
	void PrintInstrumentMsg();


	// 建立策略和交易的关联
	void AddStrategyOrderMap(IStrategy* Strategy, int orderref);
	virtual void Execute();

	void LoadKLineFromFile(string insname, string filename, PERIOD_TYPE period);
	void LoadTickDataFromFile(string insname, string filename);
	void BackTest();
	void BackTestTickData();
	void SetReadyTrade(bool val){m_BoReadyTrade = val;};
	//
	void AddIndicators(IIndicator * pInd);
	// 
	void AddDelNum(string symbol);
	int GetDelNum(string symbol);
	void SaveDelNum();
	CtpTraderSpi* GetTraderByAccountNo(int AccountNo);
	void InitAccounts();

	CInstrumentData * GetInstrument(string InsName);
	bool IsNewDay(){return m_BoNewDay;};

public:
	/*---------------------------回测相关(Begin)--------------------------*/
	void BackTest_Init();
	void BackTest_LoadTickData(string insname, string filename);
	void BackTest_Run();
public:
	bool m_FirstReqQryInstrument = true;		//是否首次查询合约
protected:
	string m_backtestInstrument;
	vector<TickData *> m_backtestTickData;
	/*---------------------------回测相关(End)----------------------------*/
private:
	// 更新行情数据，处理mdspi回调
	bool UpdateMarketData();
	// 处理交易回调消息
	bool ProcTradeMsg();
	void ProcOrderInsert(CThostFtdcInputOrderField * pMsg, int param);
	void ProcRtnOrder(CThostFtdcOrderField * pMsg);
	void ProcRtnTrade(CThostFtdcTradeField * pMsg);
	void ProcRspOrderAction(CThostFtdcInputOrderActionField * pMsg, int param );
	// 运行策略
	void RunStrategys();
	// 运行指标
	void RunIndicators();
	// 初始化 从文件中读取行情，交易以及经纪商信息
	bool InitSystem();
	bool LoadAccounts();
	// 初始化策略
	void InitStrategys();
	/// 创建策略
	IStrategy * CreateStrategy(int stype);
private:
	void LogMsg(CThostFtdcInputOrderField * pMsg);
	void LogMsg(CThostFtdcOrderField * pMsg);
	void LogMsg(CThostFtdcTradeField * pMsg);
	void LogMsg(CThostFtdcInputOrderActionField * pMsg);
private:
	CMarketDataStore * m_pDataStore;
	bool m_BoReadyTrade;
	bool m_BoNewDay;
	/************************************************************************/
	/* 行情相关                                                             */
	/************************************************************************/
	mutex				m_TickDataMutex;
	TickDataNode * m_FirstNode;				// 行情队列首节点
	TickDataNode * m_LastNode;				// 行情队列末节点
	/************************************************************************/
	/* 交易相关                                                             */
	/************************************************************************/
	mutex				m_TradeMsgMutex;
	TradeMsgNode * m_FirstTradeMsgNode;     // 交易队列首节点
	TradeMsgNode * m_LastTradeMsgNode;      // 交易队列末节点
	/************************************************************************/
	/* 策略相关                                                             */
	/************************************************************************/
	vector<IStrategy *> m_StrategyLibrary;	// 策略库 
	map<const int, IStrategy *> m_Order_StrategyMap;
	/************************************************************************/
	/* 指标相关                                                             */
	/************************************************************************/
	vector<IIndicator *> m_Indicators;	    // 运行中的指标 

	vector<CAccount *> m_Accounts;

	map<string, int > m_DelSymbolNum;       // 撤单次数

	map<string, CThostFtdcInstrumentField*> 	InstrumentMsgMap; 	  // 合约信息	
};

extern IDataCenter* G_pDataCenter;