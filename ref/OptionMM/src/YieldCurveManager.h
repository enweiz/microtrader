#pragma once
#include <iostream>
#include <array>
#include <utility>
#include <vector>
#include "ommglobals.h"
#include "MessagingService.h"
#include "DatabaseManager.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"


class YieldCurveClass
{
public:
	YieldCurveClass() {}
	~YieldCurveClass() {}

	int yieldCurveId = 0;
	char yieldCurveName[CHAR_SMALL_SIZE] = { 0 };
	YieldCurve yieldCurve;
	int yieldCurvePointsNum = 0;

	bool isAvailable = false;

	void setYieldCurvePoint(int dayT, double rate);
	void deleteYieldCurvePoint(int dayT);
	double getR(int dayT);
	void selfsort();

private:
	static bool CompareYieldCurvePoint(const YieldCurvePoint& a, const YieldCurvePoint& b) { return a.dayT < b.dayT; }
};


class YieldCurveManager :public cms::MessageListener
{
public:
	static YieldCurveManager& getInstance();
	bool initialize(MessagingService* messagingService_ = &MessagingService::getInstance());

	//单例实现规范
	void operator=(YieldCurveManager const&) = delete;
	YieldCurveManager(YieldCurveManager const&) = delete;

	//YieldCurve
	bool addYieldCurve(YieldCurveClass & yieldcurve_);
	bool updateYieldCurve(YieldCurveClass & yieldcurve_);
	void applyToInstrument(const std::vector<std::string> &instrumentIds_, YieldCurveClass* yieldcurveclass_);
	YieldCurveClass* getYieldCurvebyId(int yieldcurveId_);
	const size_t getYieldCurvesSize();
	int getYieldCurveByName(std::string curvename);

private:
	void setupMessageProcessor();
	void onMessage(Message const* message_);
	void send(std::unique_ptr<cms::Destination> &dest_, std::unique_ptr<cms::MapMessage> &  message_);

	//YieldCurve
	YieldCurveClass databaseYieldCurve2YieldCurveClass(DatabaseYieldCurve databaseyieldcurve_);
	DatabaseYieldCurve yieldCurveClass2DatabaseYieldCurve(YieldCurveClass yieldcurveclass_);
	void handleQueryAllYieldCurvesRequest(cms::MapMessage const* message_);
	void handleAddYieldCurveRequest(cms::MapMessage const* message_);
	void handleUpdateYieldCurveRequest(cms::MapMessage const* message_);
	void handleChangeNameYieldCurveRequest(cms::MapMessage const* mapMessage);
	void clearAllYieldCurves();//清空数据库中的收益率曲线，测试用
	bool toMapMessageOfYieldCurve(YieldCurveClass const& yieldcurveclass_, std::unique_ptr<cms::MapMessage> &message_);
	void publishYieldCurve(YieldCurveClass const&);
	std::vector<unsigned char> points2ByteArray(std::array<YieldCurvePoint, MAX_YIELD_CURVES_POINTS_NUM> const& array_, unsigned int pointnum);
	void splitBytes2Points(std::vector<unsigned char> const& source_, std::vector<YieldCurvePoint> & target_);

private:
	YieldCurveManager();
	~YieldCurveManager() {}

	std::atomic<bool> _isInitialized = false;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	log4cplus::Logger _logger;

	//YieldCurve
	std::atomic<unsigned int>									_yieldcurvesnum = 0;
	std::array<YieldCurveClass, MAX_YIELD_CURVES_NUM>			_yieldCurveClasses;
	std::map<std::string, int>									_yieldCurveName2IdMap;
};
