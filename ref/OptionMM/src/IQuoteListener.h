/*************************************************************************
	> File Name: OptionMarketMakerSystem/IQuoteListener.h
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn
	> Created Time: Mon 09 Apr 2018 04:35:06 PM CST
 ************************************************************************/
#pragma once
#include "datatypes.h"

class IQuoteListener
{
public:
	virtual void onQuote(const Quote& quote_) = 0;
    virtual void onQuoteResponse(const CreateQuoteResponse& rsp_) = 0;
    virtual void onQuoteResponse(const CancelQuoteResponse& rsp_) = 0;
};
