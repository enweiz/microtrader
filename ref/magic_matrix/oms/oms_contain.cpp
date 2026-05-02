//
// Created by YangLei on 2020-01-23.
//

#include "oms_contain.h"

#include "oms_contain.h"
#include "../common/share_memory_util.h"

namespace magic_matrix
{
	namespace oms
	{

		oms* oms_contain::get_oms(std::string stra_name, int stra_num, std::string date, std::string strategy_dir)
		{
			if(omses_.count(stra_num) == 0)
			{
				oms* Oms = new oms(stra_name, stra_num, date, strategy_dir);
				omses_[stra_num] = Oms;
			}
			return omses_[stra_num];

		}

		oms* oms_contain::get_oms(int stra_num)
		{
			if(omses_.count(stra_num) >0)
			{
				return omses_[stra_num];
			}
			return nullptr;
		}
	}
}
