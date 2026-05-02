#pragma once

//
// Created by YangLei on 2020-02-06.
//

#ifndef MAGIC_MATRIX_TD_CONTAIN_H
#define MAGIC_MATRIX_TD_CONTAIN_H

#include "trader.h"
#include "mm_log.h"
#include "ctp/trader_ctp.h"
#include "trader_bt.h"

#include <vector>
#include <unordered_map>

#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>    
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string.hpp>


namespace magic_matrix
{
	namespace td
	{
		namespace broker
		{
			class td_contain
			{
			public:
				static td_contain* get_instance()
				{
					static td_contain ins;
					return &ins;
				}

				std::unordered_map<int, Trader*> *get_con()
				{
					return &mcon;
				}

				Trader* get_td_source_ptr(int id)
				{
					auto it = mcon.find(id);
					if (it == mcon.end())
						return nullptr;
					return it->second;
				}

				bool is_all_ready()
				{
					for (auto &it : mcon)
					{
						if (it.second->get_td_state() != BrokerState::Ready)
							return false;
					}
					return true;
				}

				bool load_tdinfo_from_config()
				{
					auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
					auto tdlist = root["broker"];
					if(tdlist.empty())
					{
						SPDLOG_ERROR("no td info found, please check your config!");
					}

					for(Json::Value::ArrayIndex i=0;i<tdlist.size();i++)
					{
						auto td = tdlist[i].asString();
						int tid = root[td].get("id",-1).asInt();
						std::string td_type = root[td]["type"].asString();
						Trader *mptr = m_func_map[td_type](td, tid);
						mcon[tid] = mptr;
						mptr->init(root[td]);
						mptr->connect();
					}
					return true;
				}

			private:
				td_contain() { init_func_map(); };
				virtual ~td_contain() {}

				void init_func_map()
				{
					m_func_map["CTP"] = ([](std::string name, int id)
					{
						Trader* td = new TraderCTP(name, id);
						return td;
					});

					m_func_map["BT"] = ([](std::string name, int id)
					{
						Trader* td = new backtest::TraderBT(name, id);
						return td;
					});

				}

				std::unordered_map<int, Trader*> mcon;
				std::unordered_map<std::string, std::function<Trader*(std::string name, int id)>> m_func_map;
			};		
		}
	}
}

#endif

