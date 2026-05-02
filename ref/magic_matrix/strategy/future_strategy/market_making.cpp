#include "market_making.h"
#include "mm_time.h"
#include "mm_log.h"
#include "SQLite/instrument_contain.h"


using namespace magic_matrix::strategy;
using namespace magic_matrix::common;
using namespace influxdb;


market_making_model::market_making_model(const std::string& instrument_id_, FutureParameter fp, int md_id) :
	md_id_(md_id),
	instrument_id(instrument_id_),
	mm_param(fp),
	time_limit(1),
	micro_benchmark_ave(std::nanf("")),
	mid_target_ave(std::nanf("")),
	calspd(std::nanf("")),
	read(false),
	bid_base(8),
	ask_base(8),
	b_coeff(0.5)
{
	inst_info = instrument_contain::get_instance()->get_instrument((char*)instrument_id.c_str());
	exchange_id = inst_info->exchange_id;

	close2expiration = fp.close_to_expiration;
	hedgedholdPosition = fp.hedged_position_hold;
	Quantity = fp.required_qty;
	positionLimit = fp.net_position_limit;
	required_spreadntick = fp.required_spread;
	PnLlimit = fp.pnl_limit;

	required_spread = required_spreadntick * inst_info->price_tick;

	auto category = md_id == 0 ? category::BACKTEST : category::STRATEGY;
	std::string log_lv = md_id == 0 ? "info" : "off";

	mmlogger_name = "market_making_md";
	mmqlogger_name = "market_making_quote";

	if (md_id == 0) {
		mmlogger_name = "market_making_md_" + instrument_id;
		mmqlogger_name = "market_making_quote_" + instrument_id;
		mmlogger_ = create_logger(mmlogger_name, category, false, log_lv);
		mmqlogger_ = create_logger(mmqlogger_name, category, false, log_lv);
	}


	influxdb_url = "http://127.0.0.1:8086@admin:admin_pwd/?db=magic_matrix";
	influxdb_ = influxdb::InfluxDBFactory::Get(influxdb_url);
	start_time = mm_time::now_in_nano();

	SPDLOG_WARN("close2expiration:{}, hedgedholdPosition{}",close2expiration,hedgedholdPosition);

	//float testParam = EGParam.coff;
}


//更新仓位状态
void market_making_model::updatePos(const Position& pos, float currentPnl)
{
	total_long_pos = pos.tot_long_pos;
	total_short_pos = pos.tot_short_pos;
	yst_long_pos = pos.yst_long_pos;
	yst_short_pos = pos.yst_short_pos;
	total_pos = (total_long_pos - total_short_pos);

	realtimePnL = currentPnl;
	if (realtimePnL < PnLlimit)
	{
		if(!terminate)
		{
			printf("[waring] %s Exceed PnL limit ...\n", instrument_id.data());
		}
		PnLsuspend = true;
	}
	else {
		PnLsuspend = false;
	}


	//决定开平方向，只有上期所分平昨平今
	if (total_long_pos > hedgedholdPosition)
	{
		if (strcmp(exchange_id.c_str(), "SHFE") == 0)
		{
			if (yst_long_pos >= Quantity)
			{
				SellDirection = OrderOpenClose::CloseYesterday;
			}
			else
			{
				SellDirection = OrderOpenClose::CloseToday;
			}
		}
		//非上期所直接close
		else
		{
			SellDirection = OrderOpenClose::Close;
		}
	}
	else {
		SellDirection = OrderOpenClose::Open;
	}

	if (total_short_pos > hedgedholdPosition)
	{
		if (strcmp(exchange_id.c_str(), "SHFE") == 0)
		{
			if (yst_short_pos >= Quantity)
			{
				BuyDirection = OrderOpenClose::CloseYesterday;
			}
			else {
				BuyDirection = OrderOpenClose::CloseToday;
			}
		}
		//非上交所直接close
		else
		{
			BuyDirection = OrderOpenClose::Close;
		}
	}
	else {
		BuyDirection = OrderOpenClose::Open;
	}

}

//每次发单记录时间
void market_making_model::update_nanotime(int64_t now_nano)
{
	last_nanotime = now_nano;
}


//target合约和benchmark合约都有数据，并且距上次发单时间超过timelimit，可以发单
bool market_making_model::isReady(int64_t now_nano)
{
	now_nanotime = now_nano;
	// note：控制发单时间在一定安全间隔内
	//       target合约、benchmark合约有数据
	//		 报价总量不为零
	if (
		!terminate && ((now_nanotime - last_nanotime) > time_limit) &&
		!std::isnan(mid_target_ave) && !std::isnan(micro_benchmark_ave)  && 
		(bid_qty + abs(ask_qty)) > 0
		)
	{
		read = true;
	}
	else
	{
		read = false;
	}

	return read;
}



void market_making_model::updateTargetQuotes(const Quote& quote) {

	// auto fun = [](Quote& q)
	//{
	//		return (float)(q.bid_price[0] * q.ask_volume[0] + q.ask_price[0] * q.bid_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);
	//}

	target_quotes.Enqueue(quote);
	// micro_target_ave = target_quotes.average([](Quote& q)
	// 	{
	// 		return (float)(q.bid_price[0] * q.ask_volume[0] + q.ask_price[0] * q.bid_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);
	// 	}, target_quotes.Size());
	mid_target_ave = target_quotes.average([](Quote& q)
		{
			return (float) 0.5 * (q.bid_price[0] + q.ask_price[0]) ;
		}, target_quotes.Size());

}

void market_making_model::updateBenchmarkQuotes(const Quote& quote) {

	benchmark_quotes.Enqueue(quote);
	//计算micro price
	micro_benchmark_ave = benchmark_quotes.average([](Quote& q)	
		{
			return (float)(q.bid_price[0] * q.ask_volume[0] + q.ask_price[0] * q.bid_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);
		}, benchmark_quotes.Size());
	//计算mid price
	mid_benchmark_ave = benchmark_quotes.average([](Quote& q)	
		{
			return (float) 0.5 * (q.bid_price[0] + q.ask_price[0]) ;
		}, benchmark_quotes.Size());
}


void  market_making_model::updateBenchmarkQuotesArray(const QuoteArray* quotesArray)
{
	benchmark_quotes = *quotesArray;
	//计算micro price
	micro_benchmark_ave = benchmark_quotes.average([](Quote& q)
		{
			return (float)(q.bid_price[0] * q.ask_volume[0] + q.ask_price[0] * q.bid_volume[0]) / (q.bid_volume[0] + q.ask_volume[0]);
		}, benchmark_quotes.Size());
	//计算mid price
	mid_benchmark_ave = benchmark_quotes.average([](Quote& q)	
		{
			return (float) 0.5 * (q.bid_price[0] + q.ask_price[0]) ;
		}, benchmark_quotes.Size());
}

