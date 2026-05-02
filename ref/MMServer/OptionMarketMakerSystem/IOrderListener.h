/*************************************************************************
	> File Name: OptionMarketMakerSystem/IOrderListener.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Mon 09 Apr 2018 04:35:06 PM CST
 ************************************************************************/
#pragma once
#include "datatypes.h"


class IOrderListener
{
public:
    virtual void onOrder(const Order& order_) = 0;
};
