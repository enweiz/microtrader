#include "simulate_market_order.h"
#include "td_contain.h"
#include "writer.h"

using namespace magic_matrix::td::broker;
using namespace magic_matrix::td::backtest;
using namespace magic_matrix::common;
using namespace liquibook::book;

magic_matrix::md::backtest::SimulateMarketOrder::SimulateMarketOrder(const std::string& symbol, const std::string& trading_day, const std::string& oms_dir):symbol_(symbol)
{
	backtest_oms_ = oms::oms_contain::get_instance()->get_oms("backtest", 0, trading_day, oms_dir);
	quote_writer_ = Writer::register_writer(MD, 10000);
	market_order_writer_ = Writer::register_writer(BTMARKET_ORDER,10000);
	quote_allocator_.allocate(10000);

	if (!order_book_change_reader_.subscribe(symbol_))
	{
		SPDLOG_ERROR("subscribe bt writer failed");
	}

	debug_file_.open("simulate_market_order.txt");
}

void magic_matrix::md::backtest::SimulateMarketOrder::next_tick(const common::Quote& quote)
{
	auto symbol = quote.get_instrument_id();

	if (first_quote_arrival_)
	{
		//reset match engine
		send_flag(quote,MsgType::ClearEngine);
		first_quote_arrival_ = false;
		//first quote logic
		insert_order(quote, quote.bid_price[0], quote.bid_volume[0], OrderWay::Buy);
		insert_order(quote, quote.ask_price[0], quote.ask_volume[0], OrderWay::Sell);

	}
	else
	{
		int dvolume = quote.volume - last_quote_.volume;
		int dturnover = quote.turnover - last_quote_.turnover;

		int mkt_bid_vol;
		int mkt_ask_vol;

		if (dvolume > 0) 
		{
			int unit = round(2 * dturnover / (last_quote_.ask_price[0] + last_quote_.bid_price[0]));
			float Amt = dturnover == 0 ? 0 : dturnover / unit;

			mkt_bid_vol = (dvolume * last_quote_.ask_price[0] - Amt) / (last_quote_.ask_price[0] - last_quote_.bid_price[0]);
			mkt_ask_vol = (Amt - dvolume * last_quote_.bid_price[0]) / (last_quote_.ask_price[0] - last_quote_.bid_price[0]);
			if (mkt_bid_vol < 0)
			{
				mkt_bid_vol = 0;
				mkt_ask_vol = dvolume;
			}
			if (mkt_ask_vol < 0)
			{
				mkt_bid_vol = dvolume;
				mkt_ask_vol = 0;
			}

			//CZC quote data doesn't support market order logic
			if (strcmp(quote.exchange_id, "CZCE") == 0)
			{
				if ((quote.ask_price[0] + quote.bid_price[0]) < (last_quote_.ask_price[0] + last_quote_.bid_price[0]))
				{
					mkt_bid_vol = dvolume;
					mkt_ask_vol = 0;
				}
				else if ((quote.ask_price[0] + quote.bid_price[0]) > (last_quote_.ask_price[0] + last_quote_.bid_price[0]))
				{
					mkt_bid_vol = 0;
					mkt_ask_vol = dvolume;
				}
				else
				{
					mkt_bid_vol = 0.5 * dvolume;
					mkt_ask_vol = 0.5 * dvolume;
				}

			}
		}
		else
		{
			mkt_bid_vol = 0;
			mkt_ask_vol = 0;
		}
		// MO probability
		double p = 0.01;
		// insert market order
		if (mkt_bid_vol > 0)
		{
			insert_order(last_quote_, 0, ceil(mkt_bid_vol * p), OrderWay::Sell);
		}
		if (mkt_ask_vol > 0)
		{
			insert_order(last_quote_, 0, ceil(mkt_ask_vol * p), OrderWay::Buy);
		}

		// generate LO & MO
		generate_order(quote, ceil(mkt_bid_vol * p), ceil(mkt_ask_vol * p));
		//generate_order(quote, mkt_bid_vol, mkt_ask_vol);
	}

	send_flag(quote, MsgType::type::QuoteEOF);
	depth_change_call_back(MsgType::MatchEOF);
	reset_match_engine(quote);

	last_quote_ = quote;
}

void magic_matrix::md::backtest::SimulateMarketOrder::generate_order(const common::Quote& quote, int mkt_bid_vol, int mkt_ask_vol)
{
	auto ask1 = quote.ask_price[0];
	auto ask1_vol = quote.ask_volume[0];

	auto bid1 = quote.bid_price[0];
	auto bid1_vol = quote.bid_volume[0];

	recover_order(quote, ask1, ask1_vol, OrderWay::Sell, mkt_ask_vol);
	recover_order(quote, bid1, bid1_vol, OrderWay::Buy , mkt_bid_vol);
}

