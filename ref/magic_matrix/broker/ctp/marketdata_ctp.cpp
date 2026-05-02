//
// Created by Mingfan Luo 2020-02-03.
//
#include "marketdata_ctp.h"
#include "mm_log.h"
#include "ctp.h"
#include "csv.h"
#include "writer.h"

#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>    
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string.hpp>

#define CSV_TICK_TIME_FORMAT "%Y-%m-%d %H:%M:%S.%N"

namespace magic_matrix
{
    namespace md
    {
        namespace broker
        {
			using namespace magic_matrix::common;

            MarketDataCTP::MarketDataCTP(const std::string md_source_name, const int md_id) :
				MarketData(md_source_name,md_id,MDSourceType::CTP), request_id_(0), api_(nullptr), m_is_rcv_FQS(true)
            {
                logger_ = create_logger("ctp_md",category::MD,true);
            }

			bool MarketDataCTP::init(const Json::Value& ctp_node)
			{
				this->m_url        = ctp_node["protocol"].asString()+"://"+ctp_node["url_md"].asString();
				this->m_account_id = ctp_node["account_id"].asString();
				this->m_password   = ctp_node["password"].asString();
				this->m_broker_id  = ctp_node["broker_id"].asString();
				this->m_is_rcv_FQS = ctp_node.get("is_rcv_FQS", false).asBool();

				int ring_len       = ctp_node.get("RBLen",100000).asInt();
				if (ring_len < 100000)
					ring_len = 100000;

                quote_writer = Writer::register_writer(MD,ring_len);
                quote_allocator.allocate(ring_len);

				SPDLOG_LOGGER_INFO(logger_,"(m_url) {} (m_account_id) {} (m_password) {} (m_broker_id) {} ", 
					m_url, m_account_id, m_password, m_broker_id);
				return true;
			}

			bool MarketDataCTP::connect()
			{
				if (api_ == nullptr)
				{
					api_ = CThostFtdcMdApi::CreateFtdcMdApi();
					if (!api_)
					{
						throw std::runtime_error("CTP_MD failed to create api");
					}
					api_->RegisterSpi(this);
				}
				if (get_md_state()==BrokerState::DisConnected)
				{
					SPDLOG_LOGGER_INFO(logger_,"ctp md prepare to connecting to {}", m_url.data());
					api_->RegisterFront((char*)m_url.c_str());
					api_->Init();
				}
				return true;
			}

            void MarketDataCTP::on_start()
            {

            }

            bool MarketDataCTP::login()
            {
                CThostFtdcReqUserLoginField login_field = {};
                strcpy_s(login_field.UserID, m_account_id.c_str());
                strcpy_s(login_field.BrokerID, m_broker_id.c_str());
                strcpy_s(login_field.Password, m_password.c_str());

                int rtn = api_->ReqUserLogin(&login_field, ++request_id_);

                return rtn == 0;

            }

            bool MarketDataCTP::logout()
            {
                CThostFtdcUserLogoutField req = { 0 };
                return api_->ReqUserLogout(&req, request_id_++) == 0;
            }

            int MarketDataCTP::join()
            {
                return api_->Join();
            }

            bool MarketDataCTP::subscribe(const std::vector<common::Instrument> &instruments)
            {
                std::vector<std::string> insts;
                for (const auto &ins : instruments)
                {
                    insts.push_back(ins.instrument_id);
                }
                return subscribe(insts);
            }

            bool MarketDataCTP::unsubscribe(const std::vector<common::Instrument> &instruments)
            {
                std::vector<std::string> insts;
                for (const auto &ins : instruments)
                {
                    insts.push_back(ins.instrument_id);
                }
                return unsubscribe(insts);
            }

            bool MarketDataCTP::subscribe(const std::vector<std::string> &instrument_ids)
            {
                bool res_md{true},res_qr{true};
                if (api_ == nullptr)
                {
                    SPDLOG_ERROR("api is not initialized");
                    return false;
                }

                std::vector<char*> insts;
                insts.reserve(instrument_ids.size());
                for(auto& s: instrument_ids)
                {
                    insts.push_back((char*)&s[0]);
                }  
                std::lock_guard<std::mutex> lock(mtx);
                res_md = api_->SubscribeMarketData(insts.data(), insts.size());

                if(m_is_rcv_FQS)
                {
                    res_qr = api_->SubscribeForQuoteRsp(insts.data(), insts.size());
                }
				
                return res_md&&res_qr;
            }

            bool MarketDataCTP::unsubscribe(const std::vector<std::string> &instrument_ids)
            {
                std::vector<char*> insts;
                insts.reserve(instrument_ids.size());
                for(auto& s: instrument_ids)
                {
                    insts.push_back((char*)&s[0]);
                }
                return api_->UnSubscribeMarketData(insts.data(), insts.size()) == 0;
            }

