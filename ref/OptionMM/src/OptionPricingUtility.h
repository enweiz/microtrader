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
#include <map>
#include <iterator>
#include <mkl.h>
#include <optional>

class OptionPricingUtility
{
public:

	//估计要在别的地方实现的功能，但是在这里是必要的，先做个乞丐版放在这里
	static time_t dateToTimet(int date);

	//dev新增
	static int64_t daysToExpiryDate(Expiry* pExiry_);

	// 设置到期时间
	static void setT(Expiry* pExpiry_);//dev新增
	//dev新增 end

	//dev新增
    static double daysToT(int day);

    static PriceType getMidPrice(Instrument const& ins);
    static PriceType getS0(const Instrument &ins);

	//dev新增end

	static double getX(const Instrument& ins);
	static double getR(const Instrument& ins);
	static int getDayT(const Instrument& ins);
	static double getT(const Instrument& ins);
	static void   setT(Instrument& ins);// 调用了TimeService的getT函数，不可多线程调用
	static double getImpliedVolatility(BidAsk bidAsk, const Instrument& ins);

	//计算BlackScholes
	static double getTheoreticalPrice(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel);
	static double getBlackScholes(CallPutType isCall, double S, double X, double r, double T, double sig, double SK = 0.0, double KT = 3.0,
		bool shouldLog_ = true);
	static double getBlacks76(CallPutType isCall, double S, double X, double r, double T, double sig);
	static double getImpliedVolatility(CallPutType isCall, double S, double X, double r, double T, double price, OptionPricingModel pricingModel, double curSig=1.0);

	//计算Greeks
	static double getVega(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.005);
	static double getDelta(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.00001);
	static double getShadowDeltaWithCurveTranslation(CallPutType isCall, double S, double X, double r, double T, double sig, double curveSlope, OptionPricingModel pricingModel, double epsilon = 0.00001);
	static double getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModeld, double epsilon = 0.001);
	static double getTheta(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel);
	static double getVega(Instrument const& ins, bool useHedgeVol = false);
	static double getDelta(Instrument const& ins, bool useHedgeVol = false);
    static double getShadowDeltaWithCurveTranslation(Instrument const& ins);
	static double getGamma(Instrument const& ins, bool useHedgeVol = false);
	static double getTheta(Instrument const& ins, bool useHedgeVol = false);

	//dev新增
    static PriceType getTheoreticalPrice(Instrument const& instrument_);
	//dev新增end

	static double getImpliedSpotForOneStrike(double X, double r, double T, double put, double call, OptionPricingModel pricingModel);
	static double cumNormDist(double x);

	static double getVanna(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.005);
	static double getVomma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.005);
	static double getCharm(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel);
	static double getVeta(double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel);
	static double getRho(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.0001);
	static double getColor(double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.0001);
	static double getSpeed(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.0001);

	static double getVanna(Instrument const& ins, bool useHedgeVol = false);
	static double getVomma(Instrument const& ins, bool useHedgeVol = false);
	static double getCharm(Instrument const& ins, bool useHedgeVol = false);
	static double getVeta(Instrument const& ins, bool useHedgeVol = false);
	static double getRho(Instrument const& ins, bool useHedgeVol = false);
	static double getColor(Instrument const& ins, bool useHedgeVol = false);
	static double getSpeed(Instrument const& ins, bool useHedgeVol = false);

	static double getVolAndSChangeConditionTheoreticalPrice(Instrument const& instrument_, double volChange_, double SChange_);

	static std::pair<std::optional<double>, std::optional<double>> getMaxSpreadFromTheoMid(Instrument const& instrument_, double theoMid_);
	static std::pair<std::optional<double>, std::optional<double>> getMaxSpreadPrice(Instrument const& instrument_, int level_);

	//isDynamic_为false时，只判断价格，true时同时判断订单状态
	static bool isObligationOK(Instrument const& instrument_, int level_ = 0, bool isDynamic_ = false);	
};
