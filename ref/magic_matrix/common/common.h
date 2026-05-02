//
// Created by YangLei on 2020-01-23.
//
#ifndef MAGIC_MATRIX_COMMON_H
#define MAGIC_MATRIX_COMMON_H
#define NOMINMAX
#include <cmath>
#include <string>
#include <algorithm>
#include <locale>
#include <codecvt>
#include "data_type.h"

#define REGION_CN "CN"
#define REGION_HK "HK"
#define EXCHANGE_SSE "SSE"
#define EXCHANGE_SZE "SZE"
#define EXCHANGE_SHFE "SHFE"
#define EXCHANGE_DCE "DCE"
#define EXCHANGE_CZCE "CZCE"
#define EXCHANGE_CFFEX "CFFEX"
#define EXCHANGE_INE "INE"

#define SOURCE_SIM "sim"
#define SOURCE_CTP "ctp"
#define SOURCE_XTP "xtp"

#define EPSILON (1e-6)
#define DOUBLEMAX (1e16) // һ����, 2018��A������ֵ����50����

#define RTE_CACHE_LINE_SIZE 64
#ifdef __linux__
#define __rte_cache_aligned __attribute__((aligned(RTE_CACHE_LINE_SIZE)))
#else
#define __rte_cache_aligned 
#endif

#ifndef __linux__
#define GB_ENCODING_NAME "zh-CN"
#else
#include <pthread.h>
#include <errno.h>
#include <cstring>
#include <unistd.h>
#define GB_ENCODING_NAME "zh_CN.GB18030"
#endif

template<class Facet>
struct deletable_facet : Facet
{
	template<class ...Args>
	deletable_facet(Args &&...args) : Facet(std::forward<Args>(args)...)
	{}

	~deletable_facet()
	{}
};
typedef deletable_facet<std::codecvt_byname<wchar_t, char, std::mbstate_t>> codec_facet_t;


namespace magic_matrix
{
	namespace common
	{
		const int INSTRUMENT_ID_LEN = 32;
		const int PRODUCT_ID_LEN = 32;
		const int DATE_LEN = 11;
		const int CURRENCY_LEN = 5;
		const int EXCHANGE_ID_LEN = 16;
		const int ACCOUNT_ID_LEN = 32;
		const int CLIENT_ID_LEN = 32;
		const int EXEC_ID_LEN = 32;
		const int SOURCE_ID_LEN = 16;
		const int BROKER_ID_LEN = 32;
		const int ERROR_MSG_LEN = 81;
		const int FORQUOTESYSID_LEN = 21;

		const int MAX_STRATEGY_NAME_LEN = 128;
		const int MAX_STRATEGY_NUM = 128;
		const int MAX_STRATEGY_DIR_LEN = 256;
		const int TIME_LEN = 9;

#ifdef __linux__
#define unlikely(x) __builtin_expect(!!(x), 0)
#define likely(x) __builtin_expect(!!(x), 1)
#else
#define unlikely(x) x
#define likely(x) x
#endif

		
		inline bool is_greater(double x, double y)
		{
			return std::isgreater(x - y, EPSILON);
		}

		inline bool is_less(double x, double y)
		{
			return std::isless(x - y, EPSILON * -1);
		}

		inline bool is_equal(double x, double y)
		{
			return std::abs(x - y) <= EPSILON * std::abs(x);
		}

		inline bool is_greater_equal(double x, double y)
		{
			return is_greater(x, y) || is_equal(x, y);
		}

		inline bool is_less_equal(double x, double y)
		{
			return is_less(x, y) || is_equal(x, y);
		}

		inline bool is_zero(double x)
		{
			return is_equal(x, 0.0);
		}

		inline bool is_too_large(double x)
		{
			return is_greater(x, DOUBLEMAX);
		}

		inline bool is_valid_price(double price)
		{
			return !is_less_equal(price, 0.0) && !is_too_large(price);
		}

		inline double rounded(double x, int n)
		{
			if (is_too_large(x) || is_zero(x) || is_too_large(std::abs(x)))
			{
				return 0.0;
			}
			else
			{
				char out[64];
				double xrounded;
				sprintf(out, "%.*f", n, x);
				xrounded = strtod(out, 0);
				return xrounded;
			}
		}

