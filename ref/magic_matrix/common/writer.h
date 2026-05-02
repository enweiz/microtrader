#ifndef MAGIC_MATRIX_WRITER_H
#define MAGIC_MATRIX_WRITER_H

#include <unordered_map>
#include "msg.h"
#include "mm_log.h"

namespace magic_matrix
{
    namespace common
    {
        const static std::string MD          = "md";
        const static std::string TD          = "td";
        const static std::string RISK        = "risk";
        const static std::string STRATEGY    = "strategy";

        class Writer
        {
        public:
            static RBwriter<event> register_writer(const std::string& name,size_t size)
            {
                RBwriter<event> writer;
                if(writers_.count(name) > 0)
                {
                    writer = writers_[name];
                }
                else
                {
                   
                    writer.item_num = size;
				    long ringsize = sizeof(LockFreeRingBuffer<event>) + size * sizeof(event);
				    writer.writer = (LockFreeRingBuffer<event>*)malloc(ringsize);
				    writer.writer->init(size);

                    writers_[name] = writer;
                }
                return writer;
            }

            static RBwriter<event> get_writer(const std::string& name)
            {
                RBwriter<event> writer;
                if(writers_.count(name) > 0)
                {
                    writer = writers_[name];
                }
                else
                {
                    SPDLOG_CRITICAL("no writer named {} found!",name);
                }

                return writer;
            }


        private:           
            static std::unordered_map<std::string,RBwriter<event>> writers_;
        };
    } // namespace common
    
} // namespace magic_matrix


#endif