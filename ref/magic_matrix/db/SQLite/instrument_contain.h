#pragma once
#ifndef MAGIC_MATRIX_INSTRUMENT_CONTAIN_H
#define MAGIC_MATRIX_INSTRUMENT_CONTAIN_H


#include "msg.h"
#include "database_factory.h"
#include "abstract_database.h"

#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>    
#include <boost/property_tree/ini_parser.hpp>  
#include <boost/lexical_cast.hpp>
#include <boost/date_time/gregorian/gregorian.hpp>
#include <tbb/concurrent_hash_map.h>

using namespace magic_matrix::common;
using namespace magic_matrix::db;

class instrument_contain
{
public:
	static instrument_contain *get_instance()
	{
		static instrument_contain ut;
		return &ut;
	}

	bool contain(char*ch)
	{
		tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare>::const_accessor ra;
		bool res = m_instru.find(ra, ch);
		if (res)
			return true;
		return false;
	}

	void set_instrument(char*ch, Instrument* instr)
	{
		tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare>::accessor wa;
		m_instru.insert(wa, ch);
		wa->second = instr;
	}

	Instrument* get_instrument(char* ch)
	{
		tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare>::const_accessor ra;
		bool res = m_instru.find(ra, ch);
		if (res)
			return ra->second;
		return nullptr;
	}

	std::list<Instrument*> get_option_instrument_by_instruClass(char* ch)
	{
		std::list<Instrument*> mlist;
		for (auto &it : m_instru)
		{
			auto tp = it.second->instrument_type;
			if (tp == InstrumentType::Option|| tp == InstrumentType::Call || tp == InstrumentType::Put)
			{
				if(strcmp(it.second->product_id, ch) == 0)
					mlist.push_back(it.second);
			}
		}
		return mlist;
	}

	std::list<Instrument*> get_future_instrument_by_instruClass(char* ch)
	{
		std::list<Instrument*> mlist;
		std::string key = "F_" + boost::to_upper_copy(std::string(ch));
		for (auto &it : m_instru)
		{
			auto tp = it.second->instrument_type;
			
			if (tp == InstrumentType::Future)
			{
				if (strcmp(it.second->product_id, key.data()) == 0)
					mlist.push_back(it.second);
			}
		}
		return mlist;
	}

	std::list<Instrument*> get_all_future_instrument()
	{
		std::list<Instrument*> mlist;
		for (auto &it : m_fut)
		{
			mlist.push_back(it.second);
		}
		return mlist;
	}

	std::list<Instrument*> get_all_option_instrument()
	{
		std::list<Instrument*> mlist;
		for (auto &it : m_opt)
		{
			mlist.push_back(it.second);
		}
		return mlist;
	}

	std::vector<Instrument> get_options_by_underlying(const std::string& underlying)
	{
		std::vector<Instrument> res;
		for(auto &op : m_opt)
		{
			if(std::string(op.second->underlying_id) == underlying)
			{
				res.push_back(*(op.second));
			}
		}
		return res;
	}


	bool load_instrument_from_sqlite(std::string filepath);

private:
	bool load_future(std::string filepath);
	bool load_option(std::string filepath);

	instrument_contain() { db = nullptr; }
	~instrument_contain()
	{
		for (auto &it : m_instru)
			delete it.second;
	}
	tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare> m_instru;
	tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare> m_opt;
	tbb::concurrent_hash_map<char *, Instrument*, BKDR_Hash_Compare> m_fut;
	abstract_database* db;
};




#endif
