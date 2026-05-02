//
// Created by YangLei on 2020-01-23.
//

#ifndef MAGIC_MATRIX_MSG_H
#define MAGIC_MATRIX_MSG_H
#define NOMINMAX
#include <cinttypes>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <nlohmann/json.hpp>

#include "common.h"
#include "LockFreeRingBuffer.h"
#include "mm_time.h"
#include "smart_pointer_define.h"
#include "mm_order.h"

namespace magic_matrix
{
	namespace common
	{
		struct MsgType
		{
			enum type
			{
				Error = 0,
				Quote = 101,//行情事件
				Entrust = 102,//
				Transaction = 103,
				Bar = 104,

				OrderInput = 201,//下单事件
				OrderStatus = 203,//订单状态事件
				Trade = 204,//成交
				Position = 205,
				PositionEnd = 206,
				//自成交流控状态处理
				SelfClosing = 207,
				SelfClosingMM = 208,

				MMQuoteInput = 301,
				MMQuoteStatus = 302,

				CancelOrder = 402,
				CancelQuote = 403,
				CancelAllOrder = 404,
				CancelAllQuote = 405,

				BrokerStateRefresh = 500,
				BrokerState = 501,
				Disconnect = 502,
				Crash = 503,
				HeartBeat = 504,

				Curve_Vol = 600,

				MDLogin = 700,
				TDLogin = 701,

				//backtest
				QuoteEOF        = 801,
				OrderBookChange = 803,
				ModifyOrderBook = 804,
				MatchEOF        = 805,
				ResetMatchEngine = 806,
				ResetMatchEngineEOF = 807,
				ClearEngine     = 808,
				QuoteEnd        = 809,

				//UI
				StopSendOrder    = 900,
				RecorveSendOrder = 901,
				AdjustSpd        = 902,
				AdjustBaseSpd    = 903,
				ClosePos         = 904,
				CloseAllPos      = 905,
				AdjustCoFF       = 906
			};
		};

		struct ThreadModel
		{
			enum type
			{
				Busy_Wait = 0,
				yield = 1,
				Sleep = 2,
			};
		};

		struct RingBufferType
		{
			enum type
			{
				Undef = 0,
				Quote = 1,
				Order = 2,
				Trader = 3,
				Position = 4,
			};
		};

		enum class thread_type : int8_t
		{
			MD,
			TD,
			Strategy,
			Risk,
			Monitor
		};

		struct event//目前支持的是订单事件和成交事件
		{
			MsgType::type etype;
			thread_type source;
			int64_t gen_time;
			void *ptr = nullptr;

			template<typename T>
			inline const T &data() const
			{
				return *(reinterpret_cast<const T *>(ptr));
			}
#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif
		DECLARE_PTR(event)

		inline void to_json(nlohmann::json &j, const event &e)
		{
			j["source"] = e.source;
			j["msg_type"] = e.etype;
		}

		struct LoginInfo
		{
			int64_t requestLoginTime;
			//登录应答时间
			int64_t responseLoginTime;
			//交易所返回的时间
			int64_t loginTime;           
			///上期所时间
			char SHFETime[TIME_LEN];
			///大商所时间
			char DCETime[TIME_LEN];
			///郑商所时间
			char CZCETime[TIME_LEN];
			///中金所时间
			char FFEXTime[TIME_LEN];
			///能源中心时间
			char INETime[TIME_LEN];
		
#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif

		struct Instrument
		{
			char instrument_id[INSTRUMENT_ID_LEN];     //合约ID
			char exchange_instrument_id[INSTRUMENT_ID_LEN];     //交易所合约ID
			char exchange_id[EXCHANGE_ID_LEN];         //交易所ID
			char underlying_id[INSTRUMENT_ID_LEN];     //标的
			char product_id[INSTRUMENT_ID_LEN];
			InstrumentType::type instrument_type;      //合约类型
			Currency::type currency_type;
			ClosePriority::type close_pri;             //平仓优先级，对于股指期货这种品种，有今仓的情况下我们不会平今避免高额手续费

			int contract_multiplier;                   //合约乘数
			double price_tick;                         //最小变动价位
			double strike_price;                       //行权价(期权）

			char expire_date[DATE_LEN];                //到期日
			int delivery_year;                         //交割/行权年份
			int delivery_month;                        //交割/行权月
			int delivery_day;                          //交割/行权日

			bool is_trading;                           //当前是否交易
			double long_margin_ratio;                  //多头保证金率
			double short_margin_ratio;                 //空头保证金率

