#pragma once

#include "ommglobals.h"
#include "datatypes.h"
#include <vector>
#include <chrono>
#include <cstring>

struct GatewayCreateOrderRequest
{
    Instrument* pInstrument = nullptr;
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    PriceType price = NAN;
    VolumeType volume = 0;
    OrderType orderType;
    MatchCondition matchCondition;
    LongShort longShort;
    OpenClose openClose;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCreateOrderRequest &req_)
    {
        os << "GatewayCreateOrderReq={"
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

inline void fill(GatewayCreateOrderRequest& req_, Order const& order_)
{
    req_.pInstrument = order_.pInstrument;
    req_.internalId = order_.internalId;
    req_.volume = order_.volumeOriginalTotal;
    req_.price = order_.price;
    req_.longShort = order_.longShort;
    req_.openClose = order_.openClose;
    req_.orderType = order_.orderType;
    req_.matchCondition = order_.matchCondition;
}

struct GatewayCreateOrderResponse
{
    RejectReason rejectReason = RejectReason::GatewaySuccess;
    char errorMessage[CHAR_MEDIAN_SIZE] = {0};
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    uint64_t timeFeed = 0;
    // 权益新增代码
    uint64_t userFieldInt = -1;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCreateOrderResponse &rsp_)
    {
        os << "GatewayCreateOrderRsp={"
            << "InternalId" << "=" << rsp_.internalId << "|"
            << "rejectReason" << "=" << static_cast<int>(rsp_.rejectReason) << "|"
            << "errorMessage" << "=" << rsp_.errorMessage << "|"
            << "userFieldInt" << "=" << rsp_.userFieldInt
            << "}";
        return os;
    }
};

struct GatewayCancelOrderRequest
{
    Instrument* pInstrument = nullptr;
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    uint64_t userFieldInt = -1;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCancelOrderRequest &req_)
    {
        os << "GatewayCancelOrderReq={"
            << "instrumentId" << "=" << req_.pInstrument->instrumentId << "|"
            << "InternalId" << "=" << req_.internalId << "|"
            << "userFieldInt" << "=" << req_.userFieldInt
            << "}";
        return os;
    }
};

struct GatewayCancelOrderResponse
{
    RejectReason rejectReason = RejectReason::GatewaySuccess;
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    char errorMessage[CHAR_MEDIAN_SIZE] = {0};
    //std::chrono::steady_clock::time_point timestamp;
    uint64_t timeFeed = 0;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCancelOrderResponse &rsp_)
    {
        os << "GatewayCancelOrderRsp={"
            << "internalId" << "=" << rsp_.internalId << "|"
            << "rejectReason" << "=" << static_cast<int>(rsp_.rejectReason) << "|"
            << "errorMessage" << "=" << rsp_.errorMessage
            << "}";
        return os;
    }
};

struct GatewayCreateQuoteRequest
{
    struct Side
    {
        InternalOrderIdType internalId = UNINITIALIZED_INT;
        PriceType price = NAN;
        VolumeType volume = 0;
        OpenClose openClose;
        template<typename OStream>
            friend OStream &operator<<(OStream &os, const Side &req_)
            {
                os << "[internalId" << "=" << req_.internalId << "|"
                    << "price" << "=" << req_.price << "|"
                    << "volume" << "=" << req_.volume << "|"
                    << "openClose" << "=" << req_.openClose
                    << "]";
                return os;
            }
    };
    Instrument* pInstrument = nullptr;
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    Side bidSide;
    Side askSide;
    char rfqId[32]{};

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCreateQuoteRequest &req_)
    {
        os << "GatewayCreateQuoteReq={"
            << "instrumentId" << "=" << req_.pInstrument->instrumentId << "|"
            << "InternalId" << "=" << req_.internalId << "|"
            << "bidSide" << "=" << req_.bidSide << "|"
            << "askSide" << "=" << req_.askSide << "|"
            << "rfqId" << "=" << req_.rfqId
            << "}";
        return os;
    }
};

