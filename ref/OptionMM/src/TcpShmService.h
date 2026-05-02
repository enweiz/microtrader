#pragma once
#include "IPlatformService.h"
#include "OrderService.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include <set>
#include <future>
#include <unordered_map>
#include <condition_variable>
#include <cpp_redis/cpp_redis>
#include <tcpshm/tcpshm_client.h>
#include "Message/order_messages.pb.h"
#include "ClientService.h"

#include <regex>
using namespace  tcpshm;
using namespace  std;

struct TDGWCreateOrderRequest : public GatewayCreateOrderRequest
{
    char instrumentId[CHAR_SMALL_SIZE] = { 0 };
    ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    void* sender = nullptr;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const TDGWCreateOrderRequest &req_)
    {
        os << "TDGWCreateOrderRequest={"
            << "instrumentId" << "=" << req_.pInstrument->instrumentId << "|"
            << "InternalId" << "=" << req_.internalId << "|"
            << "longShort" << "=" << req_.longShort << "|"
            << "price" << "=" << req_.price << "|"
            << "volume" << "=" << req_.volume << "|"
            << "orderType" << "=" << req_.orderType << "|"
            << "matchCondition" << "=" << req_.matchCondition << "|"
            << "openClose" << "=" << req_.openClose
            << "}";
        return os;
    }
};

struct TDGWCancelOrderRequest : public GatewayCancelOrderRequest
{
    // add by xiexx
	bool outterCancelRequest{true};
	void* sender{nullptr};


    template<typename OStream>
    friend OStream &operator<<(OStream &os, const TDGWCancelOrderRequest &req_)
    {
        os << "TDGWCancelOrderRequest={"
            << "instrumentId" << "=" << req_.pInstrument->instrumentId << "|"
            << "InternalId" << "=" << req_.internalId << "|"
            << "userFieldInt" << "=" << req_.userFieldInt
            << "}";
        return os;
    }
};

struct TDGWCreateQuoteRequest : public GatewayCreateQuoteRequest
{
    void* sender = nullptr;
    ExchangeId exchangeId = EXCHANGE_UNINITIALIZED;
    char instrumentId[CHAR_SMALL_SIZE] = { 0 };

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const TDGWCreateQuoteRequest &req_)
    {
        os << "TDGWCreateQuoteRequest={"
            << "instrumentId" << "=" << req_.pInstrument->instrumentId << "|"
            << "InternalId" << "=" << req_.internalId << "|"
            << "bidSide" << "=" << req_.bidSide << "|"
            << "askSide" << "=" << req_.askSide << "|"
            << "rfqId" << "=" << req_.rfqId
            << "}";
        return os;
    }
};

struct TDGWCancelQuoteRequest : public GatewayCancelQuoteRequest
{
	// add by xiexx
	bool outterCancelRequest{true};
	void* sender{nullptr};

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const TDGWCancelQuoteRequest &req_)
    {
        os << "TDGWCancelQuoteRequest["
            << "instrumentId" << '=' << req_.pInstrument->instrumentId << '|'
            << "InternalId" << '=' << req_.internalId << '|'
            << "side" << '=' << static_cast<int>(req_.side) << '|'
            << "userFieldInt" << '=' << req_.userFieldInt
            << "]";
        return os;
    }
};

// configurations that must be the same between server and client
struct CommonConf
{
    static const uint32_t NameSize = 128; // TODO 128
    static const uint32_t ShmQueueSize = 128 * 1024 *1024; // must be power of 2
    static const bool ToLittleEndian = true; // set to the endian of majority of the hosts

    using LoginUserData = char;
    using LoginRspUserData = char;
};

struct ClientConf : public CommonConf
{
  static const int64_t NanoInSecond = 1000000000LL;

  static const uint32_t TcpQueueSize = 655360;       // must be a multiple of 8
  static const uint32_t TcpRecvBufInitSize = 40960; // must be a multiple of 8
  static const uint32_t TcpRecvBufMaxSize = 81920;  // must be a multiple of 8
  static const bool TcpNoDelay = true;

  static const int64_t ConnectionTimeout = 10 * NanoInSecond;
  static const int64_t HeartBeatInverval = 3 * NanoInSecond;

  using ConnectionUserData = char;
};

