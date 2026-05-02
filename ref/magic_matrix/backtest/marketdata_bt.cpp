#include "marketdata_bt.h"
#include "writer.h"
#include "mm_log.h"
#include "influxdb/InfluxDBFactory.h"
#include "influxdb/InfluxDBException.h"
#include "ThostFtdcUserApiStruct.h"
#include "ctp/serialize_ctp.h"
#include "ctp/ctp.h"
#include "oms_contain.h"
#include "mm_order.h"
#include "config.h"

#include <chrono>
#include <regex>
#include <algorithm>
#include <limits>

using namespace magic_matrix::td::broker;
using namespace magic_matrix::td::backtest;
using namespace magic_matrix::common;
using namespace influxdb;
using namespace liquibook::book;

bool magic_matrix::md::backtest::MarketDataBT::init(const Json::Value& md_node)
{
	logger_ =  create_logger("backtest_md",category::BACKTEST,true);
	//paremeter
	this->url_ = md_node["protocol"].asString() + "://" + md_node["url_md"].asString();
	this->username_ = md_node["username"].asString();
	this->password_ = md_node["password"].asString();
	this->database_ = md_node["database"].asString();
	this->oms_dir_ = md_node["oms_dir"].asString();
	
	//bentchmark instrument
	auto [system_root, trading_day_, mid, tid] = Config::GetBasicInfo();
	auto strategy_list = system_root["strategy"];
	for (unsigned int si = 0; si < strategy_list.size(); si++)
	{
		this->benchmark_ = strategy_list[si]["instrument_ids"]["futures"]["benchmark"].asString();
	}

	//parse task
	auto days = md_node["days"].asString();
	std::vector<std::string> task_days;
	boost::split(task_days,days,boost::is_any_of(" ,"), boost::token_compress_on);
	if(task_days.size() < 2)
	{
		SPDLOG_LOGGER_ERROR(logger_,"days fromat error,example [days:\"2020-07-30,2020-07-31\"]");
	}

	for(size_t i = 1;i< task_days.size();i++)
	{

		auto task_list = md_node["tasks"];
		one_day_task odt;
		for (Json::Value::ArrayIndex j = 0; j < task_list.size(); j++)
		{
			auto task_node = task_list[j];
			task &t = odt.tasks[j];
			auto trading_day = t.type == task_type::Nigth ? task_days[i-1] : task_days[i];

			//time format YYYY-MM-DDThh:mm::ss
			t.begin_time =trading_day+ "T" + task_node["begin_time"].asString();
			t.end_time = trading_day + "T" + task_node["end_time"].asString();
			t.task_per_miniter = task_node.get("task_per_time", 5).asInt();
			if (task_node["begin_time"].asString() == "0" || task_node["end_time"].asString() == "0")
			{
				t.task_per_miniter = 0;
			}
		}
		tasks_.push_back(odt);
	}
	
	if (tasks_.empty())
	{
		SPDLOG_LOGGER_ERROR(logger_,"no task to process");
		return false;
	}

	//ringbuffer
	int ring_len = md_node.get("RBLen", 100000).asInt();
	if (ring_len < 100000)
		ring_len = 100000;

	quote_writer = Writer::register_writer(MD, ring_len);
	Writer::register_writer(BTMARKET_ORDER, ring_len);
	quote_allocator.allocate(ring_len);

	SPDLOG_LOGGER_INFO(logger_,"(url) {} (database) {} (username) {} (password) {} ",
		url_, database_, username_, password_);

	return true;
}

void magic_matrix::md::backtest::MarketDataBT::on_start()
{
	fetch_data_thread_ = std::thread(std::bind(&MarketDataBT::fetch_data, this));
	send_order_thread_ = std::thread(std::bind(&MarketDataBT::send_orders, this));
}


bool  magic_matrix::md::backtest::MarketDataBT::subscribe(const std::vector<std::string>& instrument_ids)
{
	for (const auto& ins : instrument_ids)
	{
		queue_ptr qq = std::make_shared<std::queue<Quote*>>();
		quote_map_[ins] = qq;

		if (ins != benchmark_)
		{
			simulate_market_orders_[ins] = std::make_shared<SimulateMarketOrder>(ins,trading_day_ , oms_dir_);
		}

	}
	on_start();
	return true;

}

