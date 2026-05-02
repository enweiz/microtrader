/*************************************************************************
	> File Name: OptionMarketMakerSystem/IVolatilityCurve.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 21 Aug 2018 02:22:41 PM CST
 ************************************************************************/
#include "VolatilityCurveBase.h"
#include "InstrumentManager.h"
#include "OptionPricingUtility.h"
#include "DatabaseManager.h"

#include <chrono>
#include <algorithm>

using namespace std;
using namespace date;

VolatilityCurveBase::VolatilityCurveBase(DatabaseVolatilityCurve const& databaseCurve_):
    _name(databaseCurve_.name),
    _curveTypeId(databaseCurve_.curveTypeId),
    _exchangeId(databaseCurve_.exchangeId),
    _underlyingId(databaseCurve_.underlyingId),
    _expDate(longToExpiryDate(databaseCurve_.expDate)),
    _futureReferencePrice(databaseCurve_.futureReferencePrice),
    _minSigma(databaseCurve_.minSigma),
    _maxSigma(databaseCurve_.maxSigma),
    _minSpot(databaseCurve_.minSpot),
    _maxSpot(databaseCurve_.maxSpot),
    _shouldAutoFitCurve(databaseCurve_.shouldAutoFitCurve),
    _shouldAutoFitOffset(databaseCurve_.shouldAutoFitOffset),
    _isFutureReferencePriceFixed(databaseCurve_.isFutureReferencePriceFixed),
    _isApplied(databaseCurve_.isApplied)
{
}

VolatilityCurveBase::VolatilityCurveBase(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_) :
    _name(name_),
    _curveTypeId(curveTypeId_),
    _exchangeId(exchangeId_),
    _underlyingId(underlyingId_),
    _expDate(expDate_),
    _minSigma(minSigma_),
    _maxSigma(maxSigma_),
    _minSpot(minSpot_),
    _maxSpot(maxSpot_)
{
}

void VolatilityCurveBase::fillInputData()
{
    if (!InstrumentManager::getInstance().isReady())
    {
        LOG4CPLUS_ERROR(_logger, "不拟合曲线！Instrument Manager is not Ready!");
        return;
    }
    if (_putInstruments.size() < 1)
    {
       /* LOG4CPLUS_ERROR(_logger, "不拟合曲线！因为没有数据！");*/
        return;
    }
    int numOfNonzeroVega = 0;
    _fitInputData.clear();
    // 先遍历put
    for (auto pInstrument : _putInstruments)
    {
        Instrument& putInstrument = *pInstrument;
        if (putInstrument.isDeleted) continue;
        if (putInstrument.isExcludeFromCurveFitting) continue;
        if (!putInstrument.pPairInstrument) continue;
        Instrument& callInstrument = *(putInstrument.pPairInstrument);
        if (callInstrument.isDeleted) continue;
        double putX = OptionPricingUtility::getX(putInstrument);
        double putBidSigma = putInstrument.bidImpliedVolatility;
        double putAskSigma = putInstrument.askImpliedVolatility;
        double callBidSigma = callInstrument.bidImpliedVolatility;
        double callAskSigma = callInstrument.askImpliedVolatility;
        if ((putInstrument.bid1VolumeOnMarket == 0 && callInstrument.bid1VolumeOnMarket == 0)
                || (putInstrument.ask1VolumeOnMarket == 0 && callInstrument.ask1VolumeOnMarket == 0))
        {
            continue;
        }
        if (putInstrument.bid1VolumeOnMarket == 0) putBidSigma = 0;
        if (putInstrument.ask1VolumeOnMarket == 0) putAskSigma = numeric_limits<double>::max();
        if (callInstrument.bid1VolumeOnMarket == 0) callBidSigma = 0;
        if (callInstrument.ask1VolumeOnMarket == 0) callAskSigma = numeric_limits<double>::max();
        vector<double> sigmaVec{callBidSigma, callAskSigma, putBidSigma, putAskSigma};
        std::sort(sigmaVec.begin(), sigmaVec.end());
        double bidSigma = sigmaVec[1];
        double askSigma = sigmaVec[2];
        //此处可加入根据挂单量加权的逻辑
        if (bidSigma == 0 && askSigma == 0) continue;
        double volatility = putInstrument.theoreticalVolatility / (double)DOUBLE_MULTIPLIER;
        double vega = volatility > 0? OptionPricingUtility::getVega(putInstrument) : 0.0;
        VolatilityCurveBase::FitData fitData;
        fitData.strike = putX;
        fitData.vega = vega;
        fitData.sigma = (bidSigma + askSigma) / 2;
        if (fitData.vega > EPSILON_FOR_EQUALITY_COMPARISON) numOfNonzeroVega++;
        _fitInputData.push_back(fitData);
    }
    if (numOfNonzeroVega == 0)
    {
        for (auto& data : _fitInputData) data.vega = 1;
        /*LOG4CPLUS_INFO(_logger, "曲线" << _name << "权重都为0，改为等权重！");*/
    }
}

