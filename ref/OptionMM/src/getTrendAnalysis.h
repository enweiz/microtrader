#pragma once

#pragma once
#include <map>
#include "../IQuoteRequestListener.h"
#include "../IQuoteListener.h"
#include "../Strategy.h"
#include <deque>
#include <chrono>

using namespace std;
class getTrendAnalysis : public Strategy
{
	public:

		getTrendAnalysis(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
			StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
			std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
			bool useQuoteService_, bool isQuoteDeleteRequired_,
			MessagingService* pMessagingService_ = nullptr);
		getTrendAnalysis() {}

		std::string getParameters() const override;
		void setParameters(std::string const& paramStr_) override;
		void strategyMain() override;

	protected:
		struct instrumentIndex2Time
		{
			int instrumentIndex = UNINITIALIZED_INT;
			std::chrono::steady_clock::time_point timepoint;
		};

		bool initStrategyJobs() override;

	private:
		int getSpreadByBid(int bidPrice_);
		int getSpreadByAsk(int askPrice_);

		enum class Status
		{
			NoTrend,
			Up,
			Down,

		};



		struct tickData
		{
			double volume = 0;
			double liquidindex = 0;
			double buyliquidity = 0;
			double sellliquidity = 0;
			int64_t bid1 = 0;
			int64_t ask1 = 0;
			int64_t bid2 = 0;
			int64_t ask2 = 0;
			int64_t bid3 = 0;
			int64_t ask3 = 0;
			int64_t bv1 = 0;
			int64_t av1 = 0;
			int64_t bv2 = 0;
			int64_t av2 = 0;
			int64_t bv3 = 0;
			int64_t av3 = 0;

			int64_t marketVolume = 0;
			int64_t lastPrice = 0;
		};
		double sellliquidity3(tickData thistick, int K);
		double buyliquidity3(tickData thistick, int K);
		double liquidIndex(deque<tickData> histData);
		double volumeIndex(deque<tickData> histData);
		int BSvolume(tickData thistick, tickData lasttick);
		
		
		struct orderbook
		{
			Instrument *pInstrument = nullptr;
			//短期内行情储存在orderbook结构体中的deque histData
			deque<tickData> histData;
			Status trend{ Status::NoTrend };
			int K = 0;
			chrono::time_point<chrono::steady_clock> DataRecordTime = chrono::steady_clock::now();
			chrono::time_point<chrono::steady_clock> InTrendTime = chrono::steady_clock::now();
		};
		std::unordered_map<int, orderbook> _orderbookMap;
		
		const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
		double volumelevel = 0.30;
		double liquidlevel = 0.15;
		int deltat = 500;
		//单位：毫秒

		const int volumeLimit = 10;
		//做市商报价的常用数量，防止跟随量过于少的报价
		
};

