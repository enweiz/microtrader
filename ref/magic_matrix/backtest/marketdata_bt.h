#ifndef MAGIC_MATRIX_MARKETDATA_BT_H
#define MAGIC_MATRIX_MARKETDATA_BT_H

#include "marketdata.h"
#include "influxdb/Point.h"
#include "oms.h"
#include "comparable_price.h"
#include "reader.h"
#include "trader_bt.h"
#include "simulate_market_order.h"

#include <queue>
#include <map>
#include <boost/thread/thread.hpp>  
#include <boost/lockfree/queue.hpp>  
#include <boost/atomic.hpp>

namespace magic_matrix
{
	namespace md
	{
		namespace backtest
		{

			enum class task_type:int8_t
			{
				Nigth,
				Morning,
				Afternoon
			};

			struct task
			{
				task() {};
				task(task_type t_type):type(t_type) {}
				task_type type;
				std::string begin_time;
				std::string end_time;
				int task_per_miniter;
			};

			struct one_day_task
			{
				std::array<task,3> tasks{task(task_type::Nigth),task(task_type::Morning),task(task_type::Afternoon)};
			};

			typedef std::shared_ptr<std::queue<common::Quote*>> queue_ptr;

			class MarketDataBT :public broker::MarketData
			{
			public:
				MarketDataBT(const std::string md_source_name, const int md_id) : broker::MarketData(md_source_name, md_id, MDSourceType::type::BT), task_per_min_(5),done_(false)
				{}

				virtual ~MarketDataBT() = default;

				bool init(const Json::Value& md_node) override;

				void on_start() override;

				bool subscribe(const std::vector<std::string>& instrument_ids) override;

				bool connect() override;

			private:
				void from_influxdb(const std::vector<influxdb::Point>& points, queue_ptr& quote, const std::string& instrument_id);


				std::string get_product_by_symbol(const std::string& symbol);

				void fetch_data();

				void send_orders();

				void process(const std::vector<common::Quote*>& quotes);

				void align_quote();

				//information about influxdb
				std::vector<one_day_task> tasks_;
				std::string url_;
				std::string username_;
				std::string password_;
				std::string database_;
				std::string begin_time_;
				std::string end_time_;
				std::string oms_dir_;
				std::string trading_day_;
				int task_per_min_;

				boost::atomic<bool> done_;
				std::map<std::string, queue_ptr> quote_map_;

				std::thread fetch_data_thread_;
				std::thread send_order_thread_;

				//for thread concurency
				std::mutex mut_;
				std::vector<common::Quote*> syn_quote_;
				std::condition_variable data_cond_;

				//benchmark
				std::string benchmark_;
				std::map<std::string, SimulateMarketOrder_ptr> simulate_market_orders_;
				std::shared_ptr<spdlog::logger> logger_;
				
			};
		}
	}
}

#endif