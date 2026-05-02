#pragma once

#include "../Common.h"
#include "../DataModule.h"
#include "../Indicators.h"
#include "../Order.h"
#include "../IniFile.h"

struct TradeTime 
{ 
	int StartTime;  // 开始时间(一天的分钟数)
	int EndTime;    // 结束时间(一天的分钟数)  
};
//////////////////////////////////////////////////////////////////////////
/// 策略基类 
//////////////////////////////////////////////////////////////////////////
class IStrategy
{
public:
	IStrategy();
	virtual ~IStrategy();

	void Run();
	// 初始化策略，在里面添加指标
	virtual bool Init(CIniFile* pFlie, string KeyID);

	int GetStrategyID(){return m_StrategyID;};
	string GetStrategyDesc(){return m_StrategyDesc;};
	// 指定策略所应用的账户
	void SetAccount(int AccountNo){m_AccountNo = AccountNo;};
	int GetAccountNo(){return m_AccountNo;};
	/*----------------------Manage Orders----------------------------------------*/
	/// 预开仓
	void AddOrder(string symbol, TRADE_TYPE tradetype, double price, int volume, int orderref, OrderStatus status, int param);
	/// 查找报单
	CSubmitOrder * FindWaitingOrder(int orderref);
	/// 删除报单
	bool DelWaitingOrder(int orderref);
	bool DelWaitingOrder(CSubmitOrder *);
	/// 合并持仓
	void MergeTradedOrder();
	/// 查找持仓
	CTradedOrder * FindTradedOrder(int orderref);
	/// 删除持仓
	bool DelTradedOrder(int orderref);
	/// OnRspOrderInsert 返回时调用
	void OnOrderChg(int orderref, OrderStatus status, int ErrID = 0);
	/// OnRtnOrder 返回时调用
	void OnOrderChg(int orderref, CThostFtdcOrderField * pFtdcOrder);
	/// OnRspOrderAction 返回时调用
	void OnOrderChg(int orderref, CThostFtdcInputOrderActionField * pFtdcOrder, int param);
	/// OnRtnTrade 返回时调用
	void OnOrderTraded(int orderref, CThostFtdcTradeField * pTrade);
	//  交易所合约交易状态返回
	virtual void OnRtnInstrumentStatus( CThostFtdcInstrumentStatusField * pInstrumentStatus ){};
	/// 开仓回调 backtest时使用
	void OnOrderOpen(string symbol, TRADE_TYPE TradeType,
		double OpenPrice, double StopLoss, double TakeProfit,
		TThostFtdcVolumeType Volume, int Param = 0);
	/// 平仓回调 backtest时使用
	void OnOrderClose(string symbol, TRADE_TYPE TradeType,
		double ClosePrice, TThostFtdcVolumeType Volume);

	/// 是否接受外部报单(用于处理服务器预埋单，各策略需要重载该函数)
	virtual bool AcceptOrderChg(CThostFtdcOrderField * pFtdcOrder);

	/// 撤单 backtest时使用
	void OnOrderDelete(int orderref, int param);
public:
	/*---------------------------回测相关(Begin)--------------------------*/
	void BackTest_OnOrderDelete(CSubmitOrder * pSubmitOrder);
	void BackTest_OnOrderClose(int tradedid, double price);
	void BackTest_OnOrderOpen(string symbol, TRADE_TYPE cmd, double price, int volume);
	/*---------------------------回测相关(End)----------------------------*/
protected:
	virtual void AfterOrderOpen(CTradedOrder * ){};
	// 开仓失败时回调
	void OnOpenFailed(){m_openfailed = true;};
	bool IsAllowOpenOrder();
	virtual void AfterOrderClose(CTradedOrder * pTradedOrder, int vol);
	virtual void AfterOrderDelete(CSubmitOrder * pSubmitOrder){};
	void SetTradeTime(vector<TradeTime *>& arrLimitTimes, string strTime);
	/// 撤单
	void DeleteOrder(int OrderType);
	void CloseAllOrder();
	void CloseOrder(string symbol, double price, TRADE_TYPE cmd);
	// 检查是否在策略的交易时段内
	bool CheckInTradeTime();
	// 检查是否在策略的开仓时段内
	bool CheckInOpenTime();
	// 取平仓价格
	virtual double GetClosePrice(CTradedOrder * pTradedOrder){return -1;};
	// 处理可平仓的单子
	virtual void CheckTradedOrders();
	// 处理挂单
	virtual void CheckWaitingOders();
protected:
	virtual int Start() = 0;
protected:
	// 检测过的最新的tick
	unsigned int m_lastchecktickidx;
	unsigned int m_lastinittick;
	// 开仓时的tick，即信号发出的tick编号
	int m_opentickidx;
	bool m_openfailed;
	// 发出的报单不成交撤单的时间间隔(Tick数)
	int m_waitticks;
	// 发出的报单不成交撤单的时间间隔(毫秒数)
	unsigned int m_waittimes;
	// 当前交易命令
	TradeCmd m_TradeCmd;
	// 策略总数
	static int m_StrategyNum;
	// 策略编号
	int m_StrategyID;
	// 策略所应用品种
	CInstrumentData * m_pInstrument;
	IKLine * m_pMainLine;

	// 报单列表
	vector <CSubmitOrder * > m_WaitingOrderLst;
	// 成交列表(持仓明细)
	vector <CTradedOrder * > m_TradedOrderLst;
	// 历史成交记录
	vector <CTradedOrder * > m_HstOrderLst;
	map<int, int> m_OrderRefMap;
	
protected:
	// 策略描述
	string m_StrategyDesc;
	// 配置文件中的位置
	string m_configKey;
	// 该策略当前总盈利
	double m_totalprofit;
	// 该策略当日最大盈利
	double m_maxprofit;
	// 停机位(止损线)
	double m_stoplossline;
	// 最大撤单次数
	int m_limitdelnum;
	// 每手交易费用
	double m_tax;
	// 是否停用
	double m_IsStopped;
	// 策略的交易时段
	vector<TradeTime *> m_TradeTimes;
	// 策略的开仓时间段
	vector<TradeTime *> m_OpenTimes;
private:
	int m_waitingnum;
	int m_tradednum;
	int m_AccountNo;

	unsigned int m_lastsaveprofittick;
	bool m_needsaveprofit;
};

// 开仓
extern int OrderSend(string symbol, TRADE_TYPE cmd, double price, int volume, 
	IStrategy* Strategy, int Param, char HedgeFlag = THOST_FTDC_HF_Speculation);
// 平仓
extern int OrderClose( string symbol, TRADE_TYPE cmd, double price, int volume,
	IStrategy* Strategy, int Param, char HedgeFlag = THOST_FTDC_HF_Speculation);
// 撤单
extern int OrderDelete(CSubmitOrder * pOrder, IStrategy* Strategy, int Param);
extern void AddIndicators( IIndicator * pInd );
extern void AddOrderDelNum(string Instrument);
extern int GetOrderDelNum(string Instrument);