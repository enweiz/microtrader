#include "future_strategy.h"
#include "ctp/marketdata_ctp.h"
#include "mm_time.h"
#include "config.h"
#include "SQLite/instrument_contain.h"

#include <algorithm>
#include <iostream>

using namespace magic_matrix::strategy;
using namespace magic_matrix::common;
using namespace influxdb;

int idx = 0;

future_strategy::future_strategy(const std::string& stra_name, int stra_id,const std::string& date,
	const std::string& strategy_dir, uint32_t md,uint32_t td):Strategy(stra_name,stra_id,date, strategy_dir,md,td),
	micro_benchmark_ave(0)
{
	influxdb_url = "http://127.0.0.1:8086@admin:admin_pwd/?db=magic_matrix";
	influxdb_ =  influxdb::InfluxDBFactory::Get(influxdb_url);
}

void future_strategy::init_instrument(const std::string& benchmark, const std::vector<std::string>& market_making)
{
	//要判断一下空值
	benchmark_instrument_ = benchmark;
	market_making_instrument_ = market_making;
}


std::vector<std::string> future_strategy::subscribe_instruments()
{
	std::vector<std::string> vec(market_making_instrument_);

	//benthmark instrument
	vec.push_back(benchmark_instrument_);

	return vec;
	
}

void future_strategy::pre_start(Context_ptr context)
{
	////add timer
	if(md_id != 0)
	{
		/*using namespace boost::gregorian;
		using namespace boost::posix_time;

		ptime begin(second_clock::local_time());
		ptime today(day_clock::local_day());
		auto end_morning = today + morning_break;
		uint32_t interval = 3000;
		timer_indexs_.push_back(context->add_time_interval(interval, (end_morning- begin).total_milliseconds(), [this,context]()
		{
		    terminate(context);
		}));

		auto end_afternoon = today + afternoon_break;
		timer_indexs_.push_back(context->add_time_interval(interval, (end_afternoon - begin).total_milliseconds(), [this, context]()
		{
			terminate(context);
		}));

		auto end_night = today + night_break;
		timer_indexs_.push_back(context->add_time_interval(interval, (end_night - begin).total_milliseconds(), [this, context]()
		{
			terminate(context);
		}));*/
	}

	for (const auto& target : market_making_instrument_)
	{
		FutureParameter fp = Config::get_future_parameter(target);
		target_models_[target] = std::make_shared<market_making_model>(target, fp, md_id);
	}

	//开启先不报价
	stop_mm(context);

	//回测和实盘的路径区分开
	auto category = md_id == 0 ? category::BACKTEST : category::STRATEGY;
	std::string log_lv = md_id == 0 ? "info" : "off";

	if (md_id == 0) 
	{
		stlogger_ = create_logger("future_strategy" , category, false, log_lv);
	}
}

bool future_strategy::check_quote(const Quote &quote)
{
	auto instrument_id = quote.get_instrument_id();

	if ( (quote.ask_price[0] == 0) || (quote.bid_price[0] == 0) || (quote.ask_volume[0] == 0) || (quote.bid_volume[0] == 0) )
	{
		//单边行情
		printf("[waring] %s one side unquoted ...\n", instrument_id.data());
		return false;
	}
	else if((quote.ask_price[0] == quote.upper_limit_price) || (quote.bid_price[0] == quote.lower_limit_price) )
	{
		//涨跌停
		if (quote.ask_price[0] == quote.upper_limit_price)
		{
			printf("[waring] %s is on upper limit price ...\n", instrument_id.data());
		}
		if (quote.bid_price[0] == quote.lower_limit_price)
		{
			printf("[waring] %s is on lower limit price ...\n", instrument_id.data());
		}
		return false;
	}
	else
	{
		return true;
	}
}

