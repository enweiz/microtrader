#pragma once
#include <cms/MessageListener.h>
#include "MessageService.h"

class TradingTimeManager : public QObject
{
	Q_OBJECT
public:
	static TradingTimeManager & getInstance()
	{
		static TradingTimeManager instance;
		return instance;
	}

	bool initializeData();
	QDateTime getExchangeTime(ExchangeId exchangeId_) const
	{
		switch (exchangeId_)
		{
		case ExchangeId::CFFEX:
			return QDateTime::currentDateTime().addSecs(_offsetCFFEX);
		case ExchangeId::DCE:
			return QDateTime::currentDateTime().addSecs(_offsetDCE);
		case ExchangeId::CZCE:
			return QDateTime::currentDateTime().addSecs(_offsetCZCE);
		case ExchangeId::SHFE:
			return QDateTime::currentDateTime().addSecs(_offsetSHFE);
		case ExchangeId::SSE:
			return QDateTime::currentDateTime().addSecs(_offsetSSE);
		case ExchangeId::SZSE:
			return QDateTime::currentDateTime().addSecs(_offsetSZSE);
		default:
			return QDateTime::currentDateTime();
		}
	}
private:
	TradingTimeManager(QObject* parent = Q_NULLPTR);
	virtual ~TradingTimeManager() = default;
	TradingTimeManager(TradingTimeManager const& other_) = delete;
	TradingTimeManager& operator=(TradingTimeManager const& rhs) = delete;
	TradingTimeManager(TradingTimeManager && other_) = delete;
	TradingTimeManager& operator=(TradingTimeManager && rhs) = delete;

	int64_t _offsetCFFEX = 0;
	int64_t _offsetDCE = 0;
	int64_t _offsetCZCE = 0;
	int64_t _offsetSHFE = 0;
	int64_t _offsetSSE = 0;
	int64_t _offsetSZSE = 0;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;

	void setupMQSession();
};

