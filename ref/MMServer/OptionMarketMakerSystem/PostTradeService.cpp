/*************************************************************************
    > File Name: PostTradeService.cpp
    > Author: Zhu Liang
    > Mail: zhuliang@csc.com.cn 
    > Created Time: 2017年10月17日 17:26:42
 ************************************************************************/
#include<iostream>
#include <cstring>
#include "PostTradeService.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "OrderService.h"
#include "QuoteService.h"

using namespace std;

PostTradeService& PostTradeService::getInstance()
{
    static PostTradeService instance;
    return instance;
}

bool PostTradeService::initialize()
{
    time_t rawtime;
    time(&rawtime);
	auto thisDayInfo = localtime(&rawtime);//注意不可重入
	string start, end;

	//debug
	char debugStr[100] = { 0 };
	strftime(debugStr, 100, "%Y-%m-%d %H:%M:%S", thisDayInfo);
	LOG4CPLUS_DEBUG(_logger, "Now time: " << debugStr);

	if (thisDayInfo->tm_wday == 6)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 16:00:00.000";

		auto lastDay = rawtime - 24 * 3600;
		auto lastDayInfo = localtime(&lastDay);
		char lastDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastDayInfo);
		start = string(lastDayTimeString) + " 16:00:00.000";
	}
	else if (thisDayInfo->tm_wday == 0)
	{
		char thisDayTimeString[CHAR_SMALL_SIZE];
		strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
		end = string(thisDayTimeString) + " 16:00:00.000";

		auto lastDay = rawtime - 2 * 24 * 3600;
		auto lastDayInfo = localtime(&lastDay);
		char lastDayTimeString[CHAR_SMALL_SIZE];
		strftime(lastDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastDayInfo);
		start = string(lastDayTimeString) + " 16:00:00.000";
	}
	else
	{
		if (thisDayInfo->tm_hour > 5 && thisDayInfo->tm_hour < 16)
		{
			char thisDayTimeString[CHAR_SMALL_SIZE];
			strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
			end = string(thisDayTimeString) + " 15:59:59.999";

			time_t lastTradeDay;
			if (thisDayInfo->tm_wday == 1)
			{
				lastTradeDay = rawtime - 3 * 24 * 3600;
			}
			else
			{
				lastTradeDay = rawtime - 24 * 3600;
			}
			auto lastTradeDayInfo = localtime(&lastTradeDay);
			char lastTradeDayTimeString[CHAR_SMALL_SIZE];
			strftime(lastTradeDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastTradeDayInfo);
			start = string(lastTradeDayTimeString) + " 16:00:00.000";
		}
		else if (thisDayInfo->tm_hour >= 16)
		{
			char thisDayTimeString[CHAR_SMALL_SIZE];
			strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
			start = string(thisDayTimeString) + " 16:00:00.000";
			end = string(thisDayTimeString) + " 23:59:59.999";
		}
		else// thisDayInfo->tm_hour <= 5
		{
			char thisDayTimeString[CHAR_SMALL_SIZE];
			strftime(thisDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", thisDayInfo);
			end = string(thisDayTimeString) + " 16:00:00.000";

			auto lastDay = rawtime - 24 * 3600;
			auto lastDayInfo = localtime(&lastDay);
			char lastDayTimeString[CHAR_SMALL_SIZE];
			strftime(lastDayTimeString, CHAR_SMALL_SIZE, "%Y-%m-%d", lastDayInfo);
			start = string(lastDayTimeString) + " 16:00:00.000";
		}
	}
    
	LOG4CPLUS_INFO(_logger, "开始根据日期范围[" << start << "," << end << "]查询所有成交！");
	std::vector<Trade> trades = DatabaseManager::getInstance().queryTradesByTime(start, end);
    for (auto trade : trades) _trades[trade.tradeId] = trade;

    OrderService::getInstance().registerTradeListener(this);
    QuoteService::getInstance().registerTradeListener(this);
    return true;
}

void PostTradeService::start()
{
    setupMessageProcessor();
    _isRunning = true;
    _future = async(launch::async, &PostTradeService::run, this);
}

void PostTradeService::stop()
{
    _isRunning = false;
}

void PostTradeService::onTrade(Trade const& trade_)
{
    _tradesQueue.enqueue(trade_);
}