void future_strategy::on_quote(Context_ptr context, const Quote &quote)
{
	auto instrument_id = quote.get_instrument_id();

	//判断是否为target合约
	// note： traget_models_在构造时候不含主力合约
	if(target_models_.count(instrument_id) > 0)
	{
		// get the latest target instrument quote
		// note: isOnQuote状态变量
		auto hfmm = target_models_[instrument_id];

		if(!check_quote(quote))
		{
			if(!hfmm->terminate)
			{
				hfmm->terminate = true;
				printf("[Action] %s quote is not ready, stop mm...\n", instrument_id.data());
			}
			//cancel all active orders if terminate
			if (hfmm->terminate && !hfmm->order_empty())
			{
				cancel_orders(context, hfmm);
			}
			return;
		}
		
		//update all benchmark Quotes
		//hfmm->updateBenchmarkQuotesArray(&benchmark_quotes_array);
		if(instrument_id == benchmark_instrument_)
		{ 	hfmm->terminate = true;		}

		//update the latest benchmark quotes
		if(!benchmark_quotes_array.Empty())
		{
			Quote latest_benchmark = benchmark_quotes_array.GetLatestNthEntrytoRead(0);
			hfmm->updateCalendarSpread(quote, latest_benchmark);
		}

		// // note：在market making model类中更新行情
		// hfmm->updateTargetQuotes(quote);
		// hfmm->updateBenchmarkQuotes(latest_benchmark);
		// hfmm->updateBenchmarkB0(bench_b0);

		//每次有新行情来时更新行情和计算信息
		auto pos = context->get_position_by_instrument(instrument_id);
		// note：在book类中计算浮动盈亏，返回浮动盈亏加平仓盈亏
		auto pnl = context->com_pnl(instrument_id);

		// note：更新做市模型仓位和pnl信息，在其中控制pnl止损线
		hfmm->updatePos(pos, pnl);

	}
	//判断是否为benchmark合约
	if(instrument_id == benchmark_instrument_)
	{
		if(!check_quote(quote))
		{
			for(const auto& target : target_models_)
			{
				auto hfmm = target.second;
				if(!hfmm->terminate)
				{
					hfmm->terminate = true;
					printf("[Action] benchmark %s quote is not ready, stop all mm...\n", instrument_id.data());
				}
				//cancel all active orders if terminate
				if (hfmm->terminate && !hfmm->order_empty())
				{
					cancel_orders(context, hfmm);
				}
			}
			return;
		}


		// get the latest Benchmark instrument quote
		this->updateBenchmarkQuotes(quote);

		float latest_bench_mid = 0.5 * (quote.ask_price[0] + quote.bid_price[0]);
		float latest_benchmark_micro = (float)(quote.bid_price[0] * quote.ask_volume[0] + quote.ask_price[0] * quote.bid_volume[0]) / (quote.bid_volume[0] + quote.ask_volume[0]);
		
		auto Last_bench_quote = benchmark_quotes_array.GetLatestNthEntrytoRead(1);
		float last_bench_mid = 0.5 * (Last_bench_quote.ask_price[0] + Last_bench_quote.bid_price[0]);
		
		float lambdab = 0.01;
		//最新mid减去次新mid
		float drft = latest_bench_mid - last_bench_mid;
		bench_b0 = lambdab * drft + (1 - lambdab) * bench_b0;


		///////////////////////////////////////////////
			//计算主力OFI
		float demand_incremental;
		float supply_incremental;
		//demand_incremental
		if(quote.bid_price[0] > Last_bench_quote.bid_price[0])
		{
			demand_incremental = quote.bid_volume[0];
		}
		else if(quote.bid_price[0] < Last_bench_quote.bid_price[0])
		{
			demand_incremental = - Last_bench_quote.bid_volume[0];
		}
		else
		{
			demand_incremental = quote.bid_volume[0] - Last_bench_quote.bid_volume[0];
		}
		//supply_incremental
		if(quote.ask_price[0] < Last_bench_quote.ask_price[0])
		{
			supply_incremental = quote.ask_volume[0];
		}
		else if(quote.ask_price[0] > Last_bench_quote.ask_price[0])
		{
			supply_incremental = - Last_bench_quote.ask_volume[0];
		}
		else
		{
			supply_incremental = quote.ask_volume[0] - Last_bench_quote.ask_volume[0];
		}
		
		float OFI = demand_incremental - supply_incremental;

		float param_alpha = 0.5070;
		float param_k = 0.00998949;
		float drft_pred = param_k * param_alpha * OFI;
		/////////////////////////////////////////////////////////////

			
		for (const auto& target : target_models_)
		{
			auto hfmm = target.second;

			if(!std::isnan(hfmm->mid_target_ave) && !std::isnan(hfmm->micro_benchmark_ave))
			{

				hfmm->isOnQuote = true;

				hfmm->updateInstantPrice(quote);

				if(hfmm->close2expiration == 1)
				{
					hfmm->updateOFI(OFI,drft_pred);
				}

				hfmm->calculate(quote);

				// note：行情为空时进行变更
				if (hfmm->bid_price == hfmm->send_bid_price && 
					hfmm->ask_price == hfmm->send_ask_price && 
					hfmm->bid_qty == hfmm->send_bid_qty && 
					hfmm->ask_qty == hfmm->send_ask_qty &&
					!hfmm->order_empty() )
				{
					SPDLOG_DEBUG("same quote info, keep order ...");
				}
				else 
				{
					SPDLOG_DEBUG(" delete orders and now orders' number is");
					// note：第一步、如果单边队列不为空，清空单边
					if(!hfmm->oneway_pending_orders.empty())
					{
						cancel_oneway_pending_orders(context, hfmm);
					}

					// note：第二步、如果计算结果为单边报价，则取消所有双边报价，双边报单为顶单模式不需要取消
					if((hfmm->bid_qty == 0) || (hfmm->ask_qty == 0)) 
					{
						if (!hfmm->doubleway_pending_orders.empty())
						{
							cancel_doubleway_pending_orders(context, hfmm);
						}
					}


					//用在on_order，撤单后没有收到确认追加时用
					hfmm->isOrderSent = false;

					int64_t now_nano = mm_time::now_in_nano();
					// 没有挂单并且ready
					// note：第三步、报单
					// note：策略出发了下单逻辑 & 没有发过单 & 已经接收到订单
					if (hfmm->isReady(now_nano) && !hfmm->isOrderSent && hfmm->isOrderReceived && hfmm->isTradeUpdated)
					{

						SPDLOG_DEBUG( "市场更新挂单...send order : {}" , instrument_id );

						hfmm->update_nanotime(now_nano);

						// //双边报单
						if ((hfmm->bid_qty != 0) && (hfmm->ask_qty != 0))
						{
							context->insert_mm_quote_order(*(hfmm->inst_info), hfmm->bid_price, hfmm->bid_qty, hfmm->ask_price, hfmm->ask_qty, hfmm->BuyDirection, hfmm->SellDirection);
							//context->insert_mm_quote_order(*(hfmm->inst_info), quote.lower_limit_price + idx % 5  ,1, quote.upper_limit_price - idx % 5,1, hfmm->BuyDirection, hfmm->SellDirection);
							hfmm->isOrderSent = true;
							hfmm->isOrderReceived = false;

							// note： 全局静态变量，是否要取消
							idx++;
						}
						//单边报单
						// note：单边等待队列为空
						// note：单边与双边报单应该由状态变量控制？
						else if (hfmm->oneway_pending_orders.empty())
						{
							context->insert_order(*(hfmm->inst_info), hfmm->bid_qty, hfmm->bid_price, hfmm->BuyDirection, PriceType::Limit);
							context->insert_order(*(hfmm->inst_info), hfmm->ask_qty, hfmm->ask_price, hfmm->SellDirection, PriceType::Limit);
							//context->insert_order(*(hfmm->inst_info),1, quote.lower_limit_price + idx % 5, hfmm->BuyDirection, PriceType::Limit);
							//context->insert_order(*(hfmm->inst_info),-1, quote.upper_limit_price - idx % 5, hfmm->SellDirection, PriceType::Limit);
							hfmm->isOrderSent = true;
							hfmm->isOrderReceived = false;
							idx++;
						}

					}
					
					// note：应该由发单序号来控制是否发单
					hfmm->send_bid_price = hfmm->bid_price;
					hfmm->send_ask_price = hfmm->ask_price;
					hfmm->send_bid_qty = hfmm->bid_qty;
					hfmm->send_ask_qty = hfmm->ask_qty;	
				}	
			}
		}

		if (md_id != 0)
		{
			//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
			// modify：实盘数据库采用实际数据
			// modify：把每次报单参数写入实际数据库
			influxdb_->write(Point{ "future_strategy_md"  }.
				addField("data_time",mm_time::strftime(quote.data_time)).
				addTag("instrument_id", instrument_id).
				addField("v01", quote.bid_price[0]).
				addField("v02", quote.bid_volume[0]).
				addField("v03", quote.ask_price[0]).
				addField("v04", quote.ask_volume[0]).
				addField("v05", drft).
				addField("v06", bench_b0).
				addField("v07", micro_benchmark_ave).
				addField("v08", latest_benchmark_micro).
				addField("v09", OFI).
				addField("v10", drft_pred).
				addField("v11", float(quote.volume))
				);
		}

		//计算market order
		// note：计算market quote等信息应该放在行情单独更新模块
		// Quote last_quote_ = benchmark_quotes_array.GetLatestNthEntrytoRead(1);
		// int dvolume = quote.volume - last_quote_.volume;
		// int dturnover = quote.turnover - last_quote_.turnover;

		// int mkt_bid_vol;
		// int mkt_ask_vol;

		// if (dvolume > 0)
		// {
		// 	int unit = round(2 * dturnover / (last_quote_.ask_price[0] + last_quote_.bid_price[0]));
		// 	float Amt = dturnover == 0 ? 0 : dturnover / unit;

		// 	mkt_bid_vol = (dvolume * last_quote_.ask_price[0] - Amt) / (last_quote_.ask_price[0] - last_quote_.bid_price[0]);
		// 	mkt_ask_vol = (Amt - dvolume * last_quote_.bid_price[0]) / (last_quote_.ask_price[0] - last_quote_.bid_price[0]);
		// 	if (mkt_bid_vol < 0)
		// 	{
		// 		mkt_bid_vol = 0;
		// 		mkt_ask_vol = dvolume;
		// 	}
		// 	if (mkt_ask_vol < 0)
		// 	{
		// 		mkt_bid_vol = dvolume;
		// 		mkt_ask_vol = 0;
		// 	}

		// 	//CZC quote data doesn't support market order logic
		// 	if (strcmp(quote.exchange_id, "CZCE") == 0)
		// 	{
		// 		if ((quote.ask_price[0] + quote.bid_price[0]) < (last_quote_.ask_price[0] + last_quote_.bid_price[0]))
		// 		{
		// 			mkt_bid_vol = dvolume;
		// 			mkt_ask_vol = 0;
		// 		}
		// 		else if ((quote.ask_price[0] + quote.bid_price[0]) > (last_quote_.ask_price[0] + last_quote_.bid_price[0]))
		// 		{
		// 			mkt_bid_vol = 0;
		// 			mkt_ask_vol = dvolume;
		// 		}
		// 		else
		// 		{
		// 			mkt_bid_vol = 0.5 * dvolume;
		// 			mkt_ask_vol = 0.5 * dvolume;
		// 		}
		// 	}
		// }
		// else
		// {
		// 	mkt_bid_vol = 0;
		// 	mkt_ask_vol = 0;
		// }

		// mkt_bid_volumes.Enqueue(mkt_bid_vol);
		// mkt_ask_volumes.Enqueue(mkt_ask_vol);

		// auto temp = mkt_bid_volumes.sum(500);
		// auto temp2 = mkt_ask_volumes.sum(500);
		// auto i = 1;
	}

}

