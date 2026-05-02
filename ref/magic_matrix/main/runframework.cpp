#include "runframework.h"
#include "config.h"
#include "mm_log.h"
#include "md_contain.h"
#include "td_contain.h"
#include "context/strategyfactory.h"
#include "monitor.h"
#include "context/runner.h"
#include "risk_control.h"

using namespace magic_matrix::common;
using namespace magic_matrix::md::broker;
using namespace magic_matrix::td::broker;
using namespace magic_matrix::strategy;
using namespace magic_matrix::risk;

magic_matrix::run_framwork::RunFrameWork::RunFrameWork(const std::string& cfg_path) :cfg_path_(cfg_path)
{
}

void magic_matrix::run_framwork::RunFrameWork::Run()
{
	pre_start();

	start();

	stop();
}

void magic_matrix::run_framwork::RunFrameWork::pre_start()
{
	//1. load config
	Config::LoadConfig(cfg_path_);

	//2. init log
	setup_log("system.log",true);


	//3  wait md and td ready
	int try_time = 0;
	while (1)
	{
		++try_time;
		SPDLOG_WARN("connecting md and td..., please wait patiently!");
		if (md_contain::get_instance()->is_all_ready() && td_contain::get_instance()->is_all_ready())
		{
			break;
		}

		if (try_time > 3)
		{
			SPDLOG_ERROR("td or md is not all ready,check it");	
			exit(0);
		}
		std::this_thread::sleep_for(std::chrono::seconds(3));
	}

	//4. business logic
	// request all instrument and store in sqlite
	auto [system_root, trading_day, mid, tid] = Config::GetBasicInfo();
	auto td_source = td_contain::get_instance()->get_td_source_ptr(tid);

	if (td_source)
	{
		auto db_file_path = system_root["cfg_path"]["db_path"].asString();
		//td_source->req_qry_instrument(db_file_path);
	}
	else
	{
		SPDLOG_CRITICAL("td instance not found!");
	}
}

