#pragma once
//
// Created by qlu on 2019/1/10.
//

#ifndef MAGIC_MATRIX_CTP_EXT_TYPE_CONVERT_H
#define MAGIC_MATRIX_CTP_EXT_TYPE_CONVERT_H

#include <stdio.h>
#include <cstring>
#include "ThostFtdcUserApiStruct.h"
#include "msg.h"
#include "mm_time.h"

using namespace magic_matrix::common;

static inline void to_ctp_comb_offset(TThostFtdcCombOffsetFlagType ctp_offset, const  OrderOpenClose::type &offset)
{
	if (offset == OrderOpenClose::Close)
	{
		ctp_offset[0] = THOST_FTDC_OF_Close;
	}
	else if (offset == OrderOpenClose::Open)
	{
		ctp_offset[0] = THOST_FTDC_OF_Open;
	}
	else if (offset == OrderOpenClose::CloseToday)
	{
		ctp_offset[0] = THOST_FTDC_OF_CloseToday;
	}
	else if (offset == OrderOpenClose::CloseYesterday)
	{
		ctp_offset[0] = THOST_FTDC_OF_CloseYesterday;
	}
}

static inline void from_ctp_comb_offset(const TThostFtdcCombOffsetFlagType ctp_offset, OrderOpenClose::type &offset)
{
	if (ctp_offset[0] == THOST_FTDC_OF_Close)
	{
		offset = OrderOpenClose::Close;
	}
	else if (ctp_offset[0] == THOST_FTDC_OF_Open)
	{
		offset = OrderOpenClose::Open;
	}
	else if (ctp_offset[0] == THOST_FTDC_OF_CloseToday)
	{
		offset = OrderOpenClose::CloseToday;
	}
	else if (ctp_offset[0] == THOST_FTDC_OF_CloseYesterday)
	{
		offset = OrderOpenClose::CloseYesterday;
	}
}

static inline void from_ctp_offset(const TThostFtdcOffsetFlagType ctp_offset, OrderOpenClose::type &offset)
{
	if (ctp_offset == THOST_FTDC_OF_Close)
	{
		offset = OrderOpenClose::Close;
	}
	else if (ctp_offset == THOST_FTDC_OF_Open)
	{
		offset = OrderOpenClose::Open;
	}
	else if (ctp_offset == THOST_FTDC_OF_CloseToday)
	{
		offset = OrderOpenClose::CloseToday;
	}
	else if (ctp_offset == THOST_FTDC_OF_CloseYesterday)
	{
		offset = OrderOpenClose::CloseYesterday;
	}
}

static inline void to_ctp_direction(TThostFtdcDirectionType &ctp_direction, const OrderWay::type &side)
{
	if (side == OrderWay::Buy)
	{
		ctp_direction = THOST_FTDC_D_Buy;
	}
	else if (side == OrderWay::Sell)
	{
		ctp_direction = THOST_FTDC_D_Sell;
	}
}

static inline void from_ctp_direction(const TThostFtdcDirectionType &ctp_direction, OrderWay::type &side)
{
	if (ctp_direction == THOST_FTDC_D_Buy)
	{
		side = OrderWay::Buy;
	}
	else if (ctp_direction == THOST_FTDC_D_Sell)
	{
		side = OrderWay::Sell;
	}
}

static inline void to_ctp_price_type(TThostFtdcOrderPriceTypeType &price_type, TThostFtdcVolumeConditionType &volume_condition, TThostFtdcTimeConditionType &time_condition, const PriceType::type &ori)
{
	if (ori == PriceType::Limit)
	{
		price_type = THOST_FTDC_OPT_LimitPrice;
		volume_condition = THOST_FTDC_VC_AV;
		time_condition = THOST_FTDC_TC_GFD;
	}
	else if (ori == PriceType::Any)
	{
		price_type = THOST_FTDC_OPT_AnyPrice;
		volume_condition = THOST_FTDC_VC_AV;
		time_condition = THOST_FTDC_TC_IOC;
	}
	else if (ori == PriceType::Fak)
	{
		price_type = THOST_FTDC_OPT_LimitPrice;
		volume_condition = THOST_FTDC_VC_AV;
		time_condition = THOST_FTDC_TC_IOC;
	}
	else if (ori == PriceType::Fok)
	{
		price_type = THOST_FTDC_OPT_LimitPrice;
		volume_condition = THOST_FTDC_VC_CV;
		time_condition = THOST_FTDC_TC_IOC;
	}

}

