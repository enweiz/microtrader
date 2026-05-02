#pragma once

#include <map>
#include <ctime>
#include "InstrumentManager.h"
#include "IQuoteRequestListener.h"
#include "IQuoteListener.h"
#include "Strategy.h"

class QuoteResponseStrategy : public Strategy, public IQuoteRequestListener, public IQuoteListener
{
    public:
        QuoteResponseStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
                StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
                std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy,
                bool useQuoteService_, bool isQuoteDeleteRequired_,
                MessagingService* pMessagingService_ = nullptr);
        QuoteResponseStrategy() {}

        std::string getParameters() const override;
        void setParameters(std::string const& paramStr_) override;
        void doStrategyJobs() override;
        void strategyMain() override;
        void onQuoteRequest(const QuoteRequest& quoterequest_) override;
        void onQuote(Quote const& quote_) override;

    protected:
        struct instrumentIndex2Time
        {
            int instrumentIndex = UNINITIALIZED_INT;
            std::chrono::steady_clock::time_point timepoint;
        };


        bool initStrategyJobs() override;
        bool cleanUpStrategyJobs() override;

    private:
        void processQuoteResponse();

        enum class QuoteResponderStatus
        {
            WaitingForRequest,
            RequestGet,
            QuoteOn,
            QuoteOnMarket,
            QuoteFilled,
            TimeExpired,
        };

        struct QuoteResponder
        {
            int instrumentIndex = -1;
            QuoteResponderStatus status{QuoteResponderStatus::WaitingForRequest};
            int internalQuoteId = -1;
            char quoteRequestId[CHAR_SMALL_SIZE] = {0};
            char exchangeRequestTime[9] = {0};
            std::chrono::system_clock::time_point localRequestReceiveTime;
            std::chrono::system_clock::time_point startTime;
            std::chrono::system_clock::time_point endTime;

            std::string toString()
            {
                using namespace std::chrono;
                auto instruments = InstrumentManager::getInstance().getInstruments();
                std::stringstream ss;
                auto localRequestReceiveTimeT = system_clock::to_time_t(localRequestReceiveTime);
                auto startTimeT = system_clock::to_time_t(startTime);
                auto endTimeT = system_clock::to_time_t(endTime);
                ss << "QuoteResponder[instrumentId=" << (instrumentIndex == -1? "" : instruments[instrumentIndex].instrumentId) << "|"
                    << "status=" << static_cast<int>(status) << "|"
                    << "internalQuoteId=" << internalQuoteId << "|"
                    << "quoteRequestId=" << quoteRequestId << "|"
                    << "exchangeTime=" << exchangeRequestTime << "|"
                    << "localRequestReceiveTime=" << (localRequestReceiveTimeT ? std::ctime(&localRequestReceiveTimeT) : "") << "|"
                    << "startTime=" << (startTimeT ? std::ctime(&startTimeT) : "") << "|"
                    << "endTime=" << (endTimeT ? std::ctime(&endTimeT) : "") 
                    << "]";
                return ss.str();
            }
        };
        std::map<int, QuoteResponder> _quoteResponderMap;
        std::map<int, Quote> _quoteResponseMap;
        const char _delimeter = INNER_LEVEL_1_DELIMINATOR;
        unsigned int _quotePendingDelayTime = 20000;//ms

        LockFreeMPMCQueue<QuoteRequest> _quoteRequestQueue{MAX_QUEUE_LENGTH};
        LockFreeMPMCQueue<Quote> _quoteResponseQueue{MAX_QUEUE_LENGTH};
};
