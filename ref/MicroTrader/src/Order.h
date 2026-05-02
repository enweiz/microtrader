#ifndef __ORDER_H__
#define __ORDER_H__

#include "Common.h"
#ifdef _MSC_VER
#include "api/trade/win/public/ThostFtdcUserApiStruct.h"
#else
#include "api/trade/linux64/public/ThostFtdcUserApiStruct.h"
#endif

class COrder 
{
public :
	COrder(string symbol, TRADE_TYPE OrderTyp);
public :
	string OrderSymbol(){return m_Symbol;};
	string OrderComment(){return m_Comment;};
	int OrderMagicNumber(){return m_MagicNumber;};
	
	int OrderID(){return m_OrderID;};
	TRADE_TYPE OrderType(){ return m_OrderTyp;};
public:
	// 定单编号
	int m_OrderID;
	// 商品名
	string m_Symbol;	
	// 定单类型
	TRADE_TYPE m_OrderTyp;
	
	// 注释，可以存放策略名
	string m_Comment;
	// 注释，可以存放策略编号
	int m_MagicNumber;
};

// 未成交的报单
class CSubmitOrder : public COrder
{
public:
	CSubmitOrder(string symbol,
		TRADE_TYPE OrderTyp,
		TThostFtdcPriceType Price,
		TThostFtdcVolumeType Volume);
	~CSubmitOrder();
	bool CanDelete();
	void SetCtpOrder(CThostFtdcOrderField * pctporder);
	int OrderLots(){return m_Lots;};
	int OrderTradedLots(){return m_TradedLots;};
	double OrderPrice(){return m_SubmitPrice;};
	OrderStatus Status(){return m_Status;};
	time_t OrderTime(){return m_OrderTime;};
	DWORD OrderSendTime(){return m_sendtime;};
	void SetOrderTime(time_t t);
public:
	void SetStatus(OrderStatus st){m_Status = st;};
	void SetDeleteStatus(OrderDeleteStatus sdt){m_deleteStatus = sdt;};
	void SetLots(int vol){m_Lots = vol;};
	void AddTradedLots(int addvol){m_TradedLots += addvol;};
public:
	// 交易所传过来的Order
	CThostFtdcOrderField * m_pCtpOrder;
	// 报单创建的时间
	int m_orderCreateTick;
private:
	/**************************状态变量*************************************/
	// 报单状态
	OrderStatus m_Status;
	// 撤单状态
	OrderDeleteStatus m_deleteStatus;
	// 报单价格
	double m_SubmitPrice;
	// 报单时间(最小单位秒)
	time_t m_OrderTime;
	// 报单时间(最小单位毫秒)
	DWORD m_sendtime;
	int m_Lots;
	// 只在成交回报里增加该值
	int m_TradedLots;
};

// 已成交的持仓单
class CTradedOrder : public COrder
{
public:
	CTradedOrder(string symbol,
		TRADE_TYPE OrderTyp,
		TThostFtdcPriceType Price,
		TThostFtdcVolumeType Volume);

	void CopyATradedOrder(CTradedOrder* pOrder);
	bool CanClose();
	double OrderOpenPrice(){return m_OpenPrice;};
	double OrderClosePrice(){return m_ClosePrice;};
	time_t OrderOpenTime(){return m_OpenTime;};
	time_t OrderCloseTime(){return m_CloseTime;};
	int OrderLots(OrderCloseStatus status);
	void ChgOrderLots(OrderCloseStatus status, int vol);
	int OrderOpenTickNum(){return m_openticknum;};
	int OrderCloseTickNum(){return m_closeticknum;};
	double OrderStopLoss(){return m_StopLoss;}; 
	double OrderTakeProfit(){return m_TakeProfit;};
public:
	void SetOpenPrice(double price){m_OpenPrice = price;};
	void SetClosePrice(double price){m_ClosePrice = price;};
	void SetOpenTime(time_t t, int ticknum);
	void SetCloseTime(time_t t, int ticknum);
	void SetStopLoss(double price){m_StopLoss = price;};
	void SetTakeProfit(double price){m_TakeProfit = price;};
public:
	// 平仓时一次没有平出去
	bool m_isDeleted;
private:
	// 分别表示ocs_waitforclose,ocs_closing,ocs_closed状态下的手数
	int m_Lots[ocs_max];
	// 开仓价格
	double m_OpenPrice;
	// 平仓价格
	double m_ClosePrice;
	// 开仓时间
	time_t m_OpenTime;
	int m_openticknum;
	// 平仓时间
	time_t m_CloseTime;
	int m_closeticknum;
	// 止损价格
	double m_StopLoss;
	// 止盈价格
	double m_TakeProfit;
};

class CPerformance
{
public:
protected:
private:
	// 净利润
	double m_RetainedProfit;
	// 总获利 (所有盈利单子的和)
	double m_TotalProfit;
	// 总亏损 (所有亏损单子的和)
	double m_TotalLoss;
};


#endif