// note：onOrder只更新isOrderReceived
// note：onOrder只删除pending_orders存在的等待order
void future_strategy::on_order(Context_ptr context, Order *order)
{
	auto parent_id = order->parent_id;
	auto instrument_id = order->get_instrument_id();
	auto hfmm = target_models_[instrument_id];
	auto benchquote = benchmark_quotes_array.GetLatestEntryToRead();
	//单边报的单子
	if (parent_id == 0)
	{	
		// note：order是否读全部事件状态
		// modify：建议修改成为online public函数
		while (order->read_index < order->write_index)
		{
			// note：读取当前未处理事件
			auto order_event = order->events[(order->read_index++) & (order->events.size() - 1)];

			// note：平仓单为Fak状态
			if (order->price_type == PriceType::Fak)
			{
				hfmm->isOrderReceived = true;
			}

			// note: 利用订单状态更改等待队列，消除等待队列中的订单
			if (order_event.status == OrderStatus::Ack)
			{
				hfmm->oneway_pending_orders[order->order_id] = order;
				hfmm->isOrderReceived = true;


				if (md_id != 0)
				{
					//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
					// modify：实盘数据库采用实际数据
					// modify：把每次报单参数写入实际数据库
					influxdb_->write(Point{ "future_strategy"  }.
						addField("data_time",mm_time::strftime(hfmm->quote->data_time)).
						addField("bench_data_time",mm_time::strftime(benchquote.data_time)).
						addTag("instrument_id", instrument_id).
						addField("v01", hfmm->bid_price).
						addField("v02", hfmm->ask_price).
						addField("v03", hfmm->total_pos).
						addField("v04", context->com_pnl(instrument_id)).
						addField("v05", 0).
						addField("v06", 0.0).
						addField("v07", 0).
						addField("v08", (int)order_event.status));
				}
				else
				{
					SPDLOG_LOGGER_INFO(stlogger_, " ,{},{},{},{},{},{}, , , ", 
						mm_time::strftime(hfmm->quote->data_time), 
						instrument_id, hfmm->bid_price, 
						hfmm->ask_price, hfmm->total_pos, 
						context->com_pnl(instrument_id));
				}
			}

			// all order trade or partial trade but order not in trade system's match queue
			else if (order_event.status == OrderStatus::Exec)
			{
				SPDLOG_WARN(" all trade and trade direction is (1:buy,2:sell) {} ", order->way);
				//remove orders from oneway 
				auto order_id = order->order_id;
				if (
					auto found = hfmm->oneway_pending_orders.find(order_id); 
					found != hfmm->oneway_pending_orders.end()
					)
				{
					hfmm->oneway_pending_orders.erase(found);
				}

				hfmm->isOrderReceived = true;
				hfmm->isTradeUpdated = false;

				if (md_id != 0)
				{
					//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
					influxdb_->write(Point{ "future_strategy" }.
						addField("data_time", mm_time::strftime(hfmm->quote->data_time)).
						addField("bench_data_time",mm_time::strftime(benchquote.data_time)).
						addTag("instrument_id", instrument_id).
						addField("v01", hfmm->bid_price).
						addField("v02", hfmm->ask_price).
						addField("v03", hfmm->total_pos).
						addField("v04", context->com_pnl(instrument_id)).
						addField("v05", order->way).
						addField("v06", order->limit_price).
						addField("v07", order_event.volume_traded_once).
						addField("v08", (int)order_event.status));
				}
				else
				{
					SPDLOG_LOGGER_INFO(stlogger_, ",{},{},{},{},{},{},{},{},{} ",
						mm_time::strftime(hfmm->quote->data_time),
						hfmm->instrument_id,
						hfmm->bid_price, hfmm->ask_price,
						hfmm->total_pos,
						context->com_pnl(instrument_id),
						order->way,
						order->limit_price,
						order_event.volume_traded_once
					);
				}
			}
			else if (order_event.status == OrderStatus::PExec_Ack)
			{
				hfmm->isOrderReceived = true;
				if(order_event.volume_traded_once > 0)
				{	hfmm->isTradeUpdated = false;	}

				SPDLOG_WARN(" partial trade and trade direction is (1:buy,2:sell) {} ", order->way);
				if (md_id != 0)
				{
					//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
					influxdb_->write(Point{ "future_strategy" }.
						addField("data_time", mm_time::strftime(hfmm->quote->data_time)).
						addField("bench_data_time",mm_time::strftime(benchquote.data_time)).
						addTag("instrument_id", instrument_id).
						addField("v01", hfmm->bid_price).
						addField("v02", hfmm->ask_price).
						addField("v03", hfmm->total_pos).
						addField("v04", context->com_pnl(instrument_id)).
						addField("v05", order->way).
						addField("v06", order->limit_price).
						addField("v07", order_event.volume_traded_once).
						addField("v08", (int)order_event.status));
				}
				else
				{
					SPDLOG_LOGGER_INFO(stlogger_, ",{},{},{},{},{},{},{},{},{} ",
						mm_time::strftime(hfmm->quote->data_time),
						hfmm->instrument_id,
						hfmm->bid_price,
						hfmm->ask_price,
						hfmm->total_pos,
						context->com_pnl(instrument_id),
						order->way,
						order->limit_price,
						order_event.volume_traded_once
					);
				}
			}

			else if (order_event.status == OrderStatus::Cancel)
			{
				//remove orders from oneway 
				auto order_id = order->order_id;
				if (auto found = hfmm->oneway_pending_orders.find(order_id); 
					found != hfmm->oneway_pending_orders.end()
					)
				{
					hfmm->oneway_pending_orders.erase(found);
				}

				//单边报单追挂
				int64_t now_nano = mm_time::now_in_nano();
				if ((hfmm->bid_qty == 0) || (hfmm->ask_qty == 0))
				{
					if (hfmm->isReady(now_nano) &&
						hfmm->oneway_pending_orders.empty() &&
						!hfmm->isOrderSent &&
						hfmm->isOrderReceived && hfmm->isTradeUpdated &&
						hfmm->isOnQuote)
					{
						SPDLOG_DEBUG("撤单后没有收到确认，在确认后挂单 ...");
						hfmm->update_nanotime(now_nano);

						context->insert_order(*(hfmm->inst_info), hfmm->bid_qty, hfmm->bid_price, hfmm->BuyDirection, PriceType::Limit);
						context->insert_order(*(hfmm->inst_info), hfmm->ask_qty, hfmm->ask_price, hfmm->SellDirection, PriceType::Limit);
						//context->insert_order(*(hfmm->inst_info), 1, hfmm->bid_price - 2, hfmm->BuyDirection, PriceType::Limit);
						//context->insert_order(*(hfmm->inst_info), -1, hfmm->ask_price + 2, hfmm->SellDirection, PriceType::Limit);
						//context->insert_order(*(hfmm->inst_info), 1,hfmm->quote->lower_limit_price + idx % 5, hfmm->BuyDirection, PriceType::Limit);
						//context->insert_order(*(hfmm->inst_info), -1, hfmm->quote->upper_limit_price - idx % 5, hfmm->SellDirection, PriceType::Limit);
						hfmm->isOrderSent = true;
						hfmm->isOrderReceived = false;
						idx++;

					}
				}
			}

			//other final status
			// note：撤单不成功或其他状态将订单从等待队列中消除
			else if (is_final_status(order_event.status) || (order->error_id == 26))
			{
				//remove orders from oneway 
				auto order_id = order->order_id;

				if (auto found = hfmm->oneway_pending_orders.find(order_id); found != hfmm->oneway_pending_orders.end())
				{
					hfmm->oneway_pending_orders.erase(found);
				}
			}
		}
	}
	//双边报价的单腿随便取一边
	else
	{
		//note：通过母单号确定双边报价订单号
		auto qid = parent_id;
		while (order->read_index < order->write_index)
		{
			auto order_event = order->events[(order->read_index++) & (order->events.size() - 1)];
			// note：被顶单
			if (order_event.status == OrderStatus::Cancel)
			{
				if (auto found = hfmm->doubleway_pending_orders.find(qid);
					found != hfmm->doubleway_pending_orders.end()
					)
				{
					// note：大商所顶单只通过单腿来返回双边报价顶单
					if (strcmp(order->exchange_id, "DCE") == 0)
					{
						// modify：通过单独的类来统计做市时间，不要包含在market making mode中
						auto mmq = found->second;
						double spd = mmq->ask->limit_price - mmq->bid->limit_price;

						auto end_time = mmq->trade_time == 0 ? order->cancel_time : mmq->trade_time;
						if (end_time != 0 && order->insert_time!=0)
						{
							float duration = (end_time - order->insert_time) /(1000 * 1000 * 1000); //s
							// modify：修改为整数增加计算速度，单位为微秒
							hfmm->active_mmtime[spd] += duration;
							// SPDLOG_LOGGER_WARN(stlogger_,"qid:{},trade_time:{}, cancel_time:{}, end_time:{} ,insert_time:{} ,duration:{}",
							// qid,
							// mmq->trade_time,order->cancel_time,
							// mm_time::strftime(end_time),mm_time::strftime(order->insert_time),duration);
						}					
					}
					hfmm->doubleway_pending_orders.erase(found);	
				}
			}	
			else if ((order_event.status == OrderStatus::Exec) || (order_event.status == OrderStatus::PExec_Ack))
			{
				SPDLOG_WARN(" execuate");
				if(order_event.volume_traded_once > 0)
				{	hfmm->isTradeUpdated = false;	}

				if (md_id != 0)
				{
					//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
					influxdb_->write(Point{ "future_strategy" }.
						addField("data_time", mm_time::strftime(hfmm->quote->data_time)).
						addField("bench_data_time",mm_time::strftime(benchquote.data_time)).
						addTag("instrument_id", instrument_id).
						addField("v01", hfmm->bid_price).
						addField("v02", hfmm->ask_price).
						addField("v03", hfmm->total_pos).
						addField("v04", context->com_pnl(instrument_id)).
						addField("v05", order->way).
						addField("v06", order->limit_price).
						addField("v07", order_event.volume_traded_once).
						addField("v08", (int)order_event.status));
				}
				else
				{
					SPDLOG_LOGGER_INFO(stlogger_, ",{},{},{},{},{},{},{},{},{} ", 
						mm_time::strftime(hfmm->quote->data_time),
						hfmm->instrument_id,
						hfmm->bid_price,
						hfmm->ask_price,
						hfmm->total_pos,
						context->com_pnl(instrument_id),
						order->way,
						order->limit_price,
						order_event.volume_traded_once);
				}
			}
			else if (order->error_id == 26)
			{
				if (auto found = hfmm->doubleway_pending_orders.find(qid);
					found != hfmm->doubleway_pending_orders.end()
					)
				{
					hfmm->doubleway_pending_orders.erase(found);
				}
			}
		}
	}
}