inline void fill(GatewayCreateQuoteRequest& req_, Quote const& quote_)
{
    req_.pInstrument = quote_.pInstrument;
    req_.internalId = quote_.internalId;
    req_.bidSide.internalId = quote_.bidSide.internalId;
    req_.askSide.internalId = quote_.askSide.internalId;
    req_.bidSide.price = quote_.bidSide.price;
    req_.askSide.price = quote_.askSide.price;
    req_.bidSide.volume = quote_.bidSide.volumeOriginalTotal;
    req_.askSide.volume = quote_.askSide.volumeOriginalTotal;
    req_.bidSide.openClose = quote_.bidSide.openClose;
    req_.askSide.openClose = quote_.askSide.openClose;
    // 询价请求id
    STRNCPY(req_.rfqId, quote_.quoteRequestId, sizeof(req_.rfqId));
}

struct GatewayCreateQuoteResponse
{
    RejectReason rejectReason = RejectReason::GatewaySuccess;
    char errorMessage[CHAR_MEDIAN_SIZE] = {0};
    //char seatNo[8]{};
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    //std::chrono::steady_clock::time_point timestamp;
    uint64_t timeFeed = 0;
    // 权益新增
    uint64_t userFieldInt = -1;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCreateQuoteResponse &rsp_)
    {
        os << "GatewayCreateQuoteRsp={"
            << "InternalId" << "=" << rsp_.internalId << "|"
            << "rejectReason" << "=" << static_cast<int>(rsp_.rejectReason) << "|"
            << "errorMessage" << "=" << rsp_.errorMessage << "|"
            << "userFieldInt" << "=" << rsp_.userFieldInt
            << "}";
        return os;
    }
};

struct GatewayCancelQuoteRequest
{
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    Instrument* pInstrument = nullptr;
    QuoteSideType side = QuoteSideType::Both;
    uint64_t userFieldInt = -1;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCancelQuoteRequest &req_)
    {
        os << "GatewayCancelQuoteReq["
            << "instrumentId" << '=' << req_.pInstrument->instrumentId << '|'
            << "InternalId" << '=' << req_.internalId << '|'
            << "side" << '=' << static_cast<int>(req_.side) << '|'
            << "userFieldInt" << '=' << req_.userFieldInt
            << "]";
        return os;
    }
};

struct GatewayCancelQuoteResponse
{
    InternalOrderIdType internalId = UNINITIALIZED_INT;
    InstrumentIdType instrumentId{};
    QuoteSideType side = QuoteSideType::Both;

    RejectReason rejectReason = RejectReason::GatewaySuccess;
    char errorMessage[CHAR_MEDIAN_SIZE]  = {0};
    TradingError errId = TradingError::NONE;
    uint64_t timeFeed = 0;

    template<typename OStream>
    friend OStream &operator<<(OStream &os, const GatewayCancelQuoteResponse &rsp_)
    {
        os << "GatewayCancelQuoteRsp["
            << "instrumentId" << '=' << rsp_.instrumentId << '|'
            << "InternalId" << '=' << rsp_.internalId << '|'
            << "side" << '=' << static_cast<int>(rsp_.side) << '|'
            << "rejectReason" << '=' << static_cast<int>(rsp_.rejectReason) << '|'
            << "errorMessage" << '=' << rsp_.errorMessage
            << "]";
        return os;
    }
};

struct InfluxdbGatewayCreateOrderResponse : public GatewayCreateOrderResponse
{
    InfluxdbGatewayCreateOrderResponse() {}
    char influxdb_note[CHAR_MEDIAN_SIZE] = { 0 }; // 记录入库备注信息
    uint64_t influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
};

struct InfluxdbGatewayCancelOrderResponse : public GatewayCancelOrderResponse
{
    InfluxdbGatewayCancelOrderResponse() {}
    char influxdb_note[CHAR_MEDIAN_SIZE] = { 0 }; // 记录入库备注信息
    uint64_t influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
};

