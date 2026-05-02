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
#include "TradingTimeManager.h"

#include <chrono>
#include <algorithm>

using namespace std;
using namespace date;

VolatilityCurveBase::VolatilityCurveBase(DatabaseVolatilityCurve const& databaseCurve_) :
	_name(databaseCurve_.name),
	_curveTypeId(databaseCurve_.curveTypeId),
	_futureReferencePrice(databaseCurve_.futureReferencePrice),
	_minSigma(databaseCurve_.minSigma),
	_maxSigma(databaseCurve_.maxSigma),
	_minSpot(databaseCurve_.minSpot),
	_maxSpot(databaseCurve_.maxSpot),
    // _excludedStrikes(databaseCurve_.excludedStrikes),
	_shouldAutoFitCurve(databaseCurve_.shouldAutoFitCurve),
	_isFutureReferencePriceFixed(databaseCurve_.isFutureReferencePriceFixed),
	_isApplied(databaseCurve_.isApplied),
	// 迁移权益
    // _parameterStrOld(databaseCurve_.parametersOld),
	// 迁移权益end
	_shouldAutoFitOffset(databaseCurve_.shouldAutoFitOffset),
	//dev新增
	_pExpiry(databaseCurve_.pExpiry)
	//dev新增end
{
	//dev新的实现
	setTimeToExpiry();
	//dev新的实现end
}

//dev新增
VolatilityCurveBase::VolatilityCurveBase(std::string name_, Expiry* pExpiry_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_, CurveTypeId curveTypeId_) :
    _name(name_),
    _curveTypeId(curveTypeId_),
    _minSigma(minSigma_),
    _maxSigma(maxSigma_),
    _minSpot(minSpot_),
    _maxSpot(maxSpot_),
    _pExpiry(pExpiry_)
{
    setTimeToExpiry();
}

void VolatilityCurveBase::setTimeToExpiry()
{
	OptionPricingUtility::setT(_pExpiry);
}

//dev新增end


