#include "TimeService.h"
#include "functions.h"
#include "TradingTimeManager.h"

#include <configuru.hpp>

using namespace std;
using namespace chrono;
using namespace date;

TimeService::TimeService()
{
	_logger = log4cplus::Logger::getInstance(stringToTString("TimeService"));
}

inline tm TimeService::getLocalTime(system_clock::time_point timepoint_)
{
	auto time = system_clock::to_time_t(timepoint_);
	tm ret;
	localtime_r(&time, &ret);
	return ret;
}

inline int TimeService::expiryDateToIntDate(system_clock::time_point timepoint_)
{
	auto time = system_clock::to_time_t(timepoint_);
	tm ret;
	localtime_r(&time, &ret);
	return ((ret.tm_year + 1900) * 100 + ret.tm_mon + 1) * 100 + ret.tm_mday;
}

void TimeService::initialize(system_clock::time_point nowTime_, string nonTradingDaysFilePath_)
{
	_remainDaysMap.clear();
	_nonTradingDays.clear();
	_nonTradingDaysFilePath = nonTradingDaysFilePath_;
	try
	{
		auto config = configuru::parse_file(_nonTradingDaysFilePath, configuru::JSON);
		_holidayWeight = config["weight"].as_double();
		LOG4CPLUS_INFO(_logger, "holidayWeight=" << _holidayWeight);
		for (auto holiday : config["holidays"].as_array())
		{
			auto nonTradingDay = intDateToExpiryDate(holiday.as_integer<int>());
			_nonTradingDays.insert(nonTradingDay);
			LOG4CPLUS_INFO(_logger, "holiday:" << nonTradingDay);
		}
	}
	catch (...)
	{
		cout << "Holiday parse error!" << endl;
		LOG4CPLUS_ERROR(_logger, "Holiday parse error!");
		throw InternalErrorCode::TIME_INIT_FAILURE;
	}

	typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;
	_nextDay = floor<days>(nowTime_ + 14h) + date::days(1);
	auto thisDay = _nextDay - date::days(1);
	int thisWeekDay = getLocalTime(thisDay).tm_wday;
	bool isEve = getTradingTime(nowTime_).lessThan(TradingTime(6, 0));
	bool isFridayEve = isEve && (getLocalTime(nowTime_ - 14h).tm_wday == 5 || _nonTradingDays.find(ExpiryDateType(thisDay)) != _nonTradingDays.end());
	bool isSundayEve = isEve && thisWeekDay == 1;
	_isTradingDayNow = thisWeekDay != 6 && thisWeekDay != 0 && _nonTradingDays.find(ExpiryDateType(thisDay)) == _nonTradingDays.end();
	_hasHolidayEve = false;
	for (auto day = thisDay;; day += date::days(1))
	{
		if (_nonTradingDays.find(ExpiryDateType(day)) != _nonTradingDays.end())
		{
			_hasHolidayEve = true;
			break;
		}
		if (auto weekDay = getLocalTime(day).tm_wday; weekDay >= 1 && weekDay <= 5)
		{
			break;
		}
	}
	if (!_hasHolidayEve)
	{
		for (auto day = thisDay - date::days(1);; day -= date::days(1))
		{
			if (_nonTradingDays.find(ExpiryDateType(day)) != _nonTradingDays.end())
			{
				_hasHolidayEve = true;
				break;
			}
			if (auto weekDay = getLocalTime(day).tm_wday; weekDay >= 1 && weekDay <= 5)
			{
				break;
			}
		}
	}
	_onlyDay = _hasHolidayEve || (!_isTradingDayNow && !isFridayEve) || (_isTradingDayNow && isSundayEve);
	_lessTradingDay = (!_isTradingDayNow && _hasHolidayEve) || isFridayEve || (_isTradingDayNow && isSundayEve);
	LOG4CPLUS_INFO(_logger, "nextDay=" << _nextDay << ", thisDay=" << thisDay << ", thisWeekDay=" << thisWeekDay << ", isEve=" << isEve << ", isFridayEve=" << isFridayEve << ", isSundayEve=" << isSundayEve << ", isTradingDayNow=" << _isTradingDayNow << ", hasHolidayEve=" << _hasHolidayEve << ", onlyDay=" << _onlyDay << ", lessTradingDay=" << _lessTradingDay);

	_underlyingTradingTimeMap.clear();
	{
		UnderlyingTradingTime defaultTradingTime;
		refreshTotalSecondsOfOneTradeDay(defaultTradingTime);
		_underlyingTradingTimeMap["default"] = defaultTradingTime;
	}
	{
		UnderlyingTradingTime tradingTime;
		tradingTime.eveTradeEndTime = TradingTime{ 2,30 };
		refreshTotalSecondsOfOneTradeDay(tradingTime);
		_underlyingTradingTimeMap["au"] = tradingTime;
		_underlyingTradingTimeMap["sc"] = tradingTime;
	}
	{
		UnderlyingTradingTime tradingTime;
		tradingTime.eveTradeEndTime = TradingTime{ -3,0 };
		refreshTotalSecondsOfOneTradeDay(tradingTime);
		_underlyingTradingTimeMap["PK"] = tradingTime;
		_underlyingTradingTimeMap["PX"] = tradingTime;
		_underlyingTradingTimeMap["SH"] = tradingTime;
		_underlyingTradingTimeMap["si"] = tradingTime;
	}
	// 后续有交易时间特别的品种在这里加，TODO: 从文件读入
}

