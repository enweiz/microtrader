#ifndef MAGIC_MATRIX_ROOTCFG_H
#define MAGIC_MATRIX_ROOTCFG_H

#include <jsoncpp/json/json.h>
#include <string>
#include <map>
#include <memory>

namespace magic_matrix
{
    namespace common
    {
        const static std::string SYSTEM_CFG = "system_cfg";

        class RootCfg
        {
        public:
            RootCfg() = delete;

            static void RegisterCfg(const std::string& name,const Json::Value& value);
           
            static Json::Value& GetRootCfg(const std::string& name);
            

        private:
            static std::map<std::string,Json::Value> cfgs_;
        };
    }
}


#endif