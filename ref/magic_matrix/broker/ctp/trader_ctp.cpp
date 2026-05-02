//
// Created by Mingfan Luo 2020-02-03.
// rewriter by YangLei 2020-02-10
//

#include <chrono>
#include <iostream>
#include <exception>

#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>    
#include <boost/property_tree/ini_parser.hpp>  
#include <boost/lexical_cast.hpp>

#include "trader_ctp.h"
#include "mm_log.h"
#include "ctp.h"
#include "SQLite/instrument_contain.h"
#include "writer.h"
#include "serialize_ctp.h"


namespace magic_matrix
{
	namespace td
	{
		namespace broker
		{
			TraderCTP::TraderCTP(const std::string td_name, const int td_id) :
				Trader(td_name, td_id, TDSourceType::CTP)
			{
				this->m_sqlite_db = nullptr;
				api_ = nullptr;
				request_id_ = 0;
				order_ref_ = 0;
				session_id_ = 0;
				front_id_ = 0;

				logger_ = create_logger("ctp_td", category::TD, false);
			}

			void TraderCTP::on_start()
			{

				if (api_ == nullptr)
				{
				}
			}


			void TraderCTP::from_ctp_order_status(const TThostFtdcOrderStatusType &order_status,
				const TThostFtdcOrderSubmitStatusType &submit_status, OrderStatus &des,  OrderStatus &pre)
			{
				switch (order_status)
				{
				case THOST_FTDC_OST_AllTraded: // 0 全部成交
				{
					des = OrderStatus::Exec;
					break;
				}
				case THOST_FTDC_OST_PartTradedQueueing: // 1 部分成交，订单还在交易所撮合队列中
				{
					if (pre != OrderStatus::WaitCancel)
						des = OrderStatus::PExec_Ack;
					else
						des = pre;
					break;
				}
				case THOST_FTDC_OST_PartTradedNotQueueing: // 2 部分成交，订单不再交易所撮合队列中
				{
					des = OrderStatus::PExec_Cancel;
					break;
				}
				case THOST_FTDC_OST_NoTradeQueueing: // 3 未成交，订单还在交易所撮合队列中
				{
					if (pre != OrderStatus::WaitCancel)
						des = OrderStatus::Ack;
					else
						des = pre;
					break;
				}
				case THOST_FTDC_OST_Canceled: // 5 已经撤单
				{
					des = OrderStatus::Cancel;
					break;
				}
				case THOST_FTDC_OST_Unknown: // 未知
				{
					if (submit_status == THOST_FTDC_OSS_InsertSubmitted)
					{
						des = OrderStatus::WaitAck;
					}
					else if (submit_status == THOST_FTDC_OSS_Accepted)
					{
						des = OrderStatus::Ack;
					}
					else if (submit_status == THOST_FTDC_OSS_InsertRejected)
					{
						des = OrderStatus::Reject;
					}
					break;
				}
				default:
					break;
				
				}
			}

			void TraderCTP::from_ctp_mm_quote_status(const TThostFtdcOrderStatusType &order_status,
				const TThostFtdcOrderSubmitStatusType &submit_status,  OrderStatus &des,  OrderStatus &pre)
			{
				switch (order_status)
				{
				case THOST_FTDC_OST_AllTraded: // 0 全部成交
				{
					des = OrderStatus::Exec;
					break;
				}
				case THOST_FTDC_OST_PartTradedQueueing: // 1 部分成交，订单还在交易所撮合队列中
				{
					if (pre != OrderStatus::WaitCancel)
						des = OrderStatus::PExec_Ack;
					else
						des = pre;
					break;
				}
				case THOST_FTDC_OST_PartTradedNotQueueing: // 2 部分成交，订单不再交易所撮合队列中
				{
					des = OrderStatus::PExec_Cancel;
					break;
				}
				case THOST_FTDC_OST_NoTradeQueueing: // 3 未成交，订单还在交易所撮合队列中
				{
					if (pre != OrderStatus::WaitCancel)
						des = OrderStatus::Ack;
					else
						des = pre;
					break;
				}
				case THOST_FTDC_OST_Canceled: // 5 已经撤单
				{
					des = OrderStatus::Cancel;
					break;
				}
				case THOST_FTDC_OST_Unknown: // 未知
				{
					if (submit_status == THOST_FTDC_OSS_InsertSubmitted)
					{
						des = OrderStatus::WaitAck;
					}
					else if (submit_status == THOST_FTDC_OSS_Accepted)
					{
						des = OrderStatus::Ack;
					}
					else if (submit_status == THOST_FTDC_OSS_InsertRejected)
					{
						des = OrderStatus::Reject;
					}
					break;
				}
				default:
					break;
				}
			}

			bool TraderCTP::init(const Json::Value& td_node)
			{
				this->td_url_          = td_node["protocol"].asString()+"://"+td_node["url_td"].asString();
				this->account_id_      = td_node["account_id"].asString();
				this->password_        = td_node["password"].asString();
				this->broker_id_       = td_node["broker_id"].asString();
				this->app_id_          = td_node["app_id"].asString();
				this->auth_code_       = td_node["auth_code"].asString();
				this->client_id_       = td_node["client_id"].asString();

				int ring_len = td_node.get("RBLen", 100000).asInt();
				if (ring_len < 100000)
					ring_len = 100000;

				td_writer_      = Writer::register_writer(TD,ring_len);
				trader_allocator.allocate(ring_len);
				order_allocator.allocate(1024);
				position_allocator.allocate(1024);

				SPDLOG_DEBUG("(m_url) {} (m_account_id) {} (m_password) {} (m_broker_id) {} (client_id) {} ", 
					td_url_, account_id_, password_, broker_id_,client_id_);
				return true;
			}