		inline bool string_equals(const std::string &s1, const std::string &s2)
		{
			return std::strcmp(s1.c_str(), s2.c_str()) == 0;
		}

		inline bool string_equals_n(const std::string &s1, const std::string &s2, size_t l)
		{
			return std::strncmp(s1.c_str(), s2.c_str(), l) == 0;
		}

		inline bool endswith(const std::string& str, const std::string& suffix)
		{
			return str.size() >= suffix.size() && 0 == str.compare(str.size() - suffix.size(), suffix.size(), suffix);
		}

		inline bool startswith(const std::string& str, const std::string& prefix)
		{
			return str.size() >= prefix.size() && 0 == str.compare(0, prefix.size(), prefix);
		}

		inline void to_upper(std::string& data)
		{
			std::for_each(data.begin(), data.end(), [](char & c){
				c = ::toupper(c);
			});
		}

		inline std::string to_upper_copy(const std::string& data)
		{
			std::string rtn = data;
			to_upper(rtn);
			return rtn;
		}

		inline void to_lower(std::string& data)
		{
			std::for_each(data.begin(), data.end(), [](char & c){
				c = ::tolower(c);
			});
		}

		inline std::string to_lower_copy(const std::string& data)
		{
			std::string rtn = data;
			to_lower(rtn);
			return rtn;
		}

		inline bool is_final_status(const  OrderStatus& status)
		{
			switch (status)
			{
			case OrderStatus::Reject:
			case OrderStatus::Exec:
			case OrderStatus::PExec_Cancel:
			case OrderStatus::Cancel:
				return true;
			default:
				return false;
			}
		}

		inline bool is_order_close(OrderOpenClose::type oc)
		{
			if (oc == OrderOpenClose::Close || oc == OrderOpenClose::CloseToday || oc == OrderOpenClose::CloseYesterday)
				return true;
			return false;
		}

		inline bool is_reverse_repurchase(const std::string &instrument_id, const std::string &exchange_id)
		{
			return (string_equals_n(instrument_id, "204", 3) && string_equals(exchange_id, EXCHANGE_SSE)) || (string_equals_n(instrument_id, "1318", 4) && string_equals(exchange_id, EXCHANGE_SZE));
		}

		inline double get_reverse_repurchase_commission_rate(const std::string &instrument_id)
		{
			if (string_equals(instrument_id, "204001") || string_equals(instrument_id, "131810"))
			{
				return 0.00001;
			}
			else if (string_equals(instrument_id, "204002") || string_equals(instrument_id, "131811"))
			{
				return 0.00002;
			}
			else if (string_equals(instrument_id, "204003") || string_equals(instrument_id, "131800"))
			{
				return 0.00003;
			}
			else if (string_equals(instrument_id, "204004") || string_equals(instrument_id, "131809"))
			{
				return 0.00004;
			}
			else if (string_equals(instrument_id, "204007") || string_equals(instrument_id, "131801"))
			{
				return 0.00005;
			}
			else if (string_equals(instrument_id, "204014") || string_equals(instrument_id, "131802"))
			{
				return 0.00010;
			}
			else if (string_equals(instrument_id, "204029") || string_equals(instrument_id, "131803"))
			{
				return 0.00020;
			}
			else if (string_equals(instrument_id, "204091") || string_equals(instrument_id, "131805"))
			{
				return 0.00030;
			}
			else if (string_equals(instrument_id, "204182") || string_equals(instrument_id, "131806"))
			{
				return 0.00030;
			}
			else
			{
				return 0.0;
			}
		}

