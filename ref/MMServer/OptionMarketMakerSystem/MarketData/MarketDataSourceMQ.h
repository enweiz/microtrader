#pragma once

#include "../functions.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

#include "IMarketdataSource.h"
#include <thread>
#include <activemq/library/ActiveMQCPP.h>
#include <decaf/lang/Thread.h>
#include <decaf/lang/Runnable.h>
#include <decaf/lang/Integer.h>
#include <decaf/lang/Long.h>
#include <decaf/lang/System.h>
#include <activemq/core/ActiveMQConnectionFactory.h>
#include <activemq/util/Config.h>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/TextMessage.h>
#include <cms/BytesMessage.h>
#include <cms/MapMessage.h>
#include <cms/ExceptionListener.h>
#include <cms/MessageListener.h>

#include "../LockFreeMPMCQueue.h"
#include "../MessagingService.h"

class MarketDataSourceMQ : public IMarketdataSource, public cms::ExceptionListener, public cms::MessageListener
{
private:
	///接口状态标志
	bool _runningFlag;
	log4cplus::Logger         _logger;
	log4cplus::Logger     _marketDataLogger;

	cms::Connection*                     _connection;
	cms::Session*                        _session;
	cms::Destination*                    _destinationMd;
	cms::MessageConsumer*                _consumer;

	std::thread                          _threadDispatch;
	LockFreeMPMCQueue<string>            _messagesToDispatch{ MAX_QUEUE_LENGTH };

public:
	MarketDataSourceMQ();
	virtual ~MarketDataSourceMQ() = default;

	virtual int startHQ(const MarketDataConfig& config);

	virtual int stopHQ();

	virtual int subsMarketData(char *ppInstrumentID[], int nCount);

	virtual int unsubsMarketData(char *ppInstrumentID[], int nCount);

	virtual int subsRequestForQuote(char *ppInstrumentID[], int nCount);

	virtual int unsubsRequestForQuote(char *ppInstrumentID[], int nCount);


	//以下是期权MQ行情的接口
public:
	/* FUN: 处理客户端消息的回调函数，只负责将消息传入dispatch队列，具体处理由dispatch函数负责
	*      MessageListener接口实现
	*
	*  IN: message，MQ负责传入
	* OUT:
	*/
	virtual void onMessage(const cms::Message* message);

	/* FUN: 处理MQ异常的回调函数
	*      ExcepionListener接口实现
	*
	*  IN: e，异常
	* OUT:
	*/
	virtual void onException(const cms::CMSException& e AMQCPP_UNUSED);

private:
	// 启动MQ行情线程
	void startMQ();
	// 停止MQ行情线程，同时释放资源
	void stopMQ();

	// 行情线程函数
	void doDispatch();

	// 从_messagesToDispatch队列中取消息，通过decode消息决定调用各相关handle***Request函数
	void dispatch(const string &message_);

	InstrumentTradingStatus getTradingStatusMQ(string const& market_, char status_);
};