PostTradeService::PostTradeService()
{
    if (!log4cplus::Logger::exists("PostTradeService"))
    {
        initializeLogger("PostTradeService", 20 * (1 << 20), 20);
    }
    _logger = log4cplus::Logger::getInstance("PostTradeService");
}

PostTradeService::~PostTradeService()
{
    stop();
    _future.get();
}

void PostTradeService::run()
{
    Trade trade;
    while (_isRunning)
    {
        if (_tradesQueue.try_dequeue(trade))
        {
            auto it = _trades.find(trade.tradeId);
            if (it == _trades.end())
            {
                _trades.insert({trade.tradeId, trade});
                DatabaseManager::getInstance().insertTrade(trade);
            }
            else
            {
                it->second = trade;
                DatabaseManager::getInstance().updateTrade(trade);
            }
            publish(trade);
        }
        unique_ptr<Message> message(_consumer->receiveNoWait());
        if (message)
        {
            onMessage(message.get());
        }
    }
}

void PostTradeService::setupMessageProcessor()
{
    _session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
    _destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
    _destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
    _consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group="+to_string(TRADE_MESSAGE)));
    _producer.reset(_session->createProducer());
    _producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void PostTradeService::onMessage(Message const* message_)
{
    const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);   
    LOG4CPLUS_INFO(_logger, "Get Message: " << toString(mapMessage));
    MessageType type =(MessageType) mapMessage->getByteProperty("Type");
    switch(type)
    {
        case QUERY_TRADES:
            handleQueryAllTradesRequest(mapMessage);
            break;
        default:
            break;
    }
}

void PostTradeService::handleQueryAllTradesRequest(MapMessage const* message_)
{
    try
    {
        unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
        for (auto const& pair : _trades)
        {
            auto trade = pair.second;
            unique_ptr<MapMessage> message(_session->createMapMessage());
            message->setByteProperty("Group", (unsigned char)TRADE_MESSAGE);
            message->setByteProperty("Type", (unsigned char)QUERY_TRADES);
            message->setCMSCorrelationID(message_->getCMSMessageID());
            message->setBoolean("IsLast", false);
            toMapMessage(trade, message);
            _producer->send(tmpDest.get(), message.get());
            LOG4CPLUS_INFO(_logger, "Publish All Trades[" << toString(message.get()) << "]");
        }
        unique_ptr<MapMessage> message(_session->createMapMessage());
        message->setByteProperty("Group", (unsigned char)TRADE_MESSAGE);
        message->setByteProperty("Type", (unsigned char)QUERY_TRADES);
        message->setCMSCorrelationID(message_->getCMSMessageID());
        message->setBoolean("IsLast", true);
        _producer->send(tmpDest.get(), message.get());
    }
    catch (InvalidDestinationException const& e)
    {
        LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send trades snapshot:" << e.what());
    }
}

void PostTradeService::publish(Trade const& trade_)
{
    unique_ptr<MapMessage> diffMessage(_session->createMapMessage());
    diffMessage->setByteProperty("Group", (unsigned char)TRADE_MESSAGE);
    diffMessage->setByteProperty("Type", (unsigned char)PUBLISH_TRADE);
    toMapMessage(trade_, diffMessage);
    _producer->send(_destinationS2C.get(), diffMessage.get());
    LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(diffMessage.get()) << "]");
}

bool PostTradeService::toMapMessage(Trade const& trade_, unique_ptr<MapMessage> &message_)
{
    if (!message_)
    {
        LOG4CPLUS_ERROR(_logger, "生成Trade消息失败，创建的message为空");
        return false;
    }
    message_->setLong("tid", trade_.tradeId);
    message_->setString("toid", trade_.orderId);
    message_->setString("tiid", trade_.instrumentId);
    message_->setLong("tttime", trade_.tradeTime);
    message_->setByte("tbs", static_cast<unsigned char>(trade_.longShort));
    message_->setByte("toc", static_cast<unsigned char>(trade_.openClose));
    message_->setInt("ttrpr", trade_.tradedPrice);
    message_->setInt("tvoltrd", trade_.volumeTraded);
    message_->setString("tcmns", trade_.comments);
    message_->setInt("tsid", trade_.strategyId);
    message_->setInt("tpid", trade_.portfolioId);
    return true;
}
