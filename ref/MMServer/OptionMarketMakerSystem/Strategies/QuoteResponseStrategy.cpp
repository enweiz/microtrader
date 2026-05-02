#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "QuoteResponseStrategy.h"
#include "QuoteService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"


using namespace std;
using namespace std::chrono;

QuoteResponseStrategy::QuoteResponseStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
        StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
        std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
        bool useQuoteService_, bool isQuoteDeleteRequired_,
        MessagingService* pMessagingService_) :
    Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
            isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
    setParameters(parameters_);
}

std::string QuoteResponseStrategy::getParameters() const
{
    stringstream ss;
    ss << _quotePendingDelayTime;
    return ss.str();
}

void QuoteResponseStrategy::setParameters(std::string const& paramStr_)
{
    try
    {
        stringstream ss;
        ss.str(paramStr_);
        string value;
        getline(ss, value, _delimeter);
        _quotePendingDelayTime = stoi(value);
    }
    catch (exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "读取参数时出错:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "读取参数时出错:无");
    }
}

void QuoteResponseStrategy::onQuoteRequest(QuoteRequest const& quoteRequest_)
{
    try
    {
        int retries = 0;
        while (retries++ < MAX_SEND_RETRIES && !_quoteRequestQueue.try_enqueue(quoteRequest_));
        if(retries >= MAX_SEND_RETRIES)
            LOG4CPLUS_ERROR(_logger, "将QuoteRequest(" << quoteRequest_ << ")推入队列(" << _strategyId << ")时出现超过最大尝试次数.");
    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "将QuoteRequest推入队列(" << _strategyId << ")时出现异常.异常信息:" << e.what());
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "将QuoteRequest推入队列(" << _strategyId << ")时出现异常.异常信息:无");
    }
}

bool QuoteResponseStrategy::initStrategyJobs()
{
    MarketDataService::getInstance().registerQuoteRequestListener(this);
    QuoteService::getInstance().registerQuoteListener(this);
    if (InstrumentManager::getInstance().isReady())
    {
        auto instruments = InstrumentManager::getInstance().getInstruments();
        for (auto instrumentIndex : _appliedInstruments)
        {
            instruments[instrumentIndex].bidSideTradingFlag[_level] = false;
            instruments[instrumentIndex].askSideTradingFlag[_level] = false;
            QuoteResponder quoteResponder;
            quoteResponder.instrumentIndex = instrumentIndex;
            _quoteResponderMap[instrumentIndex] = quoteResponder;
            _quoteResponseMap[instrumentIndex] = Quote();
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "策略未完成任务，因为Instrument Manager is not ready！");
        return false;
    }
    return Strategy::initStrategyJobs();
}

bool QuoteResponseStrategy::cleanUpStrategyJobs()
{
    MarketDataService::getInstance().unregisterQuoteRequestListener(this);
    QuoteService::getInstance().unregisterQuoteListener(this);
    if (InstrumentManager::getInstance().isReady())
    {
        auto instruments = InstrumentManager::getInstance().getInstruments();
        for (auto instrumentIndex : _appliedInstruments)
        {
            instruments[instrumentIndex].bidSideTradingFlag[_level] = false;
            instruments[instrumentIndex].askSideTradingFlag[_level] = false;
        }
    }
    else
    {
        LOG4CPLUS_ERROR(_logger, "策略未完成任务，因为Instrument Manager is not ready！");
        return false;
    }
    return Strategy::cleanUpStrategyJobs();
}

