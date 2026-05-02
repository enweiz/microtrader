#include "monitor.h"
#include <functional>

using namespace magic_matrix::common;
using namespace magic_matrix::risk;

namespace magic_matrix
{
    namespace risk
    {
        std::unique_ptr<monitor> monitor::instance_;
    }
}

void monitor::start_monitor()
{
    const auto& root  = RootCfg::GetRootCfg(SYSTEM_CFG);
    auto publish_port = root["monitor"]["publish_port"].asInt();
    auto pull_port    = root["monitor"]["pull_port"].asInt();

    server_  = std::make_shared<socket::io_device_master> (true,publish_port,pull_port); 
    monitor_thread_ = std::thread(std::bind(&monitor::watch,this));
    monitor_thread_.detach();
}


//watch system health 
void monitor::watch()
{
    bind_cpu_core(2);

    timer_.setTimer([this]() {
        event e;
        e.etype = MsgType::HeartBeat;
        e.source = thread_type::Monitor;
        e.gen_time = mm_time::now_in_nano();
        publish_msg(e);
    }, timer_type::repeat, 1000, 0);  //5s heartbeat

    //monitor
    reader_.subscribe({MD,TD,RISK,STRATEGY});

    // read quote from ringbuffer
    while(1)
    {
        auto events = reader_.read_data();
        for(const auto& current_event:events)
        {
            auto msg_type = current_event->etype;
            if(msg_type == MsgType::Disconnect || msg_type == MsgType::Crash)
            {
                publish_msg(*current_event);
            }
        }
    }
}