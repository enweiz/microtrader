#pragma once

#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QSet>

#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>

struct OrderData
{
	int internalOrderId = std::numeric_limits<int>::min();
	QString orderId;
	QString instrumentId;
	int level = std::numeric_limits<int>::min();
	PlatformId platformId = PlatformId::UNINITIALIZED;
	SourceId sourceId = SourceId::UNINITIALIZED;
	ExchangeId exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	LongShort longShort = LongShort::UNINITIALIZED;
	OpenClose openClose = OpenClose::UNINITIALIZED;
	OrderType orderType = OrderType::UNINITIALIZED;
	MatchCondition matchCondition = MatchCondition::UNINITIALIZED;
	int orderPrice = std::numeric_limits<int>::min();
	int volumeTotal = std::numeric_limits<int>::min();
	int volumeTraded = std::numeric_limits<int>::min();
	int volumeOriginalTotal = 0;
	OrderStatus status = OrderStatus::UNINITILIZED;
	QString errorMessage;
	QDateTime lastUpdateTime;
	QDateTime lastTradedTime;
	int strategyId = std::numeric_limits<int>::min();
	int portfolioId = std::numeric_limits<int>::min();
	QString comments;

	QString getLog();
};
Q_DECLARE_METATYPE(OrderData)
Q_DECLARE_METATYPE(std::shared_ptr<OrderData>)

enum class OrderColumnHeader
{
	INTERNAL_ORDER_ID,
	ORDER_ID,
	INSTRUMENT_ID,
	LONG_SHORT,
	OPEN_CLOSE,
	ORDER_TYPE,
	MATCH_CONDITION,
	PRICE,
	TOTAL_VOLUME,
	TRADED_VOLUME,
	VOLUME_ORIGINAL_TOTAL,
	STATUS,
	ERROR_MESSAGE,
	STRATEGY_ID,
	PORTFOLIO_ID,
	EXCHANGE_ID,
	PLATFORM_ID,
	SOURCE_ID,
	LEVEL,
	TRADE_TIME,
	UPDATE_TIME,
	COMMENTS,

	//Count the total numer of columns
	Count
};

class OrderDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static OrderDataModel & getInstance()
	{
		static OrderDataModel instance;
		return instance;
	}

	virtual ~OrderDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();
	std::shared_ptr<OrderData> getDataById(int64_t orderId_) { return _dataMap[orderId_].second; }

	void sendOrder(OrderData const& order_);
	void deleteOrder(OrderData const& order_);
	void sendExec(ExecData const& exec_);
	void deleteExec(ExecData const& exec_);

	void handlePublishDeleteCount(cms::MapMessage const* message_);

	bool isUnfinishedStatus(OrderStatus status_)
	{
		return status_ == OrderStatus::EXCHANGE_ORDER || status_ == OrderStatus::PARTIAL_FILLED || status_ == OrderStatus::PENDING_DELETE;
	}
	QVector<std::shared_ptr<OrderData>> getUnfinishedOrders(QString instrumentId_);
	void deleteOrderByInstrument(QString instrumentId_, LongShort longShort_);
	void deleteOrderByInstrumentAndPrice(QString instrumentId_, LongShort longShort_, int price_);
	void deleteAllOrders();

	QString getLog();

private:
	OrderDataModel(QObject *parent = Q_NULLPTR);
	OrderDataModel(OrderDataModel const& other_) = delete;
	OrderDataModel(OrderDataModel& other_) = delete;
	OrderDataModel& operator=(OrderDataModel const& rhs_) = delete;

	void setupMQSession();
	void onMessage(cms::Message const*) override;
	std::shared_ptr<OrderData> parseMessage(cms::MapMessage const*);

public slots:

	const QVector<std::shared_ptr<OrderData>>& data() { return _data; }

	void onDataUpdate(std::shared_ptr<OrderData> data_);

	int getDeleteCount(QString const& underlying_) const;

private:
	QVector<std::shared_ptr<OrderData>> _data;
	QHash<int64_t, QPair<int, std::shared_ptr<OrderData>>> _dataMap;
	QSet<int64_t> _unfinishedOrderSet;
	bool _isDataInitialized = false;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	QDateTime intTimeToDateTime(long long time_);

	int _deleteCount510050 = 0;

signals:
	void dataUpdated(std::shared_ptr<OrderData> orderData_);
	void deleteCountUpdated(int count_);

public:
	static const QMap<OrderColumnHeader, QString> headerText;
};
