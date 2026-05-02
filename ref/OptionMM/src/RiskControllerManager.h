#pragma once
#include "MessagingService.h"
#include <atomic>
#include <vector>
#include <thread>
#include <future>
#include <unordered_map>
#include <variant>

struct NotificationData
{
	int id = -1;
	std::string server = "";
	std::string type = "";
	std::string message = "";
	std::string timestamp = "";
};

struct RiskControllerParameters
{
	std::string scope;
	CopyableAtomic<double> relativePriceLimit = 0.0;
	CopyableAtomic<int> absolutePriceLimit = 0.0;
	CopyableAtomic<int> positionLimit = 0;
	CopyableAtomic<int> netPositionLimit = 0;

	CopyableAtomic<int> volumeLimit = 0;
};

class RiskControllerManager
{
	using RiskMessage = std::variant<Order, Quote>;
public:
	static RiskControllerManager& getInstance();
	void initialize();
	void refresh();

	//单例规范
	void operator=(RiskControllerManager const&) = delete;
	RiskControllerManager(RiskControllerManager const&) = delete;

    RiskControllerParameters const& getRiskControlParameters(std::string scope_) const;

	void pushMessage(RiskMessage const& orderQuote_);
	void publishParameters(RiskControllerParameters const& param_) const;
	double getRelativePriceLimit(std::string scope_) const;
	int getAbsolutePriceLimit(std::string scope_) const;
	int getPositionLimit(std::string scope_) const;
	int getVolumeLimit(std::string scope_) const;

	// 系统崩溃或者程序被kill时被调用以停止服务，在OptionMarketMakerSystem.cpp被显式调用以指定各种服务的停止先后顺序
	bool stopOnUnexpectedExit();

private:
	RiskControllerManager();
	~RiskControllerManager();

	void setupMessageProcessor();
	void onMessage(Message const* message_);
	void send(std::unique_ptr<cms::Destination>& dest_, std::unique_ptr<cms::MapMessage>& message_);

	void run();
	void processNotification(NotificationData const& notification_);

	NotificationData processMessage(Order const& order_);
	NotificationData processMessage(Quote const& quote_);

	log4cplus::Logger   _logger;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	std::atomic<int> _notificationCounter{ 0 };

	void handleQueryParametersRequest(cms::MapMessage const* message_);
	void handleUpdateParametersRequest(cms::MapMessage const* message_);
	void handleQueryNotificationRequest(cms::MapMessage const* message_);

	//风控因子
	std::unordered_map<std::string, RiskControllerParameters> _riskParamMap;
    RiskControllerParameters& _globalRiskParam = _riskParamMap["global"];
	//风险提示信息
	std::vector<NotificationData> _notificationData;
	LockFreeMPMCQueue<RiskMessage> _messageQueue{MAX_QUEUE_LENGTH};
	std::future<void> _future;
	std::atomic<bool> _isRunning = false;

	// 标记是否因为异常退出
	std::atomic<bool> _isStopOnUnexpectedExit = false;
};
