#pragma once
#include <QString>
#include <QStringList>
#include <QVector>
#include <QDateTime>
#include <QMetaType>
#include <QTextStream>
#include <QStandardItemModel>
#include <QTimer>
#include <limits>
#include <memory>


//extern const char LEVEL_1_DELIMINATOR;
//extern const char LEVEL_2_DELIMINATOR;
//extern const char LEVEL_3_DELIMINATOR;
//extern const char INNER_LEVEL_1_DELIMINATOR;
//extern const char INNER_LEVEL_3_DELIMINATOR;
//extern const int MAX_CLIENT_NUM;
//extern const unsigned int DOUBLE_MULTIPLIER;
inline int CLIENT_ID;
using PriceType = int/*double*/;
using VolumeType = int;
using VolatilityType = double;

const char LEVEL_1_DELIMINATOR = '$';
const char LEVEL_2_DELIMINATOR = '|';
const char LEVEL_3_DELIMINATOR = '=';
const char INNER_LEVEL_1_DELIMINATOR = ';';
const char INNER_LEVEL_2_DELIMINATOR = '^';
const char INNER_LEVEL_3_DELIMINATOR = '~';
const int MAX_CLIENT_NUM = 10;
const int MAX_LEVEL = 3;
const unsigned int DOUBLE_MULTIPLIER = 10000;
const unsigned int SECONDS_PER_DAY = 24 * 3600;

const double EPSILON_FOR_ITERATION_CONVERGENCE = 1.0e-5;
const double EPSILON_FOR_COMPUTATION_ACCURACY = 1.0e-8;
const double EPSILON_FOR_EQUALITY_COMPARISON = 1.0e-6;

inline QString CONFIG_FILE_PATH;
inline QString LOG_DATA_DELIMINATOR = "|";

enum class OptionPricingModel : unsigned char
{
	BlackScholes,
	Blacks76,

	Unknown,
};

const QMap<OptionPricingModel, QString> OptionPricingModelText
{
	{ OptionPricingModel::BlackScholes, "BlackScholes" },
	{ OptionPricingModel::Blacks76, "Blacks76" },
	{ OptionPricingModel::Unknown, "Unknown" },
};

enum class PlatformId : unsigned char
{
	UNINITIALIZED,
	UNKNOWN,
	ROOTNET,
	FTDC,
	HUNDSUN,
	ESUNNY,
	HUNDSUN_O32,
	
	COUNT,
};

const QMap<PlatformId, QString> PlatformIdText
{
	{ PlatformId::UNINITIALIZED, "UNINITIALIZED" },
	{ PlatformId::UNKNOWN, "UNKNOWN" },
	{ PlatformId::ROOTNET, "ROOTNET" },
	{ PlatformId::FTDC, "FTDC" },
	{ PlatformId::HUNDSUN, "HUNDSUN" },
	{ PlatformId::ESUNNY, "ESUNNY" },
	{ PlatformId::HUNDSUN_O32, "HUNDSUN_O32" },
};

enum class MessageGroup : unsigned char
{
	PORTFOLIO = 0,
	INSTRUMENT = 1,
	VOLATILITY_CURVE = 2,
	STRATEGY = 3,
	SETTING = 4,
	ORDER = 5,
	CLIENT_MANAGEMENT = 6,
	RISK = 7,
	TRADE = 8,
	RISK_CONTROL_SETTING = 9,
	TRADING_TIME = 10,
	QUOTE = 11,

	UNKNOWN = 100,
};

