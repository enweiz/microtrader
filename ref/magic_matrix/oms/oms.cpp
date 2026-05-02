//
// Created by Alvin on 2020-06-20.
//

#include "oms.h"
#include "share_memory_util.h"

#include <regex>

using namespace magic_matrix::common;

namespace magic_matrix
{
	namespace oms
	{
		oms::oms(const std::string& stra_name, int stra_id, const std::string& date,const std::string& strategy_dir):
		strategy_id_(stra_id),current_page_id_(0),mm_quote_current_page_id_(0)
		{
			boost::filesystem::path stra_path(strategy_dir);
			stra_path = stra_path / date;
			stra_path = stra_path / std::to_string(stra_id);
			oms_dir_ = stra_path;
			
			get_current_order_id();
			get_current_mm_quote_id();
		}

		//获取开始分配的id
		void oms::get_current_order_id()
		{
			uint32_t page_id = 0;
			std::regex re("\\d.order");
			std::smatch match;
			//如果文件路径不存在，说明还没有开始分配id号
			if (!boost::filesystem::exists(oms_dir_))
			{
				boost::filesystem::create_directories(oms_dir_);
			}
			else
			{
				//找到编号最大的文件
				int max_num = 0;
    
				boost::filesystem::directory_iterator endIter;
                for (boost::filesystem::directory_iterator iter(oms_dir_); iter != endIter; iter++) 
                {
                    if (boost::filesystem::is_regular_file(*iter)) 
                    {
						auto name = iter->path().leaf().string();

						if(std::regex_search(name, match, re))
						{
							auto page_num = atoi(match.str().c_str());
							if(page_num > max_num)
							{
								max_num = page_num;
							}
						}                    
                    }
                }
				current_page_id_  = max_num;
				page_id = max_num;
			}
			for (uint32_t id = 0; id <= page_id; id++)
			{
				load_page(id);
			}						
		}

		//获取开始分配的id
		void oms::get_current_mm_quote_id()
		{
			uint32_t page_id = 0;
			std::regex re("\\d.quote");
			std::smatch match;
			//如果文件路径不存在，说明还没有开始分配id号
			if (!boost::filesystem::exists(oms_dir_))
			{
				boost::filesystem::create_directories(oms_dir_);
			}
			else
			{
				//找到编号最大的文件
				int max_num = 0;
    
				boost::filesystem::directory_iterator endIter;
                for (boost::filesystem::directory_iterator iter(oms_dir_); iter != endIter; iter++) 
                {
                    if (boost::filesystem::is_regular_file(*iter)) 
                    {
						auto name = iter->path().leaf().string();

						if(std::regex_search(name, match, re))
						{
							auto page_num = atoi(match.str().c_str());
							if(page_num > max_num)
							{
								max_num = page_num;
							}
						}                    
                    }
                }
				mm_quote_current_page_id_ = max_num;
				page_id = max_num;
			}
			for (uint32_t id = 0; id <= page_id; id++)
			{
				load_mm_quote_page(id);
			}
		}

		/*
		**创建订单，并且分配订单号，订单创建失败返回false
		*/
		bool oms::create_order(Order* &order)
		{
			int64_t current_frame_id = current_page_.writer->sequence.m_sequence;
			if(current_frame_id >= current_page_.writer->ring_size - 1)
			{
				load_page(current_page_id_ + 1);
			}

			auto next_id = current_page_.writer->get_next(true);
			order = current_page_.writer->get_by_sequence(next_id);
			current_page_.writer->publish(next_id, true);

			auto next_order_id = (strategy_id_ << 24) | ((current_page_id_ << 14) & PAGE_ID_TRANC) | (next_id & FRAME_ID_TRANC);
			order-> order_id = next_order_id;
			
			return order != nullptr;
		}