bool magic_matrix::md::backtest::MarketDataBT::connect()
{
	m_md_state = BrokerState::type::Ready;
	event e;
	e.etype = MsgType::MDLogin;
	e.gen_time = mm_time::now_in_nano();
	e.ptr = nullptr;
	quote_writer.writer->push(e, true);
	return true;
}

void magic_matrix::md::backtest::MarketDataBT::from_influxdb(const std::vector<influxdb::Point>& points, queue_ptr& quote, const std::string& instrument_id)
{
	for (const auto& p : points)
	{
		//get tags field
		Quote* q = quote_allocator.data();
		CThostFtdcDepthMarketDataField cdf;
		auto json_value = "{" + p.getJsonlFields() + "}";
		nlohmann::json cdf_json = nlohmann::json::parse(json_value);
		from_json(cdf_json, cdf);
		from_ctp(cdf, *q);

		//instrument_id is the strategy's instrument_id
		q->set_instrument_id(instrument_id);
		quote->push(q);
	}
}

std::string magic_matrix::md::backtest::MarketDataBT::get_product_by_symbol(const std::string& symbol)
{
	std::string product;
	std::regex re("[a-zA-z]+");
	std::smatch match;
	if (std::regex_search(symbol, match, re))
	{
		product = boost::to_upper_copy(match.str());
	}
	else
	{
		SPDLOG_LOGGER_ERROR(logger_,"regex can't match symbol {}", symbol);
	}
	return "fut_" + product;
}

void magic_matrix::md::backtest::MarketDataBT::fetch_data()
{
	//url example "http://127.0.0.1:8086@admin:admin_pwd/?db=CTP_Format_MD"
	auto url = url_ + "@" + username_ + ":" + password_ + "/?db=" + database_;
	try
	{
		for (const auto& day_task : tasks_)
		{
			// 夜盘与第二天的开盘情况不一致，需要重新
			for (const auto& q : quote_map_)
			{	
				if(q.first != benchmark_)
				simulate_market_orders_[q.first]->reset_first_quote();
			}

			for(const auto&t :day_task.tasks)
			{
				if (t.task_per_miniter == 0) continue;
				//split task because if you query large amount result, this process will be very slow,every query may in 5min
				auto time_begin = mm_time::time_from_string(t.begin_time);
				auto time_end = mm_time::time_from_string(t.end_time);

				auto total_seconds = std::chrono::duration_cast<std::chrono::seconds>(time_end - time_begin).count();
				auto task_num = ceil((float)total_seconds / (t.task_per_miniter * 60));

				for (auto i = 0; i < task_num; i++)
				{
					for (const auto& q : quote_map_)
					{
						//fetch data from influxdb query example "select * from fut_EG where InstrumentID='EG2012' and time > '2020-07-13T09:00:00Z' and time < '2020-07-13T09:00:00Z' + 1d"
						auto instrument_upper_lowcase = boost::to_upper_copy(q.first);
						std::string query_sql;
						if((i+1)*t.task_per_miniter*60 > total_seconds)  //如果最后的时间大于time_end，则以time_end的时间为结束时间
						{
							query_sql = "select * from " + get_product_by_symbol(q.first) + " where InstrumentID= " + std::string("'") + instrument_upper_lowcase + "'" +
							" and time >= " + "'" + t.begin_time + "'" + "+ " + std::to_string(i * t.task_per_miniter) + "m" +
							" and time < " + "'" + t.end_time + "'";
						}
						else
						{
							query_sql = "select * from " + get_product_by_symbol(q.first) + " where InstrumentID= " + std::string("'") + instrument_upper_lowcase + "'" +
							" and time >= " + "'" + t.begin_time + "'" + "+ " + std::to_string(i * t.task_per_miniter) + "m" +
							" and time < " + "'" + t.begin_time + "'" + "+ " + std::to_string((i + 1) * t.task_per_miniter) + "m";
						}
					
						//SPDLOG_LOGGER_DEBUG(query_sql);
						auto influxdb = influxdb::InfluxDBFactory::Get(url);
						std::vector<Point> points = influxdb->query(query_sql);
						if (points.empty()) continue;
						auto& qs = quote_map_[q.first];
						from_influxdb(points, qs, q.first);
					}

					std::vector<size_t> length;
					for (const auto& q : quote_map_)
					{
						length.push_back(q.second->size());
					}

					auto min_length = std::min_element(length.begin(), length.end());
					for (size_t i = 0; i < *min_length; i++)
					{
						align_quote();
					}
				}

				//process remainning quotes
				{
					std::vector<size_t> length;
					for (const auto& q : quote_map_)
					{
						length.push_back(q.second->size());
					}

					auto max_length = std::accumulate(length.begin(), length.end(), 0);
					for (auto i = 0; i < max_length; i++)
					{
						auto quote_finish = [this]() -> bool
						{
							bool finish = true;
							for (const auto& q : quote_map_)
							{
								finish = finish & q.second->empty();
							}
							return finish;
						};
						if (quote_finish())
						{
							break;
						}
						align_quote();
					}
				}
				SPDLOG_LOGGER_WARN(logger_,"{} break", t.begin_time);
			}
		}

	}
	catch (const InfluxDBException& e)
	{
		SPDLOG_LOGGER_ERROR(logger_,"fetch data failed!, error msg is {}", e.what());
		return;
	}
	catch (const nlohmann::detail::parse_error& e)
	{
		SPDLOG_LOGGER_ERROR(logger_,"json parse error!, error msg is {}", e.what());
		return;
	}
	catch (...)
	{
		SPDLOG_LOGGER_ERROR(logger_,"unknow error occured!");
		return;
	}

	done_.store(true);


	SPDLOG_LOGGER_WARN(logger_,"data fetch done");
}


