#ifndef MAGIC_MATRIX_ORDER_H
#define MAGIC_MATRIX_ORDER_H

#include "common.h"
#include "types.h"
#include "nlohmann/json.hpp"

namespace magic_matrix
{
	namespace common
	{
		const static uint32_t ORDER_EVENT_SIZE = 8;
		struct order_history
		{
			order_history() :status(OrderStatus::Undef), volume_traded(0), volume_left(0)
				, volume_traded_once(0),update_time(0) {}

			OrderStatus status;                      //����״̬
			uint32_t volume_traded;                  //�ɽ�����
			uint32_t volume_left;                    //ʣ������
			uint32_t volume_traded_once;

			int64_t update_time;                     //��������ʱ��
		};

		struct Order
		{
			uint32_t strategy_id;                    //����ID
			uint32_t td_id;                          //����ǰ��ID

			uint64_t parent_id;                      //ĸ����ID
			uint64_t order_id;                       //����ID

			int64_t insert_time;                     //����д��ʱ��
			int64_t cancel_time;                     //订单取消时间

			char trading_day[DATE_LEN];              //������

			char instrument_id[INSTRUMENT_ID_LEN];   //��ԼID
			char exchange_id[EXCHANGE_ID_LEN];       //������ID
			char account_id[ACCOUNT_ID_LEN];         //�˺�ID
			char client_id[CLIENT_ID_LEN];           //Client ID

			InstrumentType::type instrument_type;    //��Լ����

			double limit_price;                      //�۸�
			double frozen_price;                     //����۸��м۵�����۸�Ϊ0
			double stop_price_;                      //ֹ���

			uint32_t volume;                         //order�µ�����
			uint32_t volume_cancel;                  //��������

			double tax;                              //˰
			double commission;                       //������

			uint32_t error_id;                       //����ID
			char error_msg[ERROR_MSG_LEN];           //������Ϣ
			char OrderSysID[21];                     //for ctp
			char user_define[16];                    //�û��Զ����ֶ�

			OrderWay::type way;                      //��������
			OrderOpenClose::type offset;             //��ƽ����
			PriceType::type price_type;              //�۸�����
			VolumeCondition::type volume_condition;  //�ɽ�������
			TimeCondition::type time_condition;      //�ɽ�ʱ������

			int32_t write_index;                     //д�±�
			int32_t read_index;                      //���±�,��һ������״̬��ԶΪWaitACK���������һ��״̬
			std::array<order_history, ORDER_EVENT_SIZE> events;                      //�����仯�¼�

			const std::string get_trading_day() const
			{
				return std::string(trading_day);
			}

			void set_trading_day(const std::string& trading_day)
			{
				strcpy_s(this->trading_day, trading_day.c_str());
			}

			const std::string get_instrument_id() const
			{
				return std::string(instrument_id);
			}

			void set_instrument_id(const std::string& instrument_id)
			{
				strcpy_s(this->instrument_id, instrument_id.c_str());
			}

			const std::string get_exchange_id() const
			{
				return std::string(exchange_id);
			}

			void set_exchange_id(const std::string& exchange_id)
			{
				strcpy_s(this->exchange_id, exchange_id.c_str());
			}

			const std::string get_account_id() const
			{
				return std::string(account_id);
			}

			void set_account_id(const std::string& account_id)
			{
				strcpy_s(this->account_id, account_id.c_str());
			}

			const std::string get_client_id() const
			{
				return std::string(client_id);
			}

			void set_client_id(const std::string& client_id)
			{
				strcpy_s(this->client_id, client_id.c_str());
			}

			const std::string get_error_msg() const
			{
				return std::string(error_msg);
			}

			void set_error_msg(const std::string& error_msg)
			{
				strcpy_s(this->error_msg, error_msg.c_str());
			}

			//liquidbook interface
			bool is_limit() const { return limit_price > 0; }

			bool is_buy() const { return way == OrderWay::Buy; }

			liquibook::book::Price price() const { return limit_price; }

			liquibook::book::Price stop_price() const {
				return stop_price_;
			}

