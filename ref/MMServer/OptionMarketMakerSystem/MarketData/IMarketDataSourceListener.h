#pragma once

#include <string>
#include <array>
#include "../datatypes.h"

constexpr int SourceMarketDataLevel = 5;

struct SourceMarketDataDef
{
	std::string instrumentId;
	std::array<double, SourceMarketDataLevel> bidprices{};
	std::array<double, SourceMarketDataLevel> askprices{};

	std::array<int, SourceMarketDataLevel> bidvolumes{};
	std::array<int, SourceMarketDataLevel> askvolumes{};

	double lowerLimit = 0.0;
	double upperLimit = 0.0;
	int tradedVolume = 0;
	double turnover = 0.0;
	double lastprice = 0.0;
	double preclosePrice = 0.0;
	double presettlePrice = 0.0;

	InstrumentTradingStatus tradingStatus = InstrumentTradingStatus::Unknown;
	std::string lastupdateTime;
};

class IMarketdataSourceListener 
{
public:
	virtual void onRtnMarketData(const SourceMarketDataDef& nMktdata) = 0;
	virtual void onRtnForQuoteData(const QuoteRequest& nRfqdata) = 0;
};