#pragma once

#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QSet>

#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>

struct QuoteData
{
	QString quoteId;
	int internalQuoteId = std::numeric_limits<int>::min(); 
	QString instrumentId;
	int level = std::numeric_limits<int>::min();
	PlatformId platformId = PlatformId::UNINITIALIZED;
	SourceId sourceId = SourceId::UNINITIALIZED;
	ExchangeId exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;

	int askOrderPrice = std::numeric_limits<int>::min();
	int bidOrderPrice = std::numeric_limits<int>::min();

	int askVolumeOriginalTotal = 0;
	int bidVolumeOriginalTotal = 0;

	int askVolumeTotal = std::numeric_limits<int>::min();
	int bidVolumeTotal = std::numeric_limits<int>::min();

	int askVolumeTraded = std::numeric_limits<int>::min();
	int bidVolumeTraded = std::numeric_limits<int>::min();

	OpenClose askOpenClose = OpenClose::UNINITIALIZED;
	OpenClose bidOpenClose = OpenClose::UNINITIALIZED;

	OrderStatus askOrderStatus = OrderStatus::UNINITILIZED;
	OrderStatus bidOrderStatus = OrderStatus::UNINITILIZED;

	OrderStatus quoteStatus = OrderStatus::UNINITILIZED;

	int askInternalOrderId = std::numeric_limits<int>::min();
	int bidInternalOrderId = std::numeric_limits<int>::min();


	QString errorMessage;
	QDateTime lastTradedTime;
	int strategyId = std::numeric_limits<int>::min();
	int portfolioId = std::numeric_limits<int>::min();
	QString comments;

	QString getLog();
};
Q_DECLARE_METATYPE(QuoteData)
Q_DECLARE_METATYPE(std::shared_ptr<QuoteData>)

enum class QuoteColumnHeader
{
	QUOTE_ID,
	INSTRUMENT_ID,
	INTERNAL_QUOTE_ID,
	QUOTE_STATUS,
	ASK_INTERNAL_ORDER_ID,
	ASK_OPEN_CLOSE,
	ASK_PRICE,
	ASK_TOTAL_VOLUME,
	ASK_TRADED_VOLUME,
	ASK_VOLUME_ORIGINAL_TOTAL,
	ASK_STATUS,
	BID_INTERNAL_ORDER_ID,
	BID_OPEN_CLOSE,
	BID_PRICE,
	BID_TOTAL_VOLUME,
	BID_TRADED_VOLUME,
	BID_VOLUME_ORIGINAL_TOTAL,
	BID_STATUS,
	ERROR_MESSAGE,
	STRATEGY_ID,
	PORTFOLIO_ID,
	EXCHANGE_ID,
	PLATFORM_ID,
	SOURCE_ID,
	LEVEL,
	TRADE_TIME, 
  //  COMMENTS,

    //Count the total numer of columns
    Count
};

class QuoteListModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT


public:
        static QuoteListModel & getInstance()
        {
                static QuoteListModel instance;
                return instance;
        }

        virtual ~QuoteListModel() = default;

        int rowCount(const QModelIndex &parent = QModelIndex()) const override;
        int columnCount(const QModelIndex &parent = QModelIndex()) const override;
        QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
        QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
        Qt::ItemFlags flags(const QModelIndex &index) const override;

        bool initializeData();
        std::shared_ptr<QuoteData> getDataById(int64_t orderId_) { return _dataMap[orderId_].second; }

        void sendQuote(QuoteData const& order_);
        void deleteQuote(QuoteData const& order_); 

        bool isUnfinishedStatus(OrderStatus status_)
        {
                return status_ == OrderStatus::EXCHANGE_ORDER || status_ == OrderStatus::PARTIAL_FILLED || status_ == OrderStatus::PENDING_DELETE;
        }
        QVector<std::shared_ptr<QuoteData>> getUnfinishedOrders(QString instrumentId_);
        void deleteQuoteByInstrument(QString instrumentId_/*, LongShort longShort_*/); 
        void deleteAllQuotes();

        QString getLog();

private:
        QuoteListModel(QObject *parent = Q_NULLPTR);
        QuoteListModel(QuoteListModel const& other_) = delete;
        QuoteListModel(QuoteListModel& other_) = delete;
        QuoteListModel& operator=(QuoteListModel const& rhs_) = delete;

        void setupMQSession();
        void onMessage(cms::Message const*) override;
        std::shared_ptr<QuoteData> parseMessage(cms::MapMessage const*);

public slots:

        const QVector<std::shared_ptr<QuoteData>>& data() { return _data; }

        void onDataUpdate(std::shared_ptr<QuoteData> data_);
		 

private:
        QVector<std::shared_ptr<QuoteData>> _data;
        QHash<int64_t, QPair<int, std::shared_ptr<QuoteData>>> _dataMap;
        QSet<int64_t> _unfinishedOrderSet;
        bool _isDataInitialized = false;

        std::unique_ptr<cms::Session> _session;
        std::unique_ptr<cms::Destination> _destinationS2C;
        std::unique_ptr<cms::Destination> _destinationC2S;
        std::unique_ptr<cms::MessageProducer> _producer;
        std::unique_ptr<cms::MessageConsumer> _consumer;

        QDateTime intTimeToDateTime(long long time_);
		 

signals:
        void dataUpdated(std::shared_ptr<QuoteData> QuoteData_); 

public:
        static const QMap<QuoteColumnHeader, QString> headerText;
};
