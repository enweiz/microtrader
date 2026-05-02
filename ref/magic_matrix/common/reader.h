#ifndef MAGIC_MATRIX_READER_H
#define MAGIC_MATRIX_READER_H
#include <vector>
#include <list>
#include "msg.h"

namespace magic_matrix
{
    namespace common
    {
        class Reader
        {
        public:
            Reader(){event_lists_.reserve(20);}
            bool subscribe(const std::string& writer_name);
            bool subscribe(const std::vector<std::string>& writer_name);

            std::vector<event*>& read_data(bool sort = false);

        private:
            std::vector<RBreader<event>> reader_;
            std::vector<event*> event_lists_;
        };
        
    } // namespace name
    
}

#endif