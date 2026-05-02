#ifndef MAGIC_MATRIX_MONITOR_H
#define MAGIC_MATRIX_MONITOR_H
#include "io_device.h"
#include "msg.h"
#include "context/strategy.h"
#include "nlohmann/json.hpp"
#include "td_contain.h"
#include "mm_time.h"
#include "reader.h"
#include "mm_timer.h"


namespace  magic_matrix
{
    namespace risk
    {
        class monitor
        {
        public:
            static std::unique_ptr<monitor>& create_monitor()
            {
                static std::once_flag instance_created;
                std::call_once(
                    instance_created,
                    [](){ instance_.reset(new monitor);}
                );
                return instance_;
            }

            void start_monitor();
            
        private:
            monitor(){}
            void watch();

            void publish_msg(const event& t)
            {
                try
                {
                    nlohmann::json data;
                    data = t;
                    server_->get_publiser()->publish(data.dump());
                    if (t.etype != MsgType::HeartBeat)
                        SPDLOG_ERROR(data.dump());

                }
                catch(const nlohmann::detail::type_error& err)
                {
                    SPDLOG_ERROR("to json failed,the reasion is {}",err.what());
                }
            }

            static std::unique_ptr<monitor> instance_;
            common::Reader reader_;
            std::thread monitor_thread_;
            socket::io_device_master_ptr server_; 
            common::mm_timer timer_;

        };
    } // namespace risk
    
} // namespace  magic_matrix

#endif