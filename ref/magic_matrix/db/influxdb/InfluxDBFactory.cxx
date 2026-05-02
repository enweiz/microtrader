///
/// \author Adam Wegrzynek <adam.wegrzynek@cern.ch>
///

#include "influxdb/InfluxDBFactory.h"
#include <functional>
#include <string>
#include <memory>
#include <map>
#include "UriParser.h"
#include "HTTP.h"
#include "InfluxDBException.h"


namespace influxdb
{

	std::unique_ptr<Transport> withHttpTransport(const http::url& uri) {

		auto influxdb_path = uri.protocol + "://" + uri.host + ":" + std::to_string(uri.port) + uri.path + "?" + uri.search;
		auto transport = std::make_unique<transports::HTTP>(influxdb_path);
		if (!uri.user.empty()) {
			transport->enableBasicAuth(uri.user + ":" + uri.password);
		}

		if (uri.protocol == "https") {
			transport->enableSsl();
		}
		return transport;
	}

	std::unique_ptr<Transport> InfluxDBFactory::GetTransport(std::string url) {
		static const std::map<std::string, std::function<std::unique_ptr<Transport>(const http::url&)>> map = {
		  {"http", withHttpTransport},
		  {"https", withHttpTransport},
		};

		http::url parsedUrl = http::ParseHttpUrl(url);
		if (parsedUrl.protocol.empty()) {
			throw InfluxDBException("InfluxDBFactory::GetTransport", "Ill-formed URI");
		}

		auto iterator = map.find(parsedUrl.protocol);
		if (iterator == map.end()) {
			throw InfluxDBException("InfluxDBFactory::GetTransport", "Unrecognized backend " + parsedUrl.protocol);
		}

		return iterator->second(parsedUrl);
	}

	std::unique_ptr<InfluxDB> InfluxDBFactory::Get(std::string url)
	{
		return std::make_unique<InfluxDB>(InfluxDBFactory::GetTransport(url));
	}

} // namespace influxdb
