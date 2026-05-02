#pragma once

#include <string>
#include <array>
#include "../datatypes.h"

constexpr int SourceMarketDataLevel = 5;

struct SourceMarketDataDef
{
	std::string instrumentId;
	std::array<double, SourceMarketDataLevel> bidprices{};
	std::array<double, SourceMarketDataLevel> askprices{};

	std::array<int, SourceMarketDataLevel> bidvolumes{};
	std::array<int, SourceMarketDataLevel> askvolumes{};

	double lowerLimit = NAN;
	double upperLimit = NAN;
	int tradedVolume = 0;
	double turnover = NAN;
	double lastprice = NAN;
	double preclosePrice = NAN;
	double presettlePrice = NAN;

	InstrumentTradingStatus tradingStatus = InstrumentTradingStatus::Unknown;
	int lastupdateTime = 0;
    uint64_t localTime = 0; // 接收到数据的本地时间戳(ns)
};

struct SourceMarketDataDefMD
{
    char instrumentId[32]={};
    double bidprices0=NAN;
    double bidprices1=NAN;
    double bidprices2=NAN;
    double bidprices3=NAN;
    double bidprices4=NAN;
    double askprices0=NAN;
    double askprices1=NAN;
    double askprices2=NAN;
    double askprices3=NAN;
    double askprices4=NAN;

    int bidvolumes0=0;
    int bidvolumes1=0;
    int bidvolumes2=0;
    int bidvolumes3=0;
    int bidvolumes4=0;
    int askvolumes0=0;
    int askvolumes1=0;
    int askvolumes2=0;
    int askvolumes3=0;
    int askvolumes4=0;

    double lowerLimit = NAN;
    double upperLimit = NAN;
    int tradedVolume = 0;
    double turnover_ = NAN;
    double lastprice = NAN;
    double preclosePrice = NAN;
    double presettlePrice = NAN;

    char tradingStatus = 9;
    int lastupdateTime = 0;
    uint64_t localTime = 0; // 接收到数据的本地时间戳(ns)

    // 订单委托数.比如下了两笔委托,每笔10张,volume=20,count=2.
    int bid_order_count1_ = 0;
    int bid_order_count2_ = 0;
    int bid_order_count3_ = 0;
    int bid_order_count4_ = 0;
    int bid_order_count5_ = 0;
    int ask_order_count1_ = 0;
    int ask_order_count2_ = 0;
    int ask_order_count3_ = 0;
    int ask_order_count4_ = 0;
    int ask_order_count5_ = 0;
    // 郑商所新二挡行情收到原始数据包的时间
    uint64_t recv_nanotime_ = 0;
    // 数据源标识
    int source_ = 0;
    // 总买量
    int vol_bid_lot_ = 0;
    // 买均价
    double bid_avg_price_ = 0;
    // 总卖量
    int vol_ask_lot_ = 0;
    // 卖均价
    double ask_avg_price_ = 0;
    // 市场总持仓
    int total_pos_ = 0;

    void set_update_time(int value) {
        lastupdateTime = value;
    }

    int update_time() {
        return lastupdateTime;
    }

    void set_instrument_id(const std::string& value) {
        memcpy(instrumentId, value.c_str(), value.size());
    }

    void set_instrument_id(std::string&& value) {
        memcpy(instrumentId, value.c_str(), value.size());
    }

    void set_instrument_id(const char* value) {
        if (value == nullptr) {
            return;
        }
        std::string str(value);
        memcpy(instrumentId, str.c_str(), str.size());
    }

    void set_instrument_id(const char* value, size_t size) {
        if (value == nullptr) {
            return;
        }
        std::string str(value);
        memcpy(instrumentId, str.c_str(), size);
    }

    std::string instrument_id() {
        return std::string(instrumentId);
    }

    void set_last_price(double value) {
        lastprice = value;
    }

    double last_price() { return lastprice; }

    void set_volume(int value) {
        tradedVolume = value;
    }

    int volume() { return tradedVolume; }

    void set_turnover(double value) {
        turnover_ = value;
    }

    double turnover() { return turnover_; }

    // ** 1
    void set_bid_price1(double value) {
        bidprices0 = value;
    }

    double bid_price1() { return bidprices0; }

    void set_bid_volume1(int value) {
        bidvolumes0 = value;
    }

    int bid_volume1() { return bidvolumes0; }

    void set_ask_price1(double value) {
        askprices0 = value;
    }

    double ask_price1() { return askprices0; }

    void set_ask_volume1(int value) {
        askvolumes0 = value;
    }

    int ask_volume1() { return askvolumes0; }

    // ** 2
    void set_bid_price2(double value) {
        bidprices1 = value;
    }
    double bid_price2() { return bidprices1; }

    void set_bid_volume2(int value) {
        bidvolumes1 = value;
    }
    int bid_volume2() { return bidvolumes1; }

    void set_ask_price2(double value) {
        askprices1 = value;
    }
    double ask_price2() { return askprices1; }

    void set_ask_volume2(int value) {
        askvolumes1 = value;
    }
    int ask_volume2() { return askvolumes1; }

