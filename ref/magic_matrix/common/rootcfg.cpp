#include "rootcfg.h"
#include <spdlog/spdlog.h>

namespace magic_matrix
{
    namespace common
    {
        std::map<std::string, Json::Value> RootCfg::cfgs_;

      
		void RootCfg::RegisterCfg(const std::string& name, const Json::Value& value)
		{
            cfgs_[name] = value;
		}

		Json::Value& RootCfg::GetRootCfg(const std::string& name)
		{
			if (cfgs_.count(name) <= 0)
			{
				throw std::runtime_error(fmt::format("cfg named {} not registered!",name));
			}
            return cfgs_[name];
		}

	}
}

