#include "runner.h"
#include "writer.h"
#include "mm_log.h"
#include "oms_contain.h"

using namespace magic_matrix::strategy;
using namespace magic_matrix::common;



Context_ptr Runner::make_context(const Strategy_ptr& strategy)
{
    return std::make_shared<Context>(strategy);
}

void Runner::add_strategy(const Strategy_ptr &strategy)
{
    if(strategies_.count(strategy->id) > 0)
    {
        SPDLOG_ERROR("strategy id {} already exist",strategy->id);
    }
    else
    {
        strategies_[strategy->id] = strategy;
        auto context = make_context(strategy);
        contexts_[strategy->id] = context;
    }
}


void Runner::run()
{
    const auto& root = RootCfg::GetRootCfg(SYSTEM_CFG);
    auto publish_port = root["ledger"]["publish_port"].asInt();
    auto pull_port = root["ledger"]["pull_port"].asInt();

    server_ = std::make_shared<socket::io_device_master>(true, publish_port, pull_port);

    writer_ = Writer::register_writer(STRATEGY,1024);
    std::vector<std::string> source{MD,TD};
    reader_.subscribe(source);

    for(const auto& c:contexts_)
    {
        auto& ctx = c.second;
        ctx->react();
    }

    thread_ = std::thread(std::bind(&Runner::on_start,this));
}  

