#pragma once

#include <map>
#include <unordered_map>
#include <Eigen/Core>
#include <unsupported/Eigen/MatrixFunctions>
#include <cmath>
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "Strategy.h"
//dev新增
#include "../VolatilityService.h"
//dev新增end

class BayesianMMStrategy : public Strategy, public IQuoteRequestListener
{
    public:
        BayesianMMStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity);
        BayesianMMStrategy() {}

        std::string getParameters() const override;
        void setParameters(std::string const& paramStr_) override;
		void setQuickParameters(std::string const& paramStr_) override;

        void onQuoteRequest(QuoteRequest const& quoteRequest_) override
        {
            int retries = 0;
            while(!_quoteRequestQueue.try_enqueue(quoteRequest_))
            {
                if (++retries > 20)
                {
                    LOG4CPLUS_ERROR(_logger, "QuoteRequest enqueue failed:" << quoteRequest_);
                    return;
                }
            }
        }

        void onTrade(Trade const& trade_) override
        {
            try
            {
                if (!_feedQueue.try_enqueue(trade_))
                {
                    pushLogForStrategy(_logger, "Failed Allocating Memory.", "", __LINE__, 0, OMM_FATAL_LOG_LEVEL);
                    assert(false); return;
                }
            }
            catch (std::exception const& e)
            {
                std::string str = "将Trade推入队列时出现异常, ID=";
                str += to_string(_strategyId);
                str += " 异常信息:";
                pushLogForStrategy(_logger, str.c_str(), e.what(), __LINE__, 0, OMM_ERROR_LOG_LEVEL);
            }
            catch (...)
            {
                pushLogForStrategy(_logger, "将Trade推入队列时出现异常.异常信息:无 ID=", _strategyId, __LINE__, 0, OMM_ERROR_LOG_LEVEL);
            }
        }
    protected:
        bool initStrategyJobs() override;
        void doStrategyJobs() override;
        bool cleanUpStrategyJobs() override;

    private:

        enum class RfqStatus
        {
            WaitingForRequest,
            WaitingForQuote,
            QuotePendingAdd,
            QuotePendingDelete,
            ResponsePendingAdd,
            ResponseOnMarket,
            ResponsePendingDelete,
        };

        //dev新增
        struct InstrumentInfo;
        struct OptionPair
        {
            PriceType strike;
            InstrumentInfo* pCall = nullptr;
            InstrumentInfo* pPut = nullptr;
        };
        struct ExpiryInfo
        {
            Expiry* pExpiry = nullptr;
            PriceType dynamicBaseBidSpread = NAN;
            PriceType dynamicBaseAskSpread = NAN;
            int index = -1;

            std::vector<OptionPair> optionPairs;
        };
        //dev新增end

        void processMessage(MarketData const* marketData_);
        //dev新增
        void processMessage(PricingFinishedMessage const* pMsg_);
        //dev新增end

        void processMessage(Trade const& trade_);
        void processMessage(Order const& order_);
        void processMessage(Quote const& quote_);
        
        // 无效接口
        void processMessage(CreateQuoteResponse const & rsp_) {}
        void processMessage(CancelQuoteResponse const & rsp_) {}
        // 无效接口end
        void processMessage(QuoteRequest const& rfq_);

        void processQuoteFeed(Quote const& quote_);
        void processOrderFeed(Order const& order_);
        void processFeed();

        //dev新增
        void quoteByQuote(ExpiryInfo& expiryInfo_);

        void onBaseMarketData(MarketData const* marketData_, ExpiryInfo& expiryInfo_);
        void onHedgeFuturesMarketData(MarketData const* marketData_, ExpiryInfo& expiryInfo_);
        void onOptionsMarketData(MarketData const* marketData_, ExpiryInfo& expiryInfo_);

        void activeFutureHedge(double delta_, ExpiryInfo& expiryInfo_);
        void sendHitOrders(InstrumentInfo& insInfo_);

        //dev新增end

        struct InstrumentInfo
        {
            InstrumentInfo(Instrument* pInstrument);
            Instrument *pInstrument = nullptr;
            PriceType minimumTick = NAN;
            bool isExceedMaxSpread = false;// 商品特有
            std::optional<Quote> quote;
            std::optional<Quote> prevQuote;
            Order bidHitOrder;
            Order askHitOrder;

            char quoteRequestId[CHAR_SMALL_SIZE] = {0};
            char internalQuoteRequestId[CHAR_SMALL_SIZE] = {0};// 商品特有
            RfqStatus rfqStatus = RfqStatus::WaitingForRequest;

            // 但实际无用
            uint64_t responseRemainingNanosec = 20 * SECOND_TO_NANOSECOND;

            // 因为有等7s的机制,所以新增这个字段
            uint64_t responseBeginTime = 0;// 商品特有
            uint64_t responseExpiryTime = 0;
            uint64_t quoteRequestGetTime = 0;

            float suggestedBid = NAN;
            float suggestedAsk = NAN;

            PriceType upperLimit = NAN;
            PriceType lowerLimit = NAN;

            //dev新增
            bool quotePendingDelete = false;
            ExpiryInfo* pExpiryInfo = nullptr;
            //dev新增
            
            // 铺单order info 
            std::map<int, Order> longOrderMap;  // key: strategyId, 保存非终结态order单
            std::map<int, Order> shortOrderMap; // key: strategyId, 保存非终结态order单
            // 保存在途order价格
            float makeVolumeOrderBidPrice = NAN;
            float makeVolumeOrderAskPrice = NAN;
            bool hasMakeVolumeOrders = false;
            int sendNumPerCycle = 0;

            double orderSpreadRatio = 1;
            int orderLots = 0;

            std::string toString()
            {
                std::stringstream ss;
                ss << "[instrumentId=" << pInstrument->instrumentId
                    << "]";
                return ss.str();
            }
        };

        void quoteBothSideByQuoteOrder(InstrumentInfo& instrument);
        void makeVolumeBothSideByOrder(InstrumentInfo& instrument);
        void quoteBothSideByQuote(InstrumentInfo& instrument);
        void respondBothSideByQuote(InstrumentInfo& instrument);

        void deleteOrderByInstrument(InstrumentInfo & instrument, LongShort longShort);

        inline void deleteQuoteByInstrument(InstrumentInfo & instrument);
        inline bool sendQuoteByInstrument(InstrumentInfo & instrument, bool isResponse = false);
        inline bool sendOrderByInstrument(InstrumentInfo& instrumentInfo_, LongShort longShort, PriceType price);
        inline bool isAuction(Instrument const& instrument_);

        bool requoteNeeded(InstrumentInfo const& instrumentInfo_);
        bool bidRequoteNeeded(InstrumentInfo const& instrumentInfo_);
        bool askRequoteNeeded(InstrumentInfo const& instrumentInfo_);

        std::pair<PriceType, PriceType> suggestPrice(InstrumentInfo& instrumentInfo_, bool isResponding_ = false);
        //std::pair<PriceType, PriceType> suggestMakeVolumeQuotePrice(InstrumentInfo& instrumentInfo_, bool isResponding_ = false);
        std::pair<PriceType, PriceType> suggestMakeVolumeOrderPrice(InstrumentInfo& instrumentInfo_);
        std::pair<PriceType, PriceType> suggestRespondPrice(InstrumentInfo& instrumentInfo_);
        PriceType getWorstObligationBid(Instrument const& instrument_, PriceType midPrice_);
        PriceType getWorstObligationAsk(Instrument const& instrument_, PriceType midPrice_);

        float suggestBidPrice(InstrumentInfo const& instrumentInfo_);
        float suggestAskPrice(InstrumentInfo const& instrumentInfo_);

        void clearAllQueues();

        const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
		std::atomic<int> _maxOrderVolume = 100;

        LockFreeSPSCQueue<QuoteRequest> _quoteRequestQueue{1024};

        //dev新增
        // key是合约id，value是内部维护的合约信息
        std::unordered_map<std::string_view, InstrumentInfo*> _instrumentInfoHash;
        //dev新增end

        // 修改类型system_clock steady_clock
        uint64_t _eventTriggerTime = 0; // nanosecond

        MarketDataService::Reader _marketDataReader = MarketDataService::getInstance().getReader();
        
        //dev新增
        std::vector<ExpiryInfo> _expiryVec;
        std::vector<InstrumentInfo> _instrumentInfoVec;
        
        std::string _productId;
        VolatilityService::Reader _volatilityReader = VolatilityService::getInstance().getReader();
        //dev新增end
};