void VolatilityCurveBase::setBaseOffset(double S)
{
    for (auto pInstrument : _callInstruments)
    {
        auto S0 = OptionPricingUtility::getS0(*pInstrument);
		pInstrument->pExpiry->impliedBaseOffset = (S - S0)*DOUBLE_MULTIPLIER + 0.5;
		return;
    }
    for (auto pInstrument : _putInstruments)
    {
		auto S0 = OptionPricingUtility::getS0(*pInstrument);
		pInstrument->pExpiry->impliedBaseOffset = (S - S0)*DOUBLE_MULTIPLIER + 0.5;
		return;
    }
}

FittingResult VolatilityCurveBase::fitOffset()
{
	if (!InstrumentManager::getInstance().isReady())
	{
		LOG4CPLUS_INFO(_logger, "不拟合基差！Instrument Manager is not Ready!");
		return FittingResult::Failed;
	}
	if (_callInstruments.size() < 1)
	{
		LOG4CPLUS_INFO(_logger, "不拟合基差！因为没有数据点！");
		return FittingResult::Failed;
	}
	double T = OptionPricingUtility::getT(**(_callInstruments.begin()));
	double r = OptionPricingUtility::getR(**(_callInstruments.begin()));
	//LOG4CPLUS_DEBUG(_logger, "Fit offset(" << _name << "), T=" << T << ",r=" << r);

	double currentS = 0.0;
	std::vector<pair<double, double>> ss;    // 自动初始化为0.0

	vector<pair<Instrument, Instrument>> callPutInstruments;
	for (auto pPutInstrument : _putInstruments)
	{
		Instrument &putInstrument = *pPutInstrument;
		if (!putInstrument.pPairInstrument)
		{
			continue;
		}

		Instrument &callInstrument = *putInstrument.pPairInstrument;
		//拟合基差去除回应报价点
		if (putInstrument.isResponding || callInstrument.isResponding)
		{
			continue;
		}

		InstrumentTradingStatus callStatus = callInstrument.tradingStatus;
		InstrumentTradingStatus putStatus = putInstrument.tradingStatus;
		if (callStatus != InstrumentTradingStatus::Trading || putStatus != InstrumentTradingStatus::Trading)
		{
			LOG4CPLUS_DEBUG(_logger, "Call[" << callInstrument.instrumentId << "]或Put[" << putInstrument.instrumentId << "]行情["
				<< static_cast<int>(callStatus) << "," << static_cast<int>(putStatus) << "]不对，忽略！");
			continue;
		}
		callPutInstruments.push_back(make_pair(putInstrument, callInstrument));
	}
	//LOG4CPLUS_DEBUG(_logger, "Finished copying instruments...");

	for (auto instrumentPair : callPutInstruments)
	{
		Instrument putInstrument = instrumentPair.first;
		int X = putInstrument.strike;

		Instrument callInstrument = instrumentPair.second;
		int64_t putBid = putInstrument.bid1PriceOnMarket;
		int64_t putAsk = putInstrument.ask1PriceOnMarket;
		int64_t callBid = callInstrument.bid1PriceOnMarket;
		int64_t callAsk = callInstrument.ask1PriceOnMarket;
		if (putBid == 0 || putAsk == 0 || callBid == 0 || callBid == 0) continue;
		double impliedSpotBid = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putAsk, callBid, putInstrument.optionPricingModel);
		double impliedSpotAsk = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putBid, callAsk, putInstrument.optionPricingModel);
		double singleS = (impliedSpotBid + impliedSpotAsk) * 0.5 / putInstrument.minTickMultiplier;
		double spread = impliedSpotAsk - impliedSpotBid;
		//LOG4CPLUS_DEBUG(_logger, "拟合基差：CallBid[" << callBid << "],CallAsk[" << callAsk << "],PutBid[" << putBid << "],PutAsk[" << putAsk
		//	<< "],X[" << X << "],r[" << r << "]->ImpliedBid=" << impliedSpotBid << ", ImpliedAsk=" << impliedSpotAsk
		//	<< ", singleS=" << singleS << ", spread=" << spread << ", minTickMultiplier=" << putInstrument.minTickMultiplier);
		double rawX = OptionPricingUtility::getX(putInstrument);
		if (rawX >= _minSpot && _maxSpot >= rawX && spread != 0)
		{
			ss.push_back(make_pair(singleS, spread));
		}
	}

	//不去除极端值
	////去掉最大的10%和最小的10%
	//int trimNum = round((double)ss.size() * 0.1);
	////int trimNum = 1;
	//if (trimNum != 0)
	//{
	//	sort(ss.begin(), ss.end(), [](pair<double, double> &a, pair<double, double> &b) {return a.first < b.first; });
	//	for (int i = 0; i < trimNum; ++i)
	//	{
	//		ss.erase(ss.begin());
	//		ss.erase(ss.end() - 1);
	//	}
	//}

	//极端情况没有一个有效点，直接返回
	if (ss.size() == 0)
	{
		LOG4CPLUS_ERROR(_logger, "无法拟合基差，因为无有效点！" << _name);
		return FittingResult::Failed;
	}
	double sumOfS = 0.0, sumOfInverseSpread = 0.0;
	for (size_t k = 0; k < ss.size(); k++)
	{
		sumOfInverseSpread += 1 / ss[k].second;
		sumOfS += 1 / ss[k].second * ss[k].first;
	}

	//极端情况下有可能所有vega为零
	if (abs(sumOfInverseSpread) > EPSILON_FOR_EQUALITY_COMPARISON)
	{
		currentS = sumOfS / sumOfInverseSpread;
		LOG4CPLUS_INFO(_logger, "拟合基差-->" << currentS);
		setBaseOffset(currentS);
	}

	return FittingResult::Good;
}