			const std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			const std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			const std::string get_expire_date() const
			{
				return std::string(expire_date);
			}

			bool operator ==(const Instrument & obj) const
			{
				return strcmp(this->instrument_id, obj.instrument_id) == 0 && strcmp(this->exchange_id, obj.exchange_id) == 0;
			}

			bool operator < (const Instrument& instrument) const 
			{
				return this->get_instrument_id() < instrument.get_instrument_id();
			}

#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif

		//行情
		struct Quote
		{
			int64_t recive_time;                        //recieve quote time
			char source_id[SOURCE_ID_LEN];              //柜台ID
			char trading_day[DATE_LEN];                 //交易日

			int64_t data_time;                          //数据生成时间

			char instrument_id[INSTRUMENT_ID_LEN];      //合约ID
			char exchange_id[EXCHANGE_ID_LEN];          //交易所ID

			InstrumentType::type instrument_type;       //合约类型

			double pre_close_price;                     //昨收价
			double pre_settlement_price;                //昨结价

			double last_price;                          //最新价
			int64_t volume;                             //数量
			double turnover;                            //成交金额

			double pre_open_interest;                   //昨持仓量
			double open_interest;                       //持仓量

			double open_price;                          //今开盘
			double high_price;                          //最高价
			double low_price;                           //最低价

			double upper_limit_price;                   //涨停板价
			double lower_limit_price;                   //跌停板价

			double close_price;                         //收盘价
			double settlement_price;                    //结算价

			double bid_price[10];                       //申买价
			double ask_price[10];                       //申卖价
			double avg_price;                           //均价
			int32_t bid_volume[10];                     //申买量
			int32_t ask_volume[10];                     //申卖量
			short  quote_deep;                          //行情档位
			std::string get_source_id() const
			{
				return std::string(source_id);
			}

			void set_source_id(const std::string& source_id)
			{
				strcpy_s(this->source_id, source_id.c_str());
			}

			std::string get_trading_day() const
			{
				return std::string(trading_day);
			}

			void set_trading_day(const std::string& trading_day)
			{
				strcpy_s(this->trading_day, trading_day.c_str());
			}

			std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			void set_instrument_id(const std::string& instrument_id)
			{
				strcpy_s(this->instrument_id, instrument_id.c_str());
			}

			std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			void set_exchange_id(const std::string& exchange_id)
			{
				strcpy_s(this->exchange_id, exchange_id.c_str());
			}

			std::vector<double> get_bid_price() const
			{
				return std::vector<double>(bid_price, bid_price + 10);
			}

			void set_bid_price(const std::vector<double> &bp)
			{
				memcpy(bid_price, (const void*)bp.data(), sizeof(double) * (std::min)(10, int(bp.size())));
			}

			std::vector<double> get_ask_price() const
			{
				return std::vector<double>(ask_price, ask_price + 10);
			}

			void set_ask_price(const std::vector<double> &ap)
			{
				memcpy(ask_price, (const void*)ap.data(), sizeof(double) * (std::min)(10, int(ap.size())));
			}

			std::vector<int64_t> get_bid_volume() const
			{
				return std::vector<int64_t>(bid_volume, bid_volume + 10);
			}

			void set_bid_volume(const std::vector<int64_t> &bv)
			{
				memcpy(bid_volume, (const void*)bv.data(), sizeof(int64_t) * (std::min)(10, int(bv.size())));
			}

			std::vector<int64_t> get_ask_volume() const
			{
				return std::vector<int64_t>(ask_volume, ask_volume + 10);
			}

			void set_ask_volume(const std::vector<int64_t> &av)
			{
				memcpy(ask_volume, (const void*)av.data(), sizeof(int64_t) * (std::min)(10, int(av.size())));
			}

#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif

		//逐笔委托(Lv2行情)
		struct Entrust
		{
			char source_id[SOURCE_ID_LEN];              //柜台ID
			char trading_day[DATE_LEN];                 //交易日

			int64_t data_time;                          //数据生成时间

			char instrument_id[INSTRUMENT_ID_LEN];      //合约ID
			char exchange_id[EXCHANGE_ID_LEN];          //交易所代码

			InstrumentType::type instrument_type;       //合约类型

			double price;                               //委托价格
			int64_t volume;                             //委托量
			OrderWay::type side;                        //委托方向
			PriceType::type price_type;                 //订单价格类型（市价、限价、本方最优）

			int64_t main_seq;                           //主序号
			int64_t seq;                                //子序号

