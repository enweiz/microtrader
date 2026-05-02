#pragma once

#include "WingCurveBase.h"
#include <mkl.h>
#include <array>
#include <string>
#include <map>

enum SpotCalculationMethod
{
	EqualWeight,				//0, 等重加权，相当于原先的方法
	QuoteVolumeWeight,			//1, 挂单量加权
	TradePrice,					//2, 交易价格计算法，等权重加权
	TradePriceWithVolumeWeight,	//3, 交易价格计算法，成交量加权
};

enum BaseChoice
{
	UnderlyingActuals,			//0, base选择为对应现货
	CorrespondFutures,			//1, base选择为对应期货
};

class CombineCurve : public WingCurveBase
{
public:
	CombineCurve(DatabaseVolatilityCurve databaseCurve_);
	CombineCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_);
	~CombineCurve();

	FittingResult fitOffset() override final;

	void setParameters(std::string parameters_) override final;
	std::string getParameters() const override final;

private:
	void setBaseOffset(double BOS) override;

	CurveTypeId _curveTypeId = CURVE_TYPE_UNINITIALIZED;
	struct MarketData
	{
		int64_t lastMarketVolume;
		int64_t lastMarketTurnover;
	};
	std::map<int, MarketData> _index2MarkerDataMap;

	double simpleFitImpliedSpot();
	double getFuturePrice(const Instrument &ins);

	int _iterpos = 0;
	unsigned int _freq;	//读取单位数据间隔，单位s，为0时就是随时读数
	unsigned int _MA;	//计算MA所用周期，为1时就是原先方法
	SpotCalculationMethod _spotCalculationMethod = EqualWeight;
	BaseChoice _baseChoice = UnderlyingActuals;
	double *_MAdata;
	std::chrono::steady_clock::time_point _lastTimePoint;

	double _recentBOS = 0.0;
	double _MABOS = 0.0;

	bool _startflag = false;

	void setFreq(int freq_);
	void setMA(int MA_);
};
