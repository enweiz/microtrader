#ifndef MAGIC_MATRIX_JSONPARSER_H
#define MAGIC_MATRIX_JSONPARSER_H

#include <jsoncpp/json/json.h>

namespace magic_matrix
{
    namespace common
    {
        class jsonparser
        {
        public:
            struct Result
            {
                bool success;
                std::string error_msg;
                Json::Value root;
            };
            static Result parse(const std::string& jsonfile);
        };
    }
}

#endif