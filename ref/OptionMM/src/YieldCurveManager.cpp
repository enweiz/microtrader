#include <algorithm>
#include <sstream>
#include <set>

#include "YieldCurveManager.h"
#include "InstrumentManager.h"
#include "functions.h"

using namespace std;

void YieldCurveClass::setYieldCurvePoint(int dayT, double rate)
{
	for (int i = 0; i < yieldCurvePointsNum; ++i)
	{
		//修改老点
		if (yieldCurve[i].dayT == dayT)
		{
			yieldCurve[i].rate = rate;
			return;
		}
	}

	//添加新点
	if (yieldCurvePointsNum < MAX_YIELD_CURVES_POINTS_NUM)
	{
		yieldCurve[yieldCurvePointsNum++] = { dayT, rate };
		selfsort();
	}
	return;
}

void YieldCurveClass::selfsort()
{
	std::sort(yieldCurve.begin(), yieldCurve.begin() + yieldCurvePointsNum, YieldCurveClass::CompareYieldCurvePoint);
	return;
}

void YieldCurveClass::deleteYieldCurvePoint(int dayT)
{
	for (int i = 0; i < yieldCurvePointsNum; ++i)
	{
		if (yieldCurve[i].dayT == dayT)
		{
			std::copy(&yieldCurve + i + 1, &yieldCurve + yieldCurvePointsNum, &yieldCurve + i);
			--yieldCurvePointsNum;
			return;
		}
	}
	return;
}

double YieldCurveClass::getR(int dayT)
{
	if (yieldCurvePointsNum == 0)
	{
		return DEFAULT_RATE;
	}

	int t0 = yieldCurve[0].dayT;
	double r0 = yieldCurve[0].rate;

	if (dayT <= t0)
	{
		return r0;
	}

	for (int i = 1; i < yieldCurvePointsNum; ++i)
	{
		if (yieldCurve[i].dayT < dayT)
		{
			t0 = yieldCurve[i].dayT;
			r0 = yieldCurve[i].rate;
		}
		else
		{
			int t1 = yieldCurve[i].dayT;
			double r1 = yieldCurve[i].rate;
			return (r0 * (t1 - dayT) + r1 * (dayT - t0)) / (t1 - t0);
		}
	}
	return r0;
}


YieldCurveManager::YieldCurveManager() : _isInitialized(false)
{
	_logger = log4cplus::Logger::getInstance("YieldCurveManager");
	setupMessageProcessor();
}

YieldCurveManager& YieldCurveManager::getInstance()
{
	static YieldCurveManager instance;
	return instance;
}

bool YieldCurveManager::initialize(MessagingService* messagingService_)
{
	bool result = false;
	try
	{
		bool availableflags[MAX_YIELD_CURVES_NUM] = { false };
		int curvesid = 0;//实际上这个是标记最大id的，目前的机制是只通过置isAvailable来假删除
		auto yieldcurves = DatabaseManager::getInstance().queryAllYieldCurves();

		//这个操作是考虑如果有在系统运行中因某种情况需要把内存中收益率曲线还原为数据库中版本时，把数据库中没有的都置为false
		for (int i = 0; i < MAX_YIELD_CURVES_NUM; ++i)
		{
			_yieldCurveClasses[i].isAvailable = availableflags[i];
		}

		LOG4CPLUS_INFO(_logger, "从数据库读取的收益率曲线，个数：" << to_string(yieldcurves.size()));
		if (yieldcurves.size())
		{
			for (auto& yieldcurve : yieldcurves)
			{
				if (_yieldcurvesnum >= MAX_YIELD_CURVES_NUM)
				{
					LOG4CPLUS_ERROR(_logger, "无法读取数据库中的收益率曲线, 超过最大策略数量" << MAX_STRATEGY_NUM);
				}
				else
				{
					LOG4CPLUS_INFO(_logger, "准备从数据库读取收益率曲线[" << yieldcurve.toString() << "]……");

					auto yieldcurveclass = databaseYieldCurve2YieldCurveClass(yieldcurve);
					string curvename = string(yieldcurveclass.yieldCurveName);
					if (_yieldCurveName2IdMap.find(curvename) == _yieldCurveName2IdMap.end())
					{
						_yieldCurveClasses[yieldcurveclass.yieldCurveId] = yieldcurveclass;
						availableflags[yieldcurveclass.yieldCurveId] = yieldcurveclass.isAvailable;
						curvesid = max(curvesid, yieldcurveclass.yieldCurveId);//标记最大的id
						_yieldCurveName2IdMap[curvename] = yieldcurveclass.yieldCurveId;
					}
					else
					{
						LOG4CPLUS_ERROR(_logger, "从数据库中得到的收益率曲线有重名！其名为" << curvename);
					}
				}
			}
			_yieldcurvesnum = curvesid + 1;
		}
		else
		{
			YieldCurveClass defaultCurve;
			defaultCurve.isAvailable = true;
			STRCPY(defaultCurve.yieldCurveName, "default curve");
			defaultCurve.yieldCurveId = 0;
			defaultCurve.setYieldCurvePoint(-1, DEFAULT_RATE);
			
			addYieldCurve(defaultCurve);
		}

        _consumer->setMessageListener(this);
		LOG4CPLUS_INFO(_logger, "YieldCurveManager初始化完成！");
		result = true;
		_isInitialized = true;
	}
	catch (exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "收益率曲线初始化出现异常.异常信息:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "收益率曲线初始化出现异常！");
	}
	return result;
}

