#include <iostream>
#include <regex>
#include <map>
#include <termio.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <algorithm>
#include <boost/lexical_cast.hpp>

#include "jsonparser.h"
#include "config.h"
#include "product.h"
#include "parameter.h"
#include "io_device.h"

using namespace magic_matrix::common;
using namespace magic_matrix::commander;

void trim(std::string &s);

bool command_line_parse(std::string& cmd);

void show_usage();

std::string get_name_by_symbol(const std::string& symbol);

//cmd parse
Category product_parse(const std::string & name);

bool stop_cmd_parse(const std::vector<std::string>& cmd);

bool close_cmd_parse(const std::vector<std::string>& cmd);

bool recover_cmd_parse(const std::vector<std::string>& cmd);


//调整base
bool base_cmd_parse(const std::vector<std::string>& cmd);

//调整spd
bool spd_cmd_parse(const std::vector<std::string>& cmd);

bool adjust_trend(const std::vector<std::string>& cmd);

void send_cmd(const input_parameter& p);

std::map<std::string,product> products;

std::vector<std::string> product_name_list;

std::vector<std::string> symbol_name_list;

magic_matrix::socket::io_device_client_ptr client;

std::map<std::string,std::function<bool (const std::vector<std::string>& cmd)>> command_maps
{
   {"s",stop_cmd_parse},
   {"stop",stop_cmd_parse},
   {"c",close_cmd_parse},
   {"close",close_cmd_parse},
   {"r",recover_cmd_parse},
   {"restore",recover_cmd_parse},
   {"b",base_cmd_parse},
   {"base",base_cmd_parse},
   {"spd",spd_cmd_parse},
   {"t",adjust_trend},
   {"trend",adjust_trend}
};

int main()
{
    //1. load config
	auto res = jsonparser::parse("../../cfg/entry.json");
	if (!res.success)
	{
		SPDLOG_ERROR("json file parse failed, and the error msg is:{}", res.error_msg);
		exit(-1);
	}

	RootCfg::RegisterCfg(SYSTEM_CFG, res.root);

    //2. parse symbols
    auto [system_root,trading_day, mid, tid] = Config::GetBasicInfo();
    auto strategy_list = system_root["strategy"];
    for (Json::Value::ArrayIndex si = 0; si < strategy_list.size(); si++)
    {
        auto future = strategy_list[si]["instrument_ids"]["futures"];
        auto market_making_instrument = future["market_making"].asString();

        std::vector<std::string> mm_vec;
        boost::split(mm_vec,market_making_instrument, boost::is_any_of(" ,"));
        if(!mm_vec.empty())
        {
            symbol_name_list.insert(symbol_name_list.begin(),mm_vec.begin(),mm_vec.end());
            auto name = get_name_by_symbol(mm_vec[0]);
            if(!name.empty())
            {
                product_name_list.push_back(name);
                product p(name);
                p.set_market_making_symbols(mm_vec);
                products[name] = p;
            }
            else
            {
                std::cout << "parse symbol failed" <<std::endl;
                exit(-1);
            }
            
        }  
    }
    //3. create client
    auto subsribe_port = system_root["ledger"].get("subscribe_port", 9000).asInt();
	auto push_port     = system_root["ledger"].get("push_port", 9001).asInt();
	client = std::make_shared<magic_matrix::socket::io_device_client>(true, "127.0.0.1", subsribe_port, push_port);
    //4. show useage
    show_usage();
   
    std::string cmd_line;

    char* input,shell_prompt[1024];
    rl_bind_key('\t',rl_complete);

    while(1)
    {
        snprintf(shell_prompt,sizeof(shell_prompt),"%s:%s>>",getenv("USER"),"hft");

        input = readline(shell_prompt);

        if(!input)
        {
            break;
        }
        std::string cmd(input);
        if(command_line_parse(cmd))
        {
            add_history(input);
        }

        free(input);
    }

    return 0;
}

std::string get_name_by_symbol(const std::string& symbol)
{
    std::string product_name;
	std::regex re("[a-zA-z]+");
	std::smatch match;
	if (std::regex_search(symbol, match, re))
	{
		product_name = match.str();
	}
	return product_name;
}