void VolatilityCurveBase::fillInputData()
{
	if (!InstrumentManager::getInstance().isReady())
	{
		LOG4CPLUS_ERROR(_logger, "不拟合曲线！Instrument Manager is not Ready!");
		return;
	}
	if (_pExpiry->instrumentPairByStrike.size() < 1)
	{
		/* LOG4CPLUS_ERROR(_logger, "不拟合曲线！因为没有数据！");*/
		return;
	}
	int numOfNonzeroVega = 0;
	_fitInputData.clear();
    for (auto& [strike, insPair] : _pExpiry->instrumentPairByStrike)	
    {
        if (insPair.pCall && insPair.pPut && !insPair.pCall->isDeleted && !insPair.pPut->isDeleted)
        {
            Instrument& callInstrument = *insPair.pCall;
            Instrument& putInstrument  = *insPair.pPut;

			if (putInstrument.tradingStatus == InstrumentTradingStatus::OpenAuction || putInstrument.tradingStatus == InstrumentTradingStatus::CloseAuction
                    || callInstrument.tradingStatus == InstrumentTradingStatus::OpenAuction || callInstrument.tradingStatus == InstrumentTradingStatus::CloseAuction
                    || callInstrument.tradingStatus == InstrumentTradingStatus::PreStart || putInstrument.tradingStatus == InstrumentTradingStatus::PreStart)
            {
                _fitInputData.clear();
                return;
            }
		    if (putInstrument.excludedFromVolatilityFit) continue;
		    
			double putBidSigma = putInstrument.bidImpliedVolatility;
		    double putAskSigma = putInstrument.askImpliedVolatility;
		    double callBidSigma = callInstrument.bidImpliedVolatility;
		    double callAskSigma = callInstrument.askImpliedVolatility;
		    auto invalidInstrument = [](Instrument const& instrument)
            {
                return instrument.isOnlyResponding
				 || !instrument.pMarketData
				  || (instrument.pMarketData->asks[0]->volume == 0 && instrument.pMarketData->bids[0]->volume == 0);
            };
			if (!putInstrument.pMarketData || !callInstrument.pMarketData) continue;
			if (!putInstrument.pMarketData->bids[0]) continue;
			if (!putInstrument.pMarketData->asks[0]) continue;
			if (!callInstrument.pMarketData->bids[0]) continue;
			if (!callInstrument.pMarketData->asks[0]) continue;
            if ((putInstrument.pMarketData->bids[0]->volume == 0 && callInstrument.pMarketData->bids[0]->volume == 0) || (putInstrument.pMarketData->asks[0]->volume == 0 && callInstrument.pMarketData->asks[0]->volume == 0))
		    {
			    continue;
		    }
            if (invalidInstrument(putInstrument) && invalidInstrument(callInstrument))
            {
                continue;
            }else if(invalidInstrument(putInstrument))
            {
                putBidSigma = 0;
                putAskSigma = numeric_limits<double>::max();
            }else if(invalidInstrument(callInstrument))
            {
                callBidSigma = 0;
                callAskSigma = numeric_limits<double>::max();
            }
            else{
                if (putInstrument.pMarketData->bids[0]->volume == 0) putBidSigma = 0;
                if (putInstrument.pMarketData->asks[0]->volume == 0) putAskSigma = numeric_limits<double>::max();
                if (callInstrument.pMarketData->bids[0]->volume == 0) callBidSigma = 0;
                if (callInstrument.pMarketData->asks[0]->volume == 0) callAskSigma = numeric_limits<double>::max();
            }
		    vector<double> sigmaVec{ callBidSigma, callAskSigma, putBidSigma, putAskSigma };
		    std::sort(sigmaVec.begin(), sigmaVec.end());
		    double bidSigma = sigmaVec[1];
		    double askSigma = sigmaVec[2];
		    //此处可加入根据挂单量加权的逻辑
		    if (bidSigma == 0 && askSigma == 0) continue;
		    double volatility = putInstrument.theoreticalVolatility;
		    double vega = volatility > 0 ? OptionPricingUtility::getVega(putInstrument) : 0.0;
		    VolatilityCurveBase::FitData fitData;
		    fitData.strike = strike;
		    fitData.vega = vega;
		    fitData.sigma = (bidSigma + askSigma) / 2;
		    if (fitData.vega > EPSILON_FOR_EQUALITY_COMPARISON) numOfNonzeroVega++;
		    _fitInputData.push_back(fitData);
        }
	}
	if (numOfNonzeroVega == 0)
	{
		for (auto& data : _fitInputData) data.vega = 1;
		/*LOG4CPLUS_INFO(_logger, "曲线" << _name << "权重都为0，改为等权重！");*/
	}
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
	// dev新增 修改
	databaseCurve.exchangeId = _pExpiry->exchangeId;
	databaseCurve.productId = _pExpiry->productId;
	databaseCurve.expDate = expiryDateToLong(_pExpiry->expDate);

	// dev新增 修改end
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
    databaseCurve.parametersOld = _parameterStrOld;

	return databaseCurve;
}

std::string VolatilityCurveBase::toString() const
{
	using namespace std::chrono;
	stringstream ss;
	ss << "name" << LEVEL_3_DELIMINATOR << _name << LEVEL_2_DELIMINATOR
		// dev新增
        << "exchangeId" << LEVEL_3_DELIMINATOR << _pExpiry->exchangeId << LEVEL_2_DELIMINATOR
        << "productId" << LEVEL_3_DELIMINATOR << _pExpiry->productId << LEVEL_2_DELIMINATOR
        << "expDate" << LEVEL_3_DELIMINATOR << _pExpiry->expDate << LEVEL_2_DELIMINATOR
		// dev新增end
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
        << "parameters" << LEVEL_3_DELIMINATOR << getParameters() << LEVEL_2_DELIMINATOR
        << "parametersOld" << LEVEL_3_DELIMINATOR << _parameterStrOld << LEVEL_2_DELIMINATOR
		;
	return ss.str();
}

void VolatilityCurveBase::updateForwardPrice()
{
	if (isnan(_pExpiry->theoreticalPrice))
    {
        _forwardPrice = _futureReferencePrice;
    }
    else
    {
        _forwardPrice = pow(_pExpiry->theoreticalPrice, _swimmingSkewRate) * pow(_futureReferencePrice, 1 - _swimmingSkewRate);
    }
}


bool VolatilityCurveBase::volPanicValid()
{
	if (_fitPendingConfirm || !_autoFitError.empty())
	{
		return true;
	}
	return false;
}
