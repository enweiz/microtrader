#include "MarketDataSourceMQ.h"
#include <rapidxml.hpp>

using namespace rapidxml;
using namespace cms;
using namespace decaf::lang;
using namespace activemq::core;
using namespace decaf::util::concurrent;
using namespace decaf::util;

MarketDataSourceMQ::MarketDataSourceMQ() :_runningFlag(false)
{
	_logger = log4cplus::Logger::getInstance(stringToTString("MarketDataService"));
	_marketDataLogger = log4cplus::Logger::getInstance(stringToTString("MarketDataRecords"));
}

void MarketDataSourceMQ::startMQ()
{
	try
	{
		LOG4CPLUS_INFO(_logger, "Starting MQ market data...");
		if (_connection != nullptr) stopMQ();
		unique_ptr<ConnectionFactory> connectionFactory(ConnectionFactory::createCMSConnectionFactory(_config.addr));
		_connection = connectionFactory->createConnection();
		_connection->start();
		_connection->setExceptionListener(this);

		// TODO
		// 这里没有使用事务，主要是因为想重用一个session来建立双向通信，故考虑到效率，使用AUTO_ACKNOWLEDGE
		// 如果将来发现GUI发送的COMMAND不可以丢失，那这里须要改成建立两个session
		//_session = _connection->createSession(Session::SESSION_TRANSACTED);
		_session = _connection->createSession(Session::AUTO_ACKNOWLEDGE);

		_destinationMd = _session->createTopic(_config.topic);

		_consumer = _session->createConsumer(_destinationMd);
		_consumer->setMessageListener(this);

		_runningFlag = true;
		_threadDispatch = thread(&MarketDataSourceMQ::doDispatch, this);
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "初始化MQ期权行情时出现异常.异常信息:" << e.getMessage().c_str());
		stopMQ();
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "初始化MQ期权行情时出现异常.异常信息:" << e.what());
		stopMQ();
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "初始化MQ期权行情时出现异常.异常信息:无.");
		stopMQ();
	}
}

void MarketDataSourceMQ::stopMQ()
{
	_runningFlag = false;
	if (_threadDispatch.joinable()) _threadDispatch.join();
	if (_connection != nullptr)
	{
		try
		{
			_connection->close();
		}
		catch (CMSException& e)
		{
			LOG4CPLUS_ERROR(_logger, "无法关闭连接！原因：" << e.getMessage().c_str());
		}
	}
	try
	{
		delete _destinationMd;
		_destinationMd = nullptr;
		delete _consumer;
		_consumer = nullptr;
		delete _session;
		_session = nullptr;
		delete _connection;
		_connection = nullptr;
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "无法释放资源！原因：" << e.getMessage().c_str());
	}
}

int MarketDataSourceMQ::startHQ(const MarketDataConfig& config)
{
	_config = config;

	startMQ();

	return 0;
}

int MarketDataSourceMQ::stopHQ()
{
	stopMQ();

	return 0;
}

int MarketDataSourceMQ::subsMarketData(char* ppInstrumentID[], int nCount)
{
	return 0;
}

int MarketDataSourceMQ::unsubsMarketData(char* ppInstrumentID[], int nCount)
{
	return 0;
}

int MarketDataSourceMQ::subsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	return 0;
}

int MarketDataSourceMQ::unsubsRequestForQuote(char* ppInstrumentID[], int nCount)
{
	return 0;
}

void MarketDataSourceMQ::onMessage(const Message* message)
{
	try
	{
		if (_runningFlag == false) return;
		const TextMessage* textMessage = dynamic_cast<const TextMessage*> (message);

		if (textMessage != nullptr)
		{
			string text = textMessage->getText();
			if (!_messagesToDispatch.enqueue(text))
			{
				LOG4CPLUS_FATAL(_logger, "Lockfree queue failed to allocate memory...");
				assert(false); return;
			}
		}
	}
	catch (CMSException& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端请求时出错！原因：" << e.getMessage());
	}
	catch (exception& ex)
	{
		LOG4CPLUS_ERROR(_logger, "解析客户端请求时出错！原因：" << ex.what());
	}
}

void MarketDataSourceMQ::onException(const CMSException& e AMQCPP_UNUSED)
{
	LOG4CPLUS_ERROR(_logger, "FATAL ERROR！原因：" << e.getMessage().c_str());
	// TODO: SEND OUT
	// 由于采用了failover，所以这里异常发生的概率很低，但如果出了异常，应该将MarketDataService重启
	// 这里没有直接调用stop或restart，因为里面会等待_threadDispatch.join()结束，这就有可能死锁
	// 所以这里的解决方法是先置_runningFlag=false同时logoutMDFront来保证_threadDispatch停止同时停止接收行情，然后手动restart
	// 所以这里还需要有机制告诉客户端MarketDataService已停止，同时需要有机制让客户端能重启MarketDataService
	_runningFlag = false;
	//logoutMdFront();
}