bool YieldCurveManager::addYieldCurve(YieldCurveClass & yieldcurve_)
{
	if (_yieldcurvesnum >= MAX_YIELD_CURVES_NUM)
	{
		return false;
	}

	int newindex = _yieldcurvesnum++;
	yieldcurve_.yieldCurveId = newindex;
	_yieldCurveClasses[newindex] = yieldcurve_;
	_yieldCurveClasses[newindex].selfsort();
	DatabaseYieldCurve databaseyieldcurve = yieldCurveClass2DatabaseYieldCurve(_yieldCurveClasses[newindex]);
	if (DatabaseManager::getInstance().syncInsertYieldCurve(databaseyieldcurve))
	{
		publishYieldCurve(_yieldCurveClasses[newindex]);
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "插入收益率曲线至数据库出现异常，插入失败！");

		_yieldCurveClasses[newindex].isAvailable = false;//姑且还原
		return false;
	}
}

bool YieldCurveManager::updateYieldCurve(YieldCurveClass & yieldcurve_)
{
	//识别非法实例
	if (yieldcurve_.yieldCurveId < 0 || static_cast<size_t>(yieldcurve_.yieldCurveId) >= _yieldcurvesnum)
	{
		return false;
	}

	int index = yieldcurve_.yieldCurveId;
	YieldCurveClass oldclass = _yieldCurveClasses[index];//备份，用于还原
	_yieldCurveClasses[index] = yieldcurve_;//目前id就是其物理地址
	_yieldCurveClasses[index].selfsort();
	DatabaseYieldCurve dbyieldcurve = yieldCurveClass2DatabaseYieldCurve(_yieldCurveClasses[index]);
	if (DatabaseManager::getInstance().syncUpdateYieldCurve(dbyieldcurve))
	{
		publishYieldCurve(_yieldCurveClasses[index]);
		return true;
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "修改收益率曲线至数据库出现异常，更新失败！");

		_yieldCurveClasses[yieldcurve_.yieldCurveId] = oldclass;//姑且还原
		return false;
	}
}

//终极手段，无事莫用
void YieldCurveManager::clearAllYieldCurves()
{
	DatabaseManager::getInstance().clearAllYieldCurves();
}

void YieldCurveManager::setupMessageProcessor()
{
	_session = MessagingService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationS2C.reset(_session->createTopic(SERVER_PUBLISH_TOPIC_NAME));
	_destinationC2S.reset(_session->createQueue(CLIENT_DEMAND_QUEUE_NAME));
	_consumer.reset(_session->createConsumer(_destinationC2S.get(), "Group=" + to_string(SETTING_MESSAGE)));
	_producer.reset(_session->createProducer());
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

void YieldCurveManager::send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_)
{
	try
	{
		_producer->send(dest_.get(), message_.get());
		LOG4CPLUS_INFO(_logger, "Message Sent: " << toString((MapMessage*)message_.get()));
	}
	catch (CMSException const& e)
	{
		LOG4CPLUS_ERROR(_logger, e.what());
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, e.what());
	}
}

void YieldCurveManager::publishYieldCurve(YieldCurveClass const& yieldcurve_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());

	message->setByteProperty("Group", (unsigned char)SETTING_MESSAGE);
	message->setByteProperty("Type", (unsigned char)PUBLISH_YIELD_CURVE);
	toMapMessageOfYieldCurve(yieldcurve_, message);
	_producer->send(_destinationS2C.get(), message.get());
	LOG4CPLUS_INFO(_logger, "Publish Message[" << toString(message.get()) << "]");
}

