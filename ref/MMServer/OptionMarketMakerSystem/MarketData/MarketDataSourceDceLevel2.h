#pragma once

#include <optional>
#include "../ommglobals.h"

#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

#include "IMarketdataSource.h"
#include "DFITCL2Api.h"

class MarketDataSourceDceLevel2 : public IMarketdataSource, public DFITC_L2::DFITCL2Spi
{
private:
	DFITC_L2::DFITCL2Api *_pDCELevel2API;
    bool _isLevel2LoggedIN;
    bool _isLevel2Connected;
    optional<unsigned int> _bdSequenceNo;

    log4cplus::Logger _logger;
	log4cplus::Logger _marketDataLogger;

private:
	void initLevel2();
	void releaseLevel2();

public:
    MarketDataSourceDceLevel2();
    virtual ~MarketDataSourceDceLevel2() = default;

	int startHQ(const MarketDataConfig& config) override;
	int stopHQ() override;
	int subsMarketData(char *ppInstrumentID[], int nCount) override;
	int unsubsMarketData(char *ppInstrumentID[], int nCount) override;
	int subsRequestForQuote(char *ppInstrumentID[], int nCount);
	int unsubsRequestForQuote(char *ppInstrumentID[], int nCount);

//以下是大商所Level2行情的接口实现
public:
/**
    * 连接成功响应:当用户连接成功后，此方法会被调用。
    */
    void OnConnected() override;

    /**
    * 连接断开响应:当api与level 2 server失去连接时此方法会被调用。api会自动重新连接，客户端可不做处理
    * /@param nReason 错误原因
    *        1 心跳超时
    *        2 网络断开
    *        3 收到错误报文
    *        4 多播行情模式下，销毁实例时通知客户
    *        5 发送报文过长
    *        6 内部错误
    */
    void OnDisconnected(int pReason) override;

    /**
    * 登录请求响应:当用户发出登录请求后，level 2 server返回响应时此方法会被调用，通知用户登录是否成功。
    * @param pErrorField:用户登录返回信息。
    */
    void OnRspUserLogin(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 登出请求响应:当用户发出登出请求后，level 2 server返回响应时此方法会被调用，通知用户登出是否成功。
    * @param pErrorField:用户登出返回信息。
    */
    void OnRspUserLogout(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 订阅请求响应:当用户发出订阅请求后，level 2 server返回响应时此方法会被调用，通知用户订阅是否成功。
    * @param pErrorField:用户订阅返回信息。
    */
    void OnRspSubscribeMarketData(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 取消订阅请求响应:当用户发出取消订阅请求后，level 2 server返回响应时此方法会被调用，通知用户取消订阅是否成功。
    * @param pErrorField:取消订阅返回信息。
    */
    void OnRspUnSubscribeMarketData(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 全部订阅请求响应:当用户发出全部订阅请求后，level 2 server返回响应时此方法会被调用，通知用户全部订阅是否成功。
    * @param pErrorField:用户全部订阅返回信息。
    */
//    void OnRspSubscribeAll(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 取消全部订阅请求响应:当用户发出取消全部订阅请求后，level 2 server返回响应时此方法会被调用，通知用户取消全部订阅是否成功。
    * @param pErrorField:取消全部订阅返回信息。
    */
//    void OnRspUnSubscribeAll(struct DFITC_L2::ErrorRtnField * pErrorField) override;

    /**
    * 修改密码请求响应:当用户发出修改密码请求后，level 2 server返回响应时此方法会被调用，通知用户修改密码是否成功。
    * @param pErrorField:修改密码返回信息。
    */
//    virtual void OnRspModifyPassword(struct ErrorRtnField * pErrorField) { }

    /**
    * 最优与五档深度行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:指向最优与五档深度行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:最优与五档深度行情序列号。
    */
    void OnBestAndDeep(struct DFITC_L2::MDBestAndDeep * const pQuote , UINT4 SequenceNo) override;

    /**
    * 套利行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:套利行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:套利行情序列号。
    */
//    virtual void OnArbi(struct MDBestAndDeep * const pQuote, UINT4 SequenceNo) { }

    /**
    * 最优价位上十笔委托行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:最优价位上十笔委托行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:最优价位上十笔委托行情序列号。
    */
//    virtual void OnTenEntrust(struct MDTenEntrust * const pQuote, UINT4 SequenceNo) { }

    /**
    * 实时结算价行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:实时结算价行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:实时结算价行情序列号。
    */
//    virtual void OnRealtime(struct MDRealTimePrice * const pQuote, UINT4 SequenceNo) { }

    /**
    * 加权平均及委托行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:加权平均及委托行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:加权平均及委托行情序列号。
    */
//    virtual void OnOrderStatistic(struct MDOrderStatistic * const pQuote, UINT4 SequenceNo) { }

    /**
    * 分价位成交行情消息应答:如果订阅行情成功且有行情返回时，该方法会被调用。
    * @param pQuote:分价位成交行情信息结构的指针，结构体中包含具体的行情信息。
    * @param SequenceNo:分价位成交行情序列号。
    */
//    virtual void OnMarchPrice(struct MDMarchPriceQty * const pQuote, UINT4 SequenceNo) { }

    /**
    * 心跳丢失消息应答:如果与level 2 server心跳丢失或网络出现问题，该方法会被调用。
    */
    void OnHeartBeatLost() override;
};