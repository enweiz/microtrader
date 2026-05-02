#ifndef MAGIC_MATRIX_DEMO_H
#define MAGIC_MATRIX_DEMO_H

#include "context/strategy.h"

namespace magic_matrix
{
    namespace strategy
    {
        class demo_strategy:public Strategy
        {
        public:
            explicit demo_strategy(const std::string& stra_name, int stra_id, const std::string& trading_date,const std::string& dir,uint32_t md,uint32_t td):
            Strategy(stra_name,stra_id,trading_date,dir,md,td)
            {}

            std::vector<std::string> subscribe_instruments() override;

             //运行前
            virtual void pre_start(Context_ptr context) override;

            //行情数据更新回调
            //@param quote             行情数据
            virtual void on_quote(Context_ptr context, const common::Quote &quote) override;

            // //订单信息更新回调
            // //@param order             订单信息数据
            virtual void on_order(Context_ptr context, common::Order *order) override;

            virtual void on_mm_quote(Context_ptr context, const common::mm_quote* mmq) override;

            virtual void on_trade(Context_ptr context, const common::Trade& trader) override;
        private:
            bool order_empty();

            void cancel_orders(Context_ptr context);

            void cancel_oneway_pending_orders(Context_ptr context);

            void cancel_doubleway_pending_orders(Context_ptr context);

            std::map<uint64_t,const common::mm_quote*> doubleway_pending_orders;
            std::map<uint64_t, common::Order*> oneway_pending_orders;

        };
    } // namespace strategy
    
} // namespace magic_matrix



#endif