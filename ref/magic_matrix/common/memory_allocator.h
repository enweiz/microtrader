#ifndef MAGIC_MATRIX_MEMORY_ALLOCATOR_H
#define MAGIC_MATRIX_MEMORY_ALLOCATOR_H
#include "msg.h"
#include "mm_log.h"

namespace magic_matrix
{
    namespace common
    {
        template<class T>
        class MemoryAllocator
        {
        public:
            MemoryAllocator():circle_size_(0),current_index_(0),address_(nullptr){}

            ~MemoryAllocator()
            {
                if(address_)
                {
                    free(address_);
                }
            };

            bool allocate(size_t size)
            {
                //use malloc temporary
                circle_size_ = size;
                assert(circle_size_ !=0 );
                address_ = (T*)malloc(size*sizeof(T));
                if(!address_)
                {
                    SPDLOG_ERROR("memory allocate failed");
                }
                return address_ != nullptr;
            }

            T* data()
            {
                return static_cast<T*> (address_ + ((current_index_++)%circle_size_));
            }

        private:
            size_t circle_size_;
            size_t current_index_;
            T* address_;
        };

        typedef MemoryAllocator<common::Quote> QuoteAllocator;
        typedef MemoryAllocator<common::Position> PositionAllocator;
        typedef MemoryAllocator<common::Trade> TraderAllocator;
        typedef MemoryAllocator<common::Order> OrderAllocator;
        
    } // namespace common
    
} // namespace magic_matrix



#endif