#ifndef SIMULATE_MARKET_ORDER_H
#define SIMULATE_MARKET_ORDER_H

#include "msg.h"
#include "comparable_price.h"
#include "reader.h"
#include "trader_bt.h"
#include "oms.h"
#include "oms_contain.h"

namespace magic_matrix
{
	namespace md
	{
		namespace backtest
		{
			const static uint64_t INVALID_ORDER_ID = 0xFFFFFFFF;
			const std::string BTMARKET_ORDER = "bt_market_order";

			class SimulateMarketOrder
			{
			public:
				SimulateMarketOrder(const std::string& symbol, const std::string& trading_day, const std::string& oms_dir);

				void next_tick(const common::Quote& quote);

				inline void reset_first_quote()
				{
					first_quote_arrival_ = true;
				}
				
			private:
				void generate_order(const common::Quote& quote, int mkt_bid_vol, int mkt_ask_vol);

				uint64_t insert_order(const common::Quote& quote, double price, int qty, common::OrderWay::type orderway,const std::string& order_option="");

				void cancel_order(common::OrderPtr order);

				void modify_order(const std::string& symbol, double price, int qty, common::OrderWay::type orderway);

				void reset_match_engine(const common::Quote& quote);

				bool recover_engine(const common::Quote& quote, double price, int qty, common::OrderWay::type way);

				bool recover_order(const common::Quote& quote, double price, int qty, common::OrderWay::type way,int market_vol);

				void depth_change_call_back(common::MsgType::type msg_type_callback);

				//quote control begin and end
				inline void send_flag(const common::Quote& quote, common::MsgType::type msg)
				{
					common::event e;
					e.etype = msg;
					e.gen_time = common::mm_time::now_in_nano();
					e.ptr = (void*)&quote;
					market_order_writer_.writer->push(e, true);
				}

				std::string symbol_;
				bool first_quote_arrival_{true};
				common::Quote last_quote_;
				common::RBwriter<common::event> market_order_writer_;
				common::RBwriter<common::event> quote_writer_;
				common::QuoteAllocator quote_allocator_;
				common::Reader order_book_change_reader_;
				magic_matrix::td::backtest::DepthOrderBook order_book_;
				magic_matrix::oms::oms* backtest_oms_;
				std::ofstream debug_file_;
			};

			DECLARE_PTR(SimulateMarketOrder)
		}
	}
}
#endif