// 行情线程函数
void MarketDataSourceMQ::doDispatch()
{
	while (_runningFlag == true)
	{
		// Only one Consumer
		string text;
		if (_messagesToDispatch.try_dequeue(text))
		{
			dispatch(text);
		}
		// TODO: 是否要等待
		//std::this_thread::sleep_for(std::chrono::microseconds(1));
	}
}

// 从_messagesToDispatch队列中取消息，通过decode消息决定调用各相关handle***Request函数
void MarketDataSourceMQ::dispatch(const string& message_)
{
	try
	{
		xml_document<> doc;
		std::vector<char> messageCharVec(message_.begin(), message_.end());
		messageCharVec.push_back('\0');
		doc.parse<0>(&messageCharVec[0]);
		auto node = doc.first_node();
		if (strcmp(node->name(), "Quot") == 0)
		{
			node = node->first_node();
			if (strcmp(node->name(), "head") != 0)
			{
				throw "行情消息没有head信息.";
			}
			auto recordNum = atoi(node->first_attribute("recordnum")->value());
			node = node->next_sibling()->first_node();
			for (int i = 0; i < recordNum; ++i)
			{
				// TODO: 由于行情订阅推送有时无法只订阅某合约，故此出应作filter
				//       根据Kind(call/put)，ExpDate，Underlying来filter需要的期权行情
				//       根据stkcode来filter需要的期货行情或现货行情
				auto instrumentId = node->first_attribute("stkcode")->value();
				string market = node->first_attribute("marketid")->value();
				if (market == "CCFX") return;

				auto bidPrice1Attr = node->first_attribute("bidprice1");
				if (!bidPrice1Attr) return;
				auto bidPrice1 = atof(bidPrice1Attr->value());

				auto askPrice1Attr = node->first_attribute("askprice1");
				if (!askPrice1Attr) return;
				auto askPrice1 = atof(askPrice1Attr->value());

				auto bidPrice2Attr = node->first_attribute("bidprice2");
				if (!bidPrice2Attr) return;
				auto bidPrice2 = atof(bidPrice2Attr->value());

				auto askPrice2Attr = node->first_attribute("askprice2");
				if (!askPrice2Attr) return;
				auto askPrice2 = atof(askPrice2Attr->value());

				auto bidPrice3Attr = node->first_attribute("bidprice3");
				if (!bidPrice3Attr) return;
				auto bidPrice3 = atof(bidPrice3Attr->value());

				auto askPrice3Attr = node->first_attribute("askprice3");
				if (!askPrice3Attr) return;
				auto askPrice3 = atof(askPrice3Attr->value());

				auto bidPrice4Attr = node->first_attribute("bidprice4");
				if (!bidPrice4Attr) return;
				auto bidPrice4 = atof(bidPrice4Attr->value());

				auto askPrice4Attr = node->first_attribute("askprice4");
				if (!askPrice4Attr) return;
				auto askPrice4 = atof(askPrice4Attr->value());

				auto bidPrice5Attr = node->first_attribute("bidprice5");
				if (!bidPrice5Attr) return;
				auto bidPrice5 = atof(bidPrice5Attr->value());

				auto askPrice5Attr = node->first_attribute("askprice5");
				if (!askPrice5Attr) return;
				auto askPrice5 = atof(askPrice5Attr->value());

				auto lastPriceAttr = node->first_attribute("lastprice");
				if (!lastPriceAttr) return;
				auto lastPrice = atof(lastPriceAttr->value());

				auto bidVolume1Attr = node->first_attribute("bidvolume1");
				if (!bidVolume1Attr) return;
				auto bidVolume1 = atof(bidVolume1Attr->value());

				auto askVolume1Attr = node->first_attribute("askvolume1");
				if (!askVolume1Attr) return;
				auto askVolume1 = atof(askVolume1Attr->value());

				auto bidVolume2Attr = node->first_attribute("bidvolume2");
				if (!bidVolume2Attr) return;
				auto bidVolume2 = atof(bidVolume2Attr->value());

				auto askVolume2Attr = node->first_attribute("askvolume2");
				if (!askVolume2Attr) return;
				auto askVolume2 = atof(askVolume2Attr->value());

				auto bidVolume3Attr = node->first_attribute("bidvolume3");
				if (!bidVolume3Attr) return;
				auto bidVolume3 = atof(bidVolume3Attr->value());

				auto askVolume3Attr = node->first_attribute("askvolume3");
				if (!askVolume3Attr) return;
				auto askVolume3 = atof(askVolume3Attr->value());

				auto bidVolume4Attr = node->first_attribute("bidvolume4");
				if (!bidVolume4Attr) return;
				auto bidVolume4 = atof(bidVolume4Attr->value());

				auto askVolume4Attr = node->first_attribute("askvolume4");
				if (!askVolume4Attr) return;
				auto askVolume4 = atof(askVolume4Attr->value());

				auto bidVolume5Attr = node->first_attribute("bidvolume5");
				if (!bidVolume5Attr) return;
				auto bidVolume5 = atof(bidVolume5Attr->value());

				auto askVolume5Attr = node->first_attribute("askvolume5");
				if (!askVolume5Attr) return;
				auto askVolume5 = atof(askVolume5Attr->value());

				auto marketVolumeAttr = node->first_attribute("donevolume");
				if (!marketVolumeAttr) return;
				auto marketVolume = atof(marketVolumeAttr->value());

				auto marketTurnoverAttr = node->first_attribute("turnover");
				if (!marketTurnoverAttr) return;
				auto marketTurnover = atof(marketTurnoverAttr->value());

				SourceMarketDataDef mktData;

				mktData.instrumentId = string(instrumentId);

				mktData.bidvolumes[0] = bidVolume1;
				mktData.bidvolumes[1] = bidVolume2;
				mktData.bidvolumes[2] = bidVolume3;
				mktData.bidvolumes[3] = bidVolume4;
				mktData.bidvolumes[4] = bidVolume5;

				mktData.bidprices[0] = bidPrice1;
				mktData.bidprices[1] = bidPrice2;
				mktData.bidprices[2] = bidPrice3;
				mktData.bidprices[3] = bidPrice4;
				mktData.bidprices[4] = bidPrice5;

				mktData.askvolumes[0] = askVolume1;
				mktData.askvolumes[1] = askVolume2;
				mktData.askvolumes[2] = askVolume3;
				mktData.askvolumes[3] = askVolume4;
				mktData.askvolumes[4] = askVolume5;

				mktData.askprices[0] = askPrice1;
				mktData.askprices[1] = askPrice2;
				mktData.askprices[2] = askPrice3;
				mktData.askprices[3] = askPrice4;
				mktData.askprices[4] = askPrice5;

				/*
				mktData.lowerLimit = pDepthMarketData->LowerLimitPrice;
				mktData.upperLimit = pDepthMarketData->UpperLimitPrice;

				mktData.preclosePrice = pDepthMarketData->PreClosePrice;
				mktData.presettlePrice = pDepthMarketData->PreSettlementPrice;
				*/
				mktData.lastprice = lastPrice;
				mktData.tradedVolume = marketVolume;
				mktData.turnover = marketTurnover;

				char* flag = node->first_attribute("isstop")->value();

				mktData.tradingStatus = getTradingStatusMQ(market, flag[0]);

				node = node->next_sibling();

				//mktData.lastupdateTime = pDepthMarketData->UpdateTime;

				if (pMdSourceListener)
				{
					pMdSourceListener->onRtnMarketData(mktData);
				}
				LOG4CPLUS_INFO(_marketDataLogger, "MQ:" << mktData.instrumentId << "|" << mktData.askprices[0] << "|" << mktData.bidprices[0] << "|" << mktData.tradedVolume);
			}
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "解析行情字符串出现异常.异常信息：" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "解析行情字符串出现异常.异常信息：无");
	}
}

