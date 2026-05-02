#include "MarketDataSourceTcpshm.h"
#include "../functions.h"
#include "../datatypes.h"
#include "../ClientService.h"
#include <sstream>
#include <thread>
#include <sys/syscall.h>

MarketDataSourceTcpshm::MarketDataSourceTcpshm(string username, string dirName) :
	TSClient(username, dirName)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	_marketDataLogger = log4cplus::Logger::getInstance(stringToTString("MarketDataRecords"));
}

int MarketDataSourceTcpshm::startHQ(const MarketDataConfig& config)
{
	_config = config;
	_multicastMarketDataFuture = std::async(std::launch::async, &MarketDataSourceTcpshm::run, this);
	return 0;
}

int MarketDataSourceTcpshm::stopHQ()
{
	_multicastMarketDataFuture.get();
	return 0;
}

int MarketDataSourceTcpshm::subsMarketData(char* ppInstrumentID[], int nCount)
{
	if (nCount > 0)
	{
		for (int i = 0; i < nCount; i++)
		{
			NewInstrumentMessageTcpshm newIns;
			STRNCPY(newIns.instrumentId, ppInstrumentID[i], sizeof(newIns.instrumentId));
			if (_instrumentMessageQueue.enqueue(newIns)) {
				return 0;
			}
			else {
				return -1;
			}
		}
	}
	else {
		LOG4CPLUS_ERROR(_logger, "Subscribe Count is not a positive number!");
		return -1;
	}
	return 0;
}

int MarketDataSourceTcpshm::unsubsMarketData(char* ppInstrumentID[], int nCount)
{
	if (nCount > 0)
	{
		for (int i = 0; i < nCount; i++)
		{
			RemoveInstrumentMessageTcpshm rmIns;
			STRNCPY(rmIns.instrumentId, ppInstrumentID[i], sizeof(rmIns.instrumentId));
			if (_instrumentMessageQueue.enqueue(rmIns)) {
				return 0;
			}
			else {
				return -1;
			}
		}
	}
	else {
		LOG4CPLUS_ERROR(_logger, "Unsubscribe Count is not a positive number!");
		return -1;
	}
	return 0;
}

int MarketDataSourceTcpshm::subsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	return 0;
}

int MarketDataSourceTcpshm::unsubsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	return 0;
}

