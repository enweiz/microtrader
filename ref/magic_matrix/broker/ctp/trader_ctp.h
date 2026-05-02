//
// Created by Mingfan Luo 2020-02-03.
//

#ifndef MAGIC_MATRIX_TRADER_CTP_H
#define MAGIC_MATRIX_TRADER_CTP_H

#include "trader.h"
#include "ThostFtdcTraderApi.h"

#include "SQLite/database_factory.h"
#include "SQLite/abstract_database.h"
#include "memory_allocator.h"

using namespace magic_matrix::common;
using namespace magic_matrix::db;

namespace magic_matrix
{
    namespace td
    {
        namespace broker
        {
         
            class TraderCTP : public CThostFtdcTraderSpi, public Trader
            {
            public:
                TraderCTP(const std::string td_name, const int td_id);

                ~TraderCTP() {};

				bool init(const Json::Value& td_node)override;

				bool connect()override;

                bool insert_order(const common::event &event) override;

                bool cancel_order(const common::event &event) override;

				bool insert_mm_quote(const common::event &event) override;

				bool cancel_mm_quote(const common::event &event) override;

                bool req_position() override;

                bool logout() override;

                int join() override;

                bool req_account() override;

                bool req_position_detail();

				bool req_qry_instrument(std::string instru_db_file) override;

                void OnFrontConnected()override;

                void OnFrontDisconnected(int nReason)override;

                void OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField, 
					CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)override;

                void OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, 
					int nRequestID, bool bIsLast)override;

                void OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, 
					int nRequestID, bool bIsLast)override;

                void OnRspOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo, 
					int nRequestID, bool bIsLast)override;

                void OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction, 
					CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)override;

				void OnErrRtnQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo)override;

				void OnErrRtnQuoteAction(CThostFtdcQuoteActionField *pQuoteAction, CThostFtdcRspInfoField *pRspInfo)override;

                void OnRtnOrder(CThostFtdcOrderField *pOrder)override;

                void OnRtnTrade(CThostFtdcTradeField *pTrade)override;

				void OnRtnQuote(CThostFtdcQuoteField *pQuote)override;

                void OnRspQryInvestorPosition(CThostFtdcInvestorPositionField *pInvestorPosition, 
					CThostFtdcRspInfoField *pRspInfo, int nRequestID,bool bIsLast)override;

                void OnRspQryInvestorPositionDetail(CThostFtdcInvestorPositionDetailField *pInvestorPositionDetail,
					CThostFtdcRspInfoField *pRspInfo,int nRequestID, bool bIsLast)override;

                void OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount, CThostFtdcRspInfoField *pRspInfo, int nRequestID,
                                                    bool bIsLast)override;

                void OnRspQryInstrument(CThostFtdcInstrumentField *pInstrument, CThostFtdcRspInfoField *pRspInfo, 
					int nRequestID, bool bIsLast)override;

                void OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, 
					CThostFtdcRspInfoField *pRspInfo,int nRequestID, bool bIsLast)override;

				///����¼��������Ӧ
				void OnRspQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo, 
					int nRequestID, bool bIsLast)override;

				bool is_req_all_instrument = false;

            protected:

                void on_start() override;
				inline void from_ctp_order_status(const TThostFtdcOrderStatusType &order_status,
					const TThostFtdcOrderSubmitStatusType &submit_status,  OrderStatus &des,  OrderStatus &pre);
				inline void from_ctp_mm_quote_status(const TThostFtdcOrderStatusType &order_status,
					const TThostFtdcOrderSubmitStatusType &submit_status,  OrderStatus &des,  OrderStatus &pre);

            private:

                int session_id_;
                int front_id_;
                long long order_ref_;
                int request_id_;

				std::string broker_id_;
				std::string account_id_;
				std::string password_;
				std::string td_url_;
				std::string app_id_;
				std::string auth_code_;
                std::string client_id_;

                CThostFtdcTraderApi *api_;
                std::string trading_day_;
				std::string m_instru_db_file;
				abstract_database* m_sqlite_db;

                //RBwriter<event> td_writer_;
                //RBwriter<event> position_writer_;

                PositionAllocator position_allocator;
                TraderAllocator trader_allocator;
                OrderAllocator order_allocator;
                LoginInfo loginInfo_;
                std::shared_ptr<spdlog::logger> logger_;
            

                bool login();
                bool req_settlement_confirm();
                bool req_auth();

				void OnRspQryInstrument_Future(CThostFtdcInstrumentField *instr);
				void OnRspQryInstrument_Option(CThostFtdcInstrumentField *instr);

                template<class  T>
                void order_event(T* t,MsgType::type type)
                {
                    event e;
                    e.etype = type;
                    e.gen_time = mm_time::now_in_nano();
                    e.ptr = (void*)t;
                    td_writer_.writer->push(e,true);
                }

                void order_event(thread_type source,MsgType::type type)
                {
                    event e;
                    e.source = source;
                    e.etype = type;
                    e.gen_time = mm_time::now_in_nano();
                    e.ptr = nullptr;
                    td_writer_.writer->push(e,true);
                }

                Order* get_order(uint64_t oid,char way)
                {
                    Order* order = nullptr;
                    auto qid = (oid & oms::MM_QUOTE_ID_MASK) >> 30;
                    if (qid != 0)
                    {
                        //双边报价的订单
                        auto mm_order = get_mm_quote_by_id(oid);
                        if (mm_order)
                        {
                            order = way == '0' ? mm_order->bid : mm_order->ask;
                        }  
                    }
                    else
                    {
                        order = get_order_by_id(oid);
                    }
                    return order;
                }

            };
        }
    }
}
#endif //MAGIC_MATRIX_TRADER_CTP_H