enum class PriceSuggestor : unsigned char
{
	UNINITIALIZED,
	UNKNOWN,
	NO_SUGGESTOR,
	EXACT_PRICE,
	FOLLOW_THE_MARKET,
	BLACK_SCHOLES,
	THEORETICAL_PRICE_WITH_JOIN,
	THEORETICAL_PRICE_WITH_DIMING,
	THEORETICAL_PRICE_NO_CROSS,
	MAX_OBLIGATION_SPREAD,
	FLEXIBLE_RESPONSE,
};
const QMap<PriceSuggestor, QString> PriceSuggestorText
{
	{ PriceSuggestor::UNINITIALIZED, "UNINITIALIZED" },
	{ PriceSuggestor::UNKNOWN, "UNKNOWN" },
	{ PriceSuggestor::NO_SUGGESTOR, "NO_SUGGESTOR" },
	{ PriceSuggestor::EXACT_PRICE, "EXACT_PRICE" },
	{ PriceSuggestor::FOLLOW_THE_MARKET, "FOLLOW_THE_MARKET" },
	{ PriceSuggestor::BLACK_SCHOLES, "BLACK_SCHOLES" },
	{ PriceSuggestor::THEORETICAL_PRICE_WITH_JOIN, "THEORETICAL_PRICE_WITH_JOIN" },
	{ PriceSuggestor::THEORETICAL_PRICE_WITH_DIMING, "THEORETICAL_PRICE_WITH_DIMING" },
	{ PriceSuggestor::THEORETICAL_PRICE_NO_CROSS, "THEORETICAL_PRICE_NO_CROSS" },
	{ PriceSuggestor::MAX_OBLIGATION_SPREAD, "MAX_OBLIGATION_SPREAD" },
	{ PriceSuggestor::FLEXIBLE_RESPONSE, "FLEXIBLE_RESPONSE" },
};

enum class SourceId : unsigned char
{
	UNINITIALIZED,
	UNKNOWN,
	MMSYSTEM,
	MANUAL,

	COUNT
};
const QMap<SourceId, QString> SourceIdText
{
	{ SourceId::UNINITIALIZED, "UNINITIALIZED" },
	{ SourceId::UNKNOWN, "UNKNOWN" },
	{ SourceId::MMSYSTEM, "MMSYSTEM" },
	{ SourceId::MANUAL, "MANUAL" },
};

enum class OrderStatus : unsigned char
{
	PENDING_ADD,
	PENDING_DELETE,

	EXCHANGE_ORDER,
	PARTIAL_FILLED,

	FILLED,
	DELETED,
	PARTIAL_DELETED,
	READY,
	INSERT_FAILED,
	DELETE_FAILED,

	UNINITILIZED,
};
const QMap<OrderStatus, QString> OrderStatusText
{
	{ OrderStatus::PENDING_ADD, "待报" },
	{ OrderStatus::PENDING_DELETE, "待撤" },
	{ OrderStatus::EXCHANGE_ORDER, "已报" },
	{ OrderStatus::PARTIAL_FILLED, "部成" },
	{ OrderStatus::FILLED, "已成" },
	{ OrderStatus::DELETED, "已撤" },
	{ OrderStatus::PARTIAL_DELETED, "部撤" },
	{ OrderStatus::READY, "就绪" },
	{ OrderStatus::INSERT_FAILED, "报废" },
	{ OrderStatus::DELETE_FAILED, "撤废" },
	{ OrderStatus::UNINITILIZED, "未知" },
};

enum class CallPut : unsigned char
{
	CALL,
	PUT,
	NOT_APPLICABLE,
	UNINITIALIZED,
};
const QMap<CallPut, QString> CallPutText
{
	{ CallPut::CALL, "CALL" },
	{ CallPut::PUT, "PUT" },
	{ CallPut::NOT_APPLICABLE, "NOT APPLICABLE" },
	{ CallPut::UNINITIALIZED, "UNINITIALIZED" },
};

enum class BidAsk : unsigned char
{
	MID,
	BID,
	ASK,
	BID_ASK_UNINITIALIZED,
};
const QMap<BidAsk, QString> BidAskText
{
	{ BidAsk::BID, "BID" },
	{ BidAsk::ASK, "ASK" },
	{ BidAsk::BID_ASK_UNINITIALIZED, "BID_ASK_UNINITIALIZED" },
};

enum class LongShort : unsigned char
{
	LONG,
	SHORT,
	UNINITIALIZED,
};
const QMap<LongShort, QString> LongShortText
{
	{ LongShort::LONG, "LONG" },
	{ LongShort::SHORT, "SHORT" },
	{ LongShort::UNINITIALIZED, "UNINITIALIZED" },
};