			liquibook::book::Quantity order_qty() const
			{
				return volume;
			}

			bool all_or_none() const
			{
				return price_type == PriceType::Fok;
			}

			bool immediate_or_cancel() const
			{
				return price_type == PriceType::Fak;
			}

			order_history& next_order_event()
			{
				if (write_index != 0)
				{
					//copy
					events[write_index & (events.size() - 1)] = events[(write_index - 1) & (events.size() - 1)];
				}
				return events[write_index++ & (events.size() - 1)];
			}

			order_history& latest_order_event()
			{
				return events[(write_index - 1) & (events.size() - 1)];
			}

#ifndef _WIN32
		}__rte_cache_aligned;

#else
	};
#endif
		typedef std::shared_ptr<Order> OrderPtr;

		inline std::string order_status(const OrderStatus& status)
		{
			switch (status)
			{
			case OrderStatus::Undef:
				return "Undef";
			case OrderStatus::Ack:
				return "Ack";
			case OrderStatus::Cancel:
				return "Cancel";
			case OrderStatus::Exec:
				return "Exec";
			case OrderStatus::PExec_Ack:
				return "PExec_Ack";
			case OrderStatus::PExec_Cancel:
				return "PExec_Cancel";
			case OrderStatus::Reject:
				return "Reject";
			case OrderStatus::WaitAck:
				return "WaitAck";
			case OrderStatus::WaitCancel:
				return "WaitCancel";
			default:
				return "Undef";

			}
		}

		inline void to_json(nlohmann::json& j, const Order& order)
		{
			auto history = static_cast<Order>(order).latest_order_event();
			j["order_id"] = std::to_string(order.order_id);
			j["insert_time"] = mm_time::strftime(order.insert_time);
			j["update_time"] = mm_time::strftime(history.update_time);
			//j["insert_time"] = order.insert_time;
			//j["update_time"] = order.update_time;
			j["trading_day"] = std::string(order.trading_day);

			j["instrument_id"] = std::string(order.instrument_id);
			j["exchange_id"] = std::string(order.exchange_id);
			j["instrument_type"] = order.instrument_type;

			j["limit_price"] = order.limit_price;
			j["frozen_price"] = order.frozen_price;

			j["volume"] = order.volume;
			j["volume_traded"] = history.volume_traded;
			j["volume_left"] = history.volume_left;

			j["tax"] = order.tax;
			j["commission"] = order.commission;

			j["error_id"] = order.error_id;
			j["error_msg"] = std::string(order.error_msg);

			j["status"] = history.status;

			j["parent_id"] = order.parent_id;

			j["way"] = order.way;
			j["offset"] = order.offset;
			j["price_type"] = order.price_type;
			j["volume_condition"] = order.volume_condition;
			j["time_condition"] = order.time_condition;
		}

		inline void from_json(const nlohmann::json& j, Order& order)
		{
			auto& history = order.latest_order_event();
			order.order_id = j["order_id"];
			order.insert_time = j["insert_time"];
			history.update_time = j["update_time"];
			order.set_trading_day(j["trading_day"].get<std::string>());
			order.set_instrument_id(j["instrument_id"].get<std::string>());
			order.set_exchange_id(j["exchange_id"].get<std::string>());
			order.instrument_type = j["instrument_type"];
			order.limit_price = j["limit_price"].get<double>();
			order.frozen_price = j["frozen_price"].get<double>();
			order.volume = j["volume"];
			history.volume_traded = j["volume_traded"];
			history.volume_left = j["volume_left"];
			order.tax = j["tax"].get<double>();
			order.commission = j["commission"].get<double>();
			order.error_id = j["error_id"];
			order.set_error_msg(j["error_msg"].get<std::string>());
			history.status = j["status"];
			order.parent_id = j["parent_id"];
			order.way = j["way"];
			order.offset = j["offset"];
			order.price_type = j["price_type"];
			order.volume_condition = j["volume_condition"];
			order.time_condition = j["time_condition"];
		}

	}
}


#endif