		/*
		**创建订单，并且分配订单号，订单创建失败返回false
		*/
		bool oms::create_mm_quote(mm_quote* &quote)
		{
			int64_t current_frame_id = mm_quote_current_page_.writer->sequence.m_sequence;
			if (current_frame_id >= mm_quote_current_page_.writer->ring_size - 1)
			{
				load_mm_quote_page(mm_quote_current_page_id_ + 1);
				//current_frame_id = 0;
			}

			auto next_id = mm_quote_current_page_.writer->get_next(true);
			quote = mm_quote_current_page_.writer->get_by_sequence(next_id);
			mm_quote_current_page_.writer->publish(next_id, true);

			auto next_order_id = (1<<30) | (strategy_id_ << 24) | ((mm_quote_current_page_id_ << 14) & PAGE_ID_TRANC) | (next_id & FRAME_ID_TRANC);
			quote->quote_id = next_order_id;

			return quote != nullptr;
		}

		/*
		**根据订单号找到相应的order
		*/
		bool oms::get_order_by_oid(uint64_t order_id, Order* &order)
		{
			//for security
			order = nullptr;
			auto strategy = (order_id & STRATEGY_ID_MASK) >>24;
			assert(strategy == strategy_id_);
			
			auto page_id = (order_id & PAGE_ID_TRANC) >> 14;
			if(page_id < order_pages_.size())
			{
				auto frame_id = order_id & FRAME_ID_TRANC;
				auto current_page = order_pages_[page_id];
				order = current_page.writer->get_by_sequence(frame_id);
				
			}
			return order != nullptr;
		}

		/*
		**根据订单号找到相应的quote
		*/
		bool oms::get_mm_quote_by_qid(uint64_t quote_id,common::mm_quote* &quote)
		{
			quote = nullptr;
			auto strategy = (quote_id & STRATEGY_ID_MASK) >> 24;
			assert(strategy == strategy_id_);

			auto page_id = (quote_id & PAGE_ID_TRANC) >> 14;
			if (page_id < quote_pages_.size())
			{
				auto frame_id = quote_id & FRAME_ID_TRANC;
				auto current_page = quote_pages_[page_id];
				quote = current_page.writer->get_by_sequence(frame_id);

			}
			return quote != nullptr;
		}

		void oms::load_page(uint32_t page_id)
		{
			std::string filename = std::to_string(page_id) + ".order";
			auto order_path = oms_dir_ / filename ;

			uint64_t shm_size = sizeof(LockFreeRingBuffer<Order>) + (FRAME_ID_TRANC + 1) * sizeof(Order);
			current_page_.writer = (LockFreeRingBuffer<Order>*)share_memory_util::get_instance()->LoadPageBuffer(order_path.string(), shm_size, true, true);
			current_page_.item_num = (FRAME_ID_TRANC + 1);
			current_page_.rbtype = common::RingBufferType::Order;
			current_page_.writer->ring_size = (FRAME_ID_TRANC + 1);
			
			current_page_id_ = page_id;
			order_pages_.push_back(current_page_);
		}

		void oms::load_mm_quote_page(uint32_t page_id)
		{
			std::string filename = std::to_string(page_id) + ".quote";
			auto quote_path = oms_dir_ / filename ;

			uint64_t shm_size = sizeof(LockFreeRingBuffer<mm_quote>) + (FRAME_ID_TRANC + 1) * sizeof(mm_quote);
			mm_quote_current_page_.writer = (LockFreeRingBuffer<mm_quote>*)share_memory_util::get_instance()->LoadPageBuffer(quote_path.string(), shm_size, true, true);
			mm_quote_current_page_.item_num = (FRAME_ID_TRANC + 1);
			mm_quote_current_page_.rbtype = common::RingBufferType::Quote;
			mm_quote_current_page_.writer->ring_size = (FRAME_ID_TRANC + 1);

			mm_quote_current_page_id_ = page_id;
			quote_pages_.push_back(mm_quote_current_page_);
		}

	}
}