bool market_making_model::order_empty()
{
	bool oneway_empty = oneway_pending_orders.empty();
	bool doubleway_empty = doubleway_pending_orders.empty();
	return oneway_empty && doubleway_empty;
}

void market_making_model::updateBenchmarkB0(const float bench_b0)
{
	bench_b0_ = bench_b0;
}


void market_making_model::updateCalendarSpread(const Quote& quote, const Quote& benchquote) 
{
	//筛选quote
	if( std::isnan(mid_target_ave) && (quote.ask_price[0] - quote.bid_price[0] > required_spread) )
	{
		return;
	}

	updateTargetQuotes(quote);
	updateBenchmarkQuotes(benchquote);

	//average spread between target and benchmark contract
	if (!std::isnan(mid_target_ave) && !std::isnan(micro_benchmark_ave))
	{
		if(useMidBenchPrice)
		{	calspd = mid_target_ave - mid_benchmark_ave;	}
		else
		{
		calspd = mid_target_ave - micro_benchmark_ave;
		}
	}
	else
	{
		return;
	}
	

	//最新价差
	float micro_benchquote = (float)(benchquote.bid_price[0] * benchquote.ask_volume[0] + benchquote.ask_price[0] * benchquote.bid_volume[0]) / (benchquote.bid_volume[0] + benchquote.ask_volume[0]);
	float mid_benchquote = (float) 0.5 * (benchquote.bid_price[0] + benchquote.ask_price[0]);
	float mid_quote = (float) 0.5 * (quote.bid_price[0] + quote.ask_price[0]);
	
	float newSpd;
	if(useMidBenchPrice)
	{	newSpd = mid_quote - mid_benchquote;	}
	else
	{	newSpd = mid_quote - micro_benchquote;	}

	float calspdBais = newSpd - calspd;

	float lambdcalspd;
	if (startswith(instrument_id,"eg"))
	{
		//lambdcalspd = 0.05;
		lambdcalspd = 0.2;
	}
	else
	{
		lambdcalspd = 0.2;
	}

	calspdAdjust = lambdcalspd * calspdBais + (1 - lambdcalspd) * calspdAdjust;

	if (md_id_ != 0)
	{
		influxdb_->write(Point{ "market_making_calspd"  }.
			addField("data_time",mm_time::strftime(quote.data_time)).
			addField("bench_data_time",mm_time::strftime(benchquote.data_time)).
			addTag("instrument_id", instrument_id).
			addField("v01", quote.bid_price[0]).
			addField("v02", quote.bid_volume[0]).
			addField("v03", quote.ask_price[0]).
			addField("v04", quote.ask_volume[0]).
			addField("v05", benchquote.bid_price[0]).
			addField("v06", benchquote.bid_volume[0]).
			addField("v07", benchquote.ask_price[0]).
			addField("v08", benchquote.ask_volume[0]).
			addField("v09", mid_target_ave).
			addField("v10", micro_benchmark_ave).
			addField("v11", calspd).
			addField("v12", newSpd).
			addField("v13", int(target_quotes.Size())).
			addField("v14", calspdAdjust).
			addField("v15", float(quote.volume)).
			addField("v16", float(quote.avg_price))
			);
	}

}


void market_making_model::updateInstantPrice(const Quote& benchquote) 
{
	latest_micro_benchmark = (float)(benchquote.bid_price[0] * benchquote.ask_volume[0] + benchquote.ask_price[0] * benchquote.bid_volume[0]) / (benchquote.bid_volume[0] + benchquote.ask_volume[0]);
	float latest_mid_benchmark = (float) 0.5 * (benchquote.bid_price[0] + benchquote.ask_price[0]);
	
	if(useMidBenchPrice)
	{	theoPrice =  latest_mid_benchmark + calspd + calspdAdjust;	}
	else
	{
	theoPrice =  latest_micro_benchmark + calspd + calspdAdjust;
	}

	if ((theoPrice < 100) || (theoPrice > 10000))
	{
		printf("[waring] %s theoretical price error ...\n", instrument_id.data());
		terminate = true;
	}

	TheoPrices.Enqueue(theoPrice);
}


void market_making_model::updateOFI(const float OFI_, const float drft_pred_) 
{
	OFI = OFI_;
	OFI_t.Enqueue(OFI);
	drft_pred = drft_pred_;
	drft_pred_t.Enqueue(drft_pred);
}


void market_making_model::calculate(const Quote& benchquote) {

	if (0 == instrument_id.compare(0, 1, "v2", 0, 1))
	{
		calculate_pvc(benchquote);
	}
	else
	{
		calculate_eg(benchquote);
	}

}


