//
// Created by Mingfan Luo 2020-02-03.Change by YangLei 2020-02-07
//

#ifndef MAGIC_MATRIX_LOG_H
#define MAGIC_MATRIX_LOG_H

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/daily_file_sink.h>
#include <spdlog/async.h>
#include <boost/filesystem.hpp>

#include "rootcfg.h"
#include "common.h"

#define DEFAULT_LOG_LEVEL_NAME "info"
#define DEFAULT_LOG_PATTERN "[%m/%d %T.%F] [%^%=8l%$] [%6P/%-6t] [%@#%!] %v"

namespace magic_matrix {

    namespace common {

		enum class category:int8_t
		{
			SYSTEM,
			MD,
			TD,
			STRATEGY,
			BACKTEST,
		};

		inline std::string get_category(const category& c)
		{
			switch(c)
			{
				case category::SYSTEM:
					return "system";
				case category::MD:
					return "md";
				case category::TD:
					return "td";
				case category::STRATEGY:
					return "strategy";
				case category::BACKTEST:
					return "backtest";
				default:
					return "system";
			}
		}

		inline spdlog::level::level_enum get_env_log_level(const std::string& str)
		{
			return spdlog::level::from_str(str);
		}

		inline std::shared_ptr<spdlog::logger> get_main_logger()
		{
			return spdlog::default_logger();
		}

        
		//以这种方式调用的log都认为是system的日志
        inline void setup_log(const std::string filename,bool console = false)
		{
			if (spdlog::default_logger()->name().empty())
			{
				auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
				std::string log_dir = root["spdlog"].get("log_dir", ".").asString();

				auto log_lv = root["spdlog"].get("log_level","off").asString();

				if(log_lv.empty())
				{
					log_lv = DEFAULT_LOG_LEVEL_NAME;
				}
				
				//spdlog 不会自动创建文件夹
				boost::filesystem::path log_path(log_dir);
				log_path = log_path / get_category(category::SYSTEM);
				if(!boost::filesystem::exists(log_path))
				{
					boost::filesystem::create_directories(log_path);
				}
				
				log_path = log_path / filename;
				log_dir = log_path.string();
				if(!endswith(filename,".log"))
				{
					log_dir = log_path.string() + ".log";
				}
				//创建异步logger
				auto logger = spdlog::create_async_nb<spdlog::sinks::daily_file_sink_mt>
					("async_file_logger", log_dir, 0, 0);
				
				if (console)
				{
					auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
					logger->sinks().push_back(console_sink);  //添加控制台的sinks至logger
				}
				
				logger->set_pattern(DEFAULT_LOG_PATTERN);
				spdlog::level::level_enum env_log_level = get_env_log_level(log_lv);
				logger->set_level(env_log_level);
				spdlog::set_default_logger(logger);
				//warn级别的日志立刻打印
				spdlog::flush_on(spdlog::level::info);
				//设定刷新间隔为2s
				spdlog::flush_every(std::chrono::seconds(2));
			}
			else
			{
				SPDLOG_WARN("Setup log for {} more than once", filename);
			}
		}

        inline std::shared_ptr<spdlog::logger> create_logger(const std::string &name,const category &c = category::SYSTEM,bool console = false,const std::string log_lv = DEFAULT_LOG_LEVEL_NAME)
		{
			auto root = RootCfg::GetRootCfg(SYSTEM_CFG);
			std::string log_dir = root["spdlog"].get("log_dir",".").asString();
            
			//spdlog 不会自动创建文件夹
			boost::filesystem::path log_path(log_dir);
			log_path = log_path / get_category(c);
			if(!boost::filesystem::exists(log_path))
			{
				boost::filesystem::create_directories(log_path);
			}
            
			log_path = log_path / name;
			log_dir = log_path.string();
			if(!endswith(name,".log"))
			{
				log_dir = log_path.string() + ".log";
			}

			//创建异步logger
			auto logger = spdlog::create_async_nb<spdlog::sinks::daily_file_sink_mt>
				(name, log_dir, 0, 0);
			
			if (console)
			{
				auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
				logger->sinks().push_back(console_sink);  //添加控制台的sinks至logger
			}
			logger->set_pattern(DEFAULT_LOG_PATTERN);
			spdlog::level::level_enum env_log_level = get_env_log_level(log_lv);
			logger->set_level(env_log_level);
			return logger;

        }
    }
}

#endif //MAGIC_MATRIX_LOG_H
