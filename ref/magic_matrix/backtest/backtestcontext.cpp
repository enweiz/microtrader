#include "backtestcontext.h"
#include "td_contain.h"
#include "trader_bt.h"
#include "context/strategy.h"

using namespace magic_matrix::strategy;
using namespace magic_matrix::td::backtest;

BackTestContext::BackTestContext(const Strategy_ptr& strategy):Context(strategy)
{
    td_source_ = static_cast<TraderBT*>(magic_matrix::td::broker::td_contain::get_instance()->get_td_source_ptr(0));
    strategy_ = strategy;
}

uint64_t BackTestContext::insert_order(const Instrument& instrument, int qty, double price,OrderOpenClose::type oc, PriceType::type pt, char* user_define)
{  
    Order *ord = nullptr;
    if(qty == 0)
    {
        return INVALID_ORDER_ID;
    }

    if(!oms_->create_order(ord))
    {
        SPDLOG_ERROR("create order failed");
        return INVALID_ORDER_ID;
    }
    ord->read_index = 1;
    auto& new_order_event = ord->next_order_event();
    ord->instrument_type = instrument.instrument_type;
    strcpy_s(ord->instrument_id,instrument.instrument_id);
	strcpy_s(ord->exchange_id, instrument.exchange_id);

    if (qty > 0)
        ord->way = OrderWay::Buy;
    else
        ord->way = OrderWay::Sell;

    ord->volume = std::abs(qty);
    new_order_event.volume_left = std::abs(qty);
    
    ord->offset = oc;
    ord->price_type = pt;
    ord->limit_price = price;
    ord->strategy_id = strategy_->id;
    ord->td_id = strategy_->td_id;
    new_order_event.status = OrderStatus::WaitAck;
    ord->insert_time = mm_time::now_in_nano();
    ord->parent_id = 0;
    new_order_event.update_time = ord->insert_time;

    //backtest
    if(user_define)
    strcpy_s(ord->user_define, user_define);
   
    event e;
    e.etype = MsgType::OrderInput;
    e.gen_time = mm_time::now_in_nano();
    e.ptr = (void*)ord;


    td_source_->add_random_shuffle_queue(e);
    return ord->order_id;
}

void BackTestContext::cancel_oneway_order(uint64_t order_id)
{
    //SPDLOG_DEBUG("cancel order {}", order_id);
    Order* ord;
    if (!oms_->get_order_by_oid(order_id, ord))
    {
        SPDLOG_ERROR("find order {} from oms fail", order_id);
        return;
    }

    auto now = mm_time::now_in_nano();

    event e;
    e.etype = MsgType::CancelOrder;
    e.gen_time = now;
    e.ptr = (void*)ord;

    td_source_->cancel_order(e);
}