void MarketDataSourceTcpshm::OnSystemError(const char* msg_, int code_)
{
    LOG4CPLUS_ERROR(_logger, "OnSystemError:msg=" << msg_ << ", code=" << code_);
	cout << "TcpShm 系统错误: errorCode:" << code_ << ", errorMessage=" << msg_ << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void MarketDataSourceTcpshm::OnLoginReject(const LoginRspMsg* login_rsp)
{
	LOG4CPLUS_INFO(_logger, "Login rejected, reason:" << login_rsp->error_msg);
	cout << "TcpShm 登录被拒绝  errorMessage=" << login_rsp->error_msg << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}
int64_t MarketDataSourceTcpshm::OnLoginSuccess(const LoginRspMsg* login_rsp)
{
	LOG4CPLUS_INFO(_logger, "Login success");
	return std::chrono::system_clock::now().time_since_epoch().count();
}

void MarketDataSourceTcpshm::OnSeqNumberMismatch(uint32_t local_ack_seq,
	uint32_t local_seq_start,
	uint32_t local_seq_end,
	uint32_t remote_ack_seq,
	uint32_t remote_seq_start,
	uint32_t remote_seq_end)
{
	LOG4CPLUS_WARN(_logger, "Mismatch");
	cout << "TcpShm 行情断开: SeqNumber Mismatch." << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void MarketDataSourceTcpshm::OnServerMsg(tcpshm::MsgHeader* header)
{
	switch (header->msg_type)
	{
	case MARKETDATA_FEED:
	{
		MarketDataFeed message;
		message.ParseFromArray(header + 1, header->size - sizeof(tcpshm::MsgHeader));
		updateInstrumentAndPublish(message);
		break;
	}
	case SOURCEMARKETDATADEFMD:
	{
		void* rpt = (tcpshm::MsgHeader*)header + 1;
		updateInstrumentAndPublish(*static_cast<SourceMarketDataDefMD *>(rpt));
		break;
	}
	case END_OF_SNAPSHOT_RESPONSE:
		LOG4CPLUS_INFO(_logger, "EndOfSnapshotResponse");
		break;
	case QUOTE_DISCONNECTED:
		LOG4CPLUS_WARN(_logger, "Quote Disconnected!");
		cout << "行情网关断开!" << endl;
		ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
		break;
	default:
		break;
	}
	_conn->Pop();
}

void MarketDataSourceTcpshm::updateInstrumentAndPublish(MarketDataFeed const& marketData)
{
	try
	{
		SourceMarketDataDef mktData;
		mktData.instrumentId = string(marketData.instrument_id());

		mktData.bidvolumes[0] = marketData.bid_volume1();
		mktData.bidvolumes[1] = marketData.bid_volume2();
		mktData.bidvolumes[2] = marketData.bid_volume3();
		mktData.bidvolumes[3] = marketData.bid_volume4();
		mktData.bidvolumes[4] = marketData.bid_volume5();

		mktData.bidprices[0] = marketData.bid_price1();
		mktData.bidprices[1] = marketData.bid_price2();
		mktData.bidprices[2] = marketData.bid_price3();
		mktData.bidprices[3] = marketData.bid_price4();
		mktData.bidprices[4] = marketData.bid_price5();

		mktData.askvolumes[0] = marketData.ask_volume1();
		mktData.askvolumes[1] = marketData.ask_volume2();
		mktData.askvolumes[2] = marketData.ask_volume3();
		mktData.askvolumes[3] = marketData.ask_volume4();
		mktData.askvolumes[4] = marketData.ask_volume5();

		mktData.askprices[0] = marketData.ask_price1();
		mktData.askprices[1] = marketData.ask_price2();
		mktData.askprices[2] = marketData.ask_price3();
		mktData.askprices[3] = marketData.ask_price4();
		mktData.askprices[4] = marketData.ask_price5();

		mktData.lowerLimit = marketData.lower_limit_price();
		mktData.upperLimit = marketData.upper_limit_price();

		mktData.preclosePrice = marketData.preclose_price();
		mktData.presettlePrice = marketData.presettle_price();

		mktData.lastprice = marketData.last_price();
		mktData.tradedVolume = marketData.volume();
		mktData.turnover = marketData.turnover();

		mktData.lastupdateTime = marketData.update_time();
        mktData.localTime = marketData.local_nanotime();

		if (pMdSourceListener)
		{
			pMdSourceListener->onRtnMarketData(mktData);
		}
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因未知！");
	}
}


void MarketDataSourceTcpshm::updateInstrumentAndPublish(SourceMarketDataDefMD const& marketData)
{
	try
	{
		if (pMdSourceListener)
		{
			pMdSourceListener->onRtnMarketData(marketData);
		}
		return;
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "行情回报处理出错！原因未知！");
	}
}

void MarketDataSourceTcpshm::OnDisconnected(const char* reason, int sys_errno)
{
	LOG4CPLUS_INFO(_logger, "Disconnected");
	cout << "TcpShm 行情断开: errorCode:" << sys_errno << ", errorMessage=" << reason << endl;
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void MarketDataSourceTcpshm::run()
{
	string ip = _config.addr;
	int port = _config.port;
	bool use_shm = true;
	if (_config.topic == "tcp") {
		use_shm = false;
	}
	if (!Connect(use_shm, ip.c_str(), port, 0))
	{
		LOG4CPLUS_ERROR(_logger, "Connection failed");
		cout << "TcpShm 行情网关连接失败!" << flush << endl;
		ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
	}
	_conn = &GetConnection();

    if(use_shm){
        thread shm_thr([this]() {
            if (MD_SERVICE_CPU_AFFINITY_NUM > 0) cpupin(MD_SERVICE_CPU_AFFINITY_NUM);
            while(!_conn->IsClosed()){
                PollShm();
            }
        });
    
        while (!_conn->IsClosed())
        {
            handleSubscribeInstrument();
            auto now = getNowTimeNs();
        	PollTcp(now);
            usleep(100000);
        }
        shm_thr.join();
    }else{
        if (MD_SERVICE_CPU_AFFINITY_NUM > 0) cpupin(MD_SERVICE_CPU_AFFINITY_NUM);
	    while (!_conn->IsClosed())
	    {
            auto now = getNowTimeNs();
            handleSubscribeInstrument();
		    PollTcp(now);
	    }
    }
	Stop();
	ClientService::getInstance().Mayday(ServerCondition::QUOTE_DISCONNECT);
}

void MarketDataSourceTcpshm::handleSubscribeInstrument()
{
    std::variant<NewInstrumentMessageTcpshm, RemoveInstrumentMessageTcpshm> message;
    while (_instrumentMessageQueue.try_dequeue(message))
    {
        visit([&](auto&& arg)
            {
                using T = decay_t<decltype(arg)>;
                if constexpr (is_same_v<T, NewInstrumentMessageTcpshm>)
                {
                    LOG4CPLUS_DEBUG(_logger, "NewInstrumentMessageTcpshm:" << arg.instrumentId);
                    SubscribeRequest message;
                    message.add_instrument_ids(arg.instrumentId);
                    auto size = message.ByteSizeLong();
                    auto header = _conn->Alloc(size);
                    if (nullptr != header) {
                        header->msg_type = SUBSCRIBE_REQUEST;
                        message.SerializeToArray(header + 1, size);
                        _conn->Push();
                    }
                    else {
                        LOG4CPLUS_FATAL(_logger, "Subscribe failed, NewInstrumentMessageTcpshm:" << arg.instrumentId);
                    }
                }
                else if constexpr (is_same_v<T, RemoveInstrumentMessageTcpshm>)
                {
                    LOG4CPLUS_DEBUG(_logger, "RemoveInstrumentMessageTcpshm:" << arg.instrumentId);
                    UnsubscribeRequest message;
                    message.add_instrument_ids(arg.instrumentId);
                    auto size = message.ByteSizeLong();
                    auto header = _conn->Alloc(size);
                    if (nullptr != header) {
                        header->msg_type = UNSUBSCRIBE_REQUEST;
                        message.SerializeToArray(header + 1, size);
                        _conn->Push();
                    }
                    else {
                        LOG4CPLUS_FATAL(_logger, "Remove subscribe failed, NewInstrumentMessageTcpshm:" << arg.instrumentId);
                    }
                }
            }, message);
    }
}