bool YieldCurveManager::toMapMessageOfYieldCurve(YieldCurveClass const& yieldcurveclass_, std::unique_ptr<cms::MapMessage> &message_)
{
	if (!message_)
	{
		LOG4CPLUS_ERROR(_logger, "生成YieldCurve消息失败，创建的message为空");
		return false;
	}

	message_->setBytes("yieldcurvedata", points2ByteArray(yieldcurveclass_.yieldCurve, yieldcurveclass_.yieldCurvePointsNum));
	message_->setInt("yieldcurvepointsnum", yieldcurveclass_.yieldCurvePointsNum);
	message_->setInt("yieldcurveid", yieldcurveclass_.yieldCurveId);
	message_->setString("yieldcurvename", string(yieldcurveclass_.yieldCurveName));
	message_->setBoolean("isavailable", yieldcurveclass_.isAvailable);

	return true;
}

void YieldCurveManager::handleQueryAllYieldCurvesRequest(cms::MapMessage const* message_)
{
	try
	{
		unique_ptr<Destination> tmpDest(message_->getCMSReplyTo()->clone());
		for (size_t i = 0; i < _yieldcurvesnum; ++i)
		{
			unique_ptr<MapMessage> message(_session->createMapMessage());
			message->setByteProperty("Group", (unsigned char)SETTING_MESSAGE);
			message->setByteProperty("Type", (unsigned char)QUERY_ALL_YIELDCURVES);
			message->setCMSCorrelationID(message_->getCMSMessageID());
			message->setBoolean("IsLast", false);
			toMapMessageOfYieldCurve(_yieldCurveClasses[i], message);
			_producer->send(tmpDest.get(), message.get());
			LOG4CPLUS_INFO(_logger, "Publish All Yield Curves[" << toString(message.get()) << "]");
		}
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)SETTING_MESSAGE);
		message->setByteProperty("Type", (unsigned char)QUERY_ALL_YIELDCURVES);
		message->setCMSCorrelationID(message_->getCMSMessageID());
		message->setBoolean("IsLast", true);
		_producer->send(tmpDest.get(), message.get());
	}
	catch (InvalidDestinationException const& e)
	{
		LOG4CPLUS_WARN(_logger, "TemporaryQueue closed while send yieldcurves snapshot:" << e.what());
	}
}

void YieldCurveManager::handleAddYieldCurveRequest(cms::MapMessage const* message_)
{
	LOG4CPLUS_DEBUG(_logger, "开始添加收益率曲线...");

	YieldCurveClass yieldcurveclass;
	yieldcurveclass.yieldCurvePointsNum = message_->getInt("yieldcurvepointsnum");
	strncpy(yieldcurveclass.yieldCurveName, message_->getString("yieldcurvename").c_str(), CHAR_SMALL_SIZE - 1);
	yieldcurveclass.isAvailable = message_->getBoolean("isavailable");
	vector<YieldCurvePoint> pointsvec;
	splitBytes2Points(message_->getBytes("yieldcurvedata"), pointsvec);
	int i = 0;
	for (auto& point : pointsvec)
	{
		yieldcurveclass.yieldCurve[i++] = point;
	}

	if (_yieldCurveName2IdMap.find(string(yieldcurveclass.yieldCurveName)) == _yieldCurveName2IdMap.end())
	{
		if (!addYieldCurve(yieldcurveclass))
		{
			LOG4CPLUS_ERROR(_logger, "无法添加收益率曲线,收益率曲线数量达到最大值" << MAX_YIELD_CURVES_NUM);
			return;
		}
	}
	else
	{
		LOG4CPLUS_ERROR(_logger, "客户端想要添加的新收益率曲线名已存在！哪里出错了！其名为" << string(yieldcurveclass.yieldCurveName));
		return;
	}
}

void YieldCurveManager::splitBytes2Points(std::vector<unsigned char> const& source_, std::vector<YieldCurvePoint> & target_)
{
	auto sizeT = sizeof(YieldCurvePoint);
	assert(source_.size() % sizeT == 0);
	int nTs = source_.size() / sizeT;
	for (int i = 0; i < nTs; ++i)
	{
		YieldCurvePoint value;
		memcpy(&value, &source_[i * sizeT], sizeT);
		target_.push_back(value);
	}
	return;
}

