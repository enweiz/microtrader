//
// Created Mingfan Luo 2020-02-03
//

#include "marketdata.h"

using namespace magic_matrix::common;

namespace magic_matrix
{
    namespace md
    {
        namespace broker
        {
            MarketData::MarketData(const std::string md_source, const int md_id, MDSourceType::type source_type)
            {
				this->m_source_name = md_source;
				this->m_source_id = md_id;
				this->m_source_type = source_type;
				this->m_md_state = BrokerState::DisConnected;
				quote_writer.writer = nullptr;
				quote_writer.item_num = 0;
            }
        }
    }
}
