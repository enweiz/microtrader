#include "OptionPricingUtility.h"
#include "functions.h"
#include "YieldCurveManager.h"
#include "IInstrumentConsolidator.h"
#include "TradingTimeManager.h"
#include "Strategy.h"

#include <map>
#include <limits>
#include <chrono>
#include <cassert>
#include <fstream>

using namespace std;
using namespace std::chrono;
using namespace date;

const double ONE_DIVIDE_SQRT2PI = 0.5 * M_2_SQRTPI * M_SQRT1_2; // 1/sqrt(2*pi)
static bool _startTimeInitFlag = false;
static ExpiryDateType _startTimeOfDay;
static set<ExpiryDateType> _holidays;
static map<ExpiryDateType, pair<int, int>> _interdaysMap;//pair:{normalday,holiday}


double OptionPricingUtility::getTheoreticalPrice(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel)
{
    switch(pricingModel)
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
    if (sig < EPSILON_FOR_EQUALITY_COMPARISON ) sig = 0;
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
    double callprice = S * d1 - X * e*d2;
    //when SK!=0.0 or KT!=3.0, adjust price
    if (abs(SK) > 1.0e-7 || abs(KT - 3.0) > 1.0e-7)
    {
        //adjustment
        double d = w1 * M_SQRT2;
        double nd = ONE_DIVIDE_SQRT2PI * exp( -w1 * w1); //n(d)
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
	if (sig < EPSILON_FOR_EQUALITY_COMPARISON || T < EPSILON_FOR_EQUALITY_COMPARISON)
	{
		//sig = 0;
		if (isCall == CALL)
		{
			return S > X ? (S - X)*exp(-r * T) : 0;//call
		}
		else
		{
			return S < X ? (X - S)*exp(-r * T) : 0;//put
		}
	}
    double rT = r*T;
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

double OptionPricingUtility::getImpliedVolatility(CallPutType callPut, double S, double X, double r, double T, double price, OptionPricingModel pricingModel)
{
    if (price < EPSILON_FOR_EQUALITY_COMPARISON)
        return 0;
    if (S < EPSILON_FOR_EQUALITY_COMPARISON)
        return 0;
    switch(pricingModel)
    {
        case OptionPricingModel::BLACK_SCHOLES:
            if ((callPut == CALL? (S - X * exp(-r*T)) : (X * exp(-r*T) - S)) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
            {
                return 0;
            }
            break;
        case OptionPricingModel::BLACKS76:
            if ((callPut == CALL? ((S - X) * exp(-r*T)) : ((X - S) * exp(-r*T))) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
            {
                return 0;
            }
            break;
    }
    
    double xn_1 = 1;
    double vega = getVega(S, X, r, T, xn_1, pricingModel, 1e-5) * 100;
    double xn = xn_1 - (getTheoreticalPrice(callPut, S, X, r, T, xn_1, pricingModel) - price) / vega;
    size_t numStep = 0;
    while (xn > 1e-5 && abs(xn - xn_1) > EPSILON_FOR_ITERATION_CONVERGENCE && numStep++ < 500)
    {
        xn_1 = xn;
        vega = getVega(S, X, r, T, xn_1, pricingModel, 1e-5) * 100;
        xn = xn_1 - (getTheoreticalPrice(callPut, S, X, r, T, xn_1, pricingModel) - price) / vega;
    }
	
	//牛顿法求解失败，尝试改用二分法
	if (xn > 1e-5 && numStep < 500)
	{
		return xn;
	}
	else
	{
		double xleft = 1e-5;
		double xright = 2;

		double yleft = getTheoreticalPrice(callPut, S, X, r, T, xleft, pricingModel);
		double yright = getTheoreticalPrice(callPut, S, X, r, T, xright, pricingModel);

		if (yleft >= price)
		{
			//目前二分法最小解取1e-5
			return 0;
		}
		if (yright <= price)
		{
			//目前二分法最大解取2
			return xright;
		}

		double xmid, ymid;
		while (xright - xleft > EPSILON_FOR_ITERATION_CONVERGENCE)
		{
			xmid = (xleft + xright)*0.5;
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
		return (xleft + xright)*0.5;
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
    if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0;
	if (sig < EPSILON_FOR_EQUALITY_COMPARISON) return 0;
    double dsig = epsilon * sig;
    double pih = getTheoreticalPrice(CALL, S, X, r, T, sig + dsig, pricingModel);
    double pil = getTheoreticalPrice(CALL, S, X, r, T, sig - dsig, pricingModel);
    auto result =  0.01 * (pih - pil) / (2.0 * dsig);
    return result;
}


//P118 APPENDIX A-22
//use the models other than BS
//result is the same as delta()
double OptionPricingUtility::getDelta(CallPutType isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
    //double epsilon = 0.00001;
    if (S < EPSILON_FOR_EQUALITY_COMPARISON)
        return 0;
    double dS = epsilon * S;
    double pih = getTheoreticalPrice(isCall, S + dS, X, r, T, sig, pricingModel);
    double pil = getTheoreticalPrice(isCall, S - dS, X, r, T, sig, pricingModel);
    auto result = (pih - pil) / (2.0 * dS);
    return result;
}

//ref: P119 APPENDIX A-23
//use the models other than BS
//result is the same as gamma()
double OptionPricingUtility::getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
{
    if (S < EPSILON_FOR_EQUALITY_COMPARISON)
        return 0;
    double dS = epsilon * S;
    double pih = getTheoreticalPrice(CALL, S + dS, X, r, T, sig, pricingModel);
    double pil = getTheoreticalPrice(CALL, S - dS, X, r, T, sig, pricingModel);
    double pim = getTheoreticalPrice(CALL, S, X, r, T, sig, pricingModel);
    auto result = (pih + pil - 2.0 * pim) / (dS * dS);
    return result;
}

//THETA
//ref: P73
//correspond with http://www.soarcorp.com/black_scholes_calculator.jsp
//result is almost the same as theta()
double OptionPricingUtility::getTheta(CallPutType isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel)
{
    if (S < EPSILON_FOR_EQUALITY_COMPARISON)
        return 0;
    //dt is t(1)
    double pih = getTheoreticalPrice(isCall, S, X, r, T - dt, sig, pricingModel);
    double pil = getTheoreticalPrice(isCall, S, X, r, T, sig, pricingModel);
    return pih - pil;
}

////SKEW DELTA
////ref: P119 APPENDIX A-23
//double OptionPricingUtility::getSkewDelta(CallPutType isCall, double S, double X, double r, double T, double price, double SK, double KT, double epsilon)
//{
//    //double epsilon = 0.00001;
//    double dS = epsilon * S;
//    double Sig = getInvBlackScholes(isCall, S, X, r, T, price, SK, KT);
//    double Delta = getDelta(isCall, S, X, r, T, Sig, SK, KT);
//    double Vega = getVega(S, X, r, T, Sig, SK, KT);
//
//    double Sigh = getInvBlackScholes(isCall, S + dS, X, r, T, price, SK, KT);
//    double Sigl = getInvBlackScholes(isCall, S - dS, X, r, T, price, SK, KT);
//
//    return Delta + Vega * (Sigh - Sigl) / (2.0*dS);
//}

//date格式为YYYYMMDD
time_t OptionPricingUtility::dateToTimet(int date)
{
    tm dt = { 0 };
    dt.tm_year = date / 10000 - 1900;
    dt.tm_mon = date / 100 % 100 - 1;
    dt.tm_mday = date % 100;
    return mktime(&dt);
}

//int OptionPricingUtility::daysToExpiryDate(ExpiryDateType expDate)
//{
//    using namespace std;
//    using namespace chrono;
//
//    typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;
//
//    auto nowtime = floor<days>(system_clock::now() + 8h);
//    auto dtdif = duration_cast<days>(expDate - nowtime).count();
//    //double dtdif = difftime(exptime, nowtime) / SECONDS_PER_DAY;
//    return dtdif;
//}

int64_t OptionPricingUtility::daysToExpiryDate(Instrument const& instrument_)
{
    auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(instrument_.exchangeId);
    system_clock::time_point startTimeOfDay = floor<days>(exchangeTime + 17h);
    auto remainingDays = duration_cast<days>(instrument_.expDate - startTimeOfDay).count();
    //LOG4CPLUS_DEBUG(optionPricingLogger, "InstrumentId=" << instrument_.instrumentId << ", expDate=" << instrument_.expDate << ", daysToExpiry=" << remainingDays);
    return remainingDays;
}

void OptionPricingUtility::initHolidays()
{
	_holidays.clear();
	_interdaysMap.clear();
	ifstream holidayFile("holidays.ini");
	if (holidayFile.is_open())
	{
		while (!holidayFile.eof())
		{
			string line;
			getline(holidayFile, line);
			int holiday = stoi(line);
			_holidays.insert(intDateToExpiryDate(holiday));
		}
		holidayFile.close();
	}
	for (auto holiday : _holidays)
	{
		LOG4CPLUS_INFO(optionPricingLogger, "从holidays.ini读入假日: " << holiday);
	}
	LOG4CPLUS_INFO(optionPricingLogger, "假日权重: " << HOLIDAY_WEIGHT);
}

double OptionPricingUtility::getInterdays(ExpiryDateType expDate)
{
	if (_interdaysMap.find(expDate) == _interdaysMap.end())
	{
		int normalDayCount = 0;
		int holidayCount = 0;
		for (auto day = _startTimeOfDay + date::days(1); day <= expDate; day += date::days(1))
		{
			auto tmDay = std::chrono::system_clock::to_time_t(day);
			auto ltDay = *std::localtime(&tmDay);
			if (ltDay.tm_wday == 6 || ltDay.tm_wday == 0)
			{
				++holidayCount;
			}
			else
			{
				if (_holidays.find(ExpiryDateType(day)) == _holidays.end())
				{
					++normalDayCount;
				}
				else
				{
					++holidayCount;
				}
			}
		}
		_interdaysMap[expDate] = { normalDayCount, holidayCount };
		LOG4CPLUS_INFO(optionPricingLogger, "expDate=" << expDate << ", normalDays=" << normalDayCount << ", holidays=" << holidayCount);
	}
	auto& dayPair = _interdaysMap[expDate];
	return daysToT(dayPair.first + HOLIDAY_WEIGHT * dayPair.second);
}

double OptionPricingUtility::expiryDateToTimeT(std::chrono::system_clock::time_point exchangeTime_, ExpiryDateType expDate)
{
    using namespace std;
    using namespace chrono;
    typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;
    
	if (!_startTimeInitFlag)
	{
		_startTimeOfDay = floor<days>(exchangeTime_ + 17h);
		_startTimeInitFlag = true;
	}
	system_clock::time_point endTradingTime = _startTimeOfDay + 7h;
    //auto remainingDays = duration_cast<days>(expDate - startTimeOfDay).count(); 

    //double interdays = (double)remainingDays / 365;
	double interdays = getInterdays(expDate);
	double intraday = daysToT((double)duration_cast<seconds>(endTradingTime - exchangeTime_).count() / SECONDS_PER_DAY);
    return max(0., interdays + intraday);
}

double OptionPricingUtility::daysToT(double day)
{
    return day / (250. + 115.* HOLIDAY_WEIGHT);
}

double OptionPricingUtility::getS0(const Instrument &ins)
{
    Instrument *baseInstrument = ins.pBaseInstrument;
    if (!baseInstrument) return numeric_limits<double>::min();
    int bidVolume = baseInstrument->bid1VolumeOnMarket;
    int askVolume = baseInstrument->ask1VolumeOnMarket;
    double result;
    if (askVolume > 0 && bidVolume > 0)
    {
        result = ((double)(baseInstrument->ask1PriceOnMarket + baseInstrument->bid1PriceOnMarket) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
    }
    else if (askVolume > 0)
    {
        result = (double)baseInstrument->ask1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
    }
    else if (bidVolume > 0)
    {
        result = (double)baseInstrument->bid1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
    }   
    else
    {
        result = numeric_limits<double>::min();
    }
    return result;
}

double OptionPricingUtility::getNarrowS0(const Instrument &ins)
{
	if (ins.instrumentType == InstrumentType::Futures)
	{
		int bidVolume, askVolume, bidPrice, askPrice;
		bidVolume = ins.bid1VolumeOnMarket;
		askVolume = ins.ask1VolumeOnMarket;
		bidPrice = ins.bid1PriceOnMarket;
		askPrice = ins.ask1PriceOnMarket;
		int multiplier = ins.minTickMultiplier;

		double result;
		if (askVolume > 0 && bidVolume > 0)
		{
			result = ((double)(askPrice + bidPrice) * 0.5) / multiplier;
		}
		else if (askVolume > 0)
		{
			result = (double)askPrice / multiplier;
		}
		else if (bidVolume > 0)
		{
			result = (double)bidPrice / multiplier;
		}
		else
		{
			result = numeric_limits<double>::min();
		}
		return result;
	}
	else
	{
		Instrument *baseInstrument = ins.pBaseInstrument;
		if (!baseInstrument) return numeric_limits<double>::min();
		int bidVolume, askVolume, bidPrice, askPrice;
		if (baseInstrument->instrumentType == InstrumentType::Consolidate)
		{
			auto consolidator = baseInstrument->pInstrumentConsolidator;
			bidVolume = consolidator->getBestBidVolume();
			askVolume = consolidator->getBestAskVolume();
			bidPrice = consolidator->getBestBidPrice();
			askPrice = consolidator->getBestAskPrice();
		}
		else
		{
			bidVolume = baseInstrument->bid1VolumeOnMarket;
			askVolume = baseInstrument->ask1VolumeOnMarket;
			bidPrice = baseInstrument->bid1PriceOnMarket;
			askPrice = baseInstrument->ask1PriceOnMarket;
		}
		double result;
		if (askVolume > 0 && bidVolume > 0)
		{
			result = ((double)(askPrice + bidPrice) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		}
		else if (askVolume > 0)
		{
			result = (double)askPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		}
		else if (bidVolume > 0)
		{
			result = (double)bidPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		}
		else
		{
			result = numeric_limits<double>::min();
		}
		return result;
	}
}

double OptionPricingUtility::getS(const Instrument &ins)
{
    Instrument *baseInstrument = ins.pBaseInstrument;
    if (!baseInstrument) return numeric_limits<double>::min();
    int bidVolume = baseInstrument->bid1VolumeOnMarket;
    int askVolume = baseInstrument->ask1VolumeOnMarket;
    double result;
    if (bidVolume > 0 && askVolume > 0)
    {
        result = ((double)(baseInstrument->ask1PriceOnMarket + baseInstrument->bid1PriceOnMarket) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
        result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
    }
	else if (askVolume > 0)
	{
		result = (double)baseInstrument->ask1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
	}
	else if (bidVolume > 0)
	{
		result = (double)baseInstrument->bid1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
	}
    else
    {
        result = numeric_limits<double>::min();
    }
    return result;
}

double OptionPricingUtility::getNarrowS(const Instrument &ins)
{
	Instrument *baseInstrument = ins.pBaseInstrument;
	if (!baseInstrument) return numeric_limits<double>::min();
	int bidVolume, askVolume, bidPrice, askPrice;
	if (baseInstrument->instrumentType == InstrumentType::Consolidate)
	{
		auto consolidator = baseInstrument->pInstrumentConsolidator;
		bidVolume = consolidator->getBestBidVolume();
		askVolume = consolidator->getBestAskVolume();
		bidPrice = consolidator->getBestBidPrice();
		askPrice = consolidator->getBestAskPrice();
	}
	else
	{
		bidVolume = baseInstrument->bid1VolumeOnMarket;
		askVolume = baseInstrument->ask1VolumeOnMarket;
		bidPrice = baseInstrument->bid1PriceOnMarket;
		askPrice = baseInstrument->ask1PriceOnMarket;
	}
	double result;
	if (bidVolume > 0 && askVolume > 0)
	{
		result = ((double)(askPrice + bidPrice) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
	}
	else if (askVolume > 0)
	{
		result = (double)askPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
	}
	else if (bidVolume > 0)
	{
		result = (double)bidPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		result += ins.pExpiry->baseOffset / (double)ins.minTickMultiplier;
	}
	else
	{
		result = numeric_limits<double>::min();
	}
	return result;
}

optional<double> OptionPricingUtility::getUnderlyingBid(const Instrument &ins)
{
    Instrument* baseInstrument = ins.pBaseInstrument;
    if (!baseInstrument) return optional<double>();
    int bidVolume = baseInstrument->bid1VolumeOnMarket;
    if (bidVolume > 0)
    {
		double bid = (double)baseInstrument->bid1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
        return bid + (ins.pExpiry->baseOffset + ins.offsetAdjustment) / (double)ins.minTickMultiplier;
    }
    else
    {
        return optional<double>();
    }
}

optional<double> OptionPricingUtility::getUnderlyingAsk(const Instrument &ins)
{
    Instrument *baseInstrument = ins.pBaseInstrument;
    if (!baseInstrument) return optional<double>();
    int askVolume = baseInstrument->ask1VolumeOnMarket;
    if (askVolume > 0)
    {
		double ask = (double)baseInstrument->ask1PriceOnMarket / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
        return ask + (ins.pExpiry->baseOffset + ins.offsetAdjustment) / (double)ins.minTickMultiplier;
    }
    else
    {
        return optional<double>();
    }
}

// 这里有HACK，strike应该用base的minTickMultiplier，但在Rootnet和FTDC取strike时用的是期权的multiplier
// 所以这里也用期权的multiplier，这样做可以避免取base
double OptionPricingUtility::getX(const Instrument &ins)
{
    return ((double)ins.strike) / ins.minTickMultiplier;
}

//没优化
double OptionPricingUtility::getR(const Instrument &ins)
{
	if (ins.pYieldCurveClass==nullptr)
	{
		return DEFAULT_RATE;
	}
	if (ins.pYieldCurveClass->isAvailable == false)
	{
		return DEFAULT_RATE;
	}
	else
	{
		return ins.pYieldCurveClass->getR(getDayT(ins));
	}
}

// 用于取利率的天数,固定用365制
int OptionPricingUtility::getDayT(const Instrument &ins)
{
	using namespace std;
	using namespace chrono;

	typedef duration<int, ratio_multiply<hours::period, ratio<24>>::type> days;

	auto nowtime = floor<days>(system_clock::now() + 8h);
	auto dtdif = duration_cast<days>(ins.expDate - nowtime).count();
	//double dtdif = difftime(exptime, nowtime) / SECONDS_PER_DAY;
	return dtdif;
}

double OptionPricingUtility::getT(const Instrument &ins)
{
    return expiryDateToTimeT(TradingTimeManager::getInstance().getExchangeTime(ins.exchangeId), ins.expDate);
}

double OptionPricingUtility::getP(const Instrument &ins)
{
    return (double)(ins.bid1PriceOnMarket + ins.ask1PriceOnMarket) * 0.5 / ins.minTickMultiplier;
}

double OptionPricingUtility::getImpliedVolatility(BidAsk bidAsk, const Instrument &ins)
{
    optional<double> underlyingBid;
    optional<double> underlyingAsk;
    switch (bidAsk)
    {
    case ASK_:
        switch(ins.isCall)
        {
            case CALL:
                underlyingBid = getUnderlyingBid(ins);
				if (underlyingBid)
					return getImpliedVolatility(CALL, *underlyingBid, getX(ins), getR(ins), getT(ins), (double)ins.ask1PriceOnMarket / ins.minTickMultiplier, ins.optionPricingModel);
				else
                    return numeric_limits<double>::max();
                break;
            case PUT:
                underlyingAsk = getUnderlyingAsk(ins);
				if (underlyingAsk)
					return getImpliedVolatility(PUT, *underlyingAsk, getX(ins), getR(ins), getT(ins), (double)ins.ask1PriceOnMarket / ins.minTickMultiplier, ins.optionPricingModel);
				else
                    return numeric_limits<double>::max();
                break;
            default:
                return numeric_limits<double>::max();
                break;
        }
        break;
    case BID_:
        switch(ins.isCall)
        {
            case CALL:
                underlyingAsk = getUnderlyingAsk(ins);
				if (underlyingAsk)
					return getImpliedVolatility(CALL, *underlyingAsk, getX(ins), getR(ins), getT(ins), (double)ins.bid1PriceOnMarket / ins.minTickMultiplier, ins.optionPricingModel);
				else
                    return numeric_limits<double>::min();
                break;
            case PUT:
                underlyingBid = getUnderlyingBid(ins);
				if (underlyingBid)
					return getImpliedVolatility(PUT, *underlyingBid, getX(ins), getR(ins), getT(ins), (double)ins.bid1PriceOnMarket / ins.minTickMultiplier, ins.optionPricingModel);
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

//计算BlackScholes
double OptionPricingUtility::getBlackScholes(Instrument const& ins)
{
    return getBlackScholes(ins.isCall, getS(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility / (double)DOUBLE_MULTIPLIER);
}

//double OptionPricingUtility::getInvBlackScholes(Instrument ins)
//{
//    return getInvBlackScholes(ins.isCall, getS(ins), getX(ins), getR(ins), getT(ins), getP(ins));
//}


//计算Greeks
double OptionPricingUtility::getVega(Instrument const& ins)
{
    switch(ins.instrumentType)
    {
        case InstrumentType::Options:
            return getVega(getNarrowS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility / (double)DOUBLE_MULTIPLIER, ins.optionPricingModel);
        default:
            return 0;
    }
}

double OptionPricingUtility::getDelta(Instrument const& ins)
{
    switch(ins.instrumentType)
    {
        case InstrumentType::Options:
            return getDelta(ins.isCall, getNarrowS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility / (double)DOUBLE_MULTIPLIER, ins.optionPricingModel);
        case InstrumentType::ETF:
        case InstrumentType::Futures:
        case InstrumentType::Stock:
            return 1;
        default:
            return 0;
    }
}

double OptionPricingUtility::getGamma(Instrument const& ins)
{
    switch(ins.instrumentType)
    {
        case InstrumentType::Options:
            return getGamma(getNarrowS0(ins), getX(ins), getR(ins), getT(ins), ins.theoreticalVolatility / (double)DOUBLE_MULTIPLIER, ins.optionPricingModel);
        default:
            return 0;
    }
}

double OptionPricingUtility::getTheta(Instrument const& ins)
{
    switch(ins.instrumentType)
    {
        case InstrumentType::Options:
            return getTheta(ins.isCall, getNarrowS0(ins), getX(ins), getR(ins), daysToT(1), getT(ins), ins.theoreticalVolatility / (double)DOUBLE_MULTIPLIER, ins.optionPricingModel);
        default:
            return 0;
    }
}

optional<double> OptionPricingUtility::getTheoreticalBidPrice(Instrument const& instrument_, int level_)
{
	double panicMultiplier = (double)instrument_.pExpiry->panicModeMultiplier / DOUBLE_MULTIPLIER;
	double spreadManualMultiplier = (double)instrument_.pExpiry->spreadManualMultiplier / DOUBLE_MULTIPLIER;
    auto callPutType = instrument_.isCall;
    if (callPutType == CALL)
    {
        auto bidPrice = getUnderlyingBid(instrument_);
        if (!bidPrice) return optional<double>();
        return OptionPricingUtility::getTheoreticalPrice(callPutType, *bidPrice
                    + instrument_.baseBidSpread[level_] / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier,
                    OptionPricingUtility::getX(instrument_),
                    OptionPricingUtility::getR(instrument_),
                    OptionPricingUtility::getT(instrument_),
                    (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility + instrument_.volatilityBidSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier)
                    / (double)DOUBLE_MULTIPLIER, instrument_.optionPricingModel.load())
            + (instrument_.bidOffset + instrument_.bidFader) / (double)instrument_.minTickMultiplier;
    }
    else if (callPutType == PUT)
    {
        auto askPrice = getUnderlyingAsk(instrument_);
        if (!askPrice) return optional<double>();
        return OptionPricingUtility::getTheoreticalPrice(callPutType, *askPrice
                    - instrument_.baseBidSpread[level_] / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier,
                    OptionPricingUtility::getX(instrument_),
                    OptionPricingUtility::getR(instrument_),
                    OptionPricingUtility::getT(instrument_),
                    (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility + instrument_.volatilityBidSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.bidForwardVolumeMultiplier)
                    / (double)DOUBLE_MULTIPLIER, instrument_.optionPricingModel.load())
            + (instrument_.bidOffset + instrument_.bidFader) / (double)instrument_.minTickMultiplier;
    }
	else if (instrument_.instrumentType == InstrumentType::Futures)
	{
		auto bidPrice = getUnderlyingBid(instrument_);
		if (!bidPrice) return optional<double>();
		return *bidPrice + instrument_.bidOffset / (double)instrument_.minTickMultiplier;
	}
    return optional<double>();
}

optional<double> OptionPricingUtility::getTheoreticalAskPrice(Instrument const& instrument_, int level_)
{
	double panicMultiplier = (double)instrument_.pExpiry->panicModeMultiplier / DOUBLE_MULTIPLIER;
	double spreadManualMultiplier = (double)instrument_.pExpiry->spreadManualMultiplier / DOUBLE_MULTIPLIER;
    auto callPutType = instrument_.isCall;
    if (callPutType == CALL)
    {
        auto askPrice = getUnderlyingAsk(instrument_);
        if (!askPrice) return optional<double>();
        return OptionPricingUtility::getTheoreticalPrice(callPutType, *askPrice
                    + instrument_.baseAskSpread[level_] / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier,
                    OptionPricingUtility::getX(instrument_),
                    OptionPricingUtility::getR(instrument_),
                    OptionPricingUtility::getT(instrument_),
                    (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility + instrument_.volatilityAskSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier)
                    / (double)DOUBLE_MULTIPLIER, instrument_.optionPricingModel.load())
            + (instrument_.askOffset + instrument_.askFader)/ (double)instrument_.minTickMultiplier;
    }
    else if (callPutType == PUT)
    {
        auto bidPrice = getUnderlyingBid(instrument_);
        if (!bidPrice) return optional<double>();
        return OptionPricingUtility::getTheoreticalPrice(callPutType, *bidPrice
                    - instrument_.baseAskSpread[level_] / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier,
                    OptionPricingUtility::getX(instrument_),
                    OptionPricingUtility::getR(instrument_),
                    OptionPricingUtility::getT(instrument_),
                    (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility + instrument_.volatilityAskSpread[level_] * panicMultiplier * spreadManualMultiplier * instrument_.askForwardVolumeMultiplier)
                    / (double)DOUBLE_MULTIPLIER, instrument_.optionPricingModel.load())
            + (instrument_.askOffset + instrument_.askFader)/ (double)instrument_.minTickMultiplier;
    }
	else if (instrument_.instrumentType == InstrumentType::Futures)
	{
		auto askPrice = getUnderlyingAsk(instrument_);
		if (!askPrice) return optional<double>();
		return *askPrice + instrument_.askOffset / (double)instrument_.minTickMultiplier;
	}
    return optional<double>();
}

double OptionPricingUtility::getTheoreticalPrice(Instrument const& instrument_)
{
    switch(instrument_.instrumentType)
    {
        case InstrumentType::Options:
            {
                auto callPutType = instrument_.isCall;
				auto S = getS(instrument_) + (instrument_.offsetAdjustment) / (double)instrument_.minTickMultiplier;
                auto X = getX(instrument_);
                auto R = getR(instrument_);
                auto T = getT(instrument_);
                auto vol = (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility) / (double)DOUBLE_MULTIPLIER;
                return OptionPricingUtility::getTheoreticalPrice(callPutType, S, X, R, T, vol, instrument_.optionPricingModel.load());
            }
            break;
        case InstrumentType::Futures:
        case InstrumentType::ETF:
        case InstrumentType::Stock:
            return getS0(instrument_);
        default:
            return 0;
    }
}

double OptionPricingUtility::getNarrowTheoreticalPrice(Instrument const& instrument_)
{
	switch (instrument_.instrumentType)
	{
	case InstrumentType::Options:
	{
		auto callPutType = instrument_.isCall;
		auto S = getNarrowS(instrument_) + (instrument_.offsetAdjustment) / (double)instrument_.minTickMultiplier;
		auto X = getX(instrument_);
		auto R = getR(instrument_);
		auto T = getT(instrument_);
		auto vol = (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility) / (double)DOUBLE_MULTIPLIER;
		return OptionPricingUtility::getTheoreticalPrice(callPutType, S, X, R, T, vol, instrument_.optionPricingModel.load());
	}
	break;
	case InstrumentType::Futures:
	case InstrumentType::ETF:
	case InstrumentType::Stock:
		return getNarrowS0(instrument_);
	default:
		return 0;
	}
}

double OptionPricingUtility::getVolAndSChangeConditionNarrowTheoreticalPrice(Instrument const& instrument_, double volChange_, double SChange_)
{
	switch (instrument_.instrumentType)
	{
	case InstrumentType::Options:
	{
		auto callPutType = instrument_.isCall;
		auto S = getNarrowS(instrument_)*(1.0 + SChange_) + (instrument_.offsetAdjustment) / (double)instrument_.minTickMultiplier;
		auto X = getX(instrument_);
		auto R = getR(instrument_);
		auto T = getT(instrument_);
		auto vol = (instrument_.volatilityAdjustment + instrument_.pExpiry->volOffset + instrument_.theoreticalVolatility) / (double)DOUBLE_MULTIPLIER + volChange_;
		return OptionPricingUtility::getTheoreticalPrice(callPutType, S, X, R, T, vol > 0 ? vol : 0.0, instrument_.optionPricingModel.load());
	}
	break;
	case InstrumentType::Futures:
	case InstrumentType::ETF:
	case InstrumentType::Stock:
		return getNarrowS0(instrument_)*(1.0 + SChange_);
	default:
		return 0;
	}
}

double OptionPricingUtility::getImpliedSpotForOneStrike(double X, double r, double T, double put, double call, OptionPricingModel pricingModel)
{
    if (put < 0 || call < 0) return numeric_limits<double>::min();

    double e_rT = exp(r * T);
    switch(pricingModel)
    {
        case OptionPricingModel::BLACKS76:
            return (call - put) * e_rT + X;
        case OptionPricingModel::BLACK_SCHOLES:
            return (call - put) + X / e_rT;
        default:
            return numeric_limits<double>::min();
    }
}

//double OptionPricingUtility::getSkewDelta(Instrument ins)
//{
//    return getSkewDelta(ins.isCall, getS(ins), getX(ins), getR(ins), getT(ins), getP(ins));
//}

void OptionPricingUtilityTest::test()
{
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 1800, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 49.7612421744702) < 1e-9);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 0, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 0) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 3000, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 1176.23840796811) < 1e-9);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 2000, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 199.980527668188) < 1e-11);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 3000, 1800, 0.04, 0.5, 0, OptionPricingModel::BLACKS76) - 1176.2384079681062) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(CALL, 3000, 1800, 0.04, 0, 0.1, OptionPricingModel::BLACKS76) - 1200) < 1e-12);

    assert(abs(OptionPricingUtility::getTheoreticalPrice(PUT, 1800, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 49.7612421744702) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(PUT, 0, 1800, 0.0, 0.5, 0.1, OptionPricingModel::BLACKS76) - 1800) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(PUT, 3000, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 5.41994595020091e-12) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(PUT, 2000, 1800, 0.04, 0.5, 0.1, OptionPricingModel::BLACKS76) - 3.94079300683703) < 1e-12);
    assert(abs(OptionPricingUtility::getTheoreticalPrice(PUT, 3000, 1800, 0.04, 0.5, 0, OptionPricingModel::BLACKS76) - 0) < 1e-12);

    assert(abs(OptionPricingUtility::getImpliedVolatility(CALL, 1800, 1800, 0.04, 0.5, 49.7612421744702, OptionPricingModel::BLACKS76) - 0.1) < 1e-5);
    assert(abs(OptionPricingUtility::getImpliedVolatility(CALL, 2000, 1800, 0.04, 0.5, 199.980527668188, OptionPricingModel::BLACKS76) - 0.1) < 1e-5);

    assert(abs(OptionPricingUtility::getImpliedVolatility(PUT, 1800, 1800, 0.04, 0.5, 49.7612421744702, OptionPricingModel::BLACKS76) - 0.1) < 1e-5);
    assert(abs(OptionPricingUtility::getImpliedVolatility(PUT, 2000, 1800, 0.04, 0.5, 3.94079300683703, OptionPricingModel::BLACKS76) - 0.1) < 1e-5);
}

//50ETF期权保证金估计方法
double OptionPricingUtility::get50ETFOptionMargin(const Instrument& ins)
{
	const Instrument& underlying = InstrumentManager::getInstance().getInstruments()[hashInstrumentId(ins.underlyingId)];
	int outOfMoney;
	switch (ins.isCall)
	{
	case CallPutType::CALL:
		outOfMoney = underlying.preclosePrice * 10 > ins.strike ? 0 : ins.strike - underlying.preclosePrice * 10;
		return ins.presettlePrice + max(0.12 * underlying.preclosePrice * 10 - outOfMoney, 0.07 * underlying.preclosePrice);

	case CallPutType::PUT:
		outOfMoney = underlying.preclosePrice * 10 < ins.strike ? 0 : underlying.preclosePrice * 10 - ins.strike;
		return min(ins.presettlePrice + max(0.12 * underlying.preclosePrice * 10 - outOfMoney, 0.07 * ins.strike), (double)ins.strike);

	default:
		//此处应该报错
		return 0.0;
	}
}

pair<optional<double>, optional<double>> OptionPricingUtility::getMaxSpread(Instrument const& instrument_, int level_)
{
	auto theoMid = getTheoreticalPrice(instrument_);
	auto theoBid = getTheoreticalBidPrice(instrument_, level_);
	auto theoAsk = getTheoreticalAskPrice(instrument_, level_);
	if (theoMid == numeric_limits<double>::lowest())
	{
		return { nullopt, nullopt };
	}

	std::optional<double> maxSpread;
	if (!strcmp(instrument_.underlyingId, "CF"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 6 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 6 < 150) maxSpread = 12;
			else if (theoMid - 12 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 12 < 300) maxSpread = 24;
			else if (theoMid - 24 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 24 < 600) maxSpread = 48;
			else if (theoMid - 40 < 600) maxSpread = 2 * (theoMid - 600);
			else if (theoMid - 40 < 1000) maxSpread = 80;
			else if (theoMid - 60 < 1000) maxSpread = 2 * (theoMid - 1000);
			else if (theoMid - 60 < 1500) maxSpread = 120;
			else if (theoMid - 80 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = 160;
		}
		else
		{
			if (theoMid - 4 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 4 < 150) maxSpread = 8;
			else if (theoMid - 6 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 6 < 300) maxSpread = 12;
			else if (theoMid - 12 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 12 < 600) maxSpread = 24;
			else if (theoMid - 24 < 600) maxSpread = 2 * (theoMid - 600);
			else if (theoMid - 24 < 1000) maxSpread = 48;
			else if (theoMid - 40 < 1000) maxSpread = 2 * (theoMid - 1000);
			else if (theoMid - 40 < 1500) maxSpread = 80;
			else if (theoMid - 60 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = 120;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "ru"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 10 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 10 < 500 || theoMid / 1.07 < 500) maxSpread = max<double>(20, ((theoMid / 1.07)*0.14));
			else if (theoMid - 35 < 500) maxSpread = 2 * (theoMid - 500);
			else if (theoMid - 35 < 1500 || theoMid / 1.06 < 1500) maxSpread = max<double>(70, ((theoMid / 1.06)*0.12));
			else if (theoMid - 90 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = max<double>(180, ((theoMid / 1.05)*0.1));
		}
		else
		{
			if (theoMid - 10 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 10 < 500 || theoMid / 1.07 < 500) maxSpread = max<double>(20, ((theoMid / 1.07)*0.14));
			else if (theoMid - 35 < 500) maxSpread = 2 * (theoMid - 500);
			else if (theoMid - 35 < 1500 || theoMid / 1.06 < 1500) maxSpread = max<double>(70, ((theoMid / 1.06)*0.12));
			else if (theoMid - 90 < 1500) maxSpread = 2 * (theoMid - 1500);
			else maxSpread = max<double>(180, ((theoMid / 1.05)*0.1));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "c"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 2 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2 < 50 || theoMid / 1.08 < 50) maxSpread = max<double>(4, ((theoMid / 1.08)*0.16));
			else if (theoMid - 4 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 4 < 150 || theoMid / 1.05 < 150) maxSpread = max<double>(8, ((theoMid / 1.05)*0.1));
			else if (theoMid - 7.5 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(15, ((theoMid / 1.04)*0.08));
		}
		else
		{
			if (theoMid - 1.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 1.5 < 50 || theoMid / 1.05 < 50) maxSpread = max<double>(3, ((theoMid / 1.05)*0.1));
			else if (theoMid - 2.5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.5 < 150 || theoMid / 1.03 < 150) maxSpread = max<double>(5, ((theoMid / 1.03)*0.06));
			else if (theoMid - 4.5 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(9, ((theoMid / 1.02)*0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "l"))// 聚乙烯
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 7 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 7 < 200 || theoMid / 1.045 < 200) maxSpread = max<double>(14, ((theoMid / 1.045)*0.09));
			else if (theoMid - 9 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 9 < 400 || theoMid / 1.03 < 400) maxSpread = max<double>(18, ((theoMid / 1.03)*0.06));
			else if (theoMid - 12 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(24, ((theoMid / 1.02)*0.04));
		}
		else
		{
			if (theoMid - 5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 5 < 200 || theoMid / 1.03 < 200) maxSpread = max<double>(10, ((theoMid / 1.03)*0.06));
			else if (theoMid - 6 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 6 < 400 || theoMid / 1.02 < 400) maxSpread = max<double>(12, ((theoMid / 1.02)*0.04));
			else if (theoMid - 8 < 400) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(16, ((theoMid / 1.015)*0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "v"))// 聚氯乙烯
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 7 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 7 < 100 || theoMid / 1.08 < 100) maxSpread = max<double>(14, ((theoMid / 1.08)*0.16));
			else if (theoMid - 8 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 8 < 200 || theoMid / 1.05 < 200) maxSpread = max<double>(16, ((theoMid / 1.05)*0.10));
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else maxSpread = max<double>(20, ((theoMid / 1.03)*0.06));
		}
		else
		{
			if (theoMid - 4 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 4 < 100 || theoMid / 1.05 < 100) maxSpread = max<double>(8, ((theoMid / 1.05)*0.10));
			else if (theoMid - 5 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 5 < 200 || theoMid / 1.03 < 200) maxSpread = max<double>(10, ((theoMid / 1.03)*0.06));
			else if (theoMid - 6 < 200) maxSpread = 2 * (theoMid - 200);
			else maxSpread = max<double>(12, ((theoMid / 1.02)*0.04));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "pp"))// 聚丙烯
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 8.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 8.5 < 200 || theoMid / 1.05 < 200) maxSpread = max<double>(17, ((theoMid / 1.05)*0.10));
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 10 < 500 || theoMid / 1.03 < 500) maxSpread = max<double>(20, ((theoMid / 1.03)*0.06));
			else if (theoMid - 15 < 500) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(30, ((theoMid / 1.02)*0.04));
		}
		else
		{
			if (theoMid - 6 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 6 < 200 || theoMid / 1.035 < 200) maxSpread = max<double>(12, ((theoMid / 1.035)*0.07));
			else if (theoMid - 7 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 7 < 500 || theoMid / 1.02 < 500) maxSpread = max<double>(14, ((theoMid / 1.02)*0.04));
			else if (theoMid - 10 < 500) maxSpread = 2 * (theoMid - 400);
			else maxSpread = max<double>(20, ((theoMid / 1.015)*0.03));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "i"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 2 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2 < 50 || theoMid / 1.06 < 50) maxSpread = max<double>(4, ((theoMid / 1.06)*0.12));
			else if (theoMid - 3 < 50) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 3 < 150 || theoMid / 1.04 < 150) maxSpread = max<double>(6, ((theoMid / 1.04)*0.08));
			else if (theoMid - 6 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(12, ((theoMid / 1.02)*0.04));
		}
		else
		{
			if (theoMid - 0.75 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 0.75 < 50 || theoMid / 1.025 < 50) maxSpread = max<double>(1.5, ((theoMid / 1.025)*0.05));
			else if (theoMid - 1.25 < 50) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 1.25 < 150 || theoMid / 1.02 < 150) maxSpread = max<double>(2.5, ((theoMid / 1.02)*0.04));
			else if (theoMid - 3 < 150) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(6, ((theoMid / 1.01)*0.02));
		}
	}
	else if (!strcmp(instrument_.underlyingId, "SR"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 3 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 3 < 50) maxSpread = 6;
			else if (theoMid - 4 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 4 < 100) maxSpread = 8;
			else if (theoMid - 8 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 8 < 200) maxSpread = 16;
			else if (theoMid - 12 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 12 < 300) maxSpread = 24;
			else if (theoMid - 20 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 20 < 500) maxSpread = 40;
			else if (theoMid - 30 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = 60;
		}
		else
		{
			if (theoMid - 2 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2 < 50) maxSpread = 4;
			else if (theoMid - 3 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 3 < 100) maxSpread = 6;
			else if (theoMid - 4 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 4 < 200) maxSpread = 8;
			else if (theoMid - 8 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 8 < 300) maxSpread = 16;
			else if (theoMid - 12 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 12 < 500) maxSpread = 24;
			else if (theoMid - 20 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = 40;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "TA"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 4 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 4 < 50) maxSpread = 8;
			else if (theoMid - 5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 5 < 100) maxSpread = 10;
			else if (theoMid - 10 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 10 < 200) maxSpread = 20;
			else if (theoMid - 15 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 15 < 300) maxSpread = 30;
			else if (theoMid - 25 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 25 < 500) maxSpread = 50;
			else if (theoMid - 37.5 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = 75;
		}
		else
		{
			if (theoMid - 2 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2 < 50) maxSpread = 4;
			else if (theoMid - 3 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 3 < 100) maxSpread = 6;
			else if (theoMid - 5 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 5 < 200) maxSpread = 10;
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 10 < 300) maxSpread = 20;
			else if (theoMid - 15 < 300) maxSpread = 2 * (theoMid - 300);
			else if (theoMid - 15 < 500) maxSpread = 30;
			else if (theoMid - 25 < 500) maxSpread = 2 * (theoMid - 500);
			else maxSpread = 50;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "MA"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 2.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2.5 < 50) maxSpread = 5;
			else if (theoMid - 7.5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 7.5 < 150) maxSpread = 15;
			else if (theoMid - 12.5 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 12.5 < 250) maxSpread = 25;
			else if (theoMid - 18 < 250) maxSpread = 2 * (theoMid - 250);
			else maxSpread = 36;
		}
		else
		{
			if (theoMid - 1.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 1.5 < 50) maxSpread = 3;
			else if (theoMid - 2.5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.5 < 150) maxSpread = 5;
			else if (theoMid - 7.5 < 150) maxSpread = 2 * (theoMid - 150);
			else if (theoMid - 7.5 < 250) maxSpread = 15;
			else if (theoMid - 12.5 < 250) maxSpread = 2 * (theoMid - 250);
			else maxSpread = 25;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "RM"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 2.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 2.5 < 50) maxSpread = 5;
			else if (theoMid - 5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 5 < 100) maxSpread = 10;
			else if (theoMid - 10 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 10 < 200) maxSpread = 20;
			else if (theoMid - 15 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 15 < 300) maxSpread = 30;
			else if (theoMid - 22.5 < 300) maxSpread = 2 * (theoMid - 300);
			else maxSpread = 45;
		}
		else
		{
			if (theoMid - 1.5 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 1.5 < 50) maxSpread = 3;
			else if (theoMid - 2.5 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.5 < 100) maxSpread = 5;
			else if (theoMid - 5 < 100) maxSpread = 2 * (theoMid - 100);
			else if (theoMid - 5 < 200) maxSpread = 10;
			else if (theoMid - 10 < 200) maxSpread = 2 * (theoMid - 200);
			else if (theoMid - 10 < 300) maxSpread = 20;
			else if (theoMid - 15 < 300) maxSpread = 2 * (theoMid - 300);
			else maxSpread = 30;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "ZC"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 0.4 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 0.4 < 10) maxSpread = 0.8;
			else if (theoMid - 0.8 < 10) maxSpread = 2 * (theoMid - 10);
			else if (theoMid - 0.8 < 20) maxSpread = 1.6;
			else if (theoMid - 1.2 < 20) maxSpread = 2 * (theoMid - 20);
			else if (theoMid - 1.2 < 30) maxSpread = 2.4;
			else if (theoMid - 2.0 < 30) maxSpread = 2 * (theoMid - 30);
			else if (theoMid - 2.0 < 50) maxSpread = 4.0;
			else if (theoMid - 2.8 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.8 < 70) maxSpread = 5.6;
			else if (theoMid - 3.6 < 70) maxSpread = 2 * (theoMid - 70);
			else maxSpread = 7.2;
		}
		else
		{
			if (theoMid - 0.3 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 0.3 < 10) maxSpread = 0.6;
			else if (theoMid - 0.4 < 10) maxSpread = 2 * (theoMid - 10);
			else if (theoMid - 0.4 < 20) maxSpread = 0.8;
			else if (theoMid - 0.8 < 20) maxSpread = 2 * (theoMid - 20);
			else if (theoMid - 0.8 < 30) maxSpread = 1.6;
			else if (theoMid - 1.2 < 30) maxSpread = 2 * (theoMid - 30);
			else if (theoMid - 1.2 < 50) maxSpread = 2.4;
			else if (theoMid - 2.0 < 50) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 2.0 < 70) maxSpread = 4.0;
			else if (theoMid - 2.8 < 70) maxSpread = 2 * (theoMid - 70);
			else maxSpread = 5.6;
		}
	}
	else if (!strcmp(instrument_.underlyingId, "au"))
	{
		if (instrument_.isResponding)
		{
			if (theoMid - 0.15 < 0) maxSpread = 0.15 * theoMid;
			else if (theoMid - 0.15 < 5 || theoMid / 1.07 < 5) maxSpread = max<double>(0.3, ((theoMid / 1.07)*0.14));
			else if (theoMid - 0.35 < 20) maxSpread = 2 * (theoMid - 20);
			else if (theoMid - 0.35 < 20 || theoMid / 1.06 < 20) maxSpread = max<double>(0.7, ((theoMid / 1.06)*0.12));
			else if (theoMid - 1.2 < 20) maxSpread = 2 * (theoMid - 20);
			else maxSpread = max<double>(2.4, ((theoMid / 1.05)*0.10));
		}
		else
		{
			if (theoMid - 0.1 < 0) maxSpread = 2 * theoMid;
			else if (theoMid - 0.1 < 5 || theoMid / 1.06 < 5) maxSpread = max<double>(0.2, ((theoMid / 1.06)*0.12));
			else if (theoMid - 0.3 < 5) maxSpread = 2 * (theoMid - 50);
			else if (theoMid - 0.3 < 20 || theoMid / 1.05 < 20) maxSpread = max<double>(0.6, ((theoMid / 1.05)*0.10));
			else if (theoMid - 1.0 < 20) maxSpread = 2 * (theoMid - 150);
			else maxSpread = max<double>(2.0, ((theoMid / 1.04)*0.08));
		}
	}
	
	if (!maxSpread)
	{
		return { nullopt, nullopt };
	}

	double theoMidLow = theoMid - 0.5* *maxSpread;
	double theoMidHigh = theoMid + 0.5* *maxSpread;

	//LOG4CPLUS_DEBUG(optionPricingLogger, "GetMaxSpread: instrumentId=" << instrument_.instrumentId << ", underlyingBid=" << *(getUnderlyingBid(instrument_)) << ", underlyingAsk=" << *(getUnderlyingAsk(instrument_)) << ", S=" << getS(instrument_) << ", theoBid=" << *theoBid << ", theoAsk=" << *theoAsk << ", theoMid=" << theoMid << ", theoMidLow=" << theoMidLow << ", theoMidHigh=" << theoMidHigh << ", maxSpread=" << *maxSpread);

	if (!theoAsk || !theoBid)
	{
		return { nullopt, nullopt };
	}
	else
	{
		double theoMaxObligationBid = std::min<double>(theoMidLow, *theoBid);
		double theoMaxObligationAsk = std::max<double>(theoMidHigh, *theoAsk);
		return { theoMaxObligationBid, theoMaxObligationAsk };
	}
}