			bool TraderCTP::connect()
			{
				if (api_ == nullptr)
				{
					api_ = CThostFtdcTraderApi::CreateFtdcTraderApi();
					if (!api_)
					{
						throw std::runtime_error("CTP_MD failed to create api");
					}
					api_->RegisterSpi(this);
					SPDLOG_DEBUG("CTP version: {}", api_->GetApiVersion());
				}
				if (get_td_state() == BrokerState::DisConnected)
				{
					SPDLOG_DEBUG("ctp td prepare to connecting to {}", td_url_.data());
					api_->RegisterFront((char*)td_url_.c_str());
					api_->SubscribePrivateTopic(THOST_TERT_QUICK);
					api_->Init();
				}
				return true;
			}

			bool TraderCTP::login()
			{
				CThostFtdcReqUserLoginField login_field = {};
				strcpy_s(login_field.TradingDay, "");
				strcpy_s(login_field.UserID, account_id_.c_str());
				strcpy_s(login_field.BrokerID, broker_id_.c_str());
				strcpy_s(login_field.Password, password_.c_str());
				SPDLOG_TRACE("(UserID) {} (BrokerID) {} (Password) ***", login_field.UserID, login_field.BrokerID);

				loginInfo_.requestLoginTime = mm_time::now_in_nano();
				int rtn = api_->ReqUserLogin(&login_field, ++request_id_);
				if (rtn != 0)
				{
					SPDLOG_ERROR("failed to request login, (error_id) {}", rtn);
					return false;
				}
				else
				{
					return true;
				}
			}

			bool TraderCTP::req_settlement_confirm()
			{
				CThostFtdcSettlementInfoConfirmField req = {};
				strcpy_s(req.InvestorID, account_id_.c_str());
				strcpy_s(req.BrokerID, broker_id_.c_str());
				int rtn = api_->ReqSettlementInfoConfirm(&req, ++request_id_);
				return rtn == 0;
			}

			bool TraderCTP::req_auth()
			{
				struct CThostFtdcReqAuthenticateField req = {};
				strcpy_s(req.UserID, account_id_.c_str());
				strcpy_s(req.BrokerID, broker_id_.c_str());

				strcpy_s(req.AppID, app_id_.c_str());
				strcpy_s(req.AuthCode, auth_code_.c_str());
				int rtn = this->api_->ReqAuthenticate(&req, ++request_id_);
				if (rtn != 0)
				{
					SPDLOG_ERROR("failed to req auth, error id = {}", rtn);
				}
				return rtn == 0;
			}

			bool TraderCTP::req_account()
			{
				CThostFtdcQryTradingAccountField req = {};
				strcpy_s(req.BrokerID, broker_id_.c_str());
				strcpy_s(req.InvestorID, account_id_.c_str());
				int rtn = api_->ReqQryTradingAccount(&req, ++request_id_);
				return rtn == 0;
			}

			bool TraderCTP::req_position()
			{
				position_map_.clear();
				CThostFtdcQryInvestorPositionField req;
				memset(&req, 0, sizeof(req));

				strcpy_s(req.BrokerID, broker_id_.c_str());
				strcpy_s(req.InvestorID, account_id_.c_str());
				int rtn = api_->ReqQryInvestorPosition(&req, ++request_id_);
				return rtn == 0;
			}

			bool TraderCTP::logout()
			{
				CThostFtdcUserLogoutField req = { 0 };
				return api_->ReqUserLogout(&req, ++request_id_) == 0;
			}

			int TraderCTP::join()
			{
				return api_->Join();
			}

			bool TraderCTP::req_position_detail()
			{
				CThostFtdcQryInvestorPositionDetailField req = {};
				strcpy_s(req.BrokerID, broker_id_.c_str());
				strcpy_s(req.InvestorID, account_id_.c_str());
				int rtn = api_->ReqQryInvestorPositionDetail(&req, ++request_id_);
				return rtn == 0;
			}

			bool TraderCTP::req_qry_instrument(std::string instru_db_file)
			{
				CThostFtdcQryInstrumentField req;
				memset(&req, 0, sizeof(req));
				int rtn = api_->ReqQryInstrument(&req, ++request_id_);
				if (rtn != 0)
				{
					SPDLOG_ERROR("ReqQryInstrument fail:{}", rtn);
					return false;
				}

				if (m_instru_db_file != instru_db_file)
				{
					this->m_instru_db_file = instru_db_file;
					if (m_sqlite_db != nullptr)
					{
						m_sqlite_db->close_databse();
						delete m_sqlite_db;
						m_sqlite_db = nullptr;
					}
				}

				if (m_sqlite_db == nullptr)
				{
					m_sqlite_db = database_factory::create("sqlite", instru_db_file.data());
					if (m_sqlite_db == nullptr)
						return false;
				}
				m_sqlite_db->open_database();

				return rtn == 0;
			}

