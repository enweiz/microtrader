#include <vector>
#include <influxdb/InfluxDBFactory.h>

#include "msg.h"
#include "mm_time.h"
#include "mm_log.h"
#include "config.h"
#include "context/strategy_exception.h"
// #include "time_series.h"
// #include "Model.h"
//实盘前需加大
const static size_t FIVE_MIN_QUOTE_SIZE = 512;

namespace magic_matrix
{
	namespace strategy
	{
		using namespace magic_matrix::common;
		template<typename T, size_t N>
		struct RingArray
		{
		public:
			RingArray() :head(0), tail(0) {}

			inline void Enqueue(const T& t)
			{
				buffers[head & mask] = t;
				head++;

				//judge 1 min quote enough
				if (Size() >= 2)
				{
					auto duration = GetLatestEntryToRead().data_time - buffers[tail & mask].data_time;
					if (duration >= magic_matrix::common::time_unit::NANOSECONDS_PER_MINUTE * 3)
					{
						tail++;
					}
				}
			}

			const T& operator [] (size_t index) const
			{
				return buffers[index & mask];
			}

			inline const T& GetLatestEntryToRead() const
			{
				return buffers[(head - 1) & mask];
			}

			inline const std::vector<T> GetLatestNEntryes(size_t num) const
			{
				auto minN = std::min(num, Size());
				std::vector<T> entrys(minN);
				size_t latest_index = head - 1;
				for (auto i = 0; i < minN; i++)
				{
					entrys[i] = buffers[latest_index & mask];
					--latest_index;
				}
				return entrys;
			}

			inline const T& GetLatestNthEntrytoRead(size_t index) const
			{
				auto minN = std::min(index, Size() - 1);
				return buffers[(head - minN - 1) & mask];
			}

			inline size_t Size() const
			{
				return head - tail;
			}

			bool Empty() { return head == 0; }

			bool QuoteIsReady() { return tail > 0; }

			// auto fun = [](Quote& q)
			//	{	return (float)(q.bid_price[0] * q.bid_volume[0] + q.ask_price[0] * q.ask_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);    }
			float average(std::function<float(T&)> func, size_t num)
			{
				float total_value = 0;
				float average_value = std::nanf("");
				size_t latest_index = head - 1;

				auto minN = std::min(num, Size());
				for (auto i = 0; i < minN; i++)
				{
					total_value += func(buffers[latest_index & mask]);
					--latest_index;
				}
				average_value = (float)total_value / minN;
				return average_value;
			}

		private:
			std::array<T, N> buffers;
			size_t tail;
			size_t head;
			size_t mask = N - 1;
		};

		typedef RingArray<Quote, FIVE_MIN_QUOTE_SIZE> QuoteArray;


		template<typename T, size_t N>
		struct CircleArray
		{
		public:
			CircleArray() :head(0) {}

			inline void Enqueue(const T& t)
			{
				buffers[head % N] = t;
				head++;
			}

			const T& operator [] (size_t index) const
			{
				return buffers[index % N];
			}

			inline const T& GetLatestEntryToRead() const
			{
				return buffers[(head - 1) % N];
			}

			inline size_t Size() const
			{
				return std::min(head, N);
			}

			inline const std::vector<T> GetLatestNEntryes(size_t num) const
			{
				auto size = std::min(head, N);
				auto minN = std::min(num, size);
				std::vector<T> entrys(minN);
				size_t latest_index = head - 1;
				for (auto i = 0; i < minN; i++)
				{
					entrys[i] = buffers[latest_index % N];
					--latest_index;
				}
				return entrys;
			}

