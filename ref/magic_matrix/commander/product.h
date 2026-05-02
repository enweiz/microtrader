#ifndef MAGIC_MATRIX_PRODUCT_H
#define MAGIC_MATRIX_PRODUCT_H
#include <string>
#include <vector>
#include <map>

namespace magic_matrix
{
    namespace commander
    {
        enum class Category:int8_t
        {
            All,
            Product,
            Symbol,
            UnKnown
        };

        struct base_parameter
        {
            float bid_base{0.0f};
            float ask_base{0.0f};
        };

        struct spd_parameter
        {
            float bid_spd{0.0f};
            float ask_spd{0.0f};
        };

        struct history_parameter
        {
            base_parameter base;
            spd_parameter spd;
        };

        class product
        {
        public:
            product(){}
            product(const std::string name):product_name(name){}

            void set_market_making_symbols(const std::vector<std::string> symbols);

            std::vector<std::string> get_symbols()
            {
                return makert_making_symbols;
            }

            void save_base_parameter(const std::string& symbol,const base_parameter& base_p)
            {
                auto &hp = histories[symbol];
                hp.base = base_p;
            }

            void save_spd_parameter(const std::string& symbol,const spd_parameter& spd_p)
            {
                auto &hp = histories[symbol];
                hp.spd = spd_p;
            }

            void show() const;
        private:
            std::string product_name;
            std::vector<std::string> makert_making_symbols;
            std::map<std::string,history_parameter> histories;
        };
    } // namespace commander
    
}

#endif