struct PositionInfo
{
    char instrumentId[CHAR_SMALL_SIZE]                = {0};
    int longPosition = 0;
    int shortPosition = 0;
    int todayLongPosition = 0;
    int todayShortPosition = 0;
    int longExerciseFrozen = 0;
    int shortExerciseFrozen = 0;
    PriceType preSettlePrice{NAN};
    bool isLast                                       = false;
};

struct InstrumentInfo
{
   char instrumentId[CHAR_SMALL_SIZE]                = {0};
   char instrumentName[CHAR_SMALL_SIZE]              = {0};
   int instrumentMultiplier                          = UNINITIALIZED_INT;                         // 合约乘数，50ETF期权，一张一般对应10000股现货
   double minimumTick                                = UNINITIALIZED_DOUBLE;
   ExchangeId exchangeId                             = EXCHANGE_UNINITIALIZED;
   PlatformId platformId                             = PLATFORM_UNINITIALIZED;
   InstrumentType instrumentType                     = InstrumentType::Unknown;
   PriceType strike                                        = NAN;
   CallPutType isCall                                = CALL_PUT_UNINITIALIZED;                    // 认购或认沽
   int expDate                                       = 0; // YYYYMMDD
   bool isLast                                       = false;
};

class TcpShmService;
using TSClient = TcpShmClient<TcpShmService, ClientConf>;

class TcpShmService:public TSClient,public IPlatformService
{
    using TcpShmServiceMessage = std::variant<CreateOrderRequest,
          CancelOrderRequest,
          Order,
          Trade,
          CancelAllRequest,
          QueryActiveOrdersRequest
              >;
public:
    static TcpShmService& getInstance();
    // 行情与交易接口的连接、登录事件处理
    bool initialize() override;
    // 资源释放
    void start() override;
    void stop() override;

    void operator=(TcpShmService const& ) = delete;
    TcpShmService( TcpShmService const& ) = delete;

    // 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

    // 此函数不抛异常，异常由ReturnType返回
    ReturnType sendOrder(GatewayCreateOrderRequest const& order);
    ReturnType deleteOrder(GatewayCancelOrderRequest const& order);

    // 此函数不抛异常，异常由ReturnType返回
    ReturnType sendQuote(GatewayCreateQuoteRequest const& quote);
    ReturnType deleteQuote(GatewayCancelQuoteRequest const& quote);

    void pushMessage(GatewayCreateOrderRequest const& req);
    void pushMessage(GatewayCancelOrderRequest const& req);
    void pushMessage(GatewayCreateQuoteRequest const& req);
    void pushMessage(GatewayCancelQuoteRequest const& req);
    
    ReturnType pushMessage(Exec& exec) { return SendingOrderFailure; };
    void onOrderResponse(OrderFeed& orderfeed);
    void onTradeResponse(TradeFeed& tradefeed);
    void onQuoteResponse(QuoteFeed& quotefeed);

    // 此函数允许异常，异常由调用者处理
    // 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
    std::vector<Instrument> queryInstruments() override;

    // 此函数不抛异常，异常由PlatformId返回
    PlatformId getPlatformId() override;

    // 此函数允许异常，异常由调用者处理
    bool canHandle(Instrument const& instrument_) override;

    bool isLive() override;

    void onQueryInstruments(InstrumentInfo const& pInstrument);
    void onQueryInstruments(orderservice::OrderInstrumentResMessage const& pInstrument);
    void onQueryInstrumentsEnd();
    void onQueryPositions(PositionInfo const& pPosition);
    void onQueryPositions(orderservice::OrderPositionResMessage const& pPosition);
    void onQueryPositionsEnd();
    void onRtnInstrumentStatus(InstrumentStatusRes const& res);
    void onRtnExchangeTimeOffset(ExchangeTimeOffsetRes const& res);

    bool cpupin(int cpuid) {
        cpu_set_t my_set;
        CPU_ZERO(&my_set);
        CPU_SET(cpuid, &my_set);
        if(sched_setaffinity(0, sizeof(cpu_set_t), &my_set)) {
            std::cout << "sched_setaffinity error: " << strerror(errno) << std::endl;
            return false;
        }

        return true;
    }

    bool sendCreateOrderRequest(TDGWCreateOrderRequest const & order){
        MsgHeader* header = conn.Alloc(sizeof(TDGWCreateOrderRequest));
        if(!header) return false;
        header->msg_type = CREATEORDER;
        memcpy(header + 1, &order, sizeof(TDGWCreateOrderRequest));
        conn.Push();
        return true;
    }

