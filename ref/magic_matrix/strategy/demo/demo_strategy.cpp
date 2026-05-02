#include "demo_strategy.h"
#include "mm_log.h"
#include "SQLite/instrument_contain.h"

#include <boost/date_time/gregorian/gregorian.hpp> 
#include <boost/date_time/posix_time/posix_time.hpp> 

using namespace magic_matrix::strategy;
using namespace magic_matrix::common;
using namespace std::chrono;

std::vector<std::string> demo_strategy::subscribe_instruments()
{
    std::vector<std::string> instrument_list = {"rr2101"};
    return instrument_list;
}


//运行前
void demo_strategy::pre_start(Context_ptr context)
{
    
}

//行情数据更新回调
//@param quote             行情数据
void demo_strategy::on_quote(Context_ptr context, const Quote &quote)
{
    static int count = 0;
    if (count < 1)
    {
        SPDLOG_DEBUG(" instrument_id:{} last_price is:{} bid {} ask {}", quote.instrument_id, quote.last_price, quote.bid_price[0], quote.ask_price[0]);
        Instrument* ins = instrument_contain::get_instance()->get_instrument((char*)quote.instrument_id);
        //双边报价
        auto bid = quote.lower_limit_price;
        auto ask = quote.upper_limit_price;

        context->insert_mm_quote_order(*ins, bid, 1, ask, 1, OrderOpenClose::type::Open, OrderOpenClose::type::Open);
        count++;
    }
}

//订单信息更新回调
//@param order             订单信息数据
void demo_strategy::on_order(Context_ptr context, Order* order)
{    
    //auto parent_id = order->parent_id;
    ////单边报的单子
    //if (parent_id == 0)
    //{
    //    auto instrument_id = order->get_instrument_id();
    //    while (order->read_index < order->write_index)
    //    {
    //        auto order_event = order->events[(order->read_index++) & (order->events.size() - 1)];
    //        if (order_event.status == OrderStatus::Ack)
    //        {
    //            oneway_pending_orders[order->order_id] = order;
    //            cancel_oneway_pending_orders(context);
    // 
    //        }

    //        else if (is_final_status(order_event.status))
    //        {
    //           //remove orders from oneway 
    //            auto order_id = order->order_id;
    //            
    //            if (auto found = oneway_pending_orders.find(order_id); found != oneway_pending_orders.end())
    //            {
    //                oneway_pending_orders.erase(found);
    //            }
    //        }
    //    }
    //}
    //SPDLOG_DEBUG(to_string(*order));
 }


void demo_strategy::on_mm_quote(Context_ptr context, const common::mm_quote* mmq)
{

    if (mmq->status == OrderStatus::Ack)
    {
        doubleway_pending_orders[mmq->quote_id] = mmq;

        //pending single way order
        Instrument* ins = instrument_contain::get_instance()->get_instrument((char*)mmq->instrument_id);
        //双边报价
        auto bid = mmq->bid->limit_price;
        auto ask = mmq->ask->limit_price;

       /* context->insert_order(*ins, 1,bid, OrderOpenClose::type::Open,PriceType::Limit);
        context->insert_order(*ins, -1, ask, OrderOpenClose::type::Open, PriceType::Limit);*/

        cancel_doubleway_pending_orders(context);
    }
    else if(is_final_status(mmq->status))
    {
        //remove orders from mmq;
        auto qid = mmq->quote_id;

        if (auto found = doubleway_pending_orders.find(qid); found != doubleway_pending_orders.end())
        {
            doubleway_pending_orders.erase(found);
        }
    }
    SPDLOG_DEBUG("symbol is {} ,sysqryid is {}",mmq->instrument_id, mmq->QuoteSysID);
}

void magic_matrix::strategy::demo_strategy::on_trade(Context_ptr context, const common::Trade& trader)
{
    SPDLOG_DEBUG("on trader, symbol:{} exec_price:{}", trader.get_instrument_id(), trader.exec_price);
    cancel_doubleway_pending_orders(context);
}

bool magic_matrix::strategy::demo_strategy::order_empty()
{
    bool oneway_empty = oneway_pending_orders.empty();
    bool doubleway_empty = doubleway_pending_orders.empty();
    return oneway_empty && doubleway_empty;
}

void magic_matrix::strategy::demo_strategy::cancel_orders(Context_ptr context)
{
    cancel_oneway_pending_orders(context);
    cancel_doubleway_pending_orders(context);
}

void magic_matrix::strategy::demo_strategy::cancel_oneway_pending_orders(Context_ptr context)
{
    for (const auto& [order_id, order] : oneway_pending_orders)
    {
        context->cancel_order(order_id);
    }
}

void magic_matrix::strategy::demo_strategy::cancel_doubleway_pending_orders(Context_ptr context)
{
    for (const auto& [q_id, mmq] : doubleway_pending_orders)
    {
        context->cancel_mm_quote_order(q_id);
    }
}

