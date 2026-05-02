#ifndef MAGIC_MATRIX_RUNNER_H
#define MAGIC_MATRIX_RUNNER_H
#include "strategy.h"
#include "reader.h"
#include "writer.h"
#include "io_device.h"
#include "parameter.h"
#include "memory_allocator.h"

#include <string>
#include <unordered_map>


namespace magic_matrix
{
    namespace strategy
    {
    
        class Runner
        {
            public:
              
                virtual ~Runner() = default;

                void add_strategy(const Strategy_ptr& strategy);

                void run();


            protected:              
                virtual void on_start();

                Context_ptr make_context(const Strategy_ptr& strategy);
                
                std::unordered_map<uint32_t,Strategy_ptr> strategies_;
                std::unordered_map<uint32_t,Context_ptr> contexts_;
                common::Reader reader_;
                common::RBwriter<common::event> writer_;

            private:
                std::thread thread_;
                socket::io_device_master_ptr server_;
                std::atomic<bool> running_{ true };
                common::MemoryAllocator<common::input_parameter> allocate_;
                common::mm_timer cmd_timer_;

        };
    } // namespace strategy
    
} // namespace magic_matrix


#endif