    bool sendCancelOrderRequest(TDGWCancelOrderRequest const & order){
        MsgHeader* header = conn.Alloc(sizeof(TDGWCancelOrderRequest));
        if(!header) return false;
        header->msg_type = CANCELORDER;
        memcpy(header + 1, &order, sizeof(TDGWCancelOrderRequest));
        conn.Push();
        return true;
    }

    bool sendCreateQuoteRequest(TDGWCreateQuoteRequest const & quote){
        MsgHeader* header = conn.Alloc(sizeof(TDGWCreateQuoteRequest));
        if(!header) return false;
        header->msg_type = CREATEQUOTE;
        memcpy(header + 1, &quote, sizeof(TDGWCreateQuoteRequest));
        conn.Push();
        return true;
    }

    bool sendCancelQuoteRequest(TDGWCancelQuoteRequest const & quote){
        MsgHeader* header = conn.Alloc(sizeof(TDGWCancelQuoteRequest));
        if(!header) return false;
        header->msg_type = CANCELQUOTE;
        memcpy(header + 1, &quote, sizeof(TDGWCancelQuoteRequest));
        conn.Push();
        return true;
    }

    bool sendCancelExecRequest(CancelExecRequest const & exec){
        MsgHeader* header = conn.Alloc(sizeof(CancelExecRequest));
        if(!header) return false;
        header->msg_type = CANCELEXEC;
        memcpy(header + 1, &exec, sizeof(CancelExecRequest));
        conn.Push();
        return true;
    }

    bool sendQueryActiveOrdersReq(QueryActiveOrdersRequest const & req){
        MsgHeader* header = conn.Alloc(sizeof(QueryActiveOrdersRequest));
        if(!header) return false;
        header->msg_type = QUERYACTIVEORDERSREQ;
        memcpy(header + 1, &req, sizeof(QueryActiveOrdersRequest));
        conn.Push();
        return true;
    }

    bool sendCancelAllOrdersReq(CancelAllRequest const & order){
        MsgHeader* header = conn.Alloc(sizeof(CancelAllRequest));
        if(!header) return false;
        header->msg_type = CANCELALLORDERS;
        memcpy(header + 1, &order, sizeof(CancelAllRequest));
        conn.Push();
        return true;
    }

    bool sendQueryInstrumentsReq(QueryInstrumentsRequest const & instrument){
        MsgHeader* header = conn.Alloc(sizeof(QueryInstrumentsRequest));
        if(!header) return false;
        header->msg_type = QUERYINSTRUMENTS;
        memcpy(header + 1, &instrument, sizeof(QueryInstrumentsRequest));
        conn.Push();
        return true;
    }

    bool sendQueryPositonsReq(QueryPositionsRequest const & position){
        MsgHeader* header = conn.Alloc(sizeof(QueryInstrumentsRequest));
        if(!header) return false;
        header->msg_type = QUERYPOSITIONS;
        memcpy(header + 1, &position, sizeof(QueryPositionsRequest));
        conn.Push();
        return true;
    }

    void runTcpshmClient(bool use_shm, const char* server_ipv4, uint16_t server_port) {
            if(!Connect(use_shm, server_ipv4, server_port, 0)) return;
            if(use_shm) {
                poll_shm_thr = new thread([this]() {
                    if(do_cpupin) cpupin(7);
                    while(!conn.IsClosed()) {
                        PollShm();
                        PollTcp(now());
                    }
                });
            }
            else {
                poll_tcp_thr = new thread([this](){
                    if(do_cpupin) cpupin(7);
                    while(!conn.IsClosed()) {
                      PollTcp(now());
                    }
                });
            }
            //Stop();
    }

    inline unsigned long long now() {
      timespec ts;
      ::clock_gettime(CLOCK_REALTIME, &ts);
      return ts.tv_sec * 1000000000 + ts.tv_nsec;
    }


    friend TSClient;
    friend OrderService;
    // called within Connect()
    // reporting errors on connecting to the server
    void OnSystemError(const char* error_msg, int sys_errno) {
        cout << "System Error: " << error_msg << " syserrno: " << strerror(sys_errno) << endl;
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }

    // called within Connect()
    // Login rejected by server
    void OnLoginReject(const LoginRspMsg* login_rsp) {
        cout << "Login Rejected: " << login_rsp->error_msg << endl;
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }

