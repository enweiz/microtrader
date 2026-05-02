#ifndef MAGIC_MATRIX_BOOK_H
#define MAGIC_MATRIX_BOOK_H

#include <vector>
#include <string>
#include <unordered_map>

#include "smart_pointer_define.h"
#include "msg.h"




namespace magic_matrix
{
    namespace oms
    {
        class BookContext
        {
        public:
            void add_to_book(const std::vector<std::string> instruments);

            void update_pos(const common::Position& pos);

            void update_pnl(const common::Trade& trade);
            
            void update_quote(const common::Quote& quote);

            bool in_book(const std::string& instrument);

            double com_pnl(const std::string& instrument);

            double com_pnl();

            common::Position& get_position_by_instrument(const std::string& instrument)
            {
                return positions_[instrument];
            }

        private:
            std::vector<std::string> book_;
            std::unordered_map<std::string,common::Instrument*> book_instruments_;
            std::unordered_map<std::string,common::Quote> latest_quotes_;
            std::unordered_map<std::string,common::Position> positions_;
        };

        DECLARE_PTR(BookContext)
    } // namespace oms
    
}
#endif