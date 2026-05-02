/*************************************************************************
	> File Name: OptionMarketMakerSystem/IQuoteRequestListener.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Mon 09 Apr 2018 04:35:06 PM CST
 ************************************************************************/
#pragma once
#include "datatypes.h"


class IQuoteRequestListener
{
public:
    virtual void onQuoteRequest(const QuoteRequest& quoteRequest_) = 0;
};
