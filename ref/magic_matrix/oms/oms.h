//
// Created by Alvin on 2020-06-20.
//
#ifndef OMS_H
#define OMS_H
#include <vector>
#include <mutex>
#include <boost/filesystem.hpp>

#include "common.h"
#include "msg.h"


namespace magic_matrix
{
	namespace oms
	{
		constexpr uint32_t MM_QUOTE_ID_MASK = 0x40000000;    //最高位 01 （表示双边报价的号，00代表order的号2bit）
		constexpr uint32_t STRATEGY_ID_MASK = 0x3F000000;    //策略号掩码(高6bit)
		constexpr uint32_t PAGE_ID_TRANC    = 0x00FFC000;    //页号(10bit)
    	constexpr uint32_t FRAME_ID_TRANC   = 0x00003FFF;    //帧号(14bit 1024*16)
		
		
		typedef common::RBwriter<common::Order> order_page;
		typedef common::RBwriter<common::mm_quote> quote_page;

		class oms
		{
		public:
			oms(const std::string& stra_name, int stra_id, const std::string& date,const std::string& strategy_dir);

			~oms() = default;

			bool get_order_by_oid(uint64_t order_id, common::Order* &order);

			bool get_mm_quote_by_qid(uint64_t quote_id,common::mm_quote* &quote);

			bool create_order(common::Order* &order);

			bool create_mm_quote(common::mm_quote* &quote);

		private:
			void load_page(uint32_t page_id);

			void load_mm_quote_page(uint32_t page_id);

			void get_current_order_id();

			void get_current_mm_quote_id();

			uint32_t strategy_id_;

			uint32_t current_page_id_;
			uint32_t mm_quote_current_page_id_;

			std::vector<order_page> order_pages_;
			std::vector<quote_page> quote_pages_;

			order_page current_page_;
			quote_page mm_quote_current_page_;

			boost::filesystem::path oms_dir_;
		};
	}
}

#endif
