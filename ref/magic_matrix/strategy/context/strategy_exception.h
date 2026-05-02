#ifndef MAGIC_MATRIX_EXCEPTION_H
#define MAGIC_MATRIX_EXCEPTION_H
#include <exception>
#include <iostream>
using namespace std;

class EmptyException: public exception {
public:
    EmptyException(std::string src) {
        source = src;
    }

    const char* what()const throw()//#1     
    {   
        std::string error_msg = "ERROR! " + source + " can't be empty";
        return error_msg.data();    
    }        
private:
    std::string source;
};
#endif // MAGIC_MATRIX_EXCEPTION_H