void Runner::on_start()
{
    bind_cpu_core(1);
    for(const auto& s:strategies_)
    {
        auto context = contexts_[s.first];
        s.second->pre_start(context);
    }
    try
    {
        while(running_)
        {

            while (server_->get_observer()->wait())
            {
                auto msg = server_->get_observer()->get_notice();
                nlohmann::json j = msg;
                Json::Reader reader;
                Json::Value cmd;
                if (reader.parse(msg, cmd))
                {
                    auto msg_type = cmd["msg_type"].asInt();
                    if (msg_type == MsgType::StopSendOrder)
                    {
                        auto symbol = cmd["symbol"].asString();
                        if (symbol == "@" or symbol == "all")
                        {
                            for (const auto& s : strategies_)
                            {
                                auto ctx = contexts_[s.first];
                                s.second->stop_mm(ctx);
                            }
                        }
                        else
                        {
                            for (const auto& s : strategies_)
                            {
                                auto ctx = contexts_[s.first];
                                s.second->stop_mm(ctx,symbol);
                            }
                        }
                    }
                    else if (msg_type == MsgType::RecorveSendOrder)
                    {
                        auto symbol = cmd["symbol"].asString();      
                        if (symbol == "@" or symbol == "all")
                        {
                            for (const auto& s : strategies_)
                            {
                                s.second->restore();
                            }
                        }
                        else
                        {
                            for (const auto& s : strategies_)
                            {
                                s.second->restore(symbol);
                            }
                        }               
                    }
                    else if(msg_type == MsgType::AdjustSpd)
                    {
                        auto symbol = cmd["symbol"].asString();
                        auto bid_adjust = cmd["bid_spd"].asDouble();
                        auto ask_adjust = cmd["ask_spd"].asDouble();
                        for (const auto& s : strategies_)
                        {
                            auto ctx = contexts_[s.first];
                            s.second->adjust_spd(symbol,ask_adjust,bid_adjust);
                        }
                    }
                    else if(msg_type == MsgType::AdjustBaseSpd)
                    {
                        auto symbol = cmd["symbol"].asString();
                        auto bid_adjust = cmd["bid_spd"].asDouble();
                        auto ask_adjust = cmd["ask_spd"].asDouble();
                        for (const auto& s : strategies_)
                        {
                            auto ctx = contexts_[s.first];
                            s.second->adjust_base_spd(symbol,ask_adjust,bid_adjust);
                        }
                    }
                    else if(msg_type == MsgType::ClosePos)
                    {
                        cmd_timer_.resetTimer();
                        auto symbol = cmd["symbol"].asString();
                        auto vol = cmd.get("volume",0).asInt();
                        for (const auto& s : strategies_)
                        {
                            auto ctx = contexts_[s.first];
                            //s.second->close_position(ctx,symbol);
                            for(int i = 0;i<5;i++)
                            {
                                // ctx->add_timer(i*3000, [this, ctx,symbol,s]()
                                // {
                                //     s.second->close_position(ctx,symbol);
                                // });
                                if(vol == 0)
                                {
                                    cmd_timer_.setTimer([ctx,symbol,s] 
                                    {
                                        s.second->close_position(ctx,symbol);
                                        }, timer_type::once, 0, i * 1000
                                    );
                                }
                                else
                                {                                  
                                    s.second->close_position_qty(ctx,symbol,vol);   
                                    break;                                                      
                                }
                                
                               
                            }
                        }
                    }
                    else if(msg_type == MsgType::CloseAllPos)
                    {
                        auto symbol = cmd["symbol"].asString();
                        for (const auto& s : strategies_)
                        {
                            auto ctx = contexts_[s.first];
                            s.second->terminate(ctx);
                        }
                    }
                    else if(msg_type == MsgType::AdjustCoFF)
                    {
                        auto symbol = cmd["symbol"].asString();
                        auto bcoef = cmd["bcoef"].asFloat();
                        auto mrcoef = cmd["mrcoef"].asFloat();

                        for (const auto& s : strategies_)
                        {
                            auto ctx = contexts_[s.first];
                            s.second->adjust_drift_coeff(symbol,bcoef,mrcoef);
                        }
                    }
                }               
            }

            auto events = reader_.read_data();
            for(const auto& current_event:events)
            {
                auto msg_type = current_event->etype;

                if (msg_type == MsgType::type::Quote)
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
                }
                else if (msg_type == MsgType::type::OrderStatus)
                {
                    auto order = (Order*)current_event->ptr;
                    if (strategies_.count(order->strategy_id) > 0)
                    {
                        strategies_[order->strategy_id]->on_order(contexts_[order->strategy_id], order);
                    }
                }
                else if (msg_type == MsgType::type::Trade)
                {
                    const Trade& trade = current_event->data<Trade>();
                    if (strategies_.count(trade.strategy_id) > 0)
                    {
                        auto ctx = contexts_[trade.strategy_id];
                        auto book = ctx->get_book_context();
                        book->update_pnl(trade);
                        //��¼�ɽ�ʱ��
                        auto qid = (trade.order_id  & oms::MM_QUOTE_ID_MASK) >> 30;
                        if (qid != 0)
                        {
                            //˫�߱��۵Ķ���
                            mm_quote *mmq{ nullptr };
                            ctx->oms_->get_mm_quote_by_qid(trade.parent_order_id, mmq);
                            if (mmq)
                            {
                                mmq->trade_time = trade.trade_time;
                            }
                        }
                        strategies_[trade.strategy_id]->on_trade(contexts_[trade.strategy_id], trade);
                    }
                }
                else if (msg_type == MsgType::type::MMQuoteStatus)
                {
                    auto mmq = (mm_quote*)current_event->ptr;
                    if (strategies_.count(mmq->strategy_id) > 0)
                    {
                        strategies_[mmq->strategy_id]->on_mm_quote(contexts_[mmq->strategy_id], mmq);
                    }
                }
                else if(msg_type == MsgType::type::SelfClosing)
                {
                    auto order = (Order*)current_event->ptr;
                    auto strategy_id = order->strategy_id;
                    if (strategies_.count(strategy_id) > 0)
                    {
                        strategies_[strategy_id]->on_error_selfclosing(contexts_[strategy_id], order);
                    }
                }
                else if(msg_type == MsgType::type::SelfClosingMM)
                {
                    auto mmq = (mm_quote*)current_event->ptr;
                    auto strategy_id = mmq->strategy_id;
                    if (strategies_.count(strategy_id) > 0)
                    {
                        strategies_[strategy_id]->on_error_mm_selfclosing(contexts_[strategy_id], mmq);
                    }
                }
                else if (msg_type == MsgType::type::Position)
                {
                    const Position& pos = current_event->data<Position>();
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
                else if (msg_type == MsgType::type::MDLogin)
                {
                    //need to subscribe again when md disconnect
                    for (const auto& s : strategies_)
                    {
                        auto instrument_list = s.second->subscribe_instruments();
                        auto ctx = contexts_[s.first];

                        ctx->subscribe(s.second->md_id, instrument_list);
                    }
                } 
                else if (msg_type == MsgType::type::TDLogin)
                {
                    //need to subscribe again when md disconnect
                    for (const auto& s : strategies_)
                    {
                        const LoginInfo& loginInfo = current_event->data<LoginInfo>();
                        s.second->syn_time(loginInfo);
                    }
                }
            }
        }
    }
    catch(const std::exception& ex)
    {
        //crash
        event e;
        e.source = thread_type::Strategy;
        e.etype = MsgType::Crash;
        e.gen_time = mm_time::now_in_nano();
        e.ptr = nullptr;
        writer_.writer->push(e, true);
    }
    
}