bool OptionPricingUtility::isObligationOK(Instrument const& instrument_, int level_, bool isDynamic_)
{
	if (instrument_.instrumentType == InstrumentType::Options)
	{
		int multiplier = instrument_.minTickMultiplier;
		auto bid_ = instrument_.suggestedBidPrice[level_];
		auto ask_ = instrument_.suggestedAskPrice[level_];
		if (!strcmp(instrument_.underlyingId, "SR"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= 6;
				else if (bidPrice < 100) return spread <= 8;
				else if (bidPrice < 200) return spread <= 16;
				else if (bidPrice < 300) return spread <= 24;
				else if (bidPrice < 500) return spread <= 40;
				else return spread <= 60;
			}
			else
			{
				if (bidPrice < 50) return spread <= 4;
				else if (bidPrice < 100) return spread <= 6;
				else if (bidPrice < 200) return spread <= 8;
				else if (bidPrice < 300) return spread <= 16;
				else if (bidPrice < 500) return spread <= 24;
				else return spread <= 40;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "CF"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 150) return spread <= 12;
				else if (bidPrice < 300) return spread <= 24;
				else if (bidPrice < 600) return spread <= 48;
				else if (bidPrice < 1000) return spread <= 80;
				else if (bidPrice < 1500) return spread <= 120;
				else return spread <= 160;
			}
			else
			{
				if (bidPrice < 150) return spread <= 8;
				else if (bidPrice < 300) return spread <= 12;
				else if (bidPrice < 600) return spread <= 24;
				else if (bidPrice < 1000) return spread <= 48;
				else if (bidPrice < 1500) return spread <= 80;
				else return spread <= 120;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "ru"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 500) return spread <= std::max<double>(20, 0.14*bidPrice);
				else if (bidPrice < 1500) return spread <= std::max<double>(70, 0.12*bidPrice);
				else return spread <= std::max<double>(180, 0.1*bidPrice);
			}
			else
			{
				if (bidPrice < 500) return spread <= std::max<double>(20, 0.14*bidPrice);
				else if (bidPrice < 1500) return spread <= std::max<double>(70, 0.12*bidPrice);
				else return spread <= std::max<double>(180, 0.1*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "c"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;
			if (askPrice < 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= std::max<double>(4, 0.16*bidPrice);
				else if (bidPrice < 150) return spread <= std::max<double>(8, 0.10*bidPrice);
				else return spread <= std::max<double>(15, 0.08*bidPrice);
			}
			else
			{
				if (bidPrice < 50) return spread <= std::max<double>(3, 0.1*bidPrice);
				else if (bidPrice < 150) return spread <= std::max<double>(5, 0.06*bidPrice);
				else return spread <= std::max<double>(9, 0.04*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "l"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;
			if (askPrice < 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 200) return spread <= std::max<double>(14, 0.09*bidPrice);
				else if (bidPrice < 400) return spread <= std::max<double>(18, 0.06*bidPrice);
				else return spread <= std::max<double>(24, 0.04*bidPrice);
			}
			else
			{
				if (bidPrice < 200) return spread <= std::max<double>(10, 0.06*bidPrice);
				else if (bidPrice < 400) return spread <= std::max<double>(12, 0.04*bidPrice);
				else return spread <= std::max<double>(16, 0.03*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "v"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;
			if (askPrice < 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 100) return spread <= std::max<double>(14, 0.16*bidPrice);
				else if (bidPrice < 200) return spread <= std::max<double>(16, 0.10*bidPrice);
				else return spread <= std::max<double>(20, 0.06*bidPrice);
			}
			else
			{
				if (bidPrice < 100) return spread <= std::max<double>(8, 0.10*bidPrice);
				else if (bidPrice < 200) return spread <= std::max<double>(10, 0.06*bidPrice);
				else return spread <= std::max<double>(12, 0.04*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "pp"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;
			if (askPrice < 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 200) return spread <= std::max<double>(17, 0.10*bidPrice);
				else if (bidPrice < 500) return spread <= std::max<double>(20, 0.06*bidPrice);
				else return spread <= std::max<double>(30, 0.04*bidPrice);
			}
			else
			{
				if (bidPrice < 200) return spread <= std::max<double>(12, 0.07*bidPrice);
				else if (bidPrice < 500) return spread <= std::max<double>(14, 0.04*bidPrice);
				else return spread <= std::max<double>(20, 0.03*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "i"))
		{
			if (!ask_) return false;
			if (isDynamic_ && instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;
			double askPrice = (double)*ask_ / multiplier;
			if (askPrice < 2) return true;

			if (!bid_) return false;
			if (isDynamic_ && instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= std::max<double>(4, 0.12*bidPrice);
				else if (bidPrice < 150) return spread <= std::max<double>(6, 0.08*bidPrice);
				else return spread <= std::max<double>(12, 0.04*bidPrice);
			}
			else
			{
				if (bidPrice < 50) return spread <= std::max<double>(1.5, 0.05*bidPrice);
				else if (bidPrice < 150) return spread <= std::max<double>(2.5, 0.04*bidPrice);
				else return spread <= std::max<double>(6, 0.02*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "au"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 5) return spread <= std::max<double>(0.3, 0.14*bidPrice);
				else if (bidPrice < 20) return spread <= std::max<double>(0.7, 0.12*bidPrice);
				else return spread <= std::max<double>(2.4, 0.10*bidPrice);
			}
			else
			{
				if (bidPrice < 5) return spread <= std::max<double>(0.2, 0.12*bidPrice);
				else if (bidPrice < 20) return spread <= std::max<double>(0.6, 0.10*bidPrice);
				else return spread <= std::max<double>(2.0, 0.08*bidPrice);
			}
		}
		else if (!strcmp(instrument_.underlyingId, "TA"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= 8;
				else if (bidPrice < 100) return spread <= 10;
				else if (bidPrice < 200) return spread <= 20;
				else if (bidPrice < 300) return spread <= 30;
				else if (bidPrice < 500) return spread <= 50;
				else return spread <= 75;
			}
			else
			{
				if (bidPrice < 50) return spread <= 4;
				else if (bidPrice < 100) return spread <= 6;
				else if (bidPrice < 200) return spread <= 10;
				else if (bidPrice < 300) return spread <= 20;
				else if (bidPrice < 500) return spread <= 30;
				else return spread <= 50;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "MA"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= 5;
				else if (bidPrice < 150) return spread <= 15;
				else if (bidPrice < 250) return spread <= 25;
				else return spread <= 36;
			}
			else
			{
				if (bidPrice < 50) return spread <= 3;
				else if (bidPrice < 150) return spread <= 5;
				else if (bidPrice < 250) return spread <= 15;
				else return spread <= 25;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "RM"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 50) return spread <= 5;
				else if (bidPrice < 100) return spread <= 10;
				else if (bidPrice < 200) return spread <= 20;
				else if (bidPrice < 300) return spread <= 30;
				else return spread <= 45;
			}
			else
			{
				if (bidPrice < 50) return spread <= 3;
				else if (bidPrice < 100) return spread <= 5;
				else if (bidPrice < 200) return spread <= 10;
				else if (bidPrice < 300) return spread <= 20;
				else return spread <= 30;
			}
		}
		else if (!strcmp(instrument_.underlyingId, "ZC"))
		{
			if (!bid_ || !ask_) return false;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			double bidPrice = (double)*bid_ / multiplier;
			double askPrice = (double)*ask_ / multiplier;
			double spread = askPrice - bidPrice;
			if (instrument_.isResponding)
			{
				if (bidPrice < 10) return spread <= 0.8;
				else if (bidPrice < 20) return spread <= 1.6;
				else if (bidPrice < 30) return spread <= 2.4;
				else if (bidPrice < 50) return spread <= 4.0;
				else if (bidPrice < 70) return spread <= 5.6;
				else return spread <= 7.2;
			}
			else
			{
				if (bidPrice < 10) return spread <= 0.6;
				else if (bidPrice < 20) return spread <= 0.8;
				else if (bidPrice < 30) return spread <= 1.6;
				else if (bidPrice < 50) return spread <= 2.4;
				else if (bidPrice < 70) return spread <= 4.0;
				else return spread <= 5.6;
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
			int spread = *ask_ - *bid_;
			if (isDynamic_ && (instrument_.bidSideStatus[level_] != OrderStatus::EXCHANGE_ORDER || instrument_.askSideStatus[level_] != OrderStatus::EXCHANGE_ORDER)) return false;

			int bidVolume = instrument_.bidVolume[level_];
			int askVolume = instrument_.askVolume[level_];
			if (auto& pStrategy = instrument_.pStrategy[level_];
				pStrategy && pStrategy->getTypeId() == StrategyTypeId::FUTURE_MARKETMAKING_STRATEGY && level_ == 0)
			{
				if (instrument_.bidSideStatus[1] == OrderStatus::EXCHANGE_ORDER)
				{
					bidVolume += instrument_.bidVolume[1];
				}
				if (instrument_.askSideStatus[1] == OrderStatus::EXCHANGE_ORDER)
				{
					askVolume += instrument_.askVolume[1];
				}
			}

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