void future_strategy::on_mm_quote(Context_ptr context, const common::mm_quote* mmq)
{
	auto instrument_id = mmq->instrument_id;
	auto hfmm = target_models_[instrument_id];
	auto benchquote = benchmark_quotes_array.GetLatestEntryToRead();

	if (mmq->status == OrderStatus::Ack)
	{
		hfmm->doubleway_pending_orders[mmq->quote_id] = mmq;
		hfmm->isOrderReceived = true;

		if (md_id != 0)
		{
			//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
			influxdb_->write(Point{ "future_strategy" }
				.addField("data_time", mm_time::strftime(hfmm->quote->data_time))
				.addField("bench_data_time",mm_time::strftime(benchquote.data_time))
				.addTag("instrument_id", instrument_id)
				.addField("v01", mmq->bid->limit_price)
				.addField("v02", mmq->ask->limit_price)
				.addField("v03", hfmm->total_pos)
				.addField("v04", context->com_pnl(instrument_id))
				.addField("v05", 0)
				.addField("v06", 0.0)
				.addField("v07", 0)
				.addField("v08", (int)mmq->status));
		}
		else
		{
			SPDLOG_LOGGER_INFO(stlogger_, " ,{},{},{},{},{},{}, , , ", mm_time::strftime(hfmm->quote->data_time), instrument_id, mmq->bid->limit_price, mmq->ask->limit_price, hfmm->total_pos, context->com_pnl(instrument_id));
		}
	}
	else if (is_final_status(mmq->status))
	{
		//remove orders from mmq;
		/*auto qid = mmq->quote_id;

		if (auto found = hfmm->doubleway_pending_orders.find(qid); found != hfmm->doubleway_pending_orders.end())
		{
			hfmm->doubleway_pending_orders.erase(found);
		}*/

		if (strcmp(mmq->exchange_id, "CZCE") == 0)
		{	
			auto end_time = mmq->trade_time == 0 ? mmq->cancel_time : mmq->trade_time;
			if (end_time != 0 && mmq->insert_time!=0)
			{
				double spd = mmq->ask->limit_price - mmq->bid->limit_price;
				float duration = (end_time - mmq->insert_time)/(1000 * 1000 * 1000);
				hfmm->active_mmtime[spd] += duration;  //s
			}
			
			
		}
	}
	SPDLOG_DEBUG("symbol is {} ,sysqryid is {}", mmq->instrument_id, mmq->QuoteSysID);
}

