#include "OptionPricingUtilities.h"
#include "InstrumentDataModel.h"
#include "ZeroCouponYieldCurveData.h"
#include "TradingTimeManager.h"
#include "OrderDataModel.h"

//#include "functions.h"
#include <limits>
#include <cassert>
#include <QSettings>

namespace OptionPricingUtilities
{
	static double _holidayWeight = 1.0;
	static bool _currentDateInitFlag = false;
	static QDate _currentDate;
	static QDateTime _endTradeTime;
	static QSet<QDate> _holidays;
	static QMap<QDate, QPair<int, int>> _interdaysMap;//pair:{normalday,holiday}

	double getTheoreticalPrice(CallPut isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel)
	{
		switch (pricingModel)
		{
		case OptionPricingModel::BlackScholes:
			return getBlackScholes(isCall, S, X, r, T, sig, 0, 3);
		case OptionPricingModel::Blacks76:
			return getBlacks76(isCall, S, X, r, T, sig);
		default:
			return std::numeric_limits<double>::lowest();
		}

	}
	double getBlackScholes(CallPut isCall, double S, double X, double r, double T, double sig, double SK, double KT)
	{
		S = std::max<double>(S, 0);
		T = std::max<double>(T, 0);
		sig = std::max<double>(sig, 0);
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
		if (abs(SK) > EPSILON_FOR_EQUALITY_COMPARISON || abs(KT - 3.0) > EPSILON_FOR_EQUALITY_COMPARISON)
		{
			//adjustment
			double d = w1 * M_SQRT2;
			double nd = ONE_DIVIDE_SQRT2PI * exp(-w1 * w1); //n(d)
			double Q3 = 1. / 6. * S * sqrtz * ((2.0 * sqrtz - d) * nd + z * d1);
			double Q4 = 1. / 24. * S * sqrtz * ((d * d - 1.0 - 3.0 * sqrtz * (d - sqrtz)) * nd + sqrtz * z * d1);
			callprice += SK * Q3 + (KT - 3.0) * Q4;
		}

		if (isCall == CallPut::CALL)
			return callprice;//call
		else
			return callprice + X * e - S;//put
	}

	double getBlacks76(CallPut isCall, double S, double X, double r, double T, double sig)
	{
		S = std::max<double>(S, 0);
		T = std::max<double>(T, 0);
		sig = std::max<double>(sig, 0);
		double rT = r * T;
		double erT = exp(-rT);
		double logSX = log(S / X);
		double sqrtTSigma = sqrt(T) * sig;
		double d1 = (logSX + sqrtTSigma * sqrtTSigma * 0.5) / sqrtTSigma;
		double d2 = d1 - sqrtTSigma;
		double nd1 = erf(d1 * M_SQRT1_2) * 0.5 + 0.5;
		double nd2 = erf(d2 * M_SQRT1_2) * 0.5 + 0.5;
		double callprice = erT * (S * nd1 - X * nd2);
		if (isCall == CallPut::CALL)
		{
			return callprice;//call
		}
		else
		{
			return callprice + erT * (X - S);//put
		}

	}

