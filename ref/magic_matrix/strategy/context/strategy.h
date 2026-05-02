//
// Created by Alvin on 2020/6/19.
//

#ifndef MAGIC_MATRIX_STRATEGY_H
#define MAGIC_MATRIX_STRATEGY_H

#include <string>
#include <vector>

#include "smart_pointer_define.h"
#include "msg.h"
#include "context.h"


namespace magic_matrix
{

    namespace strategy
    {
        FORWARD_DECLARE_PTR(Context)
        
        class Strategy
        {
        public:
            explicit Strategy(const std::string& stra_name, int stra_id, const std::string& trading_date,const std::string& dir,uint32_t md,uint32_t td):
            id(stra_id),name(stra_name),strategy_dir(dir),date(trading_date),md_id(md),td_id(td)
            {}

            virtual ~Strategy() = default;


            virtual void init_instrument(const std::string& benchmark, const std::vector<std::string>& market_making) {}

            //获取策略订阅的所有合约
            virtual std::vector<std::string> subscribe_instruments() = 0;

            //运行前
            virtual void pre_start(Context_ptr context)
            {}

            //交易日切换回调
            //@param daytime 交易日
            virtual void on_trading_day(Context_ptr context, int64_t daytime)
            {}

            //行情数据更新回调
            //@param quote             行情数据
            virtual void on_quote(Context_ptr context, const common::Quote &quote)
            {}

            //订单信息更新回调
            //@param order             订单信息数据
            virtual void on_order(Context_ptr context, common::Order *order)
            {}

            //订单成交回报回调
            //@param trade             订单成交数据
            virtual void on_trade(Context_ptr context, const common::Trade &trade)
            {}

            virtual void on_mm_quote(Context_ptr context, const common::mm_quote* mmq)
		    {}

            virtual void terminate(Context_ptr context) 
            {}

            virtual void stop_mm(Context_ptr context)
            {}

            virtual void stop_mm(Context_ptr context, const std::string& instrument_id)
            {}

            virtual void restore(const std::string& instrument_id)
            {}
            
            virtual void restore()
            {}

            virtual void adjust_spd(const std::string& instrument_id, double ask_spd_adjust, double bid_spd_adjust)
            {}

            // note: real time strategy adjustment spread base
            virtual void adjust_base_spd(const std::string& instrument_id,double ask_base_spd,double bid_base_spd)
            {}

            virtual void adjust_drift_coeff(const std::string& instrument_id,double b_coef,double mr_coef)
            {}

            //平仓
            virtual void close_position(Context_ptr context, const std::string instrument_id){}
            //按数量平仓
            virtual void close_position_qty(Context_ptr context, const std::string instrument_id, int qty){}

            //时钟校准
            virtual void syn_time(const common::LoginInfo&)
            {
            }
            
            //自成交流控状态处理
            virtual void on_error_mm_selfclosing(Context_ptr context, const common::mm_quote* mmq)
            {
            }

            virtual void on_error_selfclosing(Context_ptr context,  const common::Order *order)
            {   
            }

            uint32_t id;
            std::string name;
            std::string strategy_dir;
            std::string date;
            uint32_t md_id;
            uint32_t td_id;

        };

        DECLARE_PTR(Strategy)
    }
}
#endif
