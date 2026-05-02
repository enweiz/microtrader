#include "trader_bt.h"
#include "oms.h"
#include "mm_order.h"
#include "config.h"
#include "context/strategyfactory.h"
#include "simulate_market_order.h"

#include <boost/tokenizer.hpp>   
#include <boost/algorithm/string.hpp>

using namespace magic_matrix::common;
using namespace magic_matrix::oms;
using namespace magic_matrix::td::backtest;
using namespace magic_matrix::strategy;

bool magic_matrix::td::backtest::TraderBT::init(const Json::Value& td_node)
{
	//td is local, so don't need to configure now
	int ring_len = td_node.get("RBLen", 100000).asInt();
	if (ring_len < 100000)
		ring_len = 100000;

	td_writer_ = Writer::register_writer(TD, ring_len);
	trader_allocator.allocate(ring_len);
	order_allocator.allocate(1024);
	position_allocator.allocate(1024);

	auto [system_root, trading_day, mid, tid] = Config::GetBasicInfo();
	auto strategy_list = system_root["strategy"];
	for (Json::Value::ArrayIndex si = 0; si < strategy_list.size(); si++)
	{
		auto market_making = strategy_list[si]["instrument_ids"]["futures"]["market_making"].asString();

		std::vector<std::string> market_making_vec;
		boost::split(market_making_vec, market_making, boost::is_any_of(" ,"), boost::token_compress_on);
		for (const auto& mm : market_making_vec)
		{
			backtest_order_book_writers_[mm] = Writer::register_writer(mm, ring_len);
		}

		auto name = strategy_list[si]["name"].asString();
		auto id = strategy_list[si].get("id", 1).asInt();
		auto dir = strategy_list[si]["dir"].asString();

		auto future = strategy_list[si]["instrument_ids"]["futures"];
		auto benchmark_instrument = future["benchmark"].asString();
		auto market_making_instrument = future["market_making"].asString();
		bentchmark_.push_back(benchmark_instrument);

		std::vector<std::string> mm_vec;
		boost::split(mm_vec,market_making_instrument, boost::is_any_of(" ,"));

		auto strategy = StrategyFactory::create_strategy(name, id, trading_day, dir, mid, tid);
		strategy->init_instrument(benchmark_instrument, mm_vec);

		strategies_[id] = strategy;
		auto ctx = std::make_shared<BackTestContext>(strategy);
		contexts_[id] = ctx;
		ctx->react();
	}
	return true;
}

bool magic_matrix::td::backtest::TraderBT::connect()
{	
	req_position();
	for (const auto& s : strategies_)
	{
		auto instrument_list = s.second->subscribe_instruments();
		auto ctx = contexts_[s.first];
		ctx->subscribe(0, instrument_list);

		s.second->pre_start(ctx);
	}
	td_thread_ = std::thread(std::bind(&TraderBT::on_start,this));
	td_state = BrokerState::type::Ready;
    return true;
}

