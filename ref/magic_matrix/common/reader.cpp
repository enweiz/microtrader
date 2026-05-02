#include "reader.h"
#include "mm_log.h"
#include "writer.h"

using namespace magic_matrix::common;


bool Reader::subscribe(const std::string& writer_name)
{
    RBreader<event> rbreader;
    rbreader.reader = nullptr;
    auto writer = Writer::get_writer(writer_name);
    if (writer.writer != nullptr)
    {
        rbreader.reader = writer.writer;
        rbreader.index = 0;
        rbreader.item_num = (uint32_t)writer.writer->ring_size;
        reader_.push_back(rbreader);
    }
    else
    {
        SPDLOG_ERROR("subscribe {} writer failed",writer_name);
    }
    
    return rbreader.reader != nullptr;
}

bool Reader::subscribe(const std::vector<std::string>& writer_name)
{
    bool res{true};
    for(const auto& name:writer_name)
    {
        res = res & subscribe(name);
    }
    return res;
}

std::vector<event*>& Reader::read_data(bool sort)
{
    event_lists_.clear();
    for(auto& r:reader_)
    {   
        auto tmp = r.reader->sequence.m_sequence;
        if(tmp <= r.index)
        {
            r.index = tmp;
        }
        else
        {
            for(auto i=r.index+1;i<=tmp;++i)
            {
                auto event = r.reader->get_by_sequence(i);              
                event_lists_.push_back(event);
            }
            r.index = tmp;
        }
        
    }
    if (sort and !event_lists_.empty())
    {
        // event_lists_.sort([](const event* le, const event* re) {
        //     return le->gen_time < re->gen_time;
        // });
        std::sort(event_lists_.begin(),event_lists_.end(),[](const event* le, const event* re) {
             return le->gen_time < re->gen_time;
        });   
    }  
   
    return event_lists_;
}