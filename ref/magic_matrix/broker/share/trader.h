//
// Created by Mingfan Luo on 2020-02-03.
//

#ifndef MAGIC_MATRIX_TRADER_H
#define MAGIC_MATRIX_TRADER_H

#include "msg.h"
#include "oms.h"
#include "mm_log.h"

#include <array>
#include <vector>
#include <set>
#include <mutex>
#include <jsoncpp/json/json.h>

namespace magic_matrix
{
    namespace td
    {
        namespace broker
        {
			typedef std::unordered_map<std::string, common::Position> PositionMap;

            class Trader
            {
            public:
                explicit Trader(const std::string td_source_name, const int td_id, common::TDSourceType::type source_type);

				virtual ~Trader() = default;

				virtual bool init(const Json::Value& td_node) = 0;

				virtual bool connect() = 0;

				virtual bool logout() { return true; }

				virtual int join() { return 0; }
				
				virtual bool insert_order(const common::event &event) = 0;
				
				virtual bool cancel_order(const common::event &event) = 0;

				virtual bool insert_mm_quote(const common::event &event) = 0;
				
				virtual bool cancel_mm_quote(const common::event &event) = 0;

				virtual bool req_qry_instrument(std::string instru_db_file) = 0;

				virtual bool req_position() = 0;

				virtual bool req_account() = 0;

				virtual void on_start() {};

				const std::string & get_source_name() const
				{
					return td_source_name;
				}

				const int get_source_id() const
				{
					return td_source_id;
				}
				
				common::BrokerState::type get_td_state() 
				{ 
					return td_state; 
				}

				common::Order* get_order_by_id(uint64_t oid);

				common::mm_quote* get_mm_quote_by_id(uint64_t qid);

				template<class  T>
                void order_event(T* t,common::MsgType::type type)
                {
                    common::event e;
                    e.etype = type;
                    e.gen_time = common::mm_time::now_in_nano();
                    e.ptr = (void*)t;
                    td_writer_.writer->push(e,true);
                }

                void order_event(common::thread_type source,common::MsgType::type type)
                {
                    common::event e;
                    e.source = source;
                    e.etype = type;
                    e.gen_time = common::mm_time::now_in_nano();
                    e.ptr = nullptr;
                    td_writer_.writer->push(e,true);
                }

			
			protected:
				common::TDSourceType::type source_type;
				common::BrokerState::type td_state;
				std::string td_source_name;
				int td_source_id;//该id必须是所有td中唯一的

				PositionMap position_map_;
				common::RBwriter<common::event> td_writer_;
            };
        }
    }
}

#endif //MAGIC_MATRIX_TRADER_H
