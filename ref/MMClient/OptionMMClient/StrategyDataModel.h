#pragma once
#include "DataTypes.h"

#include <QAbstractItemModel>
#include <QTextStream>
#include <QStringList>
#include "MessageService.h"

enum class StrategyTypeId : unsigned char
{
	UNINITIALIZED,
	DUMMY,
	AUTO_TRADING_WITH_STOPLOSS,
	PAIR_STRATEGY,
	BUTTERFLY_STRATEGY,
	BOX_STRATEGY,
	QUOTE_RESPONSE_STRATEGY,
	AVERAGE_PRICE_STRATEGY,
	SCREENED_AVERAGE_PRICE_STRATEGY,
	DELTA_ADJUSTED_AVERAGE_PRICE_STRATEGY,
	DELTA_HEDGED_QUOTING_STRATEGY,
	POSITION_BUILD_STRATEGY,
	GET_TREND_ANALYSIS,
	REBALANCE_STRATEGY,
	QUOTING_SPREAD_ADJUST_STRATEGY,
	QUOTING_ADJUST_STRATEGY,
	FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY,
	SPIKE_DETECTION_STRATEGY,
	LIMIT_FISHING_STRATEGY,
	AUTO_CLOSE_QUOTING_ADJUST_STRATEGY,
	FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY,
	ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY,
	FUTURE_MARKETMAKING_STRATEGY,
	FUTURE_MARKETMAKING_QUOTE_STRATEGY,
	ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY,
	ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY,
	FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY,
};

const QMap<StrategyTypeId, QString> StrategyTypeIdText
{
	{ StrategyTypeId::UNINITIALIZED, "UNINITIALIZED" },
	{ StrategyTypeId::DUMMY, "DUMMY" },
	{ StrategyTypeId::AUTO_TRADING_WITH_STOPLOSS, "AUTO TRADING WITH STOP LOSS" },
	{ StrategyTypeId::PAIR_STRATEGY, "PAIR STRATEGY" },
	{ StrategyTypeId::BUTTERFLY_STRATEGY, "BUTTERFLY STRATEGY" },
	{ StrategyTypeId::BOX_STRATEGY, "BOX STRATEGY" },
	{ StrategyTypeId::QUOTE_RESPONSE_STRATEGY, "QUOTE RESPONSE" },
	{ StrategyTypeId::AVERAGE_PRICE_STRATEGY, "AVERAGE_PRICE" },
	{ StrategyTypeId::SCREENED_AVERAGE_PRICE_STRATEGY, "SCREENED_AVERAGE_PRICE" },
	{ StrategyTypeId::DELTA_ADJUSTED_AVERAGE_PRICE_STRATEGY, "DELTA_ADJUSTED_AVERAGE_PRICE" },
	{ StrategyTypeId::DELTA_HEDGED_QUOTING_STRATEGY, "DELTA_HEDGED_QUOTING" },
	{ StrategyTypeId::POSITION_BUILD_STRATEGY, "POSITION_BUILD" },
	{ StrategyTypeId::GET_TREND_ANALYSIS, "GET TREND ANALYSIS" },
	{ StrategyTypeId::REBALANCE_STRATEGY, "REBALANCE STRATEGY" },
	{ StrategyTypeId::QUOTING_SPREAD_ADJUST_STRATEGY, "Quoting Spread Adjust" },
	{ StrategyTypeId::QUOTING_ADJUST_STRATEGY, "Quoting Adjust" },
	{ StrategyTypeId::FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY, "Future Hedge Quoting Adjust" },
	{ StrategyTypeId::SPIKE_DETECTION_STRATEGY, "Spike Detection" },
	{ StrategyTypeId::FUTURE_MARKETMAKING_STRATEGY, "Future MM" },
	{ StrategyTypeId::FUTURE_MARKETMAKING_QUOTE_STRATEGY, "Future Quote MM" },
	{ StrategyTypeId::LIMIT_FISHING_STRATEGY, "Limit Fishing" },
	{ StrategyTypeId::AUTO_CLOSE_QUOTING_ADJUST_STRATEGY, "Auto Close Quoting Adjust" },
	{ StrategyTypeId::FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY, "Future Hedge Quoting Adjust ver.M" },
	{ StrategyTypeId::ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY, "增强期货对冲自调报价" },
	{ StrategyTypeId::ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY, "增强期货对冲探测自调报价" },
	{ StrategyTypeId::ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY, "增强期货对冲探测主动自调报价" },
	{ StrategyTypeId::FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY, "灵活对冲期货做市" },
};