void market_making_model::calculate_eg(const Quote& benchquote) {

	int64_t cal_begin =  mm_time::now_in_nano();

	//latest表示最新一个Quote
	myquote = target_quotes.GetLatestNthEntrytoRead(0);
	//auto mybenchmark_quote = benchmark_quotes.GetLatestNthEntrytoRead(0);
	quote = &myquote;

	if (terminate || PnLsuspend || (quote->ask_price[0] >= (quote->upper_limit_price - 2 * inst_info->price_tick)) || (quote->bid_price[0] <= (quote->lower_limit_price + 2 * inst_info->price_tick)) || (quote->ask_volume[0] < 1) || (quote->bid_volume[0] < 1))
	{
		bid_qty = 0;
		ask_qty = 0;
		bid_price = quote->bid_price[0] - 20;
		ask_price = quote->ask_price[0] + 20;
		//单边行情
		if ((quote->ask_volume[0] < 1) || (quote->bid_volume[0] < 1))
		{
			printf("[waring] %s one side unquoted ...\n", instrument_id.data());
		}
		//涨跌停
		if (quote->ask_price[0] >= (quote->upper_limit_price - 5 * inst_info->price_tick))
		{
			printf("[waring] %s close to upper limit price ...\n", instrument_id.data());
		}
		if (quote->bid_price[0] <= (quote->lower_limit_price + 5 * inst_info->price_tick))
		{
			printf("[waring] %s close to lower limit price ...\n", instrument_id.data());
		}

		return;
	}


	//latest target and benchmark price
	latest_mid = 0.5 * (quote->ask_price[0] + quote->bid_price[0]);

	//last表示上一个(第二新的) Quote
	Quote lastquote = target_quotes.GetLatestNthEntrytoRead(1);
	const Quote* secondquote = &lastquote;

	float last_mid = 0.5 * (secondquote->ask_price[0] + secondquote->bid_price[0]);

	//计算variance和drift
	float lambdasgm = 0.05;
	float lambdab = 0.0125;

	float s; float v_t;float drft;float lastTheoPrice;
	//计算中性价格和价差
	if(CalSpdMode)
	{
		s = theoPrice;
		lastTheoPrice = TheoPrices.GetLatestNthEntrytoRead(1);
		drft = theoPrice - lastTheoPrice;
		if( abs(drft) > 1.25 * inst_info->price_tick )
		{	
			float drftSign = drft > 0 ? 1.0 : -1.0;
			drft = 1.0 * drftSign * inst_info->price_tick;
			v_t = 0.7 * drft * 0.7 * drft; 
		}
		else
		{	v_t = drft * drft; }
		
	}
	else
	{
		s = 0.8 * latest_mid + 0.2 * last_mid;
		drft = latest_mid - last_mid;
		v_t = drft * drft;	
	}

	drift_t.Enqueue(drft);

	var0 = lambdasgm * v_t + (1 - lambdasgm) * var0;
	b0 = lambdab * drft + (1 - lambdab) * b0;
	b0_adj = lambdab * drft + (1 - lambdab) * b0_adj;
	
	b_t.Enqueue(b0);
	//float cumsum_b0 = b_t.sum(400);

	//reset b0 to zero
	float reset_b0 = 0;
	float b0_lower_qtl = 0; float b0_upper_qtl = 0;
	if(b_t.Size()>=500)
	{
		try{
			auto b0_qtl = b_t.Quantile(500,0.04);
			b0_lower_qtl = b0_qtl.first;
			b0_upper_qtl = b0_qtl.second;
		}
		catch(const EmptyException& ex)
		{
			printf("%s",ex.what());
		}

		//将b0重置为0
		if(  (b0_adj > b0_upper_qtl && drift_t.sum(10) < 0.05) || (b0_adj < b0_lower_qtl && drift_t.sum(10) > -0.05 ) )
		{
			b0_adj = 0;
			reset_b0 = 1;
		}
	}

		
	float lambdab_l = 0.005;
	b0_long = lambdab_l * drft + (1 - lambdab_l) * b0_long;
	float lambdaS_mu = 0.1;
	if(muPrice == 0)
	{
		muPrice = theoPrice;
	}
	else
	{
		muPrice = lambdaS_mu * theoPrice + (1 - lambdaS_mu) * muPrice;
	}


	askvolume = 0.8 * quote->ask_volume[0] + 0.2 * askvolume;
	bidvolume = 0.8 * quote->bid_volume[0] + 0.2 * bidvolume;

	//jump events
	if(abs(theoPrice - lastTheoPrice) > 1.5 * inst_info->price_tick )
	{
		jumpCounts.Enqueue(1);
	}
	else
	{
		jumpCounts.Enqueue(0);
	}

	//jump events
	if (quote->ask_price[0] <= secondquote->bid_price[0])
	{
		jumpEvent.Enqueue(-1);
	}
	else if (quote->bid_price[0] >= secondquote->ask_price[0])
	{
		jumpEvent.Enqueue(1);
	}
	else {
		jumpEvent.Enqueue(0);
	}

	// // in constructor function
	float bid_base_tmp = bid_base;
	float ask_base_tmp = ask_base;

	float jumpEvent_var = jumpEvent.variance(256);

	if (jumpEvent_var > 0.01  &&  mktspd >= 3 * inst_info->price_tick)
	{
		bid_base = bid_base * 1.5;
		ask_base = ask_base * 1.5;
	}

	float mktspd_adjust = 0;
	// if( (mktspd < 3 * inst_info->price_tick)  &&  ((quote->ask_volume[0] < 10) || (quote->bid_volume[0] < 10)) )
	// {
    //     mktspd_adjust = (quote->ask_volume[0]+quote->bid_volume[0] < 20) ? inst_info->price_tick : 0.5 * inst_info->price_tick;
	// }

	mktspd = std::max(mktspd_last, (quote->ask_price[0] - quote->bid_price[0]));
	float k_b = 2 / (mktspd + mktspd_adjust + (bid_base * inst_info->price_tick) / log(bidvolume + bid_base + 10));
	float k_a = 2 / (mktspd + mktspd_adjust + (ask_base * inst_info->price_tick) / log(askvolume + ask_base + 10));
	//限定最小价差
	mktspd_last = std::max( 2.0, (quote->ask_price[0] - quote->bid_price[0]));

	//mktspd_t.Enqueue(mktspd);
	//float spd_var = mktspd_t.variance(5);



	float gamma = 0.02;
	float eta = 0.5;

	//更新持仓
	total_pos = (total_long_pos - total_short_pos);

	//调整gamma, eta
	if(close2expiration == 1)
	{
		float pos_multipler = 1.2 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.1;
	}
	else if(close2expiration == 2)
	{
		float pos_multipler = 1.5 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.12;
		//eg2106价差用micro，eg2110，eg2111，eg2112用mid
		useMidBenchPrice = true;
	}
	else
	{
		float pos_multipler = 1.5 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.15;
		useMidBenchPrice = true;
	}
	

	//float gamma = 0.01;
	//float eta = 0.1;
	//平稳时减仓
	//if ( (b_long*q < 0)  &&  (abs(b)-0.1 > 0 )  )
	//{
	//	eta = 0.5; gamma = 0.05;
	//}
	//else {
	//	eta = 0.1; gamma = 0.02;
	//}

	//判断行情模式
	float lastMinTheoPrice;float theoPriceRange;
	if(auto_coef)
	{
		lastMinTheoPrice = TheoPrices.GetLatestNthEntrytoRead(120);
		theoPriceRange = abs(theoPrice - lastMinTheoPrice);
		if(var0 < 0.15)
		{
			b_coeff = 0.5;
			mr_coeff = 1;
		}
		else
		{
			if (theoPriceRange >= 4)
			{
				b_coeff = 1;
				mr_coeff = 0.2;
			}			
			else if(theoPriceRange >= 3)
			{
				b_coeff = 0.5 + 0.5 * (theoPriceRange-3);
				mr_coeff = 1 - 0.8 * (theoPriceRange-3);
			}
			else
			{
				b_coeff = 0.45;
				mr_coeff = 1;
			}
		}
		//jump强制mr
		if(jumpCounts.sum(10)>=1)
		{
			jumpRange.Enqueue(theoPrice - lastTheoPrice);
			if(abs(jumpRange.sum(10)) <=3 )
			{
				b_coeff = 0.4;
				mr_coeff = 1;
			}
		}
		else
		{
			jumpRange.Enqueue(0);
		}
	}


	//float var = var0 * 50;应对2-3月大行其，乘数减半
	float var = var0 * 25;
	//float b = b0 * 10;
	float b = b0_adj * 10 * b_coeff;

	//test benchmark bo here
	//float b = bench_b0_ * 10;
	float a = 0.3;
	float mr = a * (muPrice - s);

	float mrSign = mr > 0 ? 1.0 : -1.0;
	mr = abs(mr) < 1.0 ? mr : mrSign * 1.0;
	mr = mr * mr_coeff;


	//判断挂单模式
	if (target_quotes.Size() < 60)
	{
		strategyMode = StrategyMode::FOLLOW;
	}
	//else if (( mktspd <= required_spread - inst_info->price_tick) && (quote->bid_volume[0] > Quantity) && (quote->ask_volume[0] > Quantity))
	else if (mktspd <= required_spread )
	{
		//strategyMode = StrategyMode::ABM;
		strategyMode = StrategyMode::MIX;
	}
	else
	{
		strategyMode = StrategyMode::GP;
	}

	float r;
	float spd_bid;
	float spd_ask;
	double ideal_bid_price;
	double ideal_ask_price;

	if (strategyMode == StrategyMode::FOLLOW)
	{
		r = s;
		//跟挂模式，看市场挂单量的多少，多就挂近，少就挂远
		//判断买价
		if ((quote->bid_volume[0] > 10 * 5 && total_pos <= 0.6 * Quantity) || total_pos <= -Quantity)
		{
			spd_bid = 0.5 * mktspd;
		}
		else if (quote->bid_volume[0] > 10 * 2 && total_pos <= 1.2 * Quantity)
		{
			spd_bid = 0.5 * mktspd + inst_info->price_tick;
		}
		else
		{
			spd_bid = 0.5 * mktspd + 2 * inst_info->price_tick;
		}
		//判断卖价
		if ((quote->ask_volume[0] > 10 * 5 && total_pos >= -0.6 * Quantity) || total_pos >= Quantity)
		{
			spd_ask = 0.5 * mktspd;
		}
		else if (quote->ask_volume[0] > 10 * 2 && total_pos >= -1.2 * Quantity)
		{
			spd_ask = 0.5 * mktspd + inst_info->price_tick;
		}
		else
		{
			spd_ask = 0.5 * mktspd + 2 * inst_info->price_tick;
		}
	}
	else if (strategyMode == StrategyMode::MIX)
	{
		//混合ABM和MR
		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + 0.5 * gamma * var - (b + mr - q * (2 * eta + gamma * var));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + 0.5 * gamma * var + (b + mr - q * (2 * eta + gamma * var));

		r = s + b + mr - q * (2 * eta + gamma * var);

	}
	else if (strategyMode == StrategyMode::ABM)
	{
		//有趋势或martingale的情况
		//arithmetic Brownian motion with drift
		// dSt = b*dt + sigma*dWt

		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + 0.5 * gamma * var - (b - q * (2 * eta + gamma * var));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + 0.5 * gamma * var + (b - q * (2 * eta + gamma * var));

		r = s + b - q * (2 * eta + gamma * var);

	}
	else if (strategyMode == StrategyMode::MR)
	{
		//均值回归的情况
		//mean-reversion (Ornstein-Uhlenbeck process)
		// dSt = a*(mu-St)*dt + sigma*dWt 
		float a = 0.01;
		float mu = s * 1.01;

		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + gamma * var * (1 - exp(-2 * a)) / (4 * a) - ((mu - s) * (1 - exp(-a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a)));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + gamma * var * (1 - exp(-2 * a)) / (4 * a) + ((mu - s) * (1 - exp(-a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a)));

		r = s * exp(-a) + mu * (1 - exp(-1 * a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a));

	}
	else if (strategyMode == StrategyMode::GP)
	{
		r = s;
		double 	intercep = required_spread - inst_info->price_tick;
		//zone Ba, Bb
		//double tt = intercep + intercep * total_pos / Quantity;
		if (mktspd <= intercep + intercep * total_pos / Quantity && mktspd <= intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
		}
		//zone Ba, Bb+
		else if (mktspd > intercep + intercep * total_pos / Quantity && mktspd <= intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
		}
		//zone Ba-, Bb
		else if (mktspd <= intercep + intercep * total_pos / Quantity && mktspd > intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
		}
		//zone Ba-, Bb+
		else if (mktspd > intercep + intercep * total_pos / Quantity && mktspd > intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
		}
		//唯一单判断
		if (quote->ask_volume[0] <= 1.5 * Quantity) {
			spd_ask = spd_ask + inst_info->price_tick;
		}
		if (quote->bid_volume[0] <= 1.5 * Quantity) {
			spd_bid = spd_bid + inst_info->price_tick;
		}
		//偏度纠正
		spd_ask = std::max(spd_ask, spd_ask + latest_mid - r);
		spd_bid = std::max(spd_bid, spd_bid + r - latest_mid);
	}
	else // inactive
	{
		//停止挂单，按涨跌停板报价避免成交
		r = 0.5 * (quote->lower_limit_price + quote->upper_limit_price);
		spd_bid = r - quote->lower_limit_price;
		spd_ask = quote->upper_limit_price - r;
	}


	//连续两次单边成交调宽价差
	auto dP = dPosition.average(20);
	if (dPosition.average(15) >= (float(Quantity) / 15))
	{
		spd_bid = spd_bid * 2;
	}
	else if (dPosition.average(15) <= -(float(Quantity) / 15))
	{
		spd_ask = spd_ask * 2;
	}

	if( abs(dPosition.GetLatestNthEntrytoRead(0) ) >= float(Quantity) )
	{SPDLOG_WARN(" calculate {}, position change is {}",instrument_id.data(), dPosition.GetLatestNthEntrytoRead(0));}

	//	控制变量
	if (now_nanotime - start_time >= time_unit::NANOSECONDS_PER_HOUR * 10)
	{
		spd_bid = mktspd * 0.5;
		spd_ask = mktspd * 0.5;
		r = s;
	}

	//adjust by OFI and predict drift
	float drft_pred_sum = drft_pred_t.sum(5);
	float OFI_bid_adjust = 0;
	float OFI_ask_adjust = 0;
	float OFI_adjust_mark = 0;

	// if(drft_pred_sum >0.7 && drft_pred_sum < 1.5 && total_pos < -4)
	// {
	// 	OFI_bid_adjust = 2 * inst_info->price_tick;
	// 	OFI_adjust_mark = 1.0;
	// }

	// if(drft_pred_sum < -0.7 && drft_pred_sum > -1.5 && total_pos > 4)
	// {
	// 	OFI_ask_adjust = -2 *  inst_info->price_tick;
	// 	OFI_adjust_mark = -1.0;
	// }


	if(drft_pred > 0.25)
	{
		ideal_bid_price = r - spd_bid + OFI_bid_adjust;
		ideal_ask_price = r + spd_ask + ceil(drft_pred/0.5);
	}
	else if(drft_pred < -0.25)
	{
		ideal_bid_price = r - spd_bid + floor(drft_pred/0.5);
		ideal_ask_price = r + spd_ask + OFI_ask_adjust;
	}
	else
	{
		ideal_bid_price = r - spd_bid;
		ideal_ask_price = r + spd_ask;
	}


	//bid_adjust = 1; ask_adjust = 1;
	double bidprice = std::min(quote->bid_price[0] + 0.5 * mktspd, ideal_bid_price) - bid_adjust * inst_info->price_tick;
	double askprice = std::max(quote->ask_price[0] - 0.5 * mktspd, ideal_ask_price) + ask_adjust * inst_info->price_tick;
	if (total_pos >= 10)
	{
		bidprice = std::min(quote->bid_price[0] - inst_info->price_tick, ideal_bid_price) - bid_adjust * inst_info->price_tick;
	}
	else if (total_pos <= -10)
	{
		double askprice = std::max(quote->ask_price[0] + inst_info->price_tick, ideal_ask_price) + ask_adjust * inst_info->price_tick;
	}


	// double bidprice = std::min(quote->bid_price[0] +  inst_info->price_tick, ideal_bid_price) - bid_adjust;
	// double askprice = std::max(quote->ask_price[0] -  inst_info->price_tick, ideal_ask_price) + ask_adjust;

	bid_price = round(bidprice / inst_info->price_tick) * inst_info->price_tick;
	ask_price = round(askprice / inst_info->price_tick) * inst_info->price_tick;

	//eg2106强制价差为8
	if(close2expiration == 1)
	{
		if( (int(ask_price - bid_price) == 9 ) && (int(quote->ask_price[0] - quote->bid_price[0]) == 8) )
		{
			bid_price = quote->bid_price[0];
			ask_price = quote->ask_price[0];
		}
	}


	//决定挂单手数
	if (total_pos > positionLimit) 
	{
		bid_qty = 0;
		ask_qty = -Quantity;
		if (ask_price > quote->ask_price[0])
		{
			ask_price = quote->ask_price[0];
		}
	}
	else if (total_pos < -positionLimit) 
	{
		bid_qty = Quantity;
		ask_qty = 0;
		if (bid_price < quote->bid_price[0])
		{
			bid_price = quote->bid_price[0];
		}
	}
	else 
	{
		bid_qty = Quantity;
		ask_qty = -Quantity;
	}


	int64_t cal_end = mm_time::now_in_nano();
	int64_t quote_delay = isOnQuote && (md_id_ != 0) ? cal_end % time_unit::NANOSECONDS_PER_DAY - quote->data_time % time_unit::NANOSECONDS_PER_DAY : 0;
	int64_t temp = cal_end - quote->data_time;
	int64_t cal_delay = cal_end - cal_begin;
	quote_delays.Enqueue( float(quote_delay) / 1000 );

	if (md_id_ != 0)
	{
		//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
		influxdb_->write(Point{ mmqlogger_name }.
			addField("data_time", mm_time::strftime(quote->data_time)).
			addField("bench_data_time",  mm_time::strftime(benchquote.data_time)).
			addTag("instrument_id", instrument_id).
			addField("v01", ideal_bid_price).
			addField("v02", ideal_ask_price).
			addField("v03", (r - s)).
			addField("v04", (ideal_bid_price - s)).
			addField("v05", (ideal_ask_price - s)).
			addField("v06", var0).
			addField("v07", b0).
			addField("v08", q).
			addField("v09", gamma).
			addField("v10", eta).
			addField("v11", k_b).
			addField("v12", k_a).
			addField("v13", ask_price - bid_price).
			addField("v14", theoPrice).
			addField("v15", strategyMode).
			addField("v16", bid_base).
			addField("v17", theoPriceRange).
			addField("v18", b0_adj).
			addField("v19", b).
			addField("v20", ask_base).
			addField("v21", b0_long).
			addField("v22", muPrice).
			addField("v23", mr)
			);

		// influxdb_->write(Point{ mmlogger_name }.addField("data_time", mm_time::strftime(quote->data_time)).
		// addTag("instrument_id", instrument_id).
		// addField("v01", quote->bid_price[0]).
		// addField("v02", quote->bid_volume[0]).
		// addField("v03", quote->ask_price[0]).
		// addField("v04", quote->ask_volume[0]).
		// addField("v05", bidvolume).
		// addField("v06", askvolume).
		// addField("v07", ask_price - bid_price).
		// addField("v08",  mm_time::strftime(mybenchmark_quote.data_time)).
		// addField("v09", mid_target_ave).
		// addField("v10", micro_benchmark_ave).
		// addField("v11", theoPrice).
		// addField("v12", calspd).
		// addField("v13", bid_base).
		// addField("v14", ask_base)
		// );
	}
	else
	{
		SPDLOG_LOGGER_INFO(mmqlogger_, ",{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}", mm_time::strftime(quote->data_time), 
		instrument_id, 
		ideal_bid_price, 
		ideal_ask_price, 
		(r - s), 
		(ideal_bid_price - s), 
		(ideal_ask_price - s), 
		var, 
		b, 
		q, 
		gamma, 
		eta, 
		k_b, 
		k_a, 
		cal_delay, 
		quote_delay, 
		strategyMode, 
		calspd);
		SPDLOG_LOGGER_INFO(mmlogger_, ",{},{},{},{},{},{},{},{},{}", mm_time::strftime(quote->data_time), 
		instrument_id, 
		quote->bid_price[0], 
		quote->bid_volume[0], 
		quote->ask_price[0], 
		quote->ask_volume[0],
	    bidvolume, askvolume, 
		ask_price - bid_price);
	}


	bid_base = bid_base_tmp;
	ask_base = ask_base_tmp;
}