			inline const std::pair<T,T> Quantile(size_t num,float qt)
			{
				assert(qt>0);
				assert(qt<1);

				std::pair<T,T> res;
				auto vec = GetLatestNEntryes(num);
				if(vec.empty())
				{
					throw EmptyException("quantile vec");
				}
				std::sort(vec.begin(),vec.end());
				//first
				int index_first = num * qt;
				if(vec.size() >= index_first)
				{
					res.first = vec[index_first];
				}
				else
				{
					res.first = vec[vec.size() - 1];
				}

				//second
				int index_second = num * (1-qt);
				if(vec.size() >= index_second)
				{
					res.second = vec[index_second];
				}
				else
				{
					res.second = vec[vec.size() - 1];
				}
				return res;
				
			}

			inline const T& GetLatestNthEntrytoRead(size_t index) const
			{
				auto size = std::min(head, N);
				auto minN = std::min(index, size -1);
				return buffers[(head - minN - 1) % N];
			}

			bool Empty() { return head == 0; }


			float averagefun(std::function<float(T&)> func, size_t num)
			{
				float total_value = 0;
				float average_value = std::nanf("");
				size_t latest_index = head - 1;
				auto size = std::min(head, N);

				auto minN = std::min(num, size);
				for (auto i = 0; i < minN; i++)
				{
					total_value += func(buffers[latest_index % N]);
					--latest_index;
				}
				average_value = (float)total_value / minN;
				return average_value;
			}

			float average(size_t num)
			{
				float total_value = 0;
				size_t latest_index = head - 1;
				auto size = std::min(head, N);

				auto minN = std::min(num, size);
				for (auto i = 0; i < minN; i++)
				{
					total_value += buffers[latest_index % N];
					--latest_index;
				}
				return (float)total_value / minN;
			}

			float sum(size_t num)
			{
				float total_value = 0;
				size_t latest_index = head - 1;
				auto size = std::min(head, N);

				auto minN = std::min(num, size);
				for (auto i = 0; i < minN; i++)
				{
					total_value += buffers[latest_index % N];
					--latest_index;
				}
				return (float)total_value;
			}

			float variance(size_t num)
			{
				float total_value = 0;
				size_t latest_index = head - 1;
				auto size = std::min(head, N);

				auto mean = average(num);
				auto minN = std::min(num, size);
				for (auto i = 0; i < minN; i++)
				{
					total_value += (buffers[latest_index % N] - mean) * (buffers[latest_index % N] - mean);
					--latest_index;
				}
				return (float)total_value / minN;
			}

		private:
			std::array<T, N> buffers;
			size_t head;
		};

		typedef CircleArray<float, 1024> ParamArray;

		//market making mode
		struct StrategyMode {
			enum type {
				INACTIVE = 0,
				FOLLOW = 1,
				ABM = 2,
				MR = 3,
				GP = 4,
				MIX = 5,
			};
		};

		class future_strategy;
		////////////////////////////////////////////////////////////////////////////////////
		//定义order control类，中性价格，价差，开平方向，挂单手数，全在这里计算
		//
		class market_making_model
		{
		public:
			market_making_model(const std::string& instrument_id_, FutureParameter fp, int md_id);
			~market_making_model() = default;

			void updatePos(const Position& pos, float floatPnl);
			bool isReady(int64_t now_nano);
			void updateTargetQuotes(const Quote& quote);
			void updateBenchmarkQuotesArray(const QuoteArray* quotesArray);
			void updateBenchmarkQuotes(const Quote& quote);
			void updateBenchmarkB0(const float bench_b0);

			void updateCalendarSpread(const Quote& quote, const Quote& benchquote);
			void updateInstantPrice(const Quote& benchquote);
			void updateOFI(const float OFI_, const float drft_pred_);

			bool order_empty();

			void calculate(const Quote& benchquote);
			void calculate_eg(const Quote& benchquote);
			void calculate_pvc(const Quote& benchquote);
			void update_nanotime(int64_t now_nano);
			std::vector<int> get_oneway_pending_order_ids()
			{
				std::vector<int> pending_orders;
				for (const auto& opo : oneway_pending_orders)
				{
					pending_orders.push_back(opo.first);
				}
				return pending_orders;
			}

