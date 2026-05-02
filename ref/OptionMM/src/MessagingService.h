/*************************************************************************
	> File Name: ../../OrderStrategyForHFT/OrderStrategyForHFT/MessagingService.h
	> Author: Zhu Liang
	> Mail: Anonymous
	> Created Time: 2017年04月30日 17:30:53
 ************************************************************************/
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
#include <thread>
#include "ommglobals.h"
#include "functions.h"
#include "LockFreeQueue.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

using namespace activemq::core;
using namespace decaf::util::concurrent;
using namespace decaf::util;
using namespace cms;

class Strategy;
class MessagingService : public ExceptionListener
{
private:

	cms::Connection* _connection;

private:

	log4cplus::Logger _logger;

public:

	static MessagingService& getInstance()
	{
		static MessagingService instance;
		return instance;
	}

	virtual ~MessagingService();

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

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

	std::unique_ptr<cms::Session> createSession(cms::Session::AcknowledgeMode ackMode_);

	// 处理MQ异常的回调函数
	// ExcepionListener接口实现
	virtual void onException(const CMSException& e AMQCPP_UNUSED);

private:

	MessagingService(int waitMillis_ = 30000);

	MessagingService(MessagingService const&) = delete;
	MessagingService(MessagingService&) = delete;
	MessagingService& operator=(MessagingService const&) = delete;

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