			const std::string get_source_id() const
			{
				return std::string(source_id);
			}

			void set_source_id(const std::string& source_id)
			{
				strcpy_s(this->source_id, source_id.c_str());
			}

			const std::string get_trading_day() const
			{
				return std::string(trading_day);
			}

			void set_trading_day(const std::string& trading_day)
			{
				strcpy_s(this->trading_day, trading_day.c_str());
			}

			const std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			void set_instrument_id(const std::string& instrument_id)
			{
				strcpy_s(this->instrument_id, instrument_id.c_str());
			}

			const std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			void set_exchange_id(const std::string& exchange_id)
			{
				strcpy_s(this->exchange_id, exchange_id.c_str());
			}
#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif
		//逐笔成交(Lv2行情)
		struct Transaction
		{
			char source_id[SOURCE_ID_LEN];              //柜台ID
			char trading_day[DATE_LEN];                 //交易日

			int64_t data_time;                          //数据生成时间

			char instrument_id[INSTRUMENT_ID_LEN];      //合约ID
			char exchange_id[EXCHANGE_ID_LEN];          //交易所代码

			InstrumentType::type instrument_type;       //合约类型

			double price;                               //成交价
			int64_t volume;                             //成交量

			int64_t bid_no;                             //买方订单号
			int64_t ask_no;                             //卖方订单号

			char exec_type;                             //SZ: 成交标识
			char bs_flag;                               //SH: 内外盘标识

			int64_t main_seq;                           //主序号
			int64_t seq;                                //子序号

			const std::string get_source_id() const
			{
				return std::string(source_id);
			}

			void set_source_id(const std::string& source_id)
			{
				strcpy_s(this->source_id, source_id.c_str());
			}

			const std::string get_trading_day() const
			{
				return std::string(trading_day);
			}

			void set_trading_day(const std::string& trading_day)
			{
				strcpy_s(this->trading_day, trading_day.c_str());
			}

			const std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			void set_instrument_id(const std::string& instrument_id)
			{
				strcpy_s(this->instrument_id, instrument_id.c_str());
			}

			const std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			void set_exchange_id(const std::string& exchange_id)
			{
				strcpy_s(this->exchange_id, exchange_id.c_str());
			}

#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif

		struct Bar
		{
			char trading_day[DATE_LEN];            //交易日
			char instrument_id[INSTRUMENT_ID_LEN]; //合约代码
			char exchange_id[EXCHANGE_ID_LEN];     //交易所代码

			int64_t start_time;                    //开始时间
			int64_t end_time;                      //结束时间

			double open;                           //开
			double close;                          //收
			double low;                            //低
			double high;                           //高

			int64_t volume;                        //区间交易量
			int64_t start_volume;                  //初始总交易量

			int32_t tick_count;                    //区间有效tick数
#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif

		//合约手续费率
		struct InstrumentCommissionRate
		{
			char instrument_id[INSTRUMENT_ID_LEN];  //合约代码
			char exchange_id[EXCHANGE_ID_LEN];      //交易所代码

			InstrumentType::type instrument_type;   //合约类型

			char account_id[ACCOUNT_ID_LEN];        //账户ID
			char broker_id[BROKER_ID_LEN];          //Broker ID

			double open_ratio;                      //开仓费率
			double close_ratio;                     //平仓费率
			double close_today_ratio;               //平今费率
			double broker_fix_fee;                  //broker每手固定手续费
			double exchange_fix_fee;                //交易所每手固定手续费

			double min_commission;                  //最小手续费

			std::string get_instrument_id()
			{
				return std::string(instrument_id);
			}

			std::string get_exchange_id()
			{
				return std::string(exchange_id);
			}

			std::string get_account_id()
			{
				return std::string(account_id);
			}

			std::string get_broker_id()
			{
				return std::string(broker_id);
			}

#ifndef _WIN32
		} __rte_cache_aligned;

#else
		};
#endif

		struct mm_quote
		{
			uint32_t strategy_id;                    //策略ID
			uint32_t td_id;                          //交易前置ID

			uint32_t stra_trade_item_id;             //策略所属的trade_item的ID
			uint64_t quote_id;                       //做市报价ID

			uint64_t ask_id;                         //做市报价askorderID
			uint64_t bid_id;                         //做市报价BidorderID

			Order *ask;                              //卖单
			Order *bid;                              //买单

			int64_t insert_time;                     //订单写入时间
			int64_t cancel_time;                     //订单取消时间
			int64_t trade_time;                      //成交时间