void magic_matrix::td::backtest::TraderBT::on_start()
{
	debug_file.open("random_shffule.txt");

    //read market order
	 if (!backtest_reader_.subscribe(MD))
    {
        SPDLOG_ERROR("subscribe backtest quote failed");
    }

    if (!backtest_reader_.subscribe(magic_matrix::md::backtest::BTMARKET_ORDER))
    {
        SPDLOG_ERROR("subscribe backtest writer failed");
    }

    while (1)
    {
        auto events = backtest_reader_.read_data(true);
        for (const auto& current_event : events)
        {
            auto msg_type = current_event->etype;
			if (msg_type == MsgType::type::Quote)
            {
                Quote* q = (Quote*)current_event->ptr;
              	if (q)
				{
					auto quote = current_event->data<Quote>();
					for (const auto& s : strategies_)
					{
						auto ctx = contexts_[s.first];
						auto book = ctx->get_book_context();
						if (book->in_book(quote.get_instrument_id()))
						{
							book->update_quote(quote);
							s.second->on_quote(ctx, quote);
						}
					}
					if (std::find(bentchmark_.begin(),bentchmark_.end(),q->get_instrument_id())== bentchmark_.end())
					{
						common::event e;
						e.etype = MsgType::QuoteEnd;
						e.gen_time = common::mm_time::now_in_nano();
						e.ptr = nullptr;
						backtest_order_book_writers_[q->get_instrument_id()].writer->push(e, true);
					}
				} 
            }

            else if (msg_type == MsgType::type::OrderInput)
            {
                Order* order = (Order*)current_event->ptr;
				if (order)
				{
					if (order && std::string(order->user_define) != "reset_engine")
					{
						add_random_shuffle_queue(*current_event);
					}
					else
					{						
						insert_order(*current_event);
					}
				}				
            }

            else if (msg_type == MsgType::type::CancelOrder)
            {
                Order* order = (Order*)current_event->ptr;
                if (order)
                {                 
                    cancel_order(*current_event);
                }
            }

            else if (msg_type == MsgType::type::QuoteEOF)
            {
                Quote* quote = (Quote*)current_event->ptr;
                if (quote)
                {
                    auto symbol = quote->get_instrument_id();
                    //send order to match engine
                    auto& orders = orders_ready_for_match_[symbol];
					//判断是否存在双边报价的订单
					for (const auto& ord : orders)
					{
						if (ord->strategy_id != 0 && ord->parent_id !=0)
						{
							mm_quote *mmq = get_mm_quote_by_id(ord->parent_id);
							if (mmq)
							{
								if (strategies_.count(ord->strategy_id) > 0)
								{
									strategies_[ord->strategy_id]->on_mm_quote(contexts_[ord->strategy_id], mmq);
									break;
								}
							}
						}
					}
					//随机排列
					newTurn = true;
                    auto random_orders = random_shuffle_order(orders);
                    std::ostringstream oss("");
                    oss << "*********************tick:"<< mm_time::strftime(quote->data_time) 
					<< fmt::format(",(buy_price:{},buy_vol:{},ask_price:{},ask_vol:{})", quote->bid_price[0], quote->bid_volume[0],quote->ask_price[0],quote->ask_volume[0]) 
					<< "***********************" << std::endl;
                    for (const auto& rd : random_orders)
                    {
                        oss << fmt::format("(strategy_id:{},limit_price:{},qty:{},way:{})",rd.second->strategy_id, rd.second->limit_price, rd.second->volume, rd.second->way) << std::endl;
                        //oss << fmt::format("(tick:{},strategy_id:{},limit_price:{},qty:{},way:{})", mm_time::strftime(quote->data_time), rd->strategy_id, rd->limit_price, rd->volume, rd->way) << std::endl;
                        event e;
                        e.etype = MsgType::type::OrderInput;
                        e.gen_time = mm_time::now_in_nano();
                        e.ptr = (void*)(rd.second);
                        insert_order(e);
                    }

					for (const auto ct : trade_callback_)
					{
						auto strategy_id = ct.strategy_id;
						strategies_[strategy_id]->on_trade(contexts_[strategy_id], ct);
					}
					trade_callback_.clear();
					newTurn = false;

                    //mark finished
                    match_finished(symbol);
                    orders.clear();
                    if(quote->get_instrument_id() == "eg2010")
                    debug_file << oss.str() << std::endl;
                }               
            }

            else if (msg_type == MsgType::type::ModifyOrderBook)
            {
                modify_order(*current_event);
            }

            else if (msg_type == MsgType::type::ResetMatchEngine)
            {
                Quote* quote = (Quote*)current_event->ptr;
                if (quote)
                {
                    auto symbol = quote->get_instrument_id();
                    reset_engine(symbol);
                }
            }
            else if(msg_type == MsgType::type::ClearEngine)
            {
                 Quote* quote = (Quote*)current_event->ptr;
                if (quote)
                {
                    auto symbol = quote->get_instrument_id();
                    clear_engine(symbol);
                }
            }
        }
    }
}

