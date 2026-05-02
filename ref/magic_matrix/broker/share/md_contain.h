#pragma once

//
// Created by YangLei on 2020-02-06.
//

#ifndef MAGIC_MATRIX_MARKETDATA_CONTAIN_H
#define MAGIC_MATRIX_MARKETDATA_CONTAIN_H
#include "marketdata.h"
#include "ctp/marketdata_ctp.h"
#include "marketdata_bt.h"
#include "rootcfg.h"

#include <unordered_map>
#include <vector>
#include <spdlog/spdlog.h>

#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>    
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string.hpp>




namespace magic_matrix
{
	namespace md
	{
		namespace broker
		{
			class md_contain
			{
			public:
				static md_contain* get_instance()
				{
					static md_contain ins;
					return &ins;
				}
				
				std::unordered_map<int, MarketData*> *get_con()
				{
					return &mcon;
				}

				MarketData* get_md_source_ptr(int id)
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
						if (it.second->get_md_state() != BrokerState::Ready)
							return false;
					}
					return true;
				}

				bool load_mdinfo_from_config()
				{
					auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
					auto mdlist = root["broker"];
					if(mdlist.empty())
					{
						SPDLOG_ERROR("no md info found, please check your config!");
					}
					for(Json::Value::ArrayIndex i=0;i<mdlist.size();i++)
					{
						auto md = mdlist[i].asString();
						int mid = root[md].get("id",-1).asInt();
						std::string md_type = root[md]["type"].asString();
						MarketData*mptr = m_func_map[md_type](md, mid);
						mcon[mid] = mptr;
						SPDLOG_DEBUG("(md_name:{} md_id:{} md_type:{})",md,mid,md_type);
						bool replay = root[md].get("replay",false).asBool();

						//if not configured ,then connect to md,replay quote otherwise
						mptr->init(root[md]);
						if(!replay)
						{			
							mptr->connect();
						}
						else
						{
							mptr->QuoteReplay();
						}

					}

					return true;
				}
				
			private:
				md_contain() { init_func_map(); };
				virtual ~md_contain() {}

				void init_func_map()
				{
					m_func_map["CTP"] = ([](std::string name, int id)
					{
						MarketData* md = new MarketDataCTP(name, id);
						return md;
					});

					m_func_map["BT"] = ([](std::string name, int id)
					{
						MarketData* md = new backtest::MarketDataBT(name, id);
						return md;
					});
				}

				std::unordered_map<int, MarketData*> mcon;
				std::unordered_map<std::string, std::function<MarketData*(std::string name,int id)>> m_func_map;
			};
		}
	}
}

#endif