			char trading_day[DATE_LEN];              //交易日

			char instrument_id[INSTRUMENT_ID_LEN];   //合约ID
			char exchange_id[EXCHANGE_ID_LEN];       //交易所ID
			char account_id[ACCOUNT_ID_LEN];         //账号ID
			char client_id[CLIENT_ID_LEN];           //Client ID

			bool use_FQS;
			char ForQuoteSysID[FORQUOTESYSID_LEN];   //FORQUOTESYSID,上期所做市才会用到
			char QuoteSysID[21];                     //for ctp

			InstrumentType::type instrument_type;    //合约类型
			OrderStatus status;                      //做市保价订单状态

			uint32_t error_id;                       //错误ID
			char error_msg[ERROR_MSG_LEN];           //错误信息

			bool mm_quote_state_machine(const OrderStatus &m_status)
			{
				if (m_status == status)
					return false;
				if (is_final_status(status))
					return false;
				status = m_status;
				return true;
			}
#ifndef _WIN32
		}__rte_cache_aligned;

#else
		};
#endif        

		//成交信息
		struct Trade
		{
			uint32_t strategy_id;                      //策略ID
			uint32_t td_id;                            //交易前置ID
			uint32_t stra_trade_item_id;               //策略所属的trade_item的ID
			uint64_t trade_id;                         //成交ID

			uint64_t order_id;                         //订单ID
			uint64_t parent_order_id;                  //母订单ID

			int64_t trade_time;                        //成交时间
			char trading_day[DATE_LEN];                //交易日

			char instrument_id[INSTRUMENT_ID_LEN];     //合约ID
			char exchange_id[EXCHANGE_ID_LEN];         //交易所ID
			char account_id[ACCOUNT_ID_LEN];           //账号ID
			char client_id[CLIENT_ID_LEN];             //Client ID

			InstrumentType::type instrument_type;      //合约类型

			OrderWay::type way;                        //买卖方向
			OrderOpenClose::type oc;                   //开平方向

			double exec_price;                         //成交价格
			double order_price;                        //order价格
			uint32_t volume;                           //成交量

			double tax;                                //税
			double commission;                         //手续费

			const std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			const std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			const std::string get_account_id() const
			{
				return std::string(account_id);
			}

			const std::string get_client_id() const
			{
				return std::string(client_id);
			}

			const std::string get_trading_day() const
			{
				return std::string(trading_day);
			}

			void set_instrument_id(const std::string& instrument_id)
			{
				strcpy_s(this->instrument_id, instrument_id.c_str());
			}

			void set_exchange_id(const std::string& exchange_id)
			{
				strcpy_s(this->exchange_id, exchange_id.c_str());
			}

			void set_account_id(const std::string& account_id)
			{
				strcpy_s(this->account_id, account_id.c_str());
			}

			void set_client_id(const std::string& client_id)
			{
				strcpy_s(this->client_id, client_id.c_str());
			}

			void set_trading_day(const std::string& trading_day)
			{
				strcpy_s(this->trading_day, trading_day.c_str());
			}

#ifndef _WIN32
		} __rte_cache_aligned;
#else
		};
#endif
		inline void to_json(nlohmann::json &j, const Trade &trade)
		{
			j["trade_id"] = trade.trade_id;
			j["order_id"] = std::to_string(trade.order_id);

			j["trade_time"] = mm_time::strftime(trade.trade_time);
			j["trading_day"] = std::string(trade.trading_day);

			j["instrument_id"] = std::string(trade.instrument_id);
			j["exchange_id"] = std::string(trade.exchange_id);

			j["instrument_type"] = trade.instrument_type;

			j["way"] = trade.way;
			j["oc"] = trade.oc;

			j["price"] = trade.exec_price;
			j["volume"] = trade.volume;

			j["tax"] = trade.tax;
			j["commission"] = trade.commission;

		}

		inline void from_json(const nlohmann::json &j, Trade &trade)
		{
			trade.trade_id = j["trade_id"];

			trade.order_id = j["order_id"].get<uint64_t>();

			trade.trade_time = j["trade_time"];
			strcpy_s(trade.instrument_id, j["instrument_id"].get<std::string>().c_str());
			strcpy_s(trade.exchange_id, j["exchange_id"].get<std::string>().c_str());

			trade.instrument_type = j["instrument_type"];

			trade.way = j["way"];
			trade.oc = j["oc"];

			trade.exec_price = j["exec_price"].get<double>();
			trade.volume = j["volume"];

			trade.tax = j["tax"].get<double>();
			trade.commission = j["commission"].get<double>();
		}