TimeService::RemainDays TimeService::calcRemainDaysToExpiry(ExpiryDateType expDate_)
{
	RemainDays ret;
	if (_nextDay > expDate_ + date::days(1))
	{
		ret.tradingDays = -1;
		ret.nonTradingDays = 0;
		ret.weightedT = -1;
		return ret;
	}
	for (auto day = _nextDay; day <= expDate_; day += date::days(1))
	{
		if (auto weekDay = getLocalTime(day).tm_wday; 
			weekDay == 6 || weekDay == 0 || _nonTradingDays.find(ExpiryDateType(day)) != _nonTradingDays.end())
		{
			++ret.nonTradingDays;
		}
		else
		{
			++ret.tradingDays;
		}
	}
	if (_lessTradingDay && ret.tradingDays > 0)
	{
		++ret.nonTradingDays;
		--ret.tradingDays;
	}
	ret.weightedT = daysToT(ret.tradingDays + ret.nonTradingDays * _holidayWeight);
	return ret;
}

TimeService::RemainDays& TimeService::getRemainDaysToExpiry(ExpiryDateType expDate_)
{
	if (auto it = _remainDaysMap.find(expDate_); it != _remainDaysMap.end()) return it->second;

	auto remainDays = calcRemainDaysToExpiry(expDate_);
	LOG4CPLUS_INFO(_logger, "expDate=" << expDate_ << ", tradingDays=" << remainDays.tradingDays << ", nonTradingDays=" << remainDays.nonTradingDays);
	return _remainDaysMap[expDate_] = remainDays;
}

double TimeService::daysToT(double days_)
{
	return days_ / (250. + 115. * _holidayWeight);
}

int TimeService::daysToExpiryDate(ExpiryDateType expDate_)
{
	auto& remainDays = getRemainDaysToExpiry(expDate_);
	return max(remainDays.tradingDays + remainDays.nonTradingDays, 0);
}

inline int TimeService::TradingTime::getSeconds()
{
	return (hour * 60 + minute) * 60 + second;
}

inline bool TimeService::TradingTime::moreThan(TradingTime timepoint_)
{
	return getSeconds() > timepoint_.getSeconds();
}

inline bool TimeService::TradingTime::lessThan(TradingTime timepoint_)
{
	return getSeconds() < timepoint_.getSeconds();
}

inline int TimeService::TradingTime::secondsFrom(TradingTime timepoint_)
{
	auto ret = getSeconds() - timepoint_.getSeconds();
	return ret > 0 ? ret : 0;
}

inline TimeService::TradingTime TimeService::getTradingTime(system_clock::time_point time_)
{
	auto local_time = getLocalTime(time_);
	return TradingTime(local_time.tm_hour, local_time.tm_min, local_time.tm_sec);
}

inline TimeService::UnderlyingTradingTime& TimeService::getUnderlyingTradingTime(string underlyingId_)
{
	if (auto it = _underlyingTradingTimeMap.find(underlyingId_); it != _underlyingTradingTimeMap.end()) return it->second;
	else return _underlyingTradingTimeMap["default"];
}

inline void TimeService::refreshTotalSecondsOfOneTradeDay(UnderlyingTradingTime& tradingTime_)
{
	tradingTime_.daySecondsOfOneTradeDay = tradingTime_.pmTradeEndTime.secondsFrom(tradingTime_.pmTradeStartTime)
		+ tradingTime_.am2TradeEndTime.secondsFrom(tradingTime_.am2TradeStartTime)
		+ tradingTime_.am1TradeEndTime.secondsFrom(tradingTime_.am1TradeStartTime);

	tradingTime_.totalSecondsOfOneTradeDay = tradingTime_.daySecondsOfOneTradeDay;
	if (!_hasHolidayEve) tradingTime_.totalSecondsOfOneTradeDay += tradingTime_.eveTradeEndTime.secondsFrom(tradingTime_.eveTradeStartTime);
}