enum class OpenClose : unsigned char
{
	OPEN,
	CLOSE,
	CLOSE_TODAY,
	FORCE_CLOSE,
	CLOSE_SELF, //只平自身持仓,用于豆粕
	UNINITIALIZED,
};
const QMap<OpenClose, QString> OpenCloseText
{
	{ OpenClose::OPEN, "OPEN" },
	{ OpenClose::CLOSE, "CLOSE" },
	{ OpenClose::CLOSE_TODAY, "CLOSE_TODAY" },
	{ OpenClose::FORCE_CLOSE, "FORCE_CLOSE" },
	{ OpenClose::CLOSE_SELF, "CLOSE_SELF" },
	{ OpenClose::UNINITIALIZED, "UNINITIALIZED" },
};

enum class OrderType : unsigned char
{
	LIMIT,
	ANY,
	UNINITIALIZED,
};
const QMap<OrderType, QString> OrderTypeText
{
	{ OrderType::LIMIT, "LIMIT" },
	{ OrderType::ANY, "ANY" },
	{ OrderType::UNINITIALIZED, "UNINITIALIZED" },
};

enum class ExecType : unsigned char
{
	EXEC,
	ABANDON,
	UNINITIALIZED,
};
const QMap<ExecType, QString> ExecTypeText
{
	{ ExecType::EXEC, "行权" },
	{ ExecType::ABANDON, "弃权" },
	{ ExecType::UNINITIALIZED, "UNINITIALIZED" },
};

enum class MatchCondition : unsigned char
{
	GFD,
	FOK,
	IOC,
	UNINITIALIZED,
};
const QMap<MatchCondition, QString> MatchConditionText
{
	{ MatchCondition::GFD, "GFD" },
	{ MatchCondition::FOK, "FOK" },
	{ MatchCondition::IOC, "FAK" },
	{ MatchCondition::UNINITIALIZED, "UNINITIALIZED" },
};

enum class ExchangeId : unsigned char
{
	EXCHANGE_UNINITIALIZED,
	UNKNOWN_EXCHANGE,
	SSE,
	SZSE,
	CFFEX,
	SHFE,
	DCE,
	CZCE,
	INE,
};

const QMap<ExchangeId, QString> ExchangeIdText
{
	{ ExchangeId::EXCHANGE_UNINITIALIZED, "EXCHANGE_UNINITIALIZED" },
	{ ExchangeId::UNKNOWN_EXCHANGE, "UNKNOWN_EXCHANGE" },
	{ ExchangeId::SSE, "SSE" },
	{ ExchangeId::SZSE, "SZSE" },
	{ ExchangeId::CFFEX, "CFFEX" },
	{ ExchangeId::SHFE, "SHFE" },
	{ ExchangeId::DCE, "DCE" },
	{ ExchangeId::CZCE, "CZCE" },
	{ ExchangeId::INE, "INE" },
};

enum class StrategyStatus : unsigned char
{
	UNINITIALIZED,
	RUNNING_ERROR,
	DISABLED,
	STOPPED,
	STARTED,
	STOP_ERROR,
	START_ERROR,
};
const QMap<StrategyStatus, QString> StrategyStatusText
{
	{ StrategyStatus::UNINITIALIZED, "UNINITIALIZED" },
	{ StrategyStatus::DISABLED, "DISABLED" },
	{ StrategyStatus::STOPPED, "STOPPED" },
	{ StrategyStatus::STARTED, "STARTED" },
	{ StrategyStatus::STOP_ERROR, "STOP_ERROR" },
	{ StrategyStatus::START_ERROR, "START_ERROR" },
};

enum class CurveTypeId : unsigned char
{
	Uninitialized,
	Unkown,
	Wing,
	CubicSpline,
	LocalLinear,
	CombineMA,
	MarketImplied,
	WeightedAverage,
	VcFittedWing,
	EnhancedWingCurveVC,
	EnhancedWingCurveVCSC,
	RestrainedMarketImplied,
};

