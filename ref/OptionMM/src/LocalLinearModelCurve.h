/*************************************************************************
	> File Name: OptionMarketMakerSystem/LocalLinearModelCurve.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 28 Aug 2018 05:41:46 PM CST
 ************************************************************************/

#include "AverageOffsetCurveBase.h"
#include <array>
#include <string>
#include <map>
#include <tuple>
#include <unordered_map>
#include <cpp_redis/cpp_redis>


class LocalLinearModelCurve : public VolatilityCurveBase
{
public:
    LocalLinearModelCurve(DatabaseVolatilityCurve databaseCurve_);
    LocalLinearModelCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);
	virtual ~LocalLinearModelCurve() = default;
    FittingResult fitCurve() override;
    void fillInputData() override;
    void insertInstrument(Instrument* pInstrument) override;

    double getFitValue(double strike, CallPutType callPut_ = CALL) const override;
    void setParameters(std::string parameters_) override;
    std::string getParameters() const override;
    bool isJustFitted() const override {return true;}

private:
    struct FittingParameters
    {
        std::unordered_map<double, double> betas;
        double mean;
        double sd;
    };
    std::vector<double> _histData;
    int _nStrike;
    std::chrono::system_clock::time_point _lastSnapshotTime;
    std::string _loggerName = "LocalLinearModelCurve";
    std::map<double, FittingParameters> _betasByStrike;
    int _trainingDataSize = 600;
    int _trainingLag = 12;
    double _lambda = 50;
    bool _isVegaWeighted = true;
    bool _refitRequested = true;
    cpp_redis::client _redisClient;
};
