#pragma once

#include <sstream>
#include <unordered_map>
#include <optional>
#include "../Strategy.h"
#include "../OrderService.h"
#include "../MessageSubscriber.h"
#include "../MarketDataService.h"

class LimitFishingStrategy : public Strategy, public MessageSubscriber<MarketData>
{
	enum class FishingStatus
	{
		Ready,
		PendingFish,
		Fishing,
		PendingAvoid,
		Avoiding,
	};
	class CircleMemory
	{
	public:
		CircleMemory(size_t size) { _size = size; _priceBuff = new std::optional<PriceType>[size]; }
		~CircleMemory() { delete[] _priceBuff; }
		std::optional<double> getMAPrice(){ return _MAPrice; }
		void insertPrice(optional<PriceType> newPrice_)
		{
			if (!newPrice_ && _MAPrice)
			{
				for (size_t i = 0; i < _size; ++i) _priceBuff[i] = nullopt;
				_count = 0;
				_MAPrice = nullopt;
			}
			else if (newPrice_)
			{
				_priceBuff[_count] = newPrice_;
				_count = (_count + 1) % _size;
				if (_priceBuff[_size - 1])
				{
					double sum = 0;
					for (size_t i = 0; i < _size; ++i) sum += *_priceBuff[i];
					_MAPrice = sum / _size;
				}
			}
		}
		std::string getPrices()
		{
			stringstream ss;
			ss << "Size:" << _size << ", Count:" << _count << ", AvailablePriceCount:" << _availablePriceCount 
				<<", MAPrice:" << _MAPrice.value_or(-1) << ", Prices:";
			for (size_t i = 0; i < _size; ++i)
			{
				ss << i << "=" << *_priceBuff[i] << ";";
			}
			return ss.str();
		}

	private:
		size_t _count = 0;
		size_t _availablePriceCount = 0;
		size_t _size = 0;
		optional<PriceType> *_priceBuff = nullptr;
		optional<double> _MAPrice;
	};
	struct InstrumentInfo
	{
		Instrument* pInstrument = nullptr;
		Order* upLimitOrder = nullptr;
		Order* downLimitOrder = nullptr;
		CircleMemory *askPrices;
		CircleMemory *bidPrices;
		FishingStatus bidFishingStatus = FishingStatus::Ready;
		FishingStatus askFishingStatus = FishingStatus::Ready;
	};

public:
	LimitFishingStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
            StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
            std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
            bool useQuoteService_, bool isQuoteDeleteRequired_);
	LimitFishingStrategy() {}

    std::string getParameters() const override;
    void setParameters(std::string const& paramStr_) override;
    void strategyMain() override;

	void onMessage(MarketData const& marketData_) override;

private:
	bool initStrategyJobs() override final;
	bool cleanUpStrategyJobs() override final;

	char _delimeter = ';';
	int _fishingVolume = 1;
	int _MAWindow = 3;
	double _protectRatio = 1;

	std::unordered_map<std::string_view, InstrumentInfo> _instrumentBook;
	LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };

	void processMarketDatas();
};