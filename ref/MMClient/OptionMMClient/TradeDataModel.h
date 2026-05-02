#pragma once

#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QTimer>

#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>


struct TradeData
{
	uint64_t tradeId = std::numeric_limits<int64_t>::min();
	QString orderId;
	QString instrumentId;
	QDateTime tradeTime;
	LongShort longShort = LongShort::UNINITIALIZED;
	OpenClose openClose = OpenClose::UNINITIALIZED;
	int tradedPrice = std::numeric_limits<int>::min();
	//int volumeOriginalTotal = std::numeric_limits<int>::min();
	int volumeTraded = std::numeric_limits<int>::min();
	QString comments;
	int strategyId = std::numeric_limits<int>::min();
	int portfolioId = std::numeric_limits<int>::min();

	QString getLog();
};

Q_DECLARE_METATYPE(TradeData)

enum class TradeColumnHeader
{
	TRADE_ID,
	ORDER_ID,
	INSTRUMENT_ID,
	INSTRUMENT_NAME,
	TRADE_TIME,
	LONG_SHORT,
	OPEN_CLOSE,
	TRADED_PRICE,
	//TOTAL_VOLUME,
	TRADED_VOLUME,
	COMMENTS,
	STRATEGY_ID,
	PORTFOLIO_ID,

	//Count the total numer of columns
	Count
};

class TradeDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static TradeDataModel & getInstance()
	{
		static TradeDataModel instance;
		return instance;
	}

	TradeDataModel(QObject *parent = Q_NULLPTR);
	virtual ~TradeDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();
	TradeData* getTradeById(int orderId_) { return &_data[_dataMap[orderId_]]; }

	int getTotalTradeVolumeToday(ExchangeId exchangeId_, QString underlying_, QDate expDate_);
	QString getLog();

public slots:

	const QVector<TradeData>& data() { return _data; }
	void onDataGet(const TradeData &data_);
	void onDataUpdate(const TradeData &data_);

private:
	QVector<TradeData> _data;
	QMap<int64_t, int> _dataMap;
	bool _isDataInitialized = false;	
	
	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	QTimer* _timer = Q_NULLPTR;

	QMap<ExchangeId, QMap<QString, QMap<QDate, int>>> _tradedVolumeStatMap;

private:
	void setupMQSession();
	void onMessage(cms::Message const*);
	TradeData parseMessage(cms::MapMessage const*);

private slots:
	void processMessage();

signals:
	void tradeBeat();
	void tradeBeated();
	//  [8/3/2020 liujl5]
	void dataGot(TradeData const&);

public:
	static const QMap<TradeColumnHeader, QString> headerText;
};
