#include "product.h"
#include <iostream>

using namespace magic_matrix::commander;

void product::set_market_making_symbols(const std::vector<std::string> symbols)
{
    makert_making_symbols = symbols;
    for(const auto& s:symbols)
    {
        history_parameter hp;
        histories[s] = hp;
    }
}


void product::show() const
{
    std::cout << product_name << ":{ ";
    for(size_t index = 0; index < makert_making_symbols.size();index++)
    {
       auto symbol = makert_making_symbols[index];
       const auto& hp = histories.at(symbol);
       std::cout << symbol << "[bid_base(spd):"<<hp.base.bid_base <<"("<<hp.spd.bid_spd<<")" 
                 <<", ask_base(spd):"<<hp.base.ask_base <<"("<<hp.spd.ask_spd<<")" <<"] ";
       if(index < makert_making_symbols.size() -1)
       {
           std::cout << " | ";
       }
    }
    std::cout << "}"<<std::endl;
}
