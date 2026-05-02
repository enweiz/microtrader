/*************************************************************************
	> File Name: ../OptionMarketMakerSystem/CalendarService.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Mon 28 Sep 2020 09:41:46 PM CST
 ************************************************************************/
#pragma once

#include <vector>
#include <cassert>
#include <string>
#include <fstream>
#include <chrono>
#include "date.h"

class CalendarService
{
public:
    static CalendarService& getInstance()
    {
        static CalendarService instance;
        return instance;
    }
    static date::sys_days parseFromString(std::string dateStr_)
    {
        date::year year{std::stoi(dateStr_.substr(0, 4))};
        date::month month{static_cast<unsigned int>(std::stoi(dateStr_.substr(5,2)))};
        date::day day{static_cast<unsigned int>(std::stoi(dateStr_.substr(8, 2)))};
        return date::sys_days{year/month/day};
    }
    static constexpr bool isWeekend(date::sys_days t)
    {
        using namespace date;
        const weekday wd{t};
        return t == Saturday || t == Sunday;
    }

    void initialize(std::string nonTradingDaysFilePath_)
    {
        std::ifstream f(nonTradingDaysFilePath_);
        std::string line;
        while(std::getline(f, line))
        {
            auto day = parseFromString(line);
            if (!isWeekend(day))
            {
                _nonTradingDays.push_back(day);
            }
        }
    }

    int tradingDaysBetween(date::sys_days start_, date::sys_days end_) const
    {
        int d = 0;
        for (auto s = start_; s < end_; s += date::days{1})
        {
            if (!isWeekend(s))
            {
                ++d;
            }
        }
        for (auto day : _nonTradingDays)
        {
            if (day >= start_ && day < end_)
            {
                --d;
            }
        }
        assert(d >= 0);
        return d;
    }

private:
    CalendarService()
    {
    }
    std::vector<date::sys_days> _nonTradingDays;
};