			bool TraderCTP::insert_order(const common::event& oe)
			{
				Order *ord = (Order*)oe.ptr;
				if (ord == nullptr)
				{
					SPDLOG_ERROR("TraderCTP::insert_order,order is null");
					return false;
				}
				SPDLOG_LOGGER_WARN(logger_,"insert_order:(order id {}, time {},symbol {})", ord->order_id, mm_time::strfnow(), ord->instrument_id);
				if (this->td_state != BrokerState::Ready)
				{
					strcpy_s(ord->error_msg, "TD Disabled");
					ord->next_order_event().status = OrderStatus::Reject;
					order_event(ord,MsgType::OrderStatus);
					return false;
				}

				CThostFtdcInputOrderField ctp_input;
				memset(&ctp_input, 0, sizeof(ctp_input));

				to_ctp(ctp_input, *ord);
				strcpy_s(ctp_input.BrokerID, broker_id_.c_str());
				strcpy_s(ctp_input.InvestorID, account_id_.c_str());
				strcpy_s(ctp_input.ClientID, client_id_.c_str());

				strcpy_s(ctp_input.OrderRef, std::to_string(order_ref_).c_str());
				snprintf(ctp_input.UserID, 11, "%ld", ord->order_id);
				++order_ref_;

				//SPDLOG_DEBUG(to_string(ctp_input));
				int error_id = api_->ReqOrderInsert(&ctp_input, ++request_id_);
				if (0!=error_id)
				{
					SPDLOG_ERROR("TraderCTP::ReqOrderInsert fail:{}", error_id);
					return false;
				}
				ord->insert_time = mm_time::now_in_nano();
				return true;
			}

			bool TraderCTP::cancel_order(const common::event& oe)
			{
				Order *ord = (Order*)oe.ptr;
				if (ord == nullptr)
				{
					SPDLOG_ERROR("TraderCTP::insert_order,order is null");
					return false;
				}
				SPDLOG_LOGGER_WARN(logger_,"cancel_order:(order id {}, time {},symbol {})", ord->order_id, mm_time::strfnow(), ord->instrument_id);
				if (this->td_state != BrokerState::Ready)
				{
					strcpy_s(ord->error_msg, "TD Disabled");
					ord->next_order_event().status = OrderStatus::Ack;
					order_event(ord,MsgType::OrderStatus);						
					return false;
				}

				CThostFtdcInputOrderActionField ctp_action = {};
				strcpy_s(ctp_action.BrokerID, broker_id_.c_str());
				strcpy_s(ctp_action.InvestorID, account_id_.c_str());
				strcpy_s(ctp_action.OrderSysID, ord->OrderSysID);


				ctp_action.ActionFlag = THOST_FTDC_AF_Delete;
				strcpy_s(ctp_action.InstrumentID, ord->instrument_id);
				strcpy_s(ctp_action.ExchangeID, ord->exchange_id);
				snprintf(ctp_action.UserID, 11, "%ld", ord->order_id);


				int error_id = api_->ReqOrderAction(&ctp_action, ++request_id_);
				if (error_id == 0)
				{
					return true;
				}
				else
				{
					SPDLOG_ERROR("failed to cancel order {}, error_id: {}", ord->order_id, error_id);
					return false;
				}
			}

			bool TraderCTP::insert_mm_quote(const common::event & oe)
			{
				mm_quote *mmq = (mm_quote*)oe.ptr;
				if (mmq == nullptr)
				{
					SPDLOG_ERROR("TraderCTP::insert_mm_quote,mm_quote is null");
					return false;
				}

				if (this->td_state != BrokerState::Ready)
				{
					strcpy_s(mmq->error_msg, "TD Disabled");
					bool res = mmq->mm_quote_state_machine(OrderStatus::Reject);
					if (res)
					{
						order_event(mmq,MsgType::OrderStatus);
					}
					return false;
				}

				CThostFtdcInputQuoteField request;
				memset(&request, 0, sizeof(CThostFtdcInputQuoteField));

				strcpy_s(request.BrokerID, this->broker_id_.c_str());
				strcpy_s(request.InvestorID, this->account_id_.c_str());
				strcpy_s(request.ClientID, this->client_id_.c_str());

				strcpy_s(request.InstrumentID,mmq->instrument_id);
				strcpy_s(request.ExchangeID, mmq->exchange_id);
				request.AskPrice = mmq->ask->limit_price;
				request.BidPrice = mmq->bid->limit_price;

				request.AskVolume = mmq->ask->volume;
				request.BidVolume = mmq->bid->volume;


				switch (mmq->bid->offset)
				{
				case OrderOpenClose::Open:
					request.BidOffsetFlag = THOST_FTDC_OF_Open;
					break;
				case OrderOpenClose::Close:
					request.BidOffsetFlag = THOST_FTDC_OF_Close;
					break;
				case OrderOpenClose::CloseToday:
					request.BidOffsetFlag = THOST_FTDC_OF_CloseToday;
					break;
				default:
					break;
				}

				switch (mmq->ask->offset)
				{
				case OrderOpenClose::Open:
					request.AskOffsetFlag = THOST_FTDC_OF_Open;
					break;
				case OrderOpenClose::Close:
					request.AskOffsetFlag = THOST_FTDC_OF_Close;
					break;
				case OrderOpenClose::CloseToday:
					request.AskOffsetFlag = THOST_FTDC_OF_CloseToday;
					break;
				default:
					break;
				}

				request.AskHedgeFlag = THOST_FTDC_HF_Speculation;
				request.BidHedgeFlag = THOST_FTDC_HF_Speculation;

				if (mmq->use_FQS)
					strcpy_s(request.ForQuoteSysID, mmq->ForQuoteSysID);

				snprintf(request.UserID, 11, "%ld", mmq->quote_id);
				sprintf(request.QuoteRef, "%ld", order_ref_++);
				sprintf(request.AskOrderRef, "%ld", order_ref_++);
				sprintf(request.BidOrderRef, "%ld", order_ref_++);
				
				request.RequestID = mmq->quote_id;
				SPDLOG_LOGGER_WARN(logger_,"insert_mm_quote:(mm_quote id {}, time {},symbol {})", mmq->quote_id, mm_time::strfnow(), mmq->instrument_id);
				int error_id = api_->ReqQuoteInsert(&request, ++request_id_);
				if (0!=error_id)
				{
					SPDLOG_ERROR("TraderCTP::ReqQuoteInsert fail:{}", error_id);
					return false;
				}

				int64_t nano = magic_matrix::common::mm_time::now_in_nano();
				mmq->insert_time = nano;
				return true;
			}