		//账户信息
		struct Asset
		{
			int64_t update_time;               //更新时间
			char trading_day[DATE_LEN];        //交易日

			char account_id[ACCOUNT_ID_LEN];   //账号ID
			char broker_id[BROKER_ID_LEN];     //Broker ID
			char source_id[SOURCE_ID_LEN];     //柜台ID

			char client_id[CLIENT_ID_LEN];     //client ID

			double initial_equity;             //期初权益
			double static_equity;              //静态权益
			double dynamic_equity;             //动态权益

			double realized_pnl;               //累计收益
			double unrealized_pnl;

			double avail;                      //可用资金
			double market_value;               //市值(股票)

			double margin;                     //保证金(期货)

			double accumulated_fee;            //累计手续费
			double intraday_fee;               //当日手续费

			double frozen_cash;                //冻结资金(股票: 买入挂单资金; 期货: 冻结保证金+冻结手续费)
			double frozen_margin;              //冻结保证金(期货)
			double frozen_fee;                 //冻结手续费(期货)

			double position_pnl;               //持仓盈亏(期货)
			double close_pnl;                  //平仓盈亏(期货)

			std::string get_trading_day()
			{
				return std::string(trading_day);
			}

			std::string get_account_id()
			{
				return std::string(account_id);
			}

			std::string get_broker_id()
			{
				return std::string(broker_id);
			}

			std::string get_client_id()
			{
				return std::string(client_id);
			}

			std::string get_source_id()
			{
				return std::string(source_id);
			}

#ifndef _WIN32
		} __rte_cache_aligned;

#else
		};
#endif

		//持仓信息
		struct Position
		{
			int64_t update_time;                     //更新时间
			char trading_day[DATE_LEN];              //交易日
			int32_t td_id;                           //交易ID

			char instrument_id[INSTRUMENT_ID_LEN];   //合约ID
			InstrumentType::type instrument_type;    //合约类型
			char exchange_id[EXCHANGE_ID_LEN];       //交易所ID
			char td_source_name[EXCHANGE_ID_LEN];    //交易所ID
			//char account_id[ACCOUNT_ID_LEN];       //账号ID
			//char client_id[CLIENT_ID_LEN];         //Client ID

			int tot_long_pos = 0;                    //总多仓
			int tot_short_pos = 0;                   //总空仓

			int td_long_pos = 0;                     //今多仓
			int td_short_pos = 0;                    //今空仓

			int yst_long_pos = 0;                    //昨多仓
			int yst_short_pos = 0;                   //昨空仓

			int yst_short_freezing_qty = 0;          //平昨duo仓时冻结的空仓，方向为long，只有基于账户的仓位信息里才会用到
			int yst_long_freezing_qty = 0;           //平昨空仓时冻结的多仓，方向为short，只有基于账户的仓位信息里才会用到

			int td_short_freezing_qty = 0;           //平今多仓时冻结的空仓，方向为long，只有基于账户的仓位信息里才会用到
			int td_long_freezing_qty = 0;            //平今空仓时冻结的多仓，方向为short，只有基于账户的仓位信息里才会用到

			int tot_long_freeze = 0;                 //总共被冻结的多仓
			int tot_short_freeze = 0;                //总共被冻结的空仓

			double last_price;                       //最新价
			double close_price;                      //收盘价
			double pre_close_price;                  //昨收价
			double settlement_price;                 //结算价(期货,期权)
			double pre_settlement_price;             //昨结算(期货,期权)

			double long_used_margin = 0;
			double short_used_margin = 0;

			double position_pnl = 0;                 //总持仓盈亏
			double long_close_pos_pnl = 0;           //空头平仓盈亏
			double short_close_pos_pnl = 0;          //多头平仓盈亏
			double close_pnl = 0;                    //总平仓盈亏

			double avg_buy_price;                    //平均买价
			double avg_sell_price;                   //平均卖价
			int today_sell_position;                 //今日卖出量
			int today_buy_position;                  //今日买入量

			std::string get_trading_day()
			{
				return std::string(trading_day);
			}

			const std::string get_instrument_id() const 
			{
				return std::string(instrument_id);
			}

			std::string get_exchange_id()
			{
				return std::string(exchange_id);
			}

