#include "risk_control.h"
#include "mm_log.h"
#include "td_contain.h"
#include "writer.h"

#include <algorithm>

using namespace magic_matrix::risk_control;
using namespace magic_matrix::strategy;
using namespace magic_matrix::common;
using namespace magic_matrix::td::broker;
using namespace liquibook::book;

void RiskControl::React()
{
    writer_ = Writer::register_writer(RISK,1024);
    //inital order book
    for(const auto& s:monitor_strategies_)
    {
        auto subscribe_instruments = s->subscribe_instruments();
        for(const auto& ins:subscribe_instruments)
        {
            std::list<Order> orders;
            OrderBook orderbook;
            order_flows_[ins] = orders;
            cancel_order_flows_[ins] = orders;
        }
    }

    //start to monitor the order
    risk_control_thread_ = std::thread(std::bind(&RiskControl::monitor,this));
}

void RiskControl::monitor()
{
    bind_cpu_core(0);
    auto td_source = td_contain::get_instance()->get_td_source_ptr(td_id_);

    //read event from strategy
    for (const auto& s : monitor_strategies_)
    {
        auto name = s->name + "_" + std::to_string(s->id);
        reader_.subscribe(name);    
    }

    //read td for update orderbook
    reader_.subscribe(TD);


    try
    {
        while(running_)
        {
            auto events = reader_.read_data();
            for(const auto& current_event:events)
            {
                auto msg_type = current_event->etype;
                if(msg_type == MsgType::type::OrderInput)
                {
                    Order* order =(Order*) current_event->ptr;
                    if(order)
                    {
                        order->insert_time = mm_time::now_in_nano();

                        auto instrument_id = order->get_instrument_id();
                        if(order_flows_.count(instrument_id) >0)
                        {
                            auto &order_list = order_flows_[instrument_id];
                            auto res1 = orderFlowCheck(*order,order_list,20);
                            auto res2 = selfTradeCheck(order);
                            if(res1 && res2)
                            {
                                td_source->insert_order(*current_event);
                            }
                            else
                            {
                                auto order_event = order->latest_order_event();
                                order_event.status = OrderStatus::Reject;
                                td_source->order_event(order,MsgType::SelfClosing);
                            }                           
                        }
                    }
                }

                else if(msg_type == MsgType::type::CancelOrder)
                {
                    Order* order =(Order*) current_event->ptr;
                    if(order)
                    {
                        order->insert_time = mm_time::now_in_nano();

                        auto instrument_id = order->get_instrument_id();
                        if(cancel_order_flows_.count(instrument_id) >0)
                        {
                            auto &order_list = cancel_order_flows_[instrument_id];
                            auto res1 = orderFlowCheck(*order,order_list,30);
                            if(res1)
                            {
                                td_source->cancel_order(*current_event);
                            }
                        }
                    }
                }
                else if(msg_type == MsgType::type::OrderStatus)
                {
                    Order* order =(Order*) current_event->ptr;
                    if(order)
                    {
                        //单子生命期结束
                        if(is_final_status(order->latest_order_event().status))
                        {
                            auto price{ ComparablePrice(order->is_buy(),order->limit_price) };
                            auto& book = order_books_[order->get_instrument_id()];
                            auto& tracker = order->is_buy() ? book.bids : book.asks;
                            auto [first, second] = tracker.equal_range(price);
                            bool found{ false };
                            while (first != second)
                            {
                                auto& ord = first->second;
                                if (ord->order_id == order->order_id)
                                {
                                    found = true;
                                    tracker.erase(first);
                                    break;
                                }
                                first++;
                            }      
                            if (!found)
                            {
                                SPDLOG_ERROR("order {} is not found in order book",order->order_id);
                            }
                        }
                    }
                }
                else if(msg_type == MsgType::type::MMQuoteInput)
                {
                    mm_quote* mm_order = (mm_quote*)current_event->ptr;
                    if (mm_order)
                    {
                        auto bid_order = mm_order->bid;
                        auto ask_order = mm_order->ask;
                        bid_order->insert_time = mm_time::now_in_nano();

                        auto instrument_id = bid_order->get_instrument_id();
                        if (order_flows_.count(instrument_id) > 0)
                        {
                            auto& order_list = order_flows_[instrument_id];
                            auto res1 = orderFlowCheck(*bid_order, order_list, 20);
                            auto res2 = selfTradeCheck(bid_order);
                            auto res3 = selfTradeCheck(ask_order);
                            if (res1 && res2 && res3)
                            {
                                td_source->insert_mm_quote(*current_event);
                            }
                            else
                            {
                                mm_order->status = OrderStatus::Reject;
                                td_source->order_event(mm_order,MsgType::SelfClosingMM);
                            }
                            
                        }
                    }                  
                }
                else if(msg_type == MsgType::type::CancelQuote)
                {
                    mm_quote* mm_order = (mm_quote*)current_event->ptr;
                    if (mm_order)
                    {
                        //随便取一边
                        auto order = mm_order->bid;
                        order->insert_time = mm_time::now_in_nano();

                        auto instrument_id = order->get_instrument_id();
                        if (cancel_order_flows_.count(instrument_id) > 0)
                        {
                            auto& order_list = cancel_order_flows_[instrument_id];
                            auto res1 = orderFlowCheck(*order, order_list, 30);
                            if (res1)
                            {
                                td_source->cancel_mm_quote(*current_event);
                            }
                        }
                    }                    
                }
            }
        }
    }
    catch(const std::exception& ex)
    {
        //crash
        event e;
        e.source = thread_type::Risk;
        e.etype = MsgType::Crash;
        e.gen_time = mm_time::now_in_nano();
        e.ptr = nullptr;
        writer_.writer->push(e, true);
    }
   
}

