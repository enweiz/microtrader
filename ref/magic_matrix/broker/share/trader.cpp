//
// Created by Mingfan Luo on 2020-02-03.
//

#include <utility>
#include "trader.h"
#include "oms_contain.h"

#define SLEEP_TIME_WIN32 100
#define SLEEP_TIME_LINUX 100

using namespace magic_matrix::oms;
using namespace magic_matrix::common;

namespace magic_matrix
{
	namespace td
	{
		namespace broker
		{
			Trader::Trader(const std::string td_source_name, const int td_id, TDSourceType::type source_type)
			{
				this->td_source_name = td_source_name;
				this->td_source_id = td_id;
				this->source_type = source_type;
				this->td_state = BrokerState::DisConnected;				
				
			}

			Order* Trader::get_order_by_id(uint64_t oid)
			{
				Order *order = nullptr;
				auto strategy_id = (oid & oms::STRATEGY_ID_MASK) >> 24; 
				auto oms = oms_contain::get_instance()->get_oms(strategy_id);
				if(!oms)
				{
					//SPDLOG_ERROR("get oms failed");
					return nullptr;
				}
				oms->get_order_by_oid(oid,order);
				return order;
			}

			mm_quote* Trader::get_mm_quote_by_id(uint64_t qid)
			{
				mm_quote* quote = nullptr;
				auto strategy_id = (qid & oms::STRATEGY_ID_MASK) >> 24;
				auto oms = oms_contain::get_instance()->get_oms(strategy_id);
				if (!oms)
				{
					//SPDLOG_ERROR("get oms failed");
					return nullptr;
				}
				oms->get_mm_quote_by_qid(qid, quote);
				return quote;
			}
		}
	}

}