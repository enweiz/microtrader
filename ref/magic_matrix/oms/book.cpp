#include "book.h"
#include "SQLite/instrument_contain.h"
#include <spdlog/spdlog.h>
#include <algorithm>

using namespace magic_matrix::oms;
using namespace magic_matrix::common;

void BookContext::add_to_book(const std::vector<std::string> instruments)
{
    for(const auto& s:instruments)
    {
        book_.push_back(s);
        auto instrument = instrument_contain::get_instance()->get_instrument((char*)s.data());
        if(instrument)
        {
            book_instruments_[s] = instrument;
        }
        else
        {
            SPDLOG_ERROR("cant find instrument {}",s);
        }
    }
}

void BookContext::update_pos(const Position& pos)
{
    positions_[pos.get_instrument_id()] = pos;
    SPDLOG_WARN("instrument {} pos update long pos {},short pos {},pnl {}",
    pos.get_instrument_id(),pos.tot_long_pos,pos.tot_short_pos,pos.position_pnl +pos.close_pnl);
}

void BookContext::update_pnl(const Trade& trade)
{
    auto instrument_id = trade.get_instrument_id();
    auto instrument = book_instruments_[instrument_id];
    if(instrument)
    {
        auto &pos = positions_[instrument_id];
        if (trade.oc == OrderOpenClose::Open)
        {
            if (trade.way == OrderWay::Buy)
            {
                double cost = pos.avg_buy_price*pos.tot_long_pos + trade.exec_price*trade.volume;
                pos.tot_long_pos += trade.volume;
                pos.avg_buy_price = cost / pos.tot_long_pos;
            }
            else
            {
                double cost = pos.avg_sell_price*pos.tot_short_pos + trade.exec_price*trade.volume;
                pos.tot_short_pos += trade.volume;
                pos.avg_sell_price = cost / pos.tot_short_pos;
            }

        }
        else//close
        {
            if (trade.way == OrderWay::Buy)
            {
                pos.tot_short_pos -= trade.volume;
                double new_close_pnl = (pos.avg_sell_price - trade.exec_price)*(trade.volume)*(instrument->contract_multiplier);
                pos.close_pnl += new_close_pnl;
                pos.long_close_pos_pnl += new_close_pnl;

            }
            else
            {
                pos.tot_long_pos -= trade.volume;
                double new_close_pnl = (trade.exec_price - pos.avg_buy_price)*(trade.volume)*(instrument->contract_multiplier);
                pos.close_pnl += new_close_pnl;
                pos.short_close_pos_pnl += new_close_pnl;

            }

            auto now = mm_time::now_in_nano();
            if (now > pos.update_time)
            {
                pos.update_time = now;
                if (trade.way == OrderWay::Buy)
                {
                    pos.tot_short_freeze -= trade.volume;
                    if (strcmp(instrument->exchange_id, "SHFE") == 0)
                    {
                        if (trade.oc == OrderOpenClose::CloseToday)
                            pos.td_short_freezing_qty -= trade.volume;
                        else
                            pos.yst_short_freezing_qty -= trade.volume;
                    }
                }
                else
                {
                    pos.tot_long_freeze -= trade.volume;
                    if (strcmp(instrument->exchange_id, "SHFE") == 0)
                    {
                        if (trade.oc == OrderOpenClose::CloseToday)
                            pos.td_long_freezing_qty -= trade.volume;
                        else
                            pos.yst_long_freezing_qty -= trade.volume;
                    }
                }
            }
        }
    }   
}

void BookContext::update_quote(const Quote& quote)
{
    latest_quotes_[quote.get_instrument_id()] = quote;
}

bool BookContext::in_book(const std::string& instrument)
{
    auto found = std::find(book_.begin(), book_.end(), instrument);
    return found != book_.end();
}


double BookContext::com_pnl(const std::string& instrument_id)
{
    auto instrument = book_instruments_[instrument_id];
    auto& pos = positions_[instrument_id];
    auto quote = latest_quotes_[instrument_id];
    if(instrument)
    {
        double long_pos_pnl = (quote.last_price -pos.avg_buy_price)*pos.tot_long_pos * instrument->contract_multiplier;
        double short_pos_pnl = (pos.avg_sell_price - quote.last_price)*pos.tot_short_pos * instrument->contract_multiplier;
        pos.position_pnl = long_pos_pnl + short_pos_pnl;
    } 
    return pos.position_pnl +pos.close_pnl;
}

double BookContext::com_pnl()
{
    double total_pnl = 0;
    for(const auto& ins:book_instruments_)
    {
        total_pnl += com_pnl(ins.first);
    }
    return total_pnl;
}