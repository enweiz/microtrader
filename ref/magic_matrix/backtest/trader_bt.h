#ifndef MAGIC_MATRIX_TRADE_BT_H
#define MAGIC_MATRIX_TRADE_BT_H

#include "trader.h"
#include "memory_allocator.h"
#include "writer.h"
#include "depth_order_book.h"
#include "order_book.h"
#include "depth.h"
#include "types.h"
#include "reader.h"
#include "backtestcontext.h"

#include <random>

namespace magic_matrix
{
	namespace td
	{
		namespace backtest
		{
			const liquibook::book::OrderConditions AON = liquibook::book::oc_all_or_none;
			const liquibook::book::OrderConditions IOC = liquibook::book::oc_immediate_or_cancel;
			const liquibook::book::OrderConditions NOC = liquibook::book::oc_no_conditions;

			typedef liquibook::book::OrderBook<magic_matrix::common::OrderPtr> OrderBook;
			typedef std::shared_ptr<OrderBook> OrderBookPtr;
			typedef liquibook::book::DepthOrderBook<magic_matrix::common::OrderPtr> DepthOrderBook;
			typedef std::shared_ptr<DepthOrderBook> DepthOrderBookPtr;
			typedef liquibook::book::Depth<> BookDepth;

			class TraderBT :public broker::Trader, 
							public liquibook::book::OrderListener<magic_matrix::common::OrderPtr>,
							public liquibook::book::DepthListener<DepthOrderBook>
			{

				typedef std::map<uint64_t, magic_matrix::common::OrderPtr> OrderMap;
				typedef std::map<std::string, OrderBookPtr> SymbolToBookMap;

			public:
				TraderBT(const std::string& td_source_name, const int td_id) :broker::Trader(td_source_name, td_id, common::TDSourceType::type::BT)
				{}
				~TraderBT() = default;

				bool init(const Json::Value& td_node) override;

				bool connect() override;

				bool insert_order(const magic_matrix::common::event& event) override;

				bool cancel_order(const magic_matrix::common::event& event) override;

				void add_random_shuffle_queue(const magic_matrix::common::event& event);

				void on_start() override;
		
				bool modify_order(const common::event& event);

				void match_finished(const std::string& symbol);

				void reset_engine(const std::string& symbol);

				void clear_engine(const std::string& symbol);

				bool insert_mm_quote(const magic_matrix::common::event& event) override { return true; }

				bool cancel_mm_quote(const magic_matrix::common::event& event) override { return true; }

				bool req_qry_instrument(std::string instru_db_file) override { return true; }

				bool req_position() override;

				bool req_account() override { return true; }

				//depth listener interface
				void on_depth_change(const DepthOrderBook* book, const BookDepth* depth) override;

			
				//liquidbook orderlistener interface
				void on_accept(const magic_matrix::common::OrderPtr& order) override;

				void on_reject(const magic_matrix::common::OrderPtr& order, const char* reason) override;

				void on_fill(const magic_matrix::common::OrderPtr& order,
					const magic_matrix::common::OrderPtr& matched_order,
					liquibook::book::Quantity fill_qty,
					liquibook::book::Cost fill_cost) override;

				void on_cancel(const magic_matrix::common::OrderPtr& order) override;

				void on_cancel_reject(const magic_matrix::common::OrderPtr& order, const char* reason) override;

				void on_replace(const magic_matrix::common::OrderPtr& order,
					const int32_t& size_delta,
					liquibook::book::Price new_price) override
				{
					return;
				}

				void on_replace_reject(const magic_matrix::common::OrderPtr& order, const char* reason) override
				{
					return;
				}

			private:
				template<class  T>
				void order_event(T* t, common::MsgType::type type, const magic_matrix::common::RBwriter<magic_matrix::common::event>& writer)
				{
					common::event e;
					e.etype = type;
					e.gen_time = common::mm_time::now_in_nano();
					e.ptr = (void*)t;
					writer.writer->push(e, true);
				}

				std::map<double, common::Order*> random_shuffle_order(const std::vector<common::Order*> orders);

				std::map<std::string,magic_matrix::common::RBwriter<magic_matrix::common::event>> backtest_order_book_writers_;
				magic_matrix::common::RBwriter<magic_matrix::common::event> td_writer_;

				magic_matrix::common::PositionAllocator position_allocator;
				magic_matrix::common::TraderAllocator trader_allocator;
				magic_matrix::common::OrderAllocator order_allocator;

				//liquibook
				magic_matrix::common::OrderPtr findOrder(const uint64_t order_id);
				OrderBookPtr findBook(const std::string& symbol);
				OrderBookPtr addBook(const std::string& symbol);

				OrderMap orders_;
				SymbolToBookMap books_;

				std::unordered_map<uint32_t,magic_matrix::strategy::Strategy_ptr> strategies_;
                std::unordered_map<uint32_t,BackTestContext_ptr> contexts_;
				std::thread td_thread_;
				common::Reader backtest_reader_;
				std::map<std::string,std::vector<common::Order*>> orders_ready_for_match_;

				std::vector<std::string> bentchmark_;
            	std::default_random_engine random_;
            	std::ofstream debug_file;
				bool newTurn{ false };
				std::vector<common::Trade> trade_callback_;

			};
		}
	}
}

#endif 