            void MarketDataCTP::OnFrontConnected()
            {
                SPDLOG_LOGGER_INFO(logger_,"connected");
				this->m_md_state = BrokerState::Connected;
                login();
            }

            void MarketDataCTP::OnFrontDisconnected(int nReason)
            {
				this->m_md_state = BrokerState::DisConnected;
                event e;
                e.source = thread_type::MD;
                e.etype = MsgType::Disconnect;
                e.gen_time = mm_time::now_in_nano();
                e.ptr = nullptr;
                quote_writer.writer->push(e, true);
                SPDLOG_LOGGER_ERROR(logger_,"(nReason)(Info) {}", (nReason));
            }

            void MarketDataCTP::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo,
                                               int nRequestID, bool bIsLast)
            {
                if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
                {
					this->m_md_state = BrokerState::LoggedInFailed;
                    SPDLOG_LOGGER_ERROR(logger_,"(ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
                }
                else
                {					
                    SPDLOG_LOGGER_INFO(logger_,"(BrokerID) {} (UserID) {} (TradingDay) {} ", pRspUserLogin->BrokerID, pRspUserLogin->UserID, pRspUserLogin->TradingDay);

                    event e;
                    e.etype = MsgType::MDLogin;
                    e.gen_time = mm_time::now_in_nano();
                    e.ptr = nullptr;
                    quote_writer.writer->push(e, true);
                    this->m_md_state = BrokerState::Ready;
                }
            }

            void MarketDataCTP::OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo,
                                                int nRequestID, bool bIsLast)
            {
				this->m_md_state = BrokerState::Connected;
			}

			void MarketDataCTP::OnRspSubForQuoteRsp(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
                    SPDLOG_LOGGER_ERROR(logger_, "(error_id) {} (error_msg) {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
				}
                else
                {
                     SPDLOG_LOGGER_WARN(logger_,"subsribeforQuoteRsp instrument_id {} success", pSpecificInstrument->InstrumentID == nullptr ? "" : pSpecificInstrument->InstrumentID);
                }
                
			}

            void MarketDataCTP::OnRspSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument,
                                                   CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
            {
                if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
                {
                    SPDLOG_LOGGER_ERROR(logger_,"(error_id) {} (error_msg) {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
                } else
                {
                    SPDLOG_LOGGER_WARN(logger_,"subsribeMarketdata instrument_id {} success", pSpecificInstrument->InstrumentID == nullptr ? "" : pSpecificInstrument->InstrumentID);
                }
            }

            void MarketDataCTP::OnRspUnSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument,
                                                     CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
            {
                if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
                {
                    SPDLOG_LOGGER_ERROR(logger_,"(error_id) {} (error_msg) {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
                } else
                {
                    SPDLOG_LOGGER_WARN(logger_,"unSubsribeMarketdata instrument_id {} success", pSpecificInstrument->InstrumentID == nullptr ? "" : pSpecificInstrument->InstrumentID);
                }
            }

            void MarketDataCTP::OnRtnDepthMarketData(CThostFtdcDepthMarketDataField *pDepthMarketData)
            {
                if (pDepthMarketData != nullptr)
                {
                    auto now = mm_time::now_in_nano();
                    //auto index = quote_writer.writer->get_next(true);
                    //auto event = quote_writer.writer->get_by_sequence(index);

                    Quote *q = quote_allocator.data();
                    q->recive_time = now;
                    from_ctp(*pDepthMarketData, *q);

                    event e;
                    e.etype = MsgType::Quote;
                    e.gen_time = now;
                    //q->recive_time = event->gen_time;
                    e.ptr = q;
                    quote_writer.writer->push(e,true);
                       
                    //SPDLOG_LOGGER_INFO(logger_," instrument_id:{} last_price is:{} bid {} ask {}",q->instrument_id,q->last_price,q->bid_price[0],q->ask_price[0]);
                }
            }

			void MarketDataCTP::OnRtnForQuoteRsp(CThostFtdcForQuoteRspField *pForQuoteRsp)
			{
				FQSMap::accessor wa;
				bool res = m_FQS_map.find(wa, pForQuoteRsp->InstrumentID);
				if (true == res)
				{
					strcpy_s(wa->second->ForQuoteTime,pForQuoteRsp->ForQuoteTime);
					strcpy_s(wa->second->ForQuoteSysID, pForQuoteRsp->ForQuoteSysID);
				}
				else
				{
					CThostFtdcForQuoteRspField *p = new CThostFtdcForQuoteRspField;
					*p = *pForQuoteRsp;
					m_FQS_map.insert(wa,p->InstrumentID);
					wa->second = p;
				}
			}            
        }
    }
}
