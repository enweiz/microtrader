#pragma once
#include "TreeItem.h"
#include "DataTypes.h"
#include "ModifiableColumnColorModel.h"

#include <QObject>
#include <QTimer>
#include <QMap>

#include <optional>

enum class ObligationColumn
{
	ID,
	OBLIGATION_PERCENT,
	SELF_SPREAD_RATIO,
	MARKET_SPREAD_RATIO,
	RESPONSED_RATIO,
	SELF_TRADE_TO_MARKET_RATIO,
	SELF_TRADE_TO_ORDER_RATIO,
	QUOTE_TIME_RATIO,
	TOTAL_ORDER_CANCELED_NUM,
	TOTAL_ORDER_SEND_NUM,
	SELF_ORDER_SENT_NUM,
	POSITION_STAT,
	BEST_PRICE_RATIO,
	TOTAL_ORDER_SENT_SPEED,
	LONG_SHORT_STAT,
	
	COUNT
};

struct ObligationData
{
	enum class Type
	{
		EXCHANGE,
		UNDERLYING,
		EXPIRY,
		RESPONDINGS,
		UNKNOWN,
	};
	Type type = Type::UNKNOWN;

	ExchangeId exchangeId;
	QString underlyingId;
	QDate expiryDate;

	//连续报价统计
	double quoteTimeRatioSum = 0.0;
	int quoteTimeRatioCount = 0;
	//价差统计
	int numOfObligatedContracts = 0;//统计连续义务的合约总数
	int numOfQuotingContracts = 0;//正在连续报价的合约总数
	int numOfSelfSpreadCalcContracts = 0;//符合报价义务的合约总数，用于计算己方价差
	double selfSpreadRatioSum = 0.0;
	int numOfMarketSpreadCalcContracts = 0;//符合报价义务的合约总数，用于计算市场价差
	double marketSpreadRatioSum = 0.0;
	int marketSpreadRatioCount = 0;

	int numOfBestPriceSides = 0;//我方居市场最好价边数
	int numOfObligatedSides = 0;//统计连续义务的边数

	int selfTradedVolumeToday = 0;//client from trades
	int marketVolume = 0;//client from tradingpage
	std::optional<double> selfTradeToMarketRatio{ std::nullopt };
	std::optional<double> selfTradeToOrderRatio{ std::nullopt };

	std::optional<double> quoteTimeRatio{ std::nullopt };//server

	int totalOrderCanceledCount = 0;//server
	int totalOrderSentCount = 0;//server
	int selfOrderSentVolume = 0;//server

	int responsedQuoteRequest = 0;//client from quoterequest
	int totalQuoteRequest = 0;//client from quoterequest
	std::optional<double> responsedRatio{ std::nullopt };

	std::optional<double> selfSpreadRatio{ std::nullopt };//client
	std::optional<double> marketSpreadRatio{ std::nullopt };//client

	std::optional<double> bestPricePercent{ std::nullopt };//client
	std::optional<double> obligationPercent{ std::nullopt };//client

	int rightPosition = 0;//client
	int obligationPosition = 0;//client

	int longPosition = 0;//client
	int shortPosition = 0;//client

	double totalOrderSentSpeed = 0.0;//client

	void add(const ObligationData& rhs);
	void calcRatios();
	void calcSpeeds(const ObligationData& oldData);
	QString getLog();

	QDateTime freshTime;
};

void TreeItem<ObligationData>::childSort();

class ObligationStaterModel : public QAbstractItemModel, public ModifiableColumnColorModel
{
	Q_OBJECT

public:
	static ObligationStaterModel & getInstance()
	{
		static ObligationStaterModel instance;
		return instance;
	}
	virtual ~ObligationStaterModel() = default;

	QVariant data(const QModelIndex &index, int role) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex &index) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;

	bool initializeData();
	void rebuildStatTree();
	void initializeColor();

	void setTextColorByColumn(int column_, QColor color_) override;
	void setBackgroundColorByColumn(int column_, QColor color_) override;
	QColor getTextColorByColumn(int column_) const override;
	QColor getBackgroundColorByColumn(int column_) const override;

	QList<QString> getColumnHeaders();
	ObligationData getStatData(ExchangeId exchange_, QString underlying_, QDate expiry_);
	ObligationData getUnderlyingStatData(ExchangeId exchange_, QString underlying_);

	QString getLog();
	void setDetailMode(bool flag)
	{
		beginResetModel();
		_detailMode = flag;
		endResetModel();
	}
	void setFutureMode(bool flag_);

private:
	ObligationStaterModel(QObject *parent = Q_NULLPTR);
	ObligationStaterModel(ObligationStaterModel const& other_) = delete;
	ObligationStaterModel(ObligationStaterModel& other_) = delete;
	ObligationStaterModel& operator=(ObligationStaterModel const& rhs_) = delete;

	bool _isDataInitialized = false;
	QTimer* _statTimer;
	void recalc();

	TreeItem<ObligationData>* _data;
	QVector<QPair<QColor, QColor>> _columnColor;
	bool _detailMode = false;
	bool _futureMode = false;
}; 