			void process_close_order_insert(Order*ord)
			{
				if (OrderWay::Buy == ord->way)
				{
					tot_short_freeze += ord->volume;
					if (strcmp(ord->exchange_id, "SHFE") == 0)
					{
						if (ord->offset == OrderOpenClose::CloseToday)
						{
							td_short_freezing_qty += ord->volume;
						}
						else
						{
							yst_short_freezing_qty += ord->volume;
						}
					}
				}
				else if (OrderWay::Sell == ord->way)
				{
					tot_long_freeze += ord->volume;
					if (strcmp(ord->exchange_id, "SHFE") == 0)
					{
						if (ord->offset == OrderOpenClose::CloseToday)
						{
							td_long_freezing_qty += ord->volume;
						}
						else
						{
							yst_long_freezing_qty += ord->volume;
						}
					}
				}
			}

			void process_close_order_rtn(Order*ord,uint32_t qty)
			{
				if (OrderWay::Buy == ord->way)
				{
					tot_short_freeze -= qty;
					if (strcmp(exchange_id, "SHFE") == 0)
					{
						if (ord->offset == OrderOpenClose::CloseToday)
						{
							td_short_freezing_qty -= ord->volume;
						}
						else
						{
							yst_short_freezing_qty -= ord->volume;
						}
					}
				}
				else if (OrderWay::Sell == ord->way)
				{
					tot_long_freeze -= qty;
					if (strcmp(exchange_id, "SHFE") == 0)
					{
						if (ord->offset == OrderOpenClose::CloseToday)
						{
							td_long_freezing_qty -= ord->volume;
						}
						else
						{
							yst_long_freezing_qty -= ord->volume;
						}
					}
				}
			}


#ifndef _WIN32
		} __rte_cache_aligned;

#else
		};
#endif
		inline void to_json(nlohmann::json &j, const Position &position)
		{
			j["update_time"] = mm_time::strftime(position.update_time);
			j["instrument_id"] = std::string(position.instrument_id);
			j["instrument_type"] = position.instrument_type;
			j["exchange_id"] = std::string(position.exchange_id);
			j["tot_long_pos"] = position.tot_long_pos;
			j["tot_short_pos"] = position.tot_short_pos;
			j["td_long_pos"] = position.td_long_pos;
			j["td_short_pos"] = position.td_short_pos;
			j["yst_long_pos"] = position.yst_long_pos;
			j["yst_short_pos"] = position.yst_short_pos;
			j["position_pnl"] = position.position_pnl;
			j["close_pnl"] = position.close_pnl;
			j["long_close_pos_pnl"] = position.long_close_pos_pnl;
			j["short_close_pos_pnl"] = position.short_close_pos_pnl;
		}

		inline void from_json(const nlohmann::json &j,Position &position)
		{
			position.update_time = j["update_time"];
			strcpy_s(position.instrument_id,j["instrument_id"].get<std::string>().c_str());
			position.instrument_type =j["instrument_type"];
			strcpy_s(position.exchange_id,j["exchage_id"].get<std::string>().c_str());
			position.tot_long_pos = j["tot_long_pos"] ;
			position.tot_short_pos = j["tot_short_pos"];
			position.td_long_pos = j["td_long_pos"];
			position.td_short_pos = j["td_short_pos"];
			position.yst_long_pos = j["yst_long_pos"];
			position.yst_short_pos = j["yst_short_pos"];
			position.position_pnl = j["position_pnl"];
			position.close_pnl = j["close_pnl"];
			position.long_close_pos_pnl = j["long_close_pos_pnl"];
			position.short_close_pos_pnl = j["short_close_pos_pnl"];
		}

		template<typename T> std::string to_string(const T &ori)
		{
			nlohmann::json j;
			to_json(j, ori);
			return j.dump(-1, ' ', false, nlohmann::json::error_handler_t::ignore);
		}

		struct Strategy_Info_Pool
		{
			char Strategy_Date[9];
			char Strategy_MMAP_Dir[MAX_STRATEGY_DIR_LEN];
			char Strategy_Name[MAX_STRATEGY_NUM][MAX_STRATEGY_NAME_LEN];
		};

		template<typename T>
		class RBreader
		{
		public:
			uint32_t item_num = 0;//RB里的元素数量
			uint64_t index = 0;//已读的部分
			RingBufferType::type rbtype;
			LockFreeRingBuffer<T> * reader = nullptr;
		};

		template<typename T>
		class RBwriter
		{
		public:
			uint32_t item_num = 0;//RB里的元素数量
			RingBufferType::type rbtype;
			LockFreeRingBuffer<T> * writer = nullptr;
		};

	}
};

#endif //WINGCHUN_EVENT_H