const QMap<CurveTypeId, QString> CurveTypeIdText
{
	{ CurveTypeId::Wing, "Wing Model" },
	{ CurveTypeId::CubicSpline, "Cubic Spline" },
	{ CurveTypeId::LocalLinear, "Local Linear Model" },
	{ CurveTypeId::CombineMA, "Combine MA" },
	{ CurveTypeId::MarketImplied, "Market Implied" },
	{ CurveTypeId::WeightedAverage, "Weighted Average" },
	{ CurveTypeId::VcFittedWing, "VC Fitted Wing Curve" },
	{ CurveTypeId::EnhancedWingCurveVC, "Enhanced Wing Curve VC" },
	{ CurveTypeId::EnhancedWingCurveVCSC, "Enhanced Wing Curve VCSC" },
	{ CurveTypeId::RestrainedMarketImplied, "Restrained Market Implied" },
};

enum class ErrorId : unsigned char
{
	PriceOutOfRange,
	RiskNotAvailable,
	TradeWithSelf,
	VolatilePrice,
	Uninitialized,
	NoStrategy,
	NoPortfolio,
	NoPriceSuggestor,
	PlatformDown,
	NoError,
	Auction,
	NoQuote,
	CurveNoFit,
	ErrorQuote,
	SanityCheckFailed,
	InternalOrderIdMismatch,
	OrderNotInOrderMap,
	InstrumentOrderMapInconsistent,
	NoBaseInstrument,
	MarketClosed,
};

const QMap<ErrorId, QString> ERROR_MESSAGE_LOOKUP
{
	{ ErrorId::PriceOutOfRange,"PriceOutOfRange"},
	{ ErrorId::RiskNotAvailable, "RiskNotAvailable"},
	{ ErrorId::TradeWithSelf,"TradeWithSelf"},
	{ ErrorId::VolatilePrice, "VolatilePrice"},
	{ ErrorId::Uninitialized, "Uninitialized"},
	{ ErrorId::NoStrategy, "NoStrategy"},
	{ ErrorId::NoPortfolio, "NoPortfolio"},
	{ ErrorId::NoPortfolio, "NoPortfolio" },
	{ ErrorId::PlatformDown, "PlatformDown"},
	{ ErrorId::NoError, "NoError"},
	{ ErrorId::Auction, "Auction"},
	{ ErrorId::NoQuote, "NoQuote"},
	{ ErrorId::CurveNoFit, "CurveNotFit"},
	{ ErrorId::ErrorQuote, "ErrorQuote"},
	{ ErrorId::SanityCheckFailed, "SanityCheckFailed"},
	{ ErrorId::InternalOrderIdMismatch, "InternalOrderIdMismatch"},
	{ ErrorId::OrderNotInOrderMap, "OrderNotInOrderMap"},
	{ ErrorId::InstrumentOrderMapInconsistent, "InstrumentOrderMapInconsistent"},
	{ ErrorId::MarketClosed, "MarketClosed"},
};

enum class RespondResult : unsigned char
{
	RESPONSE_SUCCESS,
	RESPONSE_FAILURE,
	RESPONSE_ERROR,
};

enum class InstrumentType : unsigned char
{
	Futures,
	Options,
	Combinations,
	Stock,
	EFP,
	ETF,
	Index,
	Consolidate,
};

const QMap<InstrumentType, QString> INSTRUMENT_TYPE_TEXT
{
	{ InstrumentType::Futures,"Futures" },
	{ InstrumentType::Options, "Options" },
	{ InstrumentType::Combinations,"Combinations" },
	{ InstrumentType::Stock,"Stock" },
	{ InstrumentType::EFP,"EFP" },
	{ InstrumentType::ETF,"ETF" },
	{ InstrumentType::Index, "Index" },
	{ InstrumentType::Consolidate,"Consolidate" },
};

enum class ConsolidatorType : unsigned char
{
	NoConsolidator,
	OptionSynthetic,
};