InstrumentTradingStatus MarketDataSourceMQ::getTradingStatusMQ(string const& market_, char status_)
{
	if (market_.empty()) return InstrumentTradingStatus::Unknown;
	try
	{
		if (market_ == "sh")
		{
			switch (status_)
			{
			case 'P':
				return InstrumentTradingStatus::Halt;
			case 'V':
				return InstrumentTradingStatus::SupervisedStop;
			case 'E':
				return InstrumentTradingStatus::Close;
			case 'B':
				return InstrumentTradingStatus::MidBreak;
			case 'T':
			case 'F':
				return InstrumentTradingStatus::Trading;
			case 'C':
				return InstrumentTradingStatus::OpenAuction;
			case 'U':
				return InstrumentTradingStatus::CloseAuction;
			case 'S':
				return InstrumentTradingStatus::PreStart;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else if (market_ == "sz")
		{
			switch (status_)
			{
			case 'S':
				return InstrumentTradingStatus::PreStart;
			case 'O':
				return InstrumentTradingStatus::OpenAuction;
			case 'T':
				return InstrumentTradingStatus::Trading;
			case 'B':
				return InstrumentTradingStatus::MidBreak;
			case 'C':
				return InstrumentTradingStatus::CloseAuction;
			case 'E':
				return InstrumentTradingStatus::Close;
			case 'V':
				return InstrumentTradingStatus::SupervisedStop;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else if (market_ == "CCFX") // MQ行情中的中金所行情
		{
			switch (status_)
			{
			case 'F':
				return InstrumentTradingStatus::Trading;
			default:
				return InstrumentTradingStatus::Unknown;
			}
		}
		else
		{
			return InstrumentTradingStatus::Unknown;
		}
	}
	catch (const exception& e)
	{
		LOG4CPLUS_ERROR(_logger, "无法获得MQ行情中[market=" << market_ << ",status=" << status_ << "]的交易状态！异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "无法获得MQ行情中[market=" << market_ << ",status=" << status_ << "]的交易状态！");
	}
	return InstrumentTradingStatus::Unknown;
}