	double getImpliedVolatility(CallPut callPut, double S, double X, double r, double T, double price, OptionPricingModel pricingModel)
	{
		if (price < EPSILON_FOR_EQUALITY_COMPARISON)
			return 0;
		if (S < EPSILON_FOR_EQUALITY_COMPARISON)
			return 0;
		switch (pricingModel)
		{
		case OptionPricingModel::BlackScholes:
			if ((callPut == CallPut::CALL ? (S - X * exp(-r * T)) : (X * exp(-r * T) - S)) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
			{
				return 0;
			}
			break;
		case OptionPricingModel::Blacks76:
			if ((callPut == CallPut::CALL ? ((S - X) * exp(-r * T)) : ((X - S) * exp(-r * T))) >= price - EPSILON_FOR_EQUALITY_COMPARISON)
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
	}

	//ref: P120 APPENDIX A-24 other than BS model
	//use the models other than BS
	//result is the same as vega()
	double getVega(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
	{
		// 下面的判断不应放在getVega中，因为isSigmaValid=false时返回0.0的目的是为了在将getVega的结果作为权重去拟合wingmodel或基差时
		// 忽略超出范围的点，但作为取vega的函数，getVega不关心sigma是否超出范围，所以这判断应由调用getVega的函数负责
		//if (isSigmaValid(sig) == false) return 0.0;
		if (S < EPSILON_FOR_EQUALITY_COMPARISON) return 0;
		if (sig < EPSILON_FOR_EQUALITY_COMPARISON) return 0;

		double dsig = epsilon * sig;
		double pih = getTheoreticalPrice(CallPut::CALL, S, X, r, T, sig + dsig, pricingModel);
		double pil = getTheoreticalPrice(CallPut::CALL, S, X, r, T, sig - dsig, pricingModel);

		return 0.01 * (pih - pil) / (2.0 * dsig);
	}

	//P118 APPENDIX A-22
	//use the models other than BS
	//result is the same as delta()
	double getDelta(CallPut isCall, double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
	{
		//double epsilon = 0.00001;
		double dS = epsilon * S;
		double pih = getTheoreticalPrice(isCall, S + dS, X, r, T, sig, pricingModel);
		double pil = getTheoreticalPrice(isCall, S - dS, X, r, T, sig, pricingModel);

		return (pih - pil) / (2.0 * dS);
	}

	//ref: P119 APPENDIX A-23
	//use the models other than BS
	//result is the same as gamma()
	double getGamma(double S, double X, double r, double T, double sig, OptionPricingModel pricingModel, double epsilon)
	{
		//double epsilon = 0.001;
		double dS = epsilon * S;
		double pih = getTheoreticalPrice(CallPut::CALL, S + dS, X, r, T, sig, pricingModel);
		double pil = getTheoreticalPrice(CallPut::CALL, S - dS, X, r, T, sig, pricingModel);
		double pim = getTheoreticalPrice(CallPut::CALL, S, X, r, T, sig, pricingModel);

		return (pih + pil - 2.0 * pim) / (dS * dS);
	}

	//THETA
	//ref: P73
	//correspond with http://www.soarcorp.com/black_scholes_calculator.jsp
	//result is almost the same as theta()
	double getTheta(CallPut isCall, double S, double X, double r, double dt, double T, double sig, OptionPricingModel pricingModel)
	{
		//dt is t(1)
		double pih = getTheoreticalPrice(isCall, S, X, r, T - dt, sig, pricingModel);
		double pil = getTheoreticalPrice(isCall, S, X, r, T, sig, pricingModel);
		return pih - pil;
	}

	////SKEW DELTA
	////ref: P119 APPENDIX A-23
	//double getSkewDelta(CallPut isCall, double S, double X, double r, double T, double price, double SK, double KT, double epsilon)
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


	////估计要在别的地方实现的功能，但是在这里是必要的，先做个乞丐版放在这里
	////姑且按照date格式为YYYYMMDD写的
	//time_t dateToTimet(int date)
	//{
	//	tm dt = { 0 };
	//	dt.tm_year = date / 10000 - 1900;
	//	dt.tm_mon = date / 100 % 100;
	//	dt.tm_mday = date % 100;
	//	return mktime(&dt);
	//}

	double expiryDateToDayCounts(QDate expiryDate)
	{
		if (!_interdaysMap.contains(expiryDate))
		{
			int normalDayCount = 0;
			int holidayCount = 0;
			for (auto day = _currentDate.addDays(1); day <= expiryDate; day = day.addDays(1))
			{
				auto weekday = day.dayOfWeek();
				if (weekday == 6 || weekday == 7)
				{
					++holidayCount;
				}
				else
				{
					if (_holidays.contains(day))
					{
						++holidayCount;
					}
					else
					{
						++normalDayCount;
					}
				}
			}
			_interdaysMap[expiryDate] = qMakePair(normalDayCount, holidayCount);
		}
		auto& dayPair = _interdaysMap[expiryDate];
		return dayPair.first + _holidayWeight * dayPair.second;
	}

	double daysToT(double day)
	{
		return day / (250. + 115.* _holidayWeight);
	}

	double intraDayRemainTimeToT(QDateTime currentTime_)
	{
		return daysToT(currentTime_.secsTo(_endTradeTime) / 86400.);
	}

	//一些为了写起来省事的函数
	int getPosition(const InstrumentData &ins)
	{
		//不确定，先这么写
		return ins.longPosition - ins.shortPosition;
	}

	double getS0(const InstrumentData &ins)
	{
		if (ins.instrumentType == InstrumentType::Futures)
		{
			double result;
			if (ins.marketAskVolume != 0 && ins.marketBidVolume != 0)
			{
				result = (double)((ins.marketAskPrice + ins.marketBidPrice) * 0.5) / ins.minTickMultiplier;
			}
			else if (ins.marketAskVolume != 0)
			{
				result = (double)ins.marketAskPrice / ins.minTickMultiplier;
			}
			else if (ins.marketBidVolume != 0)
			{
				result = (double)ins.marketBidPrice / ins.minTickMultiplier;
			}
			else
			{
				result = std::numeric_limits<double>::lowest();
			}
			return result;
		}
		else
		{
			auto baseInstrument = InstrumentDataModel::getInstance().getInstrumentById(ins.baseInstrumentId);
			if (baseInstrument == nullptr)
			{
				return std::numeric_limits<double>::lowest();
			}
			double result;
			if (baseInstrument->marketAskVolume != 0 && baseInstrument->marketBidVolume != 0)
			{
				result = (double)((baseInstrument->marketAskPrice + baseInstrument->marketBidPrice) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
			}
			else if (baseInstrument->marketAskVolume != 0)
			{
				result = (double)baseInstrument->marketAskPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
			}
			else if (baseInstrument->marketBidVolume != 0)
			{
				result = (double)baseInstrument->marketBidPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
			}
			else
			{
				result = std::numeric_limits<double>::lowest();
			}
			return result;
		}
	}

	double getS(const InstrumentData &ins)
	{
		auto baseInstrument = InstrumentDataModel::getInstance().getInstrumentById(ins.baseInstrumentId);
		if (baseInstrument == nullptr)
		{
			return 0;
		}
		int bidVolume = baseInstrument->marketBidVolume;
		int askVolume = baseInstrument->marketAskVolume;
		double bid = (double)baseInstrument->marketBidPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		double ask = (double)baseInstrument->marketAskPrice / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
		double result;
		if (bidVolume != 0 && askVolume != 0)
		{
			result = (bid + ask) * 0.5;
			result += ins.pExpiryData->baseOffset / (double)ins.minTickMultiplier;
		}
		else if (bidVolume != 0)
		{
			result = bid;
			result += ins.pExpiryData->baseOffset / (double)ins.minTickMultiplier;
		}
		else if (askVolume != 0)
		{
			result = ask;
			result += ins.pExpiryData->baseOffset / (double)ins.minTickMultiplier;
		}
		else
		{
			result = std::numeric_limits<double>::lowest();
		}
		return result;
	}

	double getUnderlyingBid(InstrumentData const& instrument_)
	{
		auto pBaseInstrument = instrument_.pBaseInstrument.lock();
		if (!pBaseInstrument) return std::numeric_limits<double>::lowest();
		if (pBaseInstrument->marketBidVolume > 0)
		{
			return static_cast<double>(pBaseInstrument->marketBidPrice) / pBaseInstrument->minTickMultiplier / instrument_.baseInstrumentMultiplier
				+ static_cast<double>(instrument_.pExpiryData->baseOffset + instrument_.offsetAdjustment) / instrument_.minTickMultiplier;
		}
		else
		{
			return std::numeric_limits<double>::lowest();
		}
	}
	double getUnderlyingAsk(InstrumentData const& instrument_)
	{
		auto pBaseInstrument = instrument_.pBaseInstrument.lock();
		if (!pBaseInstrument) return std::numeric_limits<double>::lowest();
		if (pBaseInstrument->marketAskVolume > 0)
		{
			return static_cast<double>(pBaseInstrument->marketAskPrice) / pBaseInstrument->minTickMultiplier / instrument_.baseInstrumentMultiplier
				+ static_cast<double>(instrument_.pExpiryData->baseOffset + instrument_.offsetAdjustment) / instrument_.minTickMultiplier;
		}
		else
		{
			return std::numeric_limits<double>::lowest();
		}
	}

	// 这里有HACK，strike应该用base的minTickMultiplier，但在Rootnet和FTDC取strike时用的是期权的multiplier
	// 所以这里也用期权的multiplier，这样做可以避免取base
	double getX(const InstrumentData &ins)
	{
		return ((double)ins.strike) / ins.minTickMultiplier;
	}

	double getR(const InstrumentData &ins)
	{
		auto& rateIns = ZeroCouponYieldCurveDataModel::getInstance();
		if (ins.yieldcurveId == -1)
		{
			return rateIns.DEFAULT_RATE;
		}
		auto pYieldCurve = rateIns.getYieldCurveById(ins.yieldcurveId);
		if (pYieldCurve == nullptr)
		{
			return rateIns.DEFAULT_RATE;
		}
		else
		{
			return pYieldCurve->getR(getDayT(ins));
		}
	}

	int getDayT(const InstrumentData &ins)
	{
		return QDate::currentDate().daysTo(ins.expiryDate);
	}

	void initHolidays()
	{
		_holidays.clear();
		_interdaysMap.clear();
		QSettings optionPricing(CONFIG_FILE_PATH, QSettings::IniFormat);
		bool successFlag;
		double holidayWeight = optionPricing.value("GlobalSetting/HolidayWeight").toDouble(&successFlag);
		if (successFlag)
		{
			_holidayWeight = holidayWeight;
		}
		auto holidaysList = optionPricing.value("GlobalSetting/Holidays").toStringList();
		for (auto holidayStr : holidaysList)
		{
			QDate holiday = QDate::fromString(holidayStr, "yyyyMMdd");
			_holidays.insert(holiday);
		}
	}

	double getT(const InstrumentData &ins)
	{
		auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(ins.exchangeId);
		if (!_currentDateInitFlag)
		{
			_currentDate = exchangeTime.addSecs(32400).date();
			_endTradeTime = QDateTime(_currentDate, QTime(15, 0));
			_currentDateInitFlag = true;
		}
		auto days = daysToT(expiryDateToDayCounts(ins.expiryDate));
		auto intradayT = intraDayRemainTimeToT(exchangeTime);
		return  std::max<double>(0.0, days + intradayT);
	}

	double getP(const InstrumentData &ins)
	{
		return (double)(ins.marketBidPrice + ins.marketAskPrice) * 0.5 / ins.minTickMultiplier;
	}

	double getImpliedVolatility(BidAsk bidAsk, const InstrumentData &ins, double minSigma, double maxSigma)
	{
		double price = 0;
		switch (bidAsk)
		{
		case BidAsk::ASK:
			switch (ins.kind)
			{
			case CallPut::CALL:
				return getImpliedVolatility(CallPut::CALL, getUnderlyingBid(ins), getX(ins), getR(ins), getT(ins), (double)ins.marketAskPrice / ins.minTickMultiplier, ins.optionPricingModel);
			case CallPut::PUT:
				return getImpliedVolatility(CallPut::PUT, getUnderlyingAsk(ins), getX(ins), getR(ins), getT(ins), (double)ins.marketAskPrice / ins.minTickMultiplier, ins.optionPricingModel);
			default:
				return 0;
			}
			break;
		case BidAsk::BID:
			switch (ins.kind)
			{
			case CallPut::CALL:
				return getImpliedVolatility(CallPut::CALL, getUnderlyingAsk(ins), getX(ins), getR(ins), getT(ins), (double)ins.marketBidPrice / ins.minTickMultiplier, ins.optionPricingModel);
			case CallPut::PUT:
				return getImpliedVolatility(CallPut::PUT, getUnderlyingBid(ins), getX(ins), getR(ins), getT(ins), (double)ins.marketBidPrice / ins.minTickMultiplier, ins.optionPricingModel);
			default:
				return 0;
			}
			break;
		default:
			return 0;
		}
	}

	//计算BlackScholes
	double getBlackScholes(InstrumentData ins)
	{
		return getBlackScholes(ins.kind, getS(ins), getX(ins), getR(ins), getT(ins), (double)ins.theoreticalVolatility);
	}

	//double getInvBlackScholes(InstrumentData ins)
	//{
	//    return getInvBlackScholes(ins.isCall, getS(ins), getX(ins), getR(ins), getT(ins), getP(ins));
	//}


	//计算Greeks
	double getVega(InstrumentData const& ins)
	{
		switch (ins.instrumentType)
		{
		case InstrumentType::Options:
			return getVega(getS0(ins), getX(ins), getR(ins), getT(ins), (double)ins.theoreticalVolatility, ins.optionPricingModel);
		default:
			return 0;
		}
	}

	double getDelta(InstrumentData const& ins)
	{
		switch (ins.instrumentType)
		{
		case InstrumentType::Options:
			return getDelta(ins.kind, getS0(ins), getX(ins), getR(ins), getT(ins), (double)ins.theoreticalVolatility, ins.optionPricingModel);
		case InstrumentType::Futures:
		case InstrumentType::Stock:
		case InstrumentType::ETF:
			return 1;
		default:
			return 0;
		}
	}

	double getGamma(InstrumentData const& ins)
	{
		switch (ins.instrumentType)
		{
		case InstrumentType::Options:
			return getGamma(getS0(ins), getX(ins), getR(ins), getT(ins), (double)ins.theoreticalVolatility, ins.optionPricingModel);
		default:
			return 0;
		}
	}

	double getTheta(InstrumentData const& ins)
	{
		switch (ins.instrumentType)
		{
		case InstrumentType::Options:
			return getTheta(ins.kind, getS0(ins), getX(ins), getR(ins), daysToT(1), getT(ins), (double)ins.theoreticalVolatility, ins.optionPricingModel);
		default:
			return 0;
		}
	}

	//double getSkewDelta(InstrumentData ins)
	//{
	//    return getSkewDelta(ins.isCall, getS(ins), getX(ins), getR(ins), getT(ins), getP(ins));
	//}
	double getTheoreticalBidPrice(InstrumentData const& instrument_, int level_)
	{
		double panicMultiplier = (double)instrument_.pExpiryData->panicModeMultiplier / DOUBLE_MULTIPLIER;
		double spreadManualMultiplier = (double)instrument_.pExpiryData->spreadManualMultiplier / DOUBLE_MULTIPLIER;
		auto callPutType = instrument_.kind;
		if (callPutType == CallPut::CALL)
		{
			auto bidPrice = getUnderlyingBid(instrument_);
			if (bidPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return getTheoreticalPrice(callPutType, bidPrice
				+ (instrument_.baseBidSpread[level_]) / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier,
				getX(instrument_),
				getR(instrument_),
				getT(instrument_),
				(instrument_.volatilityAdjustment / (double)DOUBLE_MULTIPLIER
					+ instrument_.pExpiryData->volOffset / (double)DOUBLE_MULTIPLIER
					+ instrument_.theoreticalVolatility
					+ instrument_.volatilityBidSpread[level_] / (double)DOUBLE_MULTIPLIER * panicMultiplier * spreadManualMultiplier
					), instrument_.optionPricingModel)
				+ instrument_.bidOffset / (double)instrument_.minTickMultiplier;
		}
		else if (callPutType == CallPut::PUT)
		{
			auto askPrice = getUnderlyingAsk(instrument_);
			if (askPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return getTheoreticalPrice(callPutType, askPrice
				+ (-instrument_.baseBidSpread[level_]) / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier,
				getX(instrument_),
				getR(instrument_),
				getT(instrument_),
				(instrument_.volatilityAdjustment / (double)DOUBLE_MULTIPLIER
					+ instrument_.pExpiryData->volOffset / (double)DOUBLE_MULTIPLIER
					+ instrument_.theoreticalVolatility
					+ instrument_.volatilityBidSpread[level_] / (double)DOUBLE_MULTIPLIER * panicMultiplier * spreadManualMultiplier
					), instrument_.optionPricingModel)
				+ instrument_.bidOffset / (double)instrument_.minTickMultiplier;
		}
		else if (instrument_.instrumentType == InstrumentType::Futures)
		{
			auto bidPrice = getUnderlyingBid(instrument_);
			if (bidPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return bidPrice + (instrument_.bidOffset) / (double)instrument_.minTickMultiplier;
		}
		return instrument_.marketBidPrice;
	}

	double getTheoreticalAskPrice(InstrumentData const& instrument_, int level_)
	{
		double panicMultiplier = (double)instrument_.pExpiryData->panicModeMultiplier / DOUBLE_MULTIPLIER;
		double spreadManualMultiplier = (double)instrument_.pExpiryData->spreadManualMultiplier / DOUBLE_MULTIPLIER;
		auto callPutType = instrument_.kind;
		if (callPutType == CallPut::CALL)
		{
			auto askPrice = getUnderlyingAsk(instrument_);
			if (askPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return getTheoreticalPrice(callPutType, askPrice
				+ (instrument_.baseAskSpread[level_]) / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier,
				getX(instrument_),
				getR(instrument_),
				getT(instrument_),
				(instrument_.volatilityAdjustment / (double)DOUBLE_MULTIPLIER
					+ instrument_.pExpiryData->volOffset / (double)DOUBLE_MULTIPLIER
					+ instrument_.theoreticalVolatility
					+ instrument_.volatilityAskSpread[level_] / (double)DOUBLE_MULTIPLIER * panicMultiplier * spreadManualMultiplier
					), instrument_.optionPricingModel)
				+ instrument_.askOffset / (double)instrument_.minTickMultiplier;
		}
		else if (callPutType == CallPut::PUT)
		{
			auto bidPrice = getUnderlyingBid(instrument_);
			if (bidPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return getTheoreticalPrice(callPutType, getS(instrument_)
				+ (-instrument_.baseAskSpread[level_]) / (double)instrument_.minTickMultiplier * panicMultiplier * spreadManualMultiplier,
				getX(instrument_),
				getR(instrument_),
				getT(instrument_),
				(instrument_.volatilityAdjustment / (double)DOUBLE_MULTIPLIER
					+ instrument_.pExpiryData->volOffset / (double)DOUBLE_MULTIPLIER
					+ instrument_.theoreticalVolatility
					+ instrument_.volatilityAskSpread[level_] / (double)DOUBLE_MULTIPLIER * panicMultiplier * spreadManualMultiplier
					), instrument_.optionPricingModel)
				+ instrument_.askOffset / (double)instrument_.minTickMultiplier;
		}
		else if (instrument_.instrumentType == InstrumentType::Futures)
		{
			auto askPrice = getUnderlyingAsk(instrument_);
			if (askPrice == std::numeric_limits<double>::lowest())
				return std::numeric_limits<double>::lowest();
			return askPrice + (instrument_.askOffset) / (double)instrument_.minTickMultiplier;
		}
		return instrument_.marketAskPrice;
	}

	double getTheoreticalPrice(InstrumentData const& instrument_)
	{
		double S = 0;
		double X = 0;
		double R = 0;
		double T = 0;
		double vol = 0;
		CallPut callPutType;
		switch (instrument_.instrumentType)
		{
		case InstrumentType::Options:
			S = getS(instrument_) + instrument_.offsetAdjustment / (double)instrument_.minTickMultiplier;
			X = getX(instrument_);
			R = getR(instrument_);
			T = getT(instrument_);
			vol = (instrument_.volatilityAdjustment / (double)DOUBLE_MULTIPLIER + instrument_.pExpiryData->volOffset / (double)DOUBLE_MULTIPLIER + instrument_.theoreticalVolatility);
			callPutType = instrument_.kind;
			return getTheoreticalPrice(callPutType, S, X, R, T, vol, instrument_.optionPricingModel);
			break;
		case InstrumentType::Futures:
		case InstrumentType::ETF:
		case InstrumentType::Consolidate:
			return getS0(instrument_);
		default:
			return 0;
		}
	}

	//近月判定函数
	bool nearbyMonthChecker(int month_, ExchangeId exchangeId_)
	{
		auto currentMonth = TradingTimeManager::getInstance().getExchangeTime(exchangeId_).date().month();
		return (month_ - currentMonth) % 12 < 2;
	}

	//当月判定函数
	bool currentMonthChecker(QDate expiryDate_, ExchangeId exchangeId_)
	{
		auto currentDate = TradingTimeManager::getInstance().getExchangeTime(exchangeId_).date();
		return currentDate.daysTo(expiryDate_) < 28;
	}

	std::pair<int, int> bestPriceChecker(std::shared_ptr<InstrumentData> pInstrument, int level_)
	{
		int selfBestSideNum = 0;
		int marketSideNum = 0;
		if (pInstrument->marketAskVolume)
		{
			++marketSideNum;
			auto status = pInstrument->ownAskStatus[level_];
			if (status == OrderStatus::EXCHANGE_ORDER
				|| status == OrderStatus::PENDING_DELETE
				|| status == OrderStatus::PARTIAL_FILLED
				|| status == OrderStatus::PARTIAL_DELETED)
			{
				if (pInstrument->ownAskPrice[level_] == pInstrument->marketAskPrice)
				{
					++selfBestSideNum;
				}
			}
		}
		if (pInstrument->marketBidVolume)
		{
			++marketSideNum;
			auto status = pInstrument->ownBidStatus[level_];
			if (status == OrderStatus::EXCHANGE_ORDER
				|| status == OrderStatus::PENDING_DELETE
				|| status == OrderStatus::PARTIAL_FILLED
				|| status == OrderStatus::PARTIAL_DELETED)
			{
				if (pInstrument->ownBidPrice[level_] == pInstrument->marketBidPrice)
				{
					++selfBestSideNum;
				}
			}
		}
		return { selfBestSideNum, marketSideNum };
	}

	bool obligationChecker(std::shared_ptr<InstrumentData> pInstrument, int level_)
	{
		auto underlying = pInstrument->underlyingId;

		if (pInstrument->instrumentType == InstrumentType::Options)
		{
			//来源：《股票期权做市商业务指南（2016年修订）》第三章 报价义务 一、最大买卖价差 二、最小报价数量
			if (underlying == "510050" || underlying == "159919" || underlying == "159901" || underlying == "510180" || underlying == "510300" || underlying.left(2) == "IH")
			{
				switch (pInstrument->ownBidStatus[level_])
				{
				case OrderStatus::PENDING_ADD:
				case OrderStatus::FILLED:
				case OrderStatus::READY:
				case OrderStatus::DELETED:
				case OrderStatus::INSERT_FAILED:
					if (pInstrument->marketAskPrice >= 10 && pInstrument->marketAskPrice > pInstrument->lowerLimit)
					{
						return false;
					}
					break;
				default:
					break;
				}
				switch (pInstrument->ownAskStatus[level_])
				{
				case OrderStatus::PENDING_ADD:
				case OrderStatus::FILLED:
				case OrderStatus::READY:
				case OrderStatus::DELETED:
				case OrderStatus::INSERT_FAILED:
					if (pInstrument->marketBidPrice < pInstrument->upperLimit)
					{
						return false;
					}
					break;
				default:
					break;
				}

				int minVolume = 0;
				switch (pInstrument->tradingStatus)
				{
				case InstrumentTradingStatus::Trading:
					minVolume = 10;
					break;
				case InstrumentTradingStatus::OpenAuction:
				case InstrumentTradingStatus::SupervisedStop:
				case InstrumentTradingStatus::CloseAuction:
					minVolume = 1;
					break;
				default:
					break;
				}
				if (pInstrument->marketAskPrice < 10 || pInstrument->marketAskPrice == pInstrument->lowerLimit)
				{
					if (pInstrument->ownAskVolume[level_] < minVolume)
					{
						return false;
					}
					else
					{
						return true;
					}
				}
				else if (pInstrument->marketBidPrice == pInstrument->upperLimit)
				{
					if (pInstrument->ownBidVolume[level_] < minVolume)
					{
						return false;
					}
					else
					{
						return true;
					}
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < minVolume || pInstrument->ownAskVolume[level_] < minVolume)
						return false;
					double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
					double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
					if (nearbyMonthChecker(pInstrument->expiryDate.month(), pInstrument->exchangeId))
						return spread <= std::max<double>(bidPrice * 0.1, 0.0025);
					else
						return spread <= std::max<double>(bidPrice * 0.2, 0.0025);
				}
			}
			//来源：《中信建投郑州商品交易所白糖期权做市商协议书》第三条 （二）持续报价部分
			else if (underlying == "SR")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 5 || pInstrument->ownAskVolume[level_] < 5)
						return false;
					if (bidPrice < 50)
						return spread <= 6;
					else if (bidPrice < 100)
						return spread <= 8;
					else if (bidPrice < 200)
						return spread <= 16;
					else if (bidPrice < 300)
						return spread <= 24;
					else if (bidPrice < 500)
						return spread <= 40;
					else
						return spread <= 60;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= 4;
					else if (bidPrice < 100)
						return spread <= 6;
					else if (bidPrice < 200)
						return spread <= 8;
					else if (bidPrice < 300)
						return spread <= 16;
					else if (bidPrice < 500)
						return spread <= 24;
					else
						return spread <= 40;
				}
			}
			//来源：《郑州商品交易所棉花期权做市商协议书》第三条，持续报价义务
			else if (underlying == "CF")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 4 || pInstrument->ownAskVolume[level_] < 4)
						return false;
					if (bidPrice < 150)
						return spread <= 12;
					else if (bidPrice < 300)
						return spread <= 24;
					else if (bidPrice < 600)
						return spread <= 48;
					else if (bidPrice < 1000)
						return spread <= 80;
					else if (bidPrice < 1500)
						return spread <= 120;
					else
						return spread <= 160;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 150)
						return spread <= 8;
					else if (bidPrice < 300)
						return spread <= 12;
					else if (bidPrice < 600)
						return spread <= 24;
					else if (bidPrice < 1000)
						return spread <= 48;
					else if (bidPrice < 1500)
						return spread <= 80;
					else
						return spread <= 120;
				}
			}
			else if (underlying == "TA")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 3 || pInstrument->ownAskVolume[level_] < 3)
						return false;
					if (bidPrice < 50)
						return spread <= 8;
					else if (bidPrice < 100)
						return spread <= 10;
					else if (bidPrice < 200)
						return spread <= 20;
					else if (bidPrice < 300)
						return spread <= 30;
					else if (bidPrice < 500)
						return spread <= 50;
					else
						return spread <= 75;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= 4;
					else if (bidPrice < 100)
						return spread <= 6;
					else if (bidPrice < 200)
						return spread <= 10;
					else if (bidPrice < 300)
						return spread <= 20;
					else if (bidPrice < 500)
						return spread <= 30;
					else
						return spread <= 50;
				}
			}
			else if (underlying == "MA")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 3 || pInstrument->ownAskVolume[level_] < 3)
						return false;
					if (bidPrice < 50)
						return spread <= 5;
					else if (bidPrice < 150)
						return spread <= 15;
					else if (bidPrice < 250)
						return spread <= 25;
					else
						return spread <= 36;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= 3;
					else if (bidPrice < 150)
						return spread <= 5;
					else if (bidPrice < 250)
						return spread <= 15;
					else
						return spread <= 25;
				}
			}
			//来源：《郑州商品交易所菜籽粕期权做市商协议书》第七条 1（2）
			else if (underlying == "RM")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 3 || pInstrument->ownAskVolume[level_] < 3)
						return false;
					if (bidPrice < 50)
						return spread <= 5;
					else if (bidPrice < 100)
						return spread <= 10;
					else if (bidPrice < 200)
						return spread <= 20;
					else if (bidPrice < 300)
						return spread <= 30;
					else
						return spread <= 45;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= 3;
					else if (bidPrice < 100)
						return spread <= 5;
					else if (bidPrice < 200)
						return spread <= 10;
					else if (bidPrice < 300)
						return spread <= 20;
					else
						return spread <= 30;
				}
			}
			//来源：《关于征集动力煤期权做市商的通知》附件4 二、(三)
			else if (underlying == "ZC")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 3 || pInstrument->ownAskVolume[level_] < 3)
						return false;
					if (bidPrice < 10)
						return spread <= 0.8;
					else if (bidPrice < 20)
						return spread <= 1.6;
					else if (bidPrice < 30)
						return spread <= 2.4;
					else if (bidPrice < 50)
						return spread <= 4.0;
					else if (bidPrice < 70)
						return spread <= 5.6;
					else
						return spread <= 7.2;
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 10)
						return spread <= 0.6;
					else if (bidPrice < 20)
						return spread <= 0.8;
					else if (bidPrice < 30)
						return spread <= 1.6;
					else if (bidPrice < 50)
						return spread <= 2.4;
					else if (bidPrice < 70)
						return spread <= 4.0;
					else
						return spread <= 5.6;
				}
			}
			//来源：《天胶期权做市方案》一
			else if (underlying == "ru")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 500)
						return spread <= std::max<double>(bidPrice * 0.14, 20);
					else if (bidPrice < 1500)
						return spread <= std::max<double>(bidPrice * 0.12, 70);
					else
						return spread <= std::max<double>(bidPrice * 0.1, 180);
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 2 || pInstrument->ownAskVolume[level_] < 2)
						return false;
					if (bidPrice < 500)
						return spread <= std::max<double>(bidPrice * 0.14, 20);
					else if (bidPrice < 1500)
						return spread <= std::max<double>(bidPrice * 0.12, 70);
					else
						return spread <= std::max<double>(bidPrice * 0.1, 180);
				}
			}
			//来源：《大连商品交易所期权做市商协议书》第五条（一）2
			else if (underlying == "c")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 5)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 5 || pInstrument->ownAskVolume[level_] < 5)
						return false;
					if (bidPrice < 50)
						return spread <= std::max<double>(bidPrice * 0.16, 4);
					else if (bidPrice < 150)
						return spread <= std::max<double>(bidPrice * 0.1, 8);
					else
						return spread <= std::max<double>(bidPrice * 0.08, 15);
				}
				else
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 10)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= std::max<double>(bidPrice * 0.1, 3);
					else if (bidPrice < 150)
						return spread <= std::max<double>(bidPrice * 0.06, 5);
					else
						return spread <= std::max<double>(bidPrice * 0.04, 9);
				}
			}
			else if (underlying == "l")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 1)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.09, 14);
					else if (bidPrice < 400)
						return spread <= std::max<double>(bidPrice * 0.06, 18);
					else
						return spread <= std::max<double>(bidPrice * 0.04, 24);
				}
				else
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 10)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.06, 10);
					else if (bidPrice < 400)
						return spread <= std::max<double>(bidPrice * 0.04, 12);
					else
						return spread <= std::max<double>(bidPrice * 0.03, 16);
				}
			}
			else if (underlying == "v")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 1)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 100)
						return spread <= std::max<double>(bidPrice * 0.16, 14);
					else if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.10, 16);
					else
						return spread <= std::max<double>(bidPrice * 0.06, 20);
				}
				else
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 10)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 100)
						return spread <= std::max<double>(bidPrice * 0.10, 8);
					else if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.06, 10);
					else
						return spread <= std::max<double>(bidPrice * 0.04, 12);
				}
			}
			else if (underlying == "pp")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 1)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.10, 17);
					else if (bidPrice < 500)
						return spread <= std::max<double>(bidPrice * 0.06, 20);
					else
						return spread <= std::max<double>(bidPrice * 0.04, 30);
				}
				else
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 10)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 200)
						return spread <= std::max<double>(bidPrice * 0.07, 12);
					else if (bidPrice < 500)
						return spread <= std::max<double>(bidPrice * 0.04, 14);
					else
						return spread <= std::max<double>(bidPrice * 0.03, 20);
				}
			}
			else if (underlying == "i")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 1)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 50)
						return spread <= std::max<double>(bidPrice * 0.12, 4);
					else if (bidPrice < 150)
						return spread <= std::max<double>(bidPrice * 0.08, 6);
					else
						return spread <= std::max<double>(bidPrice * 0.04, 12);
				}
				else
				{
					if (askPrice <= 2.0 && pInstrument->ownAskVolume[level_] >= 10)
					{
						return true;
					}
					if (pInstrument->ownBidVolume[level_] < 10 || pInstrument->ownAskVolume[level_] < 10)
						return false;
					if (bidPrice < 50)
						return spread <= std::max<double>(bidPrice * 0.05, 1.5);
					else if (bidPrice < 150)
						return spread <= std::max<double>(bidPrice * 0.04, 2.5);
					else
						return spread <= std::max<double>(bidPrice * 0.02, 6);
				}
			}
			//来源：《关于黄金期权集中仿真做市的说明》
			else if (underlying == "au")
			{
				if (pInstrument->ownAskStatus[level_] == OrderStatus::PENDING_ADD || pInstrument->ownBidStatus[level_] == OrderStatus::PENDING_ADD) return false;
				double askPrice = pInstrument->ownAskPrice[level_] / (double)pInstrument->minTickMultiplier;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = askPrice - bidPrice;
				if (pInstrument->isResponding)
				{
					if (pInstrument->ownBidVolume[level_] < 1 || pInstrument->ownAskVolume[level_] < 1)
						return false;
					if (bidPrice < 5)
						return spread <= std::max<double>(bidPrice * 0.14, 0.3);
					else if (bidPrice < 20)
						return spread <= std::max<double>(bidPrice * 0.12, 0.7);
					else
						return spread <= std::max<double>(bidPrice * 0.10, 2.4);
				}
				else
				{
					if (pInstrument->ownBidVolume[level_] < 2 || pInstrument->ownAskVolume[level_] < 2)
						return false;
					if (bidPrice < 5)
						return spread <= std::max<double>(bidPrice * 0.12, 0.2);
					else if (bidPrice < 20)
						return spread <= std::max<double>(bidPrice * 0.10, 0.6);
					else
						return spread <= std::max<double>(bidPrice * 0.08, 2.0);
				}
			}
			else if (underlying == "IO")
			{
				if (pInstrument->marketAskPrice < 5 || pInstrument->marketAskPrice == pInstrument->lowerLimit)
				{
					return true;
				}
				if (pInstrument->marketBidPrice == pInstrument->upperLimit)
				{
					return true;
				}
				switch (pInstrument->ownBidStatus[level_])
				{
				case OrderStatus::PENDING_ADD:
				case OrderStatus::FILLED:
				case OrderStatus::READY:
				case OrderStatus::DELETED:
				case OrderStatus::INSERT_FAILED:
					return false;
				default:
					break;
				}
				switch (pInstrument->ownAskStatus[level_])
				{
				case OrderStatus::PENDING_ADD:
				case OrderStatus::FILLED:
				case OrderStatus::READY:
				case OrderStatus::DELETED:
				case OrderStatus::INSERT_FAILED:
					return false;
				default:
					break;
				}
				int minVolume = 0;
				switch (pInstrument->tradingStatus)
				{
				case InstrumentTradingStatus::Trading:
					minVolume = 3;
					break;
				case InstrumentTradingStatus::OpenAuction:
				case InstrumentTradingStatus::SupervisedStop:
				case InstrumentTradingStatus::CloseAuction:
					minVolume = 1;
					break;
				default:
					break;
				}
				if (pInstrument->ownBidVolume[level_] < minVolume || pInstrument->ownAskVolume[level_] < minVolume)
					return false;
				double bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
				double spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
				if (currentMonthChecker(pInstrument->expiryDate, pInstrument->exchangeId))
				{
					if (bidPrice < 10)
						return spread <= 0.6;
					else if (bidPrice < 20)
						return spread <= 1;
					else if (bidPrice < 50)
						return spread <= 2.6;
					else if (bidPrice < 100)
						return spread <= 5;
					else if (bidPrice < 250)
						return spread <= 8;
					else if (bidPrice < 500)
						return spread <= 15;
					else if (bidPrice < 1000)
						return spread <= 30;
					else if (bidPrice < 2000)
						return spread <= 60;
					else
						return spread <= 120;
				}
				else
				{
					if (bidPrice < 10)
						return spread <= 1;
					else if (bidPrice < 20)
						return spread <= 2;
					else if (bidPrice < 50)
						return spread <= 4;
					else if (bidPrice < 100)
						return spread <= 8;
					else if (bidPrice < 250)
						return spread <= 15;
					else if (bidPrice < 500)
						return spread <= 25;
					else if (bidPrice < 1000)
						return spread <= 50;
					else if (bidPrice < 2000)
						return spread <= 100;
					else
						return spread <= 200;
				}
			}
			else
			{
				return false;
			}
		}
		else
		{
			//期货情形，为期货做市预留
			//默认期货不满足义务，不加入统计
			return false;
		}
	}

	//仅用于连续
	double spreadRatio(std::shared_ptr<InstrumentData> pInstrument, bool selfSpreadFlag, int level_)
	{
		auto underlying = pInstrument->underlyingId;

		double bidPrice, spread;
		if (selfSpreadFlag)
		{
			bidPrice = pInstrument->ownBidPrice[level_] / (double)pInstrument->minTickMultiplier;
			spread = (pInstrument->ownAskPrice[level_] - pInstrument->ownBidPrice[level_]) / (double)pInstrument->minTickMultiplier;
		}
		else
		{
			//有五档行情剔除自己
			if (pInstrument->marketBidVolume2 || pInstrument->marketAskVolume2)
			{
				double askPrice;
				if (OrderDataModel::getInstance().isUnfinishedStatus(pInstrument->ownBidStatus[level_])
					&& pInstrument->marketBidPrice == pInstrument->ownBidPrice[level_]
					&& pInstrument->marketBidVolume == pInstrument->ownBidVolume[level_])
				{
					bidPrice = pInstrument->marketBidPrice2 / (double)pInstrument->minTickMultiplier;
				}
				else
				{
					bidPrice = pInstrument->marketBidPrice / (double)pInstrument->minTickMultiplier;
				}
				if (OrderDataModel::getInstance().isUnfinishedStatus(pInstrument->ownAskStatus[level_])
					&& pInstrument->marketAskPrice == pInstrument->ownAskPrice[level_]
					&& pInstrument->marketAskVolume == pInstrument->ownAskVolume[level_])
				{
					askPrice = pInstrument->marketAskPrice2 / (double)pInstrument->minTickMultiplier;
				}
				else
				{
					askPrice = pInstrument->marketAskPrice / (double)pInstrument->minTickMultiplier;
				}
				spread = askPrice - bidPrice;
			}
			else//没有五档仍然包括自己
			{
				bidPrice = pInstrument->marketBidPrice / (double)pInstrument->minTickMultiplier;
				spread = (pInstrument->marketAskPrice - pInstrument->marketBidPrice) / (double)pInstrument->minTickMultiplier;
			}
		}
		if (pInstrument->instrumentType == InstrumentType::Options)
		{
			if (underlying == "510050" || underlying == "159919" || underlying == "159901" || underlying == "510180" || underlying == "510300" || underlying.left(2) == "IH")
			{
				if (nearbyMonthChecker(pInstrument->expiryDate.month(), pInstrument->exchangeId))
					return spread / std::max<double>(bidPrice * 0.1, 0.0025);
				else
					return spread / std::max<double>(bidPrice * 0.2, 0.0025);
			}
			else if (underlying == "SR")
			{
				if (bidPrice < 50)
					return spread / 4;
				else if (bidPrice < 100)
					return spread / 6;
				else if (bidPrice < 200)
					return spread / 8;
				else if (bidPrice < 300)
					return spread / 16;
				else if (bidPrice < 500)
					return spread / 24;
				else
					return spread / 40;
			}
			else if (underlying == "CF")
			{
				if (bidPrice < 150)
					return spread / 8;
				else if (bidPrice < 300)
					return spread / 12;
				else if (bidPrice < 600)
					return spread / 24;
				else if (bidPrice < 900)
					return spread / 48;
				else if (bidPrice < 1500)
					return spread / 80;
				else
					return spread / 120;
			}
			else if (underlying == "TA")
			{
				if (bidPrice < 50)
					return spread / 4;
				else if (bidPrice < 100)
					return spread / 6;
				else if (bidPrice < 200)
					return spread / 10;
				else if (bidPrice < 300)
					return spread / 20;
				else if (bidPrice < 500)
					return spread / 30;
				else
					return spread / 50;
			}
			else if (underlying == "MA")
			{
				if (bidPrice < 50)
					return spread / 3;
				else if (bidPrice < 150)
					return spread / 5;
				else if (bidPrice < 250)
					return spread / 15;
				else
					return spread / 25;
			}
			else if (underlying == "RM")
			{
				if (bidPrice < 50)
					return spread / 3;
				else if (bidPrice < 100)
					return spread / 5;
				else if (bidPrice < 200)
					return spread / 10;
				else if (bidPrice < 300)
					return spread / 20;
				else
					return spread / 30;
			}
			else if (underlying == "ZC")
			{
				if (bidPrice < 10)
					return spread / 0.6;
				else if (bidPrice < 20)
					return spread / 0.8;
				else if (bidPrice < 30)
					return spread / 1.6;
				else if (bidPrice < 50)
					return spread / 2.4;
				else if (bidPrice < 70)
					return spread / 4.0;
				else
					return spread / 5.6;
			}
			else if (underlying == "ru")
			{
				if (bidPrice < 500)
					return spread / std::max<double>(bidPrice * 0.14, 20);
				else if (bidPrice < 1500)
					return spread / std::max<double>(bidPrice * 0.12, 70);
				else
					return spread / std::max<double>(bidPrice * 0.1, 180);
			}
			else if (underlying == "c")
			{
				if (bidPrice < 50)
					return spread / std::max<double>(bidPrice * 0.1, 3);
				else if (bidPrice < 150)
					return spread / std::max<double>(bidPrice * 0.06, 5);
				else
					return spread / std::max<double>(bidPrice * 0.04, 9);
			}
			else if (underlying == "l")
			{
				if (bidPrice < 200)
					return spread / std::max<double>(bidPrice * 0.06, 10);
				else if (bidPrice < 400)
					return spread / std::max<double>(bidPrice * 0.04, 12);
				else
					return spread / std::max<double>(bidPrice * 0.03, 16);
			}
			else if (underlying == "v")
			{
				if (bidPrice < 100)
					return spread / std::max<double>(bidPrice * 0.10, 8);
				else if (bidPrice < 200)
					return spread / std::max<double>(bidPrice * 0.06, 10);
				else
					return spread / std::max<double>(bidPrice * 0.04, 12);
			}
			else if (underlying == "pp")
			{
				if (bidPrice < 200)
					return spread / std::max<double>(bidPrice * 0.07, 12);
				else if (bidPrice < 500)
					return spread / std::max<double>(bidPrice * 0.04, 14);
				else
					return spread / std::max<double>(bidPrice * 0.03, 20);
			}
			else if (underlying == "i")
			{
				if (bidPrice < 50)
					return spread / std::max<double>(bidPrice * 0.05, 1.5);
				else if (bidPrice < 150)
					return spread / std::max<double>(bidPrice * 0.04, 2.5);
				else
					return spread / std::max<double>(bidPrice * 0.02, 6);
			}
			else if (underlying == "au")
			{
				if (bidPrice < 5)
					return spread / std::max<double>(bidPrice * 0.12, 0.2);
				else if (bidPrice < 20)
					return spread / std::max<double>(bidPrice * 0.10, 0.6);
				else
					return spread / std::max<double>(bidPrice * 0.08, 2.0);
			}
			else if (underlying == "IO")
			{
				if (currentMonthChecker(pInstrument->expiryDate, pInstrument->exchangeId))
				{
					if (bidPrice < 10)
						return spread / 0.6;
					else if (bidPrice < 20)
						return spread / 1;
					else if (bidPrice < 50)
						return spread / 2.6;
					else if (bidPrice < 100)
						return spread / 5;
					else if (bidPrice < 250)
						return spread / 8;
					else if (bidPrice < 500)
						return spread / 15;
					else if (bidPrice < 1000)
						return spread / 30;
					else if (bidPrice < 2000)
						return spread / 60;
					else
						return spread / 120;
				}
				else
				{
					if (bidPrice < 10)
						return spread / 1;
					else if (bidPrice < 20)
						return spread / 2;
					else if (bidPrice < 50)
						return spread / 4;
					else if (bidPrice < 100)
						return spread / 8;
					else if (bidPrice < 250)
						return spread / 15;
					else if (bidPrice < 500)
						return spread / 25;
					else if (bidPrice < 1000)
						return spread / 50;
					else if (bidPrice < 2000)
						return spread / 100;
					else
						return spread / 200;
				}
			}
			else
			{
				return 0.0;
			}
		}
		else
		{
			//期货情形，为期货做市预留
			return 0.0;
		}
	}
}