void magic_matrix::run_framwork::RunFrameWork::start()
{
	auto [system_root,trading_day, mid, tid] = Config::GetBasicInfo();
	Runner runner;
	auto risk = std::make_shared<magic_matrix::risk_control::RiskControl>(tid);
	auto& watcher = monitor::create_monitor();
	//回测的时候策略和td在同一个线程
	if (mid != 0)
	{		
		//parse josn analysis the strategy
		auto strategy_list = system_root["strategy"];
		for (Json::Value::ArrayIndex si = 0; si < strategy_list.size(); si++)
		{
			auto name = strategy_list[si]["name"].asString();
			auto id = strategy_list[si].get("id", 1).asInt();
			auto dir = strategy_list[si]["dir"].asString();

			auto future = strategy_list[si]["instrument_ids"]["futures"];
			auto benchmark_instrument = future["benchmark"].asString();
			auto market_making_instrument = future["market_making"].asString();

			std::vector<std::string> mm_vec;
			boost::split(mm_vec,market_making_instrument, boost::is_any_of(" ,"));

			auto strategy = StrategyFactory::create_strategy(name, id, trading_day, dir, mid, tid);
			strategy->init_instrument(benchmark_instrument, mm_vec);
			runner.add_strategy(strategy);
			risk->Add_to_monitor(strategy);
			strategies_.push_back(strategy);
		}
		//run strategy and risk
		runner.run();
		risk->React();
		watcher->start_monitor();

		auto subsribe_port = system_root["ledger"].get("subscribe_port", 9000).asInt();
		auto push_port = system_root["ledger"].get("push_port", 9001).asInt();
		client_ = std::make_shared<socket::io_device_client>(true, "127.0.0.1", subsribe_port, push_port);
	}

	show_help();
	std::string cmd;
    while(1)
    {
        std::getline(std::cin, cmd, '\n');
        if (cmd.empty()) {
            continue;
        }
		else if (cmd == "?" || cmd == "help")
		{
			show_help();
		}
		else if (cmd == "s")
		{
			std::vector<std::string> instruments;
			std::ostringstream oss;
			int num{ 0 };
			for (size_t i = 0; i < strategies_.size(); i++)
			{
				auto sub_ins = strategies_[i]->subscribe_instruments();
				instruments.insert(instruments.end(),sub_ins.begin(),sub_ins.end());
				for (size_t j = 0; j < sub_ins.size(); j++)
				{
					oss << num++ << ":" << sub_ins[j];
					if (i != instruments.size() - 1)
					{
						oss << " ,";
					}
				}
			}
			std::cout << fmt::format("input instrument_id or input @ to stop all instruments\ntips: q for quit\n"
			"available instrument_id:\n({})", oss.str()) << std::endl;
			//pick instrument
			std::string input_id;
			while (std::getline(std::cin, input_id, '\n'))
			{
				try
				{
					if (input_id == "q")
					{
						std::cout << "quit" << std::endl;
						break;
					}
					if (input_id == "@")
					{
						input_parameter p;
						p.msg_type = MsgType::StopSendOrder;
						strcpy(p.symbol, input_id.data());
						send_cmd(p);
						break;
					}
					else
					{
						int id = boost::lexical_cast<int>(input_id);
						if (id < num)
						{
							auto symbol = instruments[id];
							input_parameter p;
							p.msg_type = MsgType::StopSendOrder;
							strcpy(p.symbol, symbol.data());
							send_cmd(p);
							break;
						}
						else
						{
							std::cout << "invalid choice,please choose again" << std::endl;
						}
					}
				}
				catch (...)
				{
					std::cout << "invalid input and quit" << std::endl;
				}
			}
				
		}
		else if (cmd == "close" or cmd =="c")
		{
			std::vector<std::string> instruments;
			std::ostringstream oss;
			int num{ 0 };
			for (size_t i = 0; i < strategies_.size(); i++)
			{
				auto sub_ins = strategies_[i]->subscribe_instruments();
				instruments.insert(instruments.end(),sub_ins.begin(),sub_ins.end());
				for (size_t j = 0; j < sub_ins.size(); j++)
				{
					oss << num++ << ":" << sub_ins[j];
					if (i != instruments.size() - 1)
					{
						oss << " ,";
					}
				}
			}
			std::cout << fmt::format("input instrument_id or input @ to close all instruments\ntips: q for quit\n"
			"available instrument_id:\n({})", oss.str()) << std::endl;
			//pick instrument
			std::string input_id;
			while (std::getline(std::cin, input_id, '\n'))
			{
				try
				{
					if (input_id == "q")
					{
						std::cout << "quit" << std::endl;
						break;
					}
					if (input_id == "@")
					{
						input_parameter p;
						p.msg_type = MsgType::CloseAllPos;
						strcpy(p.symbol, input_id.data());
						send_cmd(p);
						break;
					}
					else
					{
						int id = boost::lexical_cast<int>(input_id);
						if (id < num)
						{
							auto symbol = instruments[id];
							input_parameter p;
							p.msg_type = MsgType::ClosePos;
							strcpy(p.symbol, symbol.data());
							send_cmd(p);
							break;
						}
						else
						{
							std::cout << "invalid choice,please choose again" << std::endl;
						}
					}
				}
				catch (...)
				{
					std::cout << "invalid input and quit" << std::endl;
				}
			}
				
		}
		else if (cmd == "r")
		{
			std::cout << "recorve sending order!" << std::endl;
			input_parameter p;
			p.msg_type = MsgType::RecorveSendOrder;
			strcpy(p.symbol , "@");
			send_cmd(p);
		}
		else if (cmd == "a")
		{
			std::vector<std::string> instruments;
			std::ostringstream oss;
			int num{ 0 };
			for (size_t i = 0; i < strategies_.size(); i++)
			{
				instruments = strategies_[i]->subscribe_instruments();
				for (size_t i = 0; i < instruments.size(); i++)
				{
					oss << num++ << ":" << instruments[i];
					if (i != instruments.size() - 1)
					{
						oss << " ,";
					}
				}
			}
			std::cout << fmt::format("input instrument_id \ntips: q for quit\n"
			"available instrument_id:\n({})", oss.str()) << std::endl;
			//pick instrument
			std::string input_id;
			bool go{ false };
			while (std::getline(std::cin, input_id, '\n'))
			{
				if (go)
				{
					break;
				}
				input_parameter p;
				try
				{
					if (input_id == "q")
					{
						std::cout << "quit" << std::endl;
						break;
					}
					int id = boost::lexical_cast<int>(input_id);
					if (id < num)
					{
						auto symbol = instruments[id];
						p.msg_type = MsgType::AdjustSpd;
						strcpy(p.symbol, symbol.data());
					}
					else
					{
						std::cout << "invalid choice and choose again" << std::endl;
					}

					//input spd
					std::cout << "input spd(format:bidspd,askspd)\neg:5,4 (5 for bidsppd,4 for askspd,askspd and bidspd should sperate by \",\") \ntips:q for quit" << std::endl;
					std::string spd;
					while (std::getline(std::cin, spd, '\n'))
					{
						if (spd == "q")
						{
							go = true;
							std::cout << "quit" << std::endl;
							break;
						}
						std::vector<std::string>spds;
						boost::split(spds, spd, boost::is_any_of(" ,"));
						if (spds.size() != 2)
						{
							std::cout << "input error,please input again or q for quit " << std::endl;
							continue;
						}
						p.bid_spd = boost::lexical_cast<double>(spds[0]);
						p.ask_spd = boost::lexical_cast<double>(spds[1]);
						send_cmd(p);
						go = true;
						break;
					}

				}
				catch (...)
				{
					go = true;
					std::cout << "invalid input and quit" << std::endl;
				}
			}				
		}
		else if (cmd == "spdbase")
		{
			std::vector<std::string> instruments;
			std::ostringstream oss;
			int num{ 0 };
			for (size_t i = 0; i < strategies_.size(); i++)
			{
				instruments = strategies_[i]->subscribe_instruments();
				for (size_t i = 0; i < instruments.size(); i++)
				{
					oss << num++ << ":" << instruments[i];
					if (i != instruments.size() - 1)
					{
						oss << " ,";
					}
				}
			}
			std::cout << fmt::format("input instrument_id \ntips: q for quit\n"
			"available instrument_id:\n({})", oss.str()) << std::endl;
			//pick instrument
			std::string input_id;
			bool go{ false };
			while (std::getline(std::cin, input_id, '\n'))
			{
				if (go)
				{
					break;
				}
				input_parameter p;
				try
				{
					if (input_id == "q")
					{
						std::cout << "quit" << std::endl;
						break;
					}
					int id = boost::lexical_cast<int>(input_id);
					if (id < num)
					{
						auto symbol = instruments[id];
						p.msg_type = MsgType::AdjustBaseSpd;
						strcpy(p.symbol, symbol.data());
					}
					else
					{
						std::cout << "invalid choice and choose again" << std::endl;
					}

					//input spd
					std::cout << "input spd(format:bidspd,askspd)\neg:5,4 (5 for bidsppd,4 for askspd,askspd and bidspd should sperate by \",\") \ntips:q for quit" << std::endl;
					std::string base_spd;
					while (std::getline(std::cin, base_spd, '\n'))
					{
						if (base_spd == "q")
						{
							go = true;
							std::cout << "quit" << std::endl;
							break;
						}
						std::vector<std::string>spds;
						boost::split(spds, base_spd, boost::is_any_of(" ,"));
						if (spds.size() != 2)
						{
							std::cout << "input error,please input again or q for quit " << std::endl;
							continue;
						}
						p.bid_spd = boost::lexical_cast<double>(spds[0]);
						p.ask_spd = boost::lexical_cast<double>(spds[1]);
						send_cmd(p);
						go = true;
						break;
					}

				}
				catch (...)
				{
					go = true;
					std::cout << "invalid input and quit" << std::endl;
				}
			}				
		}
		else
		{
			std::cout << "unkown cmd" << std::endl;
		}
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void magic_matrix::run_framwork::RunFrameWork::show_help()
{
	std::cout << "/////////////////(htf magic_matrix)///////////////////////" << std::endl;
	std::cout << fmt::format("type help or ? to show help\n**** (s):stop send order\n**** (r):recorve send order\n**** (a):adjust spread\n") << std::endl;
	std::cout << "/////////////////////////////////////////////////////////" << std::endl;
}

void magic_matrix::run_framwork::RunFrameWork::send_cmd(const input_parameter& p)
{
	nlohmann::json data;
	data = p;
	client_->get_publiser()->publish(data.dump());
	printf("OK\n");
}
