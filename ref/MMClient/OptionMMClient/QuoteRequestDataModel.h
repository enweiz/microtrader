#pragma once

#include "DataTypes.h"

#include <QAbstractTableModel>
#include <QHash>

#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>

struct QuoteRequestStat
{
	int responsedQuoteRequestNum = 0;
	int totalQuoteRequestNum = 0;
};

struct QuoteRequestData
{
	QString instrumentId;
	QString quoteRequestId;
	QString requestedTime;
	bool responsedFlag{ false };
};
Q_DECLARE_METATYPE(QuoteRequestData)
Q_DECLARE_METATYPE(std::shared_ptr<QuoteRequestData>)

enum class QuoteRequestColumnHeader
{
	INSTRUMENT_ID,
	QUOTE_REQUEST_ID,
	REQUESTED_TIME,
	RESPONSED_FLAG,
	Count
};

class QuoteRequestDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static QuoteRequestDataModel & getInstance()
	{
		static QuoteRequestDataModel instance;
		return instance;
	}
	virtual ~QuoteRequestDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();

	QuoteRequestStat getQuoteResponseStatData(QString instrumentId_);

private:
	QuoteRequestDataModel(QObject *parent = Q_NULLPTR);
	QuoteRequestDataModel(QuoteRequestDataModel const& other_) = delete;
	QuoteRequestDataModel(QuoteRequestDataModel& other_) = delete;
	QuoteRequestDataModel& operator=(QuoteRequestDataModel const& rhs_) = delete;

	void setupMQSession();
	void onMessage(cms::Message const*) override;
	std::shared_ptr<QuoteRequestData> parseMessage(cms::MapMessage const*);

public slots:
	const QVector<std::shared_ptr<QuoteRequestData>>& data() { return _data; }
	void onDataUpdate(std::shared_ptr<QuoteRequestData> data_);

private:
	QVector<std::shared_ptr<QuoteRequestData>> _data;
	QMap<QString, int> _dataMap;
	bool _isDataInitialized = false;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	//underlyingId->{responsed num, total num}
	QMap<QString, QuoteRequestStat> _statDataMap;

signals:
	void dataUpdated(std::shared_ptr<QuoteRequestData> orderData_);
	void gotQuoteRequest();

public:
	static const QMap<QuoteRequestColumnHeader, QString> headerText;
};