static inline void from_ctp_price_type(const TThostFtdcOrderPriceTypeType &price_type, const TThostFtdcVolumeConditionType &volume_condition, const TThostFtdcTimeConditionType &time_condition, PriceType::type &des)
{
	if (price_type == THOST_FTDC_OPT_LimitPrice)
	{
		if (time_condition == THOST_FTDC_TC_GFD)
		{
			des = PriceType::Limit;
		}
		else if (time_condition == THOST_FTDC_TC_IOC)
		{
			if (volume_condition == THOST_FTDC_VC_AV)
			{
				des = PriceType::Fak;
			}
			else
			{
				des = PriceType::Fok;
			}
		}
	}
	else if (price_type == THOST_FTDC_OPT_AnyPrice)
	{
		des = PriceType::UnKnown;
	}
}


static inline void from_ctp_order_status(const TThostFtdcOrderStatusType &order_status, const TThostFtdcOrderSubmitStatusType &submit_status,
	OrderStatus &des)
{
	switch (order_status)
	{
	case THOST_FTDC_OST_AllTraded: // 0 ȫ���ɽ�
	{
		des = OrderStatus::Exec;
		break;
	}
	case THOST_FTDC_OST_PartTradedQueueing: // 1 ���ֳɽ����������ڽ�������϶�����
	{
		des = OrderStatus::PExec_Ack;
		break;
	}
	case THOST_FTDC_OST_PartTradedNotQueueing: // 2 ���ֳɽ����������ٽ�������϶�����
	{
		des = OrderStatus::PExec_Cancel;
		break;
	}
	case THOST_FTDC_OST_NoTradeQueueing: // 3 δ�ɽ����������ڽ�������϶�����
	{
		des = OrderStatus::Ack;
		break;
	}
	case THOST_FTDC_OST_Canceled: // 5 �Ѿ�����
	{
		des = OrderStatus::Cancel;
		break;
	}
	case THOST_FTDC_OST_Unknown: // δ֪
	{
		if (submit_status == THOST_FTDC_OSS_InsertSubmitted)
		{
			des = OrderStatus::WaitAck;
		}
		else if (submit_status == THOST_FTDC_OSS_Accepted)
		{
			des = OrderStatus::Ack;
		}
		else if (submit_status == THOST_FTDC_OSS_InsertRejected)
		{
			des = OrderStatus::Reject;
		}
		break;
	}
	default:
	{
		break;
	}
	}
}

static inline int64_t nsec_from_ctp_time(const char *date, const char *update_time, int millisec = 0)
{
	static char datetime[21];
	memset(datetime, 0, 21);
	memcpy(datetime, date, 4);
	datetime[4] = '-';
	memcpy(datetime + 5, date + 4, 2);
	datetime[7] = '-';
	memcpy(datetime + 8, date + 6, 2);
	datetime[10] = ' ';
	memcpy(datetime + 11, update_time, 8);
	int64_t nano_sec = magic_matrix::common::mm_time::strptime(std::string(datetime), "%Y-%m-%d %H:%M:%S");
	nano_sec += millisec * magic_matrix::common::time_unit::NANOSECONDS_PER_MILLISECOND;
	return nano_sec;
}

static inline void to_ctp(CThostFtdcDepthMarketDataField &des, const Quote &ori)
{
	//TODO
}