			std::vector<int> get_doubleway_pending_order_ids()
			{
				std::vector<int> pending_orders;
				for (const auto& dpo : doubleway_pending_orders)
				{
					pending_orders.push_back(dpo.first);
				}
				return pending_orders;
			}

			std::vector<int> get_pending_order_ids()
			{
				std::vector<int> poids(get_oneway_pending_order_ids());
				auto doids = get_doubleway_pending_order_ids();
				poids.insert(poids.end(), doids.begin(), doids.end());
				return poids;
			}

			OrderOpenClose::type SellDirection;
			OrderOpenClose::type BuyDirection;

			double bid_price;
			double ask_price;
			double send_bid_price;
			double send_ask_price;
			double bid_adjust = 0;
			double ask_adjust = 0;

			int bid_qty;
			int ask_qty;
			int send_bid_qty;
			int send_ask_qty;

			bool read;
			bool PnLsuspend;

			std::map<uint64_t, const common::mm_quote*> doubleway_pending_orders;
			std::map<uint64_t, common::Order*> oneway_pending_orders;

			std::map<uint64_t, Order> wait_orders;
			bool isOrderSent = false;
			bool isOrderReceived = true;
			bool isOnQuote = true;
			bool isTradeUpdated = true;

			std::string instrument_id;
			Instrument* inst_info = nullptr;
			int total_pos;      //总持仓

			bool terminate = false;
			bool closepos = false;
			Quote* quote;
			Quote myquote;

			bool CalSpdMode = true;
			bool auto_coef = false;

		private:
			int md_id_;
			FutureParameter mm_param;
			std::string exchange_id;
			int64_t start_time;

			int total_long_pos;
			int total_short_pos;
			int yst_long_pos;
			int yst_short_pos;


			int Quantity;		//挂单量
			int hedgedholdPosition;	//持仓量
			int positionLimit;	//仓位限制
			int required_spreadntick;
			int close2expiration;
			double required_spread;


			StrategyMode::type strategyMode = StrategyMode::FOLLOW;

			QuoteArray target_quotes;
			QuoteArray benchmark_quotes;

			bool useMidBenchPrice = false;
			float theoPrice;
			float latest_micro_benchmark;
			float micro_benchmark_ave;
			float mid_benchmark_ave;
			float micro_target_ave;
			float mid_target_ave;
			float latest_micro;
			float latest_mid;
			float calspd;
			float calspdAdjust = 0;
			double mktspd = 10;
			double mktspd_last = 10;

			float muPrice=0;
			float mr_coeff = 1;

			float realtimePnL;
			float PnLlimit;// note： 控制盈亏上限

			int64_t now_nanotime = 0;
			int64_t last_nanotime = 0;
			int time_limit;

			float var0 = 0;
			ParamArray var_t;
			float b0 = 0;
			ParamArray b_t;
			float bench_b0_ = 0;
			ParamArray drift_t;
			float b0_adj = 0;
			float b0_long = 0;

			float b_coeff = 0.5;

			float OFI = 0;
			ParamArray OFI_t;
			float drft_pred = 0;
			ParamArray drft_pred_t;

			ParamArray TheoPrices;

			float q = 0;
			ParamArray dPosition;

			ParamArray quote_delays;
			ParamArray mktspd_t;
			ParamArray jumpEvent;
			ParamArray jumpCounts;
			ParamArray jumpRange;

			float askvolume = 0;
			float bidvolume = 0;

			std::shared_ptr<spdlog::logger> mmlogger_;
			std::shared_ptr<spdlog::logger> mmqlogger_;

			std::string mmlogger_name;
			std::string mmqlogger_name;
			std::string influxdb_url;
			std::unique_ptr<influxdb::InfluxDB> influxdb_;

			float bid_base;
			float ask_base;

			// note：统计不同价差累积时间
			// modify：应该具备单独的类来统计做市时间
			std::map<double, float> active_mmtime; // 记录双边报价时间
			friend class future_strategy;
		};
	}
}
