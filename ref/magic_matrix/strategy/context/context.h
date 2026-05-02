//
// Created by Alvin on 2020-06-19.
//

#ifndef WINGCHUN_CONTEXT_H
#define WINGCHUN_CONTEXT_H

#include <memory>
#include <functional>

#include "msg.h"
#include "book.h"
#include "oms.h"
#include "mm_timer.h"

namespace magic_matrix
{
    namespace strategy
    {
        const static uint64_t INVALID_ORDER_ID = 0xFFFFFFFF;

        class Runner;

        class Strategy;

        typedef std::shared_ptr<Strategy> Strategy_ptr;

        class Context : public std::enable_shared_from_this<Context>
        {
        public:
            Context(const Strategy_ptr& strategy);

            ~Context() = default;

            void react();

            /// <summary>
            /// example: add_timer(1000,[](void *){})
            /// </summary>
            /// <param name="nanotime"></param>
            /// <param name="callback"></param>
            int add_timer(int64_t nanotime, const std::function<void()> &callback);

            int add_time_interval(uint32_t interval_milli,int64_t milli_duration, const std::function<void()> &callback);

            void stop_timer(int time_id);

            //订阅行情
            //@param source_id   md_id
            //@param instruments 合约列表
            void subscribe(const int& md_id, const std::vector<std::string> &instruments);

            //报单
            virtual uint64_t insert_order(const common::Instrument& instrument, int qty, double price,common::OrderOpenClose::type oc, common::PriceType::type pt,char * user_define = nullptr);

            //撤单
            //@param order_id      订单ID
            void cancel_order(uint64_t order_id);

            virtual void cancel_oneway_order(uint64_t oid);

            //双边报单
            virtual uint64_t insert_mm_quote_order(const common::Instrument& instrument, double bidprice, int bidquantity, double askprice, int askquantity,
				                           common::OrderOpenClose::type bidopenClose, common::OrderOpenClose::type askopenClose , char* fqr_id=nullptr);

            //取消双边报单
            virtual void cancel_mm_quote_order(uint64_t qid);

            oms::BookContext_ptr get_book_context() const { return book_context_; }

            common::Position& get_position_by_instrument(const std::string& instrument)
            {
                return book_context_->get_position_by_instrument(instrument);
            }

            double com_pnl(const std::string& instrument)
            {
                return book_context_->com_pnl(instrument);
            }
        
        protected:
            oms::oms* oms_;
            Strategy_ptr strategy_;
            oms::BookContext_ptr book_context_;

        private:   
            common::mm_timer timer_;
            common::RBwriter<common::event> strategy_writer_;
            friend class Runner;
        };
    }

}

#endif //WINGCHUN_CONTEXT_H