    // called within Connect()
    // confirmation for login success
    int64_t OnLoginSuccess(const LoginRspMsg* login_rsp) {
        cout << "Login Success" << endl;
        return now();
    }

    // called within Connect()
    // server and client ptcp sequence number don't match, we need to fix it manually
    void OnSeqNumberMismatch(uint32_t local_ack_seq,
                             uint32_t local_seq_start,
                             uint32_t local_seq_end,
                             uint32_t remote_ack_seq,
                             uint32_t remote_seq_start,
                             uint32_t remote_seq_end) {
        cout << "Seq number mismatch, name: " << conn.GetRemoteName() << " ptcp file: " << conn.GetPtcpFile()
             << " local_ack_seq: " << local_ack_seq << " local_seq_start: " << local_seq_start
             << " local_seq_end: " << local_seq_end << " remote_ack_seq: " << remote_ack_seq
             << " remote_seq_start: " << remote_seq_start << " remote_seq_end: " << remote_seq_end << endl;
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }

    // called by APP thread
    void OnServerMsg(MsgHeader* header) {
        // TCPSHM库中header->size为uint16类型，最大只能传递65536字节，超过该长度会被截断
        // TCPSHM库中header->size为uint16类型，最大只能传递65536字节，超过该长度会被截断
        // TCPSHM库中header->size为uint16类型，最大只能传递65536字节，超过该长度会被截断
        if (NULL == header) {
            conn.Pop();
            return;
        }
        auto size = header->size - sizeof(MsgHeader);
        void * rpt = header + 1;
        switch(header->msg_type) {
        case ORDERRESPONSE:
            onOrderResponse(*static_cast<OrderFeed *>(rpt));
            break;
        case TRADE:
            onTradeResponse(*static_cast<TradeFeed *>(rpt));
            break;
        case QUOTERESPONSE:
            onQuoteResponse(*static_cast<QuoteFeed *>(rpt));
            break;
        // case EXECRESPONSE:
        //     onExecResponse(*static_cast<ExecBase *>(rpt));
        //     break;
        case INSTRUMENTSRESPONSE: {
            orderservice::OrderInstrumentResMessage message;
            message.ParseFromArray(header + 1 , size);
            onQueryInstruments(message);
            break;
        }
        case POSITIONSRESPONSE: {
            orderservice::OrderPositionResMessage message;
            message.ParseFromArray(header + 1, size);
            onQueryPositions(message);
            break;
        }
        case INSTRUMENTSRESPONSEEND: {
            onQueryInstrumentsEnd();
            break;
        }
        case POSITIONSRESPONSEEND: {
            onQueryPositionsEnd();
            break;
        }
        case INSTRUMENTSTATUSRES: {
            // 处理合约状态信息
            onRtnInstrumentStatus(*static_cast<InstrumentStatusRes *>(rpt));
            break;
        }
        case EXCHANGETIMEOFFSETRES: {
            // 处理交易所与本地时间差 
            onRtnExchangeTimeOffset(*static_cast<ExchangeTimeOffsetRes*>(rpt));
            break;
        }
        default:
            break;
        }
        conn.Pop();
    }

    // called by tcp thread
    void OnDisconnected(const char* reason, int sys_errno) {
        cout << "Client disconnected reason: " << reason << " syserrno: " << strerror(sys_errno) << endl;
        ClientService::getInstance().Mayday(ServerCondition::TRADE_DISCONNECT);
    }

    bool queryInstrumentsStatus();

private:
    TcpShmService(const std::string& ptcp_dir, const std::string& name);
    virtual ~TcpShmService();

    log4cplus::Logger _logger;
    Connection& conn;
    thread* poll_shm_thr;
    thread* poll_tcp_thr;
    bool do_cpupin = true;

    ///接口状态标志
    bool _isTradeConnected = false;

    PlatformId _platformId = PLATFORM_UNINITIALIZED;

    // 异步查询存储变量
    std::vector<Instrument> _queryInstrumentsVector;
    std::map<std::string,  PositionInfo> _queryPositionsMap;
    std::mutex _syncQueryMutex;
    std::condition_variable _queryConditionVariable;
    bool _queryFinishFlag;
    std::regex _underlyingAssetRegex{"([a-zA-Z]*)([0-9]*)"};

	int _orderIdGeneratorStarter;

    // 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};