void QuoteResponseStrategy::strategyMain()
{
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    try
    {
        QuoteRequest quoteRequest;
        while (_quoteRequestQueue.try_dequeue(quoteRequest))
        {
            LOG4CPLUS_INFO(_logger, "收到询价请求:" << quoteRequest);
            int instrumentIndex = hashInstrumentId(quoteRequest.instrumentId);
            auto &quoteResponder = _quoteResponderMap[instrumentIndex];
            if (quoteResponder.status == QuoteResponderStatus::WaitingForRequest) 
            {
               quoteResponder.status = QuoteResponderStatus::RequestGet;
               strcpy(quoteResponder.quoteRequestId, quoteRequest.quoteRequestId);
               STRCPY(quoteResponder.exchangeRequestTime, quoteRequest.exchangeTime);
               quoteResponder.localRequestReceiveTime = system_clock::now();
               _quoteResponseMap[instrumentIndex] = Quote();
            }
        }
        for (auto index : _appliedInstruments)
        {
            auto& instrument = instruments[index];
            auto& quoteResponder = _quoteResponderMap[index]; 
            auto& quoteResponse = _quoteResponseMap[index];
            switch(quoteResponder.status)
            {
                case QuoteResponderStatus::WaitingForRequest:
                    break;
                case QuoteResponderStatus:: RequestGet:
                    strcpy(instrument.quoteRequestId, quoteResponder.quoteRequestId);
                    instrument.bidSideTradingFlag[_level] = true;
                    instrument.askSideTradingFlag[_level] = true;
                    quoteResponder.status = QuoteResponderStatus::QuoteOn;
                    LOG4CPLUS_INFO(_logger, "Start Responding: " << quoteResponder.toString());
                    break;
                case QuoteResponderStatus::QuoteOn:
                    if (quoteResponse.internalQuoteId == quoteResponder.internalQuoteId)
                        break;
                    if (quoteResponse.quoteStatus == FILLED || quoteResponse.bidVolumeTraded > 0 || quoteResponse.askVolumeTraded > 0)
                    {
                        quoteResponder.internalQuoteId = quoteResponse.internalQuoteId;
                        quoteResponder.status = QuoteResponderStatus::QuoteFilled;
                        LOG4CPLUS_INFO(_logger, "Respond Quote Filled: " << quoteResponder.toString());
                    }
                    else if (quoteResponse.quoteStatus == EXCHANGE_ORDER)
                    {
                        quoteResponder.internalQuoteId = quoteResponse.internalQuoteId;
                        quoteResponder.status = QuoteResponderStatus::QuoteOnMarket;
                        quoteResponder.startTime = chrono::system_clock::now();
                        LOG4CPLUS_INFO(_logger, "Respond Quote On Market: " << quoteResponder.toString());
                    }
                    break;
                case QuoteResponderStatus::QuoteOnMarket:
                    if (quoteResponse.quoteStatus == FILLED || quoteResponse.bidVolumeTraded > 0 || quoteResponse.askVolumeTraded > 0)
                    {
                        quoteResponder.status = QuoteResponderStatus::QuoteFilled;
                        LOG4CPLUS_INFO(_logger, "Respond Quote Filled: " << quoteResponder.toString());
                    }
                    else if (quoteResponse.quoteStatus == EXCHANGE_ORDER && quoteResponder.internalQuoteId != quoteResponse.internalQuoteId)
                    {
                        quoteResponder.internalQuoteId = quoteResponse.internalQuoteId;
                        quoteResponder.startTime = chrono::system_clock::now();
                        LOG4CPLUS_INFO(_logger, "Respond Quote Requote: " << quoteResponder.toString());
                    }
                    else if (duration_cast<milliseconds>(chrono::system_clock::now() - quoteResponder.startTime).count() > _quotePendingDelayTime)
                    {
                        quoteResponder.status = QuoteResponderStatus::TimeExpired;
                        LOG4CPLUS_INFO(_logger, "Respond Quote Expired: " << quoteResponder.toString());
                    }
                    break;
                case QuoteResponderStatus::QuoteFilled:
                case QuoteResponderStatus::TimeExpired:
                    instrument.bidSideTradingFlag[_level] = false;
                    instrument.askSideTradingFlag[_level] = false;
                    quoteResponder.endTime = chrono::system_clock::now();
                    LOG4CPLUS_INFO(_logger, "Respond Quote Stopped: " << quoteResponder.toString());
                    quoteResponder.status = QuoteResponderStatus::WaitingForRequest;
                    quoteResponder.startTime = system_clock::time_point();
                    quoteResponder.endTime = system_clock::time_point();
                    break;
                default:
                    break;

            }
        }

    }
    catch (std::exception const& e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
    }
    catch (char const *e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
    }
    catch (int e)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
    }
    catch (...)
    {
        LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running= No Reason.");

    }
}

void QuoteResponseStrategy::onQuote(Quote const& quote_)
{
    if (quote_.strategyId != _strategyId)
        return;
    if(!_quoteResponseQueue.enqueue(quote_))
    {
        LOG4CPLUS_FATAL(_logger, "Failed Allocating Memory");
        exit(1);
    }
}

void QuoteResponseStrategy::processQuoteResponse()
{
    Quote quote;
    while(_quoteResponseQueue.try_dequeue(quote))
    {
        _quoteResponseMap[hashInstrumentId(quote.instrumentId)] = quote;
    }
}

void QuoteResponseStrategy::doStrategyJobs()
{
    processQuoteResponse();
    Strategy::doStrategyJobs();
}
