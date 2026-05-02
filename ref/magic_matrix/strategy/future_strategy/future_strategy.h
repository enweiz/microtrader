//
// Created by Caodi on 2020/2/07.
//
#ifndef MAGIC_MATRIX_DEMO_STRATEGY_H
#define MAGIC_MATRIX_DEMO_STRATEGY_H

#include <functional>
#include <influxdb/InfluxDBFactory.h>
#include "context/strategy.h"
#include "mm_time.h"
#include "market_making.h"

#include <boost/date_time/gregorian/gregorian.hpp> 
#include <boost/date_time/posix_time/posix_time.hpp> 

namespace magic_matrix
{
	namespace strategy
	{
		const static boost::posix_time::time_duration morning_break = boost::posix_time::duration_from_string("11:27:00");
		const static boost::posix_time::time_duration afternoon_break = boost::posix_time::duration_from_string("14:31:30");
		const static boost::posix_time::time_duration night_break = boost::posix_time::duration_from_string("22:57:00");

		class future_strategy :public Strategy
		{
		public:
			future_strategy(const std::string& stra_name, int stra_id, const std::string& date, const std::string& strategy_dir,uint32_t md,uint32_t td);
			~future_strategy() = default;

			std::vector<std::string> subscribe_instruments() override;

			void init_instrument(const std::string& benchmark, const std::vector<std::string>& market_making) override;

			void pre_start(Context_ptr context) override;
   
			void on_quote(Context_ptr context, const common::Quote &quote) override;

			void on_order(Context_ptr context, common::Order *order) override;

			void on_mm_quote(Context_ptr context, const common::mm_quote* mmq) override;

			void on_trade(Context_ptr context, const common::Trade &trade) override;
			
			void terminate(Context_ptr context) override;

			void stop_mm(Context_ptr context) override;

			void stop_mm(Context_ptr context, const std::string& instrument_id) override;

			void restore() override;

			virtual void restore(const std::string& instrument_id) override;

			void adjust_spd(const std::string& instrument_id, double ask_spd_adjust, double bid_spd_adjust) override;

			void adjust_base_spd(const std::string& instrument_id,double ask_base_spd,double bid_base_spd) override;

			void adjust_drift_coeff(const std::string& instrument_id,double b_coef,double mr_coef) override;
			
			void close_position(Context_ptr context, const std::string instrument_id) override;

			void close_position_qty(Context_ptr context, const std::string instrument_id, int qty) override;

			void on_error_mm_selfclosing(Context_ptr context, const common::mm_quote* mmq) override;

            void on_error_selfclosing(Context_ptr context,  const common::Order *order) override;

			bool check_quote(const common::Quote &quote);

		private:
			void cancel_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm);

			void cancel_oneway_pending_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm);

			void cancel_doubleway_pending_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm);

			void updateBenchmarkQuotes(const Quote& quote) {
				benchmark_quotes_array.Enqueue(quote);
				micro_benchmark_ave = benchmark_quotes_array.average([](Quote& q)
					{
						return (float)(q.bid_price[0] * q.ask_volume[0] + q.ask_price[0] * q.bid_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);
					}, benchmark_quotes_array.Size());

			}

			void active_mmtime_summary(const std::string& instrument_id);

		    void syn_time(const common::LoginInfo&) override;
			bool stopped_{ false };
			bool terminate_{ false };
			std::vector<int> timer_indexs_;
		    std::string benchmark_instrument_;
			std::vector<std::string> market_making_instrument_;
			std::unordered_map<std::string,std::shared_ptr<market_making_model>> target_models_;

			float micro_benchmark_ave;
			float bench_b0 = 0;

			QuoteArray benchmark_quotes_array;
			ParamArray mkt_bid_volumes;
			ParamArray mkt_ask_volumes;

			std::shared_ptr<spdlog::logger> stlogger_;
			std::string influxdb_url;
			std::unique_ptr<influxdb::InfluxDB> influxdb_;
		};

		DECLARE_PTR(future_strategy)
	}
}




#endif