bool magic_matrix::td::backtest::TraderBT::insert_order(const common::event& event)
{
	auto order = (Order*)event.ptr;
	if (order)
	{
		auto symbol = order->get_instrument_id();						
		if (books_.count(symbol) == 0)
		{
			addBook(symbol);
		}
		OrderPtr order_ptr = std::make_shared<Order>();
		*order_ptr = *order;
		auto book = findBook(symbol);
		orders_[order->order_id] = order_ptr;

		const liquibook::book::OrderConditions conditions = (order->all_or_none() ? AON : NOC) | (order->immediate_or_cancel() ? IOC : NOC);
		if (book)
		{
			book->add(order_ptr,conditions);
		}
		else
		{
			SPDLOG_ERROR("can't find symbol {} order_book", symbol);
			return false;
		}		
	}
	return order != nullptr;
}

bool magic_matrix::td::backtest::TraderBT::cancel_order(const common::event& event)
{
	auto order = (Order*)event.ptr;
	if (order)
	{
		auto order_id = order->order_id;
		auto symbol = order->get_instrument_id();

		auto order_ptr = findOrder(order_id);
		auto book = findBook(symbol);

		if (book && order_ptr)
		{
			book->cancel(order_ptr);
		}
		else
		{
			SPDLOG_ERROR("can't find symbol {} order_book", symbol);
			return false;
		}
	}
	return order != nullptr;
    
}

void magic_matrix::td::backtest::TraderBT::add_random_shuffle_queue(const magic_matrix::common::event& event)
{
	auto order = (Order*)event.ptr;
	if (order)
	{
		auto symbol = order->get_instrument_id();
		auto& orders = orders_ready_for_match_[symbol];
		orders.push_back(order);
	}
}

bool magic_matrix::td::backtest::TraderBT::modify_order(const common::event& event)
{
	auto order = (Order*)event.ptr;
	if (order)
	{
		auto order_id = order->order_id;
		auto symbol = order->get_instrument_id();

		auto order_ptr = findOrder(order_id);
		auto book = findBook(symbol);

		if (book)
		{
			book->modify(order_ptr->price(), order->volume_cancel,order->is_buy());
		}
		else
		{
			SPDLOG_ERROR("can't find symbol {} order_book", symbol);
			return false;
		}
	}
	return order != nullptr;
}


void magic_matrix::td::backtest::TraderBT::match_finished(const std::string& symbol)
{
	//通知重置结束
	common::event e;
	e.etype = MsgType::MatchEOF;
	e.gen_time = common::mm_time::now_in_nano();
	e.ptr = nullptr;
	backtest_order_book_writers_[symbol].writer->push(e, true);
}

void magic_matrix::td::backtest::TraderBT::clear_engine(const std::string& symbol)
{
	auto book = findBook(symbol);
	if (book)
	{
		book->reset();
	}
}

void magic_matrix::td::backtest::TraderBT::reset_engine(const std::string& symbol)
{

	common::event e;
	e.etype = MsgType::ResetMatchEngineEOF;
	e.gen_time = common::mm_time::now_in_nano();
	e.ptr = nullptr;
	backtest_order_book_writers_[symbol].writer->push(e, true);
}

void magic_matrix::td::backtest::TraderBT::on_depth_change(const DepthOrderBook* book, const BookDepth* depth)
{
	order_event(book,MsgType::OrderBookChange,backtest_order_book_writers_[book->symbol()]);
}

void magic_matrix::td::backtest::TraderBT::on_accept(const OrderPtr& order)
{
	if (order->strategy_id != 0)
	{
		auto ord = get_order_by_id(order->order_id);
		if (ord)
		{
			ord->next_order_event().status = OrderStatus::Ack;
			if (strategies_.count(order->strategy_id) > 0)
			{
				strategies_[order->strategy_id]->on_order(contexts_[order->strategy_id],ord);
			}
		}
	}

}

