/*************************************************************************
	> File Name: OptionMarketMakerSystem/ITradeListener.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Mon 19 Mar 2018 05:22:44 PM CST
 ************************************************************************/
#pragma once
#include<iostream>
#include"datatypes.h"

class ITradeListener
{
public:
    virtual void onTrade(const Trade& trade_) = 0;
};