const QMap<ConsolidatorType, QString> CONSOLIDATOR_TYPE_TEXT
{
	{ ConsolidatorType::NoConsolidator,"NoConsolidator" },
	{ ConsolidatorType::OptionSynthetic, "OptionSynthetic" },
};

enum class InstrumentTradingStatus
{
	PreStart,
	Auction,
	OpenAuction,
	Trading,
	MidBreak,
	CloseAuction,
	Close,
	SupervisedStop,
	Halt,
	Unknown,
};
const QMap<InstrumentTradingStatus, QString> InstrumentTradingStatusText
{
	{InstrumentTradingStatus::PreStart, "PreStart"},
	{InstrumentTradingStatus::Auction, "Auction"},
	{InstrumentTradingStatus::OpenAuction, "OpenAuction"},
	{InstrumentTradingStatus::Trading, "Trading"},
	{InstrumentTradingStatus::MidBreak, "MidBreak"},
	{InstrumentTradingStatus::CloseAuction, "CloseAuction"},
	{InstrumentTradingStatus::Close, "Close"},
	{InstrumentTradingStatus::SupervisedStop, "SupervisedStop"},
	{InstrumentTradingStatus::Halt, "Halt"},
	{InstrumentTradingStatus::Unknown, "Unknown"},
};

struct MarketDataColorHandler : QObject
{
	Q_OBJECT

public:
	MarketDataColorHandler()
	{
		bidPriceTimer = new QTimer(this);
		bidPriceTimer->setInterval(3000);
		bidPriceTimer->setSingleShot(true);

		askPriceTimer = new QTimer(this);
		askPriceTimer->setInterval(3000);
		askPriceTimer->setSingleShot(true);

		bidVolumeTimer = new QTimer(this);
		bidVolumeTimer->setInterval(3000);
		bidVolumeTimer->setSingleShot(true);

		askVolumeTimer = new QTimer(this);
		askVolumeTimer->setInterval(3000);
		askVolumeTimer->setSingleShot(true);

		bidPrice2Timer = new QTimer(this);
		bidPrice2Timer->setInterval(3000);
		bidPrice2Timer->setSingleShot(true);

		askPrice2Timer = new QTimer(this);
		askPrice2Timer->setInterval(3000);
		askPrice2Timer->setSingleShot(true);

		bidVolume2Timer = new QTimer(this);
		bidVolume2Timer->setInterval(3000);
		bidVolume2Timer->setSingleShot(true);

		askVolume2Timer = new QTimer(this);
		askVolume2Timer->setInterval(3000);
		askVolume2Timer->setSingleShot(true);

		bidPrice3Timer = new QTimer(this);
		bidPrice3Timer->setInterval(3000);
		bidPrice3Timer->setSingleShot(true);

		askPrice3Timer = new QTimer(this);
		askPrice3Timer->setInterval(3000);
		askPrice3Timer->setSingleShot(true);

		bidVolume3Timer = new QTimer(this);
		bidVolume3Timer->setInterval(3000);
		bidVolume3Timer->setSingleShot(true);

		askVolume3Timer = new QTimer(this);
		askVolume3Timer->setInterval(3000);
		askVolume3Timer->setSingleShot(true);

		bidPrice4Timer = new QTimer(this);
		bidPrice4Timer->setInterval(3000);
		bidPrice4Timer->setSingleShot(true);

		askPrice4Timer = new QTimer(this);
		askPrice4Timer->setInterval(3000);
		askPrice4Timer->setSingleShot(true);

		bidVolume4Timer = new QTimer(this);
		bidVolume4Timer->setInterval(3000);
		bidVolume4Timer->setSingleShot(true);

		askVolume4Timer = new QTimer(this);
		askVolume4Timer->setInterval(3000);
		askVolume4Timer->setSingleShot(true);

		bidPrice5Timer = new QTimer(this);
		bidPrice5Timer->setInterval(3000);
		bidPrice5Timer->setSingleShot(true);

		askPrice5Timer = new QTimer(this);
		askPrice5Timer->setInterval(3000);
		askPrice5Timer->setSingleShot(true);

		bidVolume5Timer = new QTimer(this);
		bidVolume5Timer->setInterval(3000);
		bidVolume5Timer->setSingleShot(true);

		askVolume5Timer = new QTimer(this);
		askVolume5Timer->setInterval(3000);
		askVolume5Timer->setSingleShot(true);

		marketVolumeTimer = new QTimer(this);
		marketVolumeTimer->setInterval(3000);
		marketVolumeTimer->setSingleShot(true);
	}
	QColor bidPriceColor{ Qt::white };
	QColor askPriceColor{ Qt::white };
	QColor bidVolumeColor{ Qt::white };
	QColor askVolumeColor{ Qt::white };
	QColor marketVolumeColor{ Qt::white };
	QTimer* bidPriceTimer;
	QTimer* askPriceTimer;
	QTimer* bidVolumeTimer;
	QTimer* askVolumeTimer;
	QTimer* marketVolumeTimer;