    // ** 3
    void set_bid_price3(double value) {
        bidprices2 = value;
    }
    double bid_price3() { return bidprices2; }

    void set_bid_volume3(int value) {
        bidvolumes2 = value;
    }
    int bid_volume3() { return bidvolumes2; }

    void set_ask_price3(double value) {
        askprices2 = value;
    }
    double ask_price3() { return askprices2; }

    void set_ask_volume3(int value) {
        askvolumes2 = value;
    }
    int ask_volume3() { return askvolumes2; }

    // ** 4
    void set_bid_price4(double value) {
        bidprices3 = value;
    }
    double bid_price4() { return bidprices3; }

    void set_bid_volume4(int value) {
        bidvolumes3 = value;
    }
    int bid_volume4() { return bidvolumes3; }

    void set_ask_price4(double value) {
        askprices3 = value;
    }
    double ask_price4() { return askprices3; }

    void set_ask_volume4(int value) {
        askvolumes3 = value;
    }
    int ask_volume4() { return askvolumes3; }

    // ** 5
    void set_bid_price5(double value) {
        bidprices4 = value;
    }
    double bid_price5() { return bidprices4; }

    void set_bid_volume5(int value) {
        bidvolumes4 = value;
    }
    int bid_volume5() { return bidvolumes4; }

    void set_ask_price5(double value) {
        askprices4 = value;
    }
    double ask_price5() { return askprices4; }

    void set_ask_volume5(int value) {
        askvolumes4 = value;
    }
    int ask_volume5() { return askvolumes4; }

    void set_upper_limit_price(double value) {
        upperLimit = value;
    }
    double upper_limit_price() { return upperLimit; }

    void set_lower_limit_price(double value) {
        lowerLimit = value;
    }
    double lower_limit_price() { return lowerLimit; }

    void set_preclose_price(double value) {
        preclosePrice = value;
    }
    double preclose_price() { return preclosePrice; }

    void set_presettle_price(double value) {
        presettlePrice = value;
    }
    double presettle_price() { return presettlePrice; }

    void set_local_nanotime(uint64_t value) {
        localTime = value;
    }
    uint64_t local_nanotime() { return localTime; }

    // 订单委托数.比如下了两笔委托,每笔10张,volume=20,count=2.
    void set_bid_order_count1(int value) {
        bid_order_count1_ = value;
    }
    int bid_order_count1() { return bid_order_count1_; }

    void set_bid_order_count2(int value) {
        bid_order_count2_ = value;
    }
    int bid_order_count2() { return bid_order_count2_; }

    void set_bid_order_count3(int value) {
        bid_order_count3_ = value;
    }
    int bid_order_count3() { return bid_order_count3_; }

    void set_bid_order_count4(int value) {
        bid_order_count4_ = value;
    }
    int bid_order_count4() { return bid_order_count4_; }

    void set_bid_order_count5(int value) {
        bid_order_count5_ = value;
    }
    int bid_order_count5() { return bid_order_count5_; }

    void set_ask_order_count1(int value) {
        ask_order_count1_ = value;
    }
    int ask_order_count1() { return ask_order_count1_; }

    void set_ask_order_count2(int value) {
        ask_order_count2_ = value;
    }
    int ask_order_count2() { return ask_order_count2_; }

    void set_ask_order_count3(int value) {
        ask_order_count3_ = value;
    }
    int ask_order_count3() { return ask_order_count3_; }

    void set_ask_order_count4(int value) {
        ask_order_count4_ = value;
    }
    int ask_order_count4() { return ask_order_count4_; }

    void set_ask_order_count5(int value) {
        ask_order_count5_ = value;
    }
    int ask_order_count5() { return ask_order_count5_; }

    void set_recv_nanotime(uint64_t value) {
        recv_nanotime_ = value;
    }
    uint64_t recv_nanotime() { return recv_nanotime_; }

    void set_source(int value) {
        source_ = value;
    }
    int source() { return source_; }

    void set_vol_bid_lot(int value) {
        vol_bid_lot_ = value;
    }
    int vol_bid_lot() { return vol_bid_lot_; }

    void set_bid_avg_price(double value) {
        bid_avg_price_ = value;
    }
    double bid_avg_price() { return bid_avg_price_; }

    void set_vol_ask_lot(int value) {
        vol_ask_lot_ = value;
    }
    int vol_ask_lot() { return vol_ask_lot_; }

    void set_ask_avg_price(double value) {
        ask_avg_price_ = value;
    }
    double ask_avg_price() { return ask_avg_price_; }

    void set_total_pos(int value) {
        total_pos_ = value;
    }
    int total_pos() { return total_pos_; }
};

class IMarketdataSourceListener
{
public:
	virtual void onRtnMarketData(const SourceMarketDataDef& nMktdata) = 0;
	virtual void onRtnMarketData(const SourceMarketDataDefMD& nMktdata) = 0;
	virtual void onRtnForQuoteData(const QuoteRequest& nRfqdata) = 0;
};