void show_usage()
{
    std::cout << 
    "    command format (cmd + productname/symbol + parameter)\n\
    ***example: stop eg2013\n\
    ***available commands show below:\n\n\
    --stop(s)        stop sending order\n\
    --close(c)       close the position\n\
    --spd            adjust the spd\n\
    --base(b)        adjust the base\n\
    --restore(r)     restore the strategy to send order\n\
    --trend(t)       adjust trend\n\
    --exit           exit the process\n\
    --ls             show all symbol info\n";
}

void trim(std::string &s)
{
    if(!s.empty())
    {
        s.erase(0,s.find_first_not_of(" "));
        s.erase(s.find_last_not_of(" ") + 1);
    }
}

bool command_line_parse(std::string& cmd)
{
    bool success{true};
    trim(cmd);
    if(cmd =="?" or cmd == "help")
    {
        show_usage();
    }
    else if(cmd =="")
    {
        //do nothing
    }
    else if(cmd == "exit")
    {
        exit(0);
    }
    else if(cmd =="ls" or cmd =="ll")
    {
        for(const auto& p:products)
        {
            p.second.show();
        }
    }
    else
    {
        std::vector<std::string> cmd_line;
        boost::split(cmd_line,cmd, boost::is_any_of(" "),boost::token_compress_on);
        if(!cmd_line.empty())
        {
            auto command = cmd_line[0];      
            //trim(command);     
            if(command_maps.count(command) > 0)
            {
                auto func = command_maps[command];
                auto first = cmd_line.begin();
                cmd_line.erase(first);
                success = func(cmd_line);            
            }
            else
            {
                std::cout << "known cmd"<<std::endl;
                success = false;
            }      
        }
    }
    return success;   
}

Category product_parse(const std::string & name)
{
    //find from product_name_list
    if (name == "@" or name == "all")
    {
        return Category::All;
    }
    else if(auto found_product = std::find(product_name_list.begin(),product_name_list.end(),name); found_product!= product_name_list.end())
    {
        return Category::Product;
    }
    else if(auto found_symbol = std::find(symbol_name_list.begin(),symbol_name_list.end(),name); found_symbol!= symbol_name_list.end())
    {
        return Category::Symbol;
    }
    else
    {
        std::cout << "error: cant find " << name <<std::endl;
        return Category::UnKnown;
    }
}

bool stop_cmd_parse(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::StopSendOrder;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::All)
        {
            strcpy(p.symbol, name.data());
            send_cmd(p);
            success = true;
        }
        else if(cg == Category::Product)
        {
            auto symbols = products[name].get_symbols();
            for(const auto& s:symbols)
            {
                strcpy(p.symbol, s.data());
                send_cmd(p);
                success = true;
            }
        }
        else if(cg == Category::Symbol)
        {
            strcpy(p.symbol, name.data());
            send_cmd(p);
            success = true;
        }  
    }
    return success;
}

bool close_cmd_parse(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::ClosePos;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::All)
        {
            strcpy(p.symbol, name.data());
            p.msg_type = MsgType::CloseAllPos;
            send_cmd(p);
            success = true;
        }
        // else if(cg == Category::Product)
        // {
        //     auto symbols = products[name].get_symbols();
        //     for(const auto& s:symbols)
        //     {
        //         strcpy(p.symbol, s.data());
        //         send_cmd(p);
        //     }
        // }
        else if(cg == Category::Symbol)
        {
            if (cmd.size() == 2)
            {  
                try{
                    p.volume = boost::lexical_cast<double>(cmd[1]);
                    std::cout << "close "<< p.symbol << p.volume << " pos"<<std::endl;
                }
                catch(...)
                {
                    std::cout << "pos volume should be numbers" << std::endl;
                    return false;
                }
            }
            strcpy(p.symbol, name.data());
            send_cmd(p);
            success = true;
        }
    }
    return success;
}