	QColor bidPrice2Color{ Qt::white };
	QColor askPrice2Color{ Qt::white };
	QColor bidVolume2Color{ Qt::white };
	QColor askVolume2Color{ Qt::white };
	QTimer* bidPrice2Timer;
	QTimer* askPrice2Timer;
	QTimer* bidVolume2Timer;
	QTimer* askVolume2Timer;

	QColor bidPrice3Color{ Qt::white };
	QColor askPrice3Color{ Qt::white };
	QColor bidVolume3Color{ Qt::white };
	QColor askVolume3Color{ Qt::white };
	QTimer* bidPrice3Timer;
	QTimer* askPrice3Timer;
	QTimer* bidVolume3Timer;
	QTimer* askVolume3Timer;

	QColor bidPrice4Color{ Qt::white };
	QColor askPrice4Color{ Qt::white };
	QColor bidVolume4Color{ Qt::white };
	QColor askVolume4Color{ Qt::white };
	QTimer* bidPrice4Timer;
	QTimer* askPrice4Timer;
	QTimer* bidVolume4Timer;
	QTimer* askVolume4Timer;

	QColor bidPrice5Color{ Qt::white };
	QColor askPrice5Color{ Qt::white };
	QColor bidVolume5Color{ Qt::white };
	QColor askVolume5Color{ Qt::white };
	QTimer* bidPrice5Timer;
	QTimer* askPrice5Timer;
	QTimer* bidVolume5Timer;
	QTimer* askVolume5Timer;
};

enum class ExpiryDataFields
{
	ISDELETED,

	BASEOFFSET,
	VOLOFFSET,
	PANIC_MODE_MULTIPLIER,
	SPREAD_MANUAL_MULTIPLIER,
	IMPLIED_BASEOFFSET,
};

struct ExpiryData
{
	ExchangeId exchangeId;
	QString underlyingId;
	QDate expiryDate;

	bool isDeleted = false;

	int minTickMultiplier = -1;

	int baseOffset = 0;
	int volOffset = 0;
	int panicModeMultiplier = DOUBLE_MULTIPLIER;
	int spreadManualMultiplier = DOUBLE_MULTIPLIER;
	int impliedBaseOffset = 0;
};
Q_DECLARE_METATYPE(ExpiryData)
Q_DECLARE_METATYPE(std::shared_ptr<ExpiryData>)

struct InstrumentData
{
	int instrumentIndex;
	int callPutParingIndex;
	QString instrumentId;
	QString instrumentName;
	QString underlyingId;
	int strike = -1;
	int minTickMultiplier = -1;
	int multiplier = -1;
	int baseInstrumentMultiplier = 1;
	double mintick = -1;
	int numOfDigits = 4;
	QDate expiryDate;
	CallPut kind;
	std::weak_ptr<InstrumentData> pairPtr;	//Call对应的Put或Put对应的Call的InstrumentIndex

