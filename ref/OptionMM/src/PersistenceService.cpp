#include "PersistenceService.h"
#include "functions.h"

using namespace std;

namespace PersistenceService {

PersistenceService& PersistenceService::getInstance() {
    static PersistenceService instance(PERSIST_LISTEN_ADDR, PERSIST_LISTEN_PORT, PERSIST_TCP_DIR, PERSIST_NAME);
    return instance;
}

PersistenceService::PersistenceService(const string& ip_, int port_, const std::string& ptcp_dir, const std::string& name) :
    TSServer(ptcp_dir, name), _runningFlag(false) {
    _listenIP = ip_;
    _listenPort = port_;

    _logger = log4cplus::Logger::getInstance("PersistenceService");
    if (OMM_INFO_LOG_LEVEL == PERSISTENCESERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::INFO_LOG_LEVEL);
    } else if (OMM_WARN_LOG_LEVEL == PERSISTENCESERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::WARN_LOG_LEVEL);
    } else if (OMM_ERROR_LOG_LEVEL == PERSISTENCESERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::ERROR_LOG_LEVEL);
    } else if (OMM_FATAL_LOG_LEVEL == PERSISTENCESERVICE_LOG_LEVEL) {
        _logger.setLogLevel(log4cplus::FATAL_LOG_LEVEL);
    } else {
        _logger.setLogLevel(log4cplus::ALL_LOG_LEVEL);
    }
}

PersistenceService::~PersistenceService() 
{
    if(!_isStopOnUnexpectedExit)
    {
        stop();
        cout << "PersistenceService stopped" << endl;
    }
}

bool PersistenceService::stopOnUnexpectedExit()
{
    cout << "PersistenceService stopped" << endl;
    _isStopOnUnexpectedExit = true;
    return stop();
}

bool PersistenceService::initialize() {
    return true;
}

bool PersistenceService::start() {
    bool expected = false;
    if (_runningFlag.compare_exchange_strong(expected, true))
    {
        if (!this->Start(_listenIP.c_str(), _listenPort))
        {
            LOG4CPLUS_ERROR(_logger, "TcpShm start failed");
            return false;
        }
        runTcpShmServer();
        LOG4CPLUS_WARN(_logger, "Persistence主循环启动成功！");
        return true;
    }
    else
    {
        LOG4CPLUS_WARN(_logger, "Persistence主循环启动失败！因为无法停止之前的服务！");
        return true;
    }
    return true;
}

bool PersistenceService::stop() {
    bool expected = true;
    if (_runningFlag.compare_exchange_strong(expected, false)) {
        for(auto &thread : _runningThreads){
            if (thread.joinable()) {
                thread.join();
            }
        }
        LOG4CPLUS_WARN(_logger, "PersistenceService stopped");
    } else {
        LOG4CPLUS_WARN(_logger, "PersistenceService already stopped.");
    }
    this->Stop();
    return true;
}

