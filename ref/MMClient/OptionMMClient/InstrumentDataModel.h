#pragma once

#include <QAbstractItemModel>
#include <QDate>
#include <QVector>
#include <QMap>
#include <QTimer>
#include <QSettings>
#include <QColor>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>
#include <memory>
#include <optional>
#include <QMutex>

#include "DataTypes.h"
#include "ModifiableColumnColorModel.h"


enum class InstrumentColumnHeader
{
	BID_SIDE_ALLOWED,
	BID_SIDE_TRADED,
	BID_TRADING_FLAG,
	BID_STATUS,
	OWN_BID_VOLUME1,
	OWN_BID_PRICE1,
	MARKET_BID_VOLUME,
	MARKET_BID_PRICE,
	INSTRUMENT_ID,
	MARKET_ASK_PRICE,
	MARKET_ASK_VOLUME,
	OWN_ASK_PRICE1,
	OWN_ASK_VOLUME1,
	ASK_STATUS,
	ASK_TRADING_FLAG,
	ASK_SIDE_TRADED,
	ASK_SIDE_ALLOWED,
	BID_ORDER_ID,
	ASK_ORDER_ID,
	LONG_POSITION,
	SHORT_POSITION,
	UNDERLYING_ID,
	STRIKE,
	EXPIRY_DATE,
	CALL_PUT,
	MAX_RETIRES,
	RETIRES,
	ERROR_ID,
	LOTS,
	UPDATE_TIME,
	MULTIPLIER,
	EXCHANGE_ID,
	PAIR_INDEX,
	THEORETICAL_VOLATILITY,
	THEORETICAL_PRICE,
	BASE_OFFSET,
	VOLATILITY_ADJUSTMENT,
	CURVE_ID,
	THETA,
	VEGA,
	DELTA,
	GAMMA,
	SENSITIVITY,
	VOLATILITY_BID_SPREAD,
	VOLATILITY_ASK_SPREAD,
	BASEBIDSPREAD,
	BASEASKSPREAD,
	BIDOFFSET,
	ASKOFFSET,
	BASE_INSTRUMENT_ID,
	BEST_BID,
	BEST_ASK,
	OFFSET_ADJUSTMENT,
	OPTION_PRICING_MODEL,
	IS_CONTINUOUS_BIDDING,
	YIELDCURVE_ID,
	LOWER_LIMIT,
	UPPER_LIMIT,
	BASE_INSTRUMENT_MULTIPLIER, 
	INSTRUMENT_TYPE,
	CONSOLIDATOR_TYPE,
	CHILD_INSTRUMENT_IDS,
	TRADING_STATUS,
	MIN_VOLUME,
	IS_RESPONDING,
	OBLIGATED_RESPONSE_SEC,
	MAX_RESPONSE_DELAY_SEC,
	MARKET_VOLUME,
	MARKET_TURNOVER,
	TOTAL_CANCEL_COUNT,
	MAX_TOTAL_CANCEL_COUNT,
	THEORETICAL_BID_PRICE,
	THEORETICAL_ASK_PRICE,
	BID_SIDE_AUTO_CLEAR_ALLOWED,
	ASK_SIDE_AUTO_CLEAR_ALLOWED,
	PANIC_MODE_MULTIPLIER,
	BID_SIDE_TRADED_TO_CLEAR,
	ASK_SIDE_TRADED_TO_CLEAR,
	PRE_SETTLE_PRICE,
	SPREAD_MANUAL_MULTIPLIER,
	VOL_OFFSET,

	MARKET_BID_VOLUME2,
	MARKET_BID_PRICE2,
	MARKET_ASK_PRICE2,
	MARKET_ASK_VOLUME2,

	MARKET_BID_VOLUME3,
	MARKET_BID_PRICE3,
	MARKET_ASK_PRICE3,
	MARKET_ASK_VOLUME3,

	MARKET_BID_VOLUME4,
	MARKET_BID_PRICE4,
	MARKET_ASK_PRICE4,
	MARKET_ASK_VOLUME4,

	MARKET_BID_VOLUME5,
	MARKET_BID_PRICE5,
	MARKET_ASK_PRICE5,
	MARKET_ASK_VOLUME5,

	LAST_PRICE_ON_MARKET,
		