void RiskControl::Add_to_monitor(Strategy_ptr strategy)
{
    monitor_strategies_.push_back(strategy);
}


//todo  different instruemnt has different order_limit,so this parameter should be configured
bool RiskControl::orderFlowCheck(const Order& order, std::list<Order>& order_list,uint32_t order_limit)
{
    bool success = true;
    auto now = mm_time::now_in_nano();
    Order front_order;
    
    while(!order_list.empty())
    {       
        front_order = order_list.front();
        auto duration = now - front_order.insert_time;
        if(duration >= time_unit::NANOSECONDS_PER_SECOND)
        {
            order_list.pop_front();
        }
        else
        {
            if(order_list.size() >= order_limit)
            {
                success = false;
                SPDLOG_ERROR("order limit risk,order limit is {} and now order count is {} per second",order_limit,order_list.size());
            }
                
            break;
        }              
    }
      
    order_list.push_back(order);              
    return success;   
}

bool RiskControl::selfTradeCheck(const Order* order)
{
    bool self_close{false};
    auto symbol = order->get_instrument_id();

    auto& book = order_books_[symbol];
    auto& current_orders = order->is_buy() ? book.asks : book.bids;
    auto pos = current_orders.begin();
    while (pos != current_orders.end())
    {
        auto entry = pos++;
        //不检查双边报价的订单
        if(entry->second->parent_id !=0 && order->parent_id !=0)
        {
            continue;
        }

        const ComparablePrice& current_price = entry->first;
        if (current_price.matches(order->limit_price))
        {
            self_close = true;    
            SPDLOG_ERROR("self closing ,[strategy order] is({},{}),[orderbook order] is({},{})",order->way,order->limit_price,entry->second->way, entry->second->limit_price);
            SPDLOG_WARN("[strategy order] order parent_id:{}, order_id:{}",order->parent_id,order->order_id);
            show_order_book(symbol);
        }
    }
    if (!self_close)
    {
        auto& tracker = order->is_buy() ? book.bids : book.asks;
        tracker.insert(std::make_pair(ComparablePrice(order->is_buy(),order->limit_price),const_cast<Order*>(order)));
    }
    return !self_close;
}


void RiskControl::show_order_book(const std::string& symbol)
{   
    const auto& order_book = order_books_[symbol];
    const auto& asks = order_book.asks;
    const auto& bids = order_book.bids;

    std::ostringstream oss;
    oss<<"++++++Ask:"<<std::endl;
    for(const auto&[price,order]:asks)
    {
        oss<<"(price:"<<price<<", qty:"<<order->volume <<", order_id:"<<order->order_id<<", parent_id:"<<order->parent_id<<")"<<std::endl;
    }
    //bid
    oss<<"------Bid:"<<std::endl;
    for(const auto&[price,order]:bids)
    {
        oss<<"(price:"<<price<<", qty:"<<order->volume <<", order_id:"<<order->order_id<<", parent_id:"<<order->parent_id<<")"<<std::endl;
    }
    SPDLOG_WARN("{}'s order_book:\n{}",symbol,oss.str());
}