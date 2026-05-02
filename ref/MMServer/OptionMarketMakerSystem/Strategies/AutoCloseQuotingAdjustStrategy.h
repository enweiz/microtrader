#pragma once

#include <map>
#include <unordered_map>
#include "../IQuoteRequestListener.h"
#include "../IQuoteListener.h"
#include "../Strategy.h"
#include "../MarketDataService.h"

class AutoCloseQuotingAdjustStrategy : public Strategy, public MessageSubscriber<MarketData>, public IQuoteRequestListener
{
    public:
		AutoCloseQuotingAdjustStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_);
		AutoCloseQuotingAdjustStrategy() {}

        std::string getParameters() const override;
        void setParameters(std::string const& paramStr_) override;
        void strategyMain() override;

		enum class CloseStatus :unsigned char
		{
			READY,
			PENDINGCLOSE,
		};

    protected:
        bool initStrategyJobs() override;
        bool cleanUpStrategyJobs() override;

    private:
		struct BidaskPriceVolume
		{
			std::optional<PriceVolume> bid = nullopt;
			std::optional<PriceVolume> ask = nullopt;
		};
		struct PositionToClose
		{
			double tradedPrice = 0.0;
			int tradedVolume = 0;
		};
        struct PositionSpread
        {
            Instrument *pInstrument = nullptr;
            int position = 0;
            int spread = 2;
            int baseSpread = 2;
            int volatilitySpread = 2;
            int multiplier = 1;
            double spreadBias = 0.5;
            double deltaBias = 0.5;
            double vegaBias = 0.5;

			Order* closeOrder = nullptr;
			CloseStatus closeStatus = CloseStatus::READY;

            std::string toString()
            {
                std::stringstream ss;
                ss << "[instrumentId=" << pInstrument->instrumentId
                    << "|spreadBias=" << spreadBias 
                    << "|position=" << position
                    << "|spread=" << spread
                    << "|baseSpread=" << baseSpread
                    << "|volatilitySpread=" << volatilitySpread
                    << "|multiplier=" << multiplier
                    << "]";
                return ss.str();
            }
        };
        void setOptionSpread(PositionSpread &positionSpread_);

        class BaseInstrumentGroup
        {
		public:
            Instrument *pBaseInstrument = nullptr;
            double cashDelta = 0;
            double vega = 0;
            std::unordered_map<Instrument*, PositionSpread> positions;
			std::set<ExpirySetting*> expiries;
            std::string toString()
            {
                std::stringstream ss;
                ss << "BaseGroup[baseInstrumentId=" << pBaseInstrument->instrumentId << "|cashDelta=" << cashDelta << "|vega=" << vega <<"]";
                return ss.str();
            }
        };
        void setOptionOffset(BaseInstrumentGroup &groupInfo_);
        std::unordered_map<Instrument*, BaseInstrumentGroup> _baseInstrumentGroups;
		
		std::unordered_map<std::string, BidaskPriceVolume> _marketdataMaps;
		void onMessage(MarketData const& marketData_) { _marketDataQueue.try_enqueue(marketData_); }
		//用来接收行情的队列
		LockFreeMPMCQueue<MarketData> _marketDataQueue{ MAX_QUEUE_LENGTH };

		std::unordered_map<std::string, std::optional<PositionToClose>> _positionToCloseMaps;
		void onQuoteRequest(const QuoteRequest& quoteRequest_) { if(_autoCloseFlag) _quoteRequestQueue.try_enqueue(quoteRequest_); }
		LockFreeMPMCQueue<QuoteRequest> _quoteRequestQueue{ MAX_QUEUE_LENGTH };

        const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
        int _maxSpreadThreshold = 200;
        double _deltaFadeLowerBound = 5000000;
        double _deltaFadeUpperBound = 20000000;
        int _maxBaseOffsetTick = 100;
        double _vegaFadeLowerBound = 10000;
        double _vegaFadeUpperBound = 20000;
        double _maxVolOffset = 0.005;
        double _targetDelta = 0;
        double _targetVega = 0;
		
		int _autoCloseMaxTick = 0;//最大退让平仓tick数
		bool _autoCloseFlag = false;//控制自动平仓功能的开关
};