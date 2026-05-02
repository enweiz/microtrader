#pragma once

#ifndef  _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif // ! _USE_MATH_DEFINES

#include <cmath>
#include <QDate>
#include <QSet>
#include "InstrumentDataModel.h"

namespace OptionPricingUtilities
{
	const double ONE_DIVIDE_SQRT2PI = 0.5 * M_2_SQRTPI * M_SQRT1_2; // 1/sqrt(2*pi)

     //估计要在别的地方实现的功能，但是在这里是必要的，先做个乞丐版放在这里
	//time_t dateToTimet(int date);
	double expiryDateToDayCounts(QDate expiryDate);
	double daysToT(double day);
	double intraDayRemainTimeToT(QDateTime currentTime_);

     //一些为了写起来省事的函数
	int getPosition(const InstrumentData &ins);
	double getS0(const InstrumentData &ins);
	double getS(const InstrumentData &ins);
	double getUnderlyingBid(InstrumentData const& instrument_);
	double getUnderlyingAsk(InstrumentData const& instrument_);
	double getX(const InstrumentData &ins);
	double getR(const InstrumentData &ins);
	int getDayT(const InstrumentData &ins);
	double getT(const InstrumentData &ins);
	double getP(const InstrumentData &ins);
	double getImpliedVolatility(BidAsk bidAsk, const InstrumentData &ins, double minSigma = 0, double maxSigma = 100);
	double getImpliedVolatility(CallPut isCall, double S, double X, double r, double T, double price, OptionPricingModel pricingModel);

	double getBlacks76(CallPut isCall, double S, double X, double r, double T, double sig);
     //计算BlackScholes
	double getBlackScholes(CallPut isCall, double S, double X, double r, double T, double sig, double SK = 0.0, double KT = 3.0);

     //计算Greeks
	double getVega(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.005);
	double getDelta(CallPut isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.00001);
	double getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon = 0.001);
	double getTheta(CallPut isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel);
     //double getSkewDelta(CallPut isCall, double S, double X, double r, double T, double price, double SK = 0.0, double KT = 3.0, double epsilon = 0.00001);

	double getBlackScholes(InstrumentData ins);
     //static double getInvBlackScholes(InstrumentData ins);
	double getVega(InstrumentData const& ins);
	double getDelta(InstrumentData const& ins);
	double getGamma(InstrumentData const& ins);
	double getTheta(InstrumentData const& ins);
	double getTheoreticalBidPrice(InstrumentData const& instrument_, int level_);
	double getTheoreticalAskPrice(InstrumentData const& instrument_, int level_);
	double getTheoreticalPrice(InstrumentData const& instrument_);

	//近月判定函数
	bool nearbyMonthChecker(int month_, ExchangeId exchangeId_);
	//当月判定函数
	bool currentMonthChecker(QDate expiryDate_, ExchangeId exchangeId_);
	//义务判定函数
	bool obligationChecker(std::shared_ptr<InstrumentData> pInstrument, int level_ = 0);
	//最好价判定函数
	std::pair<int, int> bestPriceChecker(std::shared_ptr<InstrumentData> pInstrument, int level_ = 0);
	//价差计算函数
	double spreadRatio(std::shared_ptr<InstrumentData> pInstrument, bool selfSpreadFlag = true, int level_ = 0);

	//摊销相关
	void initHolidays();
	double _getInterdays(QDate expDate, QDate startTimeOfDay);
};