std::vector<unsigned char> YieldCurveManager::points2ByteArray(std::array<YieldCurvePoint, MAX_YIELD_CURVES_POINTS_NUM> const& array_, unsigned int pointnum)
{
	auto sizeT = sizeof(YieldCurvePoint);
	std::vector<unsigned char> arrayOfBytes(sizeT * pointnum);
	for (size_t i = 0; i< pointnum; ++i)
	{
		const YieldCurvePoint& value = array_[i];
		memcpy(&arrayOfBytes[sizeT * i], &value, sizeT);
	}
	return arrayOfBytes;
}

void YieldCurveManager::handleChangeNameYieldCurveRequest(cms::MapMessage const* mapMessage)
{
	LOG4CPLUS_DEBUG(_logger, "开始修改收益率曲线名称...");

	int changeId = mapMessage->getInt("yieldcurveid");
	if (changeId < 0 || static_cast<size_t>(changeId) >= getYieldCurvesSize())
	{
		LOG4CPLUS_ERROR(_logger, "客户端想要修改名称的收益率曲线有无效id，其id为" << changeId);
	}
	else
	{
		auto& changecurve = _yieldCurveClasses[changeId];
		strncpy(changecurve.yieldCurveName, mapMessage->getString("yieldcurvename").c_str(), CHAR_SMALL_SIZE - 1);
		if (!updateYieldCurve(_yieldCurveClasses[changeId]))
		{
			LOG4CPLUS_ERROR(_logger, "无法更新收益率曲线，无效的id" << changecurve.yieldCurveId);
		}
	}
}

void YieldCurveManager::handleUpdateYieldCurveRequest(cms::MapMessage const* message_)
{
	LOG4CPLUS_DEBUG(_logger, "开始更新收益率曲线...");

	YieldCurveClass ycclass;
	ycclass.yieldCurveId = message_->getInt("yieldcurveid");
	ycclass.yieldCurvePointsNum = message_->getInt("yieldcurvepointsnum");
	ycclass.isAvailable = message_->getBoolean("isavailable");
	strncpy(ycclass.yieldCurveName, message_->getString("yieldcurvename").c_str(), CHAR_SMALL_SIZE - 1);
	vector<YieldCurvePoint> pointsvec;
	splitBytes2Points(message_->getBytes("yieldcurvedata"), pointsvec);
	int i = 0;
	for (auto& point : pointsvec)
	{
		ycclass.yieldCurve[i++] = point;
	}

	string dataname = string(ycclass.yieldCurveName);
	LOG4CPLUS_DEBUG(_logger, "客户端发送来更新请求，其内容为：name=" << dataname << "|id=" << ycclass.yieldCurveId << "|isavailable=" << (ycclass.isAvailable ? "Y" : "N"));

	//客户端默认id为-1，此时变为插入曲线
	if (ycclass.yieldCurveId == -1)
	{
		if (_yieldCurveName2IdMap.find(dataname) != _yieldCurveName2IdMap.end())
		{
			LOG4CPLUS_ERROR(_logger, "客户端想要插入的收益率曲线名已存在，其名为" << dataname);
		}
		else
		{
			if (addYieldCurve(ycclass))
			{
				_yieldCurveName2IdMap[dataname] = _yieldcurvesnum - 1;
			}
			else
			{
				LOG4CPLUS_ERROR(_logger, "无法插入收益率曲线，无效的id" << ycclass.yieldCurveId);
			}
		}
	}
	else
	{
		if (_yieldCurveName2IdMap.find(string(ycclass.yieldCurveName)) == _yieldCurveName2IdMap.end())
		{
			//LOG4CPLUS_ERROR(_logger, "客户端想要更新的收益率曲线名不存在，其名为" << string(ycclass.yieldCurveName));
			string oldname = string(_yieldCurveClasses[ycclass.yieldCurveId].yieldCurveName);
			_yieldCurveName2IdMap[dataname] = ycclass.yieldCurveId;//加入新名索引
			auto it = _yieldCurveName2IdMap.find(oldname);
			if (it == _yieldCurveName2IdMap.end())
			{
				LOG4CPLUS_ERROR(_logger, "发生了理论上不可能的事，有已知曲线名不在map中，其名为" << oldname);
			}
			else
			{
				_yieldCurveName2IdMap.erase(it);//删掉旧名索引
			}
		}
		
		if (!updateYieldCurve(ycclass))
		{
			LOG4CPLUS_ERROR(_logger, "无法更新收益率曲线，无效的id" << ycclass.yieldCurveId);
		}
	}
}

