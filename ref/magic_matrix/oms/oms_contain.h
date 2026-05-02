//
// Created by YangLei on 2020-01-23.
//

#pragma once
#ifndef OMS_CONTAIN_H
#define OMS_CONTAIN_H

#include <unordered_map>
#include <unordered_set>
#include "oms.h"
#include "common.h"
#include "msg.h"

namespace magic_matrix
{
	namespace oms
	{
		class oms_contain
		{
		public:
			inline static oms_contain* get_instance()
			{
				static oms_contain util;
				return &util;
			}

			oms* get_oms(std::string stra_name, int stra_num, std::string date, std::string strategy_dir);
			oms* get_oms(int stra_num);
		private:
			oms_contain() {}
			~oms_contain() {}

			std::unordered_map<int,oms*> omses_;
		};
	}
}

#endif