void magic_matrix::td::backtest::TraderBT::on_reject(const OrderPtr& order, const char* reason)
{
	if (order->strategy_id != 0)
	{
		auto ord = get_order_by_id(order->order_id);
		if (ord)
		{
			ord->next_order_event().status = OrderStatus::Reject;
			ord->error_id = 9999;
			ord->set_error_msg(reason);
			if (strategies_.count(order->strategy_id) > 0)
			{
				strategies_[order->strategy_id]->on_order(contexts_[order->strategy_id], ord);
			}
		}
	}
}

//order_id, backtest other order's strategy_id is zero
void magic_matrix::td::backtest::TraderBT::on_fill(const OrderPtr& order, const OrderPtr& matched_order, liquibook::book::Quantity fill_qty, liquibook::book::Cost fill_cost)
{
	auto create_trader = [this,&order,&matched_order,fill_qty,fill_cost](Order* orderptr,const RBwriter<event>& writer)
	{
		OrderStatus order_status = OrderStatus::Undef;
		Trade* trader = trader_allocator.data();

		// cal volume
		auto& order_next = orderptr->next_order_event();
		order_next.volume_traded = fill_qty;
		order_next.volume_left -= fill_qty;

		//create trade
		strcpy_s(trader->instrument_id, orderptr->instrument_id);
		strcpy_s(trader->exchange_id, orderptr->exchange_id);

		trader->exec_price = fill_cost / fill_qty;
		trader->volume = fill_qty;
		trader->oc = orderptr->offset;
		trader->way = orderptr->way;
		strcpy_s(trader->trading_day, orderptr->trading_day);

		trader->order_id = orderptr->order_id;
		trader->strategy_id = orderptr->strategy_id;
		trader->order_price = orderptr->limit_price;
		trader->parent_order_id = orderptr->parent_id;

		//partial filled
		if (orderptr->latest_order_event().volume_left != 0)
		{
			if (orderptr->immediate_or_cancel())
			{
				order_status = OrderStatus::PExec_Cancel;
			}
			else if (orderptr->price_type == PriceType::Limit)
			{
				order_status = OrderStatus::PExec_Ack;
			}
		}
		else
		{
			//all filled
			order_status = OrderStatus::Exec;
		}
		order_next.status = order_status;

		//order & trader callback
		if (strategies_.count(orderptr->strategy_id) > 0)
		{
			strategies_[orderptr->strategy_id]->on_order(contexts_[orderptr->strategy_id], orderptr);

			auto ctx = contexts_[orderptr->strategy_id];
			auto book = ctx->get_book_context();
			book->update_pnl(*trader);
			//strategies_[orderptr->strategy_id]->on_trade(contexts_[orderptr->strategy_id], *trader);
			if (newTurn)
			{
				trade_callback_.push_back( *trader);
			}		
			else
			{
				strategies_[orderptr->strategy_id]->on_trade(contexts_[orderptr->strategy_id], *trader);
			}
		}
	};
	int strategy_count{ 0 };
	if (order->strategy_id != 0)
	{
		auto ord = get_order_by_id(order->order_id);
		if (ord)
		{
			create_trader(ord,td_writer_);
		}
		++strategy_count;
	}
	else if (matched_order->strategy_id != 0)
	{
		auto ord = get_order_by_id(matched_order->order_id);
		if (ord)
		{
			create_trader(ord, td_writer_);
		}
		++strategy_count;
	}
	//策略自成交
	if (strategy_count == 2)
	{
		SPDLOG_WARN("strategy self close ([{},{},{}] & [{},{},{}])",order->order_id,order->way,order->limit_price,
			matched_order->order_id, matched_order->way, matched_order->limit_price);
	}
}

