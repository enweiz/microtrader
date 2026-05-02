//
// Created by Mingfan Luo on 2020-02-03.
//

#ifndef MAGIC_MATRIX_MARKETDATA_H
#define MAGIC_MATRIX_MARKETDATA_H

#include "msg.h"
#include "memory_allocator.h"

#include <jsoncpp/json/json.h>

using namespace magic_matrix::common;

namespace magic_matrix
{
    namespace md
    {
        namespace broker
        {
            class MarketData
            {
            public:
                explicit MarketData(const std::string md_source_name, const int md_id,MDSourceType::type source_type);

                virtual ~MarketData() = default;

				virtual void on_start() {};

				virtual bool init(const Json::Value& md_node) = 0;

				virtual bool logout() { return true; }

				virtual int join() { return 0; }

				virtual bool connect() { return true; }

                virtual bool subscribe(const std::vector<common::Instrument> &instruments) { return true; };

                virtual bool unsubscribe(const std::vector<common::Instrument> &instruments) { return true; };

				virtual bool subscribe(const std::vector<std::string> &instrument_ids) { return true; };

				virtual bool unsubscribe(const std::vector<std::string> &instrument_ids) { return true; };

				virtual bool subscribe_future_by_underlying(const std::string &underlying) { return true; };

				virtual bool subscribe_option_by_underlying(const std::string &underlying) { return true; };

				virtual void QuoteReplay() {};

				BrokerState::type get_md_state() { return m_md_state; }

				void set_md_state(BrokerState::type ms) { m_md_state = ms; }

				const int get_source_id() const
				{
					return m_source_id;
				}

				const std::string & get_source_name() const
				{
					return m_source_name;
				}

			protected:
				std::string m_source_name;
				int m_source_id;
				RBwriter<event> quote_writer;
				QuoteAllocator quote_allocator;
				MDSourceType::type m_source_type;
				BrokerState::type m_md_state;
            };
        }
    }
}

#endif //MAGIC_MATRIX_MARKETDATA_H
