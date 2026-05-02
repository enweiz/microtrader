/*************************************************************************
	> File Name: OptionMarketMakerSystem/MessageListener.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 01 Jan 2019 01:40:59 PM CST
 ************************************************************************/
#pragma once

template<typename T>
class MessageSubscriber
{
    using Type = std::decay_t<T>;
public:
    virtual void onMessage(Type const&) = 0;
};