	TARGET_POSITION,
	BID_FADER,
	ASK_FADER,
	NET_VOLUME_TRADED,
	MID_SEPERATOR,

	//Count the total number of columns
	Count
};


class InstrumentDataModel : public QAbstractTableModel, public cms::MessageListener, public ModifiableColumnColorModel
{
	Q_OBJECT
	
	friend class CallPutParingProxyModel;

public:
	static InstrumentDataModel& getInstance()
	{
		static InstrumentDataModel instance;
		return instance;
	}
	virtual ~InstrumentDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();
	const QVector<std::shared_ptr<InstrumentData>> data() { return _data; };
	const QVector<std::shared_ptr<ExpiryData>> expiryData() { return _expiryData; };
	void downloadInstruments(PlatformId platformId, ExchangeId exchangeId = ExchangeId::UNKNOWN_EXCHANGE, const QString &underlyingId = "");
	void deleteInstruments(QVector<QString> const& instruments_);
	void addInstrument(std::shared_ptr<InstrumentData> instrument_);
	void updateInstrument(std::shared_ptr<InstrumentData> instrument_);
	void updateExpiry(ExpiryData& newExpiry_);
	std::shared_ptr<InstrumentData> getInstrumentById(QString instrumentId_)
	{
		if (!_dataMap.contains(instrumentId_))
			return nullptr;
		return _dataMap[instrumentId_];
	}
	std::shared_ptr<ExpiryData> getExpiryById(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
	{
		QString expiryKey = ExchangeIdText[exchangeId_] + "-" + underlyingId_ + "-" + expiryDate_.toString("yyyyMMdd");
		if (!_expiryDataMap.contains(expiryKey))
			return nullptr;
		return _expiryDataMap[expiryKey];
	}
	QList<ExchangeId> getExchanges();
	QStringList getUnderlyingsForExchange(ExchangeId exchange_);
	QVector<QDate> getExpiryDateForUnderlying(ExchangeId exchangeId_, const QString &underlying_);
	//  [6/8/2020 liujl5]
	QVector<QDate> getContinuousExpiryDateForUnderlying(ExchangeId exchangeId_, const QString &underlying_);
	bool isNonContinuousExpiryDate(ExchangeId exchangeId_, const QString &underlying_, const QDate& expiry);
	QVector<double> getStrikesForExpiry(ExchangeId exchangeId_, const QString &underlying_, const QDate &expiry_);
	QVector<std::pair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>> getInstrumentForExpiry(ExchangeId exchange_, const QString &underlying_, const QDate &date_);
	std::optional<double> getImpliedVolForStrike(ExchangeId exchange_, const QString &underlying_, const QDate &date_, double strike_);
	QPolygonF volatilitySnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_);
	QPolygonF impliedVolSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_);
	QPolygonF baseOffsetSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_);
	void saveData();
	void excludeStrikeFromCurveFitting(ExchangeId exchangeId_, QString const& underlying_, QDate const& expiryDate_, double strike_, bool isExclude_);

	QList<ExchangeId> getFutureExchanges();
	QStringList getFutureUnderlyingsForExchange(ExchangeId exchange_);
	QVector<QDate> getFutureExpiryDateForUnderlying(ExchangeId exchangeId_, const QString &underlying_);
	std::shared_ptr<InstrumentData> getFutureInstrumentForExpiry(ExchangeId exchange_, const QString &underlying_, const QDate &date_);

	static QStringList getColumnHeaders()
	{
		return columnHeaderText.values();
	}

	int getLevel() { return _level; };

	//  [8/12/2020 liujl5]
	void updateNewInstrumentLinear(std::shared_ptr<InstrumentData> instrument_, std::shared_ptr<InstrumentData> linear_);
private:
	InstrumentDataModel(QObject *parent = Q_NULLPTR);
	InstrumentDataModel(InstrumentDataModel const& other_) = delete;
	InstrumentDataModel(InstrumentDataModel& other_) = delete;
	InstrumentDataModel& operator=(InstrumentDataModel const& rhs_) = delete;

	void setupMQSession();
	void initializeColor();
	void onMessage(cms::Message const*) override;
	std::shared_ptr<InstrumentData> parseMessage(cms::MapMessage const*);
	std::shared_ptr<ExpiryData> parseExpiryMessage(cms::MapMessage const*);
	static bool isNeabyMonth(int month_, ExchangeId exchangeId_);
	static bool isLatestMonth(QDate expiryDate_, ExchangeId exchangeId_);

	static QString getMidSeperatorText(std::shared_ptr<InstrumentData> pInstrument_);
	static QColor getMidSeperatorColor(std::shared_ptr<InstrumentData> pInstrument_);