uint64_t magic_matrix::td::backtest::BackTestContext::insert_mm_quote_order(const common::Instrument& instrument, double bidprice, 
    int bidquantity, double askprice, int askquantity, common::OrderOpenClose::type bidopenClose, common::OrderOpenClose::type askopenClose, char* fqr_id)
{
    //1.先判断有没有双边报价的订单
    std::string symbol = instrument.instrument_id;
    if (qids_.count(symbol) > 0)
    {
        //如果有，顶单
        auto qid = qids_[symbol];
        mm_quote* mmq = nullptr;
        oms_->get_mm_quote_by_qid(qid, mmq);

        if (!mmq)
        {
            SPDLOG_ERROR("find mmq_id {} from oms fail", qid);
        }
        else
        {
            // 先调用on_mm_quote返回cancel
            mmq->status = OrderStatus::Cancel;
            strategy_->on_mm_quote(shared_from_this(), mmq);

            // 分别取消买卖订单
            auto ask = mmq->ask;
            auto bid = mmq->bid;
            cancel_order(ask->order_id);
            cancel_order(bid->order_id);
         }
    }
    
    if (bidquantity == 0 || askquantity == 0)  //不支持单边报，因为有的交易所不支持
    {
        SPDLOG_ERROR("single way order not supported now!");
        return INVALID_ORDER_ID;
    }
    if (askprice <= bidprice)
    {
        SPDLOG_ERROR("ask price should higher than bid price");
        return INVALID_ORDER_ID;
    }

    Order* bidord, * askord;
    oms_->create_order(bidord);
    oms_->create_order(askord);
    if (bidord == nullptr || askord == nullptr)
    {
        SPDLOG_ERROR("create order failed!");
        return INVALID_ORDER_ID;
    }

    mm_quote* mmq;
    if (!oms_->create_mm_quote(mmq))
    {
        SPDLOG_ERROR("create mm_quote failed!");
        return INVALID_ORDER_ID;
    }

    //mm_quote
    strcpy_s(mmq->instrument_id, instrument.instrument_id);
    strcpy_s(mmq->exchange_id, instrument.exchange_id);
    mmq->bid_id = bidord->order_id;
    mmq->ask_id = askord->order_id;
    mmq->bid = bidord;
    mmq->ask = askord;
    mmq->strategy_id = strategy_->id;
    mmq->td_id = strategy_->td_id;
    mmq->status = OrderStatus::Ack;
    if (fqr_id == nullptr)
        mmq->use_FQS = false;
    else
    {
        mmq->use_FQS = true;
        strcpy_s(mmq->ForQuoteSysID, fqr_id);
    }
    qids_[symbol] = mmq->quote_id;
   
    //bidord
    bidord->read_index = 1;
    auto& new_border_event = bidord->next_order_event();
    strcpy_s(bidord->instrument_id, instrument.instrument_id);
    strcpy_s(bidord->exchange_id, instrument.exchange_id);
    bidord->way = OrderWay::Buy;
    bidord->volume = abs(bidquantity);
    new_border_event.volume_left = abs(bidquantity);
    bidord->offset = bidopenClose;
    bidord->price_type = PriceType::Limit;
    bidord->limit_price = bidprice;
    bidord->strategy_id = strategy_->id;
    bidord->td_id = strategy_->td_id;
    bidord->parent_id = mmq->quote_id;
    new_border_event.status = OrderStatus::WaitAck;

    //askord
    askord->read_index = 1;
    auto& new_aorder_event = askord->next_order_event();
    strcpy_s(askord->instrument_id, instrument.instrument_id);
    strcpy_s(askord->exchange_id, instrument.exchange_id);
    askord->way = OrderWay::Sell;
    askord->volume = abs(askquantity);
    new_aorder_event.volume_left = abs(askquantity);
    askord->offset = askopenClose;
    askord->price_type = PriceType::Limit;
    askord->limit_price = askprice;
    askord->strategy_id = strategy_->id;
    askord->td_id = strategy_->td_id;
    askord->parent_id = mmq->quote_id;
    new_aorder_event.status = OrderStatus::WaitAck;

    //ask & bid
    event e1;
    e1.etype = MsgType::OrderInput;
    e1.gen_time = mm_time::now_in_nano();
    e1.ptr = (void*)bidord;
    td_source_->add_random_shuffle_queue(e1);

    //ask & bid
    event e2;
    e2.etype = MsgType::OrderInput;
    e2.gen_time = mm_time::now_in_nano();
    e2.ptr = (void*)askord;
    td_source_->add_random_shuffle_queue(e2);
    
    return  mmq->quote_id;
}

void magic_matrix::td::backtest::BackTestContext::cancel_mm_quote_order(uint64_t qid)
{
    
    mm_quote* mmq = nullptr;
    oms_->get_mm_quote_by_qid(qid, mmq);
    if (mmq)
    {
        auto symbol = mmq->instrument_id;
        if (qids_.count(symbol) > 0)
        {
            // 先调用on_mm_quote返回cancel
            mmq->status = OrderStatus::Cancel;
            strategy_->on_mm_quote(shared_from_this(), mmq);

            // 分别取消买卖订单
            auto ask = mmq->ask;
            auto bid = mmq->bid;
            cancel_order(ask->order_id);
            cancel_order(bid->order_id);
        }
    }
    else
    {
        SPDLOG_ERROR("find mmq_id {} from oms fail", qid);
    }
}