void PersistenceService::runTcpShmServer() {
    _runningThreads.emplace_back([this]() {
        while (_runningFlag) {
            auto now = getNowTimeNs();
            this->PollCtl(now);
            this->PollTcp(now, 0);

            // 处理conn中的client message
            this->PollShm(0);
            // 处理订阅，分发等指令 
            doMessage();
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        LOG4CPLUS_WARN(_logger, "PersistenceService: exited");
    });
}

void PersistenceService::doMessage() {
    PersistenceServiceMessage dataMsg;
    while (_messageQueue.try_dequeue(dataMsg)) {
        processMsg(dataMsg);
    }
}

void PersistenceService::processMsg(const PersistenceServiceMessage& dataMsg_)
{
    std::visit([&](auto&& arg) {
        using T = decay_t<decltype(arg)>;
        if constexpr (is_same_v<T, InfluxdbQuote>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send quote error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");

            if (strcmp(arg.influxdb_note, "QS准备下单") == 0)
            {
                const auto& instrument = *arg.pInstrument;
                LOG4CPLUS_WARN(_logger, "InstrumentId=" << instrument.instrumentId
                    << ", todayLongOpen=" << instrument.todayLongPosition
                    << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                    << ", todayShortOpen=" << instrument.todayShortPosition
                    << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                    << ", totalLongPosition=" << instrument.totalLongPosition
                    << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                    << ", totalShortPosition=" << instrument.totalShortPosition
                    << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                    );
            }
        }
        else if constexpr (is_same_v<T, InfluxdbQuoteFeed>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send quoteFeed error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.recvTime << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbOrder>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send order error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");

            if (strcmp(arg.influxdb_note, "OS准备下单") == 0)
            {
                const auto& instrument = *arg.pInstrument;
                LOG4CPLUS_WARN(_logger, "InstrumentId=" << instrument.instrumentId
                    << ", todayLongOpen=" << instrument.todayLongPosition
                    << ", todayClosableLongOpen=" << instrument.todayClosableLongPosition
                    << ", todayShortOpen=" << instrument.todayShortPosition
                    << ", todayClosableShortOpen=" << instrument.todayClosableShortPosition
                    << ", totalLongPosition=" << instrument.totalLongPosition
                    << ", totalClosableLongPosition=" << instrument.totalClosableLongPosition
                    << ", totalShortPosition=" << instrument.totalShortPosition
                    << ", totalClosableShortPosition=" << instrument.totalClosableShortPosition
                    );
            }
        }
        else if constexpr (is_same_v<T, InfluxdbOrderFeed>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send order error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.recvTime << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbTrade>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send trade error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbRisk>)
        {
            if (arg.bInsertInfluxdb && _isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send risk error");
                    }
                }
            }
            LOG4CPLUS_INFO(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << toString(arg) << "]");
        }
        else if constexpr (is_same_v<T, persist::InfluxdbInstrument>)
        {
            if (_isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send instrument error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "persist instrument:[" << static_cast<persist::InfluxdbInstrument>(arg).ShortDebugString() << "]");
        }
        else if constexpr (is_same_v<T, persist::InfluxdbPricing>)
        {
            if (_isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send pricing error");
                    }
                }
            }
            LOG4CPLUS_WARN(_logger, "persist pricing:[" << static_cast<persist::InfluxdbPricing>(arg).ShortDebugString() << "]");
        }
        else if constexpr (is_same_v<T, persist::InfluxdbSviCurveParameters>)
        {
            if (_isSubAll)
            {
                for (auto pConn : _subAllDataConnSet)
                {
                    if (!sendMsg(pConn, arg))
                    {
                        LOG4CPLUS_ERROR(_logger, "Send InfluxdbSviCurveParameters error");
                    }
                }
            }
            LOG4CPLUS_INFO(_logger, "persist InfluxdbSviCurveParameters:[" << static_cast<persist::InfluxdbSviCurveParameters>(arg).ShortDebugString() << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbGatewayCreateOrderResponse>)
        {
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbGatewayCancelOrderResponse>)
        {
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbGatewayCreateQuoteResponse>)
        {
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, InfluxdbGatewayCancelQuoteResponse>)
        {
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.influxdb_time << ") " << arg.influxdb_note << ":[" << arg << "]");
        }
        else if constexpr (is_same_v<T, PersistenceInternalMsg>)
        {
            switch(arg.msgType)
            {
                case PersistenceMsgType::ClientDisconnectMsg:
                    {
                        _subAllDataConnSet.erase(arg.pConn);
                        if (_subAllDataConnSet.size() == 0)
                        {
                            _isSubAll = false;
                        }
                    }
                    break;
                default:
                    LOG4CPLUS_WARN(_logger, "Unknown internal msg type:" << static_cast<int>(arg.msgType));
                    break;
            }
        }
        else if constexpr (is_same_v<T, PersistLogInfo>)
        {
            LOG4CPLUS_WARN(_logger, "(" << arg.fileName << ":" << arg.lineNum << "-" << arg.logTime << ") " << arg.logInfo);
        }
        else
        {
            LOG4CPLUS_WARN(_logger, "Unknown msg");
        }
    }, dataMsg_);
}

}