void YieldCurveManager::onMessage(Message const* message_)
{
	LOG4CPLUS_INFO(_logger, "Get Message: " << toString(message_));
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case QUERY_ALL_YIELDCURVES:
		handleQueryAllYieldCurvesRequest(mapMessage);
		break;
	case ADD_YIELDCURVE:
		handleAddYieldCurveRequest(mapMessage);
		break;
	case UPDATE_YIELDCURVE:
		handleUpdateYieldCurveRequest(mapMessage);
		break;
	case CHANGE_NAME_YIELDCURVE:
		handleChangeNameYieldCurveRequest(mapMessage);
		break;
	default:
		break;
	}
}

YieldCurveClass YieldCurveManager::databaseYieldCurve2YieldCurveClass(DatabaseYieldCurve databaseyieldcurve_)
{
	YieldCurveClass yieldcurveclass;
	yieldcurveclass.yieldCurveId = databaseyieldcurve_.yieldCurveId;
	yieldcurveclass.yieldCurvePointsNum = databaseyieldcurve_.yieldCurvePointsNum;
	yieldcurveclass.isAvailable = databaseyieldcurve_.isAvailable;
	strncpy(yieldcurveclass.yieldCurveName, databaseyieldcurve_.yieldCurveName.c_str(), CHAR_SMALL_SIZE - 1);

	stringstream ss{ databaseyieldcurve_.parameters };

	const char delimeter1 = INNER_LEVEL_1_DELIMINATOR;
	const char delimeter2 = INNER_LEVEL_3_DELIMINATOR;

	int i = 0;
	while (ss)
	{
		string pointstr;
		getline(ss, pointstr, delimeter1);
		if (!pointstr.size())
		{
			break;
		}

		YieldCurvePoint point;
		stringstream pointss{ pointstr };
		string daystr;
		getline(pointss, daystr, delimeter2);
		point.dayT = stoi(daystr);
		string ratestr;
		getline(pointss, ratestr, delimeter2);
		point.rate = stod(ratestr);

		yieldcurveclass.yieldCurve[i++] = point;
	}

	return yieldcurveclass;
}

DatabaseYieldCurve YieldCurveManager::yieldCurveClass2DatabaseYieldCurve(YieldCurveClass yieldcurveclass_)
{
	DatabaseYieldCurve databaseyieldcurve;
	databaseyieldcurve.yieldCurveId = yieldcurveclass_.yieldCurveId;
	databaseyieldcurve.yieldCurvePointsNum = yieldcurveclass_.yieldCurvePointsNum;
	databaseyieldcurve.isAvailable = yieldcurveclass_.isAvailable;
	databaseyieldcurve.yieldCurveName = string(yieldcurveclass_.yieldCurveName);

	stringstream ss;
	const char delimeter1 = INNER_LEVEL_1_DELIMINATOR;
	const char delimeter2 = INNER_LEVEL_3_DELIMINATOR;
	for (int i = 0; i < yieldcurveclass_.yieldCurvePointsNum; ++i)
	{
		ss << yieldcurveclass_.yieldCurve[i].dayT << delimeter2
			<< yieldcurveclass_.yieldCurve[i].rate << delimeter1;
	}
	databaseyieldcurve.parameters = ss.str();

	return databaseyieldcurve;
}

YieldCurveClass* YieldCurveManager::getYieldCurvebyId(int yieldcurveId_)
{
	return &(_yieldCurveClasses[0]) + yieldcurveId_;
}

const size_t YieldCurveManager::getYieldCurvesSize()
{
	return _yieldcurvesnum;
}

int YieldCurveManager::getYieldCurveByName(std::string curvename)
{
	auto it = _yieldCurveName2IdMap.find(curvename);
	if (it != _yieldCurveName2IdMap.end())
	{
		return _yieldCurveName2IdMap[curvename];
	}
	else
	{
		return -1;
	}
}

void YieldCurveManager::applyToInstrument(const vector<string> &instrumentIds_, YieldCurveClass* yieldcurveclass_)
{
	auto instruments = InstrumentManager::getInstance().getInstruments();
	auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
	for (auto& instrumentId : instrumentIds_)
	{
		auto index = hashInstrumentId(instrumentId);
		if (index < 0 || index >= instrumentsSize)
		{
			LOG4CPLUS_ERROR(_logger, "无法应用收益率曲线，未知的合约代码" << instrumentId);
			continue;
		}
		auto& instrument = instruments[index];
		instrument.pYieldCurveClass = yieldcurveclass_;
	}
}
