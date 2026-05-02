#include "mm_timer.h"
#include<boost/bind.hpp>

using namespace magic_matrix::common;

void mm_timer::start_timer()
{
	if (false == io_service_thread_.joinable())
	{
		io_service_thread_ = std::thread(std::bind(&mm_timer::run, this));
	}
}

int mm_timer::setTimer(std::function<void()> func, timer_type mt, uint32_t interval_milli, int mills_delay)
{
	if (mills_delay < 0)
		return -1;

	tbb::concurrent_hash_map<int, mm_timer_info>::accessor wa;
	int index = ++timer_index_;
	mm_timer_info info;
	info.func = func;
	info.model = mt;
	info.mills = interval_milli;
	info.hrt = std::make_shared<boost::asio::high_resolution_timer>(io, std::chrono::milliseconds(mills_delay));
	tasks_.insert(wa, index);
	wa->second = info;
	info.hrt->async_wait(boost::bind(&mm_timer::process, this, boost::asio::placeholders::error, info.hrt, index));

	start_timer();
	return index;

}


int mm_timer::setTimer(std::function<void()> func, timer_type mt, uint32_t interval_milli, boost::posix_time::ptime pt)
{
	boost::posix_time::ptime now = boost::posix_time::microsec_clock::local_time();
	if (now > pt)
	{
		return -1;
	}

	auto dur = pt - now;
	int mills = dur.total_milliseconds();
	if (mills < 1)
	{
		return -1;
	}

	return setTimer(func,mt, interval_milli, mills);
}

void mm_timer::process(const boost::system::error_code&, const std::shared_ptr<boost::asio::high_resolution_timer>&t, int index)
{
	tbb::concurrent_hash_map<int, mm_timer_info>::const_accessor ra;
	bool res = tasks_.find(ra, index);
	if (false == res)
		return;

	ra->second.func();

	if (ra->second.model == timer_type::once)
	{
		return;
	}
	t->expires_from_now(std::chrono::milliseconds(ra->second.mills));
	t->async_wait(boost::bind(&mm_timer::process, this, boost::asio::placeholders::error, t, index));
}