			bool TraderCTP::cancel_mm_quote(const common::event &oe)
			{
				mm_quote *mmq = (mm_quote*)oe.ptr;
				if (mmq == nullptr)
				{
					SPDLOG_ERROR("TraderCTP::cancel_mm_quote,mm_quote is null");
					return false;
				}

				if (this->td_state != BrokerState::Ready)
				{
					strcpy_s(mmq->error_msg, "TD Disabled");
					bool res = mmq->mm_quote_state_machine(OrderStatus::Ack);
					if (res)
					{
						order_event(mmq,MsgType::OrderStatus);
					}
					return false;
				}

				CThostFtdcInputQuoteActionField request;
				memset(&request, 0, sizeof(CThostFtdcInputQuoteActionField));

				strcpy_s(request.BrokerID, this->broker_id_.c_str());
				strcpy_s(request.InvestorID, account_id_.c_str());
				strcpy_s(request.QuoteSysID, mmq->QuoteSysID);
				/*request.FrontID = front_id_;
				request.SessionID = session_id_;
				sprintf(request.QuoteRef, "%ld", mmq->quote_id);*/


				strcpy_s(request.ExchangeID, mmq->exchange_id);
				if(mmq->use_FQS)
					strcpy_s(request.QuoteSysID, mmq->ForQuoteSysID);

				request.ActionFlag = THOST_FTDC_AF_Delete;

				int error_id = api_->ReqQuoteAction(&request, ++request_id_);
				if (0 != error_id)
				{
					SPDLOG_ERROR("TraderCTP::ReqQuoteAction fail:{}",error_id);
					return false;
				}
				return true;
			}

			void TraderCTP::OnFrontConnected()
			{
				SPDLOG_DEBUG("connected");
				this->td_state = BrokerState::Connected;
				req_auth();
			}

			void TraderCTP::OnFrontDisconnected(int nReason)
			{
				SPDLOG_ERROR("OnFrontDisconnected (nReason) {}", nReason);
				this->td_state = BrokerState::DisConnected;
				order_event(thread_type::TD,MsgType::Disconnect);	
			}

			void TraderCTP::OnRspAuthenticate(CThostFtdcRspAuthenticateField *pRspAuthenticateField,
				CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("(ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
				}
				else
				{
					SPDLOG_DEBUG("success to authenticate");
					login();
				}
			}

			void TraderCTP::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
				else
				{
					SPDLOG_DEBUG("(Bid) {} (Uid) {} (SName) {} (TradingDay) {} (FrontID) {} (SessionID) {} (TradingDay) {}",
						pRspUserLogin->BrokerID, pRspUserLogin->UserID, pRspUserLogin->SystemName, pRspUserLogin->TradingDay,
						pRspUserLogin->FrontID, pRspUserLogin->SessionID, pRspUserLogin->TradingDay);
					session_id_ = pRspUserLogin->SessionID;

					if(atoi(pRspUserLogin->MaxOrderRef)>=order_ref_)
						order_ref_ = atoi(pRspUserLogin->MaxOrderRef);
					trading_day_ = pRspUserLogin->TradingDay;
					req_settlement_confirm();

					this->td_state = BrokerState::LoggedIn;

					//登录时，需重新订阅
					loginInfo_.responseLoginTime = mm_time::now_in_nano();
					loginInfo_.loginTime = nsec_from_ctp_time(pRspUserLogin->TradingDay,pRspUserLogin->LoginTime);
					strcpy_s(loginInfo_.SHFETime, pRspUserLogin->SHFETime);
					strcpy_s(loginInfo_.DCETime, pRspUserLogin->DCETime);
					strcpy_s(loginInfo_.CZCETime, pRspUserLogin->CZCETime);
					strcpy_s(loginInfo_.FFEXTime, pRspUserLogin->FFEXTime);
					strcpy_s(loginInfo_.INETime, pRspUserLogin->INETime);

					order_event(&loginInfo_, MsgType::TDLogin);
				}
			}

			void TraderCTP::OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				td_state = BrokerState::Connected;
			}