static inline void from_ctp(const CThostFtdcDepthMarketDataField &ori, Quote &des)
{
	strcpy_s(des.source_id, SOURCE_CTP);
	strcpy_s(des.trading_day, ori.TradingDay);
	strcpy_s(des.instrument_id, ori.InstrumentID);
	strcpy_s(des.exchange_id, get_exchange_id_from_future_instrument_id(std::string(ori.InstrumentID)).c_str());
	des.data_time = nsec_from_ctp_time(ori.ActionDay, ori.UpdateTime, ori.UpdateMillisec);
	des.last_price = ori.LastPrice;
	des.pre_settlement_price = ori.PreSettlementPrice;
	des.pre_close_price = ori.PreClosePrice;
	des.pre_open_interest = ori.PreOpenInterest;
	des.open_price = ori.OpenPrice;
	des.high_price = ori.HighestPrice;
	des.low_price = ori.LowestPrice;
	des.volume = ori.Volume;
	des.turnover = ori.Turnover;
	des.open_interest = ori.OpenInterest;
	des.close_price = ori.ClosePrice;
	des.settlement_price = is_too_large(ori.SettlementPrice) ? 0.0 : ori.SettlementPrice;
	des.upper_limit_price = ori.UpperLimitPrice;
	des.lower_limit_price = ori.LowerLimitPrice;

	des.bid_price[0] = ori.BidPrice1;
	des.bid_price[1] = ori.BidPrice2;
	des.bid_price[2] = ori.BidPrice3;
	des.bid_price[3] = ori.BidPrice4;
	des.bid_price[4] = ori.BidPrice5;

	des.ask_price[0] = ori.AskPrice1;
	des.ask_price[1] = ori.AskPrice2;
	des.ask_price[2] = ori.AskPrice3;
	des.ask_price[3] = ori.AskPrice4;
	des.ask_price[4] = ori.AskPrice5;

	des.bid_volume[0] = ori.BidVolume1;
	des.bid_volume[1] = ori.BidVolume2;
	des.bid_volume[2] = ori.BidVolume3;
	des.bid_volume[3] = ori.BidVolume4;
	des.bid_volume[4] = ori.BidVolume5;

	des.ask_volume[0] = ori.AskVolume1;
	des.ask_volume[1] = ori.AskVolume2;
	des.ask_volume[2] = ori.AskVolume3;
	des.ask_volume[3] = ori.AskVolume4;
	des.ask_volume[4] = ori.AskVolume5;
	des.avg_price     = ori.AveragePrice;  //add avg_price

}

static inline void to_ctp(CThostFtdcInputOrderField &des, const Order &ori)
{
	strcpy_s(des.InvestorID, ori.account_id);
	strcpy_s(des.InstrumentID, ori.instrument_id);
	strcpy_s(des.ExchangeID, ori.exchange_id);
	to_ctp_direction(des.Direction, ori.way);
	to_ctp_comb_offset(des.CombOffsetFlag, ori.offset);
	des.CombHedgeFlag[0] = THOST_FTDC_HF_Speculation;
	des.VolumeTotalOriginal = ori.volume;
	des.ContingentCondition = THOST_FTDC_CC_Immediately;
	to_ctp_price_type(des.OrderPriceType, des.VolumeCondition, des.TimeCondition, ori.price_type);
	des.MinVolume = 1;
	des.ForceCloseReason = THOST_FTDC_FCC_NotForceClose;
	des.IsAutoSuspend = 0;
	des.UserForceClose = 0;
	des.LimitPrice = ori.limit_price;
}
//
//static inline void from_ctp(const CThostFtdcInputOrderField &ori, OrderInput &des)
//{
//	strcpy_s(des.instrument_id, ori.InstrumentID);
//	strcpy_s(des.exchange_id, ori.ExchangeID);
//	strcpy_s(des.account_id, ori.InvestorID);
//	from_ctp_direction(ori.Direction, des.side);
//	from_ctp_comb_offset(ori.CombOffsetFlag, des.offset);
//	des.volume = ori.VolumeTotalOriginal;
//	from_ctp_price_type(ori.OrderPriceType, ori.VolumeCondition, ori.TimeCondition, des.price_type);
//	des.limit_price = ori.LimitPrice;
//}

static inline void from_ctp(const CThostFtdcOrderField &ori, Order &des)
{
	strcpy_s(des.instrument_id, ori.InstrumentID);
	strcpy_s(des.exchange_id, ori.ExchangeID);
	strcpy_s(des.account_id, ori.InvestorID);
	des.instrument_type = InstrumentType::Future;
	from_ctp_comb_offset(ori.CombOffsetFlag, des.offset);
	from_ctp_order_status(ori.OrderStatus, ori.OrderSubmitStatus, des.latest_order_event().status);
	from_ctp_direction(ori.Direction, des.way);
	from_ctp_price_type(ori.OrderPriceType, ori.VolumeCondition, ori.TimeCondition, des.price_type);
	des.limit_price = ori.LimitPrice;
	strcpy_s(des.trading_day, ori.TradingDay);
	des.volume = ori.VolumeTotalOriginal;
	des.latest_order_event().volume_left = ori.VolumeTotal;
	des.latest_order_event().volume_traded = ori.VolumeTraded;
}