	std::vector<int> bidSideAllowed;
	std::vector<int> askSideAllowed;
	std::vector<int> bidSideTradesAutoClearAllowed;
	std::vector<int> askSideTradesAutoClearAllowed;
	std::vector<int> lots;
	std::vector<int> ownBidPrice;
	std::vector<int> ownAskPrice;
	std::vector<int> ownBidVolume;
	std::vector<int> ownAskVolume;
	std::vector<int> ownBidOriginalVolume;
	std::vector<int> ownAskOriginalVolume;
	std::vector<int> theoreticalBidPrice;
	std::vector<int> theoreticalAskPrice;
	std::vector<int> bidSideTraded;
	std::vector<int> askSideTraded;
	std::vector<int> bidSideTradedToClear;
	std::vector<int> askSideTradedToClear;
	std::vector<int> bidOrderId;
	std::vector<int> askOrderId;
	std::vector<int> bidInternalOrderId;
	std::vector<int> askInternalOrderId;
	std::vector<OrderStatus> ownBidStatus;
	std::vector<OrderStatus> ownAskStatus;
	std::vector<int> askTradingFlag;
	std::vector<int> bidTradingFlag;
	//std::vector<int> bidOffset;
	//std::vector<int> askOffset;
	int bidOffset;
	int askOffset;
	std::vector<int> baseBidSpread;
	std::vector<int> baseAskSpread;
	std::vector<int> volatilityBidSpread;
	std::vector<int> volatilityAskSpread;
	std::vector<int> sensitivity;
	std::vector<int> maxRetries;
	std::vector<int> retries;
	std::vector<int> strategyId;
	int ownBestBid = std::numeric_limits<int>::min();
	int ownBestAsk = std::numeric_limits<int>::min();

	ExchangeId exchangeId;
	PlatformId platformId;
	QString baseInstrumentId;
	std::weak_ptr<InstrumentData> pBaseInstrument;

	//int baseOffset = 0;
	int offsetAdjustment = 0;
	int volatilityAdjustment = 0;

	int preClosePrice = -1;
	int preSettlePrice = -1;
	int longPosition = -1;
	int shortPosition = -1;

	double theoreticalVolatility = std::numeric_limits<double>::min();
	double theoreticalPrice = std::numeric_limits<double>::min();

	double bidImpliedVolatility = 0;
	double askImpliedVolatility = 0;

	int marketBidPrice = -1;
	int marketAskPrice = -1;
	int marketBidVolume = -1;
	int marketAskVolume = -1;
	
	int marketBidPrice2 = -1;
	int marketAskPrice2 = -1;
	int marketBidVolume2 = -1;
	int marketAskVolume2 = -1;

	int marketBidPrice3 = -1;
	int marketAskPrice3 = -1;
	int marketBidVolume3 = -1;
	int marketAskVolume3 = -1;

	int marketBidPrice4 = -1;
	int marketAskPrice4 = -1;
	int marketBidVolume4 = -1;
	int marketAskVolume4 = -1;

	int marketBidPrice5 = -1;
	int marketAskPrice5 = -1;
	int marketBidVolume5 = -1;
	int marketAskVolume5 = -1;
	
	int lastPriceOnMarket = -1;
	int upperLimit = -1;
	int lowerLimit = -1;
	int64_t marketVolume = -1;
	int64_t marketTurnover = -1;
	std::vector<ErrorId> errorId;
	QTime updateTime;

	QString curveName;

	double theta = 0;
	double vega = 0;
	double delta = 0;
	double gamma = 0;

	int currentLevel = 0;
	OptionPricingModel optionPricingModel = OptionPricingModel::Unknown;
	int yieldcurveId;
	bool isContinuousBidding = false;
	bool isExcludeFromCurveFitting = false;
	
	InstrumentType instrumentType;
	ConsolidatorType consolidatorType;
	QStringList childInstrumentIds;

	bool isDeleted = false;

	int minVolume = 0;
	bool isResponding = false;
	int64_t obligatedResponseSec = 20;
	int64_t maxResponseDelaySec = 0;