			void TraderCTP::OnRspSettlementInfoConfirm(CThostFtdcSettlementInfoConfirmField *pSettlementInfoConfirm, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("(ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
				else
				{
					SPDLOG_DEBUG("success to confirm settlement info");
					td_state = BrokerState::Ready;
					req_position();
				}
			}

			void TraderCTP::OnRspOrderInsert(CThostFtdcInputOrderField *pInputOrder, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{

					SPDLOG_ERROR("(ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
					uint64_t oid = boost::lexical_cast<uint64_t>(pInputOrder->UserID);
					Order *ord = get_order_by_id(oid);
					if (ord != nullptr)
					{
						ord->error_id = pRspInfo->ErrorID;
						strcpy_s(ord->error_msg, gbk2utf8(pRspInfo->ErrorMsg).c_str());
						ord->next_order_event().status = OrderStatus::Reject;
						order_event(ord,MsgType::OrderStatus);				
					}

				}
				else
				{
					SPDLOG_ERROR("can not find order from UserID {}", pInputOrder->UserID);
				}
			}

			void TraderCTP::OnRspOrderAction(CThostFtdcInputOrderActionField *pInputOrderAction,
				CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
					uint64_t oid = boost::lexical_cast<uint64_t>(pInputOrderAction->UserID);
					Order *ord = get_order_by_id(oid);
					if (ord != nullptr)
					{
						ord->error_id = pRspInfo->ErrorID;
						strcpy_s(ord->error_msg, gbk2utf8(pRspInfo->ErrorMsg).c_str());
						ord->next_order_event().status = OrderStatus::Reject;
						order_event(ord,MsgType::OrderStatus);
					}
					else
					{
						SPDLOG_ERROR("can not find order from UserID {}", pInputOrderAction->UserID);
					}
				}
			}

			void TraderCTP::OnErrRtnQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
			}

