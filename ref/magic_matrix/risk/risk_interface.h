#ifndef MAGIC_MATRIX_RISK_INTERFACE_H
#define MAGIC_MATRIX_RISK_INTERFACE_H
#include "context/strategy.h"

namespace magic_matrix
{
    namespace risk_control
    {
      
        class Risk
        {
        public:
            virtual void React() = 0;

            virtual void Add_to_monitor(strategy::Strategy_ptr strategy) = 0;  

            virtual void monitor() = 0;
        };
        DECLARE_PTR(Risk)
    } // namespace risk

} // namespace magic_matrix


#endif