void future_strategy::on_trade(Context_ptr context, const Trade &trade)
{
	//SPDLOG_WARN(" on trade, id {}, symbol {}, way {} , exec_price {}, trade volume is {}",trade.order_id,trade.get_instrument_id(),(int)trade.way,trade.exec_price,trade.volume);
	
	//交易后更新Pos信息
	auto instrument_id = trade.get_instrument_id();
	auto pos = context->get_position_by_instrument(instrument_id);
	auto hfmm = target_models_[instrument_id];
	
	hfmm->isOnQuote = false;
	hfmm->updatePos(pos, context->com_pnl(instrument_id));
	hfmm->isTradeUpdated = true;
	
	//SPDLOG_DEBUG("on trade: 模型计算 calculate ...");
	//hfmm->calculate();
	SPDLOG_WARN(" on trade, id {}, symbol {}, way {} , exec_price {}, trade volume is {}, total pos is {}",trade.order_id,trade.get_instrument_id(),(int)trade.way,trade.exec_price,trade.volume,int(pos.tot_long_pos-pos.tot_short_pos));

	//cancel all active orders after trade
	if (!hfmm->order_empty())
	{
		cancel_orders(context, hfmm);
	}
}

//send mm_quote selfclosing error handle
void future_strategy::on_error_mm_selfclosing(Context_ptr context, const mm_quote* mmq)
{
	auto instrument_id = mmq->instrument_id;
	auto hfmm = target_models_[instrument_id];

	//用于状态无法恢复时重置
	hfmm->isOrderReceived = true;
	SPDLOG_ERROR("restore order from mm_selfclosing ... mmq quote_id {} ", mmq->quote_id);
}

