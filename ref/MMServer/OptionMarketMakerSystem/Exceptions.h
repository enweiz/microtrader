/*************************************************************************
	> File Name: OptionMarketMakerSystem/Exceptions.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 12 Feb 2019 05:14:57 PM CST
 ************************************************************************/
#pragma once

#include <stdexcept>

class NoSuchInstrumentError : public std::logic_error
{
    using std::logic_error::logic_error;
};


