#include "context.h"
#include "strategy.h"
#include "mm_log.h"
#include "writer.h"
#include "oms_contain.h"
#include "md_contain.h"

using namespace magic_matrix::strategy;
using namespace magic_matrix::common;
using namespace magic_matrix::md::broker;

Context::Context(const Strategy_ptr& strategy)
{
    strategy_ = strategy;
    oms_ = oms::oms_contain::get_instance()->get_oms(strategy_->name, strategy_->id, strategy_->date, strategy_->strategy_dir);

    auto name = strategy_->name + "_" + std::to_string(strategy->id);
    strategy_writer_ = Writer::register_writer(name,10000);
}


 void Context::react()
 {
    book_context_ = std::make_shared<oms::BookContext>();
 }

 int Context::add_time_interval(uint32_t interval_milli,int64_t milli_duration, const std::function<void()> &callback)
 {
     return timer_.setTimer(callback,timer_type::repeat, interval_milli,milli_duration);
 }


int Context::add_timer(int64_t millitime, const std::function<void()> &callback)
{
    return timer_.setTimer(callback,timer_type::once,0,millitime);
}

void magic_matrix::strategy::Context::stop_timer(int time_id)
{
    timer_.delTimer(time_id);
}



 //订阅行情
//@param source_id   md_id
//@param instruments 合约列表
void Context::subscribe(const int& md_id, const std::vector<std::string> &instruments)
{
    auto md = md_contain::get_instance()->get_md_source_ptr(md_id);
	if (md == nullptr)
	{
        SPDLOG_ERROR("can't get md source by {}",md_id);
        return;
    }
	md->subscribe(instruments);
    book_context_->add_to_book(instruments);
}

//报单
uint64_t Context::insert_order(const Instrument& instrument, int qty, double price,OrderOpenClose::type oc, PriceType::type pt, char* user_define)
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
    SPDLOG_DEBUG("insert_order:(order id {}, time {},symbol {})",ord->order_id,mm_time::strfnow(),ord->instrument_id);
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
    ord->parent_id = 0;
    new_order_event.status = OrderStatus::WaitAck;
    ord->insert_time = mm_time::now_in_nano();
    new_order_event.update_time = ord->insert_time;

    //backtest
    if(user_define)
    strcpy_s(ord->user_define, user_define);
   
    event e;
    e.etype = MsgType::OrderInput;
    e.gen_time = mm_time::now_in_nano();
    e.ptr = (void*)ord;


    strategy_writer_.writer->push(e, true);
    return ord->order_id;
}

//撤单
//@param order_id      订单ID
//@return              撤单操作ID
void Context::cancel_order(uint64_t order_id)
{
    auto qid = (order_id  & oms::MM_QUOTE_ID_MASK) >>30;
    if (qid == 0) //单边
    {
        cancel_oneway_order(order_id);
    }
    else
    {
        cancel_mm_quote_order(order_id);
    }
}

void magic_matrix::strategy::Context::cancel_oneway_order(uint64_t oid)
{
    //SPDLOG_DEBUG("cancel order {}", order_id);
    Order* ord;
    if (!oms_->get_order_by_oid(oid, ord))
    {
        SPDLOG_ERROR("find order {} from oms fail", oid);
        return;
    }
    SPDLOG_DEBUG("cancel_order:(order id {}, time {},symbol {})", ord->order_id, mm_time::strfnow(), ord->instrument_id);
    auto now = mm_time::now_in_nano();

    //ord->status = OrderStatus::WaitCancel;
    //ord->update_time = now;

    event e;
    e.etype = MsgType::CancelOrder;
    e.gen_time = now;
    e.ptr = (void*)ord;

    strategy_writer_.writer->push(e, true);
}

//双边报单
uint64_t Context::insert_mm_quote_order(const Instrument& instrument, double bidprice, int bidquantity, double askprice, int askquantity,
				                           OrderOpenClose::type bidopenClose, OrderOpenClose::type askopenClose , char* fqr_id)
{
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

    Order *bidord, *askord;
    oms_->create_order(bidord);
    oms_->create_order(askord);
    if (bidord == nullptr || askord==nullptr)
    {
        SPDLOG_ERROR("create order failed!");
        return INVALID_ORDER_ID;
    }

    mm_quote *mmq;
    if(!oms_->create_mm_quote(mmq))
    {
        SPDLOG_ERROR("create mm_quote failed!");
        return INVALID_ORDER_ID;
    }

    //bidord
    bidord->read_index = 1;
    auto &new_border_event = bidord->next_order_event();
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
    auto &new_aorder_event = askord->next_order_event();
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

    //mm_quote
    strcpy_s(mmq->instrument_id, instrument.instrument_id);
	strcpy_s(mmq->exchange_id, instrument.exchange_id);
    mmq->bid_id = bidord->order_id;
    mmq->ask_id = askord->order_id;
    mmq->bid = bidord;
    mmq->ask = askord;
    mmq->strategy_id = strategy_->id;
    mmq->td_id = strategy_->td_id;
    mmq->status = OrderStatus::WaitAck;
    mmq->trade_time = 0;
    if (fqr_id == nullptr)
        mmq->use_FQS = false;
    else
    {
        mmq->use_FQS = true;
        strcpy_s(mmq->ForQuoteSysID, fqr_id);
    }

    //write ringbuffer
    event e;
    e.etype = MsgType::MMQuoteInput;
    e.gen_time = mm_time::now_in_nano();
    e.ptr = (void*)mmq;
    strategy_writer_.writer->push(e, true);

    return mmq->quote_id;
}

//取消双边报单
void Context::cancel_mm_quote_order(uint64_t qid)
{
    mm_quote* mmq;
    if(!oms_->get_mm_quote_by_qid(qid, mmq))
    {
        SPDLOG_ERROR("get mm_quote failed by qid {}",qid);
    }
    mmq->status = OrderStatus::WaitCancel;

    event e;
    e.etype = MsgType::CancelQuote;
    e.gen_time = mm_time::now_in_nano();
    e.ptr = (void*)mmq;

    strategy_writer_.writer->push(e, true);
}