	int totalCancelCount = 0;
	int maxTotalCancelCount = 1000000000;
	int obligationFullfilCount = 0;
	int obligationCheckCount = 0;
	int totalSendCount = 0;
	int selfOrderSentVolume = 0;

	bool isATMOption = false;
	int targetPosition = 0; 
	PriceType bidFader = 0;
	PriceType askFader = 0;
	VolumeType netVolumeTraded = 0;
	InstrumentTradingStatus tradingStatus = InstrumentTradingStatus::Unknown;

	std::shared_ptr<MarketDataColorHandler> pMarketDataColorHandler = std::make_unique<MarketDataColorHandler>();

	std::shared_ptr<ExpiryData> pExpiryData = std::make_shared<ExpiryData>();

private:
	static const QMap<OrderStatus, QString> _orderStatusEnumLookup;
};
Q_DECLARE_METATYPE(InstrumentData)
Q_DECLARE_METATYPE(std::shared_ptr<InstrumentData>)

enum class AbnormalNoticeType : unsigned char
{
	RETRY_FULL,
	TRADE_FULL,
	ABNORMAL_TRADE,
	STRATEGY_UNMANUAL_STOPPED,
	OBLIGATION_PERCENT_LOW,
	PANIC_MODE,
	VOLATILITY_CURVE_NOT_FIT, 
	// 非持续报价 [6/8/2020 liujl5]
	NON_CONTINUOUS_QUOTE,

	TOTAL_ORDER_SENT_ALERT,
	TIMERATIO_ORDER_SENT_ALERT,
	
	UNKNOWN,
};

const QMap<AbnormalNoticeType, QString> ABNORMAL_NOTICE_TYPE_TEXT
{
	{ AbnormalNoticeType::RETRY_FULL, "Retry Full" },
	{ AbnormalNoticeType::TRADE_FULL, "Trade Full" },
	{ AbnormalNoticeType::OBLIGATION_PERCENT_LOW, "Obligation Bad" },
	{ AbnormalNoticeType::ABNORMAL_TRADE, "Abnormal Trade" },
	{ AbnormalNoticeType::STRATEGY_UNMANUAL_STOPPED, "Strategy Unmanual Stopped" },
	{ AbnormalNoticeType::PANIC_MODE, "Panic Mode" },
	{ AbnormalNoticeType::VOLATILITY_CURVE_NOT_FIT, "Vol. Curve Not Fit" },
	{ AbnormalNoticeType::NON_CONTINUOUS_QUOTE, "Non Continous Quote" },
	{ AbnormalNoticeType::TOTAL_ORDER_SENT_ALERT, "总报单数预警" },
	{ AbnormalNoticeType::TIMERATIO_ORDER_SENT_ALERT, "时间比例报单数预警" },

	{ AbnormalNoticeType::UNKNOWN, "Unknown" },
};

enum class ClientInformationSource :unsigned char
{
	TRADING_PAGE,
	RISK_FORM,
	OBLIGATION_STATER,
	EXPIRY_SETTING,
	VOLATILITY_MANAGER,

	UNKNOWN,
};

const QMap<ClientInformationSource, QString> CLIENT_INFORMATION_SOURCE_TEXT
{
	{ClientInformationSource::TRADING_PAGE, "Trading Page"},
	{ClientInformationSource::RISK_FORM, "Risk Form"},

	{ClientInformationSource::UNKNOWN, "Unknown"},
};

struct ExecData
{
	int internalExecId = std::numeric_limits<int>::min();
	QString execId;
	QString instrumentId;
	PlatformId platformId = PlatformId::UNINITIALIZED;
	ExchangeId exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	OpenClose openClose = OpenClose::UNINITIALIZED;
	ExecType execType = ExecType::UNINITIALIZED;
	int volume = std::numeric_limits<int>::min();
	OrderStatus status = OrderStatus::UNINITILIZED;
	QString errorMessage;
	QDateTime lastUpdateTime;
};
Q_DECLARE_METATYPE(ExecData)
Q_DECLARE_METATYPE(std::shared_ptr<ExecData>)