bool VolatilityCurveBase::isJustFitted() const
{
    using namespace std::chrono;
    auto now = system_clock::now();
    return duration_cast<seconds>(now - _lastFitTime).count() < 5;
}

DatabaseVolatilityCurve VolatilityCurveBase::toDatabaseCurve() const
{
    DatabaseVolatilityCurve databaseCurve;
    databaseCurve.curveTypeId = _curveTypeId;
    databaseCurve.exchangeId = _exchangeId;
    databaseCurve.underlyingId = _underlyingId;
    databaseCurve.expDate = expiryDateToLong(_expDate);
    databaseCurve.name = _name;
    databaseCurve.futureReferencePrice = _futureReferencePrice;
    databaseCurve.curveTypeId = _curveTypeId;
    databaseCurve.minSigma = _minSigma;
    databaseCurve.maxSigma = _maxSigma;
    databaseCurve.minSpot = _minSpot;
    databaseCurve.maxSpot = _maxSpot;
    databaseCurve.shouldAutoFitCurve = _shouldAutoFitCurve;
    databaseCurve.shouldAutoFitOffset = _shouldAutoFitOffset;
    databaseCurve.isFutureReferencePriceFixed = _isFutureReferencePriceFixed;
    databaseCurve.isApplied = _isApplied;
    databaseCurve.parameters = getParameters();

    return databaseCurve;    
}

std::string VolatilityCurveBase::toString() const
{
    using namespace std::chrono;
    stringstream ss;
    ss << "name" << LEVEL_3_DELIMINATOR << _name << LEVEL_2_DELIMINATOR
        << "curveTypeId" << LEVEL_3_DELIMINATOR << _curveTypeId << LEVEL_2_DELIMINATOR
        << "exchagneId" << LEVEL_3_DELIMINATOR << _exchangeId << LEVEL_2_DELIMINATOR
        << "underlyingId" << LEVEL_3_DELIMINATOR << _underlyingId << LEVEL_2_DELIMINATOR
        << "expDate" << LEVEL_3_DELIMINATOR << _expDate << LEVEL_2_DELIMINATOR
        << "isFutureReferenceFix" << LEVEL_3_DELIMINATOR << _isFutureReferencePriceFixed << LEVEL_2_DELIMINATOR
        << "isApplied" << LEVEL_3_DELIMINATOR << _isApplied << LEVEL_2_DELIMINATOR
        << "shouldAutoFitCurve" << LEVEL_3_DELIMINATOR << _shouldAutoFitCurve << LEVEL_2_DELIMINATOR
        << "shouldAutoFitOffset" << LEVEL_3_DELIMINATOR << _shouldAutoFitOffset << LEVEL_2_DELIMINATOR
        << "refitRequested" << LEVEL_3_DELIMINATOR << _refitRequested << LEVEL_2_DELIMINATOR
        << "lastFitTime" << LEVEL_3_DELIMINATOR << systemTimePointToString(_lastFitTime) << LEVEL_2_DELIMINATOR
        << "futureReferencePrice" << LEVEL_3_DELIMINATOR << _futureReferencePrice << LEVEL_2_DELIMINATOR
        << "maxSpot" << LEVEL_3_DELIMINATOR << _maxSpot << LEVEL_2_DELIMINATOR
        << "minSpot" << LEVEL_3_DELIMINATOR << _minSpot << LEVEL_2_DELIMINATOR
        << "maxSigma" << LEVEL_3_DELIMINATOR << _maxSigma << LEVEL_2_DELIMINATOR
        << "minSigma" << LEVEL_3_DELIMINATOR << _minSigma << LEVEL_2_DELIMINATOR
        << "parameters" << LEVEL_3_DELIMINATOR << getParameters() << LEVEL_2_DELIMINATOR;
    return ss.str();
    
}

void VolatilityCurveBase::insertInstrument(Instrument* pInstrument_)
{
    if (!pInstrument_) 
    {
        LOG4CPLUS_ERROR(_logger, "nullptr to instrument in inserted");
        return;
    }
    switch (pInstrument_->isCall)
    {
        case CALL:
            _callInstruments.insert(pInstrument_);
            break;
        case PUT:
            _putInstruments.insert(pInstrument_);
            break;
        default:
            break;
    }
}