void magic_matrix::md::backtest::MarketDataBT::send_orders()
{

	while (1)
	{
		std::unique_lock<std::mutex> lk(mut_);
		data_cond_.wait_for(lk, std::chrono::milliseconds(10000), [this] {return !syn_quote_.empty(); });

		if (syn_quote_.empty() && done_)
		{
			break;
		}

		std::vector<Quote*> data;
		data.swap(syn_quote_);
		lk.unlock();
		data_cond_.notify_one();
		process(data);
	}
	SPDLOG_LOGGER_WARN(logger_,"backtest finished...");
}


void magic_matrix::md::backtest::MarketDataBT::process(const std::vector<common::Quote*>& quotes)
{
	for (const auto& q : quotes)
	{
		//������Լ���͵�������棬ֱ���Ƹ�����
		if (q->get_instrument_id() == benchmark_)
		{
			/*Quote* qr = quote_allocator.data();
			*qr = q;*/

			event e;
			e.etype = MsgType::Quote;
			e.gen_time = mm_time::now_in_nano();
			e.ptr = q;
			quote_writer.writer->push(e, true);
		}
		else
		{
			auto smo = simulate_market_orders_[q->get_instrument_id()];
			smo->next_tick(*q);
		}

	}
}

void magic_matrix::md::backtest::MarketDataBT::align_quote()
{
	int64_t min_timestamp = std::numeric_limits<int64_t>::max();
	for (const auto& q : quote_map_)
	{
		//find min element from each queue
		if (!q.second->empty())
		{
			auto& quote = q.second->front();
			if (quote->data_time < min_timestamp)
			{
				min_timestamp = quote->data_time;
			}
		}

	}
	//get aligned smile quote
	std::unique_lock<std::mutex> lk(mut_);
	data_cond_.wait(lk, [this] {return syn_quote_.empty(); });

	for (auto& q : quote_map_)
	{
		if (!q.second->empty())
		{
			auto& quote = q.second->front();
			if (quote->data_time - min_timestamp <= 500 * time_unit::MILLISECONDS_PER_SECOND)
			{
				syn_quote_.push_back(quote);
				q.second->pop();
			}
		}
	}
	lk.unlock();
	data_cond_.notify_one();
}