//send order selfclosing error handle
void future_strategy::on_error_selfclosing(Context_ptr context,  const Order *order)
{
	auto instrument_id = order->get_instrument_id();
	auto hfmm = target_models_[instrument_id];

	//用于状态无法恢复时重置
	hfmm->isOrderReceived = true;
	SPDLOG_ERROR("restore order from selfclosing ... order_id {} ", order->order_id);
}

void future_strategy::cancel_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm)
{
	cancel_oneway_pending_orders(context, hfmm);
	cancel_doubleway_pending_orders(context, hfmm);
	/*
	auto ids = hfmm->get_pending_order_ids();
	for (const auto& id : ids)
	{
		context->cancel_order(id);
	}
	*/
}

void future_strategy::cancel_oneway_pending_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm)
{
	auto ids = hfmm->get_oneway_pending_order_ids();
	for (const auto& id : ids)
	{
		context->cancel_oneway_order(id);
		//SPDLOG_LOGGER_WARN(stlogger_,"cancel oneway order, order id: {}",id);
	}
}

void future_strategy::cancel_doubleway_pending_orders(Context_ptr context, const std::shared_ptr<market_making_model> hfmm)
{
	auto ids = hfmm->get_doubleway_pending_order_ids();
	for (const auto& id : ids)
	{
		context->cancel_mm_quote_order(id);
		//SPDLOG_LOGGER_WARN(stlogger_,"cancel doubleway order, order id: {}",id);
	}
}

void magic_matrix::strategy::future_strategy::syn_time(const common::LoginInfo& loginInfo)
{
	auto system_delay = (double)(loginInfo.loginTime % time_unit::NANOSECONDS_PER_DAY - loginInfo.requestLoginTime % time_unit::NANOSECONDS_PER_DAY)/(1000*1000*1000);
	auto delay = (double)(loginInfo.responseLoginTime - loginInfo.requestLoginTime);
}


void future_strategy::restore()
{
	for (const auto& target : target_models_)
	{
		restore(target.first);
	}

	stopped_ = false;
	terminate_ = false;
}


void future_strategy::restore(const std::string& instrument_id)
{
	if (target_models_.count(instrument_id) > 0)
	{
		auto hfmm = target_models_[instrument_id];
		hfmm->terminate = false;
		hfmm->closepos = false;

		//stop停止更新，restore重置
		hfmm->muPrice = 0;

		//临时修改，用于状态无法恢复时重置
		hfmm->isOrderSent = false;
		hfmm->isOrderReceived = true;
		hfmm->isTradeUpdated = true;
	}
}

void magic_matrix::strategy::future_strategy::adjust_spd(const std::string& instrument_id, double ask_spd_adjust, double bid_spd_adjust)
{
	if (target_models_.count(instrument_id) > 0)
	{
		auto hfmm = target_models_[instrument_id];

		printf("before adjust %s (bid_adjust: %f, ask_adjust: %f)\n", instrument_id.data(),hfmm->bid_adjust, hfmm->ask_adjust);

		if ((ask_spd_adjust < 0) && (ask_spd_adjust < hfmm->ask_adjust - 1))
		{
			hfmm->ask_adjust = hfmm->ask_adjust - 1;
		}
		else
		{
			hfmm->ask_adjust = ask_spd_adjust;
		}

		if ((bid_spd_adjust < 0) && (bid_spd_adjust < hfmm->bid_adjust - 1))
		{
			hfmm->bid_adjust = hfmm->bid_adjust - 1;
		}
		else
		{
			hfmm->bid_adjust = bid_spd_adjust;
		}
		
		printf("after adjust %s (bid_adjust: %f, ask_adjust: %f)\n", instrument_id.data(),hfmm->bid_adjust, hfmm->ask_adjust);
	}
}

void magic_matrix::strategy::future_strategy::adjust_base_spd(const std::string& instrument_id,double ask_base_spd, double bid_base_spd)
{

	if (target_models_.count(instrument_id) > 0)
	{
		auto hfmm = target_models_[instrument_id];

		printf("before adjust %s (base_bid: %f, base_ask: %f)\n", instrument_id.data(), hfmm->bid_base, hfmm->ask_base);

		if (ask_base_spd >= 0)
		{
			hfmm->ask_base = ask_base_spd;
		}

		if (bid_base_spd >= 0)
		{
			hfmm->bid_base = bid_base_spd;
		}
		
		printf("after adjust %s (base_bid: %f, base_ask: %f)\n", instrument_id.data(), hfmm->bid_base, hfmm->ask_base);
	}
}



