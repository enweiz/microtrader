#ifndef RUN_FRAMEWORK_H
#define RUN_FRAMEWORK_H

#include <string>
#include "io_device.h"
#include "context/strategy.h"
#include "parameter.h"

namespace magic_matrix
{
	namespace run_framwork
	{

		class RunFrameWork
		{
		public:
			RunFrameWork(const std::string& cfg_path);
			~RunFrameWork() {};

			void Run();

		private:
			void pre_start();

			void start();

			void stop() {};

			std::string cfg_path_;

			void show_help();

			void send_cmd(const common::input_parameter& p);

			std::vector<strategy::Strategy_ptr> strategies_;

			socket::io_device_client_ptr client_;

		};
	}
}
#endif
