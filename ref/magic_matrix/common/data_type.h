//
// Created by YangLei on 2020-01-23.
//
#ifndef MAGIC_MATRIX_DATA_TYPE_H
#define MAGIC_MATRIX_DATA_TYPE_H

#include <iosfwd>


namespace magic_matrix
{
	namespace common
	{
		struct OrderWay {
			enum type {
				Undef = 0,
				Buy = 1,
				Sell = 2,
				Covered_Buy = 3,
				Covered_Sell = 4,
				Freeze = 5,
				Unfreeze = 6,
				Pledge_Bond_In = 7,
				Pledge_Bond_Out = 8,
				ETFPur = 9,
				ETFRed = 10,
				OFPur = 11,
				OFRed = 12
			};
		};

		inline std::string to_string(const OrderWay::type& way)
		{
			std::string way_string;
			switch(way)
			{
				case OrderWay::Undef:
				{
					way_string = "Undef";
				    break;
				}
				case OrderWay::Buy:
				{
					way_string = "Buy";
				    break;
				}
				case OrderWay::Sell:
				{
					way_string = "Sell";
				    break;
				}
				default:
					way_string = "Undef";
			}
			return way_string;
		}

		struct OrderAction {
			enum type {
				Created = 0,
				Modified = 1,
				Cancelled = 2,
				Undef = 3
			};
		};

		struct OrderOpenClose {
			enum type {
				Undef = 0,
				Open = 1,
				Close = 2,
				CloseToday = 3,
				CloseYesterday =4
			};
		};

		struct PriceType {
			enum type {
				Limit = 0,
				Any = 1,
				FakBest5 = 2,
				ForwardBest = 3,
				ReverseBest = 4,
				Fak = 5,
				Fok = 6,
				UnKnown = 7
			};
		};

		struct OrderRestriction {
			enum type {
				Undef = 0,
				None = 1,
				ImmediateAndCancel = 2,
				FillAndKill = 3
			};
		};

		struct VolumeCondition {
			enum type {
				Any = 0,
				Min = 1,
				All = 2
			};
		};

		struct TimeCondition {
			enum type {
				IOC = 0,
				GFD = 1,
				GTC = 2
			};
		};

		enum class OrderStatus : int8_t
		{
				Undef = 0,
				WaitAck = 1,
				Ack = 2,
				PExec_Ack = 3,
				WaitCancel = 4,
				Reject = 5,
				PExec_Cancel = 6,
				Cancel = 7,
				Exec = 8
		};

		struct BrokerState {
			enum type {
				Unknown = 0,
				Idle = 1,
				DisConnected = 2,
				Connected = 3,
				LoggedIn = 4,
				LoggedInFailed = 5,
				Ready = 100
			};
		};

		struct YesterdayPositionType {
			enum type {
				Local = 0,
				External = 1
			};
		};

		struct YesterdayPriceType {
			enum type {
				Local = 0,
				External = 1
			};
		};

		struct TradingPhase {
			enum type {
				PREOPEN = 0,
				OPEN = 1,
				CLOSE = 2,
				PRECLOSE = 3,
				NO_CANCEL = 4
			};
		};

		struct InstrumentType {
			enum type {
				Undef = 0,
				Index = 1,
				Stock = 2,
				Option = 3,
				Call = 4,
				Put = 5,
				Future = 6,
				Futurespread = 7,
				ETF = 8,
				Repo = 9,
				Bond = 10,
				Fund = 11,
				Max = 12
			};
		};

		struct Currency {
			enum type {
				CNY = 0,
				USD = 1,
				BTC = 2
			};
		};

		struct MDSourceType {
			enum type {
				SIM = 0,
				CTP = 1,
				XTP = 2,
				SL = 3,
				BT = 4
			};
		};

		struct TDSourceType {
			enum type {
				SIM = 0,
				CTP = 1,
				XTP = 2,
				SL = 3,
				BT = 4
			};
		};

		struct ClosePriority 
		{
			enum type 
			{
				None = 0,
				NotCloseToday = 1
			};
		};

	} // namespace
}

#endif