void magic_matrix::strategy::future_strategy::adjust_drift_coeff(const std::string& instrument_id,double b_coef,double mr_coef)
{

	if (target_models_.count(instrument_id) > 0)
	{
		auto hfmm = target_models_[instrument_id];

		printf("before adjust %s (drift_coeff: %f,  mu_coeff: %f)\n", instrument_id.data(),hfmm->b_coeff,hfmm->mr_coeff);

		if(b_coef == -2 && mr_coef == -2)
		{
			hfmm->auto_coef = true;
			printf("Inst %s auto adjust coef mode is : TURN ON \n", instrument_id.data());
		}
		else
		{
			hfmm->auto_coef = false;
			printf("Inst %s auto adjust coef mode is : TURN OFF \n", instrument_id.data());

			if (abs(b_coef) < 2)
			{
				hfmm->b_coeff = b_coef;
			}
			else
			{
				hfmm->b_coeff = 1;
			}

			if (abs(mr_coef) < 2)
			{
				hfmm->mr_coeff = mr_coef;
			}
			else
			{
				hfmm->mr_coeff = 1;
			}

		}
		
		printf("after adjust %s (drift_coeff: %f,  mu_coeff: %f)\n",  instrument_id.data(),hfmm->b_coeff,hfmm->mr_coeff);
	}
}


void future_strategy::stop_mm(Context_ptr context)
{

	// for (const auto& target : target_models_)
	// {
	// 	auto hfmm = target.second;
	// 	hfmm->terminate = true;
	// }

	// 	//cancel all active orders if terminate
	// 	if (hfmm->terminate && !hfmm->order_empty())
	// 	{
	// 		cancel_orders(context, hfmm);
	// 	}
	// }
	for (const auto& target : target_models_)
	{
		stop_mm(context,target.first);
	}
	
}

void magic_matrix::strategy::future_strategy::stop_mm(Context_ptr context, const std::string& instrument_id)
{
	if (target_models_.count(instrument_id) > 0)
	{
		auto hfmm = target_models_[instrument_id];
		hfmm->terminate = true;

		//if (hfmm->terminate && !hfmm->wait_orders.empty())
		//{
		//	for (const auto& id : hfmm->get_pending_order_ids())
		//	{
		//		SPDLOG_DEBUG(" cancel order ID : {}", id);
		//		context->cancel_order(id);
		//	}
		//}

		//cancel all active orders if terminate
		if (hfmm->terminate && !hfmm->order_empty())
		{
			cancel_orders(context, hfmm);
		}
	}
	//show market_making time
	active_mmtime_summary(instrument_id);
}


void future_strategy::active_mmtime_summary(const std::string& instrument_id)
{
	if(auto found = target_models_.find(instrument_id); found != target_models_.end())
	{
		auto hfmm = found->second;
		printf(" Market making time summary for instrument %s\n",instrument_id.data());
		
		int time_sum = 0;

		for(const auto[spread,time]:hfmm->active_mmtime) 
		{
			if(spread <= hfmm->required_spread)
			{
				printf( " spread: %0.1f time(s): %d\n",spread,(int)time);
				time_sum += time;
			}
		
		}
		printf(" Total time %d hours, %d minutes, %d seconds\n",time_sum/3600, (time_sum%3600)/60,time_sum%60);
	}
}


