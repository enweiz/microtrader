#include "OptionPricingUtility.h"
#include "functions.h"
#include "TradingTimeManager.h"
//dev新增
#include "CalendarService.h"
#include "MarketDataService.h"

#include "Strategy.h"
#include "TimeService.h"

#include <map>
#include <limits>
#include <chrono>
#include <cassert>
#include <fstream>

using namespace std;
using namespace std::chrono;
//dev新增
using namespace date;

const double ONE_DIVIDE_SQRT2PI = 0.5 * M_2_SQRTPI * M_SQRT1_2; // 1/sqrt(2*pi)

double OptionPricingUtility::getTheoreticalPrice(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel)
{
	switch (pricingModel)
	{
	case OptionPricingModel::BLACK_SCHOLES:
		return getBlackScholes(isCall, S, X, r, T, sig, 0, 3, false);
	case OptionPricingModel::BLACKS76:
		return getBlacks76(isCall, S, X, r, T, sig);
	default:
		return numeric_limits<double>::lowest();
	}
}

double OptionPricingUtility::getBlackScholes(CallPutType isCall, double S, double X, double r, double T, double sig, double SK, double KT, bool log_)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) S = 0;
	if (T < EPSILON_FOR_EQUALITY_COMPARISON) T = 0;
	if (sig < EPSILON_FOR_EQUALITY_COMPARISON) sig = 0;
	double mr = -r;
	double sig_sig_two = sig * sig * 2.0;
	double a = log(S / X);
	double b = T * mr;
	double z = T * sig_sig_two;
	double c = 0.25 * z;
	double e = exp(b);
	double sqrtz = sqrt(z);
	double y = 1.0 / sqrtz;
	double w1 = (a - b + c) * y;
	double w2 = (a - b - c) * y;
	double d1 = erf(w1);
	double d2 = erf(w2);
	d1 = 0.5 + 0.5 * d1;//N(d1)
	d2 = 0.5 + 0.5 * d2;
	double callprice = S * d1 - X * e * d2;
	//when SK!=0.0 or KT!=3.0, adjust price
	if (abs(SK) > 1.0e-7 || abs(KT - 3.0) > 1.0e-7)
	{
		//adjustment
		double d = w1 * M_SQRT2;
		double nd = ONE_DIVIDE_SQRT2PI * exp(-w1 * w1); //n(d)
		double Q3 = 1. / 6. * S * sqrtz * ((2.0 * sqrtz - d) * nd + z * d1);
		double Q4 = 1. / 24. * S * sqrtz * ((d * d - 1.0 - 3.0 * sqrtz * (d - sqrtz)) * nd + sqrtz * z * d1);
		callprice += SK * Q3 + (KT - 3.0) * Q4;
	}
	if (isCall == CALL)
	{
		return callprice;//call
	}
	else
	{
		return callprice + X * e - S;//put
	}
}

double OptionPricingUtility::getBlacks76(CallPutType isCall, double S, double X, double r, double T, double sig)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) S = 0;
	if (sig * sig * T < EPSILON_FOR_SQUARE_EQUALITY_COMPARISON)
	{
		//sig = 0;
		if (isCall == CALL)
		{
			return S > X ? (S - X) * exp(-r * T) : 0;//call
		}
		else
		{
			return S < X ? (X - S) * exp(-r * T) : 0;//put
		}
	}
	double rT = r * T;
	double erT = exp(-rT);
	double logSX = log(S / X);
	double sqrtTSigma = sqrt(T) * sig;
	double d1 = (logSX + sqrtTSigma * sqrtTSigma * 0.5) / sqrtTSigma;
	double d2 = d1 - sqrtTSigma;
	double nd1 = erf(d1 * M_SQRT1_2) * 0.5 + 0.5;
	double nd2 = erf(d2 * M_SQRT1_2) * 0.5 + 0.5;
	double callprice = erT * (S * nd1 - X * nd2);
	if (isCall == CALL)
	{
		return callprice;//call
	}
	else
	{
		return callprice + erT * (X - S);//put
	}
}

