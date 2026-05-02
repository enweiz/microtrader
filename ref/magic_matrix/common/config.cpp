#include "config.h"
#include "rootcfg.h"
#include "SQLite/instrument_contain.h"
#include "md_contain.h"
#include "td_contain.h"
#include "jsonparser.h"

using namespace magic_matrix::common;
using namespace magic_matrix::td::broker;
using namespace magic_matrix::md::broker;


std::map<std::string, FutureParameter> magic_matrix::common::Config::future_parameters_;

void Config::LoadConfig(const std::string& cfg_path)
{

    load_system_cfg(cfg_path);

    load_future_cfg();

    load_db();

	check_cfg();

    md_contain::get_instance()->load_mdinfo_from_config();

	td_contain::get_instance()->load_tdinfo_from_config();
}

void Config::load_system_cfg(const std::string& cfg_path)
{
	auto res = jsonparser::parse(cfg_path);
	if (!res.success)
	{
		SPDLOG_ERROR("json file parse failed, and the error msg is:{}", res.error_msg);
		exit(-1);
	}

	RootCfg::RegisterCfg(SYSTEM_CFG, res.root);
}


std::tuple<Json::Value,std::string, int, int > Config::GetBasicInfo()
{
	//parse md,td
	auto system_root = RootCfg::GetRootCfg(SYSTEM_CFG);
	int mid = -1, tid = -1;
	auto mdlist = system_root["broker"];
	if (mdlist.empty())
	{
		SPDLOG_ERROR("no md info found, please check your config!");
		exit(-1);
	}
	for (Json::Value::ArrayIndex i = 0; i < mdlist.size(); i++)
	{
		auto md = mdlist[i].asString();
		mid = system_root[md].get("id", -1).asInt();
		tid = mid;
	}

	auto today = boost::gregorian::day_clock::local_day();
	std::string trading_day = boost::gregorian::to_iso_string(today);
	return std::tuple<Json::Value,std::string,int,int>(system_root,trading_day,mid,tid);
}

void Config::load_future_cfg()
{
    //get the future_cfg path
    auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
    std::string future_cfg_path = root["cfg_path"]["future_cfg_path"].asString();

    boost::filesystem::path cfg_path(future_cfg_path);
	if (!boost::filesystem::exists(cfg_path))
	{
        SPDLOG_ERROR("cfg path {} not exsist!", future_cfg_path);
        exit(-1);
	}

    //parse the cfg
    auto cfg = jsonparser::parse(future_cfg_path);
	//DCE
	std::vector<std::string> exchanges{DCE,ZCE,SHFE};
	for (const auto& ex : exchanges)
	{
		//get the product
		auto product = cfg.root["market_making_product"][ex].asString();
		std::vector<std::string> product_vec;
		boost::split(product_vec,product, boost::is_any_of(" ,"));
		for (const auto& p : product_vec)
		{
			auto instrument_nodes = cfg.root[ex][p];
			for (Json::Value::ArrayIndex index = 0; index < instrument_nodes.size(); index++)
			{
				auto instrument_node = instrument_nodes[index];
				FutureParameter fp;
				auto symbol = instrument_node.get("symbol", "").asString();
				fp.net_position_limit = instrument_node.get("net_position_limit", 0).asInt();
				fp.required_time = instrument_node.get("requried_time", 0).asInt();
				fp.required_qty = instrument_node.get("required_qty", 0).asInt();
				fp.hedged_position_hold = instrument_node.get("hedged_position_hold", 0).asInt();
				fp.required_spread = instrument_node.get("requried_spread", 0).asInt();
				fp.close_to_expiration = instrument_node.get("close_to_expiration", 0).asInt();
				fp.pnl_limit = instrument_node.get("pnl_limit", -2000).asInt();
				future_parameters_[symbol] = fp;
			}
			
		}		
	}
	
}

void Config::load_db()
{
	auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
	auto db_file_path = root["cfg_path"]["db_path"].asString();

	boost::filesystem::path cfg_path(db_file_path);
	if (!boost::filesystem::exists(cfg_path))
	{
		SPDLOG_ERROR("cfg path {} not exsist!", db_file_path);
		exit(-1);
	}
	instrument_contain::get_instance()->load_instrument_from_sqlite(db_file_path);
}

void magic_matrix::common::Config::check_cfg()
{
	//ȡ���в��Ե�instrument
	std::vector<std::string> strategy_instruments;
	auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
	auto strategy_list = root["strategy"];
	for (Json::Value::ArrayIndex si = 0; si < strategy_list.size(); si++)
	{
		auto name = strategy_list[si]["name"].asString();
		auto id = strategy_list[si].get("id", 1).asInt();
		auto dir = strategy_list[si]["dir"].asString();

		auto future = strategy_list[si]["instrument_ids"]["futures"];
		auto benchmark_instrument = future["benchmark"].asString();
		auto market_making_instrument = future["market_making"].asString();

		std::vector<std::string> mm_vec;
		boost::split(mm_vec, market_making_instrument, boost::is_any_of(" ,"));
		strategy_instruments.insert(strategy_instruments.end(), mm_vec.begin(),mm_vec.end());
	}

	//ȡ������future_json��������к�Լ
	std::vector<std::string> future_instruments;
	for (const auto& [symbol, p] : future_parameters_)
	{
		future_instruments.push_back(symbol);
	}

	//�˶�
	for (const auto& si : strategy_instruments)
	{
		//1.db�����Ƿ����
		if (!instrument_contain::get_instance()->get_instrument((char*)si.c_str()))
		{
			std::cout << fmt::format("instrument {} can't find in instrumentdb", si) << std::endl;
			exit(-1);
		}

		
		if (auto found = std::find(future_instruments.begin(), future_instruments.end(), si); found == future_instruments.end())
		{
			std::cout << fmt::format("instrument {} can't find in future.json file", si) << std::endl;
			exit(-1);
		}
	}
}


