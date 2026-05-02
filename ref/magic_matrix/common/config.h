#ifndef MAGIC_MATRIX_CONFIG_H
#define MAGIC_MATRIX_CONFIG_H
#include <string>
#include <map>
#include <jsoncpp/json/json.h>
#include <boost/algorithm/string.hpp>
#include "mm_log.h"

namespace magic_matrix
{
    namespace common
    {
        const static std::string ZCE  = "ZCE";
        const static std::string DCE  = "DCE";
        const static std::string SHFE = "SHFE";

        struct FutureParameter
        {
            int32_t required_time;
            int32_t required_spread;
            int32_t required_qty;
            int32_t hedged_position_hold;
            int32_t close_to_expiration;
            int32_t net_position_limit;
            double pnl_limit;
        };

        class Config
        {
        public:
            static void LoadConfig(const std::string& cfg_path);

            //root_cfg,trading_day , mid , tid
            static std::tuple<Json::Value,std::string, int, int > GetBasicInfo();

            inline static FutureParameter get_future_parameter(const std::string& symbol)
            {
                if (future_parameters_.count(symbol) <= 0)
                {
                    SPDLOG_ERROR("cant find symbol {} in parameter", symbol);
                    exit(-1);
                }
                return future_parameters_[symbol];
            }

        private:
            static void load_system_cfg(const std::string& cfg_path);

            static void load_future_cfg();

            static void load_db();

            static void check_cfg();

            static std::map<std::string, FutureParameter> future_parameters_;

        };
    }
}



#endif