		inline int get_reverse_repurchase_expire_days(const std::string &instrument_id)
		{
			if (string_equals(instrument_id, "204001") || string_equals(instrument_id, "131810"))
			{
				return 1;
			}
			else if (string_equals(instrument_id, "204002") || string_equals(instrument_id, "131811"))
			{
				return 2;
			}
			else if (string_equals(instrument_id, "204003") || string_equals(instrument_id, "131800"))
			{
				return 3;
			}
			else if (string_equals(instrument_id, "204004") || string_equals(instrument_id, "131809"))
			{
				return 4;
			}
			else if (string_equals(instrument_id, "204007") || string_equals(instrument_id, "131801"))
			{
				return 7;
			}
			else if (string_equals(instrument_id, "204014") || string_equals(instrument_id, "131802"))
			{
				return 14;
			}
			else if (string_equals(instrument_id, "204029") || string_equals(instrument_id, "131803"))
			{
				return 28;
			}
			else if (string_equals(instrument_id, "204091") || string_equals(instrument_id, "131805"))
			{
				return 91;
			}
			else if (string_equals(instrument_id, "204182") || string_equals(instrument_id, "131806"))
			{
				return 182;
			}
			else
			{
				return 0;
			}
		}

		inline InstrumentType::type get_instrument_type(const std::string &instrument_id, const std::string &exchange_id)
		{
			if (string_equals(exchange_id, EXCHANGE_SSE))
			{
				if (startswith(instrument_id, "00"))
				{
					return InstrumentType::Index;
				}
				else if (startswith(instrument_id, "0"))
				{
					return InstrumentType::Bond;
				}
				else if (startswith(instrument_id, "1"))
				{
					return InstrumentType::Bond;
				}
				else if (startswith(instrument_id, "2"))
				{
					return InstrumentType::Repo;
				}
				else if (startswith(instrument_id, "5"))
				{
					return InstrumentType::Fund;
				}
				else if (startswith(instrument_id, "6"))
				{
					return InstrumentType::Stock;
				}
			}
			else if (string_equals(exchange_id, EXCHANGE_SZE))
			{
				if (startswith(instrument_id, "0"))
				{
					return InstrumentType::Stock;
				}
				else if (startswith(instrument_id, "15") || startswith(instrument_id, "16") || startswith(instrument_id, "18"))
				{
					return InstrumentType::Fund;
				}
				else if (startswith(instrument_id, "1"))
				{
					return InstrumentType::Bond;
				}
				else if (startswith(instrument_id, "30"))
				{
					return InstrumentType::Stock;
				}
			}
			else if (string_equals(exchange_id, EXCHANGE_DCE) || string_equals(exchange_id, EXCHANGE_SHFE) || string_equals(exchange_id, EXCHANGE_CFFEX) || string_equals(exchange_id, EXCHANGE_CZCE) || string_equals(exchange_id, EXCHANGE_INE))
			{
				return InstrumentType::Future;
			}
			return InstrumentType::Undef;
		}

		inline std::string str_from_instrument_type(InstrumentType::type type)
		{
			switch (type)
			{
			case InstrumentType::Undef:
				return "Undef";
			case InstrumentType::Stock:
				return "Stock";
			case InstrumentType::Future:
				return "Future";
			case InstrumentType::Futurespread:
				return "Futurespread";
			case InstrumentType::Bond:
				return "Bond";
			case InstrumentType::Option:
				return "Option";
			case InstrumentType::Fund:
				return "Fund";
			case InstrumentType::Call:
				return "Call";
			case InstrumentType::Put:
				return "Put";
			case InstrumentType::Index:
				return "Index";
			case InstrumentType::Repo:
				return "Repo";
			default:
				return "Unknown";
			}
		}

		inline std::string get_instrument_product(const char *instrument_id)
		{
			std::string product = "";
			int i = 0;
			while (instrument_id[i] != 0)
			{
				if (instrument_id[i] < '0' || instrument_id[i] > '9')
				{
					product.push_back(instrument_id[i]);
				}
				++i;
			}
			return product;
		}