class EditStrategyParameterDialogBase;
class StrategyActiveActionDialog;
struct StrategyData
{
	int strategyId;
	PriceSuggestor priceSuggestor;
	StrategyTypeId strategyTypeId;
	int portfolioId;
	bool isAlive;
	StrategyStatus status;
	QString appliedInstruments;
	QString parameters;
	QString comments;
	bool isQuotingStrategy;
	bool useQuote;
	bool isQuoteDeleteRequired;
	int level;
	int index;
	QString parameterNameList;

	EditStrategyParameterDialogBase *editWindow = Q_NULLPTR;

	QString toString()
	{
		QString ret;
		QTextStream ss(&ret);
		ss << "strategyid" << LEVEL_3_DELIMINATOR << strategyId << LEVEL_2_DELIMINATOR
			<< "isalive" << LEVEL_3_DELIMINATOR << isAlive << LEVEL_2_DELIMINATOR
			<< "pricesuggestor" << LEVEL_3_DELIMINATOR << static_cast<int>(priceSuggestor) << LEVEL_2_DELIMINATOR
			<< "strategyStatus" << LEVEL_3_DELIMINATOR << static_cast<int>(status) << LEVEL_2_DELIMINATOR
			<< "portfolioid" << LEVEL_3_DELIMINATOR << portfolioId << LEVEL_2_DELIMINATOR
			<< "strategytypeid" << LEVEL_3_DELIMINATOR << static_cast<int>(strategyTypeId) << LEVEL_2_DELIMINATOR
			<< "appliedinstruments" << LEVEL_3_DELIMINATOR << appliedInstruments << LEVEL_2_DELIMINATOR
			<< "parameters" << LEVEL_3_DELIMINATOR << parameters << LEVEL_2_DELIMINATOR
			<< "comments" << LEVEL_3_DELIMINATOR << comments << LEVEL_2_DELIMINATOR
			<< "level" << LEVEL_3_DELIMINATOR << level << LEVEL_2_DELIMINATOR
			<< "parameternamelist" << LEVEL_3_DELIMINATOR << parameterNameList;
		return ret;
	}
	QString getLog();
};
Q_DECLARE_METATYPE(StrategyData)
Q_DECLARE_METATYPE(std::shared_ptr<StrategyData>)

enum class StrategyColumnHeader
{
	STRATEGY_ID,
	STRATEGY_STATUS,
	PRICE_SUGGESTOR,
	PORTFOLIO_ID,
	STRATEGY_TYPE,
	APPLIED_INSTRUMENTS,
	PARAMETERS,
	IS_ALIVE,
	LEVEL,
	IS_QUOTING_STRATEGY,
	USE_QUOTE,
	IS_QUOTE_DELETE_REQUIRED,
	COMMENTS,

	//Count the total numer of columns
	Count
};

class StrategyDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static StrategyDataModel & getInstance()
	{
		static StrategyDataModel instance;
		return instance;
	}
	virtual ~StrategyDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
	bool setParameter(const StrategyData& strategy_, const QString& paras_);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();
	QList<QString> getColumnHeaders();
	void stopAllStrategies();

	QString getLog();
	void cleanupWindows();

private:
	StrategyDataModel(QObject *parent = Q_NULLPTR);
	StrategyDataModel(StrategyDataModel & other_) = delete;
	StrategyDataModel(StrategyDataModel const& other_) = delete;
	StrategyDataModel& operator=(StrategyDataModel const& rhs) = delete;

	void setupMQSession();
	void onMessage(cms::Message const*) override;
	std::shared_ptr<StrategyData> parseMessage(cms::MapMessage const*);

public slots:
	void startStrategies(const QList<QModelIndex> &selectedIndexes_);
	void stopStrategies(const QList<QModelIndex> &selectedIndexes_);
	void applyToInstruments(QVector<QString> instrumentIds_, int strategyId_);
	void unapplyToInstruments(QStringList instrumentIds_, int strategyId_);
	void addStrategy(StrategyTypeId strategyTypeId_, PriceSuggestor priceSuggestor_, StrategyStatus strategyStatus_, bool isAlive_, QString parameters_, QString comments_, int level_, int portfolioId_, bool isQuoting_, bool useQuote_, bool isQuoteDeleteRequired_);

	const QVector<std::shared_ptr<StrategyData>>& data() { return _data; }
	std::shared_ptr<StrategyData> getStrategyById(int strategyId_)
	{ 
		if (strategyId_ >= 0 && strategyId_ < _data.size())
		{
			return _data[strategyId_];
		}
		else
		{
			return std::make_shared<StrategyData>();
		}
	}

	void onDataGet(std::shared_ptr<StrategyData> newStrategy_);

private:
	QVector<std::shared_ptr<StrategyData>> _data;
	QMap<int, std::shared_ptr<StrategyData>> _dataMap;
	bool _isDataInitialized = false;

	static const QMap<StrategyColumnHeader, QString> headerText;
	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

signals:
	void dataReceived(std::shared_ptr<StrategyData> data_);
};