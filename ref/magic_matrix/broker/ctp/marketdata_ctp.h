//
// Created by Mingfan Luo on 2020-02-03.
//

#ifndef MAGIC_MATIX_MARKETDATA_CTP_H
#define MAGIC_MATIX_MARKETDATA_CTP_H

#include "ThostFtdcMdApi.h"
#include "marketdata.h"
#include "mm_log.h"

#include <mutex>
#include <thread>
#include <tbb/concurrent_hash_map.h>

using namespace magic_matrix::common;

namespace magic_matrix
{
    namespace md
    {
        namespace broker
        {
			typedef tbb::concurrent_hash_map<char *, CThostFtdcForQuoteRspField*, BKDR_Hash_Compare> FQSMap;

            class MarketDataCTP : public CThostFtdcMdSpi, public MarketData
            {
            public:
                MarketDataCTP(const std::string md_source, const int md_id);

                virtual ~MarketDataCTP()
                {};

                bool subscribe(const std::vector<common::Instrument> &instruments) override;

                bool unsubscribe(const std::vector<common::Instrument> &instruments) override;

                bool subscribe(const std::vector<std::string> &instrument_ids)override;

                bool unsubscribe(const std::vector<std::string> &instrument_ids)override;

				bool init(const Json::Value& ctp_node) override;

                bool login();

                bool logout() override;

                int join() override;

				bool connect()override;

				CThostFtdcForQuoteRspField* get_FQS(char *key)
				{
					FQSMap::accessor wa;
					bool res = m_FQS_map.find(wa, key);
					if (res)
						return wa->second;
					return nullptr;
				}

                ///当客户端与交易后台建立起通信连接时（还未登录前），该方法被调用。
                virtual void OnFrontConnected();

                ///当客户端与交易后台通信连接断开时，该方法被调用。当发生这个情况后，API会自动重新连接，客户端可不做处理。
                ///@param nReason 错误原因
                ///        0x1001 网络读失败
                ///        0x1002 网络写失败
                ///        0x2001 接收心跳超时
                ///        0x2002 发送心跳失败
                ///        0x2003 收到错误报文
                virtual void OnFrontDisconnected(int nReason);

                ///登录请求响应
                virtual void
                OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

                ///登出请求响应
                virtual void OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

                ///订阅行情应答
                virtual void
                OnRspSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID,
                                   bool bIsLast);

				virtual void
				OnRspSubForQuoteRsp(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID,
					bool bIsLast)override;


                ///取消订阅行情应答
                virtual void
                OnRspUnSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID,
                                     bool bIsLast);

                ///深度行情通知
                virtual void OnRtnDepthMarketData(CThostFtdcDepthMarketDataField *pDepthMarketData);
				//上期所做市商询价回调
				virtual void OnRtnForQuoteRsp(CThostFtdcForQuoteRspField *pForQuoteRsp);

            protected:

                void on_start() override;

            private:
				std::string m_url;
				std::string m_broker_id;
				std::string m_account_id;
				std::string m_password;
				bool m_is_rcv_FQS;
				FQSMap m_FQS_map;

                int request_id_;
                CThostFtdcMdApi *api_;
				std::mutex mtx;
                std::shared_ptr<spdlog::logger> logger_;
            };
        }
    }
}
#endif //MAGIC_MATIX_MARKETDATA_CTP_H
