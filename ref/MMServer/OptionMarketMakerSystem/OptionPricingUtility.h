#pragma once

#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <ctime>
#include "datatypes.h"
#include "InstrumentManager.h"
#include <vector>
#include <chrono>
#include <thread>
#include <cmath>
#include <iterator>
#include <mkl.h>
#include <optional>

class OptionPricingUtility
{
public:

    //估计要在别的地方实现的功能，但是在这里是必要的，先做个乞丐版放在这里
    static time_t dateToTimet(int date);
    //static int daysToExpiryDate(ExpiryDateType expDate);
    static int64_t daysToExpiryDate(Instrument const& instrument_);
    inline static double daysToT(double day);
    static double expiryDateToTimeT(std::chrono::system_clock::time_point exchangeTime_, ExpiryDateType expDate);

    //一些为了写起来省事的函数
    static int getPosition(const Instrument &ins);
    static double getS0(const Instrument &ins);
    static double getS(const Instrument &ins);
	static double getNarrowS0(const Instrument &ins);
	static double getNarrowS(const Instrument &ins);
    static double getX(const Instrument &ins);
    static double getR(const Instrument &ins);
	static int getDayT(const Instrument &ins);
    static double getT(const Instrument &ins);
    static double getP(const Instrument &ins);
    static double getImpliedVolatility(BidAsk bidAsk, const Instrument &ins);
    static std::optional<double> getUnderlyingBid(const Instrument &ins);
    static std::optional<double> getUnderlyingAsk(const Instrument &ins);


    //计算BlackScholes
    static double getTheoreticalPrice(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel);
    static double getBlackScholes(CallPutType isCall, double S, double X, double r, double T, double sig, double SK = 0.0, double KT = 3.0,
        bool shouldLog_ = true);
    static double getBlacks76(CallPutType isCall, double S, double X, double r, double T, double sig);
    static double getImpliedVolatility(CallPutType isCall, double S, double X, double r, double T, double price, OptionPricingModel pricingModel);

    //计算Greeks
    static double getVega(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.005);
    static double getDelta(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel,
        double epsilon = 0.00001);
    static double getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModeld, double epsilon = 0.001);
    static double getTheta(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModeld);
    //double getSkewDelta(CallPutType isCall, double S, double X, double r, double T, double price, double SK = 0.0, double KT = 3.0, double epsilon = 0.00001);

    static double getBlackScholes(Instrument const& ins);
    //static double getInvBlackScholes(Instrument ins);
    static double getVega(Instrument const& ins);
    static double getDelta(Instrument const& ins);
    static double getGamma(Instrument const& ins);
    static double getTheta(Instrument const& ins);

    static std::optional<double> getTheoreticalBidPrice(Instrument const& instrument_, int level_);
    static std::optional<double> getTheoreticalAskPrice(Instrument const& instrument_, int level_);
    static double getTheoreticalPrice(Instrument const& instrument_);
    static double getNarrowTheoreticalPrice(Instrument const& instrument_);
    static double getVolAndSChangeConditionNarrowTheoreticalPrice(Instrument const& instrument_, double volChange_, double SChange_);
    //double getSkewDelta(Instrument ins);
	static double getImpliedSpotForOneStrike(double X, double r, double T, double put, double call, OptionPricingModel pricingModel);
	static double get50ETFOptionMargin(const Instrument& ins);

	static std::pair<std::optional<double>, std::optional<double>> getMaxSpread(Instrument const& instrument_, int level_);

	//isDynamic_为false时，只判断价格，true时同时判断订单状态
	static bool isObligationOK(Instrument const& instrument_, int level_ = 0, bool isDynamic_ = false);

	static void initHolidays();
	static double getInterdays(ExpiryDateType expDate);
};

class OptionPricingUtilityTest
{
public:
    void test();
};
