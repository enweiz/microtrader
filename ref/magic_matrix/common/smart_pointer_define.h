#ifndef MAGIC_MATRIX_SMART_POINTER_H
#define MAGIC_MATRIX_SMART_POINTER_H
#include <memory>

#define DECLARE_PTR(X) typedef std::shared_ptr<X> X##_ptr;   /** define smart ptr */
#define FORWARD_DECLARE_PTR(X) class X; DECLARE_PTR(X)      /** forward defile smart ptr */


#endif