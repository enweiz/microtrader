#ifndef MAGIC_MATRIX_BACKTEST_CONTEXT_H
#define MAGIC_MATRIX_BACKTEST_CONTEXT_H

#include "context/context.h"

namespace magic_matrix
{
    namespace td
    {
        namespace backtest
        {
            class TraderBT;

            class BackTestContext:public magic_matrix::strategy::Context
            {
                public:
                    BackTestContext(const magic_matrix::strategy::Strategy_ptr& strategy);
                    //报单
                    uint64_t insert_order(const magic_matrix::common::Instrument& instrument, int qty, double price,magic_matrix::common::OrderOpenClose::type oc, magic_matrix::common::PriceType::type pt,char * user_define = nullptr) override;

                    void cancel_oneway_order(uint64_t id) override;

                    //双边报单
                    uint64_t insert_mm_quote_order(const common::Instrument & instrument, double bidprice, int bidquantity, double askprice, int askquantity,
                            common::OrderOpenClose::type bidopenClose, common::OrderOpenClose::type askopenClose, char* fqr_id = nullptr) override;

                    //取消双边报单
                    void cancel_mm_quote_order(uint64_t qid) override;

                private:
                    TraderBT* td_source_;
                    std::map<std::string, uint64_t> qids_;   //保存所有品种双边报价的单号
                };

                DECLARE_PTR(BackTestContext)
            }
        

    }
}

#endif