uint64_t magic_matrix::md::backtest::SimulateMarketOrder::insert_order(const common::Quote& quote, double price, int qty, common::OrderWay::type orderway, const std::string& order_option)
{
	Order* order = nullptr;
	if (!backtest_oms_->create_order(order))
	{
		SPDLOG_ERROR("create order failed");
		return INVALID_ORDER_ID;
	}

	order->read_index = 1;
	auto &new_order_event = order->next_order_event();
	order->instrument_type = quote.instrument_type;
	strcpy_s(order->instrument_id, quote.instrument_id);
	strcpy_s(order->exchange_id, quote.exchange_id);

	order->volume = qty;
	new_order_event.volume_left = qty;

	order->way = orderway;
	order->offset = OrderOpenClose::Open;
	order->price_type = PriceType::Limit;
	order->limit_price = price;
	order->strategy_id = 0;
	order->td_id = 0;
	new_order_event.status = OrderStatus::WaitAck;
	order->insert_time = mm_time::now_in_nano();
	new_order_event.update_time = order->insert_time;
	strcpy_s(order->user_define, order_option.c_str());


	event oe;
	oe.etype = MsgType::OrderInput;
	oe.gen_time = mm_time::now_in_nano();
	oe.ptr = (void*)order;
	market_order_writer_.writer->push(oe, true);

	return order->order_id;
}

void magic_matrix::md::backtest::SimulateMarketOrder::cancel_order(common::OrderPtr order)
{
	event e;
	e.etype = MsgType::CancelOrder;
	e.gen_time = mm_time::now_in_nano();
	e.ptr = (void*)order.get();

	market_order_writer_.writer->push(e, true);
}

void magic_matrix::md::backtest::SimulateMarketOrder::modify_order(const std::string& symbol, double price, int qty, common::OrderWay::type orderway)
{
	auto& order_map = orderway == OrderWay::Buy ? order_book_.bids() : order_book_.asks();

	auto key = ComparablePrice(orderway == OrderWay::Buy, price);

	auto found = order_map.equal_range(key);
	if (found.first != found.second)
	{
		auto iter = found.first;

		auto order = iter->second.ptr();
		order->volume_cancel = qty;
		event e;
		e.etype = MsgType::ModifyOrderBook;
		e.gen_time = mm_time::now_in_nano();
		e.ptr = (void*)order.get();

		market_order_writer_.writer->push(e, true);
		qty = 0;
	}
	else
	{
		SPDLOG_ERROR("cant find order (price,qty) at ({},{}) from order_map", price, qty);
	}
}

void magic_matrix::md::backtest::SimulateMarketOrder::reset_match_engine(const common::Quote& quote)
{

	auto ask1 = quote.ask_price[0];
	auto ask1_vol = quote.ask_volume[0];

	auto bid1 = quote.bid_price[0];
	auto bid1_vol = quote.bid_volume[0];

	auto sell_change = recover_engine(quote, ask1, ask1_vol, OrderWay::Sell);
	auto buy_change  = recover_engine(quote, bid1, bid1_vol, OrderWay::Buy);
	send_flag(quote, MsgType::type::ResetMatchEngine);

	if (sell_change || buy_change)
	{
		depth_change_call_back(MsgType::ResetMatchEngineEOF);
	}

	//std::cout << " -----------------------------------------------("<<quote.instrument_id<<") End of Quote------------------------------------------------ " << std::endl;
	Quote* q = quote_allocator_.data();
	*q = quote;
	q->ask_volume[0] = order_book_.depth().asks()->aggregate_qty();
	q->bid_volume[0] = order_book_.depth().bids()->aggregate_qty();

	event e;
	e.etype = MsgType::Quote;
	e.gen_time = mm_time::now_in_nano();
	e.ptr = q;
	quote_writer_.writer->push(e, true);

	//block to ensure strategy finished operation
	depth_change_call_back(MsgType::QuoteEnd);
}

bool magic_matrix::md::backtest::SimulateMarketOrder::recover_engine(const common::Quote& quote, double price, int qty, common::OrderWay::type way)
{
	bool me_change = false;
	auto symbol = quote.get_instrument_id();
	int cancel_qty = 0;
	int insert_qty = 0;

	auto key = ComparablePrice(way == OrderWay::Buy, price);

	auto track = way == OrderWay::Buy ? order_book_.bids() : order_book_.asks();
	auto found = track.equal_range(key);

	if (found.first == found.second)
	{
		if (qty > 0)
		{
			insert_order(quote, price, qty, way,"reset_engine");
			me_change = true;
		}
	}

	for (auto iter = track.begin(); iter != track.end(); iter = track.upper_bound(iter->first))
	{
		int strategy_qty = 0;
		int total_qty = 0;
		auto [first, second] = track.equal_range(iter->first);
		auto level = first;
		while (level != second)
		{
			if (level->second.ptr()->strategy_id != 0)
			{
				strategy_qty += level->second.open_qty();
			}
			total_qty += level->second.open_qty();
			level++;
		}
		auto self_qty = total_qty - strategy_qty;

		auto condition = (way == OrderWay::Buy) ? (iter->first.price() > price) : (iter->first.price() < price);

		if (condition)
		{
			cancel_qty = self_qty;
			if (cancel_qty > 0)
			{
				modify_order(symbol, iter->first.price(), cancel_qty, way);
				me_change = true;
			}
		}

		else if (iter->first.price() == price)
		{

			if (total_qty > qty)
			{
				int delta_qty = total_qty - qty;
				cancel_qty = delta_qty < self_qty ? delta_qty : self_qty;
			}
			else {
				insert_qty = qty - total_qty;
			}

			if (cancel_qty > 0)
			{
				modify_order(symbol, iter->first.price(), cancel_qty, way);
				me_change = true;
			}

			if (insert_qty > 0)
			{
				insert_order(quote, iter->first.price(), insert_qty, way, "reset_engine");
				me_change = true;
			}
			break;
		}

		cancel_qty = 0;
		insert_qty = 0;
	}

	return me_change;
}

bool magic_matrix::md::backtest::SimulateMarketOrder::recover_order(const common::Quote& quote, double price, int qty, common::OrderWay::type way, int market_vol)
{
	auto symbol = quote.get_instrument_id();
	int cancel_qty = 0;
	int insert_qty = 0;
	bool change = false;


	auto key = ComparablePrice(way == OrderWay::Buy, price);

	auto track = way == OrderWay::Buy ? order_book_.bids() : order_book_.asks();
	auto found = track.equal_range(key);

	if (found.first == found.second)
	{
		if (qty > 0)
		{
			insert_order(quote, price, qty, way);
			change = true;
		}
	}

	for (auto iter = track.begin(); iter != track.end(); iter = track.upper_bound(iter->first))
	{
		int strategy_qty = 0;
		int total_qty = 0;
		auto [first, second] = track.equal_range(iter->first);
		auto level = first;
		while (level != second)
		{
			if (level->second.ptr()->strategy_id != 0)
			{
				strategy_qty += level->second.open_qty();
			}
			total_qty += level->second.open_qty();
			level++;
		}
		auto self_qty = total_qty - strategy_qty;

		if (self_qty > market_vol)
		{
			self_qty -= market_vol;
			market_vol = 0;
		}
		else
		{
			market_vol -= self_qty;
			self_qty = 0;
		}

		auto condition = (way == OrderWay::Buy) ? (iter->first.price() > price) : (iter->first.price() < price);

		if (condition)
		{
			cancel_qty = self_qty;
			if (cancel_qty > 0)
			{
				modify_order(symbol, iter->first.price(), cancel_qty, way);
			}
		}

		else if (iter->first.price() == price)
		{

			if (total_qty > qty)
			{
				int delta_qty = total_qty - qty;
				cancel_qty = delta_qty < self_qty ? delta_qty : self_qty;
			}
			else {
				insert_qty = qty - total_qty;
			}

			if (cancel_qty > 0)
			{
				modify_order(symbol, iter->first.price(), cancel_qty, way);
			}

			if (insert_qty > 0)
			{
				insert_order(quote, iter->first.price(), insert_qty, way);
			}
			break;
		}

		cancel_qty = 0;
		insert_qty = 0;

	}
	return change;
}

void magic_matrix::md::backtest::SimulateMarketOrder::depth_change_call_back(common::MsgType::type msg_type_callback)
{
	bool match_over = false;
	magic_matrix::td::backtest::DepthOrderBook* book = nullptr;
	while (1)
	{
		if (match_over)
		{
			if (book)
			{
				order_book_ = *book;
			}
			break;
		}
		auto events = order_book_change_reader_.read_data();
		for (const auto& current_event : events)
		{
			auto msg_type = current_event->etype;
			if (msg_type == MsgType::type::OrderBookChange)
			{
				magic_matrix::td::backtest::DepthOrderBook* depth_order_book = (magic_matrix::td::backtest::DepthOrderBook*)current_event->ptr;
				if (depth_order_book && depth_order_book->symbol() == symbol_)
				{
					book = depth_order_book;
				}
			}
			else if (msg_type == msg_type_callback)
			{
				match_over = true;
			}
			debug_file_ << fmt::format("(msgtype :{})", msg_type)<<std::endl;
		}
	}
}
