#ifndef MAGIC_MATRIX_TIMER_H
#define MAGIC_MATRIX_TIMER_H

#include <tbb/concurrent_hash_map.h>
#include <boost/asio.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace magic_matrix
{
	namespace common
	{
		enum class timer_type:int8_t
		{
			once = 0,
			repeat = 1
		};

		struct mm_timer_info
		{
			std::function<void()> func;
			timer_type model;
			int mills;
			std::shared_ptr<boost::asio::high_resolution_timer> hrt;
		};

		class mm_timer
		{
		public:
			mm_timer() { timer_index_.store(0); };
			~mm_timer() {
				if (io_service_thread_.joinable())
				{
					io_service_thread_.join();
				}
			};
			
			int setTimer(std::function<void()> func, timer_type mt, uint32_t interval_milli, int mills_delay);
			int setTimer(std::function<void()> func, timer_type mt, uint32_t interval_milli, boost::posix_time::ptime pt);
			void delTimer(int id) 
			{ 
				tasks_.erase(id);
			}

			void resetTimer() 
			{ 
				tasks_.clear();
				if (io_service_thread_.joinable())
				{
					io_service_thread_.join();
				}
				io.reset(); 
			}

		private:
			void start_timer();
			void run() { io.run(); }
			void process(const boost::system::error_code&, const std::shared_ptr<boost::asio::high_resolution_timer>&t, int index);

			std::atomic<int> timer_index_;
			boost::asio::io_service io;
			tbb::concurrent_hash_map<int, mm_timer_info> tasks_;
			std::thread io_service_thread_;
		};
	}
}

#endif