		inline std::string get_exchange_id_from_future_instrument_id(const std::string &instrument_id)
		{
			std::size_t found = instrument_id.find_first_of("0123456789");
			std::string product = instrument_id.substr(0, found);
			std::transform(product.begin(), product.end(), product.begin(), ::tolower);
			if (product == "c" || product == "cs" || product == "a" || product == "b" || product == "m" || product == "y" ||
				product == "p" || product == "fb" || product == "bb" || product == "jd" || product == "l" || product == "v" ||
				product == "pp" || product == "j" || product == "jm" || product == "i" || product == "eg")
			{
				return EXCHANGE_DCE;
			}
			else if (product == "sr" || product == "cf" || product == "pm" || product == "wh" || product == "ri" || product == "lr" ||
				product == "jr" || product == "rm" || product == "rs" || product == "rs" || product == "rm" || product == "oi" ||
				product == "cy" || product == "ta" || product == "ma" || product == "fg" || product == "sf" || product == "sm")
			{
				return EXCHANGE_CZCE;
			}
			else if (product == "cu" || product == "al" || product == "zn" || product == "pb" || product == "ni" || product == "sn" ||
				product == "au" || product == "ag" || product == "rb" || product == "wr" || product == "hc" || product == "fu" ||
				product == "bu" || product == "ru" || product == "sp")
			{
				return EXCHANGE_SHFE;
			}
			else if (product == "if" || product == "ic" || product == "ih" || product == "tf" || product == "tf" || product == "t")
			{
				return EXCHANGE_CFFEX;
			}
			else if (product == "sc")
			{
				return EXCHANGE_INE;
			}
			else
			{
				return "";
			}
		}

		inline std::string get_exchange_id_from_stock_instrument_id(const std::string &instrument_id)
		{
			int code = atoi(instrument_id.c_str());
			int head3 = code / 1000;
			switch (head3)
			{
			case 001:
			case 201:
			case 100:
			case 110:
			case 120:
			case 129:
			case 310:
			case 500:
			case 600:
			case 601:
			case 700:
			case 701:
			case 710:
			case 720:
			case 730:
			case 735:
			case 737:
			case 900:
				return EXCHANGE_SSE;
			default:
				return EXCHANGE_SZE;
			}
		}

		struct cmp_str
		{
			inline bool operator()(char const *a, char const *b)
			{
				return std::strcmp(a, b) < 0;
			}
		};

		struct BKDR_Hash_Compare
		{
			static size_t hash(const char* x)
			{
				unsigned int seed = 131; // the magic number, 31, 131, 1313, 13131, etc.. orz..
				size_t h = 0;
				unsigned char *p = (unsigned char *)x;
				while (*p)
				{
					h = h * seed + (*p++);
				}
				return h;
			}

			static bool equal(const char *x, const char* y)
			{
				return strcmp(x, y) == 0;
			}
		};

		struct MyHashCompare
		{
			static size_t hash(const char* x)
			{
				size_t h = 0;
				for (const char* s = x; *s; ++s)
				{
					h = (h * 17) ^ *s;
				}
				return h;
			}

			static bool equal(const char *x, const char* y)
			{
				return strcmp(x, y) == 0;
			}
		};

		inline std::string gbk2utf8(const std::string &str)
		{
#ifdef __linux__
			std::wstring_convert<codec_facet_t> cv_gb(new codec_facet_t(GB_ENCODING_NAME));
			std::wstring_convert<std::codecvt_utf8<wchar_t>> cv_utf8;
			return cv_utf8.to_bytes(cv_gb.from_bytes(str));
#else     
			return str;
#endif
		}

		inline void bind_cpu_core(int core)
		{
#ifdef __linux__
			cpu_set_t mask;
			cpu_set_t get;
			CPU_ZERO(&mask);
			CPU_SET(core, &mask);
			int num = sysconf(_SC_NPROCESSORS_CONF);
			if (pthread_setaffinity_np(pthread_self(), sizeof(mask), &mask) < 0) //�����׺���
			{
				fprintf(stderr, "set thread affinity failed\n");
			}
			CPU_ZERO(&get);
			if (pthread_getaffinity_np(pthread_self(), sizeof(get), &get) < 0)
			{
				fprintf(stderr, "get thread affinity failed\n");
			}
			for (int j = 0; j < num; ++j)
			{
				if (CPU_ISSET(j, &get))
				{
					printf("thread %lu is running in processor %d\n", pthread_self(), j);
				}
			}
#endif
		}

		inline char * strcpy_s(char * strDest,const char * strSrc)  
		{
			if ((NULL==strDest) || (NULL==strSrc)) 
			throw "Invalid argument(s)"; 
			char * strDestCopy = strDest; 
			while ((*strDest++=*strSrc++)!='\0'); 
			return strDestCopy;
		}
	}
}

#endif //WINGCHUN_COMMON_H
