/*************************************************************************
    > File Name: MessagingService.cpp
    > Author: ma6174
    > Mail: ma6174@163.com 
    > Created Time: 2017年04月30日 23:32:35
 ************************************************************************/
#include "MessagingService.h"
#include "PortfolioManager.h"
#include "DatabaseManager.h"
#include "InstrumentManager.h"
#include "OrderService.h"
#include <thread>
#include "StrategyManager.h"
#include <ctime>
#include <chrono>
#include "FTDCService.h"
#include "VolatilityService.h"
#include "Strategy.h"

using namespace std;

MessagingService::MessagingService(int waitMillis_) :
    _connection(nullptr)
{
    _logger = log4cplus::Logger::getInstance(stringToTString("MessagingService"));
}

MessagingService::~MessagingService()
{
    stop();
}

unique_ptr<Session> MessagingService::createSession(Session::AcknowledgeMode ackMode_)
{
    if (_connection == nullptr)
        throw "MQ Connection Is Nullptr";
    return unique_ptr<Session>(_connection->createSession(ackMode_));
}

void MessagingService::start()
{
    try
    {
        stop();
        unique_ptr<ConnectionFactory> connectionFactory( ConnectionFactory::createCMSConnectionFactory(MESSAGE_MQ_ADDRESS));
        _connection = connectionFactory->createConnection();
        _connection->start();
        _connection->setExceptionListener(this);
    }
    catch (CMSException& e)
    {
        LOG4CPLUS_ERROR(_logger, "MQ初始化时出错！原因：" << e.getMessage().c_str());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(_logger, "MQ初始化遇到未知错误！");
    }
}

void MessagingService::stop()
{
    if(_connection) _connection->close();
}

// 注意下面的handle函数都在同一线程运行，即处理GUI请求没有并行处理
// 这样做的考虑是避免线程开销，另外GUI这里短暂等待可以被接受

void MessagingService::onException(const CMSException& e AMQCPP_UNUSED)
{
    LOG4CPLUS_ERROR(_logger, "错误！原因：" << e.getMessage().c_str());
    e.printStackTrace();
    //exit(1);
}
