#ifndef MAGIC_MATRIX_ABSTRACT_DATABSE_H
#define MAGIC_MATRIX_ABSTRACT_DATABSE_H

#include <boost/property_tree/ptree.hpp>
#include <boost/algorithm/string.hpp>
#include <vector>

namespace magic_matrix
{
	namespace db
	{
		class abstract_database
		{
		public:
			abstract_database(){};
			abstract_database(const char* connString)
			{
				connString = connString;
			};
			virtual ~abstract_database(){};
			virtual bool init_connection() = 0;
			virtual bool open_database() = 0;
			virtual bool close_databse() = 0;
			virtual std::vector<boost::property_tree::ptree>* get_table(const char* command) = 0;
			virtual char* get_scalar(const char* command) = 0;
			virtual int executeNonQuery(const char* command) = 0;
			virtual int executeTransaction(const char* command) = 0;
			void set_connectString(const char* conS){ connString = conS; };
			static std::string get_item(std::string codes, std::string channel)
			{
				std::vector<std::string> strs;
				boost::split(strs, codes, boost::is_any_of("|"));
				for (std::string& fullcode : strs)
				{
					std::vector<std::string> strs1;
					boost::split(strs1, fullcode, boost::is_any_of("@"));
					if (strs1[1].compare(channel) == 0)
						return strs1[0];

				}
				return "";
			}

		protected:
			std::string connString;
		};




	}
}




#endif