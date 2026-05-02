#ifndef STRATEG_FACTORY_H
#define STRATEG_FACTORY_H
#include "future_strategy/future_strategy.h"
#include "demo/demo_strategy.h"

namespace magic_matrix
{
	namespace strategy
	{
		class StrategyFactory
		{
		public:
			StrategyFactory() = delete;
			
			Strategy_ptr static create_strategy(const std::string& name, int id, const std::string& trading_date, const std::string& dir, uint32_t md, uint32_t td)
			{
				if(name == "future_strategy")
				{
					return std::make_shared<future_strategy>(name,id,trading_date,dir,md,td);
				}
				else
				{
					return std::make_shared<demo_strategy>(name, id, trading_date, dir, md, td);
				}
			}
		};
	}
}

#endif