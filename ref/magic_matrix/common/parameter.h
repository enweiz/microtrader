#ifndef MM_PARAMETER_H
#define MM_PARAMETER_H
#include "msg.h"

namespace magic_matrix
{
	namespace common
	{
		struct input_parameter
		{
			input_parameter() :bid_spd(0), ask_spd(0),volume(0),bcoef(1.0f),mrcoef(1.0f)
			{ symbol[0] = 0; }

			common::MsgType::type msg_type;
			char symbol[10];
			double bid_spd;
			double ask_spd;
			int volume;  //close pos vol
			float bcoef;
			float mrcoef;
		};

		inline void to_json(nlohmann::json& j, const common::input_parameter& p)
		{
			j["msg_type"] = p.msg_type;
			j["symbol"] = std::string(p.symbol);
			j["bid_spd"] = p.bid_spd;
			j["ask_spd"] = p.ask_spd;
			j["volume"]  = p.volume;
			j["bcoef"]    = p.bcoef;
			j["mrcoef"]    = p.mrcoef;
		}

		inline void from_json(const nlohmann::json& j, common::input_parameter& p)
		{
			p.msg_type = j["msg_type"];
			strcpy(p.symbol, j["symbol"].get<std::string>().c_str());
			p.bid_spd = j["bid_spd"];
			p.ask_spd = j["ask_spd"];
			p.volume  = j["volume"];
			p.bcoef    = j["bcoef"];
			p.mrcoef    = j["mrcoef"];
		}
	}
};

#endif