static inline void from_ctp(const CThostFtdcTradeField *ori, Trade *des)
{
	strcpy_s(des->instrument_id, ori->InstrumentID);
	strcpy_s(des->exchange_id, ori->ExchangeID);
	strcpy_s(des->account_id, ori->InvestorID);
	des->exec_price = ori->Price;
	des->volume = ori->Volume;
	from_ctp_offset(ori->OffsetFlag, des->oc);
	from_ctp_direction(ori->Direction, des->way);
	des->trade_time = nsec_from_ctp_time(ori->TradeDate, ori->TradeTime);
	strcpy_s(des->trading_day, ori->TradeDate);
}

static inline void from_ctp(const CThostFtdcInstrumentField &ori, Instrument &des)
{
	strcpy_s(des.instrument_id, ori.InstrumentID);
	strcpy_s(des.exchange_id, ori.ExchangeID);
	des.instrument_type = InstrumentType::Future;
	des.delivery_year = ori.DeliveryYear;
	des.delivery_month = ori.DeliveryMonth;
	des.contract_multiplier = ori.VolumeMultiple;
	des.is_trading = ori.IsTrading;
	//strcpy_s(des.create_date, ori.CreateDate);
	strcpy_s(des.expire_date, ori.ExpireDate);
	//strcpy_s(des.open_date, ori.OpenDate);
	des.long_margin_ratio = ori.LongMarginRatio;
	des.short_margin_ratio = ori.ShortMarginRatio;
	des.price_tick = ori.PriceTick;
}

static inline void from_ctp(const CThostFtdcInstrumentCommissionRateField &ori, InstrumentCommissionRate &des)
{
	strcpy_s(des.instrument_id, ori.InstrumentID);
	if (!is_zero(ori.OpenRatioByMoney))
	{
		des.open_ratio = ori.OpenRatioByMoney;
		des.close_ratio = ori.CloseRatioByMoney;
		des.close_today_ratio = ori.CloseTodayRatioByMoney;
		//des.mode = CommissionRateMode::ByAmount;
	}
	else if (!is_zero(ori.OpenRatioByVolume))
	{
		des.open_ratio = ori.OpenRatioByVolume;
		des.close_ratio = ori.CloseRatioByVolume;
		des.close_today_ratio = ori.CloseTodayRatioByVolume;
		//des.mode = CommissionRateMode::ByVolume;
	}
}

static inline void from_ctp(const CThostFtdcTradingAccountField &ori, Asset &des)
{
	strcpy_s(des.account_id, ori.AccountID);
	strcpy_s(des.broker_id, ori.BrokerID);
	strcpy_s(des.trading_day, ori.TradingDay);
	strcpy_s(des.source_id, SOURCE_CTP);

	des.avail = ori.Available;

	des.position_pnl = ori.PositionProfit;
	des.close_pnl = ori.CloseProfit;

	des.margin = ori.CurrMargin;

	des.frozen_margin = ori.FrozenMargin;
	des.frozen_fee = ori.FrozenCommission;
	des.frozen_cash = ori.FrozenCash;
}

//static inline void from_ctp(const CThostFtdcInvestorPositionDetailField &ori, PositionDetail &des)
//{
//	strcpy_s(des.open_date, ori.OpenDate);
//	strcpy_s(des.trading_day, ori.TradingDay);
//	strcpy_s(des.instrument_id, ori.InstrumentID);
//	des.instrument_type = InstrumentType::Future;
//	strcpy_s(des.exchange_id, ori.ExchangeID);
//	strcpy_s(des.account_id, ori.InvestorID);
//	des.direction = ori.Direction == THOST_FTDC_D_Buy ? Direction::Long : Direction::Short;
//	des.volume = ori.Volume;
//	des.open_price = ori.OpenPrice;
//	des.pre_settlement_price = ori.LastSettlementPrice;
//}


#endif //KUNGFU_CTP_EXT_TYPE_CONVERT_H