int TimeService::getSecondsRemainedIntraday(TradingTime nowTime_, UnderlyingTradingTime& tradingTime_)
{
	int ret = 0;
	if (_isTradingDayNow)
	{
		if (nowTime_.moreThan(tradingTime_.pmTradeStartTime)) return ret + tradingTime_.pmTradeEndTime.secondsFrom(nowTime_);
		else ret += tradingTime_.pmTradeEndTime.secondsFrom(tradingTime_.pmTradeStartTime);
		if (nowTime_.moreThan(tradingTime_.am2TradeStartTime)) return ret + tradingTime_.am2TradeEndTime.secondsFrom(nowTime_);
		else ret += tradingTime_.am2TradeEndTime.secondsFrom(tradingTime_.am2TradeStartTime);
		if (nowTime_.moreThan(tradingTime_.am1TradeStartTime)) return ret + tradingTime_.am1TradeEndTime.secondsFrom(nowTime_);
		else ret += tradingTime_.am1TradeEndTime.secondsFrom(tradingTime_.am1TradeStartTime);
	}
	else
	{
		ret += tradingTime_.daySecondsOfOneTradeDay;
	}
	if (_onlyDay) return ret;
	if (nowTime_.moreThan(tradingTime_.eveTradeStartTime)) ret += tradingTime_.eveTradeEndTime.secondsFrom(nowTime_);
	else ret += tradingTime_.eveTradeEndTime.secondsFrom(tradingTime_.eveTradeStartTime);
	return ret;
}

inline double TimeService::getDaysRemainedIntraday(TradingTime nowTime_, string underlyingId_)
{
	auto& tradingTime = getUnderlyingTradingTime(underlyingId_);
	if (tradingTime.totalSecondsOfOneTradeDay <= 0) return 0.;
	return (double)getSecondsRemainedIntraday(nowTime_, tradingTime) / tradingTime.totalSecondsOfOneTradeDay;
}

double TimeService::getLastTradeDayTBench(int seconds, string underlyingId_)
{
	auto& tradingTime = getUnderlyingTradingTime(underlyingId_);
	if (tradingTime.totalSecondsOfOneTradeDay <= 0) return 0.;
	return daysToT((double)seconds / tradingTime.totalSecondsOfOneTradeDay);
}

double TimeService::getT(system_clock::time_point exchangeTime_, ExpiryDateType expDate_, string underlyingId_)
{
	return max(daysToT(getDaysRemainedIntraday(getTradingTime(exchangeTime_), underlyingId_)) + getRemainDaysToExpiry(expDate_).weightedT, 0.);
}

void TimeService::setHolidays(std::set<ExpiryDateType> holidays_, double holidayWeight_)
{
	try
	{
		auto config = configuru::parse_file(_nonTradingDaysFilePath, configuru::JSON);
		config["weight"] = holidayWeight_;
		auto& holidays = config["holidays"].as_array();
		holidays.clear();
		for (auto holiday : holidays_)
		{
			holidays.push_back(expiryDateToIntDate(holiday));
		}
		configuru::dump_file(_nonTradingDaysFilePath, config, configuru::JSON);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "setHolidays error!");
	}

	initialize(system_clock::now(), _nonTradingDaysFilePath);
}

void TimeService::test(int expiryDate_, string time_)
{
	ExpiryDateType expiryDate = intDateToExpiryDate(expiryDate_);
	system_clock::time_point nowTime;
	{
		tm tm_;
		strptime(time_.c_str(), "%Y-%m-%d %H%M%S", &tm_);
		auto t_ = mktime(&tm_);
		nowTime = system_clock::time_point(seconds(t_));
	}
	initialize(nowTime);

	auto& remainDay = getRemainDaysToExpiry(expiryDate);
	auto& tradingTime = getUnderlyingTradingTime();
	auto remainSeconds = getSecondsRemainedIntraday(getTradingTime(nowTime), tradingTime);
	auto T = getT(nowTime, expiryDate);
	std::cout << expiryDate_ << ", " << time_ << ", nextDay:" << _nextDay << ", hasHolidayEve:" << _hasHolidayEve << ", isTradingDayNow:" << _isTradingDayNow << ", onlyDay:" << _onlyDay << ", lessTradingDay:" << _lessTradingDay << ", remain:" << remainSeconds << ", total:" << getUnderlyingTradingTime().totalSecondsOfOneTradeDay << ", td:" << remainDay.tradingDays << ", ntd:" << remainDay.nonTradingDays << ", T:" << T << std::endl;
}

bool TimeService::isTradingDay(int intYYYYMMDD_)
{
	auto expDate = intDateToExpiryDate(intYYYYMMDD_);
	if (auto wday = getLocalTime(expDate).tm_wday; wday == 6 || wday == 0)
	{
		return false;
	}
	if (_nonTradingDays.find(expDate) != _nonTradingDays.cend())
	{
		return false;
	}
	return true;
}

void TimeService::test()
{
	test(20220506, "2022-04-22 090000");
	test(20220506, "2022-04-22 150000");
	test(20220506, "2022-04-22 220000");
	test(20220506, "2022-04-25 090000");
	test(20220506, "2022-04-25 150000");
	test(20220506, "2022-04-25 220000");
	test(20220506, "2022-04-26 220000");
	test(20220506, "2022-04-27 220000");
	test(20220506, "2022-04-28 150000");
	test(20220506, "2022-04-28 220000");
	test(20220506, "2022-04-29 020000");
	test(20220506, "2022-04-29 090000");
	test(20220506, "2022-04-29 150000");
	test(20220506, "2022-04-29 220000");
	test(20220506, "2022-05-05 090000");
	test(20220506, "2022-05-05 150000");
	test(20220506, "2022-05-05 220000");
}