void magic_matrix::td::backtest::TraderBT::on_cancel(const OrderPtr& order)
{	
	if (order->strategy_id)
	{
		auto ord = get_order_by_id(order->order_id);
		if (ord)
		{
			ord->next_order_event().status = OrderStatus::Cancel;
			if (strategies_.count(order->strategy_id) > 0)
			{
				strategies_[order->strategy_id]->on_order(contexts_[order->strategy_id], ord);
			}
		}
	}
	
}

void magic_matrix::td::backtest::TraderBT::on_cancel_reject(const OrderPtr& order, const char* reason)
{
	if (order->strategy_id)
	{
		auto ord = get_order_by_id(order->order_id);
		if (ord)
		{
			ord->next_order_event().status = OrderStatus::Reject;
			ord->error_id = 7777;
			ord->set_error_msg(reason);
			if (strategies_.count(order->strategy_id) > 0)
			{
				strategies_[order->strategy_id]->on_order(contexts_[order->strategy_id], ord);
			}
		}
	}
}

OrderPtr magic_matrix::td::backtest::TraderBT::findOrder(const uint64_t order_id)
{
	OrderPtr order(nullptr);
	if (auto entry = orders_.find(order_id); entry != orders_.end())
	{
		order = entry->second;
	}
	return order;
}

OrderBookPtr magic_matrix::td::backtest::TraderBT::findBook(const std::string& symbol)
{
	OrderBookPtr result(nullptr);
	auto entry = books_.find(symbol);
	if (entry != books_.end())
	{
		result = entry->second;
	}
	return result;
}

OrderBookPtr magic_matrix::td::backtest::TraderBT::addBook(const std::string& symbol)
{
	auto result = std::make_shared<DepthOrderBook>(symbol);
    result->set_order_listener(this);
	result->set_depth_listener(this);
    books_[symbol] = result;
	return result;
}


bool magic_matrix::td::backtest::TraderBT::req_position()
{
	auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
	//parse position
	auto pos_node = root["backtest"]["position"];
	auto avg_buy_price = pos_node["avg_buy_price"].asDouble();
	auto avg_sell_price = pos_node["avg_sell_price"].asDouble();
	auto td_long_pos = pos_node["td_long_pos"].asInt();
	auto td_short_pos = pos_node["td_short_pos"].asInt();

	std::vector<std::string> market_making_vec;

	auto strategy_list = root["strategy"];
	for (Json::Value::ArrayIndex si = 0; si < strategy_list.size(); si++)
	{
		auto benchmark     = strategy_list[si]["instrument_ids"]["futures"]["benchmark"].asString();
		auto market_making = strategy_list[si]["instrument_ids"]["futures"]["market_making"].asString();	
		boost::split(market_making_vec, market_making,boost::is_any_of(" ,"), boost::token_compress_on);

		//bentchmark
		Position bentchmark_pos;
		strcpy_s(bentchmark_pos.instrument_id, benchmark.c_str());
		bentchmark_pos.avg_buy_price = avg_buy_price;
		bentchmark_pos.avg_sell_price = avg_sell_price;
		bentchmark_pos.td_long_pos = td_long_pos;
		bentchmark_pos.td_short_pos = td_short_pos;
		bentchmark_pos.yst_long_pos = 0;
		bentchmark_pos.yst_short_pos = 0;
		bentchmark_pos.tot_long_pos = bentchmark_pos.td_long_pos + bentchmark_pos.yst_long_pos;
		bentchmark_pos.tot_short_pos = bentchmark_pos.td_short_pos + bentchmark_pos.yst_short_pos;

		position_map_[benchmark] = bentchmark_pos;

		//market_making
		for(const auto& mm:market_making_vec)
		{
			Position market_making_pos;
			market_making_pos.avg_buy_price = avg_buy_price;
			market_making_pos.avg_sell_price = avg_sell_price;
			market_making_pos.td_long_pos = td_long_pos;
			market_making_pos.td_short_pos = td_short_pos;
			market_making_pos.yst_long_pos = 0;
			market_making_pos.yst_short_pos = 0;
			market_making_pos.tot_long_pos = market_making_pos.td_long_pos + market_making_pos.yst_long_pos;
			market_making_pos.tot_short_pos = market_making_pos.td_short_pos + market_making_pos.yst_short_pos;
			strcpy_s(market_making_pos.instrument_id, mm.c_str());
			position_map_[mm] = market_making_pos;
		}
	}

	//add to book
	for (const auto& s : strategies_)
	{
		auto ctx = contexts_[s.first];
		auto book = ctx->get_book_context();
		book->add_to_book(market_making_vec);
	}

	for (const auto& [symbol,pos] : position_map_)
	{
		for (const auto& s : strategies_)
		{
			auto ctx = contexts_[s.first];
			auto book = ctx->get_book_context();
			if (book->in_book(pos.get_instrument_id()))
			{
				book->update_pos(pos);
			}
		}
	}

	return true;
}