public slots:
	void onDataGet(std::shared_ptr<InstrumentData> marketData_);
	void onExpiryDataGet(std::shared_ptr<ExpiryData> expiryData_, bool initialFlag_ = false);
	void onDataUpdate(std::shared_ptr<cms::MapMessage> instrumentDataMap_);
	void onExpiryUpdate(std::shared_ptr<cms::MapMessage> expiryDataMap_);
	void onDeleteInstrument(std::shared_ptr<cms::MapMessage> instrument_);
	//void onDataUpdate(InstrumentData const& marketData_);
	void setLevel(int level_);
	void cleanupExpiredInstruments(QDate currentDate_);

	void setTextColorByColumn(int column_, QColor color_) override;
	void setBackgroundColorByColumn(int column_, QColor color_) override;
	QColor getTextColorByColumn(int column_) const override;
	QColor getBackgroundColorByColumn(int column_) const override;
	void onBaseInstrumentChanged();
	void onRespondingChanged();
private:
	QVector<std::shared_ptr<InstrumentData>> _data;
	QVector<std::shared_ptr<ExpiryData>> _expiryData;
	QHash<QString, std::shared_ptr<InstrumentData>> _dataMap;
	QHash<QString, std::shared_ptr<InstrumentData>> _deletedDataMap;
	QMap<QString, std::shared_ptr<ExpiryData>> _expiryDataMap;
	QMap<ExchangeId,
		QMap<QString,
		QMap<QDate, 
		QMap<int,
		QMap<int,
		std::pair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>>>>>> _optionTreeMap;
	QMap<ExchangeId, QMap<QString, QMap<QDate, std::shared_ptr<InstrumentData>>>> _futureTreeMap;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilitySnapShotCache;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilityImpliedVolCache;
	QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>> _baseOffsetSnapShotCache;
	bool _isDataInitialized = false; 
	QVector<QPair<QColor, QColor>> _columnColor;

	static const QMap<InstrumentColumnHeader, QString> columnHeaderText;
	QTimer* _updateTheoreticalsTimer = Q_NULLPTR;
	QTimer* _updateImpliedVolTimer = Q_NULLPTR;
	QTimer* _saveVolSnapShortTimer = Q_NULLPTR;
	int _level;
	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	//  [6/24/2020 liujl5]
	int  save_index = 0;

	//  [7/1/2020 liujl5]
	QStringList  baseInstrumentChangedList;
	QStringList  respondingChangedList;

	//  [8/2/2020 liujl5]
	bool run_flag = true;
	QMutex _mutex_savefile;
	void* _event_savefile = NULL;
	QStringList _volatilitysnapShots;
	QStringList _volatilityImpliedVols;
	void doSaveFileWork();
	bool _writefile_flag=false;

signals:
	void initializeSuccess(); 
	void dataUpdated(std::shared_ptr<cms::MapMessage> instrumentData_);
	void expiryUpdated(std::shared_ptr<cms::MapMessage> expiryData_);
	void expiryDataUpdated(ExchangeId exchangeId_, QString underlyingId_, QDate expDate_, ExpiryDataFields field_);
	void expiryImpliedBaseOffsetChanged(ExchangeId exchangeId_, QString underlyingId_, QDate expDate_);
	void expiryDataChanged();
	void newInstrument(std::shared_ptr<InstrumentData> instrument_);
	void newExpiry(std::shared_ptr<ExpiryData> expiry_, bool initialFlag_);
	void deleteInstrument(std::shared_ptr<cms::MapMessage>  instrument_);
	void timerVolatilityUpdated();
	void downloadInstrumentByConditionFinish(RespondResult result_);
	//void deleteInstrumentByConditionFinish(RespondResult result_);
	void baseInstrumentTreeChanged();
	void respondingdChanged();
};