struct InfluxdbGatewayCreateQuoteResponse : public GatewayCreateQuoteResponse 
{
    InfluxdbGatewayCreateQuoteResponse() {}
    char influxdb_note[CHAR_MEDIAN_SIZE] = { 0 }; // 记录入库备注信息
    uint64_t influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
};

struct InfluxdbGatewayCancelQuoteResponse : public GatewayCancelQuoteResponse
{
    InfluxdbGatewayCancelQuoteResponse() {}
    char influxdb_note[CHAR_MEDIAN_SIZE] = { 0 }; // 记录入库备注信息
    uint64_t influxdb_time = 0; // 记录入库下发时间
    char        fileName[CHAR_MEDIAN_SIZE];   // 记录调用持久化的文件名
    uint32_t    lineNum = 0;    // 记录调用持久化的行数
};

class IPlatformService
{
public:
	// 此函数不抛异常，异常由ReturnType返回
    virtual void pushMessage(GatewayCreateOrderRequest const& req) = 0;
    virtual void pushMessage(GatewayCreateQuoteRequest const& req) = 0;

    virtual void pushMessage(GatewayCancelOrderRequest const& req) = 0;
    virtual void pushMessage(GatewayCancelQuoteRequest const& req) = 0;
	virtual ReturnType pushMessage(Exec& quote) { return Success; }

	// 此函数允许异常，异常由调用者处理
	// 从当前柜台服务查询所有合约最新信息，然后通过InstrumentFilteringCondition过滤后返回结果
	virtual std::vector<Instrument> queryInstruments() = 0;

	// 此函数不抛异常，异常由PlatformId返回
	virtual PlatformId getPlatformId() = 0;

	// 此函数允许异常，异常由调用者处理
	virtual bool canHandle(Instrument const& instrument_) = 0;

	// 此函数允许异常，异常由调用者（main函数）处理
	virtual void start() = 0;
	virtual void stop() = 0;
	virtual bool initialize() { return false; }

    virtual int getExchangeInstrumentIndex(std::string instrumentId)
    {
        return -1;
    }

    virtual InstrumentTradingStatus getTradingStatus(const Instrument& instrument, ExchangeId exchangeId = EXCHANGE_UNINITIALIZED)
    {
        return InstrumentTradingStatus::Unknown;
    }

	// 此函数不抛异常
	virtual bool isLive() = 0;

	// 标记是否使用tcpshm连接下游
	bool _isTcpshm = false;

	// 请求合约状态信息
	virtual bool queryInstrumentsStatus() {
		return false;
	}

	struct OrderQuoteNum
	{
		int orderNum = 0;
		int quoteNum = 0;
	};
	virtual OrderQuoteNum getOutOfControlOrdersNum() { return OrderQuoteNum(); }
	virtual void deleteOutOfControlOrders() {}
    virtual void queryAccountInformation() {};
    virtual const std::map<std::string, int>& getTotalCancelCount()
    {
        return std::map<std::string, int>();
    }
protected:
    bool setMapping(InternalOrderIdType const& internalId, const char* orderId)
    {
        if (NULL != orderId)
        {
            _orderIdToInternalIdMap[orderId] = internalId;
            _internalIdToOrderIdMap[internalId] = orderId;
            return true;
        }
        return false;
    }
    InternalOrderIdType getInternalId(const char* orderId)
    {
        if (NULL != orderId)
        {
            auto iter = _orderIdToInternalIdMap.find(orderId);
            if (iter != _orderIdToInternalIdMap.end())
            {
                return iter->second;
            }
            else
            {
                return UNINITIALIZED_INT;
            }
        }
        return UNINITIALIZED_INT;
    }
    std::string getOrderId(InternalOrderIdType const& internalId)
    {
        auto iter = _internalIdToOrderIdMap.find(internalId);
        if (iter != _internalIdToOrderIdMap.end())
        {
            return iter->second;
        }
        else
        {
            return std::string("");
        }
    }
private:
    std::unordered_map<std::string, InternalOrderIdType> _orderIdToInternalIdMap;
    std::unordered_map<InternalOrderIdType, std::string> _internalIdToOrderIdMap;
};
