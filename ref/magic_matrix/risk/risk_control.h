#ifndef MAGIC_MATRIX_RISK_CONTROL_H
#define MAGIC_MATRIX_RISK_CONTROL_H

#include "msg.h"
#include "reader.h"
#include "risk_interface.h"
#include "comparable_price.h"


namespace magic_matrix
{
    namespace risk_control
    {
        // to speed up,should use high_level data structure to replace such as skiplist
        typedef std::multimap<liquibook::book::ComparablePrice,common::Order*> Tracker;
        struct OrderBook
        {
            Tracker bids;
            Tracker asks;
        };

        class RiskControl :public Risk
        {
        public:
            RiskControl(uint32_t td) :td_id_(td) {}
            ~RiskControl() = default;
            RiskControl(const RiskControl&) = delete;
            const RiskControl& operator = (const RiskControl&) = delete;

            void React() override;

            void Add_to_monitor(strategy::Strategy_ptr strategy) override;

        private:
            void monitor() override;

            bool orderFlowCheck(const common::Order& order, std::list<common::Order>& order_list, uint32_t order_limit);
            bool selfTradeCheck(const common::Order* order);

            void show_order_book(const std::string& symbol);

            std::thread risk_control_thread_;
            common::Reader reader_;
            common::RBwriter<common::event> writer_;
            uint32_t td_id_;

            //key instrument_id
            std::unordered_map<std::string, std::list<common::Order>> order_flows_;
            std::unordered_map<std::string, std::list<common::Order>> cancel_order_flows_;

            //every symbol related to one orderbook
            std::unordered_map<std::string, OrderBook> order_books_;
            std::vector<strategy::Strategy_ptr> monitor_strategies_;
            std::atomic<bool> running_{ true };
        };

        DECLARE_PTR(RiskControl)
    } // namespace risk
    
} // namespace magic_matrix



#endif