void market_making_model::calculate_pvc(const Quote& benchquote) {

	int64_t cal_begin =  mm_time::now_in_nano();

	//latest表示最新一个Quote
	myquote = target_quotes.GetLatestNthEntrytoRead(0);
	//auto mybenchmark_quote = benchmark_quotes.GetLatestNthEntrytoRead(0);
	quote = &myquote;

	if (terminate || PnLsuspend || (quote->ask_price[0] >= (quote->upper_limit_price - 2 * inst_info->price_tick)) || (quote->bid_price[0] <= (quote->lower_limit_price + 2 * inst_info->price_tick)) || (quote->ask_volume[0] < 1) || (quote->bid_volume[0] < 1))
	{
		bid_qty = 0;
		ask_qty = 0;
		bid_price = quote->bid_price[0] - 20;
		ask_price = quote->ask_price[0] + 20;
		//单边行情
		if ((quote->ask_volume[0] < 1) || (quote->bid_volume[0] < 1))
		{
			printf("[waring] %s one side unquoted ...\n", instrument_id.data());
		}
		//涨跌停
		if (quote->ask_price[0] >= (quote->upper_limit_price - 5 * inst_info->price_tick))
		{
			printf("[waring] %s close to upper limit price ...\n", instrument_id.data());
		}
		if (quote->bid_price[0] <= (quote->lower_limit_price + 5 * inst_info->price_tick))
		{
			printf("[waring] %s close to lower limit price ...\n", instrument_id.data());
		}

		return;
	}


	//latest target and benchmark price
	latest_mid = 0.5 * (quote->ask_price[0] + quote->bid_price[0]);

	//last表示上一个(第二新的) Quote
	Quote lastquote = target_quotes.GetLatestNthEntrytoRead(1);
	const Quote* secondquote = &lastquote;

	float last_mid = 0.5 * (secondquote->ask_price[0] + secondquote->bid_price[0]);

	//计算variance和drift
	float lambdasgm = 0.01;
	float lambdab = 0.01;

	float s; float v_t;float drft;float lastTheoPrice;
	//计算中性价格和价差
	if(CalSpdMode)
	{
		s = theoPrice;
		lastTheoPrice = TheoPrices.GetLatestNthEntrytoRead(1);
		drft = theoPrice - lastTheoPrice;
		if( abs(drft) > 1.25 * inst_info->price_tick )
		{	
			float drftSign = drft > 0 ? 1.0 : -1.0;
			drft = 1.0 * drftSign * inst_info->price_tick;
			v_t = 0.7 * drft * 0.7 * drft; 
		}
		else
		{	v_t = drft * drft; }
		
	}
	else
	{
		s = 0.8 * latest_mid + 0.2 * last_mid;
		drft = latest_mid - last_mid;
		v_t = drft * drft;	
	}

	drift_t.Enqueue(drft);

	var0 = lambdasgm * v_t + (1 - lambdasgm) * var0;
	b0 = lambdab * drft + (1 - lambdab) * b0;
	b0_adj = lambdab * drft + (1 - lambdab) * b0_adj;
	
	b_t.Enqueue(b0);
	//float cumsum_b0 = b_t.sum(400);

	//reset b0 to zero
	float reset_b0 = 0;
	float b0_lower_qtl = 0; float b0_upper_qtl = 0;
	if(b_t.Size()>=500)
	{
		try{
			auto b0_qtl = b_t.Quantile(500,0.04);
			b0_lower_qtl = b0_qtl.first;
			b0_upper_qtl = b0_qtl.second;
		}
		catch(const EmptyException& ex)
		{
			printf("%s",ex.what());
		}

		//将b0重置为0
		if(  (b0_adj > b0_upper_qtl && drift_t.sum(10) < 0.05) || (b0_adj < b0_lower_qtl && drift_t.sum(10) > -0.05 ) )
		{
			b0_adj = 0;
			reset_b0 = 1;
		}
	}

	
	float lambdab_l = 0.005;
	b0_long = lambdab_l * drft + (1 - lambdab_l) * b0_long;
	float lambdaS_mu = 0.05;
	if(muPrice==0)
	{
		muPrice = theoPrice;
	}
	else
	{
		muPrice = lambdaS_mu * theoPrice + (1 - lambdaS_mu) * muPrice;
	}


	askvolume = 0.8 * quote->ask_volume[0] + 0.2 * askvolume;
	bidvolume = 0.8 * quote->bid_volume[0] + 0.2 * bidvolume;


	//jump Counts
	if(abs(theoPrice - lastTheoPrice) > 1.0 * inst_info->price_tick )
	{
		jumpCounts.Enqueue(1);
	}
	else
	{
		jumpCounts.Enqueue(0);
	}

	//jump events
	if (quote->ask_price[0] <= secondquote->bid_price[0])
	{
		jumpEvent.Enqueue(-1);
	}
	else if (quote->bid_price[0] >= secondquote->ask_price[0])
	{
		jumpEvent.Enqueue(1);
	}
	else {
		jumpEvent.Enqueue(0);
	}

	// // in constructor function
	float bid_base_tmp = bid_base;
	float ask_base_tmp = ask_base;

	float jumpEvent_var = jumpEvent.variance(256);

	if (jumpEvent_var > 0.01  &&  mktspd >= 3 * inst_info->price_tick)
	{
		bid_base = bid_base * 1.5;
		ask_base = ask_base * 1.5;
	}

	float mktspd_adjust = 0;
	// if( (mktspd < 3 * inst_info->price_tick)  &&  ((quote->ask_volume[0] < 10) || (quote->bid_volume[0] < 10)) )
	// {
    //     mktspd_adjust = (quote->ask_volume[0]+quote->bid_volume[0] < 20) ? inst_info->price_tick : 0.5 * inst_info->price_tick;
	// }

	mktspd = std::max(mktspd_last, (quote->ask_price[0] - quote->bid_price[0]));
	float k_b = 2 / (mktspd + mktspd_adjust + (bid_base * inst_info->price_tick) / log(bidvolume + bid_base + 20));
	float k_a = 2 / (mktspd + mktspd_adjust + (ask_base * inst_info->price_tick) / log(askvolume + ask_base + 20));
	//限定最小价差
	mktspd_last = std::max( 5.0, (quote->ask_price[0] - quote->bid_price[0]));

	//mktspd_t.Enqueue(mktspd);
	//float spd_var = mktspd_t.variance(5);



	float gamma = 0.02;
	float eta = 0.5;

	//更新持仓
	total_pos = (total_long_pos - total_short_pos);

	//调整gamma, eta
	if(close2expiration == 1)
	{
		float pos_multipler = 1.2 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.1;
	}
	else if(close2expiration == 2)
	{
		float pos_multipler = 1.5 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.12;
	}
	else
	{
		float pos_multipler = 1.5 * positionLimit;
		dPosition.Enqueue(total_pos - pos_multipler * q);
		q = float(total_pos) / pos_multipler;
		gamma = 0.1;
		eta = 0.15;
	}
	

	//float gamma = 0.01;
	//float eta = 0.1;
	//平稳时减仓
	//if ( (b_long*q < 0)  &&  (abs(b)-0.1 > 0 )  )
	//{
	//	eta = 0.5; gamma = 0.05;
	//}
	//else {
	//	eta = 0.1; gamma = 0.02;
	//}

	//判断行情模式
	float lastMinTheoPrice;float theoPriceRange;
	if(auto_coef)
	{
		lastMinTheoPrice = TheoPrices.GetLatestNthEntrytoRead(120);
		theoPriceRange = abs(theoPrice - lastMinTheoPrice);
		if(var0 < 0.4)
		{
			b_coeff = 0.5;
			mr_coeff = 1;
		}
		else
		{
			if (theoPriceRange >= 10)
			{
				b_coeff = 1;
				mr_coeff = 0.2;
			}			
			else if(theoPriceRange >= 8)
			{
				b_coeff = 0.5 + 0.25 * (theoPriceRange-8);
				mr_coeff = 1 - 0.4 * (theoPriceRange-8);
			}
			else
			{
				b_coeff = 0.45;
				mr_coeff = 1;
			}
		}
		//jump强制mr
		if(jumpCounts.sum(10)>=1)
		{
			jumpRange.Enqueue(theoPrice - lastTheoPrice);
			if(abs(jumpRange.sum(10)) <=15 )
			{
				b_coeff = 0.4;
				mr_coeff = 1;
			}
		}
		else
		{
			jumpRange.Enqueue(0);
		}
	}

	//float var = var0 * 50;
	float var = var0 * 25;
	//float b = b0 * 10;
	float b = b0_adj * 15;

	float bSign =b > 0 ? 1.0 : -1.0;
	b = abs(b) < 2.0 ? b : bSign * 2.0;
	b = b * b_coeff;

	//test benchmark bo here
	//float b = bench_b0_ * 10;
	float a = 0.2;
	float mr = a * (muPrice - s);

	float mrSign = mr > 0 ? 1.0 : -1.0;
	mr = abs(mr) < 2.0 ? mr : mrSign * 2.0;
	mr = mr * mr_coeff;


	//判断挂单模式
	if (target_quotes.Size() < 60)
	{
		strategyMode = StrategyMode::FOLLOW;
	}
	//else if (( mktspd <= required_spread - inst_info->price_tick) && (quote->bid_volume[0] > Quantity) && (quote->ask_volume[0] > Quantity))
	else if (mktspd <= required_spread )
	{
		//strategyMode = StrategyMode::ABM;
		strategyMode = StrategyMode::MIX;
	}
	else
	{
		strategyMode = StrategyMode::GP;
	}

	float r;
	float spd_bid;
	float spd_ask;
	double ideal_bid_price;
	double ideal_ask_price;

	if (strategyMode == StrategyMode::FOLLOW)
	{
		r = s;
		//跟挂模式，看市场挂单量的多少，多就挂近，少就挂远
		//判断买价
		if ((quote->bid_volume[0] > 10 * 5 && total_pos <= 0.6 * Quantity) || total_pos <= -Quantity)
		{
			spd_bid = 0.5 * mktspd;
		}
		else if (quote->bid_volume[0] > 10 * 2 && total_pos <= 1.2 * Quantity)
		{
			spd_bid = 0.5 * mktspd + inst_info->price_tick;
		}
		else
		{
			spd_bid = 0.5 * mktspd + 2 * inst_info->price_tick;
		}
		//判断卖价
		if ((quote->ask_volume[0] > 10 * 5 && total_pos >= -0.6 * Quantity) || total_pos >= Quantity)
		{
			spd_ask = 0.5 * mktspd;
		}
		else if (quote->ask_volume[0] > 10 * 2 && total_pos >= -1.2 * Quantity)
		{
			spd_ask = 0.5 * mktspd + inst_info->price_tick;
		}
		else
		{
			spd_ask = 0.5 * mktspd + 2 * inst_info->price_tick;
		}
	}
	else if (strategyMode == StrategyMode::MIX)
	{
		//混合ABM和MR
		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + 0.5 * gamma * var - (b + mr - q * (2 * eta + gamma * var));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + 0.5 * gamma * var + (b + mr - q * (2 * eta + gamma * var));

		r = s + b + mr - q * (2 * eta + gamma * var);

	}
	else if (strategyMode == StrategyMode::ABM)
	{
		//有趋势或martingale的情况
		//arithmetic Brownian motion with drift
		// dSt = b*dt + sigma*dWt

		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + 0.5 * gamma * var - (b - q * (2 * eta + gamma * var));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + 0.5 * gamma * var + (b - q * (2 * eta + gamma * var));

		r = s + b - q * (2 * eta + gamma * var);

	}
	else if (strategyMode == StrategyMode::MR)
	{
		//均值回归的情况
		//mean-reversion (Ornstein-Uhlenbeck process)
		// dSt = a*(mu-St)*dt + sigma*dWt 
		float a = 0.01;
		float mu = s * 1.01;

		spd_bid = (1 / gamma) * log(1 + gamma / k_b) + eta + gamma * var * (1 - exp(-2 * a)) / (4 * a) - ((mu - s) * (1 - exp(-a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a)));
		spd_ask = (1 / gamma) * log(1 + gamma / k_a) + eta + gamma * var * (1 - exp(-2 * a)) / (4 * a) + ((mu - s) * (1 - exp(-a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a)));

		r = s * exp(-a) + mu * (1 - exp(-1 * a)) - q * (2 * eta + gamma * var * (1 - exp(-2 * a)) / (2 * a));

	}
	else if (strategyMode == StrategyMode::GP)
	{
		r = s;
		double 	intercep = required_spread - inst_info->price_tick;
		//zone Ba, Bb
		//double tt = intercep + intercep * total_pos / Quantity;
		if (mktspd <= intercep + intercep * total_pos / Quantity && mktspd <= intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
		}
		//zone Ba, Bb+
		else if (mktspd > intercep + intercep * total_pos / Quantity && mktspd <= intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
		}
		//zone Ba-, Bb
		else if (mktspd <= intercep + intercep * total_pos / Quantity && mktspd > intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd : 0.5 * mktspd + inst_info->price_tick;
		}
		//zone Ba-, Bb+
		else if (mktspd > intercep + intercep * total_pos / Quantity && mktspd > intercep - intercep * total_pos / Quantity)
		{
			spd_ask = quote->ask_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
			spd_bid = quote->bid_volume[0] > Quantity * 4 ? 0.5 * mktspd - inst_info->price_tick : 0.5 * mktspd;
		}
		//唯一单判断
		if (quote->ask_volume[0] <= 1.5 * Quantity) {
			spd_ask = spd_ask + inst_info->price_tick;
		}
		if (quote->bid_volume[0] <= 1.5 * Quantity) {
			spd_bid = spd_bid + inst_info->price_tick;
		}
		//偏度纠正
		spd_ask = std::max(spd_ask, spd_ask + latest_mid - r);
		spd_bid = std::max(spd_bid, spd_bid + r - latest_mid);
	}
	else // inactive
	{
		//停止挂单，按涨跌停板报价避免成交
		r = 0.5 * (quote->lower_limit_price + quote->upper_limit_price);
		spd_bid = r - quote->lower_limit_price;
		spd_ask = quote->upper_limit_price - r;
	}


	//连续两次单边成交调宽价差
	auto dP = dPosition.average(20);
	if (dPosition.average(10) >= (float(Quantity) / 10))
	{
		spd_bid = spd_bid * 2;
	}
	else if (dPosition.average(10) <= -(float(Quantity) / 10))
	{
		spd_ask = spd_ask * 2;
	}

	if( abs(dPosition.GetLatestNthEntrytoRead(0) ) >= float(Quantity) )
	{SPDLOG_WARN(" calculate {}, position change is {}",instrument_id.data(), dPosition.GetLatestNthEntrytoRead(0));}

	//	控制变量
	if (now_nanotime - start_time >= time_unit::NANOSECONDS_PER_HOUR * 10)
	{
		spd_bid = mktspd * 0.5;
		spd_ask = mktspd * 0.5;
		r = s;
	}

	//adjust by OFI and predict drift
	float drft_pred_sum = drft_pred_t.sum(5);
	float OFI_bid_adjust = 0;
	float OFI_ask_adjust = 0;
	float OFI_adjust_mark = 0;

	// if(drft_pred_sum >0.7 && drft_pred_sum < 1.5 && total_pos < -4)
	// {
	// 	OFI_bid_adjust = 2 * inst_info->price_tick;
	// 	OFI_adjust_mark = 1.0;
	// }

	// if(drft_pred_sum < -0.7 && drft_pred_sum > -1.5 && total_pos > 4)
	// {
	// 	OFI_ask_adjust = -2 *  inst_info->price_tick;
	// 	OFI_adjust_mark = -1.0;
	// }


	if(drft_pred > 0.25)
	{
		ideal_bid_price = r - spd_bid + OFI_bid_adjust;
		ideal_ask_price = r + spd_ask + ceil(drft_pred/0.5);
	}
	else if(drft_pred < -0.25)
	{
		ideal_bid_price = r - spd_bid + floor(drft_pred/0.5);
		ideal_ask_price = r + spd_ask + OFI_ask_adjust;
	}
	else
	{
		ideal_bid_price = r - spd_bid;
		ideal_ask_price = r + spd_ask;
	}


	//bid_adjust = 1; ask_adjust = 1;
	double bidprice = std::min(quote->bid_price[0] + 0.5 * mktspd, ideal_bid_price) - bid_adjust * inst_info->price_tick;
	double askprice = std::max(quote->ask_price[0] - 0.5 * mktspd, ideal_ask_price) + ask_adjust * inst_info->price_tick;
	if (total_pos >= 10)
	{
		bidprice = std::min(quote->bid_price[0] - inst_info->price_tick, ideal_bid_price) - bid_adjust * inst_info->price_tick;
	}
	else if (total_pos <= -10)
	{
		double askprice = std::max(quote->ask_price[0] + inst_info->price_tick, ideal_ask_price) + ask_adjust * inst_info->price_tick;
	}


	// double bidprice = std::min(quote->bid_price[0] +  inst_info->price_tick, ideal_bid_price) - bid_adjust;
	// double askprice = std::max(quote->ask_price[0] -  inst_info->price_tick, ideal_ask_price) + ask_adjust;

	bid_price = round(bidprice / inst_info->price_tick) * inst_info->price_tick;
	ask_price = round(askprice / inst_info->price_tick) * inst_info->price_tick;


	//决定挂单手数
	if (total_pos > positionLimit) 
	{
		bid_qty = 0;
		ask_qty = -Quantity;
		if (ask_price >= quote->ask_price[0])
		{
			//ask_price = quote->ask_price[0];
			ask_price = quote->ask_volume[0] > Quantity * 4 ? quote->ask_price[0] - inst_info->price_tick : quote->ask_price[0];
		}
	}
	else if (total_pos < -positionLimit) 
	{
		bid_qty = Quantity;
		ask_qty = 0;
		if (bid_price <= quote->bid_price[0])
		{
			//bid_price = quote->bid_price[0];
			bid_price = quote->bid_volume[0] > Quantity * 4 ? quote->bid_price[0] + inst_info->price_tick : quote->bid_price[0];
		}
	}
	else 
	{
		bid_qty = Quantity;
		ask_qty = -Quantity;
	}


	int64_t cal_end = mm_time::now_in_nano();
	int64_t quote_delay = isOnQuote && (md_id_ != 0) ? cal_end % time_unit::NANOSECONDS_PER_DAY - quote->data_time % time_unit::NANOSECONDS_PER_DAY : 0;
	int64_t temp = cal_end - quote->data_time;
	int64_t cal_delay = cal_end - cal_begin;
	quote_delays.Enqueue( float(quote_delay) / 1000 );

	if (md_id_ != 0)
	{
		//auto influxdb = influxdb::InfluxDBFactory::Get(influxdb_url);
		influxdb_->write(Point{ mmqlogger_name }.
			addField("data_time", mm_time::strftime(quote->data_time)).
			addField("bench_data_time",  mm_time::strftime(benchquote.data_time)).
			addTag("instrument_id", instrument_id).
			addField("v01", ideal_bid_price).
			addField("v02", ideal_ask_price).
			addField("v03", (r - s)).
			addField("v04", (ideal_bid_price - s)).
			addField("v05", (ideal_ask_price - s)).
			addField("v06", var0).
			addField("v07", b0).
			addField("v08", q).
			addField("v09", gamma).
			addField("v10", eta).
			addField("v11", k_b).
			addField("v12", k_a).
			addField("v13", ask_price - bid_price).
			addField("v14", theoPrice).
			addField("v15", strategyMode).
			addField("v16", bid_base).
			addField("v17", theoPriceRange).
			addField("v18", b0_adj).
			addField("v19", b).
			addField("v20", ask_base).
			addField("v21", b0_long).
			addField("v22", muPrice).
			addField("v23", mr)
			);

		// influxdb_->write(Point{ mmlogger_name }.addField("data_time", mm_time::strftime(quote->data_time)).
		// addTag("instrument_id", instrument_id).
		// addField("v01", quote->bid_price[0]).
		// addField("v02", quote->bid_volume[0]).
		// addField("v03", quote->ask_price[0]).
		// addField("v04", quote->ask_volume[0]).
		// addField("v05", bidvolume).
		// addField("v06", askvolume).
		// addField("v07", ask_price - bid_price).
		// addField("v08",  mm_time::strftime(mybenchmark_quote.data_time)).
		// addField("v09", mid_target_ave).
		// addField("v10", micro_benchmark_ave).
		// addField("v11", theoPrice).
		// addField("v12", calspd).
		// addField("v13", bid_base).
		// addField("v14", ask_base)
		// );
	}
	else
	{
		SPDLOG_LOGGER_INFO(mmqlogger_, ",{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}", mm_time::strftime(quote->data_time), 
		instrument_id, 
		ideal_bid_price, 
		ideal_ask_price, 
		(r - s), 
		(ideal_bid_price - s), 
		(ideal_ask_price - s), 
		var, 
		b, 
		q, 
		gamma, 
		eta, 
		k_b, 
		k_a, 
		cal_delay, 
		quote_delay, 
		strategyMode, 
		calspd);
		SPDLOG_LOGGER_INFO(mmlogger_, ",{},{},{},{},{},{},{},{},{}", mm_time::strftime(quote->data_time), 
		instrument_id, 
		quote->bid_price[0], 
		quote->bid_volume[0], 
		quote->ask_price[0], 
		quote->ask_volume[0],
	    bidvolume, askvolume, 
		ask_price - bid_price);
	}


	bid_base = bid_base_tmp;
	ask_base = ask_base_tmp;
}