			void TraderCTP::OnErrRtnQuoteAction(CThostFtdcQuoteActionField *pQuoteAction, CThostFtdcRspInfoField *pRspInfo)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
			}

			void TraderCTP::OnRspQuoteInsert(CThostFtdcInputQuoteField *pInputQuote, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("ErrorId) {} (ErrorMsg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
			}

			void TraderCTP::OnRtnOrder(CThostFtdcOrderField *pOrder)
			{
				////不是这个进程报的单子
				if (pOrder->SessionID != session_id_)
				{
					return;
				}
				try {
					uint64_t oid = boost::lexical_cast<uint64_t>(pOrder->UserID);
					Order* ord = get_order(oid, pOrder->Direction);
					if (ord != nullptr)
					{
						auto order_latest = ord->latest_order_event();
						if (order_latest.status == OrderStatus::WaitAck || order_latest.status == OrderStatus::Undef)
						{
							if (pOrder->OrderSysID[0] != '\0' && ord->OrderSysID[0] == '\0')
								strcpy_s(ord->OrderSysID, pOrder->OrderSysID);//撤单用
						}

						OrderStatus ors{ OrderStatus::Undef };
						from_ctp_order_status(pOrder->OrderStatus, pOrder->OrderSubmitStatus, ors, order_latest.status);
						if (ors != order_latest.status || order_latest.status == OrderStatus::PExec_Ack)
						{
							auto& order_next = ord->next_order_event();
							order_next.status = ors;
							//如果是最终状态，把剩余数量改成0；
							if (is_final_status(order_next.status))
							{
								if (order_next.status == OrderStatus::Cancel)
								{
									ord->volume_cancel = ord->volume;
									if(std::string(pOrder->CancelTime) !="")
									{
										ord->cancel_time = nsec_from_ctp_time(pOrder->TradingDay,pOrder->CancelTime);
									}		
									if(std::string(pOrder->InsertTime) !="")
									{
										ord->insert_time = nsec_from_ctp_time(pOrder->TradingDay,pOrder->InsertTime);
									}
								}
									
								else if (order_next.status == OrderStatus::PExec_Cancel)
								{
									ord->volume_cancel = pOrder->VolumeTotalOriginal - pOrder->VolumeTraded;
								}
								else if (order_next.status == OrderStatus::Exec)
								{
									order_next.volume_traded_once = pOrder->VolumeTraded - order_next.volume_traded;
									order_next.volume_traded =  pOrder->VolumeTraded;
								}
									
								order_next.volume_left = 0;
							}
							//如果是部分成交，修改order
							else if(order_next.status == OrderStatus::PExec_Ack)
							{
								order_next.volume_traded_once = pOrder->VolumeTraded - order_next.volume_traded;
								order_next.volume_traded = pOrder->VolumeTraded;
								order_next.volume_left -=  order_next.volume_traded_once;
							}
							order_next.update_time = mm_time::now_in_nano();
							SPDLOG_LOGGER_WARN(logger_,"order id: {} , way: {}, order status: {} , trade vol: {},  my_trade_vol:{}, my_vol_left:{}, trade_vol_once {}",
							ord->order_id,(int)ord->way,
							(int)order_next.status,pOrder->VolumeTraded,
							order_next.volume_traded,order_next.volume_left,
							order_next.volume_traded_once);
							
							order_event(ord, MsgType::OrderStatus);
						}
					}
					else
					{
						SPDLOG_ERROR("TraderCTP::OnRtnOrder,can not find order from UserID {}", pOrder->UserID);
					}
				}
				catch (const std::exception& ex)
				{

				}

			}

			void TraderCTP::OnRtnTrade(CThostFtdcTradeField *pTrade)
			{
				SPDLOG_DEBUG("TraderCTP::OnRtnTrade,instru:{},UID:{},volume:{}",pTrade->InstrumentID, pTrade->UserID, pTrade->Volume);
				try {
					uint64_t oid = boost::lexical_cast<uint64_t>(pTrade->UserID);
					Trade* trd = trader_allocator.data();
					Order* ord = get_order(oid, pTrade->Direction);
					if (ord)
					{
						// //只在成交回报里处理order的volume_traded，如果volume = volume_traded + volume_cancel，
						// //说明这是一个历史回报
						// if (ord->volume == (ord->volume_cancel + ord->latest_order_event().volume_traded))
						// {
						// 	//这是一个历史回报，不推给策略
						// 	return;
						// }
						// else
						// {
						// 	auto& order_next = ord->latest_order_event();
						// 	order_next.volume_traded += pTrade->Volume;
						// 	order_next.volume_left -= pTrade->Volume;
						// }

						from_ctp(pTrade, trd);
						trd->order_id = oid;
						trd->strategy_id = ord->strategy_id;
						trd->order_price = ord->limit_price;
						trd->parent_order_id = ord->parent_id;
						order_event(trd, MsgType::Trade);
					}
					else
					{
						//SPDLOG_ERROR("TraderCTP::OnRtnTrade,can not find order from UserID {}", pTrade->UserID);
					}
				}
				catch (const std::exception& ex)
				{

				}

			}

			void TraderCTP::OnRtnQuote(CThostFtdcQuoteField *pQuote)
			{
				try
				{
					uint64_t qid = boost::lexical_cast<uint64_t>(pQuote->UserID);
					mm_quote* mmq = get_mm_quote_by_id(qid);
					if (mmq != nullptr)
					{
						mmq->bid = get_order_by_id(mmq->bid_id);
						mmq->ask = get_order_by_id(mmq->ask_id);

						if (mmq->status == OrderStatus::WaitAck || mmq->status == OrderStatus::Undef)
						{
							strcpy_s(mmq->QuoteSysID, pQuote->QuoteSysID);							
						}
							
						OrderStatus ors{ OrderStatus::Undef };
						from_ctp_mm_quote_status(pQuote->QuoteStatus, pQuote->OrderSubmitStatus, ors, mmq->status);
						bool res = mmq->mm_quote_state_machine(ors);
						if (res)
						{
							/*if (mmq->status == OrderStatus::Ack)
							{
								mmq->insert_time = nsec_from_ctp_time(pQuote->TradingDay, pQuote->InsertTime);
							}
							else */
							//郑商所会返回Cancel,大商所只会通过单腿返回Cancel
							if (mmq->status == OrderStatus::Cancel)
							{
								if(std::string(pQuote->InsertTime) != "")
									mmq->insert_time = nsec_from_ctp_time(pQuote->TradingDay, pQuote->InsertTime);
								if(std::string(pQuote->CancelTime)!="")
									mmq->cancel_time = nsec_from_ctp_time(pQuote->TradingDay, pQuote->CancelTime);
							}
							order_event(mmq, MsgType::MMQuoteStatus);
							SPDLOG_LOGGER_WARN(logger_,"OnRtnQuote:(mm_quote id {}, time {},symbol {})", mmq->quote_id, mm_time::strfnow(), mmq->instrument_id);
						}
					}
					else
					{
						//SPDLOG_ERROR("TraderCTP::OnRtnQuote,can not find mmq from UserID {}", pQuote->UserID);
					}
				}
				catch (const std::exception& ex)
				{

				}
			}

			void TraderCTP::OnRspQryTradingAccount(CThostFtdcTradingAccountField *pTradingAccount,
				CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("(error_id) {} (error_msg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
			}
						
			void TraderCTP::OnRspQryInvestorPositionDetail(CThostFtdcInvestorPositionDetailField *pInvestorPositionDetail,
				CThostFtdcRspInfoField *pRspInfo, int nRequestID,
				bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("(error_id) {} (error_msg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
				}
				if (bIsLast)
				{
					SPDLOG_TRACE("RequestID {}", nRequestID);

				}
			}

			void TraderCTP::OnRspQryInstrument(CThostFtdcInstrumentField *pinstr, CThostFtdcRspInfoField *pRspInfo,
				int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("(error_id) {} (error_msg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
					m_sqlite_db->close_databse();
					return;
				}

				if (pinstr->ProductClass == THOST_FTDC_PC_Futures)//只收录期货，期货期权和现货期权
				{
					OnRspQryInstrument_Future(pinstr);
				}

				if (pinstr->ProductClass == THOST_FTDC_PC_Options||pinstr->ProductClass == THOST_FTDC_PC_SpotOption)
				{
					OnRspQryInstrument_Option(pinstr);
				}
				
				if (bIsLast)
				{
					SPDLOG_DEBUG("TraderCTP::OnRspQryInstrument FIN");
					printf("TraderCTP::OnRspQryInstrument FIN\n");
					m_sqlite_db->close_databse();
					is_req_all_instrument = true;
				}
			}

			void TraderCTP::OnRspQryInstrument_Future(CThostFtdcInstrumentField *pInstrument)
			{
				//SPDLOG_DEBUG(to_string(*pInstrument));
				std::string strInstr = std::string(pInstrument->ExchangeInstID);		
				std::string strExcge = pInstrument->ExchangeID;
				std::string strProductID = pInstrument->ProductID; //
				std::string strExpireDate = pInstrument->ExpireDate;
				std::string strVolumeMultiple = boost::lexical_cast<std::string>(pInstrument->VolumeMultiple);
				std::string strPriceTick = boost::lexical_cast<std::string>(pInstrument->PriceTick);
				std::string strLongMarginRatio = boost::lexical_cast<std::string>(pInstrument->LongMarginRatio);
				std::string strShortMarginRatio = boost::lexical_cast<std::string>(pInstrument->ShortMarginRatio);
				std::string strMaxMarginSideAlgorithm = boost::lexical_cast<std::string>(pInstrument->MaxMarginSideAlgorithm);
				std::string strInstClass = "F_" + boost::to_upper_copy(strProductID);
				
				std::string sSearch = "select * from Futures where Code= '" + strInstr + "'";
				std::string strCmd = "";

				std::vector<boost::property_tree::ptree>* pTree = m_sqlite_db->get_table(sSearch.c_str());

				if (pTree->size() == 0) //tradeitem doesn't exist
				{
					strCmd = "INSERT INTO Futures VALUES (";
					strCmd += "'" + strInstr + "',";
					strCmd += "'" + strExcge + "',";
					strCmd += "'" + std::string(pInstrument->InstrumentID) + "@CTP" + "',";
					strCmd += "'" + std::string(pInstrument->InstrumentID) + "@CTP" + "',";
					strCmd += "'" + strProductID + "',";
					strCmd += "'" + strExpireDate + "',";
					strCmd += "'" + strVolumeMultiple + "',";
					strCmd += "'" + strPriceTick + "',";
					strCmd += "'" + strLongMarginRatio + "',";
					strCmd += "'" + strShortMarginRatio + "',";
					strCmd += "'" + strMaxMarginSideAlgorithm + "',";
					strCmd += "'" + strInstClass + "')";
					int rc = m_sqlite_db->executeNonQuery(strCmd.c_str());
					if (rc == 0)
						SPDLOG_ERROR("{} fail", strCmd);
				}
				else //exists
				{
					std::string sConnectionCodes = std::string(pInstrument->InstrumentID) + "@CTP";
					strCmd = "UPDATE Futures SET ";
					strCmd += "Code = '" + strInstr + "',";
					strCmd += "Exchange = '" + strExcge + "',";
					strCmd += "FeedCodes='" + sConnectionCodes + "',";
					strCmd += "ConnectionCodes='" + sConnectionCodes + "',";
					strCmd += "ProductID='" + strProductID + "',";
					strCmd += "ExpireDate='" + strExpireDate + "',";
					strCmd += "VolumeMultiple='" + strVolumeMultiple + "',";
					strCmd += "PriceTick='" + strPriceTick + "',";
					strCmd += "LongMarginRatio='" + strLongMarginRatio + "',";
					strCmd += "ShortMarginRatio='" + strShortMarginRatio + "',";
					strCmd += "MaxMarginSideAlgorithm='" + strMaxMarginSideAlgorithm + "',";
					strCmd += "InstrumentClass='" + strInstClass + "'";
					strCmd += " where Code = '" + strInstr + "'";

					int rc = m_sqlite_db->executeNonQuery(strCmd.c_str());
					if (rc == 0)
						SPDLOG_ERROR("{} fail", strCmd);					
				}
			}

			void TraderCTP::OnRspQryInstrument_Option(CThostFtdcInstrumentField *pInstrument)
			{
				//SPDLOG_DEBUG(to_string(*pInstrument));

				std::string strInstr = std::string(pInstrument->ExchangeInstID);
				std::string strExcge = pInstrument->ExchangeID;
				std::string strUnderlying = pInstrument->UnderlyingInstrID; //
				std::string strExpireDate = pInstrument->ExpireDate;
				std::string strVolumeMultiple = boost::lexical_cast<std::string>(pInstrument->VolumeMultiple);
				std::string strPriceTick = boost::lexical_cast<std::string>(pInstrument->PriceTick);

				std::string sCP = "C";  //"CallPut"
				switch (pInstrument->OptionsType)
				{
				case THOST_FTDC_CP_CallOptions:
 					sCP = "C";
					break;
				case THOST_FTDC_CP_PutOptions:
				default:
					sCP = "P";
					break;
				}

				std::string sInstClass = pInstrument->ProductID;//"O_" + boost::to_upper_copy(strUnderlying);

				std::string sSearch = "select * from Options where Code= '" + strInstr + "'";
				std::string strCmd = "";
				std::vector<boost::property_tree::ptree>* pTree = m_sqlite_db->get_table(sSearch.c_str());


				if (pTree->size() == 0) //tradeitem doesn't exist
				{
					strCmd = "INSERT INTO Options VALUES (";
					strCmd += "'" + strInstr + "',";
					strCmd += "'" + strExcge + "',";
					strCmd += "'" + std::string(pInstrument->InstrumentID) + "@CTP"  + "',";
					strCmd += "'" + std::string(pInstrument->InstrumentID) + "@CTP" +  "',";
					strCmd += "'" + strUnderlying + "',";
					strCmd += "'" + strExpireDate + "',";
					strCmd += "'" + std::to_string(pInstrument->VolumeMultiple) + "',";
					strCmd += "'" + std::to_string(pInstrument->PriceTick) + "',";
					strCmd += "'" + std::to_string(pInstrument->StrikePrice) + "',";
					strCmd += "'" + sCP + "',";
					strCmd += "'" + sInstClass + "')";

					int rc = m_sqlite_db->executeNonQuery(strCmd.c_str());
					if (rc == 0)
						SPDLOG_ERROR("{} fail", strCmd);
				}
				else //exists
				{					
					std::string sConnectionCodes = std::string(pInstrument->InstrumentID) + "@CTP";
					strCmd = "UPDATE Options SET ";
					strCmd += "Code = '" + strInstr + "',";
					strCmd += "Exchange = '" + strExcge + "',";
					strCmd += "FeedCodes='" + sConnectionCodes + "',";
					strCmd += "ConnectionCodes='" + sConnectionCodes + "',";
					strCmd += "Underlying = '" + strUnderlying + "',";
					strCmd += "ExpireDate = '" + strExpireDate + "',";
					strCmd += "VolumeMultiple ='" + std::to_string(pInstrument->VolumeMultiple) + "',";
					strCmd += "PriceTick = '" + std::to_string(pInstrument->PriceTick) + "',";
					strCmd += "StrikePrice = '" + std::to_string(pInstrument->StrikePrice) + "',";
					strCmd += "CallPut = '" + sCP + "',";
					strCmd += "InstrumentClass = '" + sInstClass + "'";
					strCmd += " where Code = '" + strInstr + "'";

					int rc = m_sqlite_db->executeNonQuery(strCmd.c_str());
					if (rc == 0)
						SPDLOG_ERROR("{} fail", strCmd);
				}
			}

			void TraderCTP::OnRspQryInvestorPosition(CThostFtdcInvestorPositionField* pInvestorPosition, CThostFtdcRspInfoField* pRspInfo, int nRequestID, bool bIsLast)
			{
				if (pRspInfo != nullptr && pRspInfo->ErrorID != 0)
				{
					SPDLOG_ERROR("TraderCTP::OnRspQryInvestorPosition (error_id) {} (error_msg) {}", pRspInfo->ErrorID, gbk2utf8(pRspInfo->ErrorMsg));
					return;
				}

				if (position_map_.find(pInvestorPosition->InstrumentID) == position_map_.end())
				{
					common::Position position = {};
					strcpy_s(position.trading_day, pInvestorPosition->TradingDay);
					strcpy_s(position.instrument_id, pInvestorPosition->InstrumentID);
					strcpy_s(position.exchange_id, pInvestorPosition->ExchangeID);
					position.td_id = this->get_source_id();
					position.update_time = mm_time::now_in_nano();

					position_map_[pInvestorPosition->InstrumentID] = position;
				}

				Instrument* inst_info = instrument_contain::get_instance()->get_instrument(pInvestorPosition->InstrumentID);
				if (inst_info)
				{
					auto& pos = position_map_[pInvestorPosition->InstrumentID];

					if (pInvestorPosition->PositionDate == THOST_FTDC_PSD_Today)
					{
						if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Long)//long
						{
							pos.long_used_margin = (pInvestorPosition->UseMargin);

							pos.yst_long_pos = (pInvestorPosition->Position - pInvestorPosition->TodayPosition);
							pos.td_long_freezing_qty = (pInvestorPosition->ShortFrozen);
							pos.td_long_pos = (pInvestorPosition->TodayPosition);

						}
						else if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Short)//short
						{
							pos.short_used_margin = (pInvestorPosition->UseMargin);

							pos.yst_short_pos = (pInvestorPosition->Position - pInvestorPosition->TodayPosition);
							pos.td_short_freezing_qty = (pInvestorPosition->ShortFrozen);
							pos.td_short_pos = (pInvestorPosition->TodayPosition);

						}
					}
					if (pInvestorPosition->PositionDate == THOST_FTDC_PSD_History)//历史仓位，只有上期所才会推送这个类型的报文
					{
						if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Long)//long
						{
							pos.long_used_margin = (pInvestorPosition->UseMargin);
							pos.yst_long_pos = (pInvestorPosition->Position);
							pos.yst_long_freezing_qty = (pInvestorPosition->ShortFrozen);
						}
						else if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Short)//short
						{
							pos.short_used_margin = (pInvestorPosition->UseMargin);
							pos.yst_short_pos = (pInvestorPosition->Position);
							pos.yst_short_freezing_qty = (pInvestorPosition->LongFrozen);
						}
					}

					pos.tot_long_pos = (pos.td_long_pos + pos.yst_long_pos);
					pos.tot_short_pos = (pos.td_short_pos + pos.yst_short_pos);

					//逐日结算
					if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Long)//long
					{
						if (pos.tot_long_pos > 0)
						{
							double cost = pos.avg_buy_price * (pos.tot_long_pos - pInvestorPosition->Position)
								* inst_info->contract_multiplier + pInvestorPosition->PositionCost - pInvestorPosition->PositionCostOffset;
							pos.avg_buy_price = cost / (pos.tot_long_pos * inst_info->contract_multiplier);
							pos.short_close_pos_pnl = pInvestorPosition->CloseProfit;
						}
					}
					else if (pInvestorPosition->PosiDirection == THOST_FTDC_PD_Short)//short
					{
						if (pos.tot_short_pos > 0)
						{
							double cost = pos.avg_sell_price * (pos.tot_short_pos - pInvestorPosition->Position)
								* inst_info->contract_multiplier + pInvestorPosition->PositionCost - pInvestorPosition->PositionCostOffset;
							pos.avg_sell_price = cost / (pos.tot_short_pos * inst_info->contract_multiplier);
							pos.long_close_pos_pnl = pInvestorPosition->CloseProfit;
						}
					}

					pos.tot_long_freeze = pos.yst_long_freezing_qty + pos.td_long_freezing_qty;
					pos.tot_short_freeze = pos.yst_short_freezing_qty + pos.td_short_freezing_qty;


					pos.close_pnl += pInvestorPosition->CloseProfit;
					pos.position_pnl += pInvestorPosition->PositionProfit;

					

					SPDLOG_WARN("instrument_id {} , YdPosition {}  Position {} TdPosition {} OpenVolume {} CloseVolume {}", pos.instrument_id, pInvestorPosition->YdPosition
						, pInvestorPosition->Position, pInvestorPosition->TodayPosition, pInvestorPosition->OpenVolume, pInvestorPosition->CloseVolume);
				}

				if (bIsLast)
				{
					for (const auto& p : position_map_)
					{
						Position* position = position_allocator.data();
						*position = p.second;

						order_event(position, MsgType::Position);
					}
				}
			}
	    }
	}
}