bool recover_cmd_parse(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::RecorveSendOrder;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::All)
        {
            strcpy(p.symbol, name.data());
            send_cmd(p);
            success = true;
        }
        else if(cg == Category::Product)
        {
            auto symbols = products[name].get_symbols();
            for(const auto& s:symbols)
            {
                strcpy(p.symbol, s.data());
                send_cmd(p);
                success = true;
            }
        }
        else if(cg == Category::Symbol)
        {
            strcpy(p.symbol, name.data());
            send_cmd(p);
            success = true;
        }  
    }
    else
    {
        std::cout << "error! input @ (all) or specific symbol" << std::endl;
    }
    
    return success;
}

bool base_cmd_parse(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::AdjustBaseSpd;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::Symbol)
        {
            if(cmd.size() > 1)
            {
                std::vector<std::string>spds;
                boost::split(spds, cmd[1], boost::is_any_of(" ,"));
                if (spds.size() == 2)
                {  
                    try{
                        p.bid_spd = boost::lexical_cast<double>(spds[0]);
                        p.ask_spd = boost::lexical_cast<double>(spds[1]);
                        strcpy(p.symbol, name.data());
                        send_cmd(p);
                        success = true;
                        //save the history spd
                        auto& product = products[get_name_by_symbol(name)];
                        base_parameter base;
                        base.bid_base = p.bid_spd;
                        base.ask_base = p.ask_spd;
                        product.save_base_parameter(name,base);             
                    }
                    catch(...)
                    {
					    std::cout << "base should be numbers" << std::endl;
				    }
                }
                else
                {
                    std::cout << "base should be seperated by ',' example base eg2103 3,4 (3 for bid, 4 for ask)" << std::endl;
                }    
            }
                   
        }   
    }
    return success;
}


bool spd_cmd_parse(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::AdjustSpd;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::Symbol)
        {
            if(cmd.size() > 1)
            {
                std::vector<std::string>spds;
                boost::split(spds, cmd[1], boost::is_any_of(" ,"));
                if (spds.size() == 2)
                {  
                    try{
                        p.bid_spd = boost::lexical_cast<double>(spds[0]);
                        p.ask_spd = boost::lexical_cast<double>(spds[1]);
                        strcpy(p.symbol, name.data());
                        send_cmd(p);
                        success = true;
                        //save the history spd
                        auto& product = products[get_name_by_symbol(name)];
                        spd_parameter spd;
                        spd.bid_spd = p.bid_spd;
                        spd.ask_spd = p.ask_spd;
                        product.save_spd_parameter(name,spd);             
                    }
                    catch(...)
                    {
					    std::cout << "spd should be numbers" << std::endl;
				    }
                }
                else
                {
                    std::cout << "spd should be seperated by ',' example spd eg2103 3,4 (3 for bid, 4 for ask)" << std::endl;
                }    
            }
                   
        }   
    }
    return success;
}

bool adjust_trend(const std::vector<std::string>& cmd)
{
    bool success {false};
    input_parameter p;
    p.msg_type = MsgType::AdjustCoFF;
    if(!cmd.empty())
    {
        auto name = cmd[0];
        Category cg = product_parse(name);
        if(cg == Category::Symbol)
        {
            //strcpy(p.symbol, name.data());
            if(cmd.size() > 1)
            { 
                std::vector<std::string>coefs;
                boost::split(coefs, cmd[1], boost::is_any_of(" ,"));
                if (coefs.size() == 2)
                {  
                    try{
                        p.bcoef = boost::lexical_cast<double>(coefs[0]);
                        p.mrcoef = boost::lexical_cast<double>(coefs[1]);
                        strcpy(p.symbol, name.data());
                        send_cmd(p);
                        success = true;
                    }
                    catch(...)
                    {
                        std::cout << "trend coefs must be numbers" << std::endl;
                    }
                }
                else
                {
                    std::cout << "coefs should be seperated by ',' example trend eg2103 0.5,0.6 (0.5 for drift, 0.6 for mr)" << std::endl;
                }       
           }   
        }
                   
    }   
    return success;
}

void send_cmd(const input_parameter& p)
{
	nlohmann::json data;
	data = p;
	client->get_publiser()->publish(data.dump());
	std::cout << "OK"<<std::endl;
}