void future_strategy::terminate(Context_ptr context)
{
	if (!stopped_)
	{
		for (const auto& target : target_models_)
		{
			auto hfmm = target.second;
			hfmm->terminate = true;
			hfmm->closepos = true;
		}
		stopped_ = true;
	}
	
	//cancel order & close position
	std::shared_ptr<market_making_model> hfmm_min_spd(nullptr);
	std::shared_ptr<market_making_model> hfmm_max_pos(nullptr);
	float min_spd = 1000000;
	int max_pos = 0;
	int all_totalpos = 0;
	bool all_empty = true;
	bool all_close = true;
	bool allOrderReceived = true;

	for (const auto& target : target_models_)
	{
		auto hfmm = target.second;
		//update position
		auto pos = context->get_position_by_instrument(target.first);
		auto pnl = context->com_pnl(target.first);
		hfmm->updatePos(pos, pnl);

		all_totalpos = all_totalpos + hfmm->total_pos;
		all_empty = all_empty & hfmm->order_empty();
		all_close = all_close & hfmm->closepos;
		allOrderReceived = allOrderReceived & hfmm->isOrderReceived;

		if (hfmm->closepos && !hfmm->terminate)
		{
			hfmm->terminate = true;
		}
		//cancel all active orders if terminate
		if (hfmm->terminate && !hfmm->order_empty())
		{
			cancel_orders(context, hfmm);
		}

		if (abs(hfmm->total_pos) >= max_pos)
		{
			max_pos = abs(hfmm->total_pos);
			hfmm_max_pos = hfmm;
		}

		if ((hfmm->quote->ask_price[0] - hfmm->quote->bid_price[0]) < min_spd)
		{
			min_spd = (hfmm->quote->ask_price[0] - hfmm->quote->bid_price[0]);
			hfmm_min_spd = hfmm;
		}
	}

	// terminate all instruments
	if (all_close)
	{
		if (all_empty && allOrderReceived)
		{
			auto max_pos_spd = (hfmm_max_pos->quote->ask_price[0] - hfmm_max_pos->quote->bid_price[0]);
			if ((max_pos >= 10) && (max_pos_spd <= 5 * hfmm_max_pos->inst_info->price_tick))
			{
				auto qty = hfmm_max_pos->total_pos > 0 ? -10 : 10;
				auto price = hfmm_max_pos->total_pos > 0 ? hfmm_max_pos->quote->bid_price[0] : hfmm_max_pos->quote->ask_price[0];
				auto way = hfmm_max_pos->total_pos > 0 ? hfmm_max_pos->SellDirection : hfmm_max_pos->BuyDirection;
				
				context->insert_order(*(hfmm_max_pos->inst_info), qty, price,way, PriceType::Fak);
				hfmm_max_pos->isOrderReceived = false;

			}
			else if ((max_pos >= 5) && (max_pos_spd <= 5 * hfmm_max_pos->inst_info->price_tick))
			{
				auto qty = hfmm_max_pos->total_pos > 0 ? -5 :5;
				auto price = hfmm_max_pos->total_pos > 0 ? hfmm_max_pos->quote->bid_price[0] : hfmm_max_pos->quote->ask_price[0];
				auto way = hfmm_max_pos->total_pos > 0 ? hfmm_max_pos->SellDirection : hfmm_max_pos->BuyDirection;
				
				context->insert_order(*(hfmm_max_pos->inst_info), qty, price,way, PriceType::Fak);
				hfmm_max_pos->isOrderReceived = false;

			}
			else if (abs(all_totalpos) >= 10 && (min_spd <= 5 * hfmm_min_spd->inst_info->price_tick))
			{

				auto qty = hfmm_min_spd->total_pos > 0 ? -5 : 5;
				auto price = hfmm_min_spd->total_pos > 0 ? hfmm_min_spd->quote->bid_price[0] : hfmm_min_spd->quote->ask_price[0];
				auto way = hfmm_min_spd->total_pos > 0 ? hfmm_min_spd->SellDirection : hfmm_min_spd->BuyDirection;
					
				context->insert_order(*(hfmm_min_spd->inst_info), qty, price,way, PriceType::Fak);
				hfmm_min_spd->isOrderReceived = false;

			}
			else if (abs(all_totalpos) < 10 && (min_spd <= 5 * hfmm_min_spd->inst_info->price_tick))
			{
				if (all_totalpos != 0)
				{
					auto price = all_totalpos > 0 ? hfmm_min_spd->quote->bid_price[0] : hfmm_min_spd->quote->ask_price[0];
					auto way = all_totalpos > 0 ? hfmm_min_spd->SellDirection : hfmm_min_spd->BuyDirection;

					context->insert_order(*(hfmm_min_spd->inst_info), -all_totalpos, price, way, PriceType::Fak);
					hfmm_min_spd->isOrderReceived = false;
				}
			}
		}
	}
	// terminate some of instruments
	else
	{
		for (const auto& target : target_models_)
		{
			auto hfmm = target.second;
			if(hfmm->closepos)
			{
				close_position(context, target.first);
			}
		}

	}

}

void magic_matrix::strategy::future_strategy::close_position(Context_ptr context, const std::string instrument_id)
{
	if(auto found = target_models_.find(instrument_id); found != target_models_.end())
	{
		auto hfmm = found->second;

		if(hfmm->total_pos == 0)
		{
			SPDLOG_WARN("finish close position...");
			return;
		}

		SPDLOG_WARN("begin closing position...");
		
		hfmm->terminate = true;
		hfmm->closepos = true;

		if (!hfmm->order_empty())
		{
			cancel_orders(context, hfmm);
		}

		if (hfmm->closepos && hfmm->order_empty() && ((hfmm->quote->ask_price[0] - hfmm->quote->bid_price[0]) <= 5 * hfmm->inst_info->price_tick))
		{

			if (abs(hfmm->total_pos) >= 10 && hfmm->isOrderReceived)
			{
				auto qty = hfmm->total_pos > 0 ? -10 : 10;
				auto price = hfmm->total_pos > 0 ? hfmm->quote->bid_price[0] : hfmm->quote->ask_price[0];
				auto way = hfmm->total_pos > 0 ? hfmm->SellDirection : hfmm->BuyDirection;

				context->insert_order(*(hfmm->inst_info), qty, price, way, PriceType::Fak);
				SPDLOG_WARN("close position, qty {} price {} way {}",qty,price,(int)way);
				hfmm->isOrderReceived = false;

			}
			else if (abs(hfmm->total_pos) > 0 && abs(hfmm->total_pos) < 10 && hfmm->isOrderReceived)
			{

				auto price = hfmm->total_pos > 0 ? hfmm->quote->bid_price[0] : hfmm->quote->ask_price[0];
				auto way = hfmm->total_pos > 0 ? hfmm->SellDirection : hfmm->BuyDirection;

				context->insert_order(*(hfmm->inst_info), -hfmm->total_pos, price, way, PriceType::Fak);
				SPDLOG_WARN("close position, qty {} price {} way {}", -hfmm->total_pos,price,(int)way);
				hfmm->isOrderReceived = false;
			}
		}
	}
}


void magic_matrix::strategy::future_strategy::close_position_qty(Context_ptr context, const std::string instrument_id, int qty)
{
	if(auto found = target_models_.find(instrument_id); found != target_models_.end())
	{
		auto hfmm = found->second;

		if(qty == 0)
		{
			SPDLOG_WARN("finish close position...");
			return;
		}
		else if(abs(qty) > 10)
		{
			SPDLOG_WARN("cannot close more than 10 qty...");
		}

		SPDLOG_WARN("begin closing position...");
		
		if ( abs(qty) <= 10 && hfmm->isOrderReceived)
		{
			float sellPrice = max(hfmm->quote->bid_price[0], hfmm->bid_price + hfmm->inst_info->price_tick);
			float buyPrice = min(hfmm->quote->ask_price[0], hfmm->ask_price - hfmm->inst_info->price_tick);
			
			auto price = qty < 0 ? sellPrice : buyPrice;
			auto way = qty < 0 ? hfmm->SellDirection : hfmm->BuyDirection;

			context->insert_order(*(hfmm->inst_info), qty, price, way, PriceType::Fak);
			SPDLOG_WARN("close position, qty {} price {} way {}",qty,price,(int)way);
			hfmm->isOrderReceived = false;
		}
	}
}