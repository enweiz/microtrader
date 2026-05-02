#pragma once

#include <optional>
#include <future>
#include "../ommglobals.h"
#include "functions.h"

#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "Message/gateway_messages.pb.h"

#include "IMarketdataSource.h"
#include <tcpshm/tcpshm_client.h>
#include "LockFreeQueue.h"

using namespace std;
using namespace tcpshm;

struct NewInstrumentMessageTcpshm
{
	char instrumentId[32];
};

struct RemoveInstrumentMessageTcpshm
{
	char instrumentId[31];
};

struct ClientConf
{
	static const uint32_t NameSize = 128;
	static const uint32_t ShmQueueSize = 128 * 1024 * 1024; // must be power of 2
	static const bool ToLittleEndian = true; // set to the endian of majority of the hosts

	using LoginUserData = char;
	using LoginRspUserData = char;

	static const int64_t NanoInSecond = 1000000000LL;

	static const uint32_t TcpQueueSize = 655360;       // must be a multiple of 8
	static const uint32_t TcpRecvBufInitSize = 40960; // must be a multiple of 8
	static const uint32_t TcpRecvBufMaxSize = 81920;  // must be a multiple of 8
	static const bool TcpNoDelay = true;

	static const int64_t ConnectionTimeout = 10 * NanoInSecond;
	static const int64_t HeartBeatInverval = 3 * NanoInSecond;

	using ConnectionUserData = char;
};

class MarketDataSourceTcpshm;
using TSClient = tcpshm::TcpShmClient<MarketDataSourceTcpshm, ClientConf>;

class MarketDataSourceTcpshm : public IMarketdataSource, public TSClient
{
private:
	optional<unsigned int> _bdSequenceNo;

	log4cplus::Logger _logger;
	log4cplus::Logger _marketDataLogger;

public:
	MarketDataSourceTcpshm(string username, string dirName);
	virtual ~MarketDataSourceTcpshm() = default;

	int startHQ(const MarketDataConfig& config) override;
	int stopHQ() override;
	int subsMarketData(char* ppInstrumentID[], int nCount) override;
	int unsubsMarketData(char* ppInstrumentID[], int nCount) override;
	int subsRequestForQuote(char* ppInstrumentID[], int nCount) override;
	int unsubsRequestForQuote(char* ppInstrumentID[], int nCount) override;
    void handleSubscribeInstrument();
	//以下是Tchshm行情的接口实现
public:
	void OnSystemError(const char* msg_, int code_);
	void OnLoginReject(const LoginRspMsg* login_rsp);
	int64_t OnLoginSuccess(const LoginRspMsg* login_rsp);
	void OnSeqNumberMismatch(uint32_t local_ack_seq,
		uint32_t local_seq_start,
		uint32_t local_seq_end,
		uint32_t remote_ack_seq,
		uint32_t remote_seq_start,
		uint32_t remote_seq_end);
	void OnServerMsg(tcpshm::MsgHeader* header);
	void OnDisconnected(const char* reason, int sys_errno);
	void updateInstrumentAndPublish(SourceMarketDataDefMD const& marketData);
	void updateInstrumentAndPublish(MarketDataFeed const& marketData);
	void run();
private:
	std::future<void> _multicastMarketDataFuture;
	Connection* _conn = nullptr;
	LockFreeMPMCQueue<std::variant<NewInstrumentMessageTcpshm, RemoveInstrumentMessageTcpshm>> _instrumentMessageQueue{ 10000 };
};
