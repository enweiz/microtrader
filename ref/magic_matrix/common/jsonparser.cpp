#include "jsonparser.h"
#include <string>
#include <fstream>
#include <boost/filesystem.hpp>

using namespace magic_matrix::common;

jsonparser::Result jsonparser::parse(const std::string &jsonfile)
{
    jsonparser::Result result;
    bool res;
    JSONCPP_STRING errs;
    Json::Value root;
    Json::CharReaderBuilder readerBuilder;
    namespace bf=boost::filesystem;
    bf::path path(jsonfile);
    if (bf::is_regular_file(jsonfile)) {
        std::ifstream in(path.string());
        std::string doc;
        std::getline(in, doc, static_cast<char> EOF);
        std::unique_ptr<Json::CharReader> const jsonReader(readerBuilder.newCharReader());
        res = jsonReader->parse(doc.c_str(), doc.c_str()+doc.length(), &root, &errs);
        if (!res || !errs.empty()) {
            result.error_msg = "parse error";
            result.success = false;
        }
        else
        {
            result.root = root;
            result.success = true;
        }
        
    } else {
        result.error_msg = jsonfile + " is not a file!";
        result.success = false;
    } 
    return result;
}