std::map<double, Order*> magic_matrix::td::backtest::TraderBT::random_shuffle_order(const std::vector<common::Order*> orders)
{
    std::map<double, Order*> order;
    //�ж�orders������û�в��Ե�order
    //bool exist_strategy_order = false;
    //double inc = 0;
    //for (const auto& ord : orders)
    //{
    //    if (ord->strategy_id != 0)
    //    {
    //        exist_strategy_order = true;
    //        break;
    //    }
    //    order[inc] = ord;
    //    inc++;
    //}

    //std::uniform_real_distribution<double> dist(std::nextafter(0, DBL_MAX), 1.0);

    //double lambdaLO = 1 / 0.1;
    //double lambdaMO = 1 / 0.6;
    //double lambdaS1 = 1 / 0.6;
    //double lambdaS2 = 1 / 0.8;
    ////exponential_distribution
    //double randLO;
    //double randMO;
    //double randS1;
    //double randS2;

    //if (exist_strategy_order)
    //{
    //    order.clear();
    //    for (const auto& ord : orders)
    //    {
    //        //M-Lo
    //        if (ord->strategy_id == 0 && ord->limit_price != 0)
    //        {
    //            randLO = -log(dist(random_)) / lambdaLO;
    //            order[randLO] = ord;
    //        }

    //        //M-Mo
    //        else if (ord->strategy_id == 0 && ord->limit_price == 0)
    //        {
    //            randMO = -log(dist(random_)) / lambdaMO;
    //            order[randMO] = ord;
    //        }

    //        //S-Lo
    //        else if (ord->strategy_id != 0)
    //        {
    //            if (std::string(ord->user_define) == "normal")
    //            {
    //                randS1 = -log(dist(random_)) / lambdaS1;
    //                order[0.35 + randS1 / 10] = ord;
    //            }
    //            else {
    //                randS2 = -log(dist(random_)) / lambdaS2;
    //                order[0.45 + randS2 / 10] = ord;
    //            }

    //        }
    //    }
    //    std::cout << " exp random " << randLO << " " << randMO << " " << randS1 << " " << randS2 << std::endl;
    //}
    double inc = 0;
    for (const auto& ord : orders)
    {
        if (ord->strategy_id == 0 && ord->limit_price == 0)
        {
            if (ord->is_buy())
                order[0.1 + inc] = ord;
            else
                order[0.2 + inc] = ord;
        }
        else if (ord->strategy_id == 0 && ord->limit_price != 0)
        {
            if (ord->is_buy())
                order[0.3 + inc] = ord;
            else
                order[0.4 + inc] = ord;
        }
        else if (ord->strategy_id != 0)
        {
            if (ord->is_buy())
                order[0.5 + inc] = ord;
            else
                order[0.6 + inc] = ord;
        }
        inc += 0.0001;
    }

    return order;
}

