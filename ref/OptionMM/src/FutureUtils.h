#pragma once

#include <optional>
#include <memory>
#include <array>
#include <chrono>
#include <math.h>
#include <Eigen/Core>

#include "../Strategy.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"
#include "../IQuoteListener.h"

#define FUTURE_MM_NAN (sqrt(-1))

namespace FutureUtils
{
	struct PriceVolume
	{
		double price = 0.;
		VolumeType volume = 0;
	};
	struct FadeVolume
	{
		VolumeType bidFade = 0.;
		VolumeType askFade = 0.;
	};
	struct MMTrade
	{
		double price = 0.;
		VolumeType volume = 0;
		LongShort longShort = LongShort::LONG_SHORT_UNINITIALIZED;
		char comments[CHAR_MEDIAN_SIZE] = { 0 };
		int strategyLocalId = 0;
		Instrument* pInstrument = nullptr;
	};
	struct ReferTrade
	{
		double tradedPrice = 0.;
		VolumeType volumeTraded = 0;
		LongShort longShort = LongShort::LONG_SHORT_UNINITIALIZED;
		int portfolioId = 1;
		TriggerEvent triggerEvent = TriggerEvent::None;
	};
	struct TransferedMarketData
	{
		std::string instrumentId;
		Instrument* pInstrument = nullptr;
		std::array<PriceType, 5> bid_price{ REPEAT(5, NAN) };
		std::array<PriceType, 5> ask_price{ REPEAT(5, NAN) };
		std::array<VolumeType, 5> bid_volume{ REPEAT(5, 0) };
		std::array<VolumeType, 5> ask_volume{ REPEAT(5, 0) };

		VolumeType volume; // 市场成交量
		PriceType upper_limit;
		PriceType lower_limit;
		PriceType last_price;
		CashType turnover;

		uint64_t datetime;

		void clear()
		{
			for (int i = 0; i < 5; i++)
			{
				bid_price[i] = NAN;
				ask_price[i] = NAN;
				bid_volume[i] = 0;
				ask_volume[i] = 0;
			}
			volume = 0;
			upper_limit = 0;
			lower_limit = 0;
			last_price = 0;
			turnover = 0;
		}
	};
	struct LastPoint
	{
		VolumeType net = 0;
		TransferedMarketData tick;
		uint64_t timepoint;
	};
	TransferedMarketData modifyMarketDataByTrade(log4cplus::Logger& logger, TransferedMarketData oldMarketData, MMTrade trade_);
	int getCumulativeAskVolume(TransferedMarketData marketData, PriceType tradedPrice);
	int getCumulativeBidVolume(TransferedMarketData marketData, PriceType tradedPrice);
	double arithmeticLastMean(vector<double>& vec, int n);
	TransferedMarketData transferMarketData(const MarketData* marketData_);


};
