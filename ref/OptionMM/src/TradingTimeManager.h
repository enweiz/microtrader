/*************************************************************************
	> File Name: OptionMarketMakerSystem/TradingTimeManager.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn
	> Created Time: Sat 05 Jan 2019 04:50:05 PM CST
 ************************************************************************/
#include <iostream>
#include <sstream>
#include <locale>
#include <iomanip>
#include <chrono>

#include "date.h"
#include "datatypes.h"
#include "MessagingService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

using namespace std;

class TradingTimeManager : public cms::MessageListener
{
public:
	static TradingTimeManager& getInstance()
	{
		static TradingTimeManager instance;
		return instance;
	}

	std::chrono::system_clock::time_point getExchangeTime(ExchangeId exchangeId_)
	{
		switch (exchangeId_)
		{
		case CFFEX:
			return std::chrono::system_clock::now() + _offsetCFFEX;
		case DCE:
			return std::chrono::system_clock::now() + _offsetDCE;
		case CZCE:
			return std::chrono::system_clock::now() + _offsetCZCE;
		case SHFE:
			return std::chrono::system_clock::now() + _offsetSHFE;
		case INE:
			return std::chrono::system_clock::now() + _offsetINE;
		case SSE:
			return std::chrono::system_clock::now() + _offsetSSE;
		case SZSE:
			return std::chrono::system_clock::now() + _offsetSZSE;
		case GFEX:
			return std::chrono::system_clock::now() + _offsetGFEX;
		default:
			return std::chrono::system_clock::now();
		}
	}

	uint64_t getExchangeTimeNum(ExchangeId exchangeId_)
	{
		auto exchangeTime = getExchangeTime(exchangeId_) + 8h;
		auto dp = date::floor<date::days>(exchangeTime);
		auto ymd = date::year_month_day{ dp };
		auto time = date::make_time(chrono::duration_cast<chrono::milliseconds>(exchangeTime - dp));
		uint64_t timestr = (int(ymd.year()) * 100 + (unsigned int)(ymd.month())) * 100 + (unsigned int)(ymd.day());
		timestr = timestr * 1000000 + (time.hours().count() * 100 + time.minutes().count()) * 100 + time.seconds().count();
		return timestr;
	}

	bool setExchangeTimeOffset(ExchangeTimeOffsetRes const& res) {
		_offsetCFFEX = res.offsetCFFEX;
		_offsetDCE = res.offsetDCE;
		_offsetCZCE = res.offsetCZCE;
		_offsetSHFE = res.offsetSHFE;
		_offsetSSE = res.offsetSSE;
		_offsetSZSE = res.offsetSZSE;
		_offsetINE = res.offsetINE;
		return true;
	}

	bool setExchangeTimeOffset(ExchangeId exchangeId_, std::string const& timeString_, std::string const& format_)
	{
		std::tm t = {};
		std::istringstream ss(timeString_);
		ss.imbue(std::locale("zh_CN.utf-8"));
		ss >> std::get_time(&t, format_.c_str());
		if (ss.fail())
			return false;
		auto exchangeTime = std::chrono::system_clock::from_time_t(mktime(&t));
		switch (exchangeId_)
		{
		case CFFEX:
			_offsetCFFEX = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case DCE:
			_offsetDCE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case CZCE:
			_offsetCZCE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case SHFE:
			_offsetSHFE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case SSE:
			_offsetSSE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case SZSE:
			_offsetSZSE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case INE:
			_offsetINE = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		case GFEX:
			_offsetGFEX = std::chrono::duration_cast<std::chrono::seconds>(exchangeTime - std::chrono::system_clock::now());
			return true;
		default:
			return false;
		}
	}
private:
	TradingTimeManager();
	TradingTimeManager(TradingTimeManager const& TradingTimeManager) = default;
	TradingTimeManager& operator=(TradingTimeManager const&) = default;
	TradingTimeManager(TradingTimeManager&& TradingTimeManager) = default;
	TradingTimeManager& operator=(TradingTimeManager&&) = default;
	void setupMessageProcessor();
	void onMessage(cms::Message const* message_) override;
	void handleQueryAllExchangeTimesRequest(cms::MapMessage const* message_);

	std::chrono::seconds _offsetCFFEX;
	std::chrono::seconds _offsetDCE;
	std::chrono::seconds _offsetCZCE;
	std::chrono::seconds _offsetSHFE;
	std::chrono::seconds _offsetSSE;
	std::chrono::seconds _offsetSZSE;
	std::chrono::seconds _offsetINE;
	std::chrono::seconds _offsetGFEX;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;
	log4cplus::Logger _logger;
};
