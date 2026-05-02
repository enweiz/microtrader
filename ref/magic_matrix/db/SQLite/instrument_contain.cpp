#include "instrument_contain.h"
#include <spdlog/spdlog.h>
#include <boost/algorithm/string.hpp>


bool instrument_contain::load_instrument_from_sqlite(std::string dbFile)
{
	boost::filesystem::path p(dbFile);
	if (!boost::filesystem::exists(p))
	{
		SPDLOG_ERROR("instrument_contain::load_instrument_from_sqlite dbFile:{} not exist!", dbFile.c_str());
		printf("instrument_contain::load_instrument_from_sqlite dbFile:%s not exist!", dbFile.c_str());
		return false;
	}

	db = database_factory::create("sqlite", dbFile.c_str());
	if (!db || false == db->open_database())
	{
		SPDLOG_ERROR("load_instrument_from_sqlite::load_instrument_from_sqlite load {} fail!", dbFile.c_str());
		printf("load_instrument_from_sqlite::load_instrument_from_sqlite load:%s fail!", dbFile.c_str());
		return false;
	}

	auto date = boost::gregorian::day_clock::local_day();
	std::string strDate = boost::gregorian::to_iso_string(date);
	std::string cmd = "delete from Options where Options.ExpireDate < " + strDate;
	std::string cmd2 = "delete from Futures where Futures.ExpireDate < " + strDate;

	db->executeNonQuery(cmd.data());
	db->executeNonQuery(cmd2.data());
	printf("Load Instrument Info From sqlite\n");
	load_future(dbFile);
	load_option(dbFile);
	db->close_databse();
	printf("Load Instrument Info From sqlite:FIN\n");
	return true;
}

bool instrument_contain::load_option(std::string dbFile)
{
	std::string sCmd = "select * from Options";
	std::vector<boost::property_tree::ptree>* res = db->get_table(sCmd.c_str()); 
	if (res != nullptr)
	{
		for (auto& it : *res)
		{
			std::string Code = it.get("Code", "");
			std::string Exchange = it.get("Exchange", "");
			std::string UnderLying = it.get("Underlying", "");
			std::string ExpireDate = (it.get("ExpireDate", ""));
			int VolumeMultiple = it.get<int>("VolumeMultiple", 1);
			double PriceTick = boost::lexical_cast<double>(it.get("PriceTick", ""));
			double StrikePrice = boost::lexical_cast<double>(it.get("StrikePrice", ""));
			std::string CallPut = it.get("CallPut", "");
			std::string product_id = it.get("InstrumentClass", "");

			Instrument *instr = new Instrument;
			memset(instr, 0, sizeof(Instrument));

			strcpy_s(instr->instrument_id, Code.data());
			strcpy_s(instr->exchange_id, Exchange.data());
			strcpy_s(instr->underlying_id, UnderLying.data());
			strcpy_s(instr->product_id, product_id.data());
			instr->instrument_type = (CallPut =="C")? InstrumentType::Call: InstrumentType::Put;
			instr->currency_type = Currency::CNY;

			instr->contract_multiplier = VolumeMultiple;
			instr->price_tick = PriceTick;
			instr->strike_price = StrikePrice;

			strcpy_s(instr->expire_date, ExpireDate.data());
			int date = boost::lexical_cast<int>(ExpireDate);
			if (date >= 10101)
			{
				instr->delivery_year = date / 10000;
				instr->delivery_month = (date / 100) % 100;
				instr->delivery_day = date % 100;
			}

			//std::string key = std::string(instr->instrument_id) + "@" + std::string(instr->exchange_id);
			char* key = (instr->instrument_id);
			set_instrument((char*)key, instr);

			tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare>::accessor wa;
			m_opt.insert(wa, key);
			wa->second = instr;
		}	
		delete res;
		return true;
	}
	return false;

}

bool instrument_contain::load_future(std::string dbFile)
{
	std::string sCmd = "select * from Futures";
	std::vector<boost::property_tree::ptree>* res = db->get_table(sCmd.c_str());
	if (res != nullptr)
	{
		for (auto& it : *res)
		{
			std::string Code = it.get("Code", "");
			std::string Exchange = it.get("Exchange", "");
			std::string ProductID = it.get("ProductID", "");
			std::string ExpireDate = (it.get("ExpireDate", ""));
			std::string instruClass = it.get("InstrumentClass", "");
			int VolumeMultiple = it.get<int>("VolumeMultiple", 1);
			double PriceTick = boost::lexical_cast<double>(it.get("PriceTick", ""));

			Instrument *instr = new Instrument;
			memset(instr, 0, sizeof(Instrument));

			strcpy_s(instr->instrument_id, Code.data());
			strcpy_s(instr->exchange_id, Exchange.data());
			strcpy_s(instr->underlying_id, ProductID.data());
			strcpy_s(instr->product_id, instruClass.data());
			instr->instrument_type = InstrumentType::Future;
			instr->currency_type = Currency::CNY;
			instr->contract_multiplier = VolumeMultiple;
			instr->price_tick = PriceTick;

			strcpy_s(instr->expire_date, ExpireDate.data());
			
			int date = boost::lexical_cast<int>(ExpireDate);
			if (date >= 10101)
			{
				instr->delivery_year = date/10000;
				instr->delivery_month = (date/100)%100;
				instr->delivery_day = date%100;
			}

			//std::string key = std::string(instr->instrument_id) + "@" + std::string(instr->exchange_id);
			char* key = (instr->instrument_id);
			set_instrument((char*)key, instr);

			tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare>::accessor wa;
			m_fut.insert(wa, key);
			wa->second = instr;
		}
		delete res;
		return true;
	}
	return false;
}