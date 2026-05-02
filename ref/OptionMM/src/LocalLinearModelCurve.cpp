/*************************************************************************
	> File Name: OptionMarketMakerSystem/LocalLinearModelCurve.cpp
	> Author: Zhu Liang
	> Mail: zhuliang@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:47:47 PM CST
 ************************************************************************/

#include "LocalLinearModelCurve.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "DatabaseManager.h"
#include "pogs.h"
#include "matrix/matrix_dense.h"

#include <algorithm>
#include <numeric>
#include <unordered_set>

using namespace std;
using namespace std::chrono;
using namespace date;

LocalLinearModelCurve::LocalLinearModelCurve(DatabaseVolatilityCurve databaseVolCurve_):
    VolatilityCurveBase(databaseVolCurve_)
{
    if (!log4cplus::Logger::exists(_loggerName))
    {
        initializeLogger(_loggerName, 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance(_loggerName);
    setParameters(databaseVolCurve_.parameters);
    _redisClient.connect(REDIS_HOST, REDIS_PORT);
    future<cpp_redis::reply> selectFuture = _redisClient.select(REDIS_DATABASE);
    _redisClient.sync_commit();
}

LocalLinearModelCurve::LocalLinearModelCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_) :
    VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_LOCAL_LINEAR)
{
    if (!log4cplus::Logger::exists(_loggerName))
    {
        initializeLogger(_loggerName, 200 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance(_loggerName);
    _redisClient.connect(REDIS_HOST, REDIS_PORT);
    future<cpp_redis::reply> selectFuture = _redisClient.select(REDIS_DATABASE);
    _redisClient.sync_commit();
}

void LocalLinearModelCurve::fillInputData()
{
}

FittingResult LocalLinearModelCurve::fitCurve() 
{
    if (_putInstruments.empty()) return FittingResult::Failed;
    vector<double> strikes;
    _histData.clear();

    set<pair<ExpiryDateType, int>> expDateStrikeRead;
    vector<Instrument*> instrumentsRead;
    _redisClient.multi([](cpp_redis::reply& reply){});
    for (auto pInstrument : _putInstruments) 
    {
        if (pInstrument->isDeleted) continue;
        if (expDateStrikeRead.find({pInstrument->expDate, pInstrument->strike}) != expDateStrikeRead.end()) continue;
        stringstream ss;
        ss << "ImpliedVol:" << pInstrument->underlyingId << ":" << pInstrument->expDate << ":" << pInstrument->strike;
        string key = ss.str();
        _redisClient.zrevrange(key, 0, _trainingDataSize + _trainingLag - 1);
        expDateStrikeRead.insert({pInstrument->expDate, pInstrument->strike});
        instrumentsRead.push_back(pInstrument);
        LOG4CPLUS_INFO(_logger, "Query Redis key[" << key << "]");
    }
    _betasByStrike.clear();
    for (auto pInstrument : instrumentsRead)
    {
        auto currentStrike = static_cast<double>(pInstrument->strike) / pInstrument->minTickMultiplier;
        auto &param = _betasByStrike[currentStrike];
        param.mean = 0;
        param.sd = 1;
        for (auto pInstrumentInner : instrumentsRead)
        {
            auto innerStrike = static_cast<double>(pInstrumentInner->strike) / pInstrumentInner->minTickMultiplier;
            if (innerStrike == currentStrike)
            {
                param.betas[innerStrike] = 1;
            }
            else
            {
                param.betas[innerStrike] = 0;
            }
        }
    }
    future<cpp_redis::reply> execReplyFuture = _redisClient.exec();
    _redisClient.commit();
    
    cpp_redis::reply execReply = execReplyFuture.get();
    vector<cpp_redis::reply> const& execReplyArray = execReply.as_array();
    assert(execReplyArray.size() == instrumentsRead.size());
    size_t replyCount = 0;
    std::vector<std::pair<double, double>> centralizationParam;
    std::vector<double> vegaWeights;
    _histData.resize(instrumentsRead.size() * (_trainingDataSize + _trainingLag));
    int row = 0;
    for (auto pInstrument : instrumentsRead) 
    {
        if (!pInstrument || !pInstrument->pPairInstrument || pInstrument->isDeleted || pInstrument->pPairInstrument->isDeleted) continue;
        vector<cpp_redis::reply> const& replyVec = execReplyArray[replyCount++].as_array();
        assert(_trainingDataSize >= 0 && _trainingLag >= 0);
        if (replyVec.size() == static_cast<unsigned>(_trainingDataSize + _trainingLag))
        {
            auto strike = static_cast<double>(pInstrument->strike) / pInstrument->minTickMultiplier;
            size_t j = 0;
            double sum = 0;
            double sumSquare = 0;
            for (auto const& reply : replyVec)
            {
                string data = reply.as_string();
                auto pos = data.find(':');
                double vol = stod(data.substr(0, pos));
                _histData[row * replyVec.size() + j] = vol;
                sum += vol;
                sumSquare += vol * vol;
                ++j;
            }
            double mean = sum / replyVec.size();
            double sd = sqrt(sumSquare / replyVec.size() - mean * mean);
            if (sd != 0)
            {
                strikes.push_back(strike);
                centralizationParam.push_back(make_pair(mean, sd));
                j = 0;
                while (j < replyVec.size())
                {
                    _histData[row * replyVec.size() + j] = (_histData[row * replyVec.size() + j] - mean) / sd;
                    ++j;
                }
                double weight = DOUBLE_MULTIPLIER / static_cast<double>(pInstrument->vega);
                vegaWeights.push_back(weight);
                LOG4CPLUS_INFO(_logger, "Valid Strike:" << strike << ", mean:" << mean << ", std:" << sd << ", weight:" << weight);
                ++row;
            }
        }
    }
    if (!vegaWeights.empty())
    {
        double averageOfWeights = accumulate(vegaWeights.begin(), vegaWeights.end(), 0) / vegaWeights.size();
        for_each(vegaWeights.begin(), vegaWeights.end(), [averageOfWeights](double &weight){ weight /= averageOfWeights;});
    }


    size_t n = strikes.size();
    size_t m = _trainingDataSize;
    vector<FunctionObj<double>> f;
    vector<FunctionObj<double>> g;
    f.reserve(m);
    g.reserve(n);
    for (size_t i = 0; i < n; ++i)
    {
        pogs::MatrixDense<double> matrixA('c', m, n, _histData.data());
        pogs::PogsDirect<double, pogs::MatrixDense<double>> pogsData(matrixA);
        pogsData.SetAbsTol(1e-6);
        pogsData.SetRelTol(1e-6);
        f.clear();
        g.clear();
        for (size_t j = 0; j < m; ++j)
        {
            f.emplace_back(kSquare, static_cast<double>(1), _histData[(j + _trainingLag) * n + i]);
        }
        for (size_t j = 0; j < n; ++j)
        {
            if (_isVegaWeighted)
            {
                g.emplace_back(kAbs, _lambda * vegaWeights[j]);
            }
            else
            {
                g.emplace_back(kAbs, _lambda);
            }
        }
        pogsData.Solve(f, g);
        auto &params = _betasByStrike[strikes[i]];
        auto &betas = params.betas;
        int index = 0;
        for (auto strike : strikes)
        {
            betas[strike] = pogsData.GetX()[index++];
        }
        params.mean = centralizationParam[i].first;
        params.sd = centralizationParam[i].second;
    }

    return FittingResult::Good;
}

double LocalLinearModelCurve::getFitValue(double strike_, CallPutType callPut_) const 
{
    if (_betasByStrike.empty()) return 0;
    auto it = _betasByStrike.find(strike_);
    assert(it != _betasByStrike.end());
    auto const& betas = it->second.betas;
    double mean = it->second.mean;
    double sd = it->second.sd;
    if (betas.empty()) return 0;
    double returnValue = 0;
    unordered_set<double> strikeVisited;
    for (auto pPutInstrument : _putInstruments)
    {
        if (!pPutInstrument) continue;
        auto pCallInstrument = pPutInstrument->pPairInstrument;
        if (!pCallInstrument) continue;
        double strike = static_cast<double>(pPutInstrument->strike) / pPutInstrument->minTickMultiplier;
        if (auto it = strikeVisited.find(strike); it != strikeVisited.end()) continue;
        strikeVisited.insert(strike);
        auto it = _betasByStrike.find(strike);
        if ( it == _betasByStrike.end()) continue;
        auto innerIt = betas.find(strike);
        if ( innerIt == betas.end()) continue;
        auto mean = it->second.mean;
        auto sd = it->second.sd;
        double callBidVol = pCallInstrument->bidImpliedVolatility;
        double callAskVol = pCallInstrument->askImpliedVolatility;
        double putBidVol = pPutInstrument->bidImpliedVolatility;
        double putAskVol = pPutInstrument->askImpliedVolatility;
        std::vector<double> vols{callBidVol, callAskVol, putBidVol, putAskVol};
        std::sort(vols.begin(), vols.end());
        auto x = ((vols[1] + vols[2]) / 2 - mean) / sd;
        auto beta = innerIt->second;
        returnValue += x * beta;
    }
    return returnValue * sd + mean;
}

void LocalLinearModelCurve::setParameters(std::string parameters_) 
{
    try
    {
        string line;
        stringstream ss(parameters_);
        getline(ss, line, ';');
        _lambda = stod(line);
        getline(ss, line, ';');
        _trainingDataSize = stoi(line);
        getline(ss, line, ';');
        _trainingLag = stoi(line);
        getline(ss, line, ';');
        _isVegaWeighted = stoi(line);
        while(getline(ss, line, '$'))
        {
            stringstream subSS(line);
            getline(subSS, line, '@');
            double strike = stod(line);
            getline(subSS, line, '|');
            stringstream betasSS(line);
            while(getline(betasSS, line, ','))
            {
                if (!line.empty())
                {
                    stringstream ss(line);
                    getline(ss, line, ':');
                    double otherStrike = stod(line);
                    getline(ss, line, ':');
                    double beta = stod(line);
                    _betasByStrike[strike].betas[otherStrike] = beta;                        
                }
            }
            getline(subSS, line, '|');
            _betasByStrike[strike].mean = stod(line);
            getline(subSS, line, '|');
            _betasByStrike[strike].sd = stod(line);
        }
    }
    catch(exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Parse parameters for LocalLinearModelCurve failed:" << e.what());
    }
}

std::string LocalLinearModelCurve::getParameters() const 
{
    stringstream ss;
    ss << _lambda << ";";
    ss << _trainingDataSize << ";";
    ss << _trainingLag << ";";
    ss << _isVegaWeighted << ";";
    for (auto const& [strike, params] : _betasByStrike)
    {
        ss << strike << "@";
        string delimeter = "";
        auto const& betas = params.betas;
        for (auto [strike, beta] : betas)
        {
            ss << delimeter << strike << ":"<< beta;
            delimeter = ",";
        }
        ss << "|" << params.mean;
        ss << "|" << params.sd;
        ss << "$";
    }
    return ss.str();
}

void LocalLinearModelCurve::insertInstrument(Instrument* pInstrument_)
{
    if (pInstrument_->instrumentType == InstrumentType::Options)
    {
        VolatilityCurveBase::insertInstrument(pInstrument_);
        if (pInstrument_->strike == 0) return;
        double currentStrike = static_cast<double>(pInstrument_->strike) / pInstrument_->minTickMultiplier;
        if (_betasByStrike.find(currentStrike) != _betasByStrike.end()) return;
        for (auto& pair : _betasByStrike)
        {
            auto &param = pair.second;
            param.betas[currentStrike] = 0;
        }
        auto &currentParam = _betasByStrike[currentStrike];
        currentParam.mean = 0;
        currentParam.sd = 1;
        for (auto& pair: _betasByStrike)
        {
            double strike = pair.first;
            if (strike == currentStrike)
                currentParam.betas[strike] = 1;
            else
                currentParam.betas[strike] = 0;
        }
    }
}