double OptionPricingUtility::getImpliedVolatility(CallPutType callPut, double S, double X, double r, double T, double price, OptionPricingModel pricingModel, double curSig)
{
	if (isnan(price) || price < EPSILON_FOR_EQUALITY_COMPARISON)
		return 0;
	if (S < EPSILON_FOR_EQUALITY_COMPARISON)
		return 0;
	switch (pricingModel)
	{
	case OptionPricingModel::BLACK_SCHOLES:
		if ((callPut == CALL ? (S - X * exp(-r * T)) : (X * exp(-r * T) - S)) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
		{
			return 0;
		}
		break;
	case OptionPricingModel::BLACKS76:
		if ((callPut == CALL ? ((S - X) * exp(-r * T)) : ((X - S) * exp(-r * T))) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
		{
			return 0;
		}
		break;
	}

	// double xn_1 = 1;
	// iv计算优化 使用上一幅行情的iv作为初始值
	// 如果iv为NAN 或者 iv为0 则使用1.0作为初始值进行迭代
    bool invalid = false;
    if (isnan(curSig) || abs(curSig) < EPSILON_FOR_EQUALITY_COMPARISON)
    {
        invalid = true;
    }
    double xn_1 = invalid ? 1.0 : curSig;

	double vega = getVega(S, X, r, T, xn_1, pricingModel, 1e-5) * 100;
	double xn = xn_1 - (getTheoreticalPrice(callPut, S, X, r, T, xn_1, pricingModel) - price) / vega;
	size_t numStep = 0;
	while (xn > 1e-5 && abs(xn - xn_1) > EPSILON_FOR_ITERATION_CONVERGENCE && numStep++ < 500)
	{
		xn_1 = xn;
		vega = getVega(S, X, r, T, xn_1, pricingModel, 1e-5) * 100;
		xn = xn_1 - (getTheoreticalPrice(callPut, S, X, r, T, xn_1, pricingModel) - price) / vega;
	}

	// 迁移权益
    if (numStep > 500) LOG4CPLUS_WARN(optionPricingLogger, "Implied vol calc not converge after 500 steps..." << ", CallPut=" << callPut 
            << ", S=" << S << ",X=" << X << ", r=" << r << ", T=" << T << ",price=" << price << ", pricingModel=" << static_cast<int>(pricingModel));

	//牛顿法求解失败，尝试改用二分法
	if (xn > 1e-5 && numStep < 500)
	{
		return xn;
	}
	else
	{
		double xleft = 1e-5;
		double xright = 4;

		double yleft = getTheoreticalPrice(callPut, S, X, r, T, xleft, pricingModel);
		double yright = getTheoreticalPrice(callPut, S, X, r, T, xright, pricingModel);

		if (yleft >= price)
		{
			//目前二分法最小解取1e-5
			return 0;
		}
		if (yright <= price)
		{
			//目前二分法最大解取4
			return xright;
		}

		double xmid, ymid;
		while (xright - xleft > EPSILON_FOR_ITERATION_CONVERGENCE)
		{
			xmid = (xleft + xright) * 0.5;
			ymid = getTheoreticalPrice(callPut, S, X, r, T, xmid, pricingModel);
			if (ymid > price)
			{
				xright = xmid;
			}
			else if (ymid < price)
			{
				xleft = xmid;
			}
			else
			{
				return xmid;
			}
		}
		return (xleft + xright) * 0.5;
	}
	//if (numStep > 500)
	//{
	//	LOG4CPLUS_WARN(optionPricingLogger, "Implied vol calc not converge after 500 steps..." << ", CallPut=" << callPut
	//		<< ", S=" << S << ",X=" << X << ", r=" << r << ", T=" << T << ",price=" << price << ", pricingModel=" << static_cast<int>(pricingModel));
	//	return 0;
	//}
	//if (isnan(xn))
	//{
	//	LOG4CPLUS_WARN(optionPricingLogger, "Implied vol calc result is nan!" << ", xn=" << xn << ", CallPut=" << callPut
	//		<< ", S=" << S << ",X=" << X << ", r=" << r << ", T=" << T << ",price=" << price << ", pricingModel=" << static_cast<int>(pricingModel));
	//	return 0;
	//}
	//if (isinf(xn))
	//{
	//	LOG4CPLUS_WARN(optionPricingLogger, "Implied vol calc result is inf!" << ", xn=" << xn << ", CallPut=" << callPut
	//		<< ", S=" << S << ",X=" << X << ", r=" << r << ", T=" << T << ",price=" << price << ", pricingModel=" << static_cast<int>(pricingModel));
	//	return 0;
	//}
}

//ref: P120 APPENDIX A-24 other than BS model
//use the models other than BS
//result is the same as vega()
double OptionPricingUtility::getVega(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	// 下面的判断不应放在getVega中，因为isSigmaValid=false时返回0.0的目的是为了在将getVega的结果作为权重去拟合wingmodel或基差时
	// 忽略超出范围的点，但作为取vega的函数，getVega不关心sigma是否超出范围，所以这判断应由调用getVega的函数负责
	//if (isSigmaValid(sig) == false) return 0.0;
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	if (sig * sig * T < EPSILON_FOR_SQUARE_EQUALITY_COMPARISON) return 0.;
	switch (pricingModel)
	{
	case OptionPricingModel::BLACKS76:
	{
		double sqrtT = sqrt(T);
		double erT = exp(-r * T);
		double d1 = (log(S / X) + (0.5 * sig * sig * T)) / (sig * sqrtT);
		return 0.01 * erT * sqrtT * S * exp(-0.5 * d1 * d1) * ONE_DIVIDE_SQRT2PI;
	}
	default:
	{
		double dsig = epsilon * sig;
		double pih = getTheoreticalPrice(CALL, S, X, r, T, sig + dsig, pricingModel);
		double pil = getTheoreticalPrice(CALL, S, X, r, T, sig - dsig, pricingModel);
		return 0.01 * (pih - pil) / (2.0 * dsig);
	}
	}
}

//P118 APPENDIX A-22
//use the models other than BS
//result is the same as delta()
double OptionPricingUtility::getDelta(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	if (sig * sig * T < EPSILON_FOR_SQUARE_EQUALITY_COMPARISON)
	{
		if (isCall == CALL)
		{
			// call
			if (S > X) return 1.;
			else if (S < X) return 0.;
			else return 0.5;
		}
		else
		{
			// put
			if (S < X) return -1.;
			else if (S > X) return 0.;
			else return -0.5;
		}
	}
	switch (pricingModel)
	{
	case OptionPricingModel::BLACKS76:
	{
		double erT = exp(-r * T);
		double d1 = (log(S / X) + (0.5 * sig * sig * T)) / (sig * sqrt(T));
		switch (isCall)
		{
		case CALL:
			return erT * cumNormDist(d1);
		case PUT:
			return -erT * cumNormDist(-d1);
		default:
			return 0.;
		}
	}
	default:
	{
		double dS = epsilon * S;
		double pih = getTheoreticalPrice(isCall, S + dS, X, r, T, sig, pricingModel);
		double pil = getTheoreticalPrice(isCall, S - dS, X, r, T, sig, pricingModel);
		return (pih - pil) / (2.0 * dS);
	}
	}
}

//suppose curve would translate for S change without curve shape changing
double OptionPricingUtility::getShadowDeltaWithCurveTranslation(CallPutType isCall, double S, double X, double r, double T, double sig, double curveSlope, OptionPricingModel pricingModel, double epsilon)
{
	//double epsilon = 0.00001;
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dS = epsilon * S;
	double pih = getTheoreticalPrice(isCall, S + dS, X, r, T, sig - curveSlope * dS, pricingModel);
	double pil = getTheoreticalPrice(isCall, S - dS, X, r, T, sig + curveSlope * dS, pricingModel);
	return (pih - pil) / (2.0 * dS);
}

//ref: P119 APPENDIX A-23
//use the models other than BS
//result is the same as gamma()
double OptionPricingUtility::getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dS = epsilon * S;
	double dh = getDelta(CALL, S + dS, X, r, T, sig, pricingModel);
	double dl = getDelta(CALL, S - dS, X, r, T, sig, pricingModel);
	return (dh - dl) / (2 * dS);
}

//THETA
//ref: P73
//correspond with http://www.soarcorp.com/black_scholes_calculator.jsp
//result is almost the same as theta()
double OptionPricingUtility::getTheta(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	//dt is t(1)
	double pih = 0.;
	if (T > dt) {
		pih = getTheoreticalPrice(isCall, S, X, r, T - dt, sig, pricingModel);
	} else if ((T <= dt) && (T > TimeService::getInstance().getLastTradeDayTBench(30))) {
		pih = getTheoreticalPrice(isCall, S, X, r, TimeService::getInstance().getLastTradeDayTBench(30), sig, pricingModel);
	} else {
		pih = getTheoreticalPrice(isCall, S, X, r, 0., sig, pricingModel);
	}
	double pil = getTheoreticalPrice(isCall, S, X, r, T, sig, pricingModel);
	return pih - pil;
}

//date格式为YYYYMMDD
time_t OptionPricingUtility::dateToTimet(int date)
{
	tm dt = { 0 };
	dt.tm_year = date / 10000 - 1900;
	dt.tm_mon = date / 100 % 100 - 1;
	dt.tm_mday = date % 100;
	return mktime(&dt);
}

//dev新增
int64_t OptionPricingUtility::daysToExpiryDate(Expiry* pExpiry_)
{
    if (pExpiry_)
    {
        auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(pExpiry_->exchangeId);
        system_clock::time_point startTimeOfDay = floor<days>(exchangeTime) - 8h;

        auto remainingDays = duration_cast<days>(pExpiry_->expDate - startTimeOfDay).count();
		
        return remainingDays;
    }
    return -1;
}

void OptionPricingUtility::setT(Expiry* pExpiry_)
{
    if (pExpiry_)
    {
		// dev的设置方式
        // pExpiry_->timeToExpiry = expiryDateToTimeT(TradingTimeManager::getInstance().getExchangeTime(pExpiry_->exchangeId), pExpiry_->expDate);
		
		// 商品的计算方式
        pExpiry_->timeToExpiry = TimeService::getInstance().getT(TradingTimeManager::getInstance().getExchangeTime(pExpiry_->exchangeId), pExpiry_->expDate, pExpiry_->underlyingId);
    }
}

//dev新增end

// 这里有HACK，strike应该用base的minTickMultiplier，但在Rootnet和FTDC取strike时用的是期权的multiplier
// 所以这里也用期权的multiplier，这样做可以避免取base
double OptionPricingUtility::getX(const Instrument& ins)
{
	return ins.strike;
}

//没优化
double OptionPricingUtility::getR(const Instrument& ins)
{
	if (ins.pExpiry)
    {
        return ins.pExpiry->interestRate;
    }
    return DEFAULT_RATE;
}

// 用于取利率的天数,固定用365制
int OptionPricingUtility::getDayT(const Instrument& ins)
{
	using namespace std;
	using namespace chrono;

	typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;

	auto nowtime = floor<days>(system_clock::now() + 8h);
	auto dtdif = duration_cast<days>(ins.expDate - nowtime).count();
	//double dtdif = difftime(exptime, nowtime) / SECONDS_PER_DAY;
	return dtdif;
}

double OptionPricingUtility::getT(const Instrument& ins)
{
    if (ins.pExpiry)
    {
        return ins.pExpiry->timeToExpiry;
    }
    return NAN;
}

double OptionPricingUtility::getImpliedVolatility(BidAsk bidAsk, const Instrument& ins)
{
	if (!ins.pMarketData) {
		return NAN;
	}
	if (!ins.pExpiry)
	{
		switch(bidAsk)
		{
			case ASK_:
				return numeric_limits<double>::max();
			case BID_:
				return numeric_limits<double>::min();
			default:
				return 0;
		}
	}
	optional<double> underlyingPrice = ins.pExpiry->theoreticalPrice;
	if (underlyingPrice == numeric_limits<double>::min())
	{
		underlyingPrice = nullopt;
	}

	auto pMd = ins.pMarketData;
	if (ins.pMarketDataNoSelfOrder)
	{
		pMd = ins.pMarketDataNoSelfOrder;
	}

	switch (bidAsk)
	{
	case ASK_:
		switch (ins.isCall)
		{
		case CALL:
			if (underlyingPrice && pMd)
				return getImpliedVolatility(CALL, *underlyingPrice, getX(ins), getR(ins), getT(ins), pMd->asks[0]->price, ins.pExpiry->optionPricingModel);
			else
				return numeric_limits<double>::max();
			break;
		case PUT:
			if (underlyingPrice && pMd)
				return getImpliedVolatility(PUT, *underlyingPrice, getX(ins), getR(ins), getT(ins), pMd->asks[0]->price, ins.pExpiry->optionPricingModel);
			else
				return numeric_limits<double>::max();
			break;
		default:
			return numeric_limits<double>::max();
			break;
		}
		break;
	case BID_:
		switch (ins.isCall)
		{
		case CALL:
			if (underlyingPrice && pMd)
				return getImpliedVolatility(CALL, *underlyingPrice, getX(ins), getR(ins), getT(ins), pMd->bids[0]->price, ins.pExpiry->optionPricingModel);
			else
				return numeric_limits<double>::min();
			break;
		case PUT:
			if (underlyingPrice && pMd)
				return getImpliedVolatility(PUT, *underlyingPrice, getX(ins), getR(ins), getT(ins), pMd->bids[0]->price, ins.pExpiry->optionPricingModel);
			else
				return numeric_limits<double>::min();
			break;
		default:
			return numeric_limits<double>::min();
			break;
		}
		break;
	default:
		return 0;
		break;
	}
}

//计算Greeks
double OptionPricingUtility::getVega(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getVega(getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getVega(getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getDelta(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getDelta(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
        else
			return getDelta(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	case InstrumentType::ETF:
	case InstrumentType::Futures:
	case InstrumentType::Stock:
		return 1;
	default:
		return 0;
	}
}

double OptionPricingUtility::getShadowDeltaWithCurveTranslation(Instrument const& ins)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		return getShadowDeltaWithCurveTranslation(ins.isCall, getS0(ins), getX(ins), getR(ins),
			getT(ins), ins.theoreticalVolatility, ins.theoreticalVolatilitySlope, ins.pExpiry->optionPricingModel);
	case InstrumentType::ETF:
	case InstrumentType::Futures:
	case InstrumentType::Stock:
		return 1;
	default:
		return 0;
	}
}

double OptionPricingUtility::getGamma(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getGamma(getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getGamma(getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getTheta(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getTheta(ins.isCall, getS0(ins), getX(ins), getR(ins),
				TimeService::getInstance().daysToT(1), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getTheta(ins.isCall, getS0(ins), getX(ins), getR(ins),
				TimeService::getInstance().daysToT(1), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getImpliedSpotForOneStrike(double X, double r, double T, double put, double call, OptionPricingModel pricingModel)
{
	if (put < 0 || call < 0) return numeric_limits<double>::min();

	double e_rT = exp(r * T);
	switch (pricingModel)
	{
	case OptionPricingModel::BLACKS76:
		return (call - put) * e_rT + X;
	case OptionPricingModel::BLACK_SCHOLES:
		return (call - put) + X / e_rT;
	default:
		return numeric_limits<double>::min();
	}
}

// 返回值为{maxSpread, noBidObligationAsk}
pair<optional<double>, optional<double>> OptionPricingUtility::getMaxSpreadFromTheoMid(Instrument const& instrument_, double theoMid)
{
	bool isResponding_ = instrument_.isOnlyResponding;
	if (
        (instrument_.exchangeId == ExchangeId::DCE || instrument_.exchangeId == ExchangeId::GFEX) 
		&& instrument_.pExpiry
		)
	{
		isResponding_ = !(instrument_.pExpiry->isMainExpiry);
	}
	optional<double> maxSpread = nullopt;
	optional<double> noBidObligationAsk = nullopt;
	if (!strcmp(instrument_.underlyingId, "CF"))
	{
		if (isResponding_)
		{
			if (theoMid < 100 * 1.07) maxSpread = max<double>(12, theoMid / 1.07 * 0.14);
			else if (theoMid < 200 * 1.06) maxSpread = max<double>(14, theoMid / 1.06 * 0.12);
			else if (theoMid < 500 * 1.05) maxSpread = max<double>(24, theoMid / 1.05 * 0.10);
			else if (theoMid < 1000 * 1.04) maxSpread = max<double>(50, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(80, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 100 * 1.06) maxSpread = max<double>(8, theoMid / 1.06 * 0.12);
			else if (theoMid < 200 * 1.05) maxSpread = max<double>(12, theoMid / 1.05 * 0.10);
			else if (theoMid < 500 * 1.04) maxSpread = max<double>(20, theoMid / 1.04 * 0.08);
			else if (theoMid < 1000 * 1.03) maxSpread = max<double>(40, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(60, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "SR"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(6, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 350 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 500 * 1.04) maxSpread = max<double>(35, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(40, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(4, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 350 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 500 * 1.03) maxSpread = max<double>(28, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(30, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "TA"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(5, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 350 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 500 * 1.04) maxSpread = max<double>(35, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(40, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(4, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 350 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 500 * 1.03) maxSpread = max<double>(28, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(30, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "MA"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(5, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 250 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 400 * 1.04) maxSpread = max<double>(25, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(32, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(3, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 250 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 400 * 1.03) maxSpread = max<double>(20, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(24, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "RM"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(5, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 250 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 400 * 1.04) maxSpread = max<double>(25, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(32, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(3, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 250 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 400 * 1.03) maxSpread = max<double>(20, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(24, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "ZC"))
	{
		if (isResponding_)
		{
			if (theoMid < 10 * 1.07) maxSpread = max<double>(0.8, theoMid / 1.07 * 0.14);
			else if (theoMid < 20 * 1.06) maxSpread = max<double>(1.4, theoMid / 1.06 * 0.12);
			else if (theoMid < 40 * 1.05) maxSpread = max<double>(2.4, theoMid / 1.05 * 0.10);
			else if (theoMid < 70 * 1.04) maxSpread = max<double>(4.0, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(5.6, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 10 * 1.06) maxSpread = max<double>(0.6, theoMid / 1.06 * 0.12);
			else if (theoMid < 20 * 1.05) maxSpread = max<double>(1.2, theoMid / 1.05 * 0.10);
			else if (theoMid < 40 * 1.04) maxSpread = max<double>(2.0, theoMid / 1.04 * 0.08);
			else if (theoMid < 70 * 1.03) maxSpread = max<double>(3.2, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(4.2, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "OI"))
	{
		if (isResponding_)
		{
			if (theoMid < 150 * 1.07) maxSpread = max<double>(15, theoMid / 1.07 * 0.14);
			else if (theoMid < 300 * 1.06) maxSpread = max<double>(21, theoMid / 1.06 * 0.12);
			else if (theoMid < 600 * 1.05) maxSpread = max<double>(36, theoMid / 1.05 * 0.10);
			else if (theoMid < 1200 * 1.04) maxSpread = max<double>(60, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(96, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 150 * 1.06) maxSpread = max<double>(10, theoMid / 1.06 * 0.12);
			else if (theoMid < 300 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 600 * 1.04) maxSpread = max<double>(30, theoMid / 1.04 * 0.08);
			else if (theoMid < 1200 * 1.03) maxSpread = max<double>(48, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(72, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "PK"))
	{
		if (isResponding_)
		{
			if (theoMid < 100 * 1.07) maxSpread = max<double>(10, theoMid / 1.07 * 0.14);
			else if (theoMid < 200 * 1.06) maxSpread = max<double>(14, theoMid / 1.06 * 0.12);
			else if (theoMid < 400 * 1.05) maxSpread = max<double>(24, theoMid / 1.05 * 0.10);
			else if (theoMid < 800 * 1.04) maxSpread = max<double>(40, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(64, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 100 * 1.06) maxSpread = max<double>(8, theoMid / 1.06 * 0.12);
			else if (theoMid < 200 * 1.05) maxSpread = max<double>(12, theoMid / 1.05 * 0.10);
			else if (theoMid < 400 * 1.04) maxSpread = max<double>(20, theoMid / 1.04 * 0.08);
			else if (theoMid < 800 * 1.03) maxSpread = max<double>(32, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(48, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "PX"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(5, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 350 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 500 * 1.04) maxSpread = max<double>(35, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(40, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(4, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 350 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 500 * 1.03) maxSpread = max<double>(28, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(30, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "SH"))
	{
		if (isResponding_)
		{
			if (theoMid < 50 * 1.07) maxSpread = max<double>(5, theoMid / 1.07 * 0.14);
			else if (theoMid < 150 * 1.06) maxSpread = max<double>(7, theoMid / 1.06 * 0.12);
			else if (theoMid < 250 * 1.05) maxSpread = max<double>(18, theoMid / 1.05 * 0.10);
			else if (theoMid < 400 * 1.04) maxSpread = max<double>(25, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(32, theoMid / 1.03 * 0.06);
		}
		else
		{
			if (theoMid < 50 * 1.06) maxSpread = max<double>(3, theoMid / 1.06 * 0.12);
			else if (theoMid < 150 * 1.05) maxSpread = max<double>(6, theoMid / 1.05 * 0.10);
			else if (theoMid < 250 * 1.04) maxSpread = max<double>(15, theoMid / 1.04 * 0.08);
			else if (theoMid < 400 * 1.03) maxSpread = max<double>(20, theoMid / 1.03 * 0.06);
			else maxSpread = max<double>(24, theoMid / 1.02 * 0.04);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "ru"))
	{
		if (isResponding_)
		{
			if (theoMid < 500 * 1.07) maxSpread = max<double>(20, theoMid / 1.07 * 0.14);
			else if (theoMid < 1500 * 1.06) maxSpread = max<double>(70, theoMid / 1.06 * 0.12);
			else maxSpread = max<double>(180, theoMid / 1.05 * 0.10);
		}
		else
		{
			if (theoMid < 500 * 1.07) maxSpread = max<double>(20, theoMid / 1.07 * 0.14);
			else if (theoMid < 1500 * 1.06) maxSpread = max<double>(70, theoMid / 1.06 * 0.12);
			else maxSpread = max<double>(180, theoMid / 1.05 * 0.10);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "au"))
	{
		if (isResponding_)
		{
			if (theoMid < 5 * 1.07) maxSpread = max<double>(0.3, theoMid / 1.07 * 0.14);
			else if (theoMid < 20 * 1.06) maxSpread = max<double>(0.7, theoMid / 1.06 * 0.12);
			else maxSpread = max<double>(2.4, theoMid / 1.05 * 0.10);
		}
		else
		{
			if (theoMid < 5 * 1.06) maxSpread = max<double>(0.2, theoMid / 1.06 * 0.12);
			else if (theoMid < 20 * 1.05) maxSpread = max<double>(0.6, theoMid / 1.05 * 0.10);
			else maxSpread = max<double>(2., theoMid / 1.04 * 0.08);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "ag"))
	{
		if (isResponding_)
		{
			if (theoMid < 100 * 1.07) maxSpread = max<double>(8, theoMid / 1.07 * 0.14);
			else if (theoMid < 300 * 1.06) maxSpread = max<double>(14, theoMid / 1.06 * 0.12);
			else maxSpread = max<double>(36, theoMid / 1.05 * 0.10);
		}
		else
		{
			if (theoMid < 100 * 1.05) maxSpread = max<double>(5, theoMid / 1.05 * 0.10);
			else if (theoMid < 300 * 1.04) maxSpread = max<double>(10, theoMid / 1.04 * 0.08);
			else maxSpread = max<double>(24, theoMid / 1.03 * 0.06);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "sc"))
	{
		if (isResponding_)
		{
			if (theoMid < 10 * 1.07) maxSpread = max<double>(0.8, theoMid / 1.07 * 0.14);
			else if (theoMid < 30 * 1.06) maxSpread = max<double>(1.4, theoMid / 1.06 * 0.12);
			else maxSpread = max<double>(3.6, theoMid / 1.05 * 0.10);
		}
		else
		{
			if (theoMid < 10 * 1.06) maxSpread = max<double>(0.5, theoMid / 1.06 * 0.12);
			else if (theoMid < 30 * 1.05) maxSpread = max<double>(1.2, theoMid / 1.05 * 0.10);
			else maxSpread = max<double>(3., theoMid / 1.04 * 0.08);
		}
	}
	else if (!strcmp(instrument_.underlyingId, "c"))
	{
		noBidObligationAsk = 2;
		if (isResponding_)
		{
			if (theoMid - 2 < 0) maxSpread = 4;
			else if (theoMid - 2 < 50 || theoMid / 1.08 < 50) maxSpread = max<double>(4, ((theoMid / 1.08) * 0.16));
			else if (theoMid - 4 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 4 < 150 || theoMid / 1.05 < 150) maxSpread = max<double>(8, ((theoMid / 1.05) * 0.1));
			else if (theoMid - 7.5 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(15, ((theoMid / 1.04) * 0.08));
		}
		else
		{
			if (theoMid - 1.5 < 0) maxSpread = 3;
			else if (theoMid - 1.5 < 50 || theoMid / 1.05 < 50) maxSpread = max<double>(3, ((theoMid / 1.05) * 0.1));
			else if (theoMid - 2.5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.5 < 150 || theoMid / 1.03 < 150) maxSpread = max<double>(5, ((theoMid / 1.03) * 0.06));
			else if (theoMid - 4.5 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(9, ((theoMid / 1.02) * 0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "y"))
	{
		noBidObligationAsk = 5;
		if (isResponding_)
		{
			if (theoMid - 15 < 0) maxSpread = 30;
			else if (theoMid - 15 < 300 || theoMid / 1.06 < 300) maxSpread = max<double>(30, ((theoMid / 1.06) * 0.12));
			else if (theoMid - 18 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 18 < 600 || theoMid / 1.04 < 600) maxSpread = max<double>(36, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 24 < 600) maxSpread = 2 * (theoMid - 600);
			else maxSpread = max<double>(48, ((theoMid / 1.03) * 0.06));
		}
		else
		{
			if (theoMid - 7.5 < 0) maxSpread = 15;
			else if (theoMid - 7.5 < 300 || theoMid / 1.06 < 300) maxSpread = max<double>(15, ((theoMid / 1.03) * 0.06));
			else if (theoMid - 9 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 9 < 600 || theoMid / 1.04 < 600) maxSpread = max<double>(18, ((theoMid / 1.02) * 0.04));
			else if (theoMid - 12 < 600) maxSpread = 2 * (theoMid - 600);
			else maxSpread = max<double>(24, ((theoMid / 1.015) * 0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "a"))
	{
		noBidObligationAsk = 5;
		if (isResponding_)
		{
			if (theoMid - 10 < 0) maxSpread = 20;
			else if (theoMid - 10 < 150 || theoMid / 1.08 < 150) maxSpread = max<double>(20, ((theoMid / 1.08) * 0.16));
			else if (theoMid - 12 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 12 < 400 || theoMid / 1.05 < 400) maxSpread = max<double>(24, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 20 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(40, ((theoMid / 1.04) * 0.08));
		}
		else
		{
			if (theoMid - 5 < 0) maxSpread = 10;
			else if (theoMid - 5 < 150 || theoMid / 1.04 < 150) maxSpread = max<double>(10, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 6 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 6 < 400 || theoMid / 1.05 < 400) maxSpread = max<double>(12, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 10 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(20, ((theoMid / 1.02) * 0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "b"))
	{
		noBidObligationAsk = 5;
		if (isResponding_)
		{
			if (theoMid - 10 < 0) maxSpread = 20;
			else if (theoMid - 10 < 100 || theoMid / 1.11 < 100) maxSpread = max<double>(20, ((theoMid / 1.11) * 0.22));
			else if (theoMid - 11 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 11 < 300 || theoMid / 1.06 < 300) maxSpread = max<double>(22, ((theoMid / 1.06) * 0.12));
			else if (theoMid - 18 < 300) maxSpread = 2 * (theoMid - 300);
			else maxSpread = max<double>(36, ((theoMid / 1.055) * 0.11));
		}
		else
		{
			if (theoMid - 5 < 0) maxSpread = 10;
			else if (theoMid - 5 < 100 || theoMid / 1.06 < 100) maxSpread = max<double>(10, ((theoMid / 1.06) * 0.12));
			else if (theoMid - 6 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 6 < 300 || theoMid / 1.035 < 300) maxSpread = max<double>(12, ((theoMid / 1.035) * 0.07));
			else if (theoMid - 10.5 < 300) maxSpread = 2 * (theoMid - 300);
			else maxSpread = max<double>(21, ((theoMid / 1.03) * 0.06));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "l"))// 聚乙烯
	{
		noBidObligationAsk = 2;
		if (isResponding_)
		{
			if (theoMid - 12 < 0) maxSpread = 24;
			else if (theoMid - 12 < 200 || theoMid / 1.08 < 200) maxSpread = max<double>(24, ((theoMid / 1.08) * 0.16));
			else if (theoMid - 16 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 16 < 400 || theoMid / 1.05 < 400) maxSpread = max<double>(32, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 24 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(48, ((theoMid / 1.03) * 0.06));
		}
		else
		{
			if (theoMid - 6 < 0) maxSpread = 12;
			else if (theoMid - 6 < 200 || theoMid / 1.04 < 200) maxSpread = max<double>(12, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 8 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 8 < 400 || theoMid / 1.025 < 400) maxSpread = max<double>(16, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 12 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(24, ((theoMid / 1.015) * 0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "v"))// 聚氯乙烯
	{
		noBidObligationAsk = 5;
		if (isResponding_)
		{
			if (theoMid - 10 < 0) maxSpread = 20;
			else if (theoMid - 10 < 200 || theoMid / 1.10 < 200) maxSpread = max<double>(20, ((theoMid / 1.10) * 0.20));
			else if (theoMid - 20 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 20 < 500 || theoMid / 1.05 < 500) maxSpread = max<double>(40, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 25 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = max<double>(50, ((theoMid / 1.04) * 0.08));
		}
		else
		{
			if (theoMid - 7.5 < 0) maxSpread = 15;
			else if (theoMid - 7.5 < 200 || theoMid / 1.05 < 200) maxSpread = max<double>(15, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 10 < 500 || theoMid / 1.025 < 500) maxSpread = max<double>(20, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 12.5 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = max<double>(25, ((theoMid / 1.02) * 0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "si"))// 工业硅
	{
		noBidObligationAsk = 10;
		if (isResponding_)
		{
			if (theoMid - 12.5 < 0) maxSpread = 25;
			else if (theoMid - 12.5 < 500 || theoMid / 1.06 < 500) maxSpread = max<double>(25, ((theoMid / 1.06) * 0.12));
			else if (theoMid - 30 < 500) maxSpread = 2 * (theoMid - 500);
			else if (theoMid - 30 < 1500 || theoMid / 1.035 < 1500) maxSpread = max<double>(60, ((theoMid / 1.035) * 0.07));
			else if (theoMid - 52.5 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = max<double>(105, ((theoMid / 1.025) * 0.05));
		}
		else
		{
			if (theoMid - 7.5 < 0) maxSpread = 15;
			else if (theoMid - 7.5 < 500 || theoMid / 1.04 < 500) maxSpread = max<double>(15, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 20 < 500) maxSpread = 2 * (theoMid - 500);
			else if (theoMid - 20 < 500 || theoMid / 1.025 < 500) maxSpread = max<double>(40, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 37.5 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = max<double>(75, ((theoMid / 1.02) * 0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "pp"))// 聚丙烯
	{
		noBidObligationAsk = 5;
		if (isResponding_)
		{
			if (theoMid - 8.5 < 0) maxSpread = 17;
			else if (theoMid - 8.5 < 200 || theoMid / 1.05 < 200) maxSpread = max<double>(17, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 10 < 500 || theoMid / 1.03 < 500) maxSpread = max<double>(20, ((theoMid / 1.03) * 0.06));
			else if (theoMid - 15 < 500) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(30, ((theoMid / 1.02) * 0.04));
		}
		else
		{
			if (theoMid - 6 < 0) maxSpread = 12;
			else if (theoMid - 6 < 200 || theoMid / 1.035 < 200) maxSpread = max<double>(12, ((theoMid / 1.035) * 0.07));
			else if (theoMid - 7 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 7 < 500 || theoMid / 1.02 < 500) maxSpread = max<double>(14, ((theoMid / 1.02) * 0.04));
			else if (theoMid - 10 < 500) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(20, ((theoMid / 1.015) * 0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "i"))
	{
		noBidObligationAsk = 1;
		if (isResponding_)
		{
			if (theoMid - 2 < 0) maxSpread = 4;
			else if (theoMid - 2 < 50 || theoMid / 1.06 < 50) maxSpread = max<double>(4, ((theoMid / 1.06) * 0.12));
			else if (theoMid - 3 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 3 < 150 || theoMid / 1.04 < 150) maxSpread = max<double>(6, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 6 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(12, ((theoMid / 1.02) * 0.04));
		}
		else
		{
			if (theoMid - 0.75 < 0) maxSpread = 1.5;
			else if (theoMid - 0.75 < 50 || theoMid / 1.025 < 50) maxSpread = max<double>(1.5, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 1.25 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 1.25 < 150 || theoMid / 1.02 < 150) maxSpread = max<double>(2.5, ((theoMid / 1.02) * 0.04));
			else if (theoMid - 3 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(6, ((theoMid / 1.01) * 0.02));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "pg"))
	{
		noBidObligationAsk = 2;
		if (isResponding_)
		{
			if (theoMid - 12 < 0) maxSpread = 24;
			else if (theoMid - 12 < 200 || theoMid / 1.07 < 200) maxSpread = max<double>(24, ((theoMid / 1.07) * 0.14));
			else if (theoMid - 14 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 14 < 400 || theoMid / 1.05 < 400) maxSpread = max<double>(28, ((theoMid / 1.05) * 0.10));
			else if (theoMid - 20 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(40, ((theoMid / 1.04) * 0.08));
		}
		else
		{
			if (theoMid - 6 < 0) maxSpread = 12;
			else if (theoMid - 6 < 200 || theoMid / 1.04 < 200) maxSpread = max<double>(12, ((theoMid / 1.04) * 0.08));
			else if (theoMid - 8 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 8 < 400 || theoMid / 1.025 < 400) maxSpread = max<double>(16, ((theoMid / 1.025) * 0.05));
			else if (theoMid - 10 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(20, ((theoMid / 1.015) * 0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "p"))// 棕榈油
	{
		noBidObligationAsk = 2;
		if (isResponding_)
		{
			if (theoMid - 12 < 0) maxSpread = 24;
			else if (theoMid - 12 < 300 || theoMid / 1.055 < 300) maxSpread = max<double>(24, ((theoMid / 1.055) * 0.11));
			else if (theoMid - 16.5 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 16.5 < 750 || theoMid / 1.03 < 750) maxSpread = max<double>(33, ((theoMid / 1.03) * 0.06));
			else if (theoMid - 22.5 < 750) maxSpread = 2 * (theoMid - 750);
			else maxSpread = max<double>(45, ((theoMid / 1.025) * 0.05));
		}
		else
		{
			if (theoMid - 6 < 0) maxSpread = 12;
			else if (theoMid - 6 < 300 || theoMid / 1.03 < 300) maxSpread = max<double>(12, ((theoMid / 1.03) * 0.06));
			else if (theoMid - 9 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 9 < 750 || theoMid / 1.015 < 750) maxSpread = max<double>(18, ((theoMid / 1.015) * 0.03));
			else if (theoMid - 11.25 < 750) maxSpread = 2 * (theoMid - 750);
			else maxSpread = max<double>(22.5, ((theoMid / 1.01) * 0.02));
		}
	}

	return make_pair(maxSpread, noBidObligationAsk);
}

pair<optional<double>, optional<double>> OptionPricingUtility::getMaxSpreadPrice(Instrument const& instrument_, int level_)
{
	auto theoMid = instrument_.suggestedMidPrice;
	if (theoMid == numeric_limits<double>::lowest())
	{
		return { nullopt, nullopt };
	}

	auto [maxSpread, noBidObligationAsk] = getMaxSpreadFromTheoMid(instrument_, theoMid);
	if (!maxSpread)
	{
		return { nullopt, nullopt };
	}

	double theoMaxObligationBid = theoMid - 0.5 * *maxSpread;
	double theoMaxObligationAsk = theoMid + 0.5 * *maxSpread;
	if (noBidObligationAsk && theoMaxObligationAsk <= *noBidObligationAsk)
	{
		return { nullopt, theoMaxObligationAsk };
	}
	else
	{
		double lowerLimit = instrument_.lowerLimit;
		if (theoMaxObligationBid < lowerLimit && theoMid > lowerLimit)
		{
			theoMaxObligationBid = lowerLimit;
			theoMaxObligationAsk = theoMaxObligationBid + *maxSpread;
		}
		return { theoMaxObligationBid, theoMaxObligationAsk };
	}
}

// 商品新增
bool OptionPricingUtility::isObligationOK(Instrument const& instrument_, int level_, bool isDynamic_)
{
	if (instrument_.instrumentType == InstrumentType::Options)
	{
		auto bid_ = instrument_.suggestedBidPrice[level_];
		auto ask_ = instrument_.suggestedAskPrice[level_];
		auto halfTick = 0.5 * instrument_.minimumTick;
		bool isResponding_ = false;
		if ((instrument_.exchangeId == ExchangeId::DCE || instrument_.exchangeId == ExchangeId::GFEX) && instrument_.pExpiry)
		{
			isResponding_ = !(instrument_.pExpiry->isMainExpiry);
		}
		else
		{
			isResponding_ = instrument_.isOnlyResponding;
		}
		if (!strcmp(instrument_.underlyingId, "SR"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(6, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(35, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(40, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(4, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(28, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(30, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "CF"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 100) return spread < max<double>(12, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 200) return spread < max<double>(14, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(24, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 1000) return spread < max<double>(50, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(80, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 100) return spread < max<double>(8, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 200) return spread < max<double>(12, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(20, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 1000) return spread < max<double>(40, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(60, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "TA"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(5, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(35, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(40, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(4, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(28, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(30, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "MA"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(5, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(25, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(32, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(3, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(20, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(24, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "RM"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(5, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(25, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(32, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(3, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(20, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(24, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "ZC"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 10) return spread < max<double>(0.8, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 20) return spread < max<double>(1.4, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 40) return spread < max<double>(2.4, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 70) return spread < max<double>(4.0, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(5.6, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 10) return spread < max<double>(0.6, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 20) return spread < max<double>(1.2, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 40) return spread < max<double>(2.0, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 70) return spread < max<double>(3.2, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(4.2, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "OI"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 150) return spread < max<double>(15, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 300) return spread < max<double>(21, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 600) return spread < max<double>(36, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 1200) return spread < max<double>(60, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(96, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 150) return spread < max<double>(10, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 300) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 600) return spread < max<double>(30, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 1200) return spread < max<double>(48, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(72, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "PK"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 100) return spread < max<double>(10, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 200) return spread < max<double>(14, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(24, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 800) return spread < max<double>(40, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(64, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 100) return spread < max<double>(8, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 200) return spread < max<double>(12, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(20, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 800) return spread < max<double>(32, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(48, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "PX"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(5, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(35, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(40, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(4, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 350) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 500) return spread < max<double>(28, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(30, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "SH"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = *bid_;
			double askPrice = *ask_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < max<double>(5, bidPrice * 0.14) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(7, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(18, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(25, bidPrice * 0.08) + halfTick;
				else return spread < max<double>(32, bidPrice * 0.06) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < max<double>(3, bidPrice * 0.12) + halfTick;
				else if (bidPrice < 150) return spread < max<double>(6, bidPrice * 0.10) + halfTick;
				else if (bidPrice < 250) return spread < max<double>(15, bidPrice * 0.08) + halfTick;
				else if (bidPrice < 400) return spread < max<double>(20, bidPrice * 0.06) + halfTick;
				else return spread < max<double>(24, bidPrice * 0.04) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "ru"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 500) return spread < std::max<double>(20, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 1500) return spread < std::max<double>(70, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(180, 0.1 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 500) return spread < std::max<double>(20, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 1500) return spread < std::max<double>(70, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(180, 0.1 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "au"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 5) return spread < std::max<double>(0.3, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 20) return spread < std::max<double>(0.7, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(2.4, 0.1 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 5) return spread < std::max<double>(0.2, 0.12 * bidPrice) + halfTick;
				else if (bidPrice < 20) return spread < std::max<double>(0.6, 0.10 * bidPrice) + halfTick;
				else return spread < std::max<double>(2., 0.08 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "ag"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 100) return spread < std::max<double>(8, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 300) return spread < std::max<double>(14, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(36, 0.1 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 100) return spread < std::max<double>(5, 0.10 * bidPrice) + halfTick;
				else if (bidPrice < 300) return spread < std::max<double>(10, 0.08 * bidPrice) + halfTick;
				else return spread < std::max<double>(24, 0.06 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "sc"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 10) return spread < std::max<double>(0.8, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 30) return spread < std::max<double>(1.4, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(3.6, 0.1 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 10) return spread < std::max<double>(0.5, 0.12 * bidPrice) + halfTick;
				else if (bidPrice < 30) return spread < std::max<double>(1.2, 0.1 * bidPrice) + halfTick;
				else return spread < std::max<double>(3, 0.08 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "c"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < std::max<double>(4, 0.16 * bidPrice) + halfTick;
				else if (bidPrice < 150) return spread < std::max<double>(8, 0.10 * bidPrice) + halfTick;
				else return spread < std::max<double>(15, 0.08 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < std::max<double>(3, 0.1 * bidPrice) + halfTick;
				else if (bidPrice < 150) return spread < std::max<double>(5, 0.06 * bidPrice) + halfTick;
				else return spread < std::max<double>(9, 0.04 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "y"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 5) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 300) return spread < std::max<double>(30, 0.12 * bidPrice) + halfTick;
				else if (bidPrice < 600) return spread < std::max<double>(36, 0.08 * bidPrice) + halfTick;
				else return spread < std::max<double>(48, 0.06 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 300) return spread < std::max<double>(15, 0.06 * bidPrice) + halfTick;
				else if (bidPrice < 600) return spread < std::max<double>(18, 0.04 * bidPrice) + halfTick;
				else return spread < std::max<double>(24, 0.03 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "si"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 10) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 500) return spread <= std::max<double>(25, 0.12 * bidPrice);
				else if (bidPrice < 1500) return spread <= std::max<double>(60, 0.07 * bidPrice);
				else return spread <= std::max<double>(105, 0.05 * bidPrice);
			}
			else
			{
				if (bidPrice < 500) return spread <= std::max<double>(15, 0.08 * bidPrice);
				else if (bidPrice < 1500) return spread <= std::max<double>(40, 0.05 * bidPrice);
				else return spread <= std::max<double>(75, 0.04 * bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "a"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 5) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 150) return spread < std::max<double>(20, 0.16 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(24, 0.10 * bidPrice) + halfTick;
				else return spread < std::max<double>(40, 0.08 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 150) return spread < std::max<double>(10, 0.08 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(12, 0.05 * bidPrice) + halfTick;
				else return spread < std::max<double>(20, 0.04 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "b"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 5) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 100) return spread < std::max<double>(20, 0.22 * bidPrice) + halfTick;
				else if (bidPrice < 300) return spread < std::max<double>(22, 0.12 * bidPrice) + halfTick;
				else return spread < std::max<double>(36, 0.11 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 100) return spread < std::max<double>(10, 0.12 * bidPrice) + halfTick;
				else if (bidPrice < 300) return spread < std::max<double>(12, 0.07 * bidPrice) + halfTick;
				else return spread < std::max<double>(21, 0.06 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "l"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 200) return spread < std::max<double>(24, 0.16 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(32, 0.1 * bidPrice) + halfTick;
				else return spread < std::max<double>(48, 0.06 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 200) return spread < std::max<double>(12, 0.08 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(16, 0.05 * bidPrice) + halfTick;
				else return spread < std::max<double>(24, 0.03 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "v"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 5) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 200) return spread < std::max<double>(20, 0.20 * bidPrice) + halfTick;
				else if (bidPrice < 500) return spread < std::max<double>(40, 0.10 * bidPrice) + halfTick;
				else return spread < std::max<double>(50, 0.08 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 200) return spread < std::max<double>(15, 0.10 * bidPrice) + halfTick;
				else if (bidPrice < 500) return spread < std::max<double>(20, 0.05 * bidPrice) + halfTick;
				else return spread < std::max<double>(25, 0.04 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "pp"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 5) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 200) return spread < std::max<double>(17, 0.10 * bidPrice) + halfTick;
				else if (bidPrice < 500) return spread < std::max<double>(20, 0.06 * bidPrice) + halfTick;
				else return spread < std::max<double>(30, 0.04 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 200) return spread < std::max<double>(12, 0.07 * bidPrice) + halfTick;
				else if (bidPrice < 500) return spread < std::max<double>(14, 0.04 * bidPrice) + halfTick;
				else return spread < std::max<double>(20, 0.03 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "i"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 1) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 50) return spread < std::max<double>(4, 0.12 * bidPrice) + halfTick;
				else if (bidPrice < 150) return spread < std::max<double>(6, 0.08 * bidPrice) + halfTick;
				else return spread < std::max<double>(12, 0.04 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 50) return spread < std::max<double>(1.5, 0.05 * bidPrice) + halfTick;
				else if (bidPrice < 150) return spread < std::max<double>(2.5, 0.04 * bidPrice) + halfTick;
				else return spread < std::max<double>(6, 0.02 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "pg"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 200) return spread < std::max<double>(24, 0.14 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(28, 0.10 * bidPrice) + halfTick;
				else return spread < std::max<double>(40, 0.08 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 200) return spread < std::max<double>(12, 0.08 * bidPrice) + halfTick;
				else if (bidPrice < 400) return spread < std::max<double>(16, 0.05 * bidPrice) + halfTick;
				else return spread < std::max<double>(20, 0.03 * bidPrice) + halfTick;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "p"))// 棕榈油
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = *ask_;
			if (askPrice <= 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = *bid_;
			double spread = askPrice - bidPrice;
			if (isResponding_)
			{
				if (bidPrice < 300) return spread < std::max<double>(24, 0.11 * bidPrice) + halfTick;
				else if (bidPrice < 750) return spread < std::max<double>(33, 0.06 * bidPrice) + halfTick;
				else return spread < std::max<double>(45, 0.05 * bidPrice) + halfTick;
			}
			else
			{
				if (bidPrice < 300) return spread < std::max<double>(12, 0.06 * bidPrice) + halfTick;
				else if (bidPrice < 750) return spread < std::max<double>(18, 0.03 * bidPrice) + halfTick;
				else return spread < std::max<double>(22.5, 0.02 * bidPrice) + halfTick;
			}
		}
		else
		{
			return true;
		}
	}
	else if (instrument_.instrumentType == InstrumentType::Futures)
	{
		if (FUTURE_OBLIGATION_MAP.find(instrument_.instrumentId) != FUTURE_OBLIGATION_MAP.end())
		{
			auto& futureObligation = FUTURE_OBLIGATION_MAP[instrument_.instrumentId];

			int tick = instrument_.minimumTick;
			auto bid_ = instrument_.suggestedBidPrice[level_];
			auto ask_ = instrument_.suggestedAskPrice[level_];
			if (!bid_ || !ask_) return false;
			PriceType spread = *ask_ - *bid_;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			int bidVolume = instrument_.bidVolume[level_];
			int askVolume = instrument_.askVolume[level_];
			// if (auto& pStrategy = instrument_.pStrategy[level_];
			// 	pStrategy && pStrategy->getTypeId() == StrategyTypeId::FUTURE_MARKETMAKING_STRATEGY && level_ == 0)
			// {
			// 	if (instrument_.bidSideStatus[1] == OrderStatus::EXCHANGE_ORDER)
			// 	{
			// 		bidVolume += instrument_.bidVolume[1];
			// 	}
			// 	if (instrument_.askSideStatus[1] == OrderStatus::EXCHANGE_ORDER)
			// 	{
			// 		askVolume += instrument_.askVolume[1];
			// 	}
			// }

			if (bidVolume < futureObligation.minVolume || askVolume < futureObligation.minVolume) return false;
			return spread <= futureObligation.maxTick * tick;
		}
		else
		{
			return false;
		}
	}
	else
	{
		return true;
	}
}

inline double OptionPricingUtility::cumNormDist(double x)
{
	return 0.5 + 0.5 * erf(M_SQRT1_2 * x);
}

//VANNA
//ref: P75
double OptionPricingUtility::getVanna(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	if (sig < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dsig = epsilon * sig;
	double deltah = getDelta(isCall, S, X, r, T, sig + dsig, pricingModel);
	double deltal = getDelta(isCall, S, X, r, T, sig - dsig, pricingModel);
	return 0.01 * (deltah - deltal) / (2.0 * dsig);
}

//WEEZU
//ref: P76
double OptionPricingUtility::getVomma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	if (sig < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dsig = epsilon * sig;
	double vegah = getVega(S, X, r, T, sig + dsig, pricingModel);
	double vegal = getVega(S, X, r, T, sig - dsig, pricingModel);
	return 0.01 * (vegah - vegal) / (2 * dsig);
}

//CHARM
//ref: P74
double OptionPricingUtility::getCharm(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	//dt is t(1)
	double deltah = 0.;
	if (T > dt) {
		deltah = getDelta(isCall, S, X, r, T - dt, sig, pricingModel);
	} else if ((T <= dt) && (T > TimeService::getInstance().getLastTradeDayTBench(30))) {
		deltah = getDelta(isCall, S, X, r, TimeService::getInstance().getLastTradeDayTBench(30), sig, pricingModel);
	} else {
		return 0.;
	}
	double deltal = getDelta(isCall, S, X, r, T, sig, pricingModel);
	return deltah - deltal;
}

double OptionPricingUtility::getVeta(double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	//dt is t(1)
	double vegah = getVega(S, X, r, T - dt, sig, pricingModel);
	double vegal = getVega(S, X, r, T, sig, pricingModel);
	return vegah - vegal;
}

double OptionPricingUtility::getRho(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dr = epsilon;
	double pih = getTheoreticalPrice(isCall, S, X, r + dr, T, sig, pricingModel);
	double pil = getTheoreticalPrice(isCall, S, X, r - dr, T, sig, pricingModel);
	return 0.01 * (pih - pil) / (2.0 * dr);
}

//COLOR
//ref: P75
double OptionPricingUtility::getColor(double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	//dt is t(1)
	double gammah = getGamma(S, X, r, T - dt, sig, pricingModel);
	double gammal = getGamma(S, X, r, T, sig, pricingModel);
	return gammah - gammal;
}

double OptionPricingUtility::getSpeed(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
	if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0.;
	double dS = epsilon * S;
	double gammah = getGamma(S + dS, X, r, T, sig, pricingModel);
	double gammal = getGamma(S - dS, X, r, T, sig, pricingModel);
	return (gammah - gammal) / (2.0 * dS);
}

double OptionPricingUtility::getVanna(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getVanna(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getVanna(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getVomma(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getVomma(getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getVomma(getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getCharm(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getCharm(ins.isCall, getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getCharm(ins.isCall, getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getVeta(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getVeta(getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getVeta(getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getRho(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getRho(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getRho(ins.isCall, getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getColor(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getColor(getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getColor(getS0(ins), getX(ins), getR(ins), TimeService::getInstance().daysToT(1), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getSpeed(Instrument const& ins, bool useHedgeVol)
{
	switch (ins.instrumentType)
	{
	case InstrumentType::Options:
		if (!ins.pExpiry) return NAN;
		if (useHedgeVol)
			return getSpeed(getS0(ins), getX(ins), getR(ins), getT(ins), ins.hedgeVolatility, ins.pExpiry->optionPricingModel);
		else
			return getSpeed(getS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility, ins.pExpiry->optionPricingModel);
	default:
		return 0;
	}
}

double OptionPricingUtility::getVolAndSChangeConditionTheoreticalPrice(Instrument const& instrument_, double volChange_, double SChange_)
{
	switch (instrument_.instrumentType)
	{
	case InstrumentType::Options:
	{
		if (!instrument_.pExpiry) return NAN;
		auto callPutType = instrument_.isCall;
		auto S = getS0(instrument_) * (1.0 + SChange_);
		auto X = getX(instrument_);
		auto R = getR(instrument_);
		auto T = getT(instrument_);
		auto vol = instrument_.theoreticalVolatility + volChange_;
		return OptionPricingUtility::getTheoreticalPrice(callPutType, S, X, R, T, vol > 0 ? vol : 0.0, instrument_.pExpiry->optionPricingModel);
	}
	break;
	case InstrumentType::Futures:
	case InstrumentType::ETF:
	case InstrumentType::Stock:
		return getS0(instrument_) * (1.0 + SChange_);
	default:
		return 0;
	}
}

//dev新增
double OptionPricingUtility::daysToT(int day)
{
    return (double)day / 252.;
}

double OptionPricingUtility::getS0(const Instrument &ins)
{
    if (Expiry* pExpiry = ins.pExpiry; pExpiry)
    {
		if (!RISK_FUTURE_MODE)
		{
			// 期权做市 包含期货和期权
			// 对于期权来说 返回的期限的理论价 包含了基差信息
			return pExpiry->theoreticalPrice;
		}
		else
		{
			// 对于期货来说 返回的是标的的价格-也就是base的价格
			return ins.suggestedMidPrice - pExpiry->baseOffset;
		}
    }
    else
    {
        return NAN;
    }
}

PriceType OptionPricingUtility::getMidPrice(Instrument const& instrument)
{
    if (instrument.pMarketData)
    {
        PriceType bid = instrument.pMarketData->bids[0]->price;
        PriceType ask = instrument.pMarketData->asks[0]->price;
        PriceType last = instrument.pMarketData->lastPrice;
        if (instrument.pMarketData->tradedVolume != 0)
        {
            if (instrument.pMarketData->bids[0]->volume != 0 && instrument.pMarketData->asks[0]->volume != 0)
                return min<PriceType>(max<PriceType>(last, bid), ask);
            else if (instrument.pMarketData->bids[0]->volume != 0)
                return max<PriceType>(last, bid);
            else if (instrument.pMarketData->asks[0]->volume != 0)
                return min<PriceType>(last, ask);
            else
                return last;
        }
        else
        {
            if (instrument.pMarketData->bids[0]->volume != 0 && instrument.pMarketData->asks[0]->volume != 0)
                return (bid + ask) * 0.5;
            else if (instrument.pMarketData->bids[0]->volume != 0)
                return bid;
            else if (instrument.pMarketData->asks[0]->volume != 0)
                return ask;
            else
                return NAN;
        }
    }
    else
    {
        return NAN;
    }
}

double OptionPricingUtility::getTheoreticalPrice(Instrument const& instrument_)
{
    switch(instrument_.instrumentType)
    {
        case InstrumentType::Options:
            if (auto pExpiry = instrument_.pExpiry; pExpiry)
            {
                auto callPutType = instrument_.isCall;
                auto S = getS0(instrument_);
                auto X = getX(instrument_);
                auto R = getR(instrument_);
                auto T = getT(instrument_);
                auto vol = instrument_.theoreticalVolatility;
                return OptionPricingUtility::getTheoreticalPrice(callPutType, S, X, R, T, vol, pExpiry->optionPricingModel);
            }
            break;
        case InstrumentType::Futures:
        case InstrumentType::ETF:
        case InstrumentType::Stock:
            return getS0(instrument_);
        default:
            return 0;
    }
    return NAN;
}
//dev新增end
