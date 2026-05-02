#pragma once

#include <vector>
#include <unordered_map>
#include <string>

#include "date.h"
#include "datatypes.h"
#include "log4cplus/logger.h"

class TimeService
{
public:
    static TimeService& getInstance()
    {
        static TimeService instance;
        return instance;
    }

    void initialize(std::chrono::system_clock::time_point nowTime_, std::string nonTradingDaysFilePath_ = "holidays.json");
    double daysToT(double days_);
    int daysToExpiryDate(ExpiryDateType expDate_);
    double getT(std::chrono::system_clock::time_point exchangeTime_, ExpiryDateType expDate_, std::string underlyingId_ = "");

    double getHolidayWeight() { return _holidayWeight; }
    std::set<ExpiryDateType> getHolidays() { return _nonTradingDays; }
    void setHolidays(std::set<ExpiryDateType> holidays_, double holidayWeight_);
    double getLastTradeDayTBench(int seconds, std::string underlyingId_ = "");

    bool isTradingDay(int intYYYYMMDD_);

    void test();

private:
    TimeService();

    log4cplus::Logger _logger;

    std::string _nonTradingDaysFilePath;
    std::atomic<double> _holidayWeight;
    std::set<ExpiryDateType> _nonTradingDays;
    
    tm getLocalTime(std::chrono::system_clock::time_point timepoint_);
    int expiryDateToIntDate(std::chrono::system_clock::time_point timepoint_);

    struct RemainDays
    {
        int tradingDays = 0;
        int nonTradingDays = 0;
        double weightedT = 0.;
    };
    std::map<ExpiryDateType, RemainDays> _remainDaysMap;
    ExpiryDateType _nextDay;
    bool _hasHolidayEve = false;
    bool _isTradingDayNow = true;
    bool _onlyDay = false;
    bool _lessTradingDay = false;
    RemainDays calcRemainDaysToExpiry(ExpiryDateType expDate_);
    RemainDays& getRemainDaysToExpiry(ExpiryDateType expDate_);

    struct TradingTime
    {
        // from -6:00 to 18:00
        TradingTime(int hour_, int minute_, int seconds_ = 0)
        {
            hour = (hour_ + 6) % 24 - 6;
            minute = minute_ % 60;
            second = seconds_ % 60;
        }
        int hour = 0;
        int minute = 0;
        int second = 0;
        int getSeconds();
        bool moreThan(TradingTime timepoint_);
        bool lessThan(TradingTime timepoint_);
        int secondsFrom(TradingTime timepoint_);
    };
    TradingTime getTradingTime(std::chrono::system_clock::time_point time_);

    struct UnderlyingTradingTime
    {
        TradingTime eveTradeStartTime{ -3,0 };
        TradingTime eveTradeEndTime{ -1,0 };
        TradingTime am1TradeStartTime{ 9,0 };
        TradingTime am1TradeEndTime{ 10,15 };
        TradingTime am2TradeStartTime{ 10,30 };
        TradingTime am2TradeEndTime{ 11,30 };
        TradingTime pmTradeStartTime{ 13,30 };
        TradingTime pmTradeEndTime{ 15,0 };

        int totalSecondsOfOneTradeDay = 0;
        int daySecondsOfOneTradeDay = 0;
        int remainDaysToExpiry = 0;
    };
    std::unordered_map<std::string, UnderlyingTradingTime> _underlyingTradingTimeMap;
    UnderlyingTradingTime& getUnderlyingTradingTime(std::string underlyingId_ = "");
    void refreshTotalSecondsOfOneTradeDay(UnderlyingTradingTime& tradingTime_);
    int getSecondsRemainedIntraday(TradingTime nowTime_, UnderlyingTradingTime& tradingTime_);
    double getDaysRemainedIntraday(TradingTime nowTime_, std::string underlyingId_ = "");

    // test
    void test(int expiryDate_, std::string time_);
};