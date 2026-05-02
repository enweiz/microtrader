/*************************************************************************
	> File Name: OptionMarketMakerSystem/TradingTimeManager.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn
	> Created Time: Sun 06 Jan 2019 01:58:31 PM CST
 ************************************************************************/
#include "TradingTimeManager.h"

using namespace std;

TradingTimeManager::TradingTimeManager()
{
	if (!log4cplus::Logger::exists("TradingTimeManager"))
	{
		initializeLogger("TradingTimeManager", 200 * (1 << 20), 1);
	}
	_logger = log4cplus::Logger::getInstance("TradingTimeManager");
	setupMessageProcessor();
}

void TradingTimeManager::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(TRADING_TIME)));
	_producer.reset(_session->createProducer());
	_consumer->setMessageListener(this);
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void TradingTimeManager::handleQueryAllExchangeTimesRequest(MapMessage const* message_)
{
	using namespace std::chrono;
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)PORTFOLIO_MESSAGE);
	message->setByteProperty("Type", (unsigned char)QUERY_ALL_EXCHANGE_TIMES);
	message->setCMSCorrelationID(message_->getCMSMessageID());
	message->setLong("CFFEX", duration_cast<seconds>(getExchangeTime(CFFEX).time_since_epoch()).count());
	message->setLong("DCE", duration_cast<seconds>(getExchangeTime(DCE).time_since_epoch()).count());
	message->setLong("CZCE", duration_cast<seconds>(getExchangeTime(CZCE).time_since_epoch()).count());
	message->setLong("SHFE", duration_cast<seconds>(getExchangeTime(SHFE).time_since_epoch()).count());
	message->setLong("SSE", duration_cast<seconds>(getExchangeTime(SSE).time_since_epoch()).count());
	message->setLong("SZSE", duration_cast<seconds>(getExchangeTime(SZSE).time_since_epoch()).count());
	message->setLong("INE", duration_cast<seconds>(getExchangeTime(INE).time_since_epoch()).count());
	message->setLong("GFEX", duration_cast<seconds>(getExchangeTime(GFEX).time_since_epoch()).count());
	unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
	LOG4CPLUS_INFO(_logger, "Send Message:" << toString(message.get()));
	_producer->send(tmpDest.get(), message.get());
}

void TradingTimeManager::onMessage(Message const* message_)
{
	LOG4CPLUS_INFO(_logger, "Get Message: " << toString(message_));
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case QUERY_ALL_EXCHANGE_TIMES:
		handleQueryAllExchangeTimesRequest(mapMessage);
		break;
	default:
		break;
	}
}
