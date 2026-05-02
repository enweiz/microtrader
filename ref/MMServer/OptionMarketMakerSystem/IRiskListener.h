/*************************************************************************
	> File Name: OptionMarketMakerSystem/IRiskListener.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Mon 19 Mar 2018 05:22:44 PM CST
 ************************************************************************/
#pragma once
#include<iostream>
#include"datatypes.h"

class IRiskListener
{
public:
    virtual void onRisk(const Risk& risk_) = 0;
};
