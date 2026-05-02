#pragma once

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
#include <iostream>
#include <memory>
#include <atomic>
#include <iterator>
#include <thread>
#include "LockFreeMPMCQueue.h"
#include <QObject>

#include "RiskSourceModel.h"
#include "TradeDataModel.h"


using namespace activemq::core;
using namespace decaf::util::concurrent;
using namespace decaf::util;
using namespace cms;



enum MessageType
{
	OPTION_EXERCISE,
	PNL_RESET,
	RUN_SCENARIO,

	QUERY_ORDERS,
	MANUAL_DELETE_ORDER,

	ADD_STRATEGY,
	UPDATE_STRATEGY,
	DELETE_STRATEGY,
	QUERY_ALL_STRATEGIES,
	APPLY_STRATEGY,
	LOAD_STRATEGY,
	UNLOAD_STRATEGY,
	START_STRATEGY,
	STOP_STRATEGY,

	QUERY_TRADES,
	MANUAL_INSERT_TRADES,
	MANUAL_UPDATE_TRADES,

	QUIT,

	PUBLISH_TRADE,
	PUBLISH_ORDER,
	PUBLISH_INSTRUMENT,
	PUBLISH_CURVE,
	PUBLISH_RISK,
	PUBLISH_STRATEGY,

	QUERY_ALL_INSTRUMENTS,
	DOWNLOAD_INSTRUMENT_BY_CONDITION,
	DOWNLOAD_ALL_INSTRUMENTS,
	ASYNC_UPDATE_INSTRUMENT,
	SYNC_UPDATE_INSTRUMENT,
	DELETE_INSTRUMENT_BY_CONDITION,
	DELETE_ALL_INSTRUMENTS,
	CLEANUP_EXPIRIED_INSTRUMENTS,

	QUERY_ALL_PORTFOLIOS,
	UPDATE_PORTFOLIO,
	ADD_PORTFOLIO,

	QUERY_ALL_RISKS,
	UPDATE_RISK,

	ADD_VOLATILITY_CURVE,
	QUERY_ALL_VOLATILITY_CURVES,
	UPDATE_VOLATILITY_CURVE,
	APPLY_VOLATILITY_CURVE,

	CLIENT_LOGIN,
	QUERY_ALL_EXCHANGE_AND_UNDERLYINGS,

	PUBLISH_PORTFOLIO,
	PUBLISH_NEW_INSTRUMENT,
	PUBLISH_DELETE_INSTRUMENT,

	MANUAL_SEND_ORDER,

	PUBLISH_YIELD_CURVE,					 // 47
	QUERY_ALL_YIELDCURVES,					 // 48
	ADD_YIELDCURVE,							 // 49
	UPDATE_YIELDCURVE,						 // 50
	CHANGE_NAME_YIELDCURVE,					 // 51
	
	CLIENT_HEARTBEAT,						 // 52
	SERVER_HEARTBEAT,						 // 53
	CLIENT_LOGOUT,							 // 54
	EMERGENCY_STOP,

	QUERY_RISK_CONTROL_PARAMETERS,
	UPDATE_RISK_CONTROL_PARAMETERS,
	PUBLISH_RISK_CONTROL_PARAMETERS,
	PUBLISH_NOTIFICATION_MESSAGE,
	QUERY_ALL_NOTIFICATION_MESSAGE,
	ADD_INSTRUMENT,
	UNAPPLY_STRATEGY,
	PUBLISH_DELETE_COUNT,
	QUERY_ALL_DELETE_COUNTS,

	QUERY_ALL_EXCHANGE_TIMES,
	QUERY_ALL_QUOTE_REQUESTS,
	PUBLISH_QUOTE_REQUEST,

	SERVER_LOGOUT_NOTICE,

	UPDATE_POSITION,
	RESET_PNL,

	PUBLISH_NEW_EXPIRY,
	PUBLISH_EXPIRY,
	ASYNC_UPDATE_EXPIRY,

	QUERY_ALL_EXECS,
	MANUAL_SEND_EXEC,
	MANUAL_DELETE_EXEC,
	PUBLISH_EXEC,

	QUERY_RISK_MATRIX,
	PUBLISH_RISK_MATRIX,
	QUERY_RISK_MATRIX_DETAIL,
	PUBLISH_RISK_MATRIX_DETAIL,

	ADJUST_PORTFOLIO,

	MANUAL_SEND_QUOTE,
	MANUAL_DELETE_QUOTE,
	QUERY_ALL_MANUAL_QUOTES,
	PUBLISH_MANUAL_QUOTE,
	
};

class MessageService : public QObject,
	public ExceptionListener

{
	Q_OBJECT

private:

	cms::Connection*            _connection;

	static const int MAX_SLEEP_IN_MICROSECONDS = 1;
	static const int MAX_SEND_RETRIES = 10;

private:
	MessageService(QObject *parent);
	MessageService(int waitMillis_ = 30000);
	virtual ~MessageService();


public:

	static MessageService& getInstance()
	{
		static MessageService instance;
		return instance;
	}


	/* FUN: 启动两个线程分别处理两个dispatch队列，即将其中消息取出，发送给MQ客户端
	*
	*  IN:
	* OUT:
	*/
	void start();

	/* FUN: 终止线程
	*
	*  IN:
	* OUT:
	*/
	void stop();


	/* FUN: 处理MQ异常的回调函数
	*      ExcepionListener接口实现
	*
	*  IN: e，异常
	* OUT:
	*/
	virtual void onException(const CMSException& e AMQCPP_UNUSED);

	std::unique_ptr<cms::Session> createSession(cms::Session::AcknowledgeMode ackMode = cms::